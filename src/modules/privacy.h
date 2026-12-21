// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Histórico de uso, bloqueio de tela, envio de dados do KDE e permissões concedidas aos aplicativos
class Privacy : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool rememberHistory READ rememberHistory NOTIFY changed)
    Q_PROPERTY(bool autoLock READ autoLock NOTIFY changed)
    Q_PROPERTY(int lockMinutes READ lockMinutes NOTIFY changed)
    Q_PROPERTY(bool lockOnResume READ lockOnResume NOTIFY changed)
    Q_PROPERTY(bool feedback READ feedback NOTIFY changed)              // telemetria do KDE
    Q_PROPERTY(QVariantList permissions READ permissions NOTIFY permissionsChanged)     // [{ table, id, app, what, allowed }]
    Q_PROPERTY(bool permissionsAvailable READ permissionsAvailable NOTIFY permissionsChanged)

public:
    explicit Privacy(QObject *parent = nullptr);
    bool rememberHistory() const;
    bool autoLock() const;
    int lockMinutes() const;
    bool lockOnResume() const;
    bool feedback() const;
    QVariantList permissions() const { return m_permissions; }
    bool permissionsAvailable() const { return m_available; }

    Q_INVOKABLE void setRememberHistory(bool on);
    Q_INVOKABLE void clearHistory();
    Q_INVOKABLE void setAutoLock(int minutes);                          // 0 = nunca
    Q_INVOKABLE void setLockOnResume(bool on);
    Q_INVOKABLE void disableFeedback();
    Q_INVOKABLE void forgetPermission(const QString &table, const QString &id, const QString &app);

signals:
    void changed();
    void permissionsChanged();

private:
    void readPermissions();
    void lockApplied(bool ok);
    QVariantList m_permissions;
    bool m_available = false;
};
