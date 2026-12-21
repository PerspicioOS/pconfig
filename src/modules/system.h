// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDateTime>
#include <QObject>
#include <QQmlEngine>
#include <QVariantList>

// Informações do computador e do sistema (seções Sistema e Sobre) e data e hora (timedated)
class System : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QVariantList hardware READ hardware CONSTANT)        // [{ label, value }]
    Q_PROPERTY(QVariantList software READ software CONSTANT)
    Q_PROPERTY(QString distribution READ distribution CONSTANT)
    Q_PROPERTY(bool timeAvailable READ timeAvailable NOTIFY timeChanged)
    Q_PROPERTY(QString timezone READ timezone NOTIFY timeChanged)
    Q_PROPERTY(bool ntp READ ntp NOTIFY timeChanged)
    Q_PROPERTY(bool canNtp READ canNtp NOTIFY timeChanged)
    Q_PROPERTY(bool synchronized READ synchronized NOTIFY timeChanged)

public:
    explicit System(QObject *parent = nullptr);
    QVariantList hardware() const;
    QVariantList software() const;
    QString distribution() const;
    bool timeAvailable() const { return m_timeAvailable; }
    QString timezone() const { return m_timezone; }
    bool ntp() const { return m_ntp; }
    bool canNtp() const { return m_canNtp; }
    bool synchronized() const { return m_synchronized; }

    Q_INVOKABLE QVariantList timezones() const;                     // [{ value, text }]
    Q_INVOKABLE QString timezoneText(const QString &id) const;
    Q_INVOKABLE void setTimezone(const QString &id);
    Q_INVOKABLE void setNtp(bool on);
    // "dd/MM/aaaa" e "hh:mm"; devolve false se não for uma data válida
    Q_INVOKABLE bool setDateTime(const QString &date, const QString &time);
    Q_INVOKABLE QString currentDate() const;
    Q_INVOKABLE QString currentTime() const;
    Q_INVOKABLE QString report() const;                             // texto para copiar

    static QDateTime parseDateTime(const QString &date, const QString &time);

signals:
    void timeChanged();

private slots:
    void readTime();

private:
    void timedate(const QString &method, const QVariantList &args);
    bool m_timeAvailable = true, m_ntp = false, m_canNtp = false, m_synchronized = false;
    QString m_timezone;
};
