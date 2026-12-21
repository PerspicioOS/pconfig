// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic as C

// Página rolável de uma seção, com a mesma margem das páginas da PStore e do Pulse
Flickable {
    id: page

    default property alias content: column.data
    // Leva até uma opção encontrada pela pesquisa e a destaca por um instante
    function reveal(key) {
        const row = find(column, key)
        if (!row) return
        contentY = Math.max(0, Math.min(row.mapToItem(column, 0, 0).y - 60, contentHeight - height))
        row.flash()
    }
    function find(item, key) {
        for (const child of item.children) {
            if (child.anchor === key && child.visible) return child
            const inner = find(child, key)
            if (inner) return inner
        }
        return null
    }

    clip: true
    contentWidth: width
    contentHeight: column.implicitHeight + 22
    boundsBehavior: Flickable.StopAtBounds
    C.ScrollBar.vertical: C.ScrollBar {}

    Column {
        id: column
        x: 18
        y: 4
        width: page.width - 36
        spacing: 12
    }
}
