// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "power.h"

#include "app/app.h"
#include "core/bus.h"
#include "core/kdeconfig.h"

using namespace Qt::StringLiterals;

static const QString kUPower = u"org.freedesktop.UPower"_s;
static const QString kDisplayDevice = u"/org/freedesktop/UPower/devices/DisplayDevice"_s;
static const QString kRc = u"powerdevilrc"_s;

Power::Power(QObject *parent)
    : QObject(parent)
{
    const QDBusConnection bus = QDBusConnection::systemBus();
    Bus::watchProperties(bus, kUPower, kDisplayDevice, this, SLOT(readBattery()));
    readBattery();
    // Saúde da bateria: vem de cada bateria, não do resumo
    Bus::call(Bus::system(kUPower, u"/org/freedesktop/UPower"_s, kUPower), u"EnumerateDevices"_s, {}, this, [this](const Bus::Reply &r) {
        for (const QString &path : r.value().toStringList())
            Bus::getAll(Bus::system(kUPower, path, u"org.freedesktop.UPower.Device"_s), this, [this](const QVariantMap &p, bool) {
                if (p.value(u"Type"_s).toUInt() != 2 || !p.value(u"PowerSupply"_s).toBool())
                    return;
                const int capacity = qRound(p.value(u"Capacity"_s).toDouble());
                if (capacity > 0 && capacity <= 100)
                    m_health = m_health < 0 ? capacity : qMin(m_health, capacity);
                emit batteryChanged();
            });
    });
    Bus::getAll(Bus::system(kUPower, u"/org/freedesktop/UPower"_s, kUPower), this, [this](const QVariantMap &p, bool) {
        m_hasLid = p.value(u"LidIsPresent"_s).toBool();
        emit settingsChanged();
    });
    Bus::call(Bus::system(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s), u"CanSuspend"_s, {}, this,
              [this](const Bus::Reply &r) {
        m_canSuspend = r.ok() && r.value().toString() != "no"_L1 && r.value().toString() != "na"_L1;
        emit settingsChanged();
    });
    Bus::get(Bus::system(u"org.freedesktop.systemd1"_s, u"/org/freedesktop/systemd1"_s, u"org.freedesktop.systemd1.Manager"_s), u"Virtualization"_s, this,
             [this](const QVariant &v) { m_virtual = !v.toString().isEmpty(); emit settingsChanged(); });

    // O nome antigo ainda é o que algumas versões oferecem
    m_profileService = u"org.freedesktop.UPower.PowerProfiles"_s;
    m_profilePath = u"/org/freedesktop/UPower/PowerProfiles"_s;
    Bus::getAll(Bus::system(m_profileService, m_profilePath, m_profileService), this, [this](const QVariantMap &, bool ok) {
        if (!ok) {
            m_profileService = u"net.hadess.PowerProfiles"_s;
            m_profilePath = u"/net/hadess/PowerProfiles"_s;
        }
        Bus::watchProperties(QDBusConnection::systemBus(), m_profileService, m_profilePath, this, SLOT(readProfile()));
        readProfile();
    });
}

void Power::readBattery()
{
    Bus::getAll(Bus::system(kUPower, kDisplayDevice, u"org.freedesktop.UPower.Device"_s), this, [this](const QVariantMap &p, bool ok) {
        m_loaded = true;
        m_hasBattery = ok && p.value(u"IsPresent"_s).toBool() && p.value(u"Type"_s).toUInt() == 2;
        m_percentage = qRound(p.value(u"Percentage"_s).toDouble());
        const auto duration = [](qint64 s) {
            const qint64 h = s / 3600, m = (s % 3600) / 60;
            return h > 0 ? tr("%1 h %2 min").arg(h).arg(m) : tr("%1 min").arg(m);
        };
        const qint64 empty = p.value(u"TimeToEmpty"_s).toLongLong(), full = p.value(u"TimeToFull"_s).toLongLong();
        switch (p.value(u"State"_s).toUInt()) {
        case 1: m_batteryStatus = full > 0 ? tr("Carregando, faltam %1").arg(duration(full)) : tr("Carregando"); break;
        case 2: m_batteryStatus = empty > 0 ? tr("Em uso, restam %1").arg(duration(empty)) : tr("Em uso"); break;
        case 3: m_batteryStatus = tr("Vazia"); break;
        case 4: m_batteryStatus = tr("Carga completa"); break;
        case 5: m_batteryStatus = tr("Na tomada, sem carregar"); break;
        default: m_batteryStatus = tr("Estado não informado");
        }
        emit batteryChanged();
    });
}

