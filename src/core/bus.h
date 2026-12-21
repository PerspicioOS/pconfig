// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDBusConnection>
#include <QDBusMessage>
#include <QObject>
#include <QVariantMap>
#include <functional>

// Chamadas D-Bus assíncronas. Nada aqui bloqueia a interface.
namespace Bus {

struct Target
{
    QDBusConnection bus;
    QString service, path, iface;
};
inline Target system(const QString &service, const QString &path, const QString &iface)
{
    return {QDBusConnection::systemBus(), service, path, iface};
}
inline Target session(const QString &service, const QString &path, const QString &iface)
{
    return {QDBusConnection::sessionBus(), service, path, iface};
}

struct Reply
{
    QVariantList args;          // já convertidos por plain()
    QString error;              // vazio = deu certo; senão, uma frase para o usuário
    QString errorName;
    bool ok() const { return error.isEmpty(); }
    QVariant value() const { return args.value(0); }
};
using Callback = std::function<void(const Reply &)>;

// interactive: o serviço pode pedir a senha pelo Polkit. A resposta é descartada se "context" morrer.
void call(const Target &t, const QString &method, const QVariantList &args, QObject *context, Callback callback = {}, bool interactive = false);
void get(const Target &t, const QString &property, QObject *context, std::function<void(const QVariant &)> callback);
void getAll(const Target &t, QObject *context, std::function<void(const QVariantMap &, bool ok)> callback);
void set(const Target &t, const QString &property, const QVariant &value, QObject *context, Callback callback = {}, bool interactive = false);
void emitSignal(const QString &path, const QString &iface, const QString &name, const QVariantList &args = {});

// Tira as embalagens do D-Bus (QDBusVariant, QDBusArgument, caminhos) e devolve só tipos comuns
QVariant plain(const QVariant &value);
QString friendlyError(const QString &name, const QString &message);

// Avisa por "slot" (SLOT(x())) quando qualquer propriedade mudar em "path" (vazio = todos)
void watchProperties(const QDBusConnection &bus, const QString &service, const QString &path, QObject *receiver, const char *slot);
}
