// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Grupo de opções (mesmo fundo e raio dos cartões da PStore e do Pulse)
Rectangle {
    id: card

    property string title
    property string note
    default property alias content: column.data

    width: parent ? parent.width : implicitWidth
    implicitHeight: heading.height + column.implicitHeight + 16
    radius: Theme.menuRadius
    color: Theme.fieldBg

    Item {
        id: heading
        x: 16
        y: 8
        width: card.width - 32
        height: card.title === "" ? 0 : 30
        Label {
            id: titleLabel
            visible: card.title !== ""
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth, parent.width)
            text: card.title
            font.weight: Font.DemiBold
            Accessible.role: Accessible.Heading
        }
        Label {
            anchors.right: parent.right
            anchors.left: titleLabel.right
            anchors.leftMargin: 12
            anchors.baseline: titleLabel.baseline
            horizontalAlignment: Text.AlignRight
            text: card.note
            dim: true
        }
    }
    Column {
        id: column
        x: 16
        y: 8 + heading.height
        width: card.width - 32
    }
}
