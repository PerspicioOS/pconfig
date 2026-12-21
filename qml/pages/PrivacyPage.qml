// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Card {
        title: qsTr("Bloqueio de tela")
        Choice {
            anchor: "lock"
            text: qsTr("Bloquear sozinha depois de")
            readonly property int current: Privacy.autoLock ? Privacy.lockMinutes : 0
            readonly property var steps: [1, 2, 5, 10, 15, 30, 60, 0]
            options: steps.concat(steps.includes(current) ? [] : [current]).sort((a, b) => (a || 1e6) - (b || 1e6)).map(m => ({ value: m, text: m === 0 ? qsTr("Nunca") : m === 1 ? qsTr("1 minuto") : m === 60 ? qsTr("1 hora") : qsTr("%1 minutos").arg(m) }))
            value: current
            onActivated: value => Privacy.setAutoLock(value)
        }
        Toggle {
            text: qsTr("Pedir a senha ao voltar da suspensão")
            checked: Privacy.lockOnResume
            onToggled: on => Privacy.setLockOnResume(on)
        }
    }
    Card {
        title: qsTr("Histórico neste computador")
        Toggle {
            anchor: "history"
            text: qsTr("Lembrar arquivos e aplicativos usados")
            description: qsTr("Alimenta as listas de recentes e as sugestões do menu. Nada sai deste computador.")
            checked: Privacy.rememberHistory
            onToggled: on => Privacy.setRememberHistory(on)
        }
        Setting {
            text: qsTr("Apagar o histórico")
            PillButton { text: qsTr("Apagar…"); onClicked: confirm.ask(qsTr("Apagar o histórico de uso?"), qsTr("As listas de arquivos e aplicativos recentes serão esvaziadas. Seus arquivos não são apagados."), qsTr("Apagar"), () => Privacy.clearHistory()) }
        }
    }
    Card {
        title: qsTr("Envio de dados")
        Setting {
            anchor: "feedback"
            text: qsTr("Dados de uso enviados ao KDE")
            description: Privacy.feedback ? qsTr("O Plasma está enviando estatísticas de uso.") : qsTr("Desligado. O PConfig também não envia nada.")
            PillButton { visible: Privacy.feedback; text: qsTr("Desligar"); primary: true; onClicked: Privacy.disableFeedback() }
        }
    }
    Card {
        visible: Privacy.permissionsAvailable
        title: qsTr("Permissões dos aplicativos")
        Repeater {
            model: Privacy.permissions.length
            Setting {
                id: grant
                required property int index
                readonly property var info: Privacy.permissions[index] ?? ({})
                anchor: index === 0 ? "permissions" : ""
                text: info.name ?? ""
                description: qsTr("%1: %2").arg(info.what).arg(info.allowed ? qsTr("permitido") : qsTr("negado"))
                PillButton { text: qsTr("Esquecer"); Accessible.description: qsTr("O aplicativo terá de pedir de novo"); onClicked: Privacy.forgetPermission(grant.info.table, grant.info.id, grant.info.app) }
            }
        }
        Note {
            text: Privacy.permissions.length === 0 ? qsTr("Nenhum aplicativo pediu câmera, microfone, localização ou outra permissão até agora.")
                                                   : qsTr("Depois de esquecer, o aplicativo precisa pedir de novo. Só aplicativos Flatpak ficam de fato limitados; os demais têm acesso de qualquer forma.")
        }
        KdeLink { module: "kcm_app-permissions"; text: qsTr("Permissões dos aplicativos Flatpak") }
    }

    Confirm { id: confirm }
}
