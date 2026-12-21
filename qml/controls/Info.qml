// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Linha "nome … valor", só para leitura
Item {
    id: row
    property string label
    property string value
    property string anchor
    function flash() {}

    width: parent ? parent.width : implicitWidth
    implicitHeight: Math.max(38, content.implicitHeight + 16)
    Accessible.role: Accessible.StaticText
    Accessible.name: label + ": " + value

    Separator { visible: row.y > 0; width: parent.width }
    Label { anchors.verticalCenter: parent.verticalCenter; width: parent.width * 0.4; text: row.label; color: Theme.subtext }
    Label {
        id: content
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width * 0.6 - 12
        horizontalAlignment: Text.AlignRight
        text: row.value
        wrapMode: Text.Wrap
        elide: Text.ElideNone
    }
}
