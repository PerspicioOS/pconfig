// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <KConfigGroup>
#include <KSharedConfig>
#include <QStringList>
#include <QVariant>

// Leitura e escrita nos arquivos de configuração do KDE, pela própria KConfig: o resto do arquivo é
// preservado, padrões do sistema (/etc/xdg) e bloqueios de administrador (imutáveis) são respeitados,
// e quem usa o valor é avisado na hora (KConfig::Notify).
namespace KdeConfig {

inline KConfigGroup group(const QString &file, const QStringList &path)
{
    const KSharedConfigPtr config = KSharedConfig::openConfig(file);
    KConfigGroup g = config->group(path.first());
    for (qsizetype i = 1; i < path.size(); ++i)
        g = g.group(path.at(i));
    return g;
}

inline void refresh(const QString &file) { KSharedConfig::openConfig(file)->reparseConfiguration(); }

// Devolve false se o valor é imutável ou não pôde ser gravado
template<typename T>
bool write(const QString &file, const QStringList &path, const char *key, const T &value)
{
    KConfigGroup g = group(file, path);
    if (g.isEntryImmutable(key))
        return false;
    g.writeEntry(key, value, KConfig::Notify);
    return g.sync();
}

inline bool remove(const QString &file, const QStringList &path, const char *key)
{
    KConfigGroup g = group(file, path);
    if (g.isEntryImmutable(key))
        return false;
    g.deleteEntry(key, KConfig::Notify);
    return g.sync();
}

// Esquece a escolha da pessoa: volta a valer o padrão do sistema (/etc/xdg), se houver, ou o do programa
inline bool revert(const QString &file, const QStringList &path, const char *key)
{
    KConfigGroup g = group(file, path);
    if (g.isEntryImmutable(key))
        return true;                // já está no valor do sistema
    g.revertToDefault(key, KConfig::Notify);
    return g.sync();
}
}
