// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

using NMSettings = QMap<QString, QVariantMap>;
Q_DECLARE_METATYPE(NMSettings)

// Wi-Fi, cabo, DNS e VPN pelo NetworkManager. As senhas ficam com o NetworkManager, não com o PConfig.
class Network : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY changed)    // só com a seção aberta
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString summary READ summary NOTIFY changed)
    Q_PROPERTY(bool hasWifi READ hasWifi NOTIFY changed)
    Q_PROPERTY(bool wifiHardware READ wifiHardware NOTIFY changed)      // falso: desligado por chave ou modo avião
    Q_PROPERTY(bool wifiEnabled READ wifiEnabled NOTIFY changed)
    Q_PROPERTY(QVariantList wifi READ wifi NOTIFY changed)              // [{ ssid, strength, security, state, saved }]
    Q_PROPERTY(QVariantList wired READ wired NOTIFY changed)            // [{ device, state, address, gateway, mac, speed, path }]
    Q_PROPERTY(QVariantList vpns READ vpns NOTIFY changed)              // [{ path, name, state }]
    Q_PROPERTY(QVariantMap dns READ dns NOTIFY changed)                 // { path, name, automatic, servers, current }

public:
    explicit Network(QObject *parent = nullptr);
    bool watching() const { return m_watching; }
    void setWatching(bool on);
    bool loaded() const { return m_loaded; }
    bool available() const { return m_available; }
    QString summary() const { return m_summary; }
    bool hasWifi() const { return !m_wifiDevice.isEmpty(); }
    bool wifiHardware() const { return m_wifiHardware; }
    bool wifiEnabled() const { return m_wifiEnabled; }
    QVariantList wifi() const { return m_wifi; }
    QVariantList wired() const { return m_wired; }
    QVariantList vpns() const { return m_vpns; }
    QVariantMap dns() const { return m_dns; }

    Q_INVOKABLE void setWifiEnabled(bool on);
    Q_INVOKABLE void scan();
    // Conecta a uma rede salva ou cria a conexão. Devolve um erro de preenchimento, ou vazio.
    Q_INVOKABLE QString connectWifi(const QString &ssid, const QString &password, bool hidden);
    Q_INVOKABLE void disconnectWifi();
    Q_INVOKABLE void forget(const QString &ssid);
    Q_INVOKABLE void setWired(const QString &path, bool on);
    Q_INVOKABLE void setVpn(const QString &path, bool on);
    // servers vazio: automático. Aceita endereços separados por vírgula, espaço ou quebra de linha.
    Q_INVOKABLE QString setDns(const QString &path, const QString &servers);

    static QString securityOf(uint flags, uint wpa, uint rsn);          // open, owe, wep, psk, sae, enterprise
    static bool parseServers(const QString &text, QStringList &v4, QStringList &v6);
    // Conexões cruas, como o NetworkManager as devolve: só a parte do DNS muda
    static void applyDns(NMSettings &settings, const QStringList &v4, const QStringList &v6);

signals:
    void changed();
    void passwordNeeded(const QString &ssid);

private slots:
    void schedule();
    void connectionUpdated();
    void read();

private:
    void build(const QVariantMap &objects);
    void activate(const QString &connection, const QString &device);
    QTimer m_timer;
    QHash<QString, QVariantMap> m_settings;                             // caminho -> configuração já lida
    QVariantList m_wifi, m_wired, m_vpns;
    QVariantMap m_dns;
    QHash<QString, QString> m_savedWifi, m_apPath, m_apSecurity;        // por nome da rede
    QHash<QString, QString> m_active;                                   // conexão -> conexão ativa
    QString m_wifiDevice, m_summary, m_dnsDevice;
    struct { QString ssid, connection, active; bool seen = false; } m_attempt;
    bool m_watching = false, m_loaded = false, m_available = false, m_wifiHardware = true, m_wifiEnabled = false;
};
