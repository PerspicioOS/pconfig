// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "appearance.h"

#include "app/app.h"
#include "core/bus.h"
#include "core/kdeconfig.h"

#include <QColor>
#include <QDir>
#include <QFont>
#include <QFontDatabase>
#include <QImageReader>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;

static Bus::Target shell()
{
    return Bus::session(u"org.perspicioos.Shell"_s, u"/Shell"_s, u"org.perspicioos.Shell"_s);
}

static Bus::Target effects() { return Bus::session(u"org.kde.KWin"_s, u"/Effects"_s, u"org.kde.kwin.Effects"_s); }

Appearance::Appearance(QObject *parent)
    : QObject(parent)
{
    QStringList seen;
    for (const QString &dir : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"color-schemes"_s, QStandardPaths::LocateDirectory)) {
        for (const QString &file : QDir(dir).entryList({u"*.colors"_s}, QDir::Files)) {
            const QString id = file.chopped(7);
            if (seen.contains(id))
                continue;
            seen.append(id);
            const KConfig config(dir + u'/' + file, KConfig::SimpleConfig);
            const QColor window = config.group(u"Colors:Window"_s).readEntry("BackgroundNormal", QColor(Qt::white));
            m_schemes.append(QVariantMap{{u"value"_s, id}, {u"text"_s, config.group(u"General"_s).readEntry("Name", id)},
                                         {u"dark"_s, window.lightnessF() < 0.5}});
        }
    }
    std::sort(m_schemes.begin(), m_schemes.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(u"text"_s).toString().localeAwareCompare(b.toMap().value(u"text"_s).toString()) < 0;
    });
    reload();
    Bus::call(effects(), u"isEffectSupported"_s, {u"blur"_s}, this, [this](const Bus::Reply &r) {
        m_blurSupported = r.value().toBool();
        emit changed();
    });
}

bool Appearance::dark() const
{
    for (const QVariant &v : m_schemes)
        if (v.toMap().value(u"value"_s) == m_scheme)
            return v.toMap().value(u"dark"_s).toBool();
    return false;
}

void Appearance::reload()
{
    KdeConfig::refresh(u"kdeglobals"_s);
    KdeConfig::refresh(u"kwinrc"_s);
    const KConfigGroup general = KdeConfig::group(u"kdeglobals"_s, {u"General"_s});
    m_scheme = general.readEntry("ColorScheme", u"BreezeLight"_s);
    const QColor accent = general.readEntry("AccentColor", QColor());
    m_accent = accent.isValid() ? accent.name() : QString();
    m_accentFromWallpaper = general.readEntry("accentColorFromWallpaper", false);
    const QFont font = general.readEntry("font", QFont(u"Noto Sans"_s, 10));
    m_fontFamily = font.family();
    m_fontSize = font.pointSize();
    m_fixedFamily = general.readEntry("fixed", QFont(u"Hack"_s, 10)).family();
    m_blur = KdeConfig::group(u"kwinrc"_s, {u"Plugins"_s}).readEntry("blurEnabled", true);
    m_blurStrength = qBound(1, KdeConfig::group(u"kwinrc"_s, {u"Effect-blur"_s}).readEntry("BlurStrength", 15), 15);

    if (!qEnvironmentVariableIsSet("PERSPICIO_SHELL_SESSION")) {
        m_wallpaper.clear();
        KConfig applets(u"plasma-org.kde.plasma.desktop-appletsrc"_s, KConfig::SimpleConfig);
        const KConfigGroup containments = applets.group(u"Containments"_s);
        for (const QString &id : containments.groupList()) {
            const KConfigGroup c = containments.group(id);
            if (c.readEntry("wallpaperplugin") == "org.kde.image"_L1 && c.readEntry("lastScreen", -1) >= 0)
                m_wallpaper = c.group(u"Wallpaper"_s).group(u"org.kde.image"_s).group(u"General"_s).readEntry("Image", QString());
        }
        if (m_wallpaper.startsWith("file://"_L1))
            m_wallpaper.remove(0, 7);
        while (m_wallpaper.size() > 1 && m_wallpaper.endsWith(u'/'))
            m_wallpaper.chop(1);
    }
    emit changed();
    const quint64 request = ++m_wallpaperRequest;
    Bus::call(shell(), u"wallpaper"_s, {}, this, [this, request](const Bus::Reply &r) {
        if (request == m_wallpaperRequest && r.ok()) {
            m_wallpaper = r.value().toString();
            emit changed();
        }
    });
}

