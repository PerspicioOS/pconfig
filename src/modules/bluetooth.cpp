// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "bluetooth.h"

#include "app/app.h"
#include "core/bus.h"

#include <algorithm>

using namespace Qt::StringLiterals;

static const QString kBluez = u"org.bluez"_s;
static const QString kDevice = u"org.bluez.Device1"_s;
static const QString kAgentPath = u"/org/perspicioos/pconfig/agent"_s;
static Bus::Target agentManager() { return Bus::system(kBluez, u"/org/bluez"_s, u"org.bluez.AgentManager1"_s); }

Bluetooth::Bluetooth(QObject *parent)
    : QObject(parent)
{
    m_timer.setSingleShot(true);
    m_timer.setInterval(300);
    connect(&m_timer, &QTimer::timeout, this, &Bluetooth::read);
}

void Bluetooth::setWatching(bool on)
{
    if (m_watching == on)
        return;
    m_watching = on;
    QDBusConnection bus = QDBusConnection::systemBus();
    const QString objects = u"org.freedesktop.DBus.ObjectManager"_s, properties = u"org.freedesktop.DBus.Properties"_s;
    if (on) {
        bus.connect(kBluez, QString(), properties, u"PropertiesChanged"_s, this, SLOT(schedule()));
        bus.connect(kBluez, QString(), objects, u"InterfacesAdded"_s, this, SLOT(schedule()));
        bus.connect(kBluez, QString(), objects, u"InterfacesRemoved"_s, this, SLOT(schedule()));
        read();
    } else {
        bus.disconnect(kBluez, QString(), properties, u"PropertiesChanged"_s, this, SLOT(schedule()));
        bus.disconnect(kBluez, QString(), objects, u"InterfacesAdded"_s, this, SLOT(schedule()));
        bus.disconnect(kBluez, QString(), objects, u"InterfacesRemoved"_s, this, SLOT(schedule()));
        m_timer.stop();
        discover(false);
    }
    emit changed();
}

void Bluetooth::schedule()
{
    if (!m_timer.isActive())
        m_timer.start();
}

static QString kindOf(const QString &icon)
{
    if (icon.startsWith("audio"_L1)) return Bluetooth::tr("Áudio");
    if (icon == "phone"_L1) return Bluetooth::tr("Celular");
    if (icon == "computer"_L1) return Bluetooth::tr("Computador");
    if (icon == "input-keyboard"_L1) return Bluetooth::tr("Teclado");
    if (icon == "input-mouse"_L1) return Bluetooth::tr("Mouse");
    if (icon == "input-gaming"_L1) return Bluetooth::tr("Controle de jogo");
    if (icon == "input-tablet"_L1) return Bluetooth::tr("Mesa digitalizadora");
    if (icon == "printer"_L1) return Bluetooth::tr("Impressora");
    return Bluetooth::tr("Dispositivo");
}

void Bluetooth::read()
{
    Bus::call(Bus::system(kBluez, u"/"_s, u"org.freedesktop.DBus.ObjectManager"_s), u"GetManagedObjects"_s, {}, this, [this](const Bus::Reply &r) {
        const QVariantMap objects = r.value().toMap();
        m_adapter.clear();
        m_powered = m_discovering = false;
        for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
            const QVariantMap a = it.value().toMap().value(u"org.bluez.Adapter1"_s).toMap();
            if (a.isEmpty())
                continue;
            m_adapter = it.key();
            m_powered = a.value(u"Powered"_s).toBool();
            m_discovering = a.value(u"Discovering"_s).toBool();
            m_name = a.value(u"Alias"_s).toString();
            break;
        }
        m_known.clear();
        m_nearby.clear();
        for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
            const QVariantMap interfaces = it.value().toMap(), d = interfaces.value(kDevice).toMap();
            if (d.isEmpty() || d.value(u"Adapter"_s).toString() != m_adapter)
                continue;
            const bool paired = d.value(u"Paired"_s).toBool();
            // Sem nome, seria só um endereço que ninguém reconhece
            if (!paired && !d.contains(u"Name"_s))
                continue;
            const QVariantMap battery = interfaces.value(u"org.bluez.Battery1"_s).toMap();
            (paired ? m_known : m_nearby).append(QVariantMap{{u"path"_s, it.key()}, {u"name"_s, d.value(u"Alias"_s)}, {u"kind"_s, kindOf(d.value(u"Icon"_s).toString())},
                {u"paired"_s, paired}, {u"connected"_s, d.value(u"Connected"_s).toBool()}, {u"busy"_s, m_busy.contains(it.key())},
                {u"battery"_s, battery.isEmpty() ? -1 : battery.value(u"Percentage"_s).toInt()}});
        }
        for (QVariantList *list : {&m_known, &m_nearby})
            std::sort(list->begin(), list->end(), [](const QVariant &a, const QVariant &b) {
                const QVariantMap x = a.toMap(), y = b.toMap();
                return x.value(u"connected"_s) != y.value(u"connected"_s) ? x.value(u"connected"_s).toBool()
                    : x.value(u"name"_s).toString().localeAwareCompare(y.value(u"name"_s).toString()) < 0;
            });
        const bool first = !m_loaded;
        m_loaded = true;
        emit changed();
        if (first && m_watching && m_powered)
            discover(true);
    });
}

