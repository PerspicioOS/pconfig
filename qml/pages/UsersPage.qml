// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import PConfig
import Perspicio.UI

Page {
    id: page

    Repeater {
        model: Users.list.length
        Card {
            id: card
            required property int index
            readonly property var user: Users.list[index] ?? ({})
            Setting {
                id: head
                anchor: card.index === 0 ? "accounts" : ""
                indent: 56
                text: card.user.realName ?? ""
                strong: true
                description: [card.user.name, card.user.admin ? qsTr("Administrador") : qsTr("Usuário comum"), card.user.me ? qsTr("você") : ""].filter(s => s).join(" · ")
                implicitHeight: 60
                Rectangle {
                    parent: head
                    anchors.verticalCenter: parent.verticalCenter
                    width: 42; height: 42; radius: 21
                    color: Theme.selected
                    Label { anchors.centerIn: parent; text: (card.user.realName ?? "").charAt(0).toUpperCase(); font.weight: Font.DemiBold; font.pixelSize: Theme.fontTitle }
                    Image { anchors.fill: parent; visible: status === Image.Ready; source: (card.user.icon ?? "") === "" ? "" : "image://avatar/" + encodeURIComponent(card.user.icon); sourceSize: Qt.size(84, 84) }
                }
                PillButton { text: qsTr("Foto…"); onClicked: App.pickImage(qsTr("Escolher foto"), card.user.path) }
                PillButton { text: qsTr("Nome…"); onClicked: { rename.path = card.user.path; rename.openWith(qsTr("Nome da pessoa"), card.user.realName, qsTr("Salvar"), true) } }
            }
            Setting {
                anchor: card.index === 0 ? "password" : ""
                text: qsTr("Senha")
                PillButton { text: qsTr("Trocar…"); onClicked: { password.user = card.user; password.open() } }
            }
            Toggle {
                text: qsTr("Administrador")
                description: card.user.lastAdmin ? qsTr("Única conta de administrador: não pode ser rebaixada.") : qsTr("Pode instalar programas e mudar o sistema com a própria senha.")
                available: !card.user.lastAdmin
                checked: card.user.admin === true
                onToggled: on => Users.setAdmin(card.user.path, on)
            }
            Setting {
                visible: !card.user.me && !card.user.lastAdmin
                text: qsTr("Remover esta conta")
                PillButton { text: qsTr("Remover…"); onClicked: { remove.user = card.user; remove.open() } }
            }
        }
    }
    Card {
        title: Users.available ? "" : qsTr("O serviço de contas (AccountsService) não está disponível")
        Setting { visible: Users.available; text: qsTr("Outra pessoa usa este computador?"); PillButton { text: qsTr("Adicionar conta…"); onClicked: create.open() } }
    }

    Connections { target: App; function onImagePicked(purpose, path) { if (purpose.startsWith("/")) Users.setPicture(purpose, path) } }
    TextInputDialog {
        id: rename
        property string path
        onAboutToShow: Modal.count++
        onClosed: Modal.count--
        onSubmitted: value => Users.setRealName(path, value)
    }
    Sheet {
        id: password
        property var user: ({})
        title: qsTr("Trocar a senha de %1").arg(user.realName ?? "")
        message: user.me ? qsTr("Se você usa a carteira de senhas do KDE (KWallet), ela continua com a senha antiga até ser trocada também.") : ""
        confirmText: qsTr("Trocar")
        onOpened: first.focusInput()
        onClosed: { first.text = ""; second.text = "" }
        onConfirmed: { error = Users.setPassword(user.path, first.text, second.text); if (error === "") close() }
        Field { id: first; label: qsTr("Nova senha"); secret: true }
        Field { id: second; label: qsTr("Repita a nova senha"); secret: true; onAccepted: password.accept() }
    }
    Sheet {
        id: create
        property bool typedLogin
        title: qsTr("Adicionar conta")
        confirmText: qsTr("Criar conta")
        onAboutToShow: { person.text = login.text = pass.text = again.text = ""; admin.checked = false; typedLogin = false }
        onOpened: person.focusInput()
        onClosed: pass.text = again.text = ""
        onConfirmed: { error = Users.create(person.text, login.text, pass.text, again.text, admin.checked); if (error === "") close() }
        Field { id: person; label: qsTr("Nome da pessoa"); onEdited: if (!create.typedLogin) login.text = Users.suggestName(text) }
        Field { id: login; label: qsTr("Nome de usuário"); onEdited: create.typedLogin = true }
        Field { id: pass; label: qsTr("Senha"); secret: true }
        Field { id: again; label: qsTr("Repita a senha"); secret: true; onAccepted: create.accept() }
        Toggle { id: admin; line: false; text: qsTr("Administrador"); onToggled: on => checked = on }
    }
    Sheet {
        id: remove
        property var user: ({})
        title: qsTr("Remover a conta de %1?").arg(user.realName ?? "")
        message: files.checked ? qsTr("A pasta pessoal, com todos os documentos e fotos desta pessoa, será apagada para sempre. Não há como desfazer.")
                               : qsTr("A pessoa não poderá mais entrar neste computador. Os arquivos dela continuam em /home/%1.").arg(user.name ?? "")
        confirmText: files.checked ? qsTr("Remover e apagar tudo") : qsTr("Remover")
        danger: true
        onAboutToShow: files.checked = false
        onConfirmed: { close(); Users.remove(user.path, files.checked) }
        Toggle { id: files; line: false; text: qsTr("Apagar também os arquivos dela"); onToggled: on => checked = on }
    }
}
