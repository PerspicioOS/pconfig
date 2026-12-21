// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "region.h"

#include "app/app.h"
#include "core/bus.h"
#include "core/kdeconfig.h"

#include <QDateTime>
#include <QLocale>
#include <QProcess>
#include <algorithm>
#include <unistd.h>

using namespace Qt::StringLiterals;

static const QString kRc = u"plasma-localerc"_s;
static const QStringList kFormats{u"Formats"_s};
static constexpr const char *kFormatKeys[] = {"LC_NUMERIC", "LC_TIME", "LC_MONETARY", "LC_MEASUREMENT", "LC_PAPER", "LC_ADDRESS", "LC_NAME", "LC_TELEPHONE"};

Region::Region(QObject *parent)
    : QObject(parent)
{
    read();
    auto *p = new QProcess(this);
    connect(p, &QProcess::finished, this, [this, p] {
        for (const QString &id : parseLocales(p->readAllStandardOutput()))
            m_locales.append(QVariantMap{{u"value"_s, id}, {u"text"_s, localeText(id)}});
        std::sort(m_locales.begin(), m_locales.end(), [](const QVariant &a, const QVariant &b) {
            return a.toMap().value(u"text"_s).toString().localeAwareCompare(b.toMap().value(u"text"_s).toString()) < 0;
        });
        p->deleteLater();
        emit changed();
    });
    p->start(u"locale"_s, {u"-a"_s});
}

QStringList Region::parseLocales(const QByteArray &output)
{
    QStringList out;
    for (const QByteArray &line : output.split('\n')) {
        QString id = QString::fromLatin1(line).trimmed();
        // Só UTF-8 e no formato que o Plasma grava ("pt_BR.UTF-8"); "C" e "POSIX" não são idiomas
        if (!id.contains(u'_') || !id.contains(".utf"_L1, Qt::CaseInsensitive))
            continue;
        id = id.section(u'.', 0, 0) + u".UTF-8"_s + (id.contains(u'@') ? u'@' + id.section(u'@', 1) : QString());
        if (!out.contains(id))
            out.append(id);
    }
    return out;
}

QString Region::localeText(const QString &locale)
{
    const QLocale l(locale.section(u'.', 0, 0));
    QString name = l.nativeLanguageName();
    if (name.isEmpty())
        return locale;
    name[0] = name.at(0).toUpper();
    // "Español de México" já diz o país; "Português" precisa dele
    return name.contains(u' ') || name.contains(u'(') || l.nativeTerritoryName().isEmpty() ? name : name + u" ("_s + l.nativeTerritoryName() + u')';
}

void Region::read()
{
    KdeConfig::refresh(kRc);
    const KConfigGroup g = KdeConfig::group(kRc, kFormats);
    const QString now = qEnvironmentVariable("LANG");
    m_language = g.readEntry("LANG", now);
    QStringList values;
    for (const char *key : kFormatKeys)
        values.append(g.readEntry(key, QString()));
    values.removeDuplicates();
    m_formats = values.size() == 1 ? values.first() : u"custom"_s;
    const auto same = [](const QString &a, const QString &b) { return QString(a).remove(u'-').compare(QString(b).remove(u'-'), Qt::CaseInsensitive) == 0; };
    m_pending = (g.hasKey("LANG") && !same(m_language, now))
        || (m_formats != "custom"_L1 && !same(m_formats.isEmpty() ? m_language : m_formats, qEnvironmentVariable("LC_TIME", now)));
    emit changed();
}

bool Region::known(const QString &locale) const
{
    return std::any_of(m_locales.cbegin(), m_locales.cend(), [&](const QVariant &v) { return v.toMap().value(u"value"_s) == locale; });
}

QVariantList Region::examples() const
{
    const QLocale l((m_formats.isEmpty() || m_formats == "custom"_L1 ? m_language : m_formats).section(u'.', 0, 0));
    const QDateTime now = QDateTime::currentDateTime();
    return {QVariantMap{{u"label"_s, tr("Data")}, {u"value"_s, l.toString(now.date(), QLocale::LongFormat)}},
            QVariantMap{{u"label"_s, tr("Hora")}, {u"value"_s, l.toString(now.time(), QLocale::ShortFormat)}},
            QVariantMap{{u"label"_s, tr("Número")}, {u"value"_s, l.toString(1234567.89, 'f', 2)}},
            QVariantMap{{u"label"_s, tr("Moeda")}, {u"value"_s, l.toCurrencyString(1234.5)}}};
}

void Region::setLanguage(const QString &locale)
{
    if (!known(locale) || locale == m_language)
        return;
    // O novo idioma passa à frente; os outros que a pessoa já tinha continuam como alternativa
    const QString code = locale.section(u'.', 0, 0);
    QStringList order = KdeConfig::group(kRc, {u"Translations"_s}).readEntry("LANGUAGE", QString()).split(u':', Qt::SkipEmptyParts);
    order.removeAll(code);
    order.prepend(code);
    if (App::check(KdeConfig::write(kRc, kFormats, "LANG", locale) && KdeConfig::write(kRc, {u"Translations"_s}, "LANGUAGE", order.join(u':')))) {
        // Para a tela de entrada usar o mesmo idioma, como faz o módulo do KDE
        Bus::call(Bus::system(u"org.freedesktop.Accounts"_s, u"/org/freedesktop/Accounts/User%1"_s.arg(::getuid()), u"org.freedesktop.Accounts.User"_s),
                  u"SetLanguage"_s, {locale}, this);
    }
    read();
}

void Region::setFormats(const QString &locale)
{
    if (!locale.isEmpty() && !known(locale))
        return;
    bool ok = true;
    for (const char *key : kFormatKeys)
        ok = (locale.isEmpty() ? KdeConfig::remove(kRc, kFormats, key) : KdeConfig::write(kRc, kFormats, key, locale)) && ok;
    App::check(ok);
    read();
}
