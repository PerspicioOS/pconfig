// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QTimer>
#include <QVariantList>

// Bateria (UPower), modo de energia (power-profiles-daemon) e tempos de espera (PowerDevil do KDE)
class Power : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool loaded READ loaded NOTIFY batteryChanged)
    Q_PROPERTY(bool hasBattery READ hasBattery NOTIFY batteryChanged)
    Q_PROPERTY(int percentage READ percentage NOTIFY batteryChanged)
    Q_PROPERTY(QString batteryStatus READ batteryStatus NOTIFY batteryChanged)
    Q_PROPERTY(int health READ health NOTIFY batteryChanged)            // %; -1: a bateria não informa
    Q_PROPERTY(QVariantMap chargeLimit READ chargeLimit NOTIFY batteryChanged)      // { supported, enabled, start, end }
    Q_PROPERTY(QVariantList peripherals READ peripherals NOTIFY batteryChanged)     // { name, percentage }: mouse, fone…
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY profileChanged)    // power-saver, balanced, performance
    Q_PROPERTY(QString profile READ profile NOTIFY profileChanged)
    Q_PROPERTY(bool canSuspend READ canSuspend NOTIFY settingsChanged)
    Q_PROPERTY(bool hasLid READ hasLid NOTIFY settingsChanged)
    Q_PROPERTY(bool canHibernate READ canHibernate NOTIFY settingsChanged)
    Q_PROPERTY(QList<int> sleepModes READ sleepModes NOTIFY settingsChanged)
    // Por fonte. Tempos em s, 0 = nunca (em "locked", 0 = na hora). Ações: ver Action
    // { dim, screenOff, locked, lockFirst, suspend, sleepMode, lid, lidIgnored, button, profile }
    Q_PROPERTY(QVariantMap ac READ ac NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap battery READ battery NOTIFY settingsChanged)
    // { low, critical, criticalAction, peripheralLow, pauseMedia }
    Q_PROPERTY(QVariantMap general READ general NOTIFY settingsChanged)
    Q_PROPERTY(bool customized READ customized NOTIFY settingsChanged)  // há escolhas que "Voltar ao padrão" apagaria

public:
    // Mesmos números do PowerDevil (powerdevilenums.h)
    enum Action { Nothing = 0, Sleep = 1, Hibernate = 2, Shutdown = 8, Ask = 16, Lock = 32, ScreenOff = 64 };
    Q_ENUM(Action)

    explicit Power(QObject *parent = nullptr);
    bool loaded() const { return m_loaded; }
    bool hasBattery() const { return m_hasBattery; }
    int percentage() const { return m_percentage; }
    QString batteryStatus() const { return m_batteryStatus; }
    int health() const { return m_health; }
    QVariantMap chargeLimit() const { return m_chargeLimit; }
    QVariantList peripherals() const { return m_peripherals; }
    QStringList profiles() const { return m_profiles; }
    QString profile() const { return m_profile; }
    bool canSuspend() const { return m_canSuspend; }
    bool canHibernate() const { return m_canHibernate; }
    QList<int> sleepModes() const;
    bool hasLid() const { return m_hasLid; }
    QVariantMap ac() const { return read(u"AC"); }
    QVariantMap battery() const { return read(u"Battery"); }
    QVariantMap general() const;
    bool customized() const;

    Q_INVOKABLE void setProfile(const QString &profile);
    Q_INVOKABLE void setScreenOff(const QString &source, int seconds);      // source: AC ou Battery
    Q_INVOKABLE void setSuspend(const QString &source, int seconds);
    Q_INVOKABLE void setLid(const QString &source, int action);
    Q_INVOKABLE void setDim(const QString &source, int seconds);
    Q_INVOKABLE void setLocked(const QString &source, int seconds);
    Q_INVOKABLE void setLockFirst(const QString &source, bool on);
    Q_INVOKABLE void setSleepMode(const QString &source, int mode);         // 1 memória, 2 memória e disco, 3 hibernar depois
    Q_INVOKABLE void setLidIgnored(const QString &source, bool on);         // com outra tela conectada
    Q_INVOKABLE void setButton(const QString &source, int action);
    Q_INVOKABLE void setSourceProfile(const QString &source, const QString &profile);   // vazio: não trocar
    Q_INVOKABLE void setLow(int percent);
    Q_INVOKABLE void setCritical(int percent);
    Q_INVOKABLE void setCriticalAction(int action);
    Q_INVOKABLE void setPeripheralLow(int percent);
    Q_INVOKABLE void setPauseMedia(bool on);
    Q_INVOKABLE void setChargeLimit(bool on);
    Q_INVOKABLE void reload();              // outro programa pode ter mudado o arquivo
    Q_INVOKABLE void restoreDefaults();     // não mexe no limite de carga nem no modo de energia em uso

signals:
    void batteryChanged();
    void profileChanged();
    void settingsChanged();

private slots:
    void batteryEvent();
    void readDevices();
    void readProfile();

private:
    void readBattery();
    bool canDo(int action) const;
    QVariantMap read(QStringView source) const;
    void applied(bool ok);
    QString m_batteryStatus, m_profile, m_profileService, m_profilePath;
    QStringList m_profiles, m_limited;      // m_limited: baterias que aceitam limite de carga
    QVariantMap m_chargeLimit;
    QVariantList m_peripherals;
    QTimer m_batteryTimer;
    quint64 m_devicesRequest = 0;
    int m_percentage = 0, m_health = -1;
    bool m_loaded = false, m_hasBattery = false, m_canSuspend = true, m_canHibernate = false, m_canHybrid = false, m_canDelay = false, m_hasLid = false, m_virtual = false;
};
