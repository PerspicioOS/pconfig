// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "bus.h"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusSignature>
#include <QDBusVariant>

using namespace Qt::StringLiterals;

static const QString kProperties = u"org.freedesktop.DBus.Properties"_s;

static QVariant fromArgument(const QDBusArgument &arg)
{
    switch (arg.currentType()) {
    case QDBusArgument::BasicType:
    case QDBusArgument::VariantType:
        return Bus::plain(arg.asVariant());
    case QDBusArgument::ArrayType: {
        QVariantList list;
        arg.beginArray();
        while (!arg.atEnd())
            list.append(fromArgument(arg));
        arg.endArray();
        return list;
    }
    case QDBusArgument::StructureType: {
        QVariantList list;
        arg.beginStructure();
        while (!arg.atEnd())
            list.append(fromArgument(arg));
        arg.endStructure();
        return list;
    }
    case QDBusArgument::MapType: {
        QVariantMap map;
        arg.beginMap();
        while (!arg.atEnd()) {
            arg.beginMapEntry();
            const QString key = fromArgument(arg).toString();
            map.insert(key, fromArgument(arg));
            arg.endMapEntry();
        }
        arg.endMap();
        return map;
    }
    default:
        return {};
    }
}

QVariant Bus::plain(const QVariant &value)
{
    const int type = value.userType();
    if (type == qMetaTypeId<QDBusVariant>())
        return plain(value.value<QDBusVariant>().variant());
    if (type == qMetaTypeId<QDBusObjectPath>())
        return value.value<QDBusObjectPath>().path();
    if (type == qMetaTypeId<QDBusSignature>())
        return value.value<QDBusSignature>().signature();
    if (type == qMetaTypeId<QList<QDBusObjectPath>>()) {
        QStringList out;
        for (const QDBusObjectPath &p : value.value<QList<QDBusObjectPath>>())
            out.append(p.path());
        return out;
    }
    if (type == qMetaTypeId<QDBusArgument>())
        return fromArgument(value.value<QDBusArgument>());
    if (type == QMetaType::QVariantMap) {
        QVariantMap map = value.toMap();
        for (auto it = map.begin(); it != map.end(); ++it)
            *it = plain(*it);
        return map;
    }
    if (type == QMetaType::QVariantList) {
        QVariantList list = value.toList();
        for (QVariant &v : list)
            v = plain(v);
        return list;
    }
    return value;
}

QString Bus::friendlyError(const QString &name, const QString &message)
{
    const auto tr = [](const char *s) { return QCoreApplication::translate("Bus", s); };
    if (name.contains("NotAuthorized"_L1) || name.contains("PermissionDenied"_L1) || name.contains("AccessDenied"_L1)
        || name.contains("InteractiveAuthorizationRequired"_L1) || message.contains("not authorized"_L1, Qt::CaseInsensitive))
        return tr("A autorização não foi concedida. Nada foi alterado.");
    if (name.endsWith("ServiceUnknown"_L1) || name.endsWith("NameHasNoOwner"_L1) || name.contains("Spawn"_L1))
        return tr("O serviço do sistema responsável por isto não está disponível.");
    if (name.endsWith("NoReply"_L1) || name.endsWith("Timeout"_L1) || name.endsWith("TimedOut"_L1))
        return tr("O serviço do sistema não respondeu a tempo.");
    return message.isEmpty() ? tr("O sistema não conseguiu concluir a operação.")
                             : tr("O sistema não conseguiu concluir a operação: %1").arg(message);
}

void Bus::call(const Target &t, const QString &method, const QVariantList &args, QObject *context, Callback callback, bool interactive)
{
    QDBusMessage msg = QDBusMessage::createMethodCall(t.service, t.path, t.iface, method);
    msg.setArguments(args);
    msg.setInteractiveAuthorizationAllowed(interactive);
    // Com senha, a pessoa pode demorar a digitar
    auto *watcher = new QDBusPendingCallWatcher(t.bus.asyncCall(msg, interactive ? 10 * 60 * 1000 : 30 * 1000), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context, [callback = std::move(callback)](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        if (!callback)
            return;
        Reply r;
        const QDBusMessage m = w->reply();
        if (w->isError()) {
            r.errorName = w->error().name();
            r.error = friendlyError(r.errorName, w->error().message());
        } else {
            for (const QVariant &v : m.arguments())
                r.args.append(plain(v));
        }
        callback(r);
    });
}

void Bus::get(const Target &t, const QString &property, QObject *context, std::function<void(const QVariant &)> callback)
{
    call({t.bus, t.service, t.path, kProperties}, u"Get"_s, {t.iface, property}, context,
         [callback = std::move(callback)](const Reply &r) { callback(r.value()); });
}

void Bus::getAll(const Target &t, QObject *context, std::function<void(const QVariantMap &, bool)> callback)
{
    call({t.bus, t.service, t.path, kProperties}, u"GetAll"_s, {t.iface}, context,
         [callback = std::move(callback)](const Reply &r) { callback(r.value().toMap(), r.ok()); });
}

void Bus::set(const Target &t, const QString &property, const QVariant &value, QObject *context, Callback callback, bool interactive)
{
    call({t.bus, t.service, t.path, kProperties}, u"Set"_s,
         {t.iface, property, QVariant::fromValue(QDBusVariant(value))}, context, std::move(callback), interactive);
}

void Bus::emitSignal(const QString &path, const QString &iface, const QString &name, const QVariantList &args)
{
    QDBusMessage msg = QDBusMessage::createSignal(path, iface, name);
    msg.setArguments(args);
    QDBusConnection::sessionBus().send(msg);
}

void Bus::watchProperties(const QDBusConnection &bus, const QString &service, const QString &path, QObject *receiver, const char *slot)
{
    QDBusConnection(bus).connect(service, path, kProperties, u"PropertiesChanged"_s, receiver, slot);
}
