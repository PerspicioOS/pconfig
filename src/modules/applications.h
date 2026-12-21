// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Aplicativos padrão (KService, em ~/.config/mimeapps.list) e início automático (XDG autostart)
class Applications : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList defaults READ defaults NOTIFY defaultsChanged)      // [{ key, label, value, options }]
    Q_PROPERTY(QVariantList autostart READ autostart NOTIFY autostartChanged)   // [{ file, name, comment, enabled, system }]

public:
    explicit Applications(QObject *parent = nullptr);
    QVariantList defaults() const { return m_defaults; }
    QVariantList autostart() const { return m_autostart; }

    Q_INVOKABLE void setDefault(const QString &key, const QString &app);
    Q_INVOKABLE QVariantList installed() const;                     // [{ value, text }]
    Q_INVOKABLE void addAutostart(const QString &app);
    Q_INVOKABLE void setAutostart(const QString &file, bool enabled);
    Q_INVOKABLE void removeAutostart(const QString &file);          // vai para a lixeira

signals:
    void defaultsChanged();
    void autostartChanged();

private:
    void readDefaults();
    void readAutostart();
    QVariantList m_defaults, m_autostart;
};
