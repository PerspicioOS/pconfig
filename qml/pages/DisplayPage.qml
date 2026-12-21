// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Layouts
import PConfig
import Perspicio.UI

Page {
    id: page

    Component.onCompleted: Screens.read()
    readonly property int active: Screens.list.filter(s => s.enabled).length

    Repeater {
        model: Screens.list.length
        Card {
            id: card
            required property int index
            readonly property var screen: Screens.list[index] ?? ({})
            readonly property bool on: screen.enabled === true
            title: screen.name ?? ""
            note: Screens.list.length > 1 && screen.primary ? qsTr("Principal") : ""
            Toggle {
                anchor: card.index === 0 ? "monitors" : ""
                visible: Screens.list.length > 1
                text: qsTr("Usar esta tela")
                available: !Screens.busy && !(card.on && page.active === 1)
                checked: card.on
                onToggled: on => Screens.setEnabled(card.screen.id, on)
            }
            Setting {
                visible: page.active > 1 && card.on && !card.screen.primary
                text: qsTr("Tornar a tela principal")
                description: qsTr("Os painéis e as novas janelas aparecem nela.")
                PillButton { text: qsTr("Tornar principal"); enabled: !Screens.busy; onClicked: Screens.setPrimary(card.screen.id) }
            }
            Choice {
                visible: page.active === 2 && card.on && !card.screen.primary
                text: qsTr("Posição em relação à principal")
                available: !Screens.busy
                placeholder: qsTr("Espelhada ou sobreposta")
                options: [{ value: "left", text: qsTr("À esquerda") }, { value: "right", text: qsTr("À direita") }, { value: "above", text: qsTr("Acima") }, { value: "below", text: qsTr("Abaixo") }]
                value: card.screen.side
                onActivated: value => Screens.setSide(card.screen.id, value)
            }
            Setting {
                anchor: card.index === 0 ? "resolution" : ""
                visible: card.on
                text: qsTr("Resolução")
                PillButton {
                    enabled: !Screens.busy && card.screen.resolutions.length > 1
                    text: (card.screen.resolutions?.find(r => r.value === card.screen.resolution)?.text ?? "") + (enabled ? "   ▾" : "")
                    onClicked: { resolutions.screen = card.screen; resolutions.show(qsTr("Resolução"), card.screen.resolutions, card.screen.resolution) }
                }
            }
            Choice {
                visible: card.on && (card.screen.rates?.length ?? 0) > 1
                text: qsTr("Taxa de atualização")
                available: !Screens.busy
                options: card.screen.rates ?? []
                value: card.screen.modeId
                onActivated: value => Screens.setMode(card.screen.id, value)
            }
            Choice {
                anchor: card.index === 0 ? "scale" : ""
                visible: card.on
                text: qsTr("Escala")
                description: qsTr("Aumenta ou diminui tudo o que aparece na tela.")
                available: !Screens.busy
                readonly property var steps: [1, 1.25, 1.5, 1.75, 2, 2.5, 3]
                readonly property real current: Math.round((card.screen.scale ?? 1) * 100) / 100
                options: steps.concat(steps.includes(current) ? [] : [current]).sort((a, b) => a - b).map(s => ({ value: s, text: Math.round(s * 100) + "%" }))
                value: current
                onActivated: value => Screens.setScale(card.screen.id, value)
            }
            Choice {
                anchor: card.index === 0 ? "rotation" : ""
                visible: card.on
                text: qsTr("Orientação")
                available: !Screens.busy
                options: [{ value: 1, text: qsTr("Normal") }, { value: 2, text: qsTr("Girada à esquerda") }, { value: 8, text: qsTr("Girada à direita") }, { value: 4, text: qsTr("De cabeça para baixo") }]
                value: card.screen.rotation
                onActivated: value => Screens.setRotation(card.screen.id, value)
            }
        }
    }
    Card {
        visible: Screens.loaded && Screens.list.length === 0
        title: qsTr("As telas não puderam ser lidas")
        Note { text: Screens.available ? qsTr("O KScreen não respondeu.") : qsTr("O KScreen (pacote libkscreen-bin) não está instalado.") }
    }
    Card { visible: advanced.present; KdeLink { id: advanced; module: "kcm_kscreen"; text: qsTr("Mais opções de tela"); description: qsTr("Arrastar as telas, espelhar, HDR e perfis de cor.") } }

    Picker {
        id: resolutions
        property var screen
        onPicked: value => Screens.setResolution(screen.id, screen.resolutions.find(r => r.value === value).size)
    }
    Sheet {
        id: keep
        title: qsTr("Manter esta configuração?")
        message: qsTr("Sem resposta, a tela volta ao que era em %1 s.").arg(Screens.countdown)
        confirmText: qsTr("Manter")
        cancelText: qsTr("Desfazer")
        closePolicy: C.Popup.NoAutoClose
        onConfirmed: { Screens.keep(); close() }
        onDismissed: Screens.revert()
    }
    Connections {
        target: Screens
        function onCountdownChanged() {
            if (Screens.countdown > 0 && !keep.visible) keep.open()
            else if (Screens.countdown === 0 && keep.visible) { keep.answered = true; keep.close() }
        }
    }
}
