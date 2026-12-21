// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "apthistory.h"

#include <QFile>
#include <algorithm>
#include <zlib.h>

using namespace Qt::StringLiterals;

// "nome:arq (1.0, 1.1), outro:arq (2.0, automatic)"
static QList<AptEntry::Package> packages(const QString &list, bool upgrade)
{
    QList<AptEntry::Package> out;
    qsizetype pos = 0;
    while (pos < list.size()) {
        const qsizetype open = list.indexOf(" ("_L1, pos);
        const qsizetype close = open < 0 ? -1 : list.indexOf(u')', open);
        if (close < 0)
            break;
        AptEntry::Package p;
        p.name = list.mid(pos, open - pos).section(u':', 0, 0);
        const QStringList versions = list.mid(open + 2, close - open - 2).split(", "_L1);
        if (upgrade) {
            p.from = versions.value(0);
            p.to = versions.value(1);
        } else {
            p.to = versions.value(0);
        }
        out.append(p);
        pos = close + 1;
        while (pos < list.size() && (list.at(pos) == u',' || list.at(pos) == u' '))
            ++pos;
    }
    return out;
}

QList<AptEntry> AptHistory::parse(const QByteArray &text)
{
    QList<AptEntry> out;
    AptEntry entry;
    const auto finish = [&] {
        if (entry.when.isValid() && !(entry.upgraded.isEmpty() && entry.installed.isEmpty() && entry.removed.isEmpty()))
            out.append(entry);
        entry = {};
    };
    for (const QByteArray &raw : text.split('\n')) {
        const QString line = QString::fromUtf8(raw).trimmed();
        const qsizetype colon = line.indexOf(": "_L1);
        if (colon < 0)
            continue;
        const QStringView key = QStringView(line).left(colon);
        const QString value = line.mid(colon + 2).trimmed();
        if (key == "Start-Date"_L1) {
            finish();       // um bloco interrompido não tem End-Date
            entry.when = QDateTime::fromString(value.simplified(), u"yyyy-MM-dd HH:mm:ss"_s);
        } else if (key == "Commandline"_L1) {
            entry.commandLine = value;
        } else if (key == "Error"_L1) {
            entry.error = value;
        } else if (key == "Upgrade"_L1 || key == "Downgrade"_L1) {
            entry.upgraded += packages(value, true);
        } else if (key == "Install"_L1 || key == "Reinstall"_L1) {
            entry.installed += packages(value, false);
        } else if (key == "Remove"_L1 || key == "Purge"_L1) {
            entry.removed += packages(value, false);
        }
    }
    finish();
    return out;
}

static QByteArray readFile(const QString &path)
{
    // gzopen lê arquivos compactados e comuns
    const gzFile file = ::gzopen(QFile::encodeName(path).constData(), "rb");
    if (!file)
        return {};
    QByteArray data;
    char buffer[32768];
    int n;
    while (data.size() < 8 * 1024 * 1024 && (n = ::gzread(file, buffer, sizeof buffer)) > 0)
        data.append(buffer, n);
    ::gzclose(file);
    return data;
}

QList<AptEntry> AptHistory::read(int limit, const QString &dir)
{
    QList<AptEntry> out;
    for (int i = 0; i <= 12 && out.size() < limit; ++i) {
        const QString path = dir + (i == 0 ? u"/history.log"_s : u"/history.log.%1.gz"_s.arg(i));
        if (!QFile::exists(path)) {
            if (i > 0)
                break;
            continue;
        }
        QList<AptEntry> part = parse(readFile(path));
        std::reverse(part.begin(), part.end());
        out += part;
    }
    if (out.size() > limit)
        out.resize(limit);
    return out;
}
