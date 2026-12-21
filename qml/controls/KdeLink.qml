// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import PConfig
import Perspicio.UI

// Opções avançadas que ainda não estão no PConfig: abre o módulo do KDE. Some se ele não existir.
Setting {
    id: row
    property string module
    property string button: qsTr("Abrir no KDE")
    readonly property bool present: App.hasModule(module)
    visible: present
    PillButton { text: row.button; Accessible.description: row.text; onClicked: App.openModule(row.module) }
}
