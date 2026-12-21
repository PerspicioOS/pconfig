// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Card {
        title: qsTr("Este computador")
        note: System.distribution
        Repeater {
            model: System.hardware
            Info {
                required property var modelData
                required property int index
                anchor: index === 0 ? "info" : ""
                label: modelData.label
                value: modelData.value
            }
        }
        Setting {
            visible: App.hasProgram("pulse")
            text: qsTr("Uso do processador, da memória e do disco")
            PillButton { text: qsTr("Abrir o Pulse"); onClicked: App.launch("pulse") }
        }
    }
    Card {
        title: qsTr("Data e hora")
        note: clock.text
        Item {
            id: clock
            property string text
            function tick() { text = new Date().toLocaleString(Qt.locale(), Qt.locale().dateTimeFormat(Locale.ShortFormat)); timer.interval = 60000 - Date.now() % 60000 + 50 }
            Component.onCompleted: tick()
            Timer { id: timer; running: true; repeat: true; onTriggered: clock.tick() }
            Connections { target: System; function onTimeChanged() { clock.tick() } }
        }
        Toggle {
            anchor: "ntp"
            text: qsTr("Acertar automaticamente")
            description: !System.timeAvailable ? qsTr("O serviço de data e hora não está disponível.")
                       : !System.canNtp ? qsTr("O serviço de sincronização (systemd-timesyncd) não está instalado.")
                       : System.ntp ? (System.synchronized ? qsTr("Sincronizado pela internet.") : qsTr("Ligado, ainda sem sincronizar.")) : ""
            available: System.timeAvailable && System.canNtp
            checked: System.ntp
            onToggled: on => System.setNtp(on)
        }
        Setting {
            anchor: "clock"
            visible: System.timeAvailable && !System.ntp
            text: qsTr("Data e hora")
            PillButton { text: qsTr("Ajustar…"); onClicked: setClock.open() }
        }
        Setting {
            anchor: "timezone"
            text: qsTr("Fuso horário")
            PillButton {
                enabled: System.timeAvailable
                text: System.timezoneText(System.timezone) + "   ▾"
                onClicked: zones.show(qsTr("Fuso horário"), System.timezones(), System.timezone)
            }
        }
    }

    Picker { id: zones; onPicked: value => System.setTimezone(value) }
    Sheet {
        id: setClock
        title: qsTr("Ajustar data e hora")
        confirmText: qsTr("Salvar")
        onAboutToShow: { date.text = System.currentDate(); time.text = System.currentTime() }
        onOpened: date.focusInput()
        onConfirmed: if (System.setDateTime(date.text, time.text)) close(); else error = qsTr("Use uma data como 25/12/2026 e uma hora como 14:30.")
        Field { id: date; label: qsTr("Data (dia/mês/ano)"); onAccepted: setClock.accept() }
        Field { id: time; label: qsTr("Hora (24 horas)"); onAccepted: setClock.accept() }
    }
}
