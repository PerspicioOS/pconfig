// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Aparência: esquema de cores, cor de destaque, desfoque do KWin, fontes e papel de parede.
// Aplica com as ferramentas do próprio Plasma (plasma-apply-*), sem tocar no layout dos painéis.
class Appearance : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList schemes READ schemes NOTIFY changed)        // [{ value, text, dark }]
    Q_PROPERTY(QString scheme READ scheme NOTIFY changed)
    Q_PROPERTY(bool dark READ dark NOTIFY changed)
    Q_PROPERTY(QString accent READ accent NOTIFY changed)               // "#rrggbb"; vazio = a do esquema
    Q_PROPERTY(bool accentFromWallpaper READ accentFromWallpaper NOTIFY changed)
    Q_PROPERTY(bool blurSupported READ blurSupported NOTIFY changed)
    Q_PROPERTY(bool blur READ blur NOTIFY changed)
    Q_PROPERTY(int blurStrength READ blurStrength NOTIFY changed)       // 1 a 15
    Q_PROPERTY(QString fontFamily READ fontFamily NOTIFY changed)
    Q_PROPERTY(int fontSize READ fontSize NOTIFY changed)
    Q_PROPERTY(QString fixedFamily READ fixedFamily NOTIFY changed)
    Q_PROPERTY(QString wallpaper READ wallpaper NOTIFY changed)
    Q_PROPERTY(QVariantList wallpapers READ wallpapers NOTIFY wallpapersChanged)    // [{ path, name, preview }]
    Q_PROPERTY(bool busy READ busy NOTIFY changed)

public:
    explicit Appearance(QObject *parent = nullptr);
    QVariantList schemes() const { return m_schemes; }
    QString scheme() const { return m_scheme; }
    bool dark() const;
    QString accent() const { return m_accent; }
    bool accentFromWallpaper() const { return m_accentFromWallpaper; }
    bool blurSupported() const { return m_blurSupported; }
    bool blur() const { return m_blur; }
    int blurStrength() const { return m_blurStrength; }
    QString fontFamily() const { return m_fontFamily; }
    int fontSize() const { return m_fontSize; }
    QString fixedFamily() const { return m_fixedFamily; }
    QString wallpaper() const { return m_wallpaper; }
    QVariantList wallpapers();
    bool busy() const { return m_running > 0; }

    Q_INVOKABLE void reload();
    Q_INVOKABLE void setDark(bool dark);
    Q_INVOKABLE void setScheme(const QString &id);
    Q_INVOKABLE void setAccent(const QString &color);       // vazio = usar a do esquema de cores
    Q_INVOKABLE void setBlur(bool on);
    Q_INVOKABLE void setBlurStrength(int strength);
    Q_INVOKABLE QVariantList fontFamilies(bool fixed) const;
    Q_INVOKABLE void setFont(const QString &family, int size);
    Q_INVOKABLE void setFixedFont(const QString &family);
    Q_INVOKABLE void setWallpaper(const QString &path);

signals:
    void changed();
    void wallpapersChanged();

private:
    void run(const QString &program, const QStringList &args, const QString &error, const QString &scheme = {});
    QVariantList m_schemes, m_wallpapers;
    QString m_scheme, m_accent, m_fontFamily, m_fixedFamily, m_wallpaper;
    bool m_accentFromWallpaper = false, m_blur = true, m_blurSupported = false, m_wallpapersRead = false;
    quint64 m_wallpaperRequest = 0;
    int m_blurStrength = 15, m_fontSize = 10, m_running = 0;
};
