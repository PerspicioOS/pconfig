// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDBusContext>
#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

// Bluetooth pelo BlueZ
class Bluetooth : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool watching READ watching WRITE setWatching NOTIFY changed)    // só com a seção aberta
    Q_PROPERTY(bool loaded READ loaded NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)            // há um adaptador
    Q_PROPERTY(bool powered READ powered NOTIFY changed)
    Q_PROPERTY(bool discovering READ discovering NOTIFY changed)
    Q_PROPERTY(QString name READ name NOTIFY changed)
    // [{ path, name, kind, paired, connected, battery, busy }]
    Q_PROPERTY(QVariantList known READ known NOTIFY changed)
    Q_PROPERTY(QVariantList nearby READ nearby NOTIFY changed)

public:
    explicit Bluetooth(QObject *parent = nullptr);
    bool watching() const { return m_watching; }
    void setWatching(bool on);
    bool loaded() const { return m_loaded; }
    bool available() const { return !m_adapter.isEmpty(); }
    bool powered() const { return m_powered; }
    bool discovering() const { return m_discovering; }
    QString name() const { return m_name; }
    QVariantList known() const { return m_known; }
    QVariantList nearby() const { return m_nearby; }

    Q_INVOKABLE void setPowered(bool on);
    Q_INVOKABLE void discover(bool on);
    Q_INVOKABLE void pair(const QString &path);
    Q_INVOKABLE void setConnected(const QString &path, bool on);
    Q_INVOKABLE void remove(const QString &path);
    Q_INVOKABLE void answer(bool accept, const QString &text);          // resposta à pergunta do pareamento

signals:
    void changed();
    void confirmCode(const QString &device, const QString &code);       // o mesmo número aparece lá?
    void showCode(const QString &device, const QString &code);          // digite este número no dispositivo
    void askCode(const QString &device);                                // digite o número do dispositivo
    void pairingFinished();

private slots:
    void schedule();
    void read();

private:
    friend class BluetoothAgent;
    void busy(const QString &path, bool on);
    QString deviceName(const QString &path) const;
    QTimer m_timer;
    class BluetoothAgent *m_agent = nullptr;
    QVariantList m_known, m_nearby;
    QStringList m_busy;
    QString m_adapter, m_name, m_pairing;
    bool m_watching = false, m_loaded = false, m_powered = false, m_discovering = false, m_wantDiscovery = false;
};

// Só existe durante um pareamento iniciado aqui, e só responde sobre esse dispositivo. Fora disso, os
// pedidos de pareamento continuam com o KDE.
class BluetoothAgent : public QObject, protected QDBusContext
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.bluez.Agent1")

public:
    explicit BluetoothAgent(Bluetooth *owner) : QObject(owner), m_owner(owner) {}
    void reply(bool accept, const QString &text);

public slots:
    void Release() {}
    void Cancel();
    QString RequestPinCode(const QDBusObjectPath &device);
    uint RequestPasskey(const QDBusObjectPath &device);
    void DisplayPinCode(const QDBusObjectPath &device, const QString &code);
    void DisplayPasskey(const QDBusObjectPath &device, uint code, ushort entered);
    void RequestConfirmation(const QDBusObjectPath &device, uint code);
    void RequestAuthorization(const QDBusObjectPath &device);
    void AuthorizeService(const QDBusObjectPath &device, const QString &uuid);

private:
    bool accepts(const QDBusObjectPath &device);
    Bluetooth *m_owner;
    QDBusMessage m_question;
    bool m_waiting = false;
};
