// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "users.h"

#include "app/app.h"
#include "core/bus.h"

#include <QDir>
#include <QFile>
#include <QImageReader>
#include <QRegularExpression>
#include <QTemporaryFile>
#include <algorithm>
#include <crypt.h>
#include <memory>
#include <pwd.h>
#include <string.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

static const QString kService = u"org.freedesktop.Accounts"_s;
static Bus::Target accounts() { return Bus::system(kService, u"/org/freedesktop/Accounts"_s, kService); }
static Bus::Target user(const QString &path) { return Bus::system(kService, path, u"org.freedesktop.Accounts.User"_s); }

Users::Users(QObject *parent)
    : QObject(parent)
{
    QDBusConnection bus = QDBusConnection::systemBus();
    for (const QString &signal : {u"UserAdded"_s, u"UserDeleted"_s})
        bus.connect(kService, u"/org/freedesktop/Accounts"_s, kService, signal, this, SLOT(read()));
    bus.connect(kService, QString(), u"org.freedesktop.Accounts.User"_s, u"Changed"_s, this, SLOT(read()));
    read();
}

void Users::read()
{
    const int serial = ++m_serial;
    Bus::call(accounts(), u"ListCachedUsers"_s, {}, this, [this, serial](const Bus::Reply &r) {
        if (serial != m_serial)
            return;
        m_available = r.ok();
        const QStringList paths = r.value().toStringList();
        auto found = std::make_shared<QVariantList>();
        auto pending = std::make_shared<qsizetype>(paths.size());
        if (paths.isEmpty()) {
            m_list.clear();
            emit changed();
        }
        for (const QString &path : paths) {
            Bus::getAll(user(path), this, [this, serial, path, found, pending](const QVariantMap &p, bool ok) {
                if (ok && !p.value(u"SystemAccount"_s).toBool()) {
                    const QString icon = p.value(u"IconFile"_s).toString();
                    const QString name = p.value(u"UserName"_s).toString();
                    found->append(QVariantMap{{u"path"_s, path}, {u"uid"_s, p.value(u"Uid"_s)}, {u"name"_s, name},
                        {u"realName"_s, p.value(u"RealName"_s).toString().isEmpty() ? name : p.value(u"RealName"_s).toString()},
                        {u"admin"_s, p.value(u"AccountType"_s).toInt() == 1}, {u"me"_s, p.value(u"Uid"_s).toULongLong() == ::getuid()},
                        // A data evita mostrar a foto antiga, já em cache
                        {u"icon"_s, QFileInfo(icon).isReadable() ? QUrl::fromLocalFile(icon).toString() + u"?"_s + QString::number(QFileInfo(icon).lastModified().toSecsSinceEpoch()) : QString()}});
                }
                if (--*pending > 0 || serial != m_serial)
                    return;
                std::sort(found->begin(), found->end(), [](const QVariant &a, const QVariant &b) {
                    const QVariantMap x = a.toMap(), y = b.toMap();
                    return x.value(u"me"_s) != y.value(u"me"_s) ? x.value(u"me"_s).toBool() : x.value(u"uid"_s).toULongLong() < y.value(u"uid"_s).toULongLong();
                });
                const auto admins = std::count_if(found->cbegin(), found->cend(), [](const QVariant &v) { return v.toMap().value(u"admin"_s).toBool(); });
                for (QVariant &v : *found) {
                    QVariantMap m = v.toMap();
                    m[u"lastAdmin"_s] = m.value(u"admin"_s).toBool() && admins == 1;
                    v = m;
                }
                m_list = *found;
                emit changed();
            });
        }
    });
}

QVariantMap Users::find(const QString &path) const
{
    for (const QVariant &v : m_list)
        if (v.toMap().value(u"path"_s) == path)
            return v.toMap();
    return {};
}

void Users::change(const QString &path, const QString &method, const QVariantList &args, const QString &done)
{
    if (find(path).isEmpty())
        return;
    Bus::call(user(path), method, args, this, [this, done](const Bus::Reply &r) {
        if (App::check(r.error))
            App::notify(done);
        read();
    }, true);
}

QString Users::nameError(const QString &name)
{
    static const QRegularExpression valid(u"^[a-z][a-z0-9_-]{0,31}\\z"_s);
    if (!valid.match(name).hasMatch())
        return tr("O nome de usuário precisa começar com uma letra minúscula e ter só letras minúsculas sem acento, números, “-” ou “_”.");
    if (::getpwnam(name.toLatin1().constData()))
        return tr("Este nome de usuário já existe ou é reservado pelo sistema.");
    return {};
}

QString Users::passwordError(const QString &password, const QString &again)
{
    if (password.size() < 6)
        return tr("Use uma senha com pelo menos 6 caracteres.");
    if (password != again)
        return tr("As duas senhas não são iguais.");
    return {};
}

