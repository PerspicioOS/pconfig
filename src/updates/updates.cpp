// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "updates.h"

#include "app/app.h"
#include "apthistory.h"
#include "core/bus.h"
#include "reboot.h"

#include <QFileInfo>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <algorithm>

using namespace Qt::StringLiterals;

static const Bus::Target &packageKit()
{
    static const Bus::Target t = Bus::system(u"org.freedesktop.PackageKit"_s, u"/org/freedesktop/PackageKit"_s, u"org.freedesktop.PackageKit"_s);
    return t;
}

// Quando o APT consultou os repositórios pela última vez, por qualquer programa
static QDateTime lastRefresh()
{
    QDateTime last;
    for (const QString &path : {u"/var/lib/apt/periodic/update-success-stamp"_s, u"/var/lib/apt/lists/partial"_s}) {
        const QDateTime t = QFileInfo(path).lastModified();
        if (t.isValid() && (!last.isValid() || t > last))
            last = t;
    }
    return last;
}

Updates::Updates(QObject *parent)
    : QObject(parent)
    , m_settings(u"Perspicio"_s, u"PConfig"_s)
    , m_recovery(createRecoveryProvider())
    , m_lastCheck(lastRefresh())
{
    readReboot();
}

QString Updates::kindOf(uint info, const QString &id)
{
    const QString name = id.section(u';', 0, 0);
    static const QRegularExpression kernel(u"^linux-(image|headers|modules|kbuild|base|binary|generic|libc-dev)"_s);
    if (kernel.match(name).hasMatch())
        return u"kernel"_s;
    // O Debian publica correções de segurança em repositórios próprios ("...-security")
    if (info == Pk::Security || id.section(u';', 3, 3).contains("security"_L1, Qt::CaseInsensitive))
        return u"security"_s;
    return u"other"_s;
}

void Updates::setActivity(const QString &a)
{
    if (m_activity == a)
        return;
    m_activity = a;
    m_percent = -1;
    m_status.clear();
    m_cancelling = false;
    emit activityChanged();
    emit progressChanged();
}

void Updates::track(PkTransaction *t)
{
    m_transaction = t;
    connect(t, &PkTransaction::progress, this, [this, t](int percent, const QString &status) {
        m_percent = percent;
        QString s = status;
        if (m_activity == "install"_L1 && !t->currentPackage().isEmpty())
            s += u"  "_s + t->currentPackage();
        if (t->downloadRemaining() > 0)
            s += tr("  ·  faltam %1").arg(QLocale().formattedDataSize(t->downloadRemaining(), 1, QLocale::DataSizeTraditionalFormat));
        m_status = s;
        emit progressChanged();
    });
}

void Updates::open()
{
    readReboot();
    if (m_autoCheck < 0)
        readAutoCheck();
    if (m_activity.isEmpty() && !m_loaded)
        check(false);
}

// Se a PStore, o Discover ou outro programa estiver usando o serviço de pacotes, avisa e não começa
void Updates::whenFree(std::function<void()> action)
{
    Bus::call(packageKit(), u"GetTransactionList"_s, {}, this, [this, action = std::move(action)](const Bus::Reply &r) {
        if (!r.ok()) {
            setActivity({});
            m_error = tr("O serviço de pacotes (PackageKit) não está disponível.");
            m_loaded = true;
            emit itemsChanged();
        } else if (!r.value().toStringList().isEmpty()) {
            setActivity({});
            emit failed(tr("Outra operação está em andamento"),
                        tr("A PStore ou outro programa está instalando ou verificando pacotes. Espere terminar e tente de novo."), {});
        } else {
            action();
        }
    });
}

void Updates::check(bool refresh)
{
    if (!m_activity.isEmpty())
        return;
    if (!refresh) {
        setActivity(u"list"_s);
        list();
        return;
    }
    setActivity(u"refresh"_s);
    whenFree([this] {
        track(PkTransaction::start(u"RefreshCache"_s, {false}, true, this, [this](const PkTransaction::Result &r) {
            if (r.cancelled) {
                setActivity({});
                return;
            }
            m_error = r.ok ? QString() : r.error;
            setActivity(u"list"_s);
            list();
        }));
    });
}

