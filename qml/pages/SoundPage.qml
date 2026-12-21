// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Component.onCompleted: Audio.watching = true
    Component.onDestruction: Audio.watching = false

    component Devices: Card {
        id: card
        property bool output
        readonly property var list: output ? Audio.outputs : Audio.inputs
        readonly property var current: list.find(d => d.current) ?? list[0]
        visible: Audio.available
        Slide {
            anchor: card.output ? "output" : "input"
            visible: card.current !== undefined
            glyph: card.current?.muted ? "muted" : card.output ? "sound" : "mic"
            text: card.output ? qsTr("Volume") : qsTr("Sensibilidade")
            live: true
            to: 100
            value: Math.min(100, card.current?.volume ?? 0)
            valueText: card.current?.muted ? qsTr("Mudo") : (card.current?.volume ?? 0) + "%"
            onMoved: value => Audio.setVolume(card.output, card.current.index, value)
        }
        Toggle {
            visible: card.current !== undefined
            text: card.output ? qsTr("Sem som") : qsTr("Microfone desligado")
            checked: card.current?.muted === true
            onToggled: on => Audio.setMuted(card.output, card.current.index, on)
        }
        Choice {
            visible: card.list.length > 0
            text: card.output ? qsTr("Tocar o som em") : qsTr("Gravar com")
            menuWidth: 380
            options: card.list.map(d => ({ value: d.id, text: d.name }))
            value: card.current?.id
            onActivated: value => Audio.setCurrent(card.output, value)
        }
        Note { visible: card.list.length === 0; text: card.output ? qsTr("Nenhuma saída de som encontrada.") : qsTr("Nenhum microfone encontrado.") }
    }

    Devices { title: qsTr("Saída"); output: true }
    Devices { title: qsTr("Entrada"); output: false }
    Card { visible: Audio.loaded && !Audio.available; title: qsTr("O serviço de som (PipeWire) não está disponível"); Note { text: qsTr("Tente sair da sessão e entrar de novo.") } }
    Card { visible: advanced.present; KdeLink { id: advanced; module: "kcm_pulseaudio"; text: qsTr("Mais opções de som"); description: qsTr("Volume por aplicativo, perfis da placa e teste dos alto-falantes.") } }
}
