// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "privacy.h"

#include "app/app.h"
#include "core/bus.h"
#include "core/kdeconfig.h"

#include <KService>
#include <QFile>
#include <QStandardPaths>

using namespace Qt::StringLiterals;

static const QString kScoring = u"Plugin-org.kde.ActivityManager.Resources.Scoring"_s;
static Bus::Target store()
{
    return Bus::session(u"org.freedesktop.impl.portal.PermissionStore"_s, u"/org/freedesktop/impl/portal/PermissionStore"_s,
                        u"org.freedesktop.impl.portal.PermissionStore"_s);
}

Privacy::Privacy(QObject *parent)
    : QObject(parent)
{
    for (const char *file : {"kactivitymanagerdrc", "kactivitymanagerd-pluginsrc", "kscreenlockerrc", "PlasmaUserFeedback"})
        KdeConfig::refresh(QLatin1StringView(file));
    readPermissions();
}

bool Privacy::rememberHistory() const
{
    // 2 = não lembrar de nenhum aplicativo
    return KdeConfig::group(u"kactivitymanagerd-pluginsrc"_s, {kScoring}).readEntry("what-to-remember", 0) != 2
        && KdeConfig::group(u"kactivitymanagerdrc"_s, {u"Plugins"_s}).readEntry("org.kde.ActivityManager.ResourceScoringEnabled", true);
}

void Privacy::setRememberHistory(bool on)
{
    App::check(KdeConfig::write(u"kactivitymanagerd-pluginsrc"_s, {kScoring}, "what-to-remember", on ? 0 : 2)
               && KdeConfig::write(u"kactivitymanagerdrc"_s, {u"Plugins"_s}, "org.kde.ActivityManager.ResourceScoringEnabled", on)
               && KdeConfig::write(u"kdeglobals"_s, {u"RecentDocuments"_s}, "UseRecent", on));
    emit changed();
}

void Privacy::clearHistory()
{
    const QString recent = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation) + u"/recently-used.xbel"_s;
    const bool removed = !QFile::exists(recent) || QFile::remove(recent);
    Bus::call(Bus::session(u"org.kde.ActivityManager"_s, u"/ActivityManager/Resources/Scoring"_s, u"org.kde.ActivityManager.ResourcesScoring"_s),
              u"DeleteRecentStats"_s, {QString(), 0, u"everything"_s}, this, [removed](const Bus::Reply &r) {
        if (App::check(r.error))
            App::notify(removed ? tr("Histórico apagado.") : tr("A lista de arquivos recentes não pôde ser apagada."));
    });
}

static KConfigGroup locker() { return KdeConfig::group(u"kscreenlockerrc"_s, {u"Daemon"_s}); }
bool Privacy::autoLock() const { return locker().readEntry("Autolock", true); }
int Privacy::lockMinutes() const { return qMax(1, qRound(locker().readEntry("Timeout", 5.0))); }
bool Privacy::lockOnResume() const { return locker().readEntry("LockOnResume", true); }

void Privacy::lockApplied(bool ok)
{
    App::check(ok);
    // Faz o bloqueio de tela, que já está em execução, reler a configuração
    Bus::call(Bus::session(u"org.kde.screensaver"_s, u"/ScreenSaver"_s, u"org.kde.screensaver"_s), u"configure"_s, {}, this);
    emit changed();
}

void Privacy::setAutoLock(int minutes)
{
    bool ok = KdeConfig::write(u"kscreenlockerrc"_s, {u"Daemon"_s}, "Autolock", minutes > 0);
    if (minutes > 0)
        ok = KdeConfig::write(u"kscreenlockerrc"_s, {u"Daemon"_s}, "Timeout", minutes) && ok;
    lockApplied(ok);
}

void Privacy::setLockOnResume(bool on) { lockApplied(KdeConfig::write(u"kscreenlockerrc"_s, {u"Daemon"_s}, "LockOnResume", on)); }

bool Privacy::feedback() const { return KdeConfig::group(u"PlasmaUserFeedback"_s, {u"Global"_s}).readEntry("FeedbackLevel", 0) > 0; }

void Privacy::disableFeedback()
{
    App::check(KdeConfig::write(u"PlasmaUserFeedback"_s, {u"Global"_s}, "FeedbackLevel", 0));
    emit changed();
}

void Privacy::readPermissions()
{
    m_permissions.clear();
    const QList<QPair<QString, QString>> tables = {{u"devices"_s, u"camera"_s}, {u"devices"_s, u"microphone"_s}, {u"devices"_s, u"speakers"_s},
                                                   {u"location"_s, u"location"_s}, {u"screenshot"_s, u"screenshot"_s}, {u"background"_s, u"background"_s},
                                                   {u"notifications"_s, u"notification"_s}};
    const QHash<QString, QString> labels = {{u"camera"_s, tr("Câmera")}, {u"microphone"_s, tr("Microfone")}, {u"speakers"_s, tr("Som")},
                                            {u"location"_s, tr("Localização")}, {u"screenshot"_s, tr("Captura de tela")},
                                            {u"background"_s, tr("Segundo plano")}, {u"notification"_s, tr("Notificações")}};
    for (const auto &[table, id] : tables) {
        Bus::call(store(), u"Lookup"_s, {table, id}, this, [this, table = table, id = id, what = labels.value(id)](const Bus::Reply &r) {
            // "Não encontrado" quer dizer apenas que nenhum aplicativo pediu
            m_available = m_available || r.ok() || r.errorName.contains("NotFound"_L1);
            const QVariantMap apps = r.value().toMap();
            for (auto it = apps.cbegin(); it != apps.cend(); ++it) {
                const QStringList values = it.value().toStringList();
                const KService::Ptr service = it.key().isEmpty() ? KService::Ptr() : KService::serviceByDesktopName(it.key());
                m_permissions.append(QVariantMap{{u"table"_s, table}, {u"id"_s, id}, {u"app"_s, it.key()}, {u"what"_s, what},
                    {u"name"_s, service ? service->name() : it.key().isEmpty() ? tr("Aplicativos do sistema (DEB)") : it.key()},
                    {u"allowed"_s, !values.contains(u"no"_s) && values.value(0) != "NONE"_L1}});
            }
            emit permissionsChanged();
        });
    }
}

void Privacy::forgetPermission(const QString &table, const QString &id, const QString &app)
{
    Bus::call(store(), u"DeletePermission"_s, {table, id, app}, this, [this](const Bus::Reply &r) {
        App::check(r.error);
        readPermissions();
    });
}
