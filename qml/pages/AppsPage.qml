// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Card {
        title: qsTr("Aplicativos padrão")
        Repeater {
            model: Applications.defaults.length
            Choice {
                id: kind
                required property int index
                readonly property var info: Applications.defaults[index] ?? ({})
                readonly property bool none: (info.options ?? []).length === 0
                anchor: index === 0 ? "defaults" : ""
                text: info.label ?? ""
                description: info.others ? qsTr("Alguns formatos abrem com %1.").arg(info.others) : ""
                available: !none
                placeholder: none ? qsTr("Nenhum instalado") : qsTr("Escolher…")
                menuWidth: 300
                options: info.options ?? []
                value: info.value
                onActivated: value => Applications.setDefault(info.key, value)
            }
        }
        KdeLink { module: "kcm_filetypes"; text: qsTr("Por tipo de arquivo") }
    }
    Card {
        title: qsTr("Iniciar com o sistema")
        Repeater {
            model: Applications.autostart.length
            Setting {
                id: entry
                required property int index
                readonly property var info: Applications.autostart[index] ?? ({})
                text: info.name ?? ""
                description: info.comment ?? ""
                PillButton { visible: entry.info.system === false; text: qsTr("Remover"); onClicked: Applications.removeAutostart(entry.info.file) }
                Switch { anchors.verticalCenter: parent.verticalCenter; accessibleName: entry.text; checked: entry.info.enabled === true; onToggled: on => Applications.setAutostart(entry.info.file, on) }
            }
        }
        Setting {
            anchor: "autostart"
            text: Applications.autostart.length === 0 ? qsTr("Nenhum aplicativo abre sozinho") : ""
            PillButton { text: qsTr("Adicionar…"); onClicked: apps.show(qsTr("Abrir ao entrar na sessão"), Applications.installed(), undefined) }
        }
    }
    Card {
        visible: App.hasProgram("pstore")
        Setting { text: qsTr("Instalar, remover e atualizar aplicativos"); PillButton { text: qsTr("Abrir a PStore"); onClicked: App.launch("pstore") } }
    }

    Picker { id: apps; onPicked: value => Applications.addAutostart(value) }
}
