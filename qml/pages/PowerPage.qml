// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    function options(current, steps) {
        const all = steps.concat(steps.includes(current) ? [] : [current]).sort((a, b) => (a || 1e9) - (b || 1e9))
        return all.map(s => ({ value: s, text: s === 0 ? qsTr("Nunca") : s < 60 ? qsTr("%1 s").arg(s) : s % 3600 === 0 ? (s === 3600 ? qsTr("1 hora") : qsTr("%1 horas").arg(s / 3600))
                                               : Math.round(s / 60) === 1 ? qsTr("1 minuto") : qsTr("%1 minutos").arg(Math.round(s / 60)) }))
    }
    function mode(p) { return p === "power-saver" ? qsTr("Economia de energia") : p === "balanced" ? qsTr("Equilibrado") : p === "performance" ? qsTr("Desempenho") : p }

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
    }
    Card {
        title: qsTr("Consumo")
        Choice {
            anchor: "profile"
            visible: Power.profiles.length > 0
            text: qsTr("Modo de energia")
            description: Power.profile === "power-saver" ? qsTr("Gasta menos e pode deixar o computador mais lento.") : Power.profile === "performance" ? qsTr("Mais rápido, com mais calor e consumo.") : ""
            options: Power.profiles.map(p => ({ value: p, text: page.mode(p) }))
            value: Power.profile
            onActivated: value => Power.setProfile(value)
        }
        Note { visible: Power.profiles.length === 0; text: qsTr("Este computador não oferece modos de energia (power-profiles-daemon).") }
    }
    component Source: Card {
        id: source
        property string key
        property var values
        Choice {
            anchor: source.key === "AC" ? "sleep" : ""
            text: qsTr("Desligar a tela depois de")
            options: page.options(source.values.screenOff, [60, 120, 300, 600, 900, 1800, 3600, 0])
            value: source.values.screenOff
            onActivated: value => Power.setScreenOff(source.key, value)
        }
        Choice {
            visible: Power.canSuspend
            text: qsTr("Suspender depois de")
            options: page.options(source.values.suspend, [300, 600, 900, 1800, 3600, 7200, 0])
            value: source.values.suspend
            onActivated: value => Power.setSuspend(source.key, value)
        }
        Choice {
            visible: Power.hasLid
            text: qsTr("Ao fechar a tampa")
            options: [{ value: 1, text: qsTr("Suspender") }, { value: 32, text: qsTr("Bloquear a tela") }, { value: 64, text: qsTr("Desligar a tela") }, { value: 0, text: qsTr("Não fazer nada") }].filter(o => o.value !== 1 || Power.canSuspend)
            placeholder: qsTr("Outra ação")
            value: source.values.lid
            onActivated: value => Power.setLid(source.key, value)
        }
    }
    Source { title: Power.hasBattery ? qsTr("Na tomada") : qsTr("Sem uso"); key: "AC"; values: Power.ac }
    Source { visible: Power.hasBattery; title: qsTr("Na bateria"); key: "Battery"; values: Power.battery }
    Card { visible: advanced.present; KdeLink { id: advanced; module: "kcm_powerdevilprofilesconfig"; text: qsTr("Mais opções de energia"); description: qsTr("Botão de ligar, brilho, bateria fraca e limite de carga.") } }
}
