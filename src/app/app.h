// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QSettings>
#include <QVariantMap>

// O próprio PConfig: nome, avisos, janelas do KDE e preferências da janela
class App : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(QString displayName READ displayName CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString startPage READ startPage CONSTANT)
    Q_PROPERTY(bool blur READ blur WRITE setBlur NOTIFY blurChanged)

public:
    explicit App(QObject *parent);      // sem argumento padrão: o QML usa create()
    ~App() override;
    static App *create(QQmlEngine *, QJSEngine *);

    // Aviso curto na base da janela. Pode ser chamado por qualquer módulo.
    static void notify(const QString &message);
    // Mostra o erro, se houver. Devolve true quando deu certo.
    static bool check(const QString &error);
    static bool check(bool saved);

    // "Configurações" no idioma do sistema; o nome oficial, PConfig, não muda
    static QString displayName();
    QString version() const { return QStringLiteral(PCONFIG_VERSION); }
    QString startPage() const { return m_startPage; }
    void setStartPage(const QString &page) { m_startPage = page; }
    bool blur() const { return m_blur; }
    void setBlur(bool on);

    Q_INVOKABLE bool hasModule(const QString &id) const;    // o módulo do KDE está instalado?
    Q_INVOKABLE void openModule(const QString &id);
    Q_INVOKABLE void openSystemSettings();
    Q_INVOKABLE bool hasProgram(const QString &name) const;
    Q_INVOKABLE void launch(const QString &program);        // só programas da lista em app.cpp
    Q_INVOKABLE void copy(const QString &text);
    Q_INVOKABLE void promptReboot();                        // a pergunta do próprio Plasma
    Q_INVOKABLE void promptLogout();
    Q_INVOKABLE QString bytes(qreal value) const;
    // Janela de escolha de arquivo do sistema (portal); responde em imagePicked com o mesmo "purpose"
    Q_INVOKABLE void pickImage(const QString &title, const QString &purpose);

signals:
    void imagePicked(const QString &purpose, const QString &path);
    void notified(const QString &message);
    void blurChanged();
    void pageRequested(const QString &page);

private slots:
    void onPicked(uint response, const QVariantMap &results);

private:
    QSettings m_settings;
    QString m_pickPurpose, m_pickHandle;
    QString m_startPage;
    bool m_blur;
};
