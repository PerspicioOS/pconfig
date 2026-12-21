// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QSet>
#include <QString>
#include <QStringList>

// O que é cada pacote com atualização. É o único lugar que decide isso.
//
// Divisão com a PStore: ela cuida dos aplicativos; o PConfig, do sistema, da segurança, do kernel e dos
// drivers. Na dúvida, o pacote é do sistema: nenhum pode ficar sem quem o atualize.
//
// Futuro repositório APT assinado do Perspicio OS: nada aqui o configura nem o pressupõe. Basta ele existir
// entre as fontes do sistema. As assinaturas já são exigidas (Pk::OnlyTrusted); os aplicativos dele são
// reconhecidos pelos metadados AppStream, como na PStore; e as correções de segurança, por um conjunto
// com o nome terminado em "-security", a mesma convenção do Debian.
namespace Classify {

// "kernel", "driver" ou "system", pelo nome
QString area(const QString &name);

// Só passa a valer depois de reiniciar
bool needsRestart(const QString &name);

struct Policy
{
    QSet<QString> pending;          // há versão mais nova que a instalada
    QSet<QString> security;         // entre elas, as que trazem correção de segurança
};
// Saída de "apt-cache policy". security: pacotes com alguma correção de segurança entre a versão instalada e a
// candidata. O PackageKit olha só a primeira origem da versão nova, e o Debian repete as correções no
// repositório comum. As chaves são "nome" ou "nome:arquitetura", como o APT as escreve.
Policy readPolicy(const QString &policy);

// Dos pacotes instalados em "names", os que a PStore atualiza: têm um atalho no menu e estão no catálogo
// AppStream como aplicativo. Lê arquivos grandes: chamar fora da thread da interface.
QSet<QString> applications(const QStringList &names, const QString &root = QString());
}
