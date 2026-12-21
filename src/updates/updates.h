// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "packagekit.h"
#include "recovery.h"

#include <QPointer>
#include <QQmlEngine>
#include <QSettings>

// Central de atualizações do sistema: pacotes do APT, pelo PackageKit (o mesmo serviço da PStore).
class Updates : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // [{ id, name, summary, from, to, size, kind }]; kind: security, kernel, other
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
    Q_PROPERTY(int held READ held NOTIFY itemsChanged)                  // retidas pelo sistema
    Q_PROPERTY(qreal totalSize READ totalSize NOTIFY itemsChanged)      // bytes
    Q_PROPERTY(bool loaded READ loaded NOTIFY itemsChanged)
    Q_PROPERTY(QString error READ error NOTIFY itemsChanged)
    Q_PROPERTY(QDateTime lastCheck READ lastCheck NOTIFY itemsChanged)
    // "", "refresh" (consultando a internet), "list", "plan" (calculando), "install"
    Q_PROPERTY(QString activity READ activity NOTIFY activityChanged)
    Q_PROPERTY(int percent READ percent NOTIFY progressChanged)         // -1: indeterminado
    Q_PROPERTY(QString status READ status NOTIFY progressChanged)
    Q_PROPERTY(bool cancelable READ cancelable NOTIFY progressChanged)
    Q_PROPERTY(bool rebootNeeded READ rebootNeeded NOTIFY rebootChanged)
    Q_PROPERTY(QString rebootReason READ rebootReason NOTIFY rebootChanged)
    Q_PROPERTY(int autoCheck READ autoCheck NOTIFY autoCheckChanged)    // dias; 0 = nunca; -1 = lendo
    Q_PROPERTY(bool autoInstall READ autoInstall NOTIFY autoCheckChanged)   // unattended-upgrades ligado
    Q_PROPERTY(bool timerActive READ timerActive NOTIFY autoCheckChanged)
    Q_PROPERTY(QVariantList history READ history NOTIFY historyChanged)

public:
    explicit Updates(QObject *parent = nullptr);

    QVariantList items() const { return m_items; }
    int held() const { return m_held; }
    qreal totalSize() const { return m_totalSize; }
    bool loaded() const { return m_loaded; }
    QString error() const { return m_error; }
    QDateTime lastCheck() const { return m_lastCheck; }
    QString activity() const { return m_activity; }
    int percent() const { return m_percent; }
    QString status() const { return m_status; }
    bool cancelable() const { return m_transaction && m_transaction->allowCancel() && !m_cancelling; }
    bool rebootNeeded() const { return m_rebootNeeded; }
    QString rebootReason() const { return m_rebootReason; }
    int autoCheck() const { return m_autoCheck; }
    bool autoInstall() const { return m_autoInstall; }
    bool timerActive() const { return m_timerActive; }
    QVariantList history() const { return m_history; }

    Q_INVOKABLE void open();                        // ao entrar na seção
    Q_INVOKABLE void check(bool refresh);           // refresh: consulta os repositórios
    // kind: "security" ou "" (tudo). Calcula o que muda e emite planReady; nada é alterado ainda.
    Q_INVOKABLE void prepare(const QString &kind);
    Q_INVOKABLE void install();                     // executa o plano mostrado
    Q_INVOKABLE void discardPlan();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void setAutoCheck(int days);        // pede a senha de administrador
    Q_INVOKABLE void loadHistory();

    static QString kindOf(uint info, const QString &id);
    static int parsePeriodic(const QString &dump, const QString &key);      // saída do apt-config

signals:
    void itemsChanged();
    void activityChanged();
    void progressChanged();
    void rebootChanged();
    void autoCheckChanged();
    void historyChanged();
    void planReady(const QVariantMap &plan);
    void failed(const QString &title, const QString &message, const QString &details);
    void installed(int count);

private:
    void list();
    void addVersionsAndSizes();
    void finishList();
    void setActivity(const QString &a);
    void track(PkTransaction *t);
    void whenFree(std::function<void()> action);
    void run();
    void readReboot();
    void readAutoCheck();

    QSettings m_settings;
    std::unique_ptr<RecoveryProvider> m_recovery;
    QPointer<PkTransaction> m_transaction;
    QVariantList m_items, m_history;
    QStringList m_plan;                 // ids aprovados para instalar
    RecoveryProvider::Change m_change;
    QString m_error, m_activity, m_status, m_rebootReason;
    QDateTime m_lastCheck;
    qreal m_totalSize = 0;
    int m_held = 0, m_percent = -1, m_autoCheck = -1;
    bool m_loaded = false, m_cancelling = false, m_rebootNeeded = false, m_autoInstall = false, m_timerActive = true;
};
