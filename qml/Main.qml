// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic as C
import QtQuick.Layouts
import PConfig
import Perspicio.UI

GlassWindow {
    id: win

    property string page: titles[App.startPage] ? App.startPage : "system"
    property string searchText
    readonly property bool modalOpen: Modal.count > 0
    readonly property var titles: ({
        system: qsTr("Sistema"), appearance: qsTr("Aparência"), network: qsTr("Rede e internet"), bluetooth: qsTr("Bluetooth"),
        sound: qsTr("Som"), display: qsTr("Tela"), input: qsTr("Mouse e teclado"), power: qsTr("Energia"), apps: qsTr("Aplicativos"),
        privacy: qsTr("Privacidade"), users: qsTr("Usuários"), region: qsTr("Idioma e região"), updates: qsTr("Atualizações"), about: qsTr("Sobre")
    })
    readonly property var keys: Object.keys(titles)
    readonly property var files: ({
        system: "SystemPage", appearance: "AppearancePage", network: "NetworkPage", bluetooth: "BluetoothPage", sound: "SoundPage",
        display: "DisplayPage", input: "InputPage", power: "PowerPage", apps: "AppsPage", privacy: "PrivacyPage", users: "UsersPage",
        region: "RegionPage", updates: "UpdatesPage", about: "AboutPage"
    })

    visible: true
    width: 1000
    height: 680
    minimumWidth: 740
    minimumHeight: 480
    title: App.displayName

    Binding { target: Theme; property: "reduceTransparency"; value: !App.blur }

    function go(key, anchor) {
        if (modalOpen || !titles[key]) return
        search.clear()
        searchText = ""
        page = key
        if (anchor) reveal.open(anchor)
    }

    Connections {
        target: App
        function onNotified(message) { toast.show(message) }
        function onPageRequested(page) { win.go(page) }
    }
    // Espera a página montar (e os primeiros dados chegarem) para rolar até a opção
    Timer {
        id: reveal
        property string anchor
        function open(key) { anchor = key; restart() }
        interval: 250
        onTriggered: content.item?.reveal(anchor)
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        enabled: !win.modalOpen

        Sidebar {
            id: sidebar
            title: App.displayName
            cornerRadius: win.innerCornerRadius
            Layout.preferredWidth: Theme.sidebarWidth
            Layout.fillHeight: true
            // A lista rola em janelas baixas. Os 4 px de folga evitam cortar o contorno de foco.
            Item {
                width: parent.width
                height: sidebar.height - Theme.toolbarHeight - 14
                Flickable {
                    id: sections
                    anchors.fill: parent
                    anchors.margins: -4
                    contentHeight: items.implicitHeight + 8
                    clip: true
                    boundsBehavior: Flickable.StopAtBounds
                    C.ScrollBar.vertical: C.ScrollBar { policy: sections.contentHeight > sections.height ? C.ScrollBar.AsNeeded : C.ScrollBar.AlwaysOff }
                    Column {
                        id: items
                        x: 4
                        y: 4
                        width: sections.width - 8
                        spacing: 2
                        Repeater {
                            model: win.keys
                            SidebarItem {
                                id: item
                                required property string modelData
                                text: win.titles[modelData]
                                iconSource: "image://glyph/" + modelData + "/" + Theme.text.toString().slice(-6)
                                current: win.page === modelData && win.searchText === ""
                                onClicked: win.go(modelData)
                                onActiveFocusChanged: if (activeFocus) sections.contentY = Math.max(Math.min(sections.contentY, y), y + height + 8 - sections.height)
                            }
                        }
                    }
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            TitleBar {
                id: bar
                leftMargin: 18
                Text {
                    Layout.fillWidth: true
                    text: win.searchText !== "" ? qsTr("Pesquisa") : win.titles[win.page]
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Accessible.role: Accessible.Heading
                }
                SearchField {
                    id: search
                    placeholderText: qsTr("Pesquisar configurações")
                    Layout.preferredWidth: Math.min(260, bar.width * 0.4)
                    onTextEdited: win.searchText = text.trim()
                    onAccepted: if (results.item?.found.length > 0) win.go(results.item.found[0].page, results.item.found[0].key)
                    Keys.onEscapePressed: { clear(); win.searchText = "" }
                    Keys.onDownPressed: results.item?.focusFirst()
                }
                IconButton {
                    id: menuButton
                    icon: "more"
                    accessibleName: qsTr("Menu")
                    onClicked: {
                        menu.active = true
                        menu.item.popup(menuButton, menuButton.width - Theme.menuWidth, menuButton.height + 4)
                    }
                }
            }

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                // Só a seção aberta existe: as outras não ocupam memória nem recebem avisos
                Loader {
                    id: content
                    anchors.fill: parent
                    visible: win.searchText === ""
                    source: Qt.resolvedUrl("pages/" + win.files[win.page] + ".qml")
                }
                Loader {
                    id: results
                    anchors.fill: parent
                    active: win.searchText !== ""
                    sourceComponent: SearchResults {
                        query: win.searchText
                        titles: win.titles
                        onChosen: (page, key) => win.go(page, key)
                    }
                }
            }
        }
    }

    Loader {
        id: menu
        active: false
        sourceComponent: GlassMenu {
            GlassMenuItem { text: qsTr("Procurar atualizações"); onTriggered: { win.go("updates"); Updates.check(true) } }
            GlassMenuItem { text: (App.blur ? "✓   " : "      ") + qsTr("Desfoque desta janela"); onTriggered: App.blur = !App.blur }
            GlassMenuSeparator {}
            GlassMenuItem { text: qsTr("Configurações do KDE"); visible: App.hasProgram("systemsettings"); onTriggered: App.openSystemSettings() }
            GlassMenuItem { text: qsTr("Sobre o PConfig"); onTriggered: { about.active = true; about.item.open() } }
            GlassMenuSeparator {}
            GlassMenuItem { text: qsTr("Sair"); onTriggered: win.close() }
        }
    }
    Loader {
        id: about
        active: false
        sourceComponent: AboutDialog {
            onAboutToShow: Modal.count++
            onClosed: Modal.count--
            appName: "PConfig"
            version: App.version
            iconSource: "qrc:/pconfig/icons/pconfig.svg"
            description: qsTr("Perspicio Configuration\nConfigurações, manutenção e atualizações do Perspicio OS")
            details: qsTr("Software livre · Licença MIT\nSem telemetria e sem serviços em segundo plano.")
        }
    }

    // O serviço do sistema termina a instalação sozinho, mas a pessoa precisa saber que ela continua
    property bool leaving: false
    onClosing: close => {
        if (win.page === "updates" && content.item?.installing && !leaving) {
            close.accepted = false
            leave.active = true
            leave.item.ask(qsTr("A atualização está em andamento"),
                           qsTr("Se você fechar agora, o sistema continua instalando em segundo plano. Não desligue o computador até terminar."),
                           qsTr("Fechar mesmo assim"), () => { win.leaving = true; win.close() }, false)
        }
    }
    Loader { id: leave; active: false; sourceComponent: Confirm { cancelText: qsTr("Voltar") } }

    component Cmd: Shortcut { enabled: !win.modalOpen; context: Qt.WindowShortcut }
    Cmd { sequence: "Ctrl+F"; onActivated: { search.forceActiveFocus(); search.selectAll() } }
    Cmd { sequence: "Ctrl+Q"; onActivated: win.close() }
    Cmd { sequence: "Ctrl+PgDown"; onActivated: win.go(win.keys[(win.keys.indexOf(win.page) + 1) % win.keys.length]) }
    Cmd { sequence: "Ctrl+PgUp"; onActivated: win.go(win.keys[(win.keys.indexOf(win.page) + win.keys.length - 1) % win.keys.length]) }

    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 30
        maxWidth: parent.width - 80
        z: 100
    }
}
