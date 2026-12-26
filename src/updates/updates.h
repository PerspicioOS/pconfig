// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "packagekit.h"
#include "recovery.h"

#include <QElapsedTimer>
#include <QPointer>
#include <QQmlEngine>
#include <QSettings>
#include <QTimer>

// Central de atualizações do sistema: pacotes do APT, pelo PackageKit (o mesmo serviço da PStore).
// O que é de quem está em classify.h.
class Updates : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    // [{ id, name, summary, from, to, size, group, security }]; group: security, kernel, driver, app, system.
    // Uma correção do kernel fica em "kernel", com security verdadeiro.
    Q_PROPERTY(QVariantList items READ items NOTIFY itemsChanged)
    Q_PROPERTY(int held READ held NOTIFY itemsChanged)                  // retidas pelo sistema
    Q_PROPERTY(int heldSecurity READ heldSecurity NOTIFY itemsChanged)  // delas, quantas são de segurança
    Q_PROPERTY(int storeApps READ storeApps NOTIFY itemsChanged)        // aplicativos deixados para a PStore
    Q_PROPERTY(qreal totalSize READ totalSize NOTIFY itemsChanged)      // bytes
    Q_PROPERTY(bool loaded READ loaded NOTIFY itemsChanged)
    Q_PROPERTY(QString error READ error NOTIFY itemsChanged)
    Q_PROPERTY(QDateTime lastCheck READ lastCheck NOTIFY itemsChanged)
    // "", "refresh" (consultando a internet), "list", "plan" (calculando), "install"
    Q_PROPERTY(QString activity READ activity NOTIFY activityChanged)
    Q_PROPERTY(int percent READ percent NOTIFY progressChanged)         // -1: indeterminado
    Q_PROPERTY(QString status READ status NOTIFY progressChanged)
    Q_PROPERTY(bool cancelable READ cancelable NOTIFY progressChanged)
    Q_PROPERTY(bool waiting READ waiting NOTIFY progressChanged)        // outro programa está usando os pacotes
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
    int heldSecurity() const { return m_heldSecurity; }
    int storeApps() const { return m_storeApps; }
    qreal totalSize() const { return m_totalSize; }
    bool loaded() const { return m_loaded; }
    QString error() const { return m_error; }
    QDateTime lastCheck() const { return m_lastCheck; }
    QString activity() const { return m_activity; }
    int percent() const { return m_percent; }
    QString status() const { return m_status; }
    bool cancelable() const { return m_waiting || (m_transaction && m_transaction->allowCancel() && !m_cancelling); }
    bool waiting() const { return m_waiting && m_queued; }
    bool rebootNeeded() const { return m_rebootNeeded; }
    QString rebootReason() const { return m_rebootReason; }
    int autoCheck() const { return m_autoCheck; }
    bool autoInstall() const { return m_autoInstall; }
    bool timerActive() const { return m_timerActive; }
    QVariantList history() const { return m_history; }

    Q_INVOKABLE void open();                        // ao entrar na seção
    Q_INVOKABLE void close() { m_open = false; }    // ao sair dela
    Q_INVOKABLE void check(bool refresh);           // refresh: consulta os repositórios
    // securityOnly: todas as correções de segurança, inclusive as do kernel. Calcula o que muda e emite
    // planReady; nada é alterado ainda.
    Q_INVOKABLE void prepare(bool securityOnly);
    Q_INVOKABLE void install();                     // executa o plano mostrado
    Q_INVOKABLE void discardPlan();
    Q_INVOKABLE void cancel();
    Q_INVOKABLE void setAutoCheck(int days);        // pede a senha de administrador
    Q_INVOKABLE void loadHistory();
    Q_INVOKABLE void restartNow();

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

private slots:
    void onTransactionsChanged(const QStringList &running);
    void onUpdatesChanged();

private:
    void list(std::function<void()> then = {});
    void classify(std::function<void()> then);
    void addVersionsAndSizes();
    void finishList();
    void setActivity(const QString &a);
    void track(PkTransaction *t);
    void whenFree(std::function<void(bool waited)> action);
    void checkFree(bool waited);
    void run();
    void finishInstall(const QStringList &ids, const PkTransaction::Result &result);
    void readReboot();
    void updateReboot();
    void rememberRestart(const QStringList &packages);
    void readAutoCheck();

    QSettings m_settings;
    std::unique_ptr<RecoveryProvider> m_recovery;
    QPointer<PkTransaction> m_transaction;
    QVariantList m_items, m_history;
    QStringList m_plan;                 // ids aprovados para instalar
    std::function<void(bool)> m_waiting;    // espera o serviço de pacotes ficar livre
    std::function<void()> m_afterList;
    QTimer m_retry, m_relist;
    QElapsedTimer m_sinceOwn;           // desde a última operação feita aqui
    QStringList m_heldNames;
    int m_rebootScanSerial = 0;
    bool m_restartRequestPending = false;
    RecoveryProvider::Change m_change;
    QString m_error, m_activity, m_status, m_rebootReason;
    QDateTime m_lastCheck;
    qreal m_totalSize = 0;
    int m_held = 0, m_heldSecurity = 0, m_storeApps = 0, m_serial = 0, m_percent = -1, m_autoCheck = -1;
    bool m_open = false, m_queued = false, m_planSecurity = false, m_rebootKernelBuild = false;
    bool m_loaded = false, m_cancelling = false, m_rebootNeeded = false, m_autoInstall = false, m_timerActive = true;
};
