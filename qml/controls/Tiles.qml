// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import Perspicio.UI

// Escolha entre duas a quatro opções principais, em blocos com ícone. Proposta para a Perspicio UI:
// só usa os tokens do Theme. Como o Switch, não muda sozinho: pede em activated() e mostra "value".
Row {
    id: tiles

    property var options: []                 // [{ value, text, description, glyph }]
    property var value
    property string label
    property string anchor
    signal activated(var value)
    property real tileHeight: 92             // todos com a altura do maior
    function flash() {}
    function measure() {
        let tallest = 92
        for (let i = 0; i < repeater.count; ++i)
            tallest = Math.max(tallest, repeater.itemAt(i)?.needed ?? 0)
        tileHeight = tallest
    }

    width: parent ? parent.width : implicitWidth
    topPadding: 4
    bottomPadding: 8
    spacing: 8
    Accessible.role: Accessible.Grouping
    Accessible.name: label

    Repeater {
        id: repeater
        model: tiles.options.length
        delegate: Rectangle {
            id: tile
            required property int index
            readonly property var option: tiles.options[index] ?? ({})
            readonly property bool checked: option.value === tiles.value

            width: (tiles.width - tiles.spacing * (repeater.count - 1)) / repeater.count
            readonly property real needed: content.implicitHeight + 22
            onNeededChanged: tiles.measure()
            height: tiles.tileHeight
            radius: Theme.itemRadius
            color: checked ? Theme.selected : hover.hovered ? Theme.hover : "transparent"
            border.color: checked ? Theme.accent : Theme.border
            Behavior on color { ColorAnimation { duration: Theme.durationFade } }

            activeFocusOnTab: true
            Accessible.role: Accessible.RadioButton
            Accessible.name: option.text ?? ""
            Accessible.description: option.description ?? ""
            Accessible.checkable: true
            Accessible.checked: checked
            Accessible.onPressAction: tiles.activated(option.value)
            Keys.onPressed: event => {
                if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter)
                    tiles.activated(option.value)
                else if (event.key === Qt.Key_Left && index > 0)
                    repeater.itemAt(index - 1).forceActiveFocus()
                else if (event.key === Qt.Key_Right && index < repeater.count - 1)
                    repeater.itemAt(index + 1).forceActiveFocus()
                else
                    return
                event.accepted = true
            }

            Column {
                id: content
                x: 12
                y: 11
                width: tile.width - 24
                spacing: 3
                Glyph { name: tile.option.glyph ?? ""; size: 22 }
                Label { width: parent.width; text: tile.option.text ?? ""; font.weight: tile.checked ? Font.DemiBold : Font.Normal }
                Label { width: parent.width; visible: text !== ""; text: tile.option.description ?? ""; dim: true; elide: Text.ElideNone; wrapMode: Text.Wrap }
            }
            HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
            TapHandler { onTapped: tiles.activated(tile.option.value) }
            FocusRing { shown: tile.activeFocus; radius: tile.radius + 3 }
        }
    }
}
