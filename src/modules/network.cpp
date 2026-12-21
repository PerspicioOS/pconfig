// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "network.h"

#include "app/app.h"
#include "core/bus.h"

#include <QDBusArgument>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QHostAddress>
#include <QRegularExpression>
#include <algorithm>
#include <pwd.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

static const QString kNM = u"org.freedesktop.NetworkManager"_s;
static const QString kRoot = u"/org/freedesktop/NetworkManager"_s;
static const QString kConnection = u"org.freedesktop.NetworkManager.Settings.Connection"_s;
static Bus::Target manager() { return Bus::system(kNM, kRoot, kNM); }
static QVariant objectPath(const QString &p) { return QVariant::fromValue(QDBusObjectPath(p.isEmpty() ? u"/"_s : p)); }

Network::Network(QObject *parent)
    : QObject(parent)
{
    qDBusRegisterMetaType<NMSettings>();
    m_timer.setSingleShot(true);
    m_timer.setInterval(400);
    connect(&m_timer, &QTimer::timeout, this, &Network::read);
}

void Network::setWatching(bool on)
{
    if (m_watching == on)
        return;
    m_watching = on;
    QDBusConnection bus = QDBusConnection::systemBus();
    const QString objects = u"org.freedesktop.DBus.ObjectManager"_s, properties = u"org.freedesktop.DBus.Properties"_s;
    if (on) {
        bus.connect(kNM, QString(), properties, u"PropertiesChanged"_s, this, SLOT(schedule()));
        bus.connect(kNM, QString(), objects, u"InterfacesAdded"_s, this, SLOT(schedule()));
        bus.connect(kNM, QString(), objects, u"InterfacesRemoved"_s, this, SLOT(schedule()));
        bus.connect(kNM, QString(), kConnection, u"Updated"_s, this, SLOT(connectionUpdated()));
        read();
        scan();
    } else {
        bus.disconnect(kNM, QString(), properties, u"PropertiesChanged"_s, this, SLOT(schedule()));
        bus.disconnect(kNM, QString(), objects, u"InterfacesAdded"_s, this, SLOT(schedule()));
        bus.disconnect(kNM, QString(), objects, u"InterfacesRemoved"_s, this, SLOT(schedule()));
        bus.disconnect(kNM, QString(), kConnection, u"Updated"_s, this, SLOT(connectionUpdated()));
        m_timer.stop();
    }
    emit changed();
}

void Network::schedule()
{
    if (!m_timer.isActive())
        m_timer.start();
}

void Network::connectionUpdated()
{
    m_settings.clear();
    schedule();
}

void Network::read()
{
    Bus::call(Bus::system(kNM, u"/org/freedesktop"_s, u"org.freedesktop.DBus.ObjectManager"_s), u"GetManagedObjects"_s, {}, this, [this](const Bus::Reply &r) {
        m_available = r.ok();
        if (!r.ok()) {
            m_loaded = true;
            emit changed();
            return;
        }
        const QVariantMap objects = r.value().toMap();
        // Lê só as conexões ainda desconhecidas; a senha nunca vem nesta resposta
        QStringList missing;
        for (auto it = objects.cbegin(); it != objects.cend(); ++it)
            if (it.value().toMap().contains(kConnection) && !m_settings.contains(it.key()))
                missing.append(it.key());
        if (missing.isEmpty()) {
            build(objects);
            return;
        }
        auto pending = std::make_shared<qsizetype>(missing.size());
        for (const QString &path : missing)
            Bus::call(Bus::system(kNM, path, kConnection), u"GetSettings"_s, {}, this, [this, path, objects, pending](const Bus::Reply &s) {
                if (s.ok())
                    m_settings.insert(path, s.value().toMap());
                if (--*pending == 0)
                    build(objects);
            });
    });
}

QString Network::securityOf(uint flags, uint wpa, uint rsn)
{
    const uint keys = wpa | rsn;
    if (keys & 0x100) return u"psk"_s;
    if (keys & 0x400) return u"sae"_s;
    if (keys & 0x200) return u"enterprise"_s;
    if (keys & 0x1800) return u"owe"_s;
    return flags & 1 ? u"wep"_s : u"open"_s;
}

