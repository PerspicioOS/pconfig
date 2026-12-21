// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick

// Opção de liga/desliga
Setting {
    id: row
    property bool checked: false
    property alias available: sw.enabled
    signal toggled(bool on)
    Switch { id: sw; checked: row.checked; accessibleName: row.text; onToggled: on => row.toggled(on) }
}