void Updates::list()
{
    PkTransaction::start(u"GetUpdates"_s, {QVariant::fromValue(Pk::FilterNone)}, false, this, [this](const PkTransaction::Result &r) {
        m_items.clear();
        m_held = 0;
        m_totalSize = 0;
        if (!r.ok && m_error.isEmpty())
            m_error = r.error;
        for (const PkPackage &p : r.packages) {
            if (p.info == Pk::Blocked) {
                ++m_held;
                continue;
            }
            m_items.append(QVariantMap{{u"id"_s, p.id}, {u"name"_s, p.name()}, {u"summary"_s, p.summary},
                                       {u"from"_s, QString()}, {u"to"_s, p.version()}, {u"size"_s, 0.0},
                                       {u"kind"_s, kindOf(p.info, p.id)}});
        }
        const auto rank = [](const QVariant &v) {
            const QString k = v.toMap().value(u"kind"_s).toString();
            return k == "security"_L1 ? 0 : k == "kernel"_L1 ? 1 : 2;
        };
        std::stable_sort(m_items.begin(), m_items.end(), [&](const QVariant &a, const QVariant &b) {
            const int ra = rank(a), rb = rank(b);
            return ra != rb ? ra < rb : a.toMap().value(u"name"_s).toString() < b.toMap().value(u"name"_s).toString();
        });
        if (m_items.isEmpty())
            finishList();
        else
            addVersionsAndSizes();
    });
}

// O PackageKit não diz a versão instalada junto com a nova: é preciso perguntar à parte
void Updates::addVersionsAndSizes()
{
    QStringList names, ids;
    for (const QVariant &v : std::as_const(m_items)) {
        names.append(v.toMap().value(u"name"_s).toString());
        ids.append(v.toMap().value(u"id"_s).toString());
    }
    names.removeDuplicates();
    PkTransaction::start(u"Resolve"_s, {QVariant::fromValue(Pk::FilterInstalled), names}, false, this,
                         [this, ids](const PkTransaction::Result &r) {
        QHash<QString, QString> versions;
        for (const PkPackage &p : r.packages)
            versions.insert(p.name() + u';' + p.id.section(u';', 2, 2), p.version());
        for (QVariant &v : m_items) {
            QVariantMap m = v.toMap();
            m[u"from"_s] = versions.value(m.value(u"name"_s).toString() + u';' + m.value(u"id"_s).toString().section(u';', 2, 2));
            v = m;
        }
        PkTransaction::start(u"GetDetails"_s, {ids}, false, this, [this](const PkTransaction::Result &d) {
            QHash<QString, qreal> sizes;
            for (const QVariantMap &m : d.packageDetails)
                sizes.insert(m.value(u"package-id"_s).toString(),
                             m.contains(u"download-size"_s) ? m.value(u"download-size"_s).toDouble() : m.value(u"size"_s).toDouble());
            for (QVariant &v : m_items) {
                QVariantMap m = v.toMap();
                m[u"size"_s] = sizes.value(m.value(u"id"_s).toString());
                m_totalSize += m[u"size"_s].toDouble();
                v = m;
            }
            finishList();
        });
    });
}

void Updates::finishList()
{
    m_loaded = true;
    m_lastCheck = lastRefresh();
    readReboot();
    setActivity({});
    emit itemsChanged();
}

