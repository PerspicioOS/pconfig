// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Layouts
import Perspicio.UI

// Lista de pacotes dentro de um diálogo, rolável quando é grande
ColumnLayout {
    id: list
    property string title
    property var names: []
    property bool lines: false
    property bool alert: false

    Layout.fillWidth: true
    spacing: 4
    Label { text: list.title; font.pixelSize: Theme.fontSmall; font.weight: Font.DemiBold; color: list.alert ? Theme.danger : Theme.text }
    Flickable {
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(150, body.implicitHeight)
        contentHeight: body.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        C.ScrollBar.vertical: C.ScrollBar {}
        Label { id: body; width: parent.width - 10; dim: true; wrapMode: Text.Wrap; elide: Text.ElideNone; text: list.names.join(list.lines ? "\n" : ", ") }
    }
}
