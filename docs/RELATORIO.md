# Relatório — PConfig 0.1.0

## Ambiente

Não foi um Debian 13. Foi uma máquina virtual com 2 núcleos, sem placa de vídeo, com Plasma 6.4 e
KWin/Wayland reais (Ubuntu 25.10, Qt 6.9.2). O código C++ também foi conferido contra o Qt 6.8.4, da série
do Debian 13; a interface não rodou nele. As chaves de configuração vieram do código do Plasma 6.3.

## Desempenho

| Medida | Resultado |
|---|---|
| Abrir até a primeira imagem, arquivos já em cache | 131 a 173 ms (8 aberturas) |
| Memória (PSS) | 31 a 33 MiB na maioria das seções; 50 MiB em Aparência, pelas miniaturas |
| CPU parado, 6 s | 0 |
| Tamanho instalado | 2,2 MiB |

## Testado com os serviços reais

| Item | Resultado |
|---|---|
| Atualizações | 16 pacotes baixados e instalados pela interface; busca nos repositórios; histórico |
| APT ocupado por outro programa | a atualização é recusada com aviso, sem alterar nada |
| Sem autorização | atualizar, mudar a frequência e trocar a senha foram recusados, sem alterar nada |
| Rede por cabo e DNS | ligar, desligar e trocar o DNS sem derrubar a conexão; rotas e segredo da VPN preservados |
| Som | volume, mudo e troca de saída, mantendo o equilíbrio entre os lados |
| Telas | escala, posição, principal, ligar e desligar com duas telas; desfaz em 15 s ou ao fechar |
| Aparência | tema, cor de destaque, fontes e papel de parede |
| Contas | criar, renomear, foto, senha, tipo e remover; a última conta de administrador é protegida |
| Teclado, energia, aplicativos, privacidade, idioma | gravados e relidos |
| Rede externa | nenhuma conexão feita pelo próprio PConfig (`strace`) |
| Testes automáticos | 2 conjuntos, todos passam |

## Testado só com simulação

Wi-Fi, Bluetooth, bateria, modo de energia e data e hora usaram serviços simulados.

## Não testado

- Debian 13, o Dell Latitude 3400 e a janela de senha do Polkit no KDE.
- Mouse e touchpad: não havia nenhum no ambiente. A seção segue a interface do KWin 6.3.
- Desfoque: o KWin não o oferecia sem placa de vídeo. Ligar, desligar e mudar a intensidade falta conferir.
- Atualização real de kernel e o botão “Só segurança”. A classificação foi testada automaticamente.
- Cancelar uma atualização no meio, conectar uma VPN e código de pareamento do Bluetooth.

## Limitações

- A interface está só em português. O nome exibido muda com o idioma: português, inglês, espanhol, francês, alemão e italiano.
- Com três telas ou mais, a posição é ajustada no módulo do KDE.
- Idiomas ainda não preparados no sistema, redes corporativas e novas VPNs são configurados no KDE.
- Pacotes que fazem perguntas durante a instalação usam a resposta padrão.
- Os cartões, o seletor, os ícones de traço e o liga/desliga aguardam aprovação visual para a Perspicio UI.
