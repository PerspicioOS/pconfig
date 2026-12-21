// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import Perspicio.UI

// Campo de texto com rótulo, para os diálogos
ColumnLayout {
    id: field
    property string label
    property alias text: input.text
    property alias placeholder: input.placeholderText
    property bool secret: false
    signal accepted()
    signal edited()
    function focusInput() { input.forceActiveFocus() }

    Layout.fillWidth: true
    spacing: 4
    Label { text: field.label; dim: true }
    GlassTextField {
        id: input
        Layout.fillWidth: true
        Layout.preferredHeight: Theme.fieldHeight
        echoMode: field.secret ? TextInput.Password : TextInput.Normal
        passwordMaskDelay: 0
        inputMethodHints: field.secret ? Qt.ImhHiddenText | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhSensitiveData : Qt.ImhNone
        Accessible.name: field.label
        onAccepted: field.accepted()
        onTextEdited: field.edited()
    }
}