void Network::build(const QVariantMap &objects)
{
    const auto iface = [&](const QString &path, const char *name) {
        return objects.value(path).toMap().value(kNM + QLatin1StringView(name)).toMap();
    };
    const QVariantMap nm = objects.value(kRoot).toMap().value(kNM).toMap();
    m_wifiEnabled = nm.value(u"WirelessEnabled"_s).toBool();
    m_wifiHardware = nm.value(u"WirelessHardwareEnabled"_s, true).toBool();

    // ---------- Conexões ativas e salvas ----------
    QHash<QString, uint> state;             // conexão -> 1 conectando, 2 conectada, 3 desconectando
    m_active.clear();
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const QVariantMap a = iface(it.key(), ".Connection.Active");
        if (a.isEmpty())
            continue;
        const QString connection = a.value(u"Connection"_s).toString();
        state.insert(connection, a.value(u"State"_s).toUInt());
        m_active.insert(connection, it.key());
    }
    for (auto it = m_settings.begin(); it != m_settings.end();)
        it = objects.contains(it.key()) ? std::next(it) : m_settings.erase(it);
    const auto stateText = [&](const QString &connection) {
        const uint s = state.value(connection);
        return s == 1 ? u"connecting"_s : s == 2 ? u"on"_s : s == 3 ? u"leaving"_s : u"off"_s;
    };
    m_savedWifi.clear();
    m_vpns.clear();
    for (auto it = m_settings.cbegin(); it != m_settings.cend(); ++it) {
        const QVariantMap c = it->value(u"connection"_s).toMap();
        const QString type = c.value(u"type"_s).toString();
        if (type == "802-11-wireless"_L1) {
            const QVariantMap w = it->value(u"802-11-wireless"_s).toMap();
            if (w.value(u"mode"_s).toString() != "ap"_L1)
                m_savedWifi.insert(QString::fromUtf8(w.value(u"ssid"_s).toByteArray()), it.key());
        } else if (type == "vpn"_L1 || type == "wireguard"_L1) {
            m_vpns.append(QVariantMap{{u"path"_s, it.key()}, {u"name"_s, c.value(u"id"_s)}, {u"state"_s, stateText(it.key())}});
        }
    }
    const auto byName = [](const QVariant &a, const QVariant &b) {
        return a.toMap().value(u"name"_s).toString().localeAwareCompare(b.toMap().value(u"name"_s).toString()) < 0;
    };
    std::sort(m_vpns.begin(), m_vpns.end(), byName);

    // ---------- Placas ----------
    const QString primary = nm.value(u"PrimaryConnection"_s).toString();
    m_wired.clear();
    m_wifiDevice.clear();
    m_dns.clear();
    m_dnsDevice.clear();
    QString currentSsid;
    for (auto it = objects.cbegin(); it != objects.cend(); ++it) {
        const QVariantMap d = iface(it.key(), ".Device");
        const uint type = d.value(u"DeviceType"_s).toUInt();
        if (type != 1 && type != 2)
            continue;
        const QString active = d.value(u"ActiveConnection"_s).toString();
        const QVariantMap ip4 = iface(d.value(u"Ip4Config"_s).toString(), ".IP4Config");
        const QVariantMap ip6 = iface(d.value(u"Ip6Config"_s).toString(), ".IP6Config");
        if (type == 2 && m_wifiDevice.isEmpty()) {
            m_wifiDevice = it.key();
            const QString ap = iface(it.key(), ".Device.Wireless").value(u"ActiveAccessPoint"_s).toString();
            currentSsid = QString::fromUtf8(iface(ap, ".AccessPoint").value(u"Ssid"_s).toByteArray());
        } else if (type == 1) {
            const uint s = d.value(u"State"_s).toUInt();
            // 10: fora do controle do NetworkManager (placas virtuais, por exemplo)
            if (s <= 10)
                continue;
            const QVariantMap wired = iface(it.key(), ".Device.Wired");
            const QVariantMap address = ip4.value(u"AddressData"_s).toList().value(0).toMap();
            m_wired.append(QVariantMap{{u"path"_s, it.key()}, {u"device"_s, d.value(u"Interface"_s)}, {u"speed"_s, wired.value(u"Speed"_s)},
                {u"mac"_s, d.value(u"HwAddress"_s).toString().isEmpty() ? wired.value(u"HwAddress"_s) : d.value(u"HwAddress"_s)},
                {u"state"_s, s == 100 ? u"on"_s : s >= 40 && s < 100 ? u"connecting"_s : s == 20 || !wired.value(u"Carrier"_s).toBool() ? u"unplugged"_s : u"off"_s},
                {u"address"_s, address.isEmpty() ? QString() : address.value(u"address"_s).toString()}, {u"gateway"_s, ip4.value(u"Gateway"_s)}});
        }
        if (!active.isEmpty() && active != "/"_L1 && (active == primary || m_dns.isEmpty())) {
            const QString connection = iface(active, ".Connection.Active").value(u"Connection"_s).toString();
            const QVariantMap settings = m_settings.value(connection);
            QStringList servers, current;
            for (const QString &family : {u"ipv4"_s, u"ipv6"_s})
                servers += settings.value(family).toMap().value(u"dns-data"_s).toStringList();
            for (const QVariant &v : ip4.value(u"NameserverData"_s).toList())
                current.append(v.toMap().value(u"address"_s).toString());
            for (const QVariant &v : ip6.value(u"Nameservers"_s).toList())
                if (const QByteArray raw = v.toByteArray(); raw.size() == 16)
                    current.append(QHostAddress(reinterpret_cast<const quint8 *>(raw.constData())).toString());
            if (!settings.isEmpty()) {
                m_dns = {{u"path"_s, connection}, {u"name"_s, settings.value(u"connection"_s).toMap().value(u"id"_s)}, {u"automatic"_s, servers.isEmpty()},
                         {u"servers"_s, servers.join(u", "_s)}, {u"current"_s, current.join(u", "_s)}};
                m_dnsDevice = it.key();
            }
        }
    }

    // ---------- Redes ao alcance (a mais forte de cada nome) ----------
    QHash<QString, QVariantMap> networks;
    m_apPath.clear();
    m_apSecurity.clear();
    for (const QString &path : iface(m_wifiDevice, ".Device.Wireless").value(u"AccessPoints"_s).toStringList()) {
        const QVariantMap ap = iface(path, ".AccessPoint");
        const QString ssid = QString::fromUtf8(ap.value(u"Ssid"_s).toByteArray());
        const int strength = ap.value(u"Strength"_s).toInt();
        if (ssid.trimmed().isEmpty() || (networks.contains(ssid) && networks[ssid].value(u"strength"_s).toInt() >= strength))
            continue;
        const QString security = securityOf(ap.value(u"Flags"_s).toUInt(), ap.value(u"WpaFlags"_s).toUInt(), ap.value(u"RsnFlags"_s).toUInt());
        const QString saved = m_savedWifi.value(ssid);
        networks.insert(ssid, {{u"ssid"_s, ssid}, {u"name"_s, ssid}, {u"strength"_s, strength}, {u"security"_s, security}, {u"saved"_s, !saved.isEmpty()},
                               {u"state"_s, saved.isEmpty() ? u"off"_s : stateText(saved)}});
        m_apPath.insert(ssid, path);
        m_apSecurity.insert(ssid, security);
    }
    m_wifi.clear();
    for (const QVariantMap &n : std::as_const(networks))
        m_wifi.append(n);
    // A ordem não acompanha cada oscilação do sinal: as linhas não podem trocar de lugar sob o mouse
    std::sort(m_wifi.begin(), m_wifi.end(), [&](const QVariant &a, const QVariant &b) {
        const QVariantMap x = a.toMap(), y = b.toMap();
        const auto rank = [](const QVariantMap &m) {
            return m.value(u"state"_s).toString() != "off"_L1 ? 0 : m.value(u"saved"_s).toBool() ? 1 : m.value(u"strength"_s).toInt() >= 40 ? 2 : 3;
        };
        return rank(x) != rank(y) ? rank(x) < rank(y) : byName(a, b);
    });

    // ---------- Tentativa de conexão em andamento ----------
    if (!m_attempt.active.isEmpty()) {
        const QVariantMap a = iface(m_attempt.active, ".Connection.Active");
        const uint s = a.value(u"State"_s).toUInt();
        if (s == 2) {
            m_attempt = {};
        } else if (s == 4 || (a.isEmpty() && m_attempt.seen)) {
            App::notify(tr("Não foi possível conectar a “%1”. Confira a senha e tente de novo.").arg(m_attempt.ssid));
            // A conexão criada agora ficou com a senha errada: sai para a próxima tentativa começar limpa
            if (!m_attempt.connection.isEmpty() && m_settings.contains(m_attempt.connection))
                Bus::call(Bus::system(kNM, m_attempt.connection, kConnection), u"Delete"_s, {}, this);
            m_attempt = {};
        }
        m_attempt.seen = !m_attempt.active.isEmpty() && !a.isEmpty();
    }

    const uint connectivity = nm.value(u"Connectivity"_s).toUInt();
    const uint general = nm.value(u"State"_s).toUInt();
    m_summary = general < 40 ? tr("Sem conexão") : general == 40 ? tr("Conectando…")
              : connectivity == 2 ? tr("Esta rede pede login no navegador") : connectivity == 3 || general < 70 ? tr("Conectado, sem internet")
              : currentSsid.isEmpty() ? tr("Conectado por cabo") : tr("Conectado a %1").arg(currentSsid);
    m_loaded = true;
    emit changed();
}

