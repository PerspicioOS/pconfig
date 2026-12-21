// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QDateTime>
#include <QList>
#include <QString>
#include <QStringList>

// Histórico do APT (/var/log/apt/history.log e os antigos, compactados). Inclui o que foi feito por
// qualquer programa: PConfig, PStore, Discover ou o terminal.
struct AptEntry
{
    struct Package { QString name, from, to; };
    QDateTime when;
    QString commandLine;
    QString error;
    QList<Package> upgraded, installed, removed;
    bool packageKit() const { return commandLine.startsWith(QLatin1String("packagekit")); }
};

namespace AptHistory {
QList<AptEntry> parse(const QByteArray &text);                                  // na ordem do arquivo
QList<AptEntry> read(int limit, const QString &dir = QStringLiteral("/var/log/apt"));   // mais novos primeiro
}
