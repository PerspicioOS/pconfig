// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick

// O que a pesquisa encontra: [seção, chave da opção na página, nome, outras palavras].
// Só é criado na primeira pesquisa.
QtObject {
    readonly property var entries: [
        ["system", "info", qsTr("Informações do computador"), qsTr("processador cpu memória ram placa de vídeo modelo disco espaço nome")],
        ["system", "ntp", qsTr("Data e hora automáticas"), qsTr("relógio ntp sincronizar internet")],
        ["system", "clock", qsTr("Ajustar data e hora"), qsTr("relógio acertar calendário")],
        ["system", "timezone", qsTr("Fuso horário"), qsTr("relógio cidade horário de verão")],
        ["appearance", "theme", qsTr("Tema claro ou escuro"), qsTr("modo noturno dark light aparência")],
        ["appearance", "scheme", qsTr("Esquema de cores"), qsTr("tema paleta breeze")],
        ["appearance", "accent", qsTr("Cor de destaque"), qsTr("azul roxo verde seleção")],
        ["appearance", "blur", qsTr("Transparência e desfoque"), qsTr("vidro liquid glass blur efeito janelas")],
        ["appearance", "font", qsTr("Fonte e tamanho do texto"), qsTr("letra tipografia grande pequena")],
        ["appearance", "wallpaper", qsTr("Papel de parede"), qsTr("fundo imagem área de trabalho plano de fundo")],
        ["network", "wifi", qsTr("Wi-Fi"), qsTr("internet rede sem fio senha conectar wireless")],
        ["network", "wired", qsTr("Rede por cabo"), qsTr("ethernet ip endereço mac")],
        ["network", "dns", qsTr("DNS"), qsTr("servidor nomes quad9 cloudflare")],
        ["network", "vpn", qsTr("VPN"), qsTr("wireguard openvpn túnel privada")],
        ["bluetooth", "bluetooth", qsTr("Bluetooth"), qsTr("fone teclado mouse caixa de som parear conectar")],
        ["sound", "output", qsTr("Volume e saída de som"), qsTr("alto-falante fone áudio mudo hdmi")],
        ["sound", "input", qsTr("Microfone e entrada de som"), qsTr("gravação áudio mudo")],
        ["display", "resolution", qsTr("Resolução da tela"), qsTr("monitor pixels taxa hz atualização")],
        ["display", "scale", qsTr("Escala da tela"), qsTr("tamanho zoom aumentar monitor")],
        ["display", "rotation", qsTr("Girar a tela"), qsTr("orientação rotação retrato")],
        ["display", "monitors", qsTr("Monitores"), qsTr("segunda tela projetor principal posição")],
        ["input", "speed", qsTr("Velocidade do mouse e do touchpad"), qsTr("ponteiro sensibilidade aceleração")],
        ["input", "natural", qsTr("Rolagem natural"), qsTr("inverter scroll touchpad mouse")],
        ["input", "layouts", qsTr("Layout do teclado"), qsTr("abnt2 português idioma acento ç")],
        ["input", "repeat", qsTr("Repetição de teclas"), qsTr("atraso velocidade teclado num lock")],
        ["input", "shortcuts", qsTr("Atalhos do teclado"), qsTr("teclas combinação super")],
        ["power", "battery", qsTr("Bateria"), qsTr("carga saúde porcentagem")],
        ["power", "profile", qsTr("Modo de energia"), qsTr("economia desempenho equilibrado bateria")],
        ["power", "limit", qsTr("Limitar a carga da bateria"), qsTr("80 conservar saúde vida útil carregar")],
        ["power", "sleep", qsTr("Desligar a tela sem uso"), qsTr("inatividade tempo escurecer apagar bloquear")],
        ["power", "suspend", qsTr("Suspender sem uso"), qsTr("suspensão dormir hibernar inatividade tempo")],
        ["power", "lid", qsTr("Ao fechar a tampa"), qsTr("notebook tela externa suspender")],
        ["power", "button", qsTr("Botão de ligar"), qsTr("desligar power suspender")],
        ["power", "low", qsTr("Aviso de bateria fraca"), qsTr("nível crítico hibernar porcentagem")],
        ["apps", "defaults", qsTr("Aplicativos padrão"), qsTr("navegador e-mail abrir com terminal imagens música vídeos pdf fine vox pimage ptext pmedia ppdf pzip")],
        ["apps", "autostart", qsTr("Iniciar com o sistema"), qsTr("inicialização automática login abrir junto")],
        ["privacy", "lock", qsTr("Bloqueio automático da tela"), qsTr("senha tempo inatividade")],
        ["privacy", "history", qsTr("Histórico de arquivos e aplicativos"), qsTr("recentes limpar apagar rastros")],
        ["privacy", "feedback", qsTr("Envio de dados ao KDE"), qsTr("telemetria estatísticas")],
        ["privacy", "permissions", qsTr("Permissões dos aplicativos"), qsTr("câmera microfone localização")],
        ["users", "accounts", qsTr("Contas de usuário"), qsTr("adicionar pessoa administrador foto")],
        ["users", "password", qsTr("Trocar a senha"), qsTr("conta login")],
        ["region", "language", qsTr("Idioma"), qsTr("português inglês tradução língua")],
        ["region", "formats", qsTr("Formatos regionais"), qsTr("moeda número data hora país")],
        ["updates", "check", qsTr("Atualizações do sistema"), qsTr("apt segurança kernel drivers firmware instalar pacotes")],
        ["updates", "auto", qsTr("Verificação automática de atualizações"), qsTr("diária semanal frequência")],
        ["updates", "history", qsTr("Histórico de atualizações"), qsTr("instalados pacotes data")],
        ["about", "version", qsTr("Versão do sistema"), qsTr("debian plasma kernel wayland qt")]
    ]
    function plain(s) { return s.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase() }
    function find(text, titles) {
        const words = plain(text).split(/\s+/).filter(w => w !== "")
        if (words.length === 0) return []
        const out = []
        for (const [page, key, title, extra] of entries) {
            const name = plain(title), all = name + " " + plain(extra + " " + titles[page])
            if (words.every(w => all.includes(w)))
                out.push({ page: page, key: key, title: title, score: words.every(w => plain(titles[page]).includes(w)) || name.startsWith(words[0]) ? 0 : words.every(w => name.includes(w)) ? 1 : 2 })
        }
        return out.sort((a, b) => a.score - b.score)
    }
}
