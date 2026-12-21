// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick

// Texto explicativo dentro de um cartão ou página
Label {
    width: parent ? parent.width : implicitWidth
    dim: true
    wrapMode: Text.Wrap
    elide: Text.ElideNone
    topPadding: 8
    bottomPadding: 8
}
