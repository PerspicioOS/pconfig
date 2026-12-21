// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import Perspicio.UI

// Uma opção: nome e explicação à esquerda, controle à direita. anchor: chave usada pela pesquisa.
Item {
    id: row

    property string text
    property string description
    property string glyph
    property string anchor
    property bool strong: false
    property bool line: y > 0                 // linha que separa da opção de cima
    property real indent: 0                   // espaço para uma imagem à esquerda (foto da conta)
    default property alias control: area.data
    function flash() { highlight.opacity = 1; fade.restart() }

    width: parent ? parent.width : implicitWidth
    Layout.fillWidth: true                    // dentro dos diálogos
    implicitHeight: Math.max(48, labels.implicitHeight + 18, area.childrenRect.height + 12)

    Rectangle {
        id: highlight
        anchors.fill: parent
        anchors.leftMargin: -8
        anchors.rightMargin: -8
        radius: Theme.itemRadius
        color: Theme.selected
        opacity: 0
        Behavior on opacity { NumberAnimation { duration: Theme.durationFade } }
        Timer { id: fade; interval: 1400; onTriggered: highlight.opacity = 0 }
    }
    Separator { visible: row.line; width: parent.width }

    Glyph {
        id: icon
        visible: row.glyph !== ""
        anchors.verticalCenter: parent.verticalCenter
        name: row.glyph
        size: 20
    }
    Column {
        id: labels
        anchors.left: icon.visible ? icon.right : parent.left
        anchors.leftMargin: icon.visible ? 12 : row.indent
        anchors.right: area.left
        anchors.rightMargin: 16
        anchors.verticalCenter: parent.verticalCenter
        spacing: 2
        Label {
            width: parent.width
            text: row.text
            font.weight: row.strong ? Font.DemiBold : Font.Normal
            wrapMode: Text.Wrap
            maximumLineCount: 3
        }
        Label {
            width: parent.width
            visible: text !== ""
            text: row.description
            dim: true
            elide: Text.ElideNone
            wrapMode: Text.Wrap
        }
    }
    Row {
        id: area
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
    }
}
