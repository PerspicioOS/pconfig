// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Component.onCompleted: Appearance.reload()

    Card {
        title: qsTr("Cores")
        Setting {
            anchor: "theme"
            text: qsTr("Tema")
            Selector {
                label: qsTr("Tema")
                enabled: !Appearance.busy
                options: [{ value: false, text: qsTr("Claro") }, { value: true, text: qsTr("Escuro") }]
                value: Appearance.dark
                onActivated: value => Appearance.setDark(value)
            }
        }
        Setting {
            anchor: "scheme"
            text: qsTr("Esquema de cores")
            PillButton {
                text: (Appearance.schemes.find(s => s.value === Appearance.scheme)?.text ?? Appearance.scheme) + "   ▾"
                enabled: !Appearance.busy
                onClicked: schemes.show(qsTr("Esquema de cores"), Appearance.schemes, Appearance.scheme)
            }
        }
        Setting {
            anchor: "accent"
            text: qsTr("Cor de destaque")
            description: Appearance.accentFromWallpaper ? qsTr("Hoje acompanha o papel de parede.") : ""
            Row {
                spacing: 8
                Repeater {
                    // Vazio: a cor do próprio esquema. As demais são as sugestões do Plasma.
                    model: ["", "#3daee9", "#e93a9a", "#e93d58", "#e9643a", "#e8cb2d", "#3dd425", "#00d3b8", "#b875dc", "#926ee4", "#686b6f"]
                    Rectangle {
                        id: swatch
                        required property string modelData
                        readonly property bool chosen: !Appearance.accentFromWallpaper && Appearance.accent.toLowerCase() === modelData
                        width: 24; height: 24; radius: 12
                        color: modelData === "" ? "transparent" : modelData
                        border.width: chosen ? 2 : 1
                        border.color: chosen ? Theme.text : Theme.border
                        activeFocusOnTab: true
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modelData === "" ? qsTr("Cor do esquema") : modelData
                        Accessible.checked: chosen
                        Accessible.onPressAction: Appearance.setAccent(modelData)
                        Keys.onSpacePressed: Appearance.setAccent(modelData)
                        Label { visible: swatch.modelData === ""; anchors.centerIn: parent; text: "A"; dim: true }
                        FocusRing { shown: swatch.activeFocus; radius: 15 }
                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                        TapHandler { onTapped: Appearance.setAccent(swatch.modelData) }
                    }
                }
            }
        }
    }
    Card {
        title: qsTr("Transparência")
        Toggle {
            anchor: "blur"
            text: qsTr("Desfoque atrás das janelas transparentes")
            description: Appearance.blurSupported ? qsTr("Vale para todos os aplicativos e painéis.")
                                                  : qsTr("O KWin não oferece este efeito nesta sessão ou neste computador.")
            available: Appearance.blurSupported
            checked: Appearance.blurSupported && Appearance.blur
            onToggled: on => Appearance.setBlur(on)
        }
        Slide {
            visible: Appearance.blurSupported && Appearance.blur
            text: qsTr("Intensidade do desfoque")
            from: 1; to: 15
            value: Appearance.blurStrength
            onMoved: value => Appearance.setBlurStrength(value)
        }
    }
    Card {
        title: qsTr("Fontes")
        Setting {
            anchor: "font"
            text: qsTr("Fonte do sistema")
            PillButton { text: Appearance.fontFamily + "   ▾"; onClicked: { fonts.fixed = false; fonts.show(qsTr("Fonte do sistema"), Appearance.fontFamilies(false), Appearance.fontFamily) } }
        }
        Choice {
            text: qsTr("Tamanho do texto")
            options: [8, 9, 10, 11, 12, 13, 14, 16].concat([8, 9, 10, 11, 12, 13, 14, 16].includes(Appearance.fontSize) ? [] : [Appearance.fontSize]).sort((a, b) => a - b)
                         .map(n => ({ value: n, text: n === 10 ? qsTr("%1 (padrão)").arg(n) : String(n) }))
            value: Appearance.fontSize
            onActivated: value => Appearance.setFont(Appearance.fontFamily, value)
        }
        Setting {
            text: qsTr("Fonte de largura fixa")
            description: qsTr("Usada no terminal e em editores de código.")
            PillButton { text: Appearance.fixedFamily + "   ▾"; onClicked: { fonts.fixed = true; fonts.show(qsTr("Fonte de largura fixa"), Appearance.fontFamilies(true), Appearance.fixedFamily) } }
        }
    }
    Card {
        title: qsTr("Papel de parede")
        Setting {
            anchor: "wallpaper"
            text: qsTr("Escolha uma imagem")
            description: qsTr("Vale para todas as telas.")
            PillButton { text: qsTr("Usar outra imagem…"); onClicked: App.pickImage(qsTr("Escolher papel de parede"), "wallpaper") }
        }
        Flow {
            id: grid
            width: parent.width
            spacing: 10
            topPadding: 4
            bottomPadding: 10
            readonly property int columns: Math.max(3, Math.floor(width / 170))
            Repeater {
                model: Appearance.wallpapers
                Rectangle {
                    id: tile
                    required property var modelData
                    readonly property bool chosen: Appearance.wallpaper === modelData.path || Appearance.wallpaper.startsWith(modelData.path + "/")
                    width: Math.floor((grid.width - (grid.columns - 1) * grid.spacing) / grid.columns)
                    height: Math.round(width * 0.6)
                    radius: Theme.itemRadius
                    color: Theme.hover
                    border.width: chosen ? 3 : 0
                    border.color: Theme.accent
                    activeFocusOnTab: true
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.name
                    Accessible.checked: chosen
                    Accessible.onPressAction: Appearance.setWallpaper(modelData.path)
                    Keys.onSpacePressed: Appearance.setWallpaper(modelData.path)
                    Image {
                        anchors.fill: parent
                        anchors.margins: tile.chosen ? 5 : 0
                        source: tile.modelData.preview
                        sourceSize: Qt.size(340, 204)
                        fillMode: Image.PreserveAspectCrop
                        asynchronous: true
                        cache: false
                    }
                    FocusRing { shown: tile.activeFocus; radius: tile.radius + 3 }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler { onTapped: Appearance.setWallpaper(tile.modelData.path) }
                }
            }
        }
    }
    Card {
        title: qsTr("Mais opções")
        KdeLink { module: "kcm_lookandfeel"; text: qsTr("Temas globais") }
        KdeLink { module: "kcm_icons"; text: qsTr("Ícones") }
        KdeLink { module: "kcm_cursortheme"; text: qsTr("Cursores") }
        KdeLink { module: "kcm_nightlight"; text: qsTr("Luz noturna") }
    }

    Picker { id: schemes; onPicked: value => Appearance.setScheme(value) }
    Picker {
        id: fonts
        property bool fixed
        onPicked: value => fixed ? Appearance.setFixedFont(value) : Appearance.setFont(value, Appearance.fontSize)
    }
    Connections { target: App; function onImagePicked(purpose, path) { if (purpose === "wallpaper") Appearance.setWallpaper(path) } }
}
