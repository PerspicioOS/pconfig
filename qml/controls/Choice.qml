// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick

// Opção com poucas alternativas
Setting {
    id: row
    property alias options: selector.options
    property alias value: selector.value
    property alias placeholder: selector.placeholder
    property alias menuWidth: selector.menuWidth
    property alias available: selector.enabled
    signal activated(var value)
    Selector { id: selector; label: row.text; onActivated: v => row.activated(v) }
}
