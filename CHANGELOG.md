# Changelog

## 0.1.4 — 2026-12-28

- Energia: limite de carga, escurecer e bloquear a tela, botão de ligar, tampa com outra tela, bateria
  fraca, modo por fonte, outros aparelhos e "Voltar ao padrão".
- Papel de parede integrado à Perspicio Shell via D-Bus, preservando o fluxo do Plasma.

## 0.1.3 — 2026-12-26

- Aviso persistente de reinicialização, inclusive para o KWin e sua correção Perspicio.
- Reconhece componentes críticos instalados como dependência ou fora do PConfig, desde a inicialização atual.
- Ao concluir uma atualização que exige reinício, permite reiniciar agora ou mais tarde, sem reinício automático.

## 0.1.2 — 2026-12-23

- Automated Debian builds and cryptographically verified build provenance.

## 0.1.1 — 21/12/2026

Integração com os aplicativos nativos e com a PStore.

- **PImage, PText e PMedia** no lugar dos nomes antigos. A escolha de quem já usava continua valendo.
- **Aplicativos padrão:** a escolha vale também para os outros formatos da mesma família que seguiam o padrão
  anterior. O que foi escolhido à parte é preservado e aparece na tela. O valor mostrado é relido do sistema.
- **PStore e PConfig:** com a PStore instalada, os aplicativos se atualizam nela. Sistema, segurança, kernel,
  drivers e firmware ficam aqui. Correções de segurança dos aplicativos aparecem nos dois.
- **Segurança:** uma correção é reconhecida mesmo quando o pacote também está no repositório comum. As do kernel
  entram em “Só segurança”.
- **Kernel:** aviso de reinício quando o núcleo em uso já foi substituído, mesmo com o mesmo nome de versão.
- **Pacotes ocupados:** a atualização espera a vez, e pode ser cancelada. Depois da espera, a lista é refeita e
  confirmada de novo.

Corrigido:

- “Atualização concluída” aparecia mesmo se o serviço de pacotes terminasse sem instalar. Agora o resultado é
  conferido no sistema.
- Pacotes retidos com `apt-mark hold` sumiam da lista sem aviso, inclusive com correção de segurança.
- O projeto não compilava quando a pasta `tests` faltava.

## 0.1.0 — 21/12/2026

Primeira versão.

- 14 seções, pesquisa de configurações e atalhos para os módulos do KDE.
- Atualizações pelo APT: segurança, kernel e demais pacotes, com versões, tamanho, progresso, histórico,
  frequência de verificação e aviso de reinicialização.
- Encaixe para recuperação do sistema (Btrfs, Snapper, GRUB), sem nenhuma implementação ainda.
- `.desktop` com nome traduzido, ícone, `--help` e `--version`.
