// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Liga/desliga, com o desenho da proposta "ProposalSwitch" da Perspicio UI Gallery (o mesmo dos outros
// aplicativos). Diferença: não muda sozinho. Pede a mudança em toggled() e mostra o que o sistema
// confirmou, então nunca indica um estado que não foi aplicado.
Item {
    id: sw

    property bool checked: false
    property string accessibleName
    signal toggled(bool on)

    implicitWidth: 36
    implicitHeight: 20
    opacity: enabled ? 1 : Theme.opacityDisabled
    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.name: accessibleName
    Accessible.checkable: true
    Accessible.checked: checked
    Accessible.onToggleAction: toggled(!checked)
    Keys.onSpacePressed: toggled(!checked)

    Rectangle {
        id: track
        anchors.fill: parent
        radius: 10
        color: sw.checked ? Theme.accent : Theme.fieldBg
        border.color: sw.checked ? Theme.accent : Theme.border
        Behavior on color { ColorAnimation { duration: Theme.durationFade } }
        Rectangle {
            width: 16; height: 16; radius: 8
            y: 2
            x: sw.checked ? track.width - width - 2 : 2
            color: "white"
            border.color: Theme.border
            Behavior on x { NumberAnimation { duration: Theme.durationFade; easing.type: Easing.OutCubic } }
        }
    }
    FocusRing { shown: sw.activeFocus; radius: 13 }
    HoverHandler { cursorShape: Qt.PointingHandCursor }
    TapHandler { margin: 8; onTapped: sw.toggled(!sw.checked) }
}
