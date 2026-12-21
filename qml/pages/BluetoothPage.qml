// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as C
import PConfig
import Perspicio.UI

Page {
    id: page

    Component.onCompleted: Bluetooth.watching = true
    Component.onDestruction: Bluetooth.watching = false

    Card {
        visible: Bluetooth.loaded
        Toggle {
            anchor: "bluetooth"
            glyph: "bluetooth"
            text: qsTr("Bluetooth")
            description: !Bluetooth.available ? qsTr("Nenhum adaptador Bluetooth encontrado.")
                       : Bluetooth.powered ? qsTr("Este computador aparece como “%1”.").arg(Bluetooth.name) : ""
            available: Bluetooth.available
            checked: Bluetooth.powered
            onToggled: on => Bluetooth.setPowered(on)
        }
    }
    Card {
        visible: Bluetooth.powered && Bluetooth.known.length > 0
        title: qsTr("Meus dispositivos")
        Repeater {
            model: Bluetooth.known.length
            Setting {
                id: device
                required property int index
                readonly property var info: Bluetooth.known[index] ?? ({})
                text: info.name ?? ""
                strong: info.connected === true
                description: [info.kind, info.busy ? qsTr("Aguarde…") : info.connected ? qsTr("Conectado") : qsTr("Desconectado"),
                              info.battery >= 0 ? qsTr("Bateria: %1%").arg(info.battery) : ""].filter(s => s).join(" · ")
                PillButton { text: qsTr("Remover"); onClicked: confirm.ask(qsTr("Remover “%1”?").arg(device.info.name), qsTr("Para usar de novo, será preciso parear outra vez."), qsTr("Remover"), () => Bluetooth.remove(device.info.path)) }
                PillButton { enabled: !device.info.busy; text: device.info.connected ? qsTr("Desconectar") : qsTr("Conectar"); onClicked: Bluetooth.setConnected(device.info.path, !device.info.connected) }
            }
        }
    }
    Card {
        visible: Bluetooth.powered
        title: qsTr("Por perto")
        note: Bluetooth.discovering ? qsTr("Procurando…") : ""
        Repeater {
            model: Bluetooth.nearby.length
            Setting {
                id: near
                required property int index
                readonly property var info: Bluetooth.nearby[index] ?? ({})
                text: info.name ?? ""
                description: info.busy ? qsTr("Pareando…") : info.kind ?? ""
                PillButton { enabled: !near.info.busy; text: qsTr("Parear"); primary: true; onClicked: Bluetooth.pair(near.info.path) }
            }
        }
        Note { visible: Bluetooth.nearby.length === 0; text: qsTr("Deixe o dispositivo ligado e em modo de pareamento para ele aparecer aqui.") }
    }
    Card { visible: advanced.present && Bluetooth.available; KdeLink { id: advanced; module: "kcm_bluetooth"; text: qsTr("Mais opções de Bluetooth"); description: qsTr("Nome do computador, visibilidade e envio de arquivos.") } }

    Confirm { id: confirm }
    Sheet {
        id: code
        property string mode                    // confirm, show, ask
        title: mode === "confirm" ? qsTr("O número é o mesmo?") : qsTr("Parear “%1”").arg(device)
        property string device
        property string number
        message: mode === "confirm" ? qsTr("Confira se “%1” mostra este mesmo número.").arg(device)
               : mode === "show" ? qsTr("Digite este número em “%1” e aperte Enter nele.").arg(device) : qsTr("Digite o número mostrado em “%1”, ou o que está no manual (muitas vezes 0000).").arg(device)
        confirmText: mode === "confirm" ? qsTr("É o mesmo") : mode === "ask" ? qsTr("Parear") : ""
        closePolicy: C.Popup.NoAutoClose
        function start(m, name, n) { mode = m; device = name; number = n; pin.text = ""; open() }
        onOpened: if (mode === "ask") pin.focusInput()
        onConfirmed: { close(); Bluetooth.answer(true, pin.text) }
        onDismissed: Bluetooth.answer(false, "")
        Text { visible: code.mode !== "ask"; text: code.number; color: Theme.text; font.pixelSize: 30; font.weight: Font.DemiBold; font.letterSpacing: 4 }
        Field { id: pin; visible: code.mode === "ask"; label: qsTr("Número"); onAccepted: code.accept() }
    }
    Connections {
        target: Bluetooth
        function onConfirmCode(device, number) { code.start("confirm", device, number) }
        function onShowCode(device, number) { code.start("show", device, number) }
        function onAskCode(device) { code.start("ask", device, "") }
        function onPairingFinished() { if (code.visible) { code.answered = true; code.close() } }
    }
}
