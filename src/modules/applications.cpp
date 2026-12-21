// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "applications.h"

#include "app/app.h"
#include "core/kdeconfig.h"

#include <KApplicationTrader>
#include <KService>
#include <KSycoca>
#include <QDir>
#include <QHash>
#include <QProcess>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>

using namespace Qt::StringLiterals;

namespace {
struct Kind
{
    QString key, label;
    QStringList types;      // o primeiro decide quais aplicativos aparecem
    QString family;         // "image/": os outros formatos da família que o aplicativo declara
};
const QList<Kind> &kinds()
{
    static const QList<Kind> list = {
        {u"browser"_s, Applications::tr("Navegador de internet"), {u"x-scheme-handler/https"_s, u"x-scheme-handler/http"_s, u"text/html"_s, u"application/xhtml+xml"_s}, {}},
        {u"mail"_s, Applications::tr("E-mail"), {u"x-scheme-handler/mailto"_s}, {}},
        {u"files"_s, Applications::tr("Gerenciador de arquivos"), {u"inode/directory"_s}, {}},
        {u"text"_s, Applications::tr("Editor de texto"), {u"text/plain"_s}, u"text/"_s},
        {u"image"_s, Applications::tr("Imagens"), {u"image/png"_s, u"image/jpeg"_s, u"image/webp"_s, u"image/gif"_s, u"image/bmp"_s, u"image/tiff"_s, u"image/svg+xml"_s}, u"image/"_s},
        {u"audio"_s, Applications::tr("Música"), {u"audio/mpeg"_s, u"audio/flac"_s, u"audio/x-vorbis+ogg"_s, u"audio/x-opus+ogg"_s, u"audio/mp4"_s, u"audio/x-wav"_s}, u"audio/"_s},
        {u"video"_s, Applications::tr("Vídeos"), {u"video/mp4"_s, u"video/x-matroska"_s, u"video/webm"_s, u"video/x-msvideo"_s, u"video/quicktime"_s}, u"video/"_s},
        {u"pdf"_s, Applications::tr("Documentos PDF"), {u"application/pdf"_s}, {}},
        {u"archive"_s, Applications::tr("Arquivos compactados"), {u"application/zip"_s, u"application/x-7z-compressed"_s, u"application/x-tar"_s, u"application/x-compressed-tar"_s, u"application/x-xz-compressed-tar"_s, u"application/x-bzip-compressed-tar"_s, u"application/x-bzip2-compressed-tar"_s, u"application/vnd.rar"_s, u"application/gzip"_s, u"application/x-xz"_s, u"application/x-bzip2"_s}, {}},
    };
    return list;
}

// PImage, PText e PMedia substituíram o Iris, o Textus e o Audire. Os pacotes novos mantêm um atalho oculto
// com o nome antigo, e a preferência de quem já usava pode apontar para ele: é o mesmo aplicativo.
KService::Ptr current(const KService::Ptr &service)
{
    static const QHash<QString, QString> renamed = {{u"iris.desktop"_s, u"pimage.desktop"_s}, {u"textus.desktop"_s, u"ptext.desktop"_s}, {u"audire.desktop"_s, u"pmedia.desktop"_s}};
    if (service && renamed.contains(service->storageId()))
        if (const KService::Ptr now = KService::serviceByStorageId(renamed.value(service->storageId())))
            return now;
    return service;
}
KService::Ptr preferred(const QString &type) { return current(KApplicationTrader::preferredService(type)); }
// Escolher um aplicativo desfaz uma remoção antiga dele em [Removed Associations] para os mesmos formatos
void allow(const QStringList &types, const QString &app)
{
    KConfig config(u"mimeapps.list"_s, KConfig::NoGlobals, QStandardPaths::GenericConfigLocation);
    KConfigGroup removed = config.group(u"Removed Associations"_s);
    for (const QString &type : types) {
        QStringList apps = removed.readXdgListEntry(type);
        if (!apps.removeAll(app))
            continue;
        if (apps.isEmpty())
            removed.deleteEntry(type);
        else
            removed.writeXdgListEntry(type, apps);
    }
    config.sync();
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
    // Só o que aparece no menu; o que está em uso entra sempre, mesmo escondido
    const auto options = [](const KService::List &services, const KService::Ptr &inUse) {
        QVariantList out;
        QStringList seen;
        const auto add = [&](const KService::Ptr &s) {
            if (seen.contains(s->storageId()))
                return;
            seen.append(s->storageId());
            out.append(QVariantMap{{u"value"_s, s->storageId()}, {u"text"_s, s->name()}});
        };
        for (const KService::Ptr &s : services)
            if (const KService::Ptr now = current(s); !now->noDisplay())
                add(now);
        if (inUse)
            add(inUse);
        return out;
    };
    for (const Kind &k : kinds()) {
        const KService::Ptr inUse = preferred(k.types.first());
        // Formatos que a pessoa deixou com outro aplicativo ("Abrir com", no Fine ou no KDE)
        QStringList others;
        for (const QString &type : k.types)
            if (const KService::Ptr s = preferred(type); s && inUse && s->storageId() != inUse->storageId() && !others.contains(s->name()))
                others.append(s->name());
        m_defaults.append(QVariantMap{{u"key"_s, k.key}, {u"label"_s, k.label}, {u"value"_s, inUse ? inUse->storageId() : QString()},
                                      {u"others"_s, others.join(u", "_s)}, {u"options"_s, options(KApplicationTrader::queryByMimeType(k.types.first()), inUse)}});
    }
    // O terminal não é um tipo de arquivo: o Plasma o guarda no kdeglobals
    const KService::List terminals = KApplicationTrader::query([](const KService::Ptr &s) { return s->categories().contains(u"TerminalEmulator"_s); });
    QString terminal = KdeConfig::group(u"kdeglobals"_s, {u"General"_s}).readEntry("TerminalService", u"org.kde.konsole.desktop"_s);
    const KService::Ptr terminalService = KService::serviceByStorageId(terminal);
    if (!terminalService)
        terminal.clear();
    m_defaults.append(QVariantMap{{u"key"_s, u"terminal"_s}, {u"label"_s, tr("Terminal")}, {u"value"_s, terminal}, {u"options"_s, options(terminals, terminalService)}});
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
            const KService::Ptr before = preferred(k.types.first());
            const QStringList types = typesFor(k.types, k.family, service->mimeTypes(), [&](const QString &type) {
                const KService::Ptr s = preferred(type);
                return !s || (before && s->storageId() == before->storageId());
            });
            allow(types, service->storageId());
            for (const QString &type : types)
                KApplicationTrader::setPreferredService(type, service);     // [Default Applications] do mimeapps.list da pessoa
        }
    }
    for (QVariant &v : m_defaults) {
        QVariantMap m = v.toMap();
        if (m.value(u"key"_s) == key) {
            m[u"value"_s] = app;
            v = m;
        }
    }
    emit defaultsChanged();
    // Refaz o banco do KDE e mostra o que passou a valer de fato, não o que foi pedido. O KSycoca só
    // procura um banco novo de 1,5 em 1,5 segundo: ler antes disso traria a escolha anterior
    auto *rebuild = new QProcess(this);
    rebuild->setStandardOutputFile(QProcess::nullDevice());
    rebuild->setStandardErrorFile(QProcess::nullDevice());
    const auto done = [this, rebuild, key, app, serial = ++m_serial] {
        rebuild->deleteLater();
        QTimer::singleShot(1600, this, [this, key, app, serial] {
            if (serial != m_serial)
                return;         // já houve outra escolha
            KSycoca::self()->ensureCacheValid();
            readDefaults();
            for (const QVariant &v : std::as_const(m_defaults))
                if (v.toMap().value(u"key"_s) == key && v.toMap().value(u"value"_s) != app)
                    App::notify(tr("A escolha foi salva, mas outra configuração do sistema tem prioridade sobre ela."));
        });
    };
    connect(rebuild, &QProcess::finished, this, done);
    connect(rebuild, &QProcess::errorOccurred, this, [done](QProcess::ProcessError e) { if (e == QProcess::FailedToStart) done(); });
    rebuild->start(u"kbuildsycoca6"_s, {});
}

QStringList Applications::typesFor(const QStringList &main, const QString &family, const QStringList &supported,
                                   const std::function<bool(const QString &)> &followsMain)
{
    QStringList out;
    for (const QString &type : main)
        if (supported.contains(type))
            out.append(type);
    if (family.isEmpty())
        return out;
    for (const QString &type : supported)
        // Páginas da internet são do navegador, embora sejam texto
        if (type.startsWith(family) && !out.contains(type) && type != "text/html"_L1 && followsMain(type))
            out.append(type);
    return out;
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