void Bluetooth::setPowered(bool on)
{
    if (m_adapter.isEmpty())
        return;
    Bus::set(Bus::system(kBluez, m_adapter, u"org.bluez.Adapter1"_s), u"Powered"_s, on, this, [this, on](const Bus::Reply &r) {
        if (!r.ok())
            App::notify(r.errorName.contains("Blocked"_L1) || r.error.contains("rfkill"_L1, Qt::CaseInsensitive)
                        ? tr("O Bluetooth está bloqueado por uma tecla ou pelo modo avião.") : r.error);
        else if (on && m_watching)
            discover(true);
        schedule();
    });
}

void Bluetooth::discover(bool on)
{
    if (m_adapter.isEmpty() || m_wantDiscovery == on)
        return;
    m_wantDiscovery = on;
    Bus::call(Bus::system(kBluez, m_adapter, u"org.bluez.Adapter1"_s), on ? u"StartDiscovery"_s : u"StopDiscovery"_s, {}, this, [this, on](const Bus::Reply &r) {
        if (on && !r.ok())
            m_wantDiscovery = false;
        if (m_watching)
            schedule();
    });
}

void Bluetooth::busy(const QString &path, bool on)
{
    m_busy.removeAll(path);
    if (on)
        m_busy.append(path);
    read();
}

QString Bluetooth::deviceName(const QString &path) const
{
    for (const QVariantList &list : {m_nearby, m_known})
        for (const QVariant &v : list)
            if (v.toMap().value(u"path"_s) == path)
                return v.toMap().value(u"name"_s).toString();
    return {};
}

void Bluetooth::pair(const QString &path)
{
    if (!m_pairing.isEmpty() || deviceName(path).isEmpty())
        return;
    m_pairing = path;
    busy(path, true);
    discover(false);        // procurar e parear ao mesmo tempo costuma falhar
    m_agent = new BluetoothAgent(this);
    QDBusConnection::systemBus().registerObject(kAgentPath, m_agent, QDBusConnection::ExportAllSlots);
    const auto finish = [this, path](const QString &error) {
        QDBusConnection::systemBus().unregisterObject(kAgentPath);
        m_agent->deleteLater();
        m_agent = nullptr;
        m_pairing.clear();
        emit pairingFinished();
        App::notify(error);
        busy(path, false);
        if (m_watching)
            discover(true);
    };
    Bus::call(agentManager(), u"RegisterAgent"_s, {QVariant::fromValue(QDBusObjectPath(kAgentPath)), u"KeyboardDisplay"_s}, this,
              [this, path, finish](const Bus::Reply &registered) {
        if (!registered.ok()) {
            finish(registered.error);
            return;
        }
        // interactive: a pessoa pode levar um tempo para conferir o número
        Bus::call(Bus::system(kBluez, path, kDevice), u"Pair"_s, {}, this, [this, path, finish](const Bus::Reply &r) {
            Bus::call(agentManager(), u"UnregisterAgent"_s, {QVariant::fromValue(QDBusObjectPath(kAgentPath))}, this);
            if (!r.ok() && !r.errorName.endsWith("AlreadyExists"_L1)) {
                finish(r.errorName.endsWith("AuthenticationCanceled"_L1) || r.errorName.endsWith("AuthenticationRejected"_L1)
                       ? tr("O pareamento foi cancelado.") : tr("Não foi possível parear. Deixe o dispositivo perto e em modo de pareamento."));
                return;
            }
            Bus::set(Bus::system(kBluez, path, kDevice), u"Trusted"_s, true, this);     // reconecta sozinho depois
            Bus::call(Bus::system(kBluez, path, kDevice), u"Connect"_s, {}, this, [finish](const Bus::Reply &) { finish(tr("Dispositivo pareado.")); });
        }, true);
    });
}

