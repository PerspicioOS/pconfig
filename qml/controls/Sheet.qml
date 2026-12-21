// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Layouts
import PConfig
import Perspicio.UI

// Janelinha com título, texto, conteúdo livre e botões. Registra-se em Modal enquanto aberta.
GlassDialog {
    id: dlg

    property string title
    property string message
    property string error                     // em vermelho, acima dos botões
    property string confirmText: qsTr("OK")
    property string cancelText: qsTr("Cancelar")
    property bool danger: false
    property bool confirmEnabled: true
    default property alias body: area.data
    signal confirmed()                        // quem recebe decide se fecha (close())
    signal dismissed()

    property bool counted: false
    property bool answered: false
    function count(open) {
        if (counted === open) return
        counted = open
        Modal.count += open ? 1 : -1
    }

    width: 420
    onAboutToShow: { answered = false; error = ""; count(true) }
    onClosed: { count(false); if (!answered) dismissed() }
    Component.onDestruction: count(false)

    contentItem: ColumnLayout {
        spacing: 12
        Text {
            Layout.fillWidth: true
            text: dlg.title
            color: Theme.text
            font.pixelSize: Theme.fontTitle
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            Accessible.role: Accessible.Heading
        }
        Text {
            Layout.fillWidth: true
            visible: text !== ""
            text: dlg.message
            color: Theme.subtext
            font.pixelSize: Theme.fontBody
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
        }
        ColumnLayout { id: area; Layout.fillWidth: true; spacing: 10; visible: children.length > 0 }
        Text {
            Layout.fillWidth: true
            visible: text !== ""
            text: dlg.error
            color: Theme.danger
            font.pixelSize: Theme.fontSmall
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight
            Layout.topMargin: 6
            spacing: 8
            PillButton { visible: dlg.cancelText !== ""; text: dlg.cancelText; onClicked: dlg.close() }
            PillButton {
                visible: dlg.confirmText !== ""
                enabled: dlg.confirmEnabled
                opacity: enabled ? 1 : Theme.opacityDisabled
                text: dlg.confirmText
                primary: true
                danger: dlg.danger
                onClicked: dlg.accept()
            }
        }
    }
    function accept() {
        if (!confirmEnabled) return
        error = ""
        answered = true
        confirmed()
        if (visible && error !== "") answered = false     // continua aberta, com o erro
    }
}