// O AccountsService recebe a senha já cifrada: o texto digitado não sai deste processo.
// O método e o custo são os padrões da libcrypt do sistema (yescrypt no Debian 13).
QString Users::hashPassword(const QString &password)
{
    char salt[CRYPT_GENSALT_OUTPUT_SIZE] = {};
    auto data = std::make_unique<crypt_data>();
    QByteArray plain = password.toUtf8();
    QString out;
    if (::crypt_gensalt_rn(nullptr, 0, nullptr, 0, salt, sizeof salt)) {
        const char *hash = ::crypt_rn(plain.constData(), salt, data.get(), sizeof(crypt_data));
        if (hash && hash[0] != '*')
            out = QString::fromLatin1(hash);
    }
    ::explicit_bzero(plain.data(), size_t(plain.size()));
    ::explicit_bzero(data.get(), sizeof(crypt_data));
    return out;
}

QString Users::suggestName(const QString &realName) const
{
    QString out;
    for (const QChar c : realName.section(u' ', 0, 0, QString::SectionSkipEmpty).normalized(QString::NormalizationForm_D).toLower())
        if ((c >= u'a' && c <= u'z') || (!out.isEmpty() && c >= u'0' && c <= u'9'))
            out.append(c);
    return out.left(32);
}

QString Users::create(const QString &realNameIn, const QString &name, const QString &password, const QString &again, bool admin)
{
    const QString realName = realNameIn.simplified();
    // ":" e "," separam campos no cadastro do sistema
    if (realName.contains(u':') || realName.contains(u','))
        return tr("O nome não pode ter “:” nem “,”.");
    if (const QString e = nameError(name); !e.isEmpty())
        return e;
    if (const QString e = passwordError(password, again); !e.isEmpty())
        return e;
    const QString hash = hashPassword(password);
    if (hash.isEmpty())
        return tr("O sistema não conseguiu cifrar a senha.");
    Bus::call(accounts(), u"CreateUser"_s, {name, realName, admin ? 1 : 0}, this, [this, hash, name](const Bus::Reply &r) {
        if (!App::check(r.error))
            return;
        Bus::call(user(r.value().toString()), u"SetPassword"_s, {hash, QString()}, this, [this, name](const Bus::Reply &p) {
            App::notify(p.ok() ? tr("A conta %1 foi criada.").arg(name)
                               : tr("A conta %1 foi criada, mas a senha não foi salva. Defina a senha antes de usá-la.").arg(name));
            read();
        }, true);
    }, true);
    return {};
}

QString Users::setPassword(const QString &path, const QString &password, const QString &again)
{
    if (const QString e = passwordError(password, again); !e.isEmpty())
        return e;
    const QString hash = hashPassword(password);
    if (hash.isEmpty())
        return tr("O sistema não conseguiu cifrar a senha.");
    change(path, u"SetPassword"_s, {hash, QString()}, tr("Senha alterada."));
    return {};
}

void Users::setRealName(const QString &path, const QString &realName)
{
    const QString name = realName.simplified();
    if (name.isEmpty() || name.contains(u':') || name.contains(u',')) {
        App::notify(tr("O nome não pode ficar vazio nem ter “:” ou “,”."));
        return;
    }
    change(path, u"SetRealName"_s, {name});
}

void Users::setAdmin(const QString &path, bool admin)
{
    const QVariantMap u = find(path);
    if (!admin && u.value(u"lastAdmin"_s).toBool()) {
        App::notify(tr("Esta é a única conta de administrador: sem ela, ninguém poderia mudar o sistema."));
        emit changed();
        return;
    }
    change(path, u"SetAccountType"_s, {admin ? 1 : 0});
}

void Users::setPicture(const QString &path, const QString &file)
{
    QImageReader reader(file);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull()) {
        App::notify(tr("Este arquivo não é uma imagem que possa ser usada."));
        return;
    }
    const int side = qMin(image.width(), image.height());
    image = image.copy((image.width() - side) / 2, (image.height() - side) / 2, side, side)
                 .scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    auto *temp = new QTemporaryFile(QDir::tempPath() + u"/pconfig-XXXXXX.png"_s, this);
    if (!temp->open() || !image.save(temp, "PNG") || !temp->flush()) {
        delete temp;
        App::notify(tr("Não foi possível preparar a imagem."));
        return;
    }
    temp->setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ReadGroup | QFile::ReadOther);
    Bus::call(user(path), u"SetIconFile"_s, {temp->fileName()}, this, [this, temp](const Bus::Reply &r) {
        temp->deleteLater();
        App::check(r.error);
        read();
    }, true);
}

void Users::remove(const QString &path, bool removeFiles)
{
    const QVariantMap u = find(path);
    if (u.isEmpty() || u.value(u"me"_s).toBool() || u.value(u"lastAdmin"_s).toBool())
        return;
    Bus::call(accounts(), u"DeleteUser"_s, {qlonglong(u.value(u"uid"_s).toULongLong()), removeFiles}, this,
              [this, name = u.value(u"name"_s).toString()](const Bus::Reply &r) {
        if (App::check(r.error))
            App::notify(tr("A conta %1 foi removida.").arg(name));
        read();
    }, true);
}
