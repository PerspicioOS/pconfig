// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma Singleton
import QtQuick

// Quantos diálogos estão abertos. Os botões da Perspicio UI não retêm o clique: com um diálogo
// aberto, a janela desativa o que está atrás, senão um clique acionaria os dois.
QtObject {
    property int count: 0
}