void Appearance::run(const QString &program, const QStringList &args, const QString &error, const QString &scheme)
{
    if (QStandardPaths::findExecutable(program).isEmpty()) {
        App::notify(tr("A ferramenta do Plasma que faz isto (%1) não está instalada.").arg(program));
        emit changed();
        return;
    }
    ++m_running;
    emit changed();
    auto *p = new QProcess(this);
    p->setStandardOutputFile(QProcess::nullDevice());
    p->setStandardErrorFile(QProcess::nullDevice());
    connect(p, &QProcess::finished, this, [this, p, error, scheme](int code, QProcess::ExitStatus status) {
        p->deleteLater();
        --m_running;
        if (code != 0 || status != QProcess::NormalExit)
            App::notify(error);
        KdeConfig::refresh(u"kdeglobals"_s);
        if (!scheme.isEmpty() && KdeConfig::group(u"kdeglobals"_s, {u"General"_s}).readEntry("ColorScheme", QString()) == "-"_L1)
            KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "ColorScheme", scheme);
        reload();
    });
    p->start(program, args);
}

void Appearance::setScheme(const QString &id)
{
    const bool known = std::any_of(m_schemes.cbegin(), m_schemes.cend(), [&](const QVariant &v) { return v.toMap().value(u"value"_s) == id; });
    if (known && id != m_scheme && !busy())
        run(u"plasma-apply-colorscheme"_s, {id}, tr("O Plasma não conseguiu aplicar as cores."));
}

void Appearance::setDark(bool wantDark)
{
    if (wantDark == dark())
        return;
    // Primeiro o par do esquema atual ("AlgoLight"/"AlgoDark"); senão, o Breeze
    const auto usable = [&](const QString &id) {
        return std::any_of(m_schemes.cbegin(), m_schemes.cend(), [&](const QVariant &v) {
            return v.toMap().value(u"value"_s) == id && v.toMap().value(u"dark"_s).toBool() == wantDark;
        });
    };
    QString pair = m_scheme;
    pair.replace(wantDark ? u"Light"_s : u"Dark"_s, wantDark ? u"Dark"_s : u"Light"_s);
    for (const QString &id : {pair, wantDark ? u"BreezeDark"_s : u"BreezeLight"_s}) {
        if (usable(id)) {
            setScheme(id);
            return;
        }
    }
    App::notify(wantDark ? tr("Nenhum esquema de cores escuro foi encontrado.") : tr("Nenhum esquema de cores claro foi encontrado."));
}

void Appearance::setAccent(const QString &color)
{
    if (busy())
        return;
    if (color.isEmpty()) {
        const bool ok = KdeConfig::remove(u"kdeglobals"_s, {u"General"_s}, "AccentColor")
            && KdeConfig::remove(u"kdeglobals"_s, {u"General"_s}, "LastUsedCustomAccentColor")
            && KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "accentColorFromWallpaper", false);
        if (App::check(ok)) {
            // Reaplicar o esquema recalcula as cores sem o destaque. A ferramenta ignora um pedido do
            // esquema já em uso, por isso o nome guardado muda antes; ela mesma grava o certo.
            const QString id = m_scheme;
            KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "ColorScheme", u"-"_s);
            run(u"plasma-apply-colorscheme"_s, {id}, tr("O Plasma não conseguiu aplicar as cores."), id);
        }
        return;
    }
    const QColor c = QColor::fromString(color);
    if (!c.isValid())
        return;
    // A ferramenta recalcula as cores, mas não guarda a escolha: sem isto, ela se perderia na próxima
    // troca de tema
    if (!App::check(KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "accentColorFromWallpaper", false)
                    && KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "AccentColor", c)
                    && KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "LastUsedCustomAccentColor", c)))
        return;
    run(u"plasma-apply-colorscheme"_s, {u"--accent-color"_s, c.name()}, tr("O Plasma não conseguiu aplicar a cor."));
}

void Appearance::setBlur(bool on)
{
    if (App::check(KdeConfig::write(u"kwinrc"_s, {u"Plugins"_s}, "blurEnabled", on)))
        Bus::call(effects(), on ? u"loadEffect"_s : u"unloadEffect"_s, {u"blur"_s}, this, [](const Bus::Reply &r) { App::check(r.error); });
    reload();
}

void Appearance::setBlurStrength(int strength)
{
    if (App::check(KdeConfig::write(u"kwinrc"_s, {u"Effect-blur"_s}, "BlurStrength", qBound(1, strength, 15))))
        Bus::call(effects(), u"reconfigureEffect"_s, {u"blur"_s}, this);
    reload();
}

QVariantList Appearance::fontFamilies(bool fixed) const
{
    QVariantList out;
    for (const QString &family : QFontDatabase::families())
        if (!QFontDatabase::isPrivateFamily(family) && (!fixed || QFontDatabase::isFixedPitch(family)))
            out.append(QVariantMap{{u"value"_s, family}, {u"text"_s, family}});
    return out;
}

