// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "system.h"

#include "app/app.h"
#include "core/bus.h"

#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QSettings>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QSysInfo>
#include <QTimeZone>
#include <sys/sysinfo.h>

using namespace Qt::StringLiterals;

static const Bus::Target &timedated()
{
    static const Bus::Target t = Bus::system(u"org.freedesktop.timedate1"_s, u"/org/freedesktop/timedate1"_s, u"org.freedesktop.timedate1"_s);
    return t;
}

static QString readLine(const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readLine(1024)).trimmed() : QString();
}

static QString osRelease(const QString &key)
{
    QFile f(u"/etc/os-release"_s);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    for (const QString &line : QString::fromUtf8(f.readAll()).split(u'\n'))
        if (line.startsWith(key + u'='))
            return line.mid(key.size() + 1).remove(u'"');
    return {};
}

System::System(QObject *parent)
    : QObject(parent)
{
    Bus::watchProperties(QDBusConnection::systemBus(), timedated().service, timedated().path, this, SLOT(readTime()));
    readTime();
}

static QString computerModel()
{
    const QString dmi = u"/sys/class/dmi/id/"_s;
    const QString vendor = readLine(dmi + u"sys_vendor"_s);
    const QString name = readLine(dmi + u"product_name"_s);
    // Placas montadas por conta própria trazem textos de preenchimento do fabricante
    const auto filler = [](const QString &s) {
        return s.isEmpty() || s.contains("O.E.M"_L1) || s.contains("System Product"_L1) || s.contains("System manufacturer"_L1)
            || s == "None"_L1 || s.contains("Default string"_L1);
    };
    if (filler(name))
        return {};
    return filler(vendor) || name.startsWith(vendor.section(u' ', 0, 0)) ? name : vendor + u' ' + name;
}

static QString processor()
{
    QFile f(u"/proc/cpuinfo"_s);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    int threads = 0;
    QString model;
    for (const QByteArray &line : f.readAll().split('\n')) {
        if (line.startsWith("processor"))
            ++threads;
        else if (model.isEmpty() && line.startsWith("model name"))
            model = QString::fromUtf8(line.mid(line.indexOf(':') + 1)).simplified();
    }
    model.remove(u"(R)"_s).remove(u"(TM)"_s).remove(u" CPU"_s);
    model = model.section(u" @"_s, 0, 0);
    return threads > 0 ? System::tr("%1 (%2 threads)").arg(model.isEmpty() ? QSysInfo::currentCpuArchitecture() : model).arg(threads) : model;
}

// Nome pela tabela pci.ids, se existir; senão, o identificador do driver
static QString graphics()
{
    QStringList out;
    for (const QString &card : QDir(u"/sys/class/drm"_s).entryList({u"card?"_s})) {
        const QString dir = u"/sys/class/drm/"_s + card + u"/device/"_s;
        const QByteArray vendor = readLine(dir + u"vendor"_s).mid(2).toLatin1(), device = readLine(dir + u"device"_s).mid(2).toLatin1();
        QString name;
        QFile ids(u"/usr/share/misc/pci.ids"_s);
        if (!vendor.isEmpty() && ids.open(QIODevice::ReadOnly)) {
            bool inside = false;
            QString maker;
            while (!ids.atEnd()) {
                const QByteArray line = ids.readLine();
                if (line.startsWith('#') || line.startsWith("\t\t"))
                    continue;
                if (!line.startsWith('\t')) {
                    if (inside)
                        break;
                    inside = line.startsWith(vendor + "  ");
                    if (inside)
                        maker = QString::fromUtf8(line.mid(6)).trimmed();
                } else if (inside && line.mid(1).startsWith(device + "  ")) {
                    name = QString::fromUtf8(line.mid(7)).trimmed();
                    // "WhiskeyLake-U GT2 [UHD Graphics 620]" -> o nome comercial
                    if (const qsizetype a = name.indexOf(u'['), b = name.lastIndexOf(u']'); a >= 0 && b > a)
                        name = name.mid(a + 1, b - a - 1);
                    break;
                }
            }
            const QString brand = maker.contains("Intel"_L1) ? u"Intel "_s : maker.contains("NVIDIA"_L1) ? u"NVIDIA "_s
                                : maker.contains("AMD"_L1) ? u"AMD "_s : QString();
            if (!name.isEmpty() && !name.startsWith(brand.trimmed()))
                name.prepend(brand);
        }
        if (name.isEmpty())
            name = QFileInfo(dir + u"driver"_s).symLinkTarget().section(u'/', -1);
        if (!name.isEmpty())
            out.append(name);
    }
    return out.join(u", "_s);
}

QVariantList System::hardware() const
{
    const QString unknown = tr("Não informado");
    const auto row = [&](const QString &label, const QString &value) {
        return QVariantMap{{u"label"_s, label}, {u"value"_s, value.isEmpty() ? unknown : value}};
    };
    const QLocale locale;
    struct sysinfo mem {};
    ::sysinfo(&mem);
    const QStorageInfo root(u"/"_s);
    return {row(tr("Nome na rede"), QSysInfo::machineHostName()),
            row(tr("Modelo"), computerModel()),
            row(tr("Processador"), processor()),
            row(tr("Memória"), locale.formattedDataSize(qint64(mem.totalram) * mem.mem_unit, 1, QLocale::DataSizeTraditionalFormat)),
            row(tr("Vídeo"), graphics()),
            row(tr("Espaço no sistema"), tr("%1 livres de %2").arg(locale.formattedDataSize(root.bytesAvailable(), 1, QLocale::DataSizeTraditionalFormat),
                                                                    locale.formattedDataSize(root.bytesTotal(), 1, QLocale::DataSizeTraditionalFormat)))};
}