void Power::readProfile()
{
    Bus::getAll(Bus::system(m_profileService, m_profilePath, m_profileService), this, [this](const QVariantMap &p, bool ok) {
        m_profiles.clear();
        m_profile = p.value(u"ActiveProfile"_s).toString();
        if (ok)
            for (const QVariant &v : p.value(u"Profiles"_s).toList())
                m_profiles.append(v.toMap().value(u"Profile"_s).toString());
        emit profileChanged();
    });
}

void Power::setProfile(const QString &profile)
{
    if (m_profiles.contains(profile))
        Bus::set(Bus::system(m_profileService, m_profilePath, m_profileService), u"ActiveProfile"_s, profile, this, [this](const Bus::Reply &r) {
            App::check(r.error);
            readProfile();
        }, true);
}

// Mesmos valores padrão do PowerDevil 6.3 (powerdevilsettingsdefaults.cpp)
QVariantMap Power::read(QStringView sourceView) const
{
    const QString source = sourceView.toString();
    const bool ac = source == "AC"_L1;
    const KConfigGroup display = KdeConfig::group(kRc, {source, u"Display"_s});
    const KConfigGroup suspend = KdeConfig::group(kRc, {source, u"SuspendAndShutdown"_s});
    const bool sleeps = m_canSuspend && !m_virtual;
    return {{u"screenOff"_s, display.readEntry("TurnOffDisplayWhenIdle", true) ? display.readEntry("TurnOffDisplayIdleTimeoutSec", ac ? 600 : 300) : 0},
            {u"suspend"_s, suspend.readEntry("AutoSuspendAction", sleeps ? 1 : 0) != 0 ? suspend.readEntry("AutoSuspendIdleTimeoutSec", ac ? 900 : 600) : 0},
            {u"lid"_s, suspend.readEntry("LidAction", m_virtual ? 0 : m_canSuspend ? 1 : 64)}};
}

void Power::applied(bool ok)
{
    App::check(ok);
    Bus::call(Bus::session(u"org.kde.Solid.PowerManagement"_s, u"/org/kde/Solid/PowerManagement"_s, u"org.kde.Solid.PowerManagement"_s),
              u"refreshStatus"_s, {}, this);
    emit settingsChanged();
}

static bool validSource(const QString &s) { return s == "AC"_L1 || s == "Battery"_L1; }

void Power::setScreenOff(const QString &source, int seconds)
{
    if (!validSource(source))
        return;
    const QStringList g{source, u"Display"_s};
    bool ok = KdeConfig::write(kRc, g, "TurnOffDisplayWhenIdle", seconds > 0);
    if (seconds > 0)
        ok = KdeConfig::write(kRc, g, "TurnOffDisplayIdleTimeoutSec", qMax(30, seconds)) && ok;
    applied(ok);
}

void Power::setSuspend(const QString &source, int seconds)
{
    if (!validSource(source))
        return;
    const QStringList g{source, u"SuspendAndShutdown"_s};
    // Quem escolheu hibernar ou desligar nas opções avançadas continua com essa ação
    const int current = KdeConfig::group(kRc, g).readEntry("AutoSuspendAction", 1);
    bool ok = KdeConfig::write(kRc, g, "AutoSuspendAction", seconds > 0 ? (current ? current : 1) : 0);
    if (seconds > 0)
        ok = KdeConfig::write(kRc, g, "AutoSuspendIdleTimeoutSec", qMax(60, seconds)) && ok;
    applied(ok);
}

void Power::setLid(const QString &source, int action)
{
    if (validSource(source) && (action == 0 || action == 1 || action == 32 || action == 64))
        applied(KdeConfig::write(kRc, {source, u"SuspendAndShutdown"_s}, "LidAction", action));
}
