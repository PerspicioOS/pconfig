// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
// Pergunta simples: ask(título, texto, botão, ação)
Sheet {
    id: dlg
    property var action
    function ask(titleText, text, button, run, dangerous = true) {
        title = titleText
        message = text
        confirmText = button
        danger = dangerous
        action = run
        open()
    }
    onConfirmed: { close(); action() }
}
