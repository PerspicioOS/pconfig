// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    readonly property var ac: Power.ac
    readonly property var onBattery: Power.battery
    readonly property var general: Power.general
    readonly property var sources: Power.hasBattery ? ["AC", "Battery"] : ["AC"]
    readonly property int cellWidth: width > 640 ? 164 : 140
    // O KDE pode ter mudado o mesmo arquivo enquanto o PConfig estava em segundo plano
    Component.onCompleted: Power.reload()
    Connections {
        target: Qt.application
        function onStateChanged() { if (Qt.application.state === Qt.ApplicationActive) Power.reload() }
    }

    function duration(s) {
        if (s < 60) return qsTr("%1 s").arg(s)
        if (s % 60 !== 0) return qsTr("%1 min %2 s").arg(Math.floor(s / 60)).arg(s % 60)
        if (s % 3600 === 0) return s === 3600 ? qsTr("1 hora") : qsTr("%1 horas").arg(s / 3600)
        return s === 60 ? qsTr("1 minuto") : qsTr("%1 minutos").arg(s / 60)
    }
    // Um valor fora da lista (escolhido em outro programa) também aparece
    function complete(current, list) { return list.concat(list.includes(current) ? [] : [current]) }
    function times(current, steps) {
        return complete(current, steps).sort((a, b) => (a || 1e9) - (b || 1e9)).map(s => ({ value: s, text: s === 0 ? qsTr("Nunca") : duration(s) }))
    }
    function percents(current, steps) { return complete(current, steps).sort((a, b) => a - b).map(p => ({ value: p, text: p + "%" })) }
    function actions(list) {
        const names = [[Power.Ask, qsTr("Perguntar")], [Power.Sleep, qsTr("Suspender")], [Power.Hibernate, qsTr("Hibernar")], [Power.Shutdown, qsTr("Desligar")],
                       [Power.Lock, qsTr("Bloquear a tela")], [Power.ScreenOff, qsTr("Desligar a tela")], [Power.Nothing, qsTr("Não fazer nada")]]
        return names.filter(n => list.includes(n[0]) && (n[0] !== Power.Sleep || Power.canSuspend) && (n[0] !== Power.Hibernate || Power.canHibernate))
                    .map(n => ({ value: n[0], text: n[1] }))
    }
    function mode(p) { return p === "power-saver" ? qsTr("Economia") : p === "balanced" ? qsTr("Equilibrado") : p === "performance" ? qsTr("Desempenho") : p }
    function modeTile(p) {
        return { value: p, text: mode(p), glyph: p === "power-saver" ? "leaf" : p === "performance" ? "bolt" : "gauge",
                 description: p === "power-saver" ? qsTr("Gasta menos, mais lento") : p === "balanced" ? qsTr("Para o dia a dia") : p === "performance" ? qsTr("Mais rápido, mais calor") : "" }
    }

    // Uma opção com um controle para cada fonte de energia: na tomada e na bateria
    component Pair: Setting {
        id: pair
        property string key
        property bool toggle: false
        property var choices: value => []
        property var available: values => true
        signal chosen(string source, var value)
        Repeater {
            model: page.sources
            delegate: Item {
                id: cell
                required property string modelData
                readonly property var values: modelData === "AC" ? page.ac : page.onBattery
                readonly property string label: Power.hasBattery ? pair.text + ", " + (modelData === "AC" ? qsTr("na tomada") : qsTr("na bateria")) : pair.text
                width: page.cellWidth
                height: Theme.buttonHeight
                enabled: pair.available(values)
                Selector {
                    visible: !pair.toggle
                    width: parent.width
                    label: cell.label
                    options: pair.toggle ? [] : pair.choices(cell.values[pair.key])
                    placeholder: qsTr("Outra ação")
                    value: cell.values[pair.key]
                    onActivated: value => pair.chosen(cell.modelData, value)
                }
                Switch {
                    visible: pair.toggle
                    anchors.centerIn: parent
                    accessibleName: cell.label
                    checked: pair.toggle && cell.values[pair.key]
                    onToggled: on => pair.chosen(cell.modelData, on)
                }
            }
        }
    }
    component Columns: Item {
        visible: Power.hasBattery
        width: parent.width
        height: visible ? 26 : 0
        Row {
            anchors.right: parent.right
            spacing: 8
            Repeater {
                model: [qsTr("Na tomada"), qsTr("Na bateria")]
                delegate: Label { required property string modelData; width: page.cellWidth; text: modelData; dim: true; horizontalAlignment: Text.AlignHCenter }
            }
        }
    }

    Card {
        visible: Power.hasBattery
        title: qsTr("Bateria")
        note: Power.percentage + "%"
        Item {
            width: parent.width
            height: 20
            Rectangle {
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width
                height: 8
                radius: 4
                color: Theme.hover
                Rectangle { width: Math.max(8, parent.width * Power.percentage / 100); height: 8; radius: 4; color: Power.percentage <= 15 ? Theme.danger : Theme.accent }
            }
        }
        Info { anchor: "battery"; label: qsTr("Estado"); value: Power.batteryStatus }
        Info { visible: Power.health >= 0; label: qsTr("Saúde"); value: qsTr("%1% da capacidade original").arg(Power.health) }
        Toggle {
            anchor: "limit"
            visible: Power.chargeLimit.supported === true
            text: qsTr("Limitar a carga")
            description: Power.chargeLimit.start > 0 && Power.chargeLimit.end > 0
                         ? qsTr("Para em %1% e só volta a carregar abaixo de %2%. Conserva a bateria de quem usa muito na tomada.").arg(Power.chargeLimit.end).arg(Power.chargeLimit.start)
                         : qsTr("Para antes de 100%. Conserva a bateria de quem usa muito na tomada.")
            checked: Power.chargeLimit.enabled === true
            onToggled: on => Power.setChargeLimit(on)
        }
    }
    Card {
        title: qsTr("Modo de energia")
        Tiles {
            anchor: "profile"
            visible: Power.profiles.length > 0
            label: qsTr("Modo de energia")
            options: Power.profiles.map(p => page.modeTile(p))
            value: Power.profile
            onActivated: value => Power.setProfile(value)
        }
        Columns { visible: Power.profiles.length > 0 && Power.hasBattery }
        Pair {
            visible: Power.profiles.length > 0 && Power.hasBattery
            text: qsTr("Trocar sozinho")
            description: qsTr("Ao ligar ou tirar da tomada")
            key: "profile"
            choices: value => [{ value: "", text: qsTr("Não trocar") }].concat(Power.profiles.map(p => ({ value: p, text: page.mode(p) })))
            onChosen: (source, value) => Power.setSourceProfile(source, value)
        }
        Note { visible: Power.profiles.length === 0; text: qsTr("Este computador não oferece modos de energia (power-profiles-daemon).") }
    }
    Card {
        title: qsTr("Tela sem uso")
        Columns {}
        Pair {
            anchor: "dim"
            text: qsTr("Escurecer")
            description: [page.ac].concat(Power.hasBattery ? [page.onBattery] : []).some(v => v.dim > 0 && v.screenOff > 0 && v.dim >= v.screenOff) ? qsTr("Onde a tela desliga antes, ela não escurece.") : ""
            key: "dim"
            choices: value => page.times(value, [30, 60, 120, 300, 600, 900, 1800, 0])
            onChosen: (source, value) => Power.setDim(source, value)
        }
        Pair {
            anchor: "sleep"
            text: qsTr("Desligar a tela")
            key: "screenOff"
            choices: value => page.times(value, [60, 120, 300, 600, 900, 1800, 3600, 0])
            onChosen: (source, value) => Power.setScreenOff(source, value)
        }
        Pair {
            text: qsTr("Desligar se estiver bloqueada")
            key: "locked"
            available: values => values.screenOff > 0
            choices: value => page.complete(value, [0, 10, 30, 60, 120, 300]).sort((a, b) => a - b).map(s => ({ value: s, text: s === 0 ? qsTr("Na hora") : page.duration(s) }))
            onChosen: (source, value) => Power.setLocked(source, value)
        }
        Pair {
            text: qsTr("Bloquear antes de desligar")
            description: qsTr("Pede a senha ao voltar")
            key: "lockFirst"
            toggle: true
            available: values => values.screenOff > 0
            onChosen: (source, value) => Power.setLockFirst(source, value)
        }
    }
    Card {
        title: qsTr("Suspensão e botões")
        Columns {}
        Pair {
            anchor: "suspend"
            visible: Power.canSuspend
            text: qsTr("Suspender sem uso")
            key: "suspend"
            choices: value => page.times(value, [300, 600, 900, 1800, 3600, 7200, 0])
            onChosen: (source, value) => Power.setSuspend(source, value)
        }
        Pair {
            visible: Power.canSuspend && Power.sleepModes.length > 1
            text: qsTr("Jeito de suspender")
            description: qsTr("Guardar em disco protege o trabalho se a bateria acabar.")
            key: "sleepMode"
            choices: value => [{ value: 1, text: qsTr("Só na memória") }, { value: 2, text: qsTr("Também em disco") }, { value: 3, text: qsTr("Hibernar depois") }].filter(o => Power.sleepModes.includes(o.value))
            onChosen: (source, value) => Power.setSleepMode(source, value)
        }
        Pair {
            anchor: "lid"
            visible: Power.hasLid
            text: qsTr("Ao fechar a tampa")
            key: "lid"
            choices: value => page.actions([Power.Sleep, Power.Hibernate, Power.Shutdown, Power.Lock, Power.ScreenOff, Power.Nothing])
            onChosen: (source, value) => Power.setLid(source, value)
        }
        Pair {
            visible: Power.hasLid
            text: qsTr("Ignorar a tampa com outra tela")
            description: qsTr("Para usar o notebook fechado")
            key: "lidIgnored"
            toggle: true
            onChosen: (source, value) => Power.setLidIgnored(source, value)
        }
        Pair {
            anchor: "button"
            text: qsTr("Botão de ligar")
            key: "button"
            choices: value => page.actions([Power.Ask, Power.Sleep, Power.Hibernate, Power.Shutdown, Power.Lock, Power.ScreenOff, Power.Nothing])
            onChosen: (source, value) => Power.setButton(source, value)
        }
        Toggle {
            text: qsTr("Pausar músicas e vídeos ao suspender")
            checked: page.general.pauseMedia
            onToggled: on => Power.setPauseMedia(on)
        }
    }
    Card {
        visible: Power.hasBattery || Power.peripherals.length > 0
        title: qsTr("Bateria fraca")
        Choice {
            anchor: "low"
            visible: Power.hasBattery
            text: qsTr("Avisar em")
            description: qsTr("Abaixo disso, a tela e a suspensão usam tempos mais curtos.")
            options: page.percents(page.general.low, [10, 15, 20, 25, 30]).filter(o => o.value > page.general.critical)
            value: page.general.low
            onActivated: value => Power.setLow(value)
        }
        Choice {
            visible: Power.hasBattery
            text: qsTr("Nível crítico")
            options: page.percents(page.general.critical, [2, 3, 5, 7, 10]).filter(o => o.value < page.general.low)
            value: page.general.critical
            onActivated: value => Power.setCritical(value)
        }
        Choice {
            visible: Power.hasBattery
            text: qsTr("Ao chegar ao nível crítico")
            options: page.actions([Power.Sleep, Power.Hibernate, Power.Shutdown, Power.Nothing])
            placeholder: qsTr("Outra ação")
            value: page.general.criticalAction
            onActivated: value => Power.setCriticalAction(value)
        }
        Choice {
            visible: Power.peripherals.length > 0
            text: qsTr("Avisar sobre outros aparelhos em")
            options: page.percents(page.general.peripheralLow, [5, 10, 15, 20, 30])
            value: page.general.peripheralLow
            onActivated: value => Power.setPeripheralLow(value)
        }
    }
    Card {
        visible: Power.peripherals.length > 0
        title: qsTr("Outros aparelhos")
        Repeater {
            model: Power.peripherals
            delegate: Info { required property var modelData; label: modelData.name; value: modelData.percentage + "%" }
        }
    }
    Card {
        Setting {
            anchor: "reset"
            text: qsTr("Voltar ao padrão")
            description: Power.customized ? qsTr("Apaga as escolhas de energia desta página.") : qsTr("Tudo já está no padrão do sistema.")
            PillButton {
                text: qsTr("Voltar ao padrão")
                enabled: Power.customized
                opacity: enabled ? 1 : Theme.opacityDisabled
                onClicked: confirm.ask(qsTr("Voltar ao padrão?"), qsTr("Os tempos, as ações da tampa e do botão e os avisos de bateria voltam ao padrão do sistema. O limite de carga e o modo de energia em uso não mudam."),
                                       qsTr("Voltar ao padrão"), () => Power.restoreDefaults())
            }
        }
        KdeLink { module: "kcm_powerdevilprofilesconfig"; text: qsTr("Opções raras de energia"); description: qsTr("Brilho por fonte, tempos com bateria fraca e comandos.") }
    }
    Confirm { id: confirm }
}
