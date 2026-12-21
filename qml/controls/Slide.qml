// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Opção com controle deslizante. live: envia durante o arraste (volume); senão, só ao soltar.
Setting {
    id: row
    property real value: 0
    property real from: 0
    property real to: 100
    property real step: 1
    property bool live: false
    property string valueText
    readonly property alias current: slider.value
    signal moved(real value)

    Label { visible: row.valueText !== ""; anchors.verticalCenter: parent.verticalCenter; text: row.valueText; dim: true }
    GlassSlider {
        id: slider
        width: Math.min(220, row.width * 0.38)
        from: row.from
        to: row.to
        stepSize: row.step
        Accessible.name: row.text
        // Enquanto a pessoa arrasta, o valor que volta do sistema não puxa o controle
        Binding { target: slider; property: "value"; value: row.value; when: !slider.pressed && !settle.running; restoreMode: Binding.RestoreNone }
        Timer { id: settle; interval: 350 }
        Timer { id: throttle; interval: 60; onTriggered: row.moved(slider.value) }
        onMoved: {
            if (row.live) { if (!throttle.running) throttle.start() }
            else if (!pressed) row.moved(value)              // teclado e clique
            settle.restart()
        }
        onPressedChanged: if (!pressed) { throttle.stop(); settle.restart(); if (value !== row.value) row.moved(value) }
    }
}