void Updates::prepare(const QString &kind)
{
    if (!m_activity.isEmpty())
        return;
    QStringList ids;
    for (const QVariant &v : std::as_const(m_items)) {
        const QVariantMap m = v.toMap();
        if (kind.isEmpty() || m.value(u"kind"_s) == kind)
            ids.append(m.value(u"id"_s).toString());
    }
    if (ids.isEmpty())
        return;
    setActivity(u"plan"_s);
    m_error.clear();
    whenFree([this, ids] {
        PkTransaction::start(u"UpdatePackages"_s, {QVariant::fromValue(Pk::OnlyTrusted | Pk::Simulate), ids}, false, this,
                             [this, ids](const PkTransaction::Result &r) {
            if (!r.ok) {
                setActivity({});
                if (!r.cancelled)
                    emit failed(tr("A atualização não pode ser feita agora"), r.error, r.details);
                return;
            }
            QStringList added, removed, changing, needed;
            for (const PkPackage &p : r.packages) {
                if (p.info == Pk::Removing || p.info == Pk::Obsoleting) {
                    removed.append(p.name());
                } else {
                    needed.append(p.id);
                    changing.append(p.name());
                    if (p.info == Pk::Installing)
                        added.append(p.name());
                }
            }
            m_plan = ids;
            m_change = {tr("Atualização do sistema"), changing + removed,
                        std::any_of(needed.cbegin(), needed.cend(), [](const QString &id) { return kindOf(0, id) == "kernel"_L1; })};
            const auto ready = [this, added, removed, count = ids.size()](qreal size) {
                setActivity({});
                emit planReady({{u"count"_s, int(count)}, {u"added"_s, added}, {u"removed"_s, removed},
                                {u"size"_s, size}, {u"kernel"_s, m_change.kernel}});
            };
            if (needed.isEmpty())
                needed = ids;
            PkTransaction::start(u"GetDetails"_s, {needed}, false, this, [ready](const PkTransaction::Result &d) {
                qreal size = 0;
                for (const QVariantMap &m : d.packageDetails)
                    size += m.contains(u"download-size"_s) ? m.value(u"download-size"_s).toDouble() : m.value(u"size"_s).toDouble();
                ready(size);
            });
        });
    });
}

void Updates::discardPlan() { m_plan.clear(); }

void Updates::install()
{
    if (m_plan.isEmpty() || !m_activity.isEmpty())
        return;
    setActivity(u"install"_s);
    whenFree([this] {
        if (!m_recovery) {
            run();
            return;
        }
        m_recovery->beforeChange(m_change, [this](bool ok, const QString &error) {
            if (ok) {
                run();
                return;
            }
            setActivity({});
            emit failed(tr("Nada foi atualizado"), error, {});
        });
    });
}

void Updates::run()
{
    const QStringList ids = m_plan;
    m_plan.clear();
    // OnlyTrusted: um pacote sem assinatura válida interrompe tudo antes de instalar
    track(PkTransaction::start(u"UpdatePackages"_s, {QVariant::fromValue(Pk::OnlyTrusted), ids}, true, this,
                               [this, count = ids.size()](const PkTransaction::Result &r) {
        if (m_recovery)
            m_recovery->afterChange(m_change, r.ok);
        if (r.restartNeeded)
            m_settings.setValue("updates/restartBoot", Reboot::bootId());
        if (r.ok)
            emit installed(int(count));
        else if (r.cancelled)
            App::notify(tr("Atualização cancelada."));
        else
            emit failed(tr("A atualização não foi concluída"), r.error, r.details);
        // Mostra o que o sistema realmente tem agora, tenha dado certo ou não
        m_error.clear();
        setActivity(u"list"_s);
        list();
        if (!m_history.isEmpty())
            loadHistory();
    }));
}

void Updates::cancel()
{
    if (!cancelable())
        return;
    m_cancelling = true;
    m_transaction->cancel();
    emit progressChanged();
}

void Updates::readReboot()
{
    const Reboot::State s = Reboot::check();
    const bool asked = !Reboot::bootId().isEmpty() && m_settings.value("updates/restartBoot").toString() == Reboot::bootId();
    m_rebootNeeded = s.needed || asked;
    m_rebootReason = !s.kernel.isEmpty() ? tr("O kernel %1 já está instalado e passa a ser usado depois de reiniciar.").arg(s.kernel)
                   : !s.packages.isEmpty() ? tr("Para terminar a atualização de: %1.").arg(s.packages.mid(0, 6).join(u", "_s))
                                           : tr("Para terminar atualizações já instaladas.");
    emit rebootChanged();
}

