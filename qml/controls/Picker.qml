// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Layouts
import Perspicio.UI

// Escolha numa lista longa, com pesquisa (fusos, layouts, fontes, aplicativos)
Sheet {
    id: dlg

    property var options: []                 // [{ value, text }]
    property var value
    property var filtered: options
    signal picked(var value)

    function show(titleText, list, current) {
        title = titleText
        options = list
        value = current
        field.text = ""
        open()
    }
    function plain(s) { return s.normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase() }
    function choose(v) { answered = true; close(); picked(v) }

    width: 460
    confirmText: ""
    onOpened: {
        field.forceActiveFocus()
        const i = options.findIndex(o => o.value === value)
        if (i >= 0) { list.currentIndex = i; list.positionViewAtIndex(i, ListView.Center) }
    }
    onClosed: { options = []; filtered = [] }
    onOptionsChanged: filtered = options

    SearchField {
        id: field
        Layout.fillWidth: true
        placeholderText: qsTr("Pesquisar")
        onTextChanged: {
            const words = dlg.plain(text).split(/\s+/).filter(w => w !== "")
            dlg.filtered = words.length === 0 ? dlg.options : dlg.options.filter(o => { const t = dlg.plain(o.text); return words.every(w => t.includes(w)) })
            list.currentIndex = 0
        }
        Keys.onDownPressed: list.incrementCurrentIndex()
        Keys.onUpPressed: list.decrementCurrentIndex()
        onAccepted: if (list.currentIndex >= 0 && list.currentIndex < dlg.filtered.length) dlg.choose(dlg.filtered[list.currentIndex].value)
    }
    ListView {
        id: list
        Layout.fillWidth: true
        Layout.preferredHeight: 300
        clip: true
        model: dlg.filtered
        boundsBehavior: Flickable.StopAtBounds
        C.ScrollBar.vertical: C.ScrollBar {}
        delegate: Rectangle {
            id: option
            required property var modelData
            required property int index
            readonly property bool chosen: modelData.value === dlg.value
            width: ListView.view.width - 10
            height: Theme.menuItemHeight
            radius: Theme.menuItemRadius
            color: ListView.isCurrentItem || hover.hovered ? Theme.hover : "transparent"
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.text
            Label { anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 34; verticalAlignment: Text.AlignVCenter; text: option.modelData.text }
            Glyph { visible: option.chosen; anchors.right: parent.right; anchors.rightMargin: 10; anchors.verticalCenter: parent.verticalCenter; size: 18; name: "check" }
            HoverHandler { id: hover }
            TapHandler { onTapped: dlg.choose(option.modelData.value) }
        }
        Label { visible: list.count === 0; anchors.centerIn: parent; text: qsTr("Nada encontrado"); dim: true }
    }
}