void Bluetooth::setConnected(const QString &path, bool on)
{
    busy(path, true);
    Bus::call(Bus::system(kBluez, path, kDevice), on ? u"Connect"_s : u"Disconnect"_s, {}, this, [this, path](const Bus::Reply &r) {
        if (!r.ok())
            App::notify(tr("O dispositivo não respondeu. Confira se ele está ligado e por perto."));
        busy(path, false);
    });
}

void Bluetooth::remove(const QString &path)
{
    Bus::call(Bus::system(kBluez, m_adapter, u"org.bluez.Adapter1"_s), u"RemoveDevice"_s, {QVariant::fromValue(QDBusObjectPath(path))}, this,
              [this](const Bus::Reply &r) { App::check(r.error); schedule(); });
}

void Bluetooth::answer(bool accept, const QString &text)
{
    if (m_agent)
        m_agent->reply(accept, text);
    // Fechar o aviso "digite este número" também desiste do pareamento
    if (!accept && !m_pairing.isEmpty())
        Bus::call(Bus::system(kBluez, m_pairing, kDevice), u"CancelPairing"_s, {}, this);
}

// ---------- Perguntas do BlueZ durante o pareamento ----------
bool BluetoothAgent::accepts(const QDBusObjectPath &device)
{
    if (device.path() == m_owner->m_pairing && !m_waiting)
        return true;
    sendErrorReply(u"org.bluez.Error.Rejected"_s, u"unexpected device"_s);
    return false;
}

void BluetoothAgent::reply(bool accept, const QString &text)
{
    if (!m_waiting)
        return;
    m_waiting = false;
    QDBusMessage out = m_question.createReply();
    if (!accept)
        out = m_question.createErrorReply(u"org.bluez.Error.Rejected"_s, u"rejected by user"_s);
    else if (m_question.member() == "RequestPinCode"_L1)
        out << text.trimmed();
    else if (m_question.member() == "RequestPasskey"_L1)
        out << text.trimmed().toUInt();
    QDBusConnection::systemBus().send(out);
}

void BluetoothAgent::Cancel()
{
    m_waiting = false;
    emit m_owner->pairingFinished();
}

QString BluetoothAgent::RequestPinCode(const QDBusObjectPath &device)
{
    if (accepts(device)) {
        setDelayedReply(true);
        m_question = message();
        m_waiting = true;
        emit m_owner->askCode(m_owner->deviceName(device.path()));
    }
    return {};
}

uint BluetoothAgent::RequestPasskey(const QDBusObjectPath &device)
{
    RequestPinCode(device);
    return 0;
}

void BluetoothAgent::DisplayPinCode(const QDBusObjectPath &device, const QString &code)
{
    if (accepts(device))
        emit m_owner->showCode(m_owner->deviceName(device.path()), code);
}

void BluetoothAgent::DisplayPasskey(const QDBusObjectPath &device, uint code, ushort entered)
{
    // Repetido a cada tecla digitada: só a primeira vez abre o aviso
    if (accepts(device) && entered == 0)
        emit m_owner->showCode(m_owner->deviceName(device.path()), u"%1"_s.arg(code, 6, 10, QLatin1Char('0')));
}

void BluetoothAgent::RequestConfirmation(const QDBusObjectPath &device, uint code)
{
    if (!accepts(device))
        return;
    setDelayedReply(true);
    m_question = message();
    m_waiting = true;
    emit m_owner->confirmCode(m_owner->deviceName(device.path()), u"%1"_s.arg(code, 6, 10, QLatin1Char('0')));
}

// Foi a própria pessoa quem pediu este pareamento
void BluetoothAgent::RequestAuthorization(const QDBusObjectPath &device) { accepts(device); }
void BluetoothAgent::AuthorizeService(const QDBusObjectPath &device, const QString &) { accepts(device); }
