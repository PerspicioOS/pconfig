// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "app.h"

#include "core/bus.h"

#include <QClipboard>
#include <QDBusArgument>
#include <QDBusMetaType>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLibraryInfo>
#include <QLocale>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static App *g_app = nullptr;

// Filtro do portal de arquivos: a(sa(us))
struct PortalPattern { uint kind; QString pattern; };
struct PortalFilter { QString name; QList<PortalPattern> patterns; };
Q_DECLARE_METATYPE(PortalPattern)
Q_DECLARE_METATYPE(PortalFilter)
static QDBusArgument &operator<<(QDBusArgument &a, const PortalPattern &p) { a.beginStructure(); a << p.kind << p.pattern; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, PortalPattern &p) { a.beginStructure(); a >> p.kind >> p.pattern; a.endStructure(); return a; }
static QDBusArgument &operator<<(QDBusArgument &a, const PortalFilter &f) { a.beginStructure(); a << f.name << f.patterns; a.endStructure(); return a; }
static const QDBusArgument &operator>>(const QDBusArgument &a, PortalFilter &f) { a.beginStructure(); a >> f.name >> f.patterns; a.endStructure(); return a; }

App::App(QObject *parent)
    : QObject(parent)
    , m_settings(u"Perspicio"_s, u"PConfig"_s)
    , m_blur(m_settings.value("window/blur", true).toBool())
{
    g_app = this;
}

App::~App() { g_app = nullptr; }

App *App::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(g_app, QJSEngine::CppOwnership);
    return g_app;
}

void App::notify(const QString &message)
{
    if (g_app && !message.isEmpty())
        emit g_app->notified(message);
}

bool App::check(const QString &error)
{
    notify(error);
    return error.isEmpty();
}

bool App::check(bool saved)
{
    if (!saved)
        notify(tr("Não foi possível salvar: esta opção está bloqueada pelo administrador ou o arquivo não pode ser gravado."));
    return saved;
}

QString App::displayName()
{
    // Os mesmos nomes do data/pconfig.desktop
    switch (QLocale().language()) {
    case QLocale::Portuguese: return u"Configurações"_s;
    case QLocale::Spanish: return u"Configuración"_s;
    case QLocale::French: return u"Paramètres"_s;
    case QLocale::German: return u"Einstellungen"_s;
    case QLocale::Italian: return u"Impostazioni"_s;
    default: return u"Settings"_s;
    }
}

void App::setBlur(bool on)
{
    if (m_blur == on)
        return;
    m_blur = on;
    m_settings.setValue("window/blur", on);
    emit blurChanged();
}

bool App::hasModule(const QString &id) const
{
    static const QRegularExpression valid(u"^kcm_[a-zA-Z_]+\\z"_s);
    if (!valid.match(id).hasMatch() || !hasProgram(u"systemsettings"_s))
        return false;
    const QString base = QLibraryInfo::path(QLibraryInfo::PluginsPath) + u"/plasma/kcms/"_s;
    return QFileInfo::exists(base + u"systemsettings/"_s + id + u".so"_s)
        || QFileInfo::exists(base + u"systemsettings_qwidgets/"_s + id + u".so"_s);
}

void App::openModule(const QString &id)
{
    if (!hasModule(id) || !QProcess::startDetached(u"systemsettings"_s, {id}))
        notify(tr("Este módulo do KDE não está instalado."));
}

void App::openSystemSettings()
{
    if (!QProcess::startDetached(u"systemsettings"_s, {}))
        notify(tr("As configurações do KDE não estão instaladas."));
}

bool App::hasProgram(const QString &name) const { return !QStandardPaths::findExecutable(name).isEmpty(); }

void App::launch(const QString &program)
{
    static const QStringList allowed = {u"pstore"_s, u"pulse"_s};
    if (!allowed.contains(program) || !QProcess::startDetached(program, {}))
        notify(tr("%1 não está instalado.").arg(program));
}

void App::copy(const QString &text)
{
    QGuiApplication::clipboard()->setText(text);
    notify(tr("Copiado."));
}

void App::promptReboot()
{
    Bus::call(Bus::session(u"org.kde.LogoutPrompt"_s, u"/LogoutPrompt"_s, u"org.kde.LogoutPrompt"_s), u"promptReboot"_s, {}, this,
              [](const Bus::Reply &r) { check(r.error); });
}

void App::promptLogout()
{
    Bus::call(Bus::session(u"org.kde.LogoutPrompt"_s, u"/LogoutPrompt"_s, u"org.kde.LogoutPrompt"_s), u"promptLogout"_s, {}, this,
              [](const Bus::Reply &r) { check(r.error); });
}

QString App::bytes(qreal value) const
{
    return QLocale().formattedDataSize(qint64(value), value < 1024.0 * 1024 * 1024 ? 0 : 1, QLocale::DataSizeTraditionalFormat);
}

void App::pickImage(const QString &title, const QString &purpose)
{
    if (!m_pickHandle.isEmpty())
        return;         // já há uma janela aberta
    qDBusRegisterMetaType<PortalPattern>();
    qDBusRegisterMetaType<QList<PortalPattern>>();
    qDBusRegisterMetaType<PortalFilter>();
    qDBusRegisterMetaType<QList<PortalFilter>>();
    const QString service = u"org.freedesktop.portal.Desktop"_s;
    QDBusConnection bus = QDBusConnection::sessionBus();
    static int serial = 0;
    const QString token = u"pconfig%1"_s.arg(++serial);
    m_pickPurpose = purpose;
    m_pickHandle = u"/org/freedesktop/portal/desktop/request/"_s + bus.baseService().mid(1).replace(u'.', u'_') + u'/' + token;
    bus.connect(service, m_pickHandle, u"org.freedesktop.portal.Request"_s, u"Response"_s, this, SLOT(onPicked(uint,QVariantMap)));
    const QVariantMap options{{u"handle_token"_s, token}, {u"modal"_s, true},
                              {u"filters"_s, QVariant::fromValue(QList<PortalFilter>{{tr("Imagens"), {{1, u"image/*"_s}}}})}};
    Bus::call(Bus::session(service, u"/org/freedesktop/portal/desktop"_s, u"org.freedesktop.portal.FileChooser"_s), u"OpenFile"_s,
              {QString(), title, options}, this, [this](const Bus::Reply &r) {
        if (!check(r.error))
            onPicked(2, {});
    });
}

void App::onPicked(uint response, const QVariantMap &results)
{
    QDBusConnection::sessionBus().disconnect(u"org.freedesktop.portal.Desktop"_s, m_pickHandle, u"org.freedesktop.portal.Request"_s, u"Response"_s,
                                             this, SLOT(onPicked(uint,QVariantMap)));
    m_pickHandle.clear();
    const QString path = QUrl(Bus::plain(results.value(u"uris"_s)).toStringList().value(0)).toLocalFile();
    if (response == 0 && !path.isEmpty())
        emit imagePicked(m_pickPurpose, path);
}
