// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Texto comum. dim: secundário, menor
Text {
    property bool dim: false

    color: dim ? Theme.subtext : Theme.text
    font.pixelSize: dim ? Theme.fontSmall : Theme.fontBody
    textFormat: Text.PlainText
    elide: Text.ElideRight
}
