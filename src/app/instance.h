// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QObject>

// Uma janela só, pelo D-Bus da sessão (org.perspicioos.PConfig). Não é um serviço: o nome existe
// apenas enquanto a janela está aberta.
class Instance : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.perspicioos.PConfig")

public:
    // Falso: já existe outra janela
    bool claim()
    {
        QDBusConnection bus = QDBusConnection::sessionBus();
        if (!bus.isConnected())
            return true;
        bus.registerObject(QStringLiteral("/org/perspicioos/PConfig"), this, QDBusConnection::ExportScriptableSlots);
        return bus.registerService(QStringLiteral("org.perspicioos.PConfig"));
    }
    void forward(const QString &page)
    {
        const QString name = QStringLiteral("org.perspicioos.PConfig");
        QDBusMessage msg = QDBusMessage::createMethodCall(name, QStringLiteral("/org/perspicioos/PConfig"), name, QStringLiteral("Open"));
        msg << page << qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
        QDBusConnection::sessionBus().call(msg, QDBus::Block, 3000);
    }

public slots:
    Q_SCRIPTABLE void Open(const QString &page, const QString &token) { emit openRequested(page, token); }

signals:
    void openRequested(const QString &page, const QString &token);
};
