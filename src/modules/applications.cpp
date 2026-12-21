// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "applications.h"

#include "app/app.h"
#include "core/kdeconfig.h"

#include <KApplicationTrader>
#include <KService>
#include <QDir>
#include <QProcess>
#include <QStandardPaths>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace {
struct Kind { QString key, label; QStringList types; };
const QList<Kind> &kinds()
{
    // O primeiro tipo decide quais aplicativos aparecem; os demais só mudam se o escolhido os abre
    static const QList<Kind> list = {
        {u"browser"_s, Applications::tr("Navegador de internet"), {u"x-scheme-handler/https"_s, u"x-scheme-handler/http"_s, u"text/html"_s, u"application/xhtml+xml"_s}},
        {u"mail"_s, Applications::tr("E-mail"), {u"x-scheme-handler/mailto"_s}},
        {u"files"_s, Applications::tr("Gerenciador de arquivos"), {u"inode/directory"_s}},
        {u"text"_s, Applications::tr("Editor de texto"), {u"text/plain"_s}},
        {u"image"_s, Applications::tr("Imagens"), {u"image/png"_s, u"image/jpeg"_s, u"image/webp"_s, u"image/gif"_s, u"image/bmp"_s, u"image/avif"_s, u"image/heif"_s, u"image/tiff"_s, u"image/svg+xml"_s}},
        {u"audio"_s, Applications::tr("Música"), {u"audio/mpeg"_s, u"audio/flac"_s, u"audio/ogg"_s, u"audio/x-vorbis+ogg"_s, u"audio/x-opus+ogg"_s, u"audio/mp4"_s, u"audio/aac"_s, u"audio/x-wav"_s, u"audio/vnd.wave"_s}},
        {u"video"_s, Applications::tr("Vídeos"), {u"video/mp4"_s, u"video/x-matroska"_s, u"video/webm"_s, u"video/x-msvideo"_s, u"video/vnd.avi"_s, u"video/quicktime"_s, u"video/mpeg"_s, u"video/ogg"_s}},
        {u"pdf"_s, Applications::tr("Documentos PDF"), {u"application/pdf"_s}},
        {u"archive"_s, Applications::tr("Arquivos compactados"), {u"application/zip"_s, u"application/x-7z-compressed"_s, u"application/x-tar"_s, u"application/x-compressed-tar"_s, u"application/x-xz-compressed-tar"_s, u"application/x-bzip-compressed-tar"_s, u"application/vnd.rar"_s, u"application/gzip"_s}},
    };
    return list;
}
QString autostartDir() { return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/autostart"_s; }
bool validFile(const QString &file) { return file.endsWith(".desktop"_L1) && !file.contains(u'/') && !file.startsWith(u'.'); }
QString systemEntry(const QString &file)
{
    for (const QString &dir : QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation).mid(1))
        if (const QString path = dir + u"/autostart/"_s + file; QFile::exists(path))
            return path;
    return {};
}
}

Applications::Applications(QObject *parent)
    : QObject(parent)
{
    readDefaults();
    readAutostart();
}

void Applications::readDefaults()
{
    m_defaults.clear();
    const auto options = [](const KService::List &services) {
        QVariantList out;
        QStringList seen;
        for (const KService::Ptr &s : services) {
            if (seen.contains(s->storageId()))
                continue;
            seen.append(s->storageId());
            out.append(QVariantMap{{u"value"_s, s->storageId()}, {u"text"_s, s->name()}});
        }
        return out;
    };
    for (const Kind &k : kinds()) {
        const KService::Ptr current = KApplicationTrader::preferredService(k.types.first());
        m_defaults.append(QVariantMap{{u"key"_s, k.key}, {u"label"_s, k.label}, {u"value"_s, current ? current->storageId() : QString()},
                                      {u"options"_s, options(KApplicationTrader::queryByMimeType(k.types.first()))}});
    }
    // O terminal não é um tipo de arquivo: o Plasma o guarda no kdeglobals
    const KService::List terminals = KApplicationTrader::query([](const KService::Ptr &s) { return s->categories().contains(u"TerminalEmulator"_s); });
    QString terminal = KdeConfig::group(u"kdeglobals"_s, {u"General"_s}).readEntry("TerminalService", u"org.kde.konsole.desktop"_s);
    if (!KService::serviceByStorageId(terminal))
        terminal.clear();
    m_defaults.append(QVariantMap{{u"key"_s, u"terminal"_s}, {u"label"_s, tr("Terminal")}, {u"value"_s, terminal}, {u"options"_s, options(terminals)}});
    emit defaultsChanged();
}

