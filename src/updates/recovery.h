// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>
#include <QStringList>
#include <functional>
#include <memory>

// Ponto de encaixe para a recuperação do sistema (Btrfs, Snapper e GRUB), planejada para uma
// versão futura. A central de atualizações já chama beforeChange() antes de alterar pacotes e
// afterChange() no fim; quem implementar esta interface não precisa mexer nela.
//
// Na 0.1.0 não existe nenhuma implementação: createRecoveryProvider() devolve vazio, a interface não
// mostra nada sobre restauração, e nenhum disco, sistema de arquivos ou inicialização é tocado.
class RecoveryProvider
{
public:
    struct Change
    {
        QString reason;             // ex.: "Atualização do sistema"
        QStringList packages;       // nomes dos pacotes que vão mudar
        bool kernel = false;
    };
    // ok = false interrompe a operação antes que qualquer pacote mude, e error explica o motivo
    using Ready = std::function<void(bool ok, const QString &error)>;

    virtual ~RecoveryProvider() = default;
    virtual void beforeChange(const Change &change, Ready ready) = 0;           // ex.: snapshot "antes"
    virtual void afterChange(const Change &change, bool succeeded) = 0;         // ex.: snapshot "depois"
};

// Escolhe a implementação adequada ao computador; vazio quando não há
std::unique_ptr<RecoveryProvider> createRecoveryProvider();
