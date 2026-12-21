// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQml.Models
import Perspicio.UI

// Escolha entre poucas opções: botão com a opção atual, que abre um menu (mesmo desenho do
// OptionSelector do Vox, do Textus, do Audire e da PStore). O menu só existe depois do primeiro uso.
PillButton {
    id: selector

    property var options: []                 // [{ value, text }]
    property var value
    property string label
    property string placeholder: qsTr("Escolher…")
    property int menuWidth: Theme.menuWidth
    signal activated(var value)

    readonly property string currentText: options.find(o => o.value === value)?.text ?? placeholder
    text: (currentText.length > 34 ? currentText.slice(0, 33) + "…" : currentText) + "   ▾"
    opacity: enabled ? 1 : Theme.opacityDisabled
    Accessible.name: label + ": " + currentText
    Accessible.role: Accessible.ComboBox
    onClicked: {
        loader.active = true
        loader.item.popup(selector, selector.width - menuWidth, selector.height + 4)
    }

    Loader {
        id: loader
        active: false
        sourceComponent: GlassMenu {
            id: menu
            width: selector.menuWidth
            Instantiator {
                model: selector.options.length
                delegate: GlassMenuItem {
                    required property int index
                    readonly property var option: selector.options[index] ?? ({})
                    width: selector.menuWidth - Theme.menuPadding * 2
                    text: (option.value === selector.value ? "✓   " : "      ") + (option.text ?? "")
                    onTriggered: selector.activated(option.value)
                }
                onObjectAdded: (index, object) => menu.insertItem(index, object)
                onObjectRemoved: (index, object) => menu.removeItem(object)
            }
        }
    }
}
