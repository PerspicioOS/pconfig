// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Repeater {
        model: Input.devices.length
        Card {
            id: card
            required property int index
            readonly property var device: Input.devices[index] ?? ({})
            title: device.touchpad ? qsTr("Touchpad") : qsTr("Mouse")
            note: device.name ?? ""
            Slide {
                anchor: card.index === 0 ? "speed" : ""
                visible: card.device.canSpeed === true
                text: qsTr("Velocidade do ponteiro")
                from: -1; to: 1; step: 0.1
                value: card.device.speed ?? 0
                onMoved: value => Input.setDevice(card.device.sysName, "pointerAcceleration", value)
            }
            Toggle {
                visible: card.device.canFlat === true && !card.device.touchpad
                text: qsTr("Aceleração do ponteiro")
                description: qsTr("Movimentos rápidos levam o ponteiro mais longe.")
                checked: card.device.flat === false
                onToggled: on => Input.setDevice(card.device.sysName, "pointerAccelerationProfileFlat", !on)
            }
            Toggle {
                visible: card.device.canTap === true
                text: qsTr("Tocar para clicar")
                checked: card.device.tap === true
                onToggled: on => Input.setDevice(card.device.sysName, "tapToClick", on)
            }
            Toggle {
                anchor: card.index === 0 ? "natural" : ""
                visible: card.device.canNatural === true
                text: qsTr("Rolagem natural")
                description: qsTr("O conteúdo acompanha os dedos, como no celular.")
                checked: card.device.natural === true
                onToggled: on => Input.setDevice(card.device.sysName, "naturalScroll", on)
            }
            Toggle {
                visible: card.device.canTyping === true
                text: qsTr("Desligar enquanto digito")
                checked: card.device.typing === true
                onToggled: on => Input.setDevice(card.device.sysName, "disableWhileTyping", on)
            }
            Toggle {
                visible: card.device.canLeft === true
                text: qsTr("Trocar os botões (canhoto)")
                checked: card.device.left === true
                onToggled: on => Input.setDevice(card.device.sysName, "leftHanded", on)
            }
        }
    }
    Card {
        visible: Input.devicesLoaded && Input.devices.length === 0
        title: qsTr("Mouse e touchpad")
        Note { text: qsTr("O KWin não informou nenhum mouse ou touchpad configurável. Estas opções precisam da sessão Wayland.") }
    }
    Card {
        title: qsTr("Teclado")
        Repeater {
            model: Input.layouts.length
            Setting {
                id: layout
                required property int index
                readonly property var info: Input.layouts[index] ?? ({})
                text: info.text ?? ""
                description: index === 0 ? qsTr("Layout principal") : ""
                PillButton { visible: layout.index > 0; text: qsTr("Tornar principal"); onClicked: Input.preferLayout(layout.index) }
                PillButton { visible: Input.layouts.length > 1; text: qsTr("Remover"); onClicked: Input.removeLayout(layout.index) }
            }
        }
        Setting {
            anchor: "layouts"
            text: Input.layouts.length === 0 ? qsTr("Layout definido pelo sistema") : qsTr("Outro layout")
            description: Input.layouts.length === 0 ? qsTr("Ao escolher um layout aqui, ele passa a valer só para a sua conta.") : ""
            PillButton { text: Input.layouts.length === 0 ? qsTr("Escolher…") : qsTr("Adicionar…"); onClicked: layouts.show(qsTr("Layout do teclado"), Input.allLayouts(), undefined) }
        }
        Slide {
            anchor: "repeat"
            text: qsTr("Espera para repetir uma tecla")
            from: 150; to: 1000; step: 50
            value: Input.repeatDelay
            valueText: qsTr("%1 ms").arg(current)
            onMoved: value => Input.setRepeat(value, Input.repeatRate)
        }
        Slide {
            text: qsTr("Velocidade da repetição")
            from: 5; to: 60
            value: Input.repeatRate
            valueText: qsTr("%1 por segundo").arg(current)
            onMoved: value => Input.setRepeat(Input.repeatDelay, value)
        }
        Choice {
            text: qsTr("Num Lock ao entrar")
            options: [{ value: 0, text: qsTr("Ligar") }, { value: 1, text: qsTr("Desligar") }, { value: 2, text: qsTr("Não mudar") }]
            value: Input.numLock
            onActivated: value => Input.setNumLock(value)
        }
    }
    Card {
        id: keys
        readonly property var list: Input.shortcuts()
        title: qsTr("Atalhos principais")
        visible: list.length > 0 || editor.present
        Repeater {
            model: keys.list
            Info { required property var modelData; required property int index; anchor: index === 0 ? "shortcuts" : ""; label: modelData.label; value: modelData.value }
        }
        KdeLink { id: editor; module: "kcm_keys"; text: qsTr("Mudar ou criar atalhos") }
    }

    Picker { id: layouts; onPicked: value => Input.addLayout(value) }
}
