// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Mouse e touchpad (KWin), layouts e repetição do teclado (KConfig) e atalhos (só leitura)
class Input : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // [{ sysName, name, touchpad, speed, canSpeed, natural, canNatural, left, canLeft, tap, canTap,
    //    typing, canTyping, flat, canFlat }]
    Q_PROPERTY(QVariantList devices READ devices NOTIFY devicesChanged)
    Q_PROPERTY(bool devicesLoaded READ devicesLoaded NOTIFY devicesChanged)
    Q_PROPERTY(QVariantList layouts READ layouts NOTIFY keyboardChanged)    // [{ layout, variant, text }]
    Q_PROPERTY(int repeatDelay READ repeatDelay NOTIFY keyboardChanged)     // ms
    Q_PROPERTY(int repeatRate READ repeatRate NOTIFY keyboardChanged)       // por segundo
    Q_PROPERTY(int numLock READ numLock NOTIFY keyboardChanged)             // 0 liga, 1 desliga, 2 não muda

public:
    explicit Input(QObject *parent = nullptr);
    QVariantList devices() const { return m_devices; }
    bool devicesLoaded() const { return m_devicesLoaded; }
    QVariantList layouts() const { return m_layouts; }
    int repeatDelay() const { return m_repeatDelay; }
    int repeatRate() const { return m_repeatRate; }
    int numLock() const { return m_numLock; }

    // property: pointerAcceleration, naturalScroll, leftHanded, tapToClick, disableWhileTyping, pointerAccelerationProfileFlat
    Q_INVOKABLE void setDevice(const QString &sysName, const QString &property, const QVariant &value);
    Q_INVOKABLE QVariantList allLayouts();                              // [{ value: "br|abnt2", text }]
    Q_INVOKABLE void addLayout(const QString &value);
    Q_INVOKABLE void removeLayout(int index);
    Q_INVOKABLE void preferLayout(int index);                           // passa para o começo da lista
    Q_INVOKABLE void setRepeat(int delay, int rate);
    Q_INVOKABLE void setNumLock(int mode);
    Q_INVOKABLE QVariantList shortcuts() const;                         // [{ label, value }]

    // rules: caminho do evdev.xml. Devolve pares "layout|variante" -> nome em inglês
    static QList<QPair<QString, QString>> parseLayouts(const QString &rules);

signals:
    void devicesChanged();
    void keyboardChanged();

private slots:
    void readDevices();

private:
    void readKeyboard();
    void saveLayouts(const QStringList &layouts, const QStringList &variants);
    QString layoutText(const QString &layout, const QString &variant);
    QVariantList m_devices, m_layouts, m_all;
    QHash<QString, QString> m_names;
    int m_repeatDelay = 600, m_repeatRate = 25, m_numLock = 2, m_pending = 0;
    bool m_devicesLoaded = false;
};
