// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>
#include <QStringList>

// É preciso reiniciar? Só por evidências do próprio sistema.
namespace Reboot {
struct State
{
    bool needed = false;
    QString kernel;             // núcleo novo já instalado, quando esse é o motivo
    QStringList packages;       // pacotes que pediram, quando informados
};
int compareVersions(const QString &a, const QString &b);        // mesma regra do dpkg
QString newerKernel(const QString &running, const QStringList &installed);  // vazio = nenhum
State check(const QString &root = QString());
QString bootId();
}
