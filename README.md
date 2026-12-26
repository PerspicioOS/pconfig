# PConfig

**Perspicio Configuration**: a central de configurações, manutenção e atualizações do **Perspicio OS**
(versão 0.1.3). C++17, Qt 6, QML e Perspicio UI. Licença MIT.

![Aparência](docs/imagens/aparencia.png)

## Instalar no Perspicio OS (Debian 13)

Precisa do Perspicio UI (`qml6-module-perspicio-ui`), já usado pelos outros aplicativos.

```sh
./build-deb.sh                          # instala o necessário para compilar e gera o .deb
sudo apt install ../pconfig_0.1.3_amd64.deb
```

Só compilar e testar: `./build.sh`. As Configurações do KDE não são removidas nem alteradas.

## Usar

- **Abrir numa seção:** `pconfig updates`, `pconfig network`… (`pconfig --help` lista todas).
- **Teclado:** Ctrl+F pesquisar, Ctrl+PgUp e Ctrl+PgDn mudar de seção, Ctrl+Q sair.
- **Abrir no KDE:** leva ao módulo do KDE, para as opções que ainda não estão no PConfig.
- **Telas:** toda mudança se desfaz sozinha em 15 segundos se não for confirmada.
- **Atualizações:** sistema, segurança, kernel, drivers e firmware. Os aplicativos se atualizam na PStore, se ela
  estiver instalada. As duas usam o PackageKit: se uma está ocupada, a outra espera ou avisa.
- **Aplicativos padrão:** gravados no `mimeapps.list` do usuário, o arquivo padrão do XDG.

## Como funciona

| Pasta | Conteúdo |
|---|---|
| `src/modules` | uma classe por seção, sobre NetworkManager, BlueZ, libpulse, KScreen, UPower, KConfig… |
| `src/updates` | atualizações, histórico, reinicialização e `recovery.h`, o encaixe para Btrfs, Snapper e GRUB |
| `src/helper` | o único programa que roda como administrador, pelo Polkit; só grava a frequência de verificação |
| `qml` | janela, seções e componentes |

Cada módulo só é criado quando sua seção é aberta. Preferências do próprio PConfig:
`~/.config/Perspicio/PConfig.conf`. Sem telemetria.

**Futuro repositório do Perspicio OS:** nada está configurado. Quando existir, o PConfig o usará sem mudança no
código, desde que seja assinado, publique as correções num conjunto terminado em `-security` e traga os dados
AppStream dos aplicativos. Pacotes sem assinatura válida são recusados.

Medições e limitações: [docs/RELATORIO.md](docs/RELATORIO.md).