int Updates::parsePeriodic(const QString &dump, const QString &key)
{
    // APT::Periodic::Update-Package-Lists "1";   (a última ocorrência vale)
    int days = 0;
    const QString prefix = u"APT::Periodic::"_s + key + u" \""_s;
    for (const QString &line : dump.split(u'\n')) {
        if (!line.startsWith(prefix, Qt::CaseInsensitive))
            continue;
        const QString value = line.mid(prefix.size()).section(u'"', 0, 0);
        static const QRegularExpression number(u"^(\\d+)([smhd]?)\\z"_s);
        if (value == "always"_L1) {
            days = 1;
        } else if (const auto m = number.match(value); m.hasMatch()) {
            const int n = m.captured(1).toInt();
            days = n == 0 ? 0 : m.captured(2).isEmpty() || m.captured(2) == "d"_L1 ? n : 1;
        } else {
            days = 0;
        }
    }
    return days;
}

void Updates::readAutoCheck()
{
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] {
        const QString dump = QString::fromUtf8(p->readAllStandardOutput());
        p->deleteLater();
        // "APT::Periodic::Enable 0" desliga tudo
        const bool enabled = !dump.contains("APT::Periodic::Enable \"0\""_L1);
        m_autoCheck = enabled ? parsePeriodic(dump, u"Update-Package-Lists"_s) : 0;
        m_autoInstall = enabled && parsePeriodic(dump, u"Unattended-Upgrade"_s) > 0
            && QFileInfo::exists(u"/usr/bin/unattended-upgrade"_s);
        emit autoCheckChanged();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p] {
        p->deleteLater();
        m_autoCheck = 0;
        emit autoCheckChanged();
    });
    p->start(u"apt-config"_s, {u"dump"_s, u"APT::Periodic"_s});

    Bus::call(Bus::system(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s),
              u"GetUnitFileState"_s, {u"apt-daily.timer"_s}, this, [this](const Bus::Reply &r) {
        m_timerActive = !r.ok() || r.value().toString().startsWith("enabled"_L1);
        emit autoCheckChanged();
    });
}

void Updates::setAutoCheck(int days)
{
    if (days == m_autoCheck || (days != 0 && days != 1 && days != 7))
        return;
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p](int code) {
        p->deleteLater();
        // 126 e 127: senha não informada ou negada
        if (code == 126 || code == 127)
            App::notify(tr("A autorização não foi concedida. Nada foi alterado."));
        else if (code != 0)
            App::notify(tr("Não foi possível salvar a preferência do APT."));
        readAutoCheck();
    });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e != QProcess::FailedToStart)
            return;
        p->deleteLater();
        App::notify(tr("O pkexec não está instalado: não há como pedir a autorização."));
        emit autoCheckChanged();
    });
    p->start(u"pkexec"_s, {QStringLiteral(PCONFIG_HELPER), QString::number(days)});
}

void Updates::loadHistory()
{
    m_history.clear();
    for (const AptEntry &e : AptHistory::read(60)) {
        const auto list = [](const QList<AptEntry::Package> &packages) {
            QStringList out;
            for (const AptEntry::Package &p : packages)
                out.append(p.from.isEmpty() ? p.name + u" "_s + p.to : p.name + u"  "_s + p.from + u" → "_s + p.to);
            return out;
        };
        m_history.append(QVariantMap{{u"when"_s, e.when}, {u"upgraded"_s, list(e.upgraded)}, {u"installed"_s, list(e.installed)},
                                     {u"removed"_s, list(e.removed)}, {u"error"_s, e.error},
                                     {u"source"_s, e.packageKit() ? tr("Interface gráfica") : e.commandLine.isEmpty() ? QString() : e.commandLine.section(u' ', 0, 0).section(u'/', -1)}});
    }
    emit historyChanged();
}
