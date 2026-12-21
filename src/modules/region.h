// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Idioma e formatos (plasma-localerc). Valem na próxima vez que a pessoa entrar na sessão.
class Region : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList locales READ locales NOTIFY changed)        // [{ value, text }], só os já gerados
    Q_PROPERTY(QString language READ language NOTIFY changed)
    Q_PROPERTY(QString formats READ formats NOTIFY changed)             // vazio: igual ao idioma; "custom": misturado
    Q_PROPERTY(QVariantList examples READ examples NOTIFY changed)      // [{ label, value }]
    Q_PROPERTY(bool pending READ pending NOTIFY changed)                // mudou e ainda não vale nesta sessão

public:
    explicit Region(QObject *parent = nullptr);
    QVariantList locales() const { return m_locales; }
    QString language() const { return m_language; }
    QString formats() const { return m_formats; }
    QVariantList examples() const;
    bool pending() const { return m_pending; }

    Q_INVOKABLE void setLanguage(const QString &locale);
    Q_INVOKABLE void setFormats(const QString &locale);                 // vazio: igual ao idioma

    static QStringList parseLocales(const QByteArray &output);          // saída de "locale -a"
    static QString localeText(const QString &locale);

signals:
    void changed();

private:
    void read();
    bool known(const QString &locale) const;
    QVariantList m_locales;
    QString m_language, m_formats;
    bool m_pending = false;
};