void Network::setWifiEnabled(bool on)
{
    Bus::set(manager(), u"WirelessEnabled"_s, on, this, [this](const Bus::Reply &r) { App::check(r.error); schedule(); }, true);
}

void Network::scan()
{
    // O NetworkManager recusa buscas seguidas; isso não é um erro para a pessoa
    if (m_wifiEnabled && !m_wifiDevice.isEmpty())
        Bus::call(Bus::system(kNM, m_wifiDevice, kNM + u".Device.Wireless"_s), u"RequestScan"_s, {QVariantMap()}, this);
}

void Network::activate(const QString &connection, const QString &device)
{
    Bus::call(manager(), u"ActivateConnection"_s, {objectPath(connection), objectPath(device), objectPath({})}, this,
              [this](const Bus::Reply &r) { App::check(r.error); schedule(); }, true);
}

QString Network::connectWifi(const QString &ssid, const QString &password, bool hidden)
{
    if (m_wifiDevice.isEmpty())
        return tr("Nenhuma placa de Wi-Fi foi encontrada.");
    if (const QString saved = m_savedWifi.value(ssid); !saved.isEmpty() && password.isEmpty()) {
        activate(saved, m_wifiDevice);
        return {};
    }
    const QByteArray name = ssid.toUtf8();
    if (name.isEmpty() || name.size() > 32)
        return tr("O nome da rede precisa ter de 1 a 32 caracteres.");
    const QString security = hidden ? (password.isEmpty() ? u"open"_s : u"psk"_s) : m_apSecurity.value(ssid);
    const bool secret = security == "psk"_L1 || security == "sae"_L1;
    if (!secret && security != "open"_L1 && security != "owe"_L1)
        return tr("Esta rede usa um tipo de segurança que é configurado no módulo do KDE.");
    if (secret && password.isEmpty()) {
        emit passwordNeeded(ssid);
        return {};
    }
    static const QRegularExpression hexKey(u"^[0-9a-fA-F]{64}\\z"_s);
    if (security == "psk"_L1 && (password.toUtf8().size() < 8 || (password.toUtf8().size() > 63 && !hexKey.match(password).hasMatch())))
        return tr("A senha do Wi-Fi tem no mínimo 8 e no máximo 63 caracteres.");

    NMSettings settings;
    settings[u"connection"_s] = {{u"id"_s, ssid}, {u"type"_s, u"802-11-wireless"_s}};
    // Só para esta conta: não pede senha de administrador nem entrega a rede às outras
    if (const passwd *me = ::getpwuid(::getuid()))
        settings[u"connection"_s].insert(u"permissions"_s, QStringList{u"user:"_s + QString::fromLocal8Bit(me->pw_name) + u":"_s});
    settings[u"802-11-wireless"_s] = {{u"ssid"_s, name}};
    if (hidden)
        settings[u"802-11-wireless"_s].insert(u"hidden"_s, true);
    if (secret)
        settings[u"802-11-wireless-security"_s] = {{u"key-mgmt"_s, security == "sae"_L1 ? u"sae"_s : u"wpa-psk"_s}, {u"psk"_s, password}};
    else if (security == "owe"_L1)
        settings[u"802-11-wireless-security"_s] = {{u"key-mgmt"_s, u"owe"_s}};
    Bus::call(manager(), u"AddAndActivateConnection"_s,
              {QVariant::fromValue(settings), objectPath(m_wifiDevice), objectPath(hidden ? QString() : m_apPath.value(ssid))}, this,
              [this, ssid](const Bus::Reply &r) {
        if (App::check(r.error))
            m_attempt = {ssid, r.args.value(0).toString(), r.args.value(1).toString(), false};
        schedule();
    }, true);
    return {};
}

