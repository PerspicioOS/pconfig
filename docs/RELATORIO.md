# Relatório — PConfig 0.1.1

## Ambiente

Não foi um Debian 13. O pacote foi compilado no Ubuntu 25.04, que tem a mesma série do Qt (6.8) e a mesma glibc
(2.41); ele pede no máximo o Qt 6.8.2, que é o do Debian 13. As 14 seções abriram nele, sem tela.
O uso foi testado com Plasma 6.4 e KWin/Wayland reais (Ubuntu 25.10, Qt 6.9.2), numa máquina virtual sem placa de vídeo.

## Testado na 0.1.1

As atualizações usaram o PackageKit real e um repositório APT local assinado, com pacotes de teste para kernel,
firmware e aplicativo, e correções reais do `sed` e do `vim`.

| Item | Resultado |
|---|---|
| “Só segurança”, com kernel | instalado e conferido com `dpkg`; aviso de reinício apareceu |
| Serviço que termina sem instalar | mostrado como falha, com os pacotes que ficaram; sem aviso de reinício indevido |
| PackageKit ocupado | esperou, refez a lista e pediu confirmação de novo; cancelar a espera não alterou nada |
| Bloqueio do APT preso por outro programa | recusado com aviso, sem alterar nada |
| Pacotes retidos | contados, com destaque quando há correção de segurança |
| Com e sem a PStore | o aplicativo de teste sai da lista com ela e volta sem ela |
| Aplicativos padrão | PImage, PText e outros gravados no `mimeapps.list`; valores confirmados com `gio mime` |
| Preferência antiga para o Iris | aparece como PImage |
| Atualizar da 0.1.0 para a 0.1.1 | instalado por cima |
| Testes automáticos | 2 conjuntos, todos passam |

| Medida | 0.1.1 | 0.1.0 |
|---|---|---|
| Abrir até a primeira imagem, 8 aberturas | 158 a 239 ms | 131 a 173 ms |
| Memória (PSS), maioria das seções | 35 a 36 MiB | 31 a 33 MiB |
| Memória (PSS), Aparência | 51 MiB | 50 MiB |
| CPU parado, 6 s | 0 | 0 |

A 0.1.1 foi medida com o pacote feito para o Qt 6.8 rodando no Qt 6.9; a 0.1.0 tinha sido compilada no próprio
6.9. A comparação, por isso, não isola o efeito do código novo.

## Testado na 0.1.0 e não repetido

Rede por cabo e DNS, som, telas, aparência, contas, teclado, energia, privacidade, idioma e recusa sem autorização.
Wi-Fi, Bluetooth, bateria, modo de energia e data e hora só foram testados com serviços simulados.

## Não testado

- Debian 13, o Dell Latitude 3400 e a janela de senha do Polkit no KDE.
- Atualização de um kernel de verdade seguida de reinício: os pacotes de kernel eram de teste.
- A PStore de verdade aberta ao mesmo tempo: o outro uso dos pacotes veio do `pkcon`, pelo mesmo PackageKit.
- Os PImage, PText e PMedia instalados: foram usados atalhos de teste com os mesmos nomes.
- Mouse, touchpad, desfoque, VPN e código de pareamento do Bluetooth.
- Cancelar durante a instalação.

## Limitações

- A interface está só em português. O nome exibido muda com o idioma: português, inglês, espanhol, francês, alemão e italiano.
- Com três telas ou mais, a posição é ajustada no módulo do KDE.
- Idiomas ainda não preparados no sistema, redes corporativas e novas VPNs são configurados no KDE.
- Pacotes que fazem perguntas durante a instalação usam a resposta padrão.
- Os cartões, o seletor, os ícones de traço e o liga/desliga aguardam aprovação visual para a Perspicio UI.
