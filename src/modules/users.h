// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Contas deste computador (AccountsService). Toda mudança passa pela autorização do Polkit.
class Users : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)      // [{ path, uid, name, realName, admin, me, icon, lastAdmin }]
    Q_PROPERTY(bool available READ available NOTIFY changed)

public:
    explicit Users(QObject *parent = nullptr);
    QVariantList list() const { return m_list; }
    bool available() const { return m_available; }

    // Devolvem uma frase de erro, ou vazio se o pedido foi aceito
    Q_INVOKABLE QString create(const QString &realName, const QString &name, const QString &password, const QString &again, bool admin);
    Q_INVOKABLE QString setPassword(const QString &path, const QString &password, const QString &again);
    Q_INVOKABLE void setRealName(const QString &path, const QString &realName);
    Q_INVOKABLE void setAdmin(const QString &path, bool admin);
    Q_INVOKABLE void setPicture(const QString &path, const QString &file);
    Q_INVOKABLE void remove(const QString &path, bool removeFiles);
    Q_INVOKABLE QString suggestName(const QString &realName) const;

    static QString nameError(const QString &name);
    static QString passwordError(const QString &password, const QString &again);
    static QString hashPassword(const QString &password);

signals:
    void changed();

private slots:
    void read();

private:
    QVariantMap find(const QString &path) const;
    void change(const QString &path, const QString &method, const QVariantList &args, const QString &done = {});
    QVariantList m_list;
    bool m_available = true;
    int m_serial = 0;
};