void Network::disconnectWifi()
{
    Bus::call(Bus::system(kNM, m_wifiDevice, kNM + u".Device"_s), u"Disconnect"_s, {}, this,
              [this](const Bus::Reply &r) { App::check(r.error); schedule(); }, true);
}

void Network::forget(const QString &ssid)
{
    const QString path = m_savedWifi.value(ssid);
    if (!path.isEmpty())
        Bus::call(Bus::system(kNM, path, kConnection), u"Delete"_s, {}, this, [this](const Bus::Reply &r) { App::check(r.error); schedule(); }, true);
}

void Network::setWired(const QString &path, bool on)
{
    if (on)
        activate({}, path);
    else
        Bus::call(Bus::system(kNM, path, kNM + u".Device"_s), u"Disconnect"_s, {}, this, [this](const Bus::Reply &r) { App::check(r.error); schedule(); }, true);
}

void Network::setVpn(const QString &path, bool on)
{
    if (on)
        activate(path, {});
    else if (m_active.contains(path))
        Bus::call(manager(), u"DeactivateConnection"_s, {objectPath(m_active.value(path))}, this, [this](const Bus::Reply &r) { App::check(r.error); schedule(); }, true);
}

bool Network::parseServers(const QString &text, QStringList &v4, QStringList &v6)
{
    static const QRegularExpression separator(u"[\\s,;]+"_s);
    for (const QString &part : text.split(separator, Qt::SkipEmptyParts)) {
        const QHostAddress a(part);
        // QHostAddress aceita "1.1" como atalho; aqui é preciso o endereço inteiro
        if (a.protocol() == QHostAddress::IPv4Protocol && part.count(u'.') == 3)
            v4.append(a.toString());
        else if (a.protocol() == QHostAddress::IPv6Protocol && a.scopeId().isEmpty())
            v6.append(a.toString());
        else
            return false;
    }
    return !(v4.isEmpty() && v6.isEmpty());
}