QString System::distribution() const { return osRelease(u"PRETTY_NAME"_s); }

QVariantList System::software() const
{
    const auto row = [](const QString &label, const QString &value) { return QVariantMap{{u"label"_s, label}, {u"value"_s, value}}; };
    QVariantList out{row(tr("Sistema"), distribution())};
    if (const QString debian = readLine(u"/etc/debian_version"_s); !debian.isEmpty())
        out.append(row(tr("Base Debian"), debian));
    // A sessão do Plasma informa a própria versão; evita abrir outro programa só para isso
    for (const QString &path : {u"/usr/share/wayland-sessions/plasma.desktop"_s, u"/usr/share/xsessions/plasmax11.desktop"_s}) {
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly))
            continue;
        const QString key = u"X-KDE-PluginInfo-Version="_s;
        const QString text = QString::fromUtf8(f.readAll());
        if (const qsizetype i = text.indexOf(key); i >= 0) {
            out.append(row(u"KDE Plasma"_s, text.mid(i + key.size()).section(u'\n', 0, 0).trimmed()));
            break;
        }
    }
    const QString platform = QGuiApplication::platformName();
    out.append({row(u"Qt"_s, QString::fromLatin1(qVersion())),
                row(tr("Kernel"), QSysInfo::kernelVersion()),
                row(tr("Sessão gráfica"), platform.startsWith("wayland"_L1) ? u"Wayland"_s : platform == "xcb"_L1 ? u"X11"_s : platform),
                row(tr("Arquitetura"), QSysInfo::currentCpuArchitecture())});
    return out;
}

QString System::report() const
{
    QStringList lines;
    for (const QVariantList &part : {software(), hardware()})
        for (const QVariant &v : part) {
            // O nome do computador na rede é pessoal e não ajuda num pedido de suporte
            if (v.toMap().value(u"label"_s) != tr("Nome na rede"))
                lines.append(v.toMap().value(u"label"_s).toString() + u": "_s + v.toMap().value(u"value"_s).toString());
        }
    return lines.join(u'\n');
}

void System::readTime()
{
    Bus::getAll(timedated(), this, [this](const QVariantMap &p, bool ok) {
        m_timeAvailable = ok;
        m_timezone = ok ? p.value(u"Timezone"_s).toString() : QString::fromLatin1(QTimeZone::systemTimeZoneId());
        m_ntp = p.value(u"NTP"_s).toBool();
        m_canNtp = p.value(u"CanNTP"_s).toBool();
        m_synchronized = p.value(u"NTPSynchronized"_s).toBool();
        emit timeChanged();
    });
}

QString System::timezoneText(const QString &id) const
{
    const QTimeZone zone(id.toLatin1());
    if (!zone.isValid())
        return id;
    const int minutes = zone.offsetFromUtc(QDateTime::currentDateTimeUtc()) / 60;
    const QString offset = u"%1%2:%3"_s.arg(minutes < 0 ? u"−"_s : u"+"_s).arg(qAbs(minutes) / 60, 2, 10, QLatin1Char('0')).arg(qAbs(minutes) % 60, 2, 10, QLatin1Char('0'));
    return u"%1  (UTC%2)"_s.arg(QString(id).replace(u'_', u' ').replace(u"/"_s, u" / "_s), offset);
}

QVariantList System::timezones() const
{
    QVariantList out;
    for (const QByteArray &id : QTimeZone::availableTimeZoneIds()) {
        // Só regiões e cidades: fora os apelidos antigos ("Brazil/East", "GMT+3")
        static const QByteArrayList areas = {"Africa", "America", "Antarctica", "Asia", "Atlantic", "Australia", "Europe", "Indian", "Pacific"};
        if (areas.contains(id.left(id.indexOf('/'))) || id == "UTC")
            out.append(QVariantMap{{u"value"_s, QString::fromLatin1(id)}, {u"text"_s, timezoneText(QString::fromLatin1(id))}});
    }
    return out;
}

void System::timedate(const QString &method, const QVariantList &args)
{
    Bus::call(timedated(), method, args, this, [this](const Bus::Reply &r) {
        App::check(r.error);
        readTime();
    }, true);
}

void System::setTimezone(const QString &id)
{
    if (id != m_timezone && QTimeZone::isTimeZoneIdAvailable(id.toLatin1()))
        timedate(u"SetTimezone"_s, {id, true});
}

void System::setNtp(bool on) { timedate(u"SetNTP"_s, {on, true}); }

QDateTime System::parseDateTime(const QString &date, const QString &time)
{
    const QDate d = QDate::fromString(date.trimmed(), u"dd/MM/yyyy"_s);
    QTime t = QTime::fromString(time.trimmed(), u"H:mm"_s);
    if (!t.isValid())
        t = QTime::fromString(time.trimmed(), u"H:mm:ss"_s);
    // Datas absurdas quebram certificados e atualizações
    return d.isValid() && t.isValid() && d.year() >= 2020 && d.year() < 2100 ? QDateTime(d, t) : QDateTime();
}

bool System::setDateTime(const QString &date, const QString &time)
{
    const QDateTime when = parseDateTime(date, time);
    if (!when.isValid())
        return false;
    timedate(u"SetTime"_s, {qint64(when.toMSecsSinceEpoch()) * 1000, false, true});
    return true;
}

QString System::currentDate() const { return QDate::currentDate().toString(u"dd/MM/yyyy"_s); }
QString System::currentTime() const { return QTime::currentTime().toString(u"HH:mm"_s); }
