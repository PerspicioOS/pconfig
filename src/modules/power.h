// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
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
    Q_PROPERTY(QStringList profiles READ profiles NOTIFY profileChanged)    // power-saver, balanced, performance
    Q_PROPERTY(QString profile READ profile NOTIFY profileChanged)
    Q_PROPERTY(bool canSuspend READ canSuspend NOTIFY settingsChanged)
    Q_PROPERTY(bool hasLid READ hasLid NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap ac READ ac NOTIFY settingsChanged)           // { screenOff, suspend, lid }; tempo em s, 0 = nunca
    Q_PROPERTY(QVariantMap battery READ battery NOTIFY settingsChanged)

public:
    explicit Power(QObject *parent = nullptr);
    bool loaded() const { return m_loaded; }
    bool hasBattery() const { return m_hasBattery; }
    int percentage() const { return m_percentage; }
    QString batteryStatus() const { return m_batteryStatus; }
    int health() const { return m_health; }
    QStringList profiles() const { return m_profiles; }
    QString profile() const { return m_profile; }
    bool canSuspend() const { return m_canSuspend; }
    bool hasLid() const { return m_hasLid; }
    QVariantMap ac() const { return read(u"AC"); }
    QVariantMap battery() const { return read(u"Battery"); }

    Q_INVOKABLE void setProfile(const QString &profile);
    Q_INVOKABLE void setScreenOff(const QString &source, int seconds);      // source: AC ou Battery
    Q_INVOKABLE void setSuspend(const QString &source, int seconds);
    Q_INVOKABLE void setLid(const QString &source, int action);             // 0 nada, 1 suspender, 32 bloquear, 64 desligar a tela

signals:
    void batteryChanged();
    void profileChanged();
    void settingsChanged();

private slots:
    void readBattery();
    void readProfile();

private:
    QVariantMap read(QStringView source) const;
    void applied(bool ok);
    QString m_batteryStatus, m_profile, m_profileService, m_profilePath;
    QStringList m_profiles;
    int m_percentage = 0, m_health = -1;
    bool m_loaded = false, m_hasBattery = false, m_canSuspend = true, m_hasLid = false, m_virtual = false;
};
