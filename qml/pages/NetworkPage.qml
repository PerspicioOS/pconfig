// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Component.onCompleted: Network.watching = true
    Component.onDestruction: Network.watching = false

    function security(s) {
        return s === "open" ? qsTr("Aberta, sem senha") : s === "owe" ? qsTr("Aberta, cifrada") : s === "wep" ? qsTr("Segurança antiga (WEP)")
             : s === "sae" ? "WPA3" : s === "enterprise" ? qsTr("Corporativa") : "WPA2"
    }
    function state(s) { return s === "on" ? qsTr("Conectada") : s === "connecting" ? qsTr("Conectando…") : s === "leaving" ? qsTr("Desconectando…") : "" }

    Card {
        visible: Network.loaded
        title: Network.available ? Network.summary : qsTr("O NetworkManager não está disponível")
        Toggle {
            anchor: "wifi"
            visible: Network.available
            glyph: "network"
            text: qsTr("Wi-Fi")
            description: !Network.hasWifi ? qsTr("Nenhuma placa de Wi-Fi encontrada.")
                       : !Network.wifiHardware ? qsTr("Desligado por uma tecla do computador ou pelo modo avião.") : ""
            available: Network.hasWifi && Network.wifiHardware
            checked: Network.hasWifi && Network.wifiEnabled
            onToggled: on => Network.setWifiEnabled(on)
        }
    }
    Card {
        visible: Network.hasWifi && Network.wifiEnabled
        title: qsTr("Redes Wi-Fi")
        Repeater {
            model: Network.wifi.length
            Setting {
                id: net
                required property int index
                readonly property var info: Network.wifi[index] ?? ({})
                glyph: info.security === "open" || info.security === "owe" ? "network" : "lock"
                text: info.ssid ?? ""
                strong: info.state === "on"
                description: [page.state(info.state), page.security(info.security), info.saved && info.state === "off" ? qsTr("Salva") : "",
                              qsTr("Sinal de %1%").arg(info.strength)].filter(s => s !== "").join(" · ")
                PillButton { visible: net.info.saved === true; text: qsTr("Esquecer"); onClicked: confirm.ask(qsTr("Esquecer “%1”?").arg(net.info.ssid), qsTr("A senha salva será apagada. Para conectar de novo, será preciso digitá-la."), qsTr("Esquecer"), () => Network.forget(net.info.ssid)) }
                PillButton {
                    visible: net.info.security !== "enterprise" && net.info.security !== "wep" || net.info.saved === true
                    enabled: net.info.state === "off" || net.info.state === "on" || net.info.state === "connecting"
                    text: net.info.state === "off" ? qsTr("Conectar") : net.info.state === "connecting" ? qsTr("Cancelar") : qsTr("Desconectar")
                    primary: net.info.state === "off" && net.info.saved !== true
                    onClicked: net.info.state === "off" ? Network.connectWifi(net.info.ssid, "", false) : Network.disconnectWifi()
                }
                PillButton { visible: (net.info.security === "enterprise" || net.info.security === "wep") && !net.info.saved && App.hasModule("kcm_networkmanagement"); text: qsTr("Configurar no KDE"); onClicked: App.openModule("kcm_networkmanagement") }
            }
        }
        Setting {
            text: Network.wifi.length === 0 ? qsTr("Procurando redes…") : ""
            PillButton { text: qsTr("Rede oculta…"); onClicked: hidden.open() }
            PillButton { text: qsTr("Procurar de novo"); onClicked: Network.scan() }
        }
    }
    Card {
        visible: Network.available
        title: qsTr("Rede por cabo")
        Repeater {
            model: Network.wired.length
            Column {
                id: cable
                required property int index
                readonly property var info: Network.wired[index] ?? ({})
                width: parent.width
                Setting {
                    anchor: cable.index === 0 ? "wired" : ""
                    glyph: "cable"
                    text: qsTr("Cabo (%1)").arg(cable.info.device)
                    description: cable.info.state === "on" ? (cable.info.speed > 0 ? qsTr("Conectada a %1 Mb/s").arg(cable.info.speed) : qsTr("Conectada")) : cable.info.state === "connecting" ? qsTr("Conectando…")
                               : cable.info.state === "unplugged" ? qsTr("Cabo desconectado") : qsTr("Desligada")
                    Switch { visible: cable.info.state !== "unplugged"; accessibleName: qsTr("Usar a rede por cabo"); checked: cable.info.state === "on" || cable.info.state === "connecting"; onToggled: on => Network.setWired(cable.info.path, on) }
                }
                Info { visible: (cable.info.address ?? "") !== ""; label: qsTr("Endereço IP"); value: cable.info.address ?? "" }
                Info { visible: (cable.info.gateway ?? "") !== ""; label: qsTr("Roteador"); value: cable.info.gateway ?? "" }
                Info { visible: (cable.info.mac ?? "") !== ""; label: qsTr("Endereço físico (MAC)"); value: cable.info.mac ?? "" }
            }
        }
        Note { visible: Network.wired.length === 0; text: qsTr("Nenhuma placa de rede por cabo encontrada.") }
    }
    Card {
        visible: Network.dns.path !== undefined
        title: "DNS"
        note: Network.dns.name ?? ""
        Setting {
            anchor: "dns"
            text: Network.dns.automatic ? qsTr("Automático, definido pela rede") : qsTr("Definido por você")
            description: Network.dns.current ? qsTr("Em uso: %1").arg(Network.dns.current) : ""
            PillButton { text: qsTr("Alterar…"); onClicked: dns.open() }
        }
    }
    Card {
        visible: Network.available
        title: "VPN"
        Repeater {
            model: Network.vpns.length
            Toggle {
                required property int index
                readonly property var info: Network.vpns[index] ?? ({})
                glyph: "lock"
                text: info.name ?? ""
                description: page.state(info.state)
                checked: info.state === "on" || info.state === "connecting"
                onToggled: on => Network.setVpn(info.path, on)
            }
        }
        Note { visible: Network.vpns.length === 0; text: qsTr("Nenhuma VPN configurada.") }
        KdeLink { anchor: "vpn"; module: "kcm_networkmanagement"; text: qsTr("Adicionar ou editar conexões"); description: qsTr("VPN, IP fixo, proxy por conexão e redes corporativas.") }
    }

    Confirm { id: confirm }
    Sheet {
        id: password
        property string ssid
        title: qsTr("Conectar a “%1”").arg(ssid)
        confirmText: qsTr("Conectar")
        onOpened: key.focusInput()
        onClosed: key.text = ""
        onConfirmed: { error = Network.connectWifi(ssid, key.text, false); if (error === "") close() }
        Field { id: key; label: qsTr("Senha do Wi-Fi"); secret: !show.checked; onAccepted: password.accept() }
        Toggle { id: show; line: false; text: qsTr("Mostrar a senha"); onToggled: on => checked = on }
    }
    Connections { target: Network; function onPasswordNeeded(ssid) { password.ssid = ssid; show.checked = false; password.open() } }
    Sheet {
        id: hidden
        title: qsTr("Conectar a uma rede oculta")
        confirmText: qsTr("Conectar")
        onOpened: name.focusInput()
        onClosed: { name.text = ""; hiddenKey.text = "" }
        onConfirmed: { error = Network.connectWifi(name.text, hiddenKey.text, true); if (error === "") close() }
        Field { id: name; label: qsTr("Nome da rede") }
        Field { id: hiddenKey; label: qsTr("Senha (vazio se for aberta)"); secret: true; onAccepted: hidden.accept() }
    }
    Sheet {
        id: dns
        title: qsTr("Servidores DNS")
        message: qsTr("O DNS encontra os sites pelo nome. Vale só para a conexão “%1”. Deixe vazio para usar o da rede.").arg(Network.dns.name ?? "")
        confirmText: qsTr("Salvar")
        onAboutToShow: servers.text = Network.dns.servers ?? ""
        onOpened: servers.focusInput()
        onConfirmed: { error = Network.setDns(Network.dns.path, servers.text); if (error === "") close() }
        Field { id: servers; label: qsTr("Endereços, separados por vírgula"); placeholder: "9.9.9.9, 149.112.112.112"; onAccepted: dns.accept() }
    }
}
