// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>
#include <functional>

// Aplicativos padrão (KService, em ~/.config/mimeapps.list) e início automático (XDG autostart)
class Applications : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList defaults READ defaults NOTIFY defaultsChanged)      // [{ key, label, value, others, options }]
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

    // Formatos que passam para o aplicativo escolhido: os principais que ele abre e, dos outros da família,
    // só os que seguiam o padrão. Uma escolha à parte para um formato menos comum é respeitada.
    static QStringList typesFor(const QStringList &main, const QString &family, const QStringList &supported,
                                const std::function<bool(const QString &)> &followsMain);

signals:
    void defaultsChanged();
    void autostartChanged();

private:
    void readDefaults();
    void readAutostart();
    int m_serial = 0;
    QVariantList m_defaults, m_autostart;
};
