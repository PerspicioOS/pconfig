// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Item {
    id: view

    property string query
    property var titles
    readonly property var found: titles ? index.find(query, titles) : []
    signal chosen(string page, string key)
    function focusFirst() { if (list.count > 0) list.itemAt(0).forceActiveFocus() }

    SearchIndex { id: index }

    Page {
        anchors.fill: parent
        Column {
            width: parent.width
            spacing: 2
            Repeater {
                id: list
                model: view.found
                SidebarItem {
                    id: result
                    required property var modelData
                    text: modelData.title
                    iconSource: "image://glyph/" + modelData.page + "/" + Theme.text.toString().slice(-6)
                    onClicked: view.chosen(modelData.page, modelData.key)
                    Label { height: Theme.sidebarItemHeight; verticalAlignment: Text.AlignVCenter; text: view.titles[result.modelData.page]; dim: true }
                }
            }
        }
    }
    EmptyState { anchors.fill: parent; visible: view.found.length === 0; message: qsTr("Nenhuma configuração encontrada") }
}