static void fontsChanged() { Bus::emitSignal(u"/KDEPlatformTheme"_s, u"org.kde.KDEPlatformTheme"_s, u"refreshFonts"_s); }

void Appearance::setFont(const QString &family, int size)
{
    if (!QFontDatabase::hasFamily(family) || size < 7 || size > 20)
        return;
    // As mesmas chaves do módulo de fontes do KDE. A fonte pequena acompanha, dois pontos menor.
    const auto font = [&](int points) { QFont f(family, points); f.setStyleName(u"Regular"_s); return f; };
    const QStringList general{u"General"_s};
    bool ok = true;
    for (const char *key : {"font", "menuFont", "toolBarFont"})
        ok = KdeConfig::write(u"kdeglobals"_s, general, key, font(size)) && ok;
    ok = KdeConfig::write(u"kdeglobals"_s, general, "smallestReadableFont", font(qMax(7, size - 2))) && ok;
    ok = KdeConfig::write(u"kdeglobals"_s, {u"WM"_s}, "activeFont", font(size)) && ok;
    App::check(ok);
    fontsChanged();
    reload();
}

void Appearance::setFixedFont(const QString &family)
{
    if (!QFontDatabase::hasFamily(family))
        return;
    QFont f = KdeConfig::group(u"kdeglobals"_s, {u"General"_s}).readEntry("fixed", QFont(u"Hack"_s, 10));
    f.setFamily(family);
    f.setStyleName(u"Regular"_s);
    App::check(KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "fixed", f));
    fontsChanged();
    reload();
}

// Só na primeira visita à seção: lê pastas de imagens
QVariantList Appearance::wallpapers()
{
    if (m_wallpapersRead)
        return m_wallpapers;
    m_wallpapersRead = true;
    QStringList seen;
    for (const QString &base : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"wallpapers"_s, QStandardPaths::LocateDirectory)) {
        for (const QFileInfo &entry : QDir(base).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot, QDir::Name)) {
            if (seen.contains(entry.fileName()))
                continue;
            QString preview, name = entry.completeBaseName();
            if (entry.isDir()) {
                const QDir images(entry.filePath() + u"/contents/images"_s);
                for (const char *shot : {"screenshot.png", "screenshot.jpg", "screenshot.webp"})
                    if (const QString s = entry.filePath() + u"/contents/"_s + QLatin1StringView(shot); preview.isEmpty() && QFile::exists(s))
                        preview = s;
                if (preview.isEmpty()) {
                    // A menor imagem do pacote basta para a miniatura
                    const QFileInfoList files = images.entryInfoList(QDir::Files, QDir::Size | QDir::Reversed);
                    preview = files.isEmpty() ? QString() : files.first().filePath();
                }
                QFile meta(entry.filePath() + u"/metadata.json"_s);
                if (meta.open(QIODevice::ReadOnly)) {
                    const QString n = QJsonDocument::fromJson(meta.readAll()).object().value("KPlugin"_L1).toObject().value("Name"_L1).toString();
                    if (!n.isEmpty())
                        name = n;
                }
            } else if (QStringList{u"png"_s, u"jpg"_s, u"jpeg"_s, u"webp"_s}.contains(entry.suffix().toLower())) {
                preview = entry.filePath();
            }
            if (preview.isEmpty())
                continue;
            seen.append(entry.fileName());
            m_wallpapers.append(QVariantMap{{u"path"_s, entry.filePath()}, {u"name"_s, name}, {u"preview"_s, QUrl::fromLocalFile(preview).toString(QUrl::FullyEncoded)}});
        }
    }
    return m_wallpapers;
}

void Appearance::setWallpaper(const QString &path)
{
    if (busy())
        return;
    const QFileInfo info(path);
    if (!info.exists() || (info.isFile() && !QImageReader(path).canRead())) {
        App::notify(tr("Este arquivo não é uma imagem que possa ser usada como papel de parede."));
        return;
    }
    ++m_wallpaperRequest;
    ++m_running;
    emit changed();
    const QString file = info.absoluteFilePath();
    Bus::call(shell(), u"setWallpaper"_s, {file}, this, [this, file](const Bus::Reply &r) {
        --m_running;
        if (r.ok() && r.value().toBool()) {
            reload();
        } else if (!qEnvironmentVariableIsSet("PERSPICIO_SHELL_SESSION")
                   && (r.errorName == "org.freedesktop.DBus.Error.ServiceUnknown"_L1
                       || r.errorName == "org.freedesktop.DBus.Error.NameHasNoOwner"_L1)) {
            run(u"plasma-apply-wallpaperimage"_s, {file}, tr("O Plasma não conseguiu trocar o papel de parede."));
        } else {
            App::notify(tr("A Perspicio Shell não conseguiu trocar o papel de parede. Verifique a imagem e a versão da shell."));
            emit changed();
        }
    });
}
