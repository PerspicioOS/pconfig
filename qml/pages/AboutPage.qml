// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Card {
        title: qsTr("Sistema")
        Repeater {
            model: System.software
            Info { required property var modelData; required property int index; anchor: index === 0 ? "version" : ""; label: modelData.label; value: modelData.value }
        }
        Setting {
            text: qsTr("Precisa de ajuda?")
            description: qsTr("Copia estas informações e as do computador, sem o nome dele, para colar num pedido de suporte.")
            PillButton { text: qsTr("Copiar"); onClicked: App.copy(System.report()) }
        }
    }
    Card {
        title: "PConfig " + App.version
        Info { label: qsTr("Nome completo"); value: "Perspicio Configuration" }
        Info { label: qsTr("Licença"); value: qsTr("MIT, software livre") }
        Info { label: qsTr("Privacidade"); value: qsTr("Sem telemetria e sem serviços próprios") }
        Setting {
            text: qsTr("Código-fonte")
            description: "github.com/PerspicioOS/pconfig"
            PillButton { text: qsTr("Abrir"); onClicked: Qt.openUrlExternally("https://github.com/PerspicioOS/pconfig") }
        }
    }
}
