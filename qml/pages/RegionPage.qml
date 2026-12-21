// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    function name(value) { return Region.locales.find(l => l.value === value)?.text ?? value }

    Card {
        visible: Region.pending
        Setting {
            strong: true
            text: qsTr("Saia da sessão para aplicar")
            description: qsTr("O idioma e os formatos novos valem quando você entrar de novo.")
            PillButton { text: qsTr("Sair da sessão…"); primary: true; onClicked: App.promptLogout() }
        }
    }
    Card {
        title: qsTr("Idioma")
        Setting {
            anchor: "language"
            text: qsTr("Idioma do sistema e dos aplicativos")
            PillButton { text: page.name(Region.language) + "   ▾"; onClicked: { pick.formats = false; pick.show(qsTr("Idioma"), Region.locales, Region.language) } }
        }
        KdeLink { module: "kcm_regionandlang"; text: qsTr("Adicionar outro idioma"); description: qsTr("A lista acima mostra só os idiomas já preparados neste computador.") }
    }
    Card {
        title: qsTr("Formatos")
        Setting {
            anchor: "formats"
            text: qsTr("Números, datas e moeda")
            PillButton {
                text: (Region.formats === "" ? qsTr("Igual ao idioma") : Region.formats === "custom" ? qsTr("Personalizado no KDE") : page.name(Region.formats)) + "   ▾"
                onClicked: { pick.formats = true; pick.show(qsTr("Formatos"), [{ value: "", text: qsTr("Igual ao idioma") }].concat(Region.locales), Region.formats) }
            }
        }
        Repeater { model: Region.examples; Info { required property var modelData; label: modelData.label; value: modelData.value } }
    }

    Picker {
        id: pick
        property bool formats
        onPicked: value => formats ? Region.setFormats(value) : Region.setLanguage(value)
    }
}