void Applications::setDefault(const QString &key, const QString &app)
{
    const KService::Ptr service = KService::serviceByStorageId(app);
    if (!service)
        return;
    if (key == "terminal"_L1) {
        App::check(KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "TerminalApplication", service->exec())
                   && KdeConfig::write(u"kdeglobals"_s, {u"General"_s}, "TerminalService", service->storageId()));
    } else {
        for (const Kind &k : kinds()) {
            if (k.key != key)
                continue;
            for (const QString &type : k.types)
                if (service->hasMimeType(type))
                    KApplicationTrader::setPreferredService(type, service);
        }
    }
    // O banco do KDE demora um instante para se refazer: até lá, a lista mostra a escolha já gravada
    for (QVariant &v : m_defaults) {
        QVariantMap m = v.toMap();
        if (m.value(u"key"_s) == key)
            m[u"value"_s] = service->storageId();
        v = m;
    }
    emit defaultsChanged();
    QProcess rebuild;
    rebuild.setProgram(u"kbuildsycoca6"_s);
    rebuild.setStandardOutputFile(QProcess::nullDevice());
    rebuild.setStandardErrorFile(QProcess::nullDevice());
    rebuild.startDetached();
}

QVariantList Applications::installed() const
{
    QVariantList out;
    for (const KService::Ptr &s : KApplicationTrader::query([](const KService::Ptr &s) { return !s->noDisplay() && s->showInCurrentDesktop(); }))
        out.append(QVariantMap{{u"value"_s, s->storageId()}, {u"text"_s, s->name()}});
    std::sort(out.begin(), out.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(u"text"_s).toString().localeAwareCompare(b.toMap().value(u"text"_s).toString()) < 0;
    });
    return out;
}

void Applications::readAutostart()
{
    m_autostart.clear();
    QStringList seen;
    for (const QString &base : QStandardPaths::standardLocations(QStandardPaths::GenericConfigLocation)) {
        for (const QString &file : QDir(base + u"/autostart"_s).entryList({u"*.desktop"_s}, QDir::Files, QDir::Name)) {
            if (seen.contains(file))
                continue;       // a cópia do usuário vale sobre a do sistema
            seen.append(file);
            const QString path = base + u"/autostart/"_s + file;
            const KConfig config(path, KConfig::SimpleConfig);
            const KConfigGroup g = config.group(u"Desktop Entry"_s);
            const QStringList only = g.readXdgListEntry("OnlyShowIn"), never = g.readXdgListEntry("NotShowIn");
            // Fora: o que não é do Plasma e as peças internas dele, que não devem ser desligadas aqui
            if ((!only.isEmpty() && !only.contains(u"KDE"_s)) || never.contains(u"KDE"_s) || g.readEntry("NoDisplay", false)
                || g.hasKey("X-KDE-autostart-phase") || g.hasKey("X-systemd-skip"))
                continue;
            m_autostart.append(QVariantMap{{u"file"_s, file}, {u"name"_s, g.readEntry("Name", file.chopped(8))}, {u"comment"_s, g.readEntry("Comment")},
                                           {u"enabled"_s, !g.readEntry("Hidden", false)}, {u"system"_s, !systemEntry(file).isEmpty()}});
        }
    }
    std::sort(m_autostart.begin(), m_autostart.end(), [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(u"name"_s).toString().localeAwareCompare(b.toMap().value(u"name"_s).toString()) < 0;
    });
    emit autostartChanged();
}

void Applications::addAutostart(const QString &app)
{
    const KService::Ptr service = KService::serviceByStorageId(app);
    if (!service)
        return;
    const QString source = QDir::isAbsolutePath(service->entryPath()) ? service->entryPath()
                         : QStandardPaths::locate(QStandardPaths::ApplicationsLocation, service->entryPath());
    const QString target = autostartDir() + u'/' + QFileInfo(source).fileName();
    if (QFile::exists(target)) {
        setAutostart(QFileInfo(target).fileName(), true);
        return;
    }
    if (source.isEmpty() || !QDir().mkpath(autostartDir()) || !QFile::copy(source, target)) {
        App::notify(tr("Não foi possível adicionar este aplicativo."));
        return;
    }
    QFile::setPermissions(target, QFile::ReadOwner | QFile::WriteOwner);
    readAutostart();
}

void Applications::setAutostart(const QString &file, bool enabled)
{
    if (!validFile(file))
        return;
    const QString path = autostartDir() + u'/' + file;
    if (!QFile::exists(path)) {
        // Entrada do sistema: uma cópia do usuário com "Hidden" a substitui, sem mexer em /etc
        const QString source = systemEntry(file);
        if (source.isEmpty() || !QDir().mkpath(autostartDir()) || !QFile::copy(source, path)) {
            App::check(false);
            return;
        }
        QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner);
    }
    KConfig config(path, KConfig::SimpleConfig);
    KConfigGroup g = config.group(u"Desktop Entry"_s);
    if (enabled)
        g.deleteEntry("Hidden");
    else
        g.writeEntry("Hidden", true);
    App::check(config.sync());
    readAutostart();
}

void Applications::removeAutostart(const QString &file)
{
    if (!validFile(file) || !systemEntry(file).isEmpty())
        return;
    const QString path = autostartDir() + u'/' + file;
    // Alguns aplicativos criam aqui um atalho para o próprio arquivo: só o atalho sai
    const bool ok = QFileInfo(path).isSymLink() ? QFile::remove(path) : QFile::moveToTrash(path);
    if (!ok)
        App::notify(tr("Não foi possível remover."));
    readAutostart();
}