void Network::applyDns(NMSettings &settings, const QStringList &v4, const QStringList &v6)
{
    const bool manual = !v4.isEmpty() || !v6.isEmpty();
    for (const auto &[family, servers] : {std::pair(u"ipv4"_s, v4), std::pair(u"ipv6"_s, v6)}) {
        QVariantMap &ip = settings[family];
        ip.remove(u"dns"_s);            // forma antiga da mesma informação
        ip.remove(u"dns-data"_s);
        // Com o protocolo desligado, o NetworkManager não aceita DNS nele
        const QString method = ip.value(u"method"_s).toString();
        if (method == "disabled"_L1 || method == "ignore"_L1)
            continue;
        if (!servers.isEmpty())
            ip.insert(u"dns-data"_s, servers);
        // Vale para os dois: senão o DNS do provedor continuaria em uso pelo outro protocolo
        ip.insert(u"ignore-auto-dns"_s, manual);
    }
}

QString Network::setDns(const QString &path, const QString &text)
{
    QStringList v4, v6;
    if (!text.trimmed().isEmpty() && !parseServers(text, v4, v6))
        return tr("Digite endereços completos, como 9.9.9.9, separados por vírgula.");
    if (!m_settings.contains(path))
        return tr("Esta conexão não está mais disponível.");
    // Lê a conexão de novo, crua, para devolver tudo o que não é DNS exatamente como estava
    auto *w = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(
        QDBusMessage::createMethodCall(kNM, path, kConnection, u"GetSettings"_s)), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, path, v4, v6, device = m_dnsDevice](QDBusPendingCallWatcher *watcher) {
        watcher->deleteLater();
        const QDBusPendingReply<NMSettings> reply = *watcher;
        if (reply.isError()) {
            App::check(Bus::friendlyError(reply.error().name(), reply.error().message()));
            return;
        }
        NMSettings settings = reply.value();
        applyDns(settings, v4, v6);
        // 1: gravar em disco. Sem senhas no pedido, o NetworkManager mantém as que já tem.
        Bus::call(Bus::system(kNM, path, kConnection), u"Update2"_s, {QVariant::fromValue(settings), 1u, QVariantMap()}, this,
                  [this, device](const Bus::Reply &r) {
            m_settings.clear();
            if (!App::check(r.error)) {
                schedule();
                return;
            }
            // Aplica sem derrubar a conexão
            Bus::call(Bus::system(kNM, device, kNM + u".Device"_s), u"Reapply"_s, {QVariant::fromValue(NMSettings()), qulonglong(0), 0u}, this,
                      [this](const Bus::Reply &a) {
                App::notify(a.ok() ? tr("DNS alterado.") : tr("DNS salvo. Ele passa a valer na próxima conexão."));
                schedule();
            }, true);
        }, true);
    });
    return {};
}
