// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "reboot.h"
#include "classify.h"

#include <QDir>
#include <QFile>
#include <QRegularExpression>
#include <QSysInfo>
#include <QTimeZone>
#include <QFileInfo>
#include <algorithm>
#include <zlib.h>

using namespace Qt::StringLiterals;

// Comparação de versões do dpkg: letras antes de símbolos, "~" antes de tudo, números por valor
int Reboot::compareVersions(const QString &sa, const QString &sb)
{
    // "época:versão": a época decide primeiro
    const auto epoch = [](const QString &v) { return v.contains(u':') ? v.section(u':', 0, 0).toInt() : 0; };
    if (epoch(sa) != epoch(sb))
        return epoch(sa) < epoch(sb) ? -1 : 1;
    const QByteArray ba = sa.section(u':', sa.contains(u':') ? 1 : 0).toLatin1(), bb = sb.section(u':', sb.contains(u':') ? 1 : 0).toLatin1();
    const char *a = ba.constData(), *b = bb.constData();
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    const auto order = [&](char c) {
        if (digit(c) || !c) return 0;
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) return int(c);
        return c == '~' ? -1 : int(uchar(c)) + 256;
    };
    while (*a || *b) {
        while ((*a && !digit(*a)) || (*b && !digit(*b))) {
            const int d = order(*a) - order(*b);
            if (d)
                return d < 0 ? -1 : 1;
            if (*a) ++a;
            if (*b) ++b;
        }
        while (*a == '0') ++a;
        while (*b == '0') ++b;
        int first = 0;
        while (digit(*a) && digit(*b)) {
            if (!first)
                first = *a - *b;
            ++a;
            ++b;
        }
        if (digit(*a)) return 1;
        if (digit(*b)) return -1;
        if (first) return first < 0 ? -1 : 1;
    }
    return 0;
}

QString Reboot::newerKernel(const QString &running, const QStringList &installed)
{
    // Só compara núcleos do mesmo tipo ("amd64", "generic", "cloud-amd64"): um núcleo diferente
    // instalado de propósito não significa que falte reiniciar
    const auto flavour = [](const QString &v) {
        qsizetype i = v.size();
        while (true) {
            const qsizetype dash = v.lastIndexOf(u'-', i - 1);
            if (dash <= 0 || (dash + 1 < v.size() && v.at(dash + 1).isDigit()))
                return v.mid(i + (i < v.size() ? 1 : 0));
            i = dash;
        }
    };
    const QString wanted = flavour(running);
    QString best;
    for (const QString &v : installed)
        if (flavour(v) == wanted && compareVersions(v, running) > 0 && (best.isEmpty() || compareVersions(v, best) > 0))
            best = v;
    return best;
}

QString Reboot::runningBuild(const QString &procVersion)
{
    QString text = procVersion;
    if (text.isNull()) {
        QFile f(u"/proc/version"_s);
        if (f.open(QIODevice::ReadOnly))
            text = QString::fromLatin1(f.readAll());
    }
    // O compilador também se identifica como "(Debian 14.2.0-19)": a do núcleo é a que traz a data
    static const QRegularExpression build(u"\\bDebian ([0-9][^ )]*) \\(\\d{4}-\\d{2}-\\d{2}\\)"_s);
    return build.match(text).captured(1);
}

Reboot::State Reboot::check(const QString &root)
{
    State s;
    if (QFile::exists(root + u"/run/reboot-required"_s)) {
        s.needed = true;
        QFile pkgs(root + u"/run/reboot-required.pkgs"_s);
        if (pkgs.open(QIODevice::ReadOnly)) {
            s.packages = QString::fromUtf8(pkgs.read(64 * 1024)).split(u'\n', Qt::SkipEmptyParts);
            s.packages.removeDuplicates();
        }
    }
    QStringList installed;
    for (const QString &name : QDir(root + u"/boot"_s).entryList({u"vmlinuz-*"_s}, QDir::Files))
        installed.append(name.mid(8));
    s.kernel = newerKernel(QSysInfo::kernelVersion(), installed);
    s.needed = s.needed || !s.kernel.isEmpty();
    return s;
}

QString Reboot::bootId()
{
    QFile f(u"/proc/sys/kernel/random/boot_id"_s);
    return f.open(QIODevice::ReadOnly) ? QString::fromLatin1(f.readAll()).trimmed() : QString();
}

QDateTime Reboot::bootTime(const QString &procStat)
{
    QString stat = procStat;
    if (stat.isNull()) {
        QFile f(u"/proc/stat"_s);
        if (f.open(QIODevice::ReadOnly))
            stat = QString::fromLatin1(f.readAll());
    }
    static const QRegularExpression btime(u"^btime ([0-9]+)$"_s, QRegularExpression::MultilineOption);
    bool ok = false;
    const qint64 seconds = btime.match(stat).captured(1).toLongLong(&ok);
    return ok && seconds > 0 ? QDateTime::fromSecsSinceEpoch(seconds, QTimeZone::utc()) : QDateTime();
}

QStringList Reboot::criticalPackages(const QStringList &names)
{
    QStringList result;
    for (const QString &package : names)
        if (Classify::needsRestart(package))
            result.append(package.section(u':', 0, 0));
    result.removeDuplicates();
    result.sort();
    return result;
}

QStringList Reboot::installedSinceBoot(const QDateTime &since, const QString &logDir)
{
    if (!since.isValid())
        return {};
    QStringList names;
    const QDir dir(logDir);
    static const QRegularExpression filename(u"^dpkg\\.log(?:\\.[0-9]+(?:\\.gz)?)?$"_s);
    // dpkg escreve hora local e registra o estado "installed" só após configurar.
    // Lê em fluxo, inclusive logs compactados; nunca bloqueia a interface.
    for (const QFileInfo &info : dir.entryInfoList({u"dpkg.log*"_s}, QDir::Files)) {
        if (!filename.match(info.fileName()).hasMatch() || info.lastModified() < since)
            continue;
        const gzFile file = ::gzopen(QFile::encodeName(info.filePath()).constData(), "rb");
        if (!file)
            continue;
        char buffer[4096];
        bool lineStart = true;
        while (::gzgets(file, buffer, sizeof buffer)) {
            const QByteArrayView line(buffer);
            if (lineStart && line.size() > 39 && line.sliced(19).startsWith(" status installed ")) {
                const qsizetype end = line.indexOf(' ', 37);
                if (end > 37) {
                    const QString package = QString::fromLatin1(line.sliced(37, end - 37));
                    if (Classify::needsRestart(package)) {
                        const QDateTime date = QDateTime::fromString(QString::fromLatin1(line.first(19)), u"yyyy-MM-dd HH:mm:ss"_s);
                        if (date.isValid() && date >= since)
                            names.append(package);
                    }
                }
            }
            lineStart = line.endsWith('\n');
        }
        ::gzclose(file);
    }
    return criticalPackages(names);
}
