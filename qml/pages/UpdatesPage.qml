// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import PConfig
import Perspicio.UI

Page {
    id: page

    readonly property bool installing: Updates.activity === "install" && !Updates.waiting
    readonly property bool busy: Updates.activity !== ""
    readonly property int count: Updates.items.length
    readonly property int security: Updates.items.filter(i => i.security).length

    Component.onCompleted: Updates.open()
    Component.onDestruction: Updates.close()

    Card {
        visible: Updates.rebootNeeded && !page.installing
        Setting {
            strong: true
            text: qsTr("Reinicie o computador para concluir")
            description: Updates.rebootReason
            PillButton { text: qsTr("Reiniciar…"); primary: true; enabled: !page.busy; onClicked: restart.open() }
        }
    }
    Card {
        Setting {
            anchor: "check"
            strong: true
            text: Updates.waiting ? qsTr("Esperando a vez…") : page.installing ? qsTr("Atualizando o sistema…") : Updates.activity === "refresh" ? qsTr("Procurando atualizações…")
                : Updates.activity === "plan" ? qsTr("Calculando o que muda…") : Updates.activity === "list" || !Updates.loaded ? qsTr("Lendo os pacotes…")
                : Updates.error !== "" ? qsTr("Não foi possível verificar tudo")
                : page.count === 0 ? qsTr("O sistema está atualizado") : page.count === 1 ? qsTr("1 atualização disponível") : qsTr("%1 atualizações disponíveis").arg(page.count)
            description: page.busy ? Updates.status : Updates.error !== "" ? Updates.error
                : [page.count > 0 && Updates.totalSize > 0 ? qsTr("%1 para baixar").arg(App.bytes(Updates.totalSize)) : "",
                   isNaN(Updates.lastCheck.getTime()) ? qsTr("Os repositórios nunca foram consultados") : qsTr("Última verificação: %1").arg(Updates.lastCheck.toLocaleString(Qt.locale(), Qt.locale().dateTimeFormat(Locale.ShortFormat)))].filter(s => s !== "").join(" · ")
            PillButton { visible: !page.busy; text: qsTr("Procurar"); primary: page.count === 0; onClicked: Updates.check(true) }
            PillButton { visible: !page.busy && page.security > 0 && page.security < page.count; text: qsTr("Só segurança"); onClicked: Updates.prepare(true) }
            PillButton { visible: !page.busy && page.count > 0; text: qsTr("Atualizar tudo"); primary: true; onClicked: Updates.prepare(false) }
            PillButton { visible: Updates.cancelable; text: qsTr("Cancelar"); onClicked: Updates.cancel() }
        }
        Item {
            visible: page.busy
            width: parent.width
            height: 22
            GlassProgressBar { width: parent.width; value: Updates.percent < 0 ? -1 : Updates.percent / 100; running: page.busy }
        }
        Note { visible: page.installing; text: qsTr("Não desligue o computador durante a instalação.") }
        Note { visible: Updates.held > 0 && !page.busy; text: Updates.held === 1 ? qsTr("1 pacote está retido pelo sistema e não será atualizado agora.") : qsTr("%1 pacotes estão retidos pelo sistema e não serão atualizados agora.").arg(Updates.held) }
        Note { visible: Updates.heldSecurity > 0 && !page.busy; color: Theme.danger; text: qsTr("Entre os retidos há correção de segurança. Ela só será instalada quando a retenção for desfeita (apt-mark showhold mostra os pacotes).") }
    }

    component Group: Card {
        id: group
        property string kind
        readonly property var list: Updates.items.filter(i => i.group === kind)
        property bool expanded: list.length <= 6
        visible: list.length > 0 && !page.installing
        note: qsTr("%1 · %2").arg(list.length).arg(App.bytes(list.reduce((sum, i) => sum + i.size, 0)))
        Repeater {
            model: group.expanded && group.visible ? group.list : []
            Item {
                id: row
                required property var modelData
                width: parent.width
                height: 46
                Separator { visible: row.y > 0; width: parent.width }
                Column {
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.left: parent.left
                    anchors.right: size.left
                    anchors.rightMargin: 12
                    spacing: 1
                    Label { width: parent.width; text: row.modelData.name }
                    Label { width: parent.width; dim: true; font.pixelSize: Theme.fontCaption; text: (row.modelData.from ? row.modelData.from + "  →  " : "") + row.modelData.to + (row.modelData.security && group.kind === "kernel" ? "  ·  " + qsTr("correção de segurança") : "") }
                }
                Label { id: size; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; dim: true; text: row.modelData.size > 0 ? App.bytes(row.modelData.size) : "" }
            }
        }
        Setting { visible: group.list.length > 6; text: qsTr("Lista de pacotes"); PillButton { text: group.expanded ? qsTr("Ocultar pacotes") : qsTr("Ver pacotes"); onClicked: group.expanded = !group.expanded } }
    }
    Group { kind: "security"; title: qsTr("Segurança") }
    Group { kind: "kernel"; title: qsTr("Kernel") }
    Group { kind: "driver"; title: qsTr("Drivers e firmware") }
    Group { kind: "system"; title: qsTr("Sistema") }
    Group { kind: "app"; title: qsTr("Aplicativos") }

    Card {
        title: qsTr("Verificação automática")
        Choice {
            anchor: "auto"
            text: qsTr("Procurar atualizações")
            description: Updates.autoCheck > 0 && !Updates.timerActive ? qsTr("O agendamento do APT (apt-daily.timer) está desligado, então a verificação não acontece.")
                       : Updates.autoInstall ? qsTr("As correções de segurança instaladas sozinhas dependem desta verificação.")
                       : qsTr("Feita pelo próprio APT, em segundo plano. Só procura, não instala. Vale para todo o computador.")
            available: Updates.autoCheck >= 0
            options: [{ value: 1, text: qsTr("Todo dia") }, { value: 7, text: qsTr("Toda semana") }, { value: 0, text: qsTr("Nunca") }]
            placeholder: Updates.autoCheck < 0 ? "…" : qsTr("A cada %1 dias").arg(Updates.autoCheck)
            value: Updates.autoCheck
            onActivated: value => Updates.setAutoCheck(value)
        }
    }
    Card {
        id: history
        property bool expanded: false
        title: qsTr("Histórico")
        Setting {
            anchor: "history"
            text: history.expanded && Updates.history.length === 0 ? qsTr("Nenhum registro encontrado") : qsTr("O que foi instalado, atualizado e removido pelo APT")
            PillButton { text: history.expanded ? qsTr("Ocultar") : qsTr("Mostrar"); onClicked: { if (!history.expanded) Updates.loadHistory(); history.expanded = !history.expanded } }
        }
        Repeater {
            model: history.expanded ? Updates.history : []
            Setting {
                id: past
                required property var modelData
                function part(n, one, many) { return n === 0 ? "" : n === 1 ? one : many.arg(n) }
                text: [part(modelData.upgraded.length, qsTr("1 atualizado"), qsTr("%1 atualizados")), part(modelData.installed.length, qsTr("1 instalado"), qsTr("%1 instalados")),
                       part(modelData.removed.length, qsTr("1 removido"), qsTr("%1 removidos"))].filter(s => s !== "").join(", ")
                description: [modelData.when.toLocaleString(Qt.locale(), Qt.locale().dateTimeFormat(Locale.ShortFormat)), modelData.source, modelData.error !== "" ? qsTr("com erro") : ""].filter(s => s !== "").join(" · ")
                PillButton { text: qsTr("Detalhes"); onClicked: { details.entry = past.modelData; details.title = past.text; details.message = past.description; details.open() } }
            }
        }
    }
    Card {
        Setting {
            id: storeRow
            readonly property bool store: App.hasProgram("pstore")
            text: Updates.storeApps === 0 ? qsTr("Aplicativos") : Updates.storeApps === 1 ? qsTr("1 aplicativo tem atualização na PStore") : qsTr("%1 aplicativos têm atualização na PStore").arg(Updates.storeApps)
            description: store ? qsTr("A PStore atualiza os aplicativos. As correções de segurança deles também aparecem aqui.")
                               : qsTr("A PStore não está instalada: as atualizações dos aplicativos DEB aparecem aqui.")
            PillButton { visible: storeRow.store; text: qsTr("Abrir a PStore"); onClicked: App.launch("pstore") }
        }
    }

    Connections {
        target: Updates
        function onPlanReady(p) { plan.data_ = p; plan.open() }
        function onFailed(title, message, text) { problem.title = title; problem.message = message; problem.technical = text; problem.open() }
        function onInstalled(count) { done.resultText = count === 1 ? qsTr("1 pacote foi atualizado.") : qsTr("%1 pacotes foram atualizados.").arg(count); done.open() }
    }
    Sheet {
        id: plan
        property var data_: ({})
        readonly property var added: data_.added ?? []
        readonly property var removed: data_.removed ?? []
        title: data_.count === 1 ? qsTr("Instalar 1 atualização?") : qsTr("Instalar %1 atualizações?").arg(data_.count ?? 0)
        message: [data_.size > 0 ? qsTr("Até %1 para baixar.").arg(App.bytes(data_.size)) : "", data_.restart ? qsTr("Inclui componentes do sistema: será preciso reiniciar depois.") : "",
                  qsTr("O sistema pede a senha de administrador, se necessário.")].filter(s => s !== "").join(" ")
        confirmText: removed.length > 0 ? qsTr("Remover e atualizar") : qsTr("Atualizar")
        danger: removed.length > 0
        onConfirmed: { close(); Updates.install() }
        onDismissed: Updates.discardPlan()
        PackageList { visible: plan.removed.length > 0; title: qsTr("Serão removidos (%1)").arg(plan.removed.length); names: plan.removed; alert: true }
        PackageList { visible: plan.added.length > 0; title: qsTr("Serão instalados também (%1)").arg(plan.added.length); names: plan.added }
    }
    Sheet {
        id: details
        property var entry: ({ upgraded: [], installed: [], removed: [], error: "" })
        width: 520
        confirmText: ""
        cancelText: qsTr("Fechar")
        PackageList { visible: details.entry.error !== ""; title: qsTr("Erro"); names: [details.entry.error]; alert: true }
        PackageList { visible: details.entry.upgraded.length > 0; title: qsTr("Atualizados"); names: details.entry.upgraded; lines: true }
        PackageList { visible: details.entry.installed.length > 0; title: qsTr("Instalados"); names: details.entry.installed; lines: true }
        PackageList { visible: details.entry.removed.length > 0; title: qsTr("Removidos"); names: details.entry.removed; lines: true }
    }
    Sheet {
        id: problem
        property string technical
        confirmText: ""
        cancelText: qsTr("Fechar")
        PackageList { visible: problem.technical !== ""; title: qsTr("Mensagem do sistema"); names: [problem.technical] }
    }
    Sheet {
        id: done
        width: 500
        property string resultText
        title: qsTr("Atualização concluída")
        message: resultText + (Updates.rebootNeeded ? "\n\n" + Updates.rebootReason + " " + qsTr("Salve seu trabalho antes de reiniciar.") : "")
        confirmText: Updates.rebootNeeded ? qsTr("Reiniciar agora") : ""
        cancelText: Updates.rebootNeeded ? qsTr("Reiniciar mais tarde") : qsTr("Fechar")
        confirmEnabled: !page.busy && Updates.rebootNeeded
        onConfirmed: { close(); Updates.restartNow() }
    }
    Sheet {
        id: restart
        width: 500
        title: qsTr("Reiniciar o computador?")
        message: Updates.rebootReason + " " + qsTr("Salve seu trabalho antes de reiniciar.")
        confirmText: qsTr("Reiniciar agora")
        cancelText: qsTr("Reiniciar mais tarde")
        confirmEnabled: !page.busy && Updates.rebootNeeded
        onConfirmed: { close(); Updates.restartNow() }
    }
}
