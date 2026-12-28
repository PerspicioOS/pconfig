// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "power.h"

#include "app/app.h"
#include "core/bus.h"
#include "core/kdeconfig.h"

#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;

static const QString kUPower = u"org.freedesktop.UPower"_s;
static const QString kDisplayDevice = u"/org/freedesktop/UPower/devices/DisplayDevice"_s;
static const QString kRc = u"powerdevilrc"_s;

Power::Power(QObject *parent)
    : QObject(parent)
{
    // Cada leitura do UPower chega como vários avisos seguidos (bateria, tomada, resumo): uma releitura basta
    m_batteryTimer.setSingleShot(true);
    m_batteryTimer.setInterval(150);
    connect(&m_batteryTimer, &QTimer::timeout, this, [this] { readBattery(); readDevices(); });
    QDBusConnection bus = QDBusConnection::systemBus();
    Bus::watchProperties(bus, kUPower, {}, this, SLOT(batteryEvent()));
    for (const QString &signal : {u"DeviceAdded"_s, u"DeviceRemoved"_s})
        bus.connect(kUPower, u"/org/freedesktop/UPower"_s, kUPower, signal, this, SLOT(batteryEvent()));
    readBattery();
    readDevices();
    Bus::getAll(Bus::system(kUPower, u"/org/freedesktop/UPower"_s, kUPower), this, [this](const QVariantMap &p, bool) {
        m_hasLid = p.value(u"LidIsPresent"_s).toBool();
        emit settingsChanged();
    });
    const auto ask = [this](const QString &method, bool *target) {
        Bus::call(Bus::system(u"org.freedesktop.login1"_s, u"/org/freedesktop/login1"_s, u"org.freedesktop.login1.Manager"_s), method, {}, this,
                  [this, target](const Bus::Reply &r) {
            const QString answer = r.value().toString();
            *target = r.ok() && (answer == "yes"_L1 || answer == "challenge"_L1);
            emit settingsChanged();
        });
    };
    ask(u"CanSuspend"_s, &m_canSuspend);
    ask(u"CanHibernate"_s, &m_canHibernate);
    ask(u"CanHybridSleep"_s, &m_canHybrid);
    ask(u"CanSuspendThenHibernate"_s, &m_canDelay);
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

void Power::batteryEvent()
{
    if (!m_batteryTimer.isActive())
        m_batteryTimer.start();
}

// Saúde e limite de carga vêm de cada bateria, não do resumo. Aqui também aparecem mouse, fone, etc.
void Power::readDevices()
{
    struct Found
    {
        qsizetype pending = 0;
        int health = -1, start = 0, end = 0;
        bool enabled = true;
        QStringList limited;
        QVariantList peripherals;
    };
    const quint64 request = ++m_devicesRequest;
    Bus::call(Bus::system(kUPower, u"/org/freedesktop/UPower"_s, kUPower), u"EnumerateDevices"_s, {}, this, [this, request](const Bus::Reply &r) {
        const auto found = std::make_shared<Found>();
        const auto finish = [this, request, found] {
            if (request != m_devicesRequest)
                return;
            m_health = found->health;
            m_limited = found->limited;
            const bool supported = !m_limited.isEmpty();
            m_chargeLimit = {{u"supported"_s, supported}, {u"enabled"_s, supported && found->enabled}, {u"start"_s, found->start}, {u"end"_s, found->end}};
            std::sort(found->peripherals.begin(), found->peripherals.end(), [](const QVariant &a, const QVariant &b) {
                return a.toMap().value(u"name"_s).toString().localeAwareCompare(b.toMap().value(u"name"_s).toString()) < 0;
            });
            m_peripherals = found->peripherals;
            emit batteryChanged();
        };
        const QStringList paths = r.value().toStringList();
        found->pending = paths.size();
        if (paths.isEmpty())
            finish();
        for (const QString &path : paths)
            Bus::getAll(Bus::system(kUPower, path, u"org.freedesktop.UPower.Device"_s), this, [found, finish, path](const QVariantMap &p, bool ok) {
                const uint type = p.value(u"Type"_s).toUInt();
                const bool present = ok && p.value(u"IsPresent"_s).toBool();
                if (present && type == 2 && p.value(u"PowerSupply"_s).toBool()) {
                    const int capacity = qRound(p.value(u"Capacity"_s).toDouble());
                    if (capacity > 0 && capacity <= 100)
                        found->health = found->health < 0 ? capacity : qMin(found->health, capacity);
                    if (p.value(u"ChargeThresholdSupported"_s).toBool()) {
                        const auto percent = [&p](const QString &key) { const uint v = p.value(key).toUInt(); return v <= 100 ? int(v) : 0; };
                        found->limited.append(path);
                        found->enabled = found->enabled && p.value(u"ChargeThresholdEnabled"_s).toBool();
                        found->start = percent(u"ChargeStartThreshold"_s);
                        found->end = percent(u"ChargeEndThreshold"_s);
                    }
                } else if (present && type > 1 && !p.value(u"PowerSupply"_s).toBool()) {
                    const QString model = p.value(u"Model"_s).toString();
                    found->peripherals.append(QVariantMap{{u"name"_s, model.isEmpty() ? tr("Outro aparelho") : model},
                                                          {u"percentage"_s, qRound(p.value(u"Percentage"_s).toDouble())}});
                }
                if (--found->pending == 0)
                    finish();
            });
    });
}

void Power::setChargeLimit(bool on)
{
    for (const QString &path : std::as_const(m_limited))
        Bus::call(Bus::system(kUPower, path, u"org.freedesktop.UPower.Device"_s), u"EnableChargeThreshold"_s, {on}, this, [this](const Bus::Reply &r) {
            App::check(r.error);
            readDevices();
        }, true);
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
    const auto seconds = [](const KConfigGroup &g, const char *on, const char *time, int standard) {
        return g.readEntry(on, true) ? g.readEntry(time, standard) : 0;
    };
    return {{u"dim"_s, seconds(display, "DimDisplayWhenIdle", "DimDisplayIdleTimeoutSec", ac ? 300 : 120)},
            {u"screenOff"_s, seconds(display, "TurnOffDisplayWhenIdle", "TurnOffDisplayIdleTimeoutSec", ac ? 600 : 300)},
            {u"locked"_s, display.readEntry("TurnOffDisplayIdleTimeoutWhenLockedSec", 60)},
            {u"lockFirst"_s, display.readEntry("LockBeforeTurnOffDisplay", false)},
            {u"suspend"_s, suspend.readEntry("AutoSuspendAction", sleeps ? 1 : 0) != 0 ? suspend.readEntry("AutoSuspendIdleTimeoutSec", ac ? 900 : 600) : 0},
            {u"sleepMode"_s, suspend.readEntry("SleepMode", 1)},
            {u"lid"_s, suspend.readEntry("LidAction", int(m_virtual ? Nothing : m_canSuspend ? Sleep : ScreenOff))},
            {u"lidIgnored"_s, suspend.readEntry("InhibitLidActionWhenExternalMonitorPresent", true)},
            {u"button"_s, suspend.readEntry("PowerButtonAction", int(Ask))},
            {u"profile"_s, KdeConfig::group(kRc, {source, u"Performance"_s}).readEntry("PowerProfile", QString())}};
}

QVariantMap Power::general() const
{
    const KConfigGroup battery = KdeConfig::group(kRc, {u"BatteryManagement"_s});
    return {{u"low"_s, battery.readEntry("BatteryLowLevel", 10)},
            {u"critical"_s, battery.readEntry("BatteryCriticalLevel", 5)},
            {u"criticalAction"_s, battery.readEntry("BatteryCriticalAction", int(m_canHibernate ? Hibernate : m_canSuspend ? Sleep : Nothing))},
            {u"peripheralLow"_s, battery.readEntry("PeripheralBatteryLowLevel", 10)},
            {u"pauseMedia"_s, KdeConfig::group(kRc, {u"General"_s}).readEntry("pausePlayersOnSuspend", true)}};
}

QList<int> Power::sleepModes() const
{
    QList<int> modes{1};
    if (m_canHybrid)
        modes.append(2);
    if (m_canDelay)
        modes.append(3);
    return modes;
}

// Tudo o que esta página grava; o resto do arquivo não é tocado por "Voltar ao padrão"
struct Entry
{
    QStringList group;
    const char *key;
};
static QList<Entry> entries()
{
    QList<Entry> list;
    for (const QString &source : {u"AC"_s, u"Battery"_s}) {
        for (const char *key : {"DimDisplayWhenIdle", "DimDisplayIdleTimeoutSec", "TurnOffDisplayWhenIdle", "TurnOffDisplayIdleTimeoutSec",
                                "TurnOffDisplayIdleTimeoutWhenLockedSec", "LockBeforeTurnOffDisplay"})
            list.append({{source, u"Display"_s}, key});
        for (const char *key : {"AutoSuspendAction", "AutoSuspendIdleTimeoutSec", "SleepMode", "LidAction",
                                "InhibitLidActionWhenExternalMonitorPresent", "PowerButtonAction"})
            list.append({{source, u"SuspendAndShutdown"_s}, key});
        list.append({{source, u"Performance"_s}, "PowerProfile"});
    }
    for (const char *key : {"BatteryLowLevel", "BatteryCriticalLevel", "BatteryCriticalAction", "PeripheralBatteryLowLevel"})
        list.append({{u"BatteryManagement"_s}, key});
    list.append({{u"General"_s}, "pausePlayersOnSuspend"});
    return list;
}

bool Power::customized() const
{
    const KConfig own(kRc, KConfig::SimpleConfig);      // só o arquivo da pessoa, sem os padrões do sistema
    const QList<Entry> all = entries();
    return std::any_of(all.begin(), all.end(), [&own](const Entry &e) {
        KConfigGroup g = own.group(e.group.first());
        for (qsizetype i = 1; i < e.group.size(); ++i)
            g = g.group(e.group.at(i));
        return g.hasKey(e.key);
    });
}

void Power::restoreDefaults()
{
    bool ok = true;
    for (const Entry &e : entries())
        ok = KdeConfig::revert(kRc, e.group, e.key) && ok;
    applied(ok);
}

void Power::reload()
{
    KdeConfig::refresh(kRc);
    emit settingsChanged();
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

bool Power::canDo(int action) const
{
    switch (action) {
    case Sleep: return m_canSuspend;
    case Hibernate: return m_canHibernate;
    case Nothing: case Shutdown: case Ask: case Lock: case ScreenOff: return true;
    default: return false;
    }
}

void Power::setLid(const QString &source, int action)
{
    if (validSource(source) && canDo(action))
        applied(KdeConfig::write(kRc, {source, u"SuspendAndShutdown"_s}, "LidAction", action));
}

void Power::setButton(const QString &source, int action)
{
    if (validSource(source) && canDo(action))
        applied(KdeConfig::write(kRc, {source, u"SuspendAndShutdown"_s}, "PowerButtonAction", action));
}

void Power::setDim(const QString &source, int seconds)
{
    if (!validSource(source))
        return;
    const QStringList g{source, u"Display"_s};
    bool ok = KdeConfig::write(kRc, g, "DimDisplayWhenIdle", seconds > 0);
    if (seconds > 0)
        ok = KdeConfig::write(kRc, g, "DimDisplayIdleTimeoutSec", qMax(10, seconds)) && ok;
    applied(ok);
}

void Power::setLocked(const QString &source, int seconds)
{
    if (validSource(source))
        applied(KdeConfig::write(kRc, {source, u"Display"_s}, "TurnOffDisplayIdleTimeoutWhenLockedSec", qMax(0, seconds)));
}

void Power::setLockFirst(const QString &source, bool on)
{
    if (validSource(source))
        applied(KdeConfig::write(kRc, {source, u"Display"_s}, "LockBeforeTurnOffDisplay", on));
}

void Power::setSleepMode(const QString &source, int mode)
{
    if (validSource(source) && sleepModes().contains(mode))
        applied(KdeConfig::write(kRc, {source, u"SuspendAndShutdown"_s}, "SleepMode", mode));
}

void Power::setLidIgnored(const QString &source, bool on)
{
    if (validSource(source))
        applied(KdeConfig::write(kRc, {source, u"SuspendAndShutdown"_s}, "InhibitLidActionWhenExternalMonitorPresent", on));
}

void Power::setSourceProfile(const QString &source, const QString &profile)
{
    if (validSource(source) && (profile.isEmpty() || m_profiles.contains(profile)))
        applied(KdeConfig::write(kRc, {source, u"Performance"_s}, "PowerProfile", profile));
}

// O aviso vem sempre antes do nível crítico
void Power::setLow(int percent)
{
    if (percent > general().value(u"critical"_s).toInt() && percent <= 50)
        applied(KdeConfig::write(kRc, {u"BatteryManagement"_s}, "BatteryLowLevel", percent));
}

void Power::setCritical(int percent)
{
    if (percent > 0 && percent < general().value(u"low"_s).toInt())
        applied(KdeConfig::write(kRc, {u"BatteryManagement"_s}, "BatteryCriticalLevel", percent));
}

void Power::setCriticalAction(int action)
{
    if ((action == Nothing || action == Sleep || action == Hibernate || action == Shutdown) && canDo(action))
        applied(KdeConfig::write(kRc, {u"BatteryManagement"_s}, "BatteryCriticalAction", action));
}

void Power::setPeripheralLow(int percent)
{
    if (percent > 0 && percent <= 50)
        applied(KdeConfig::write(kRc, {u"BatteryManagement"_s}, "PeripheralBatteryLowLevel", percent));
}

void Power::setPauseMedia(bool on) { applied(KdeConfig::write(kRc, {u"General"_s}, "pausePlayersOnSuspend", on)); }
