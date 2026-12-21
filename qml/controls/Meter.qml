// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Nome, valor e barra. Não usa a GlassProgressBar porque ela anima cada mudança, e aqui há
// uma mudança por segundo em cada barra. value de 0 a 1; negativo = indisponível, sem barra
// (uma barra vazia pareceria zero).
Item {
    id: meter

    property string label
    property string valueText
    property real value: -1
    property bool critical: false

    implicitHeight: name.implicitHeight + (track.visible ? 11 : 0)
    Accessible.role: Accessible.ProgressBar
    Accessible.name: label + ": " + valueText

    Label {
        id: name
        anchors.left: parent.left
        anchors.right: amount.left
        anchors.rightMargin: 8
        text: meter.label
        font.pixelSize: Theme.fontSmall
    }
    Label {
        id: amount
        anchors.right: parent.right
        text: meter.valueText
        dim: true
    }
    Rectangle {
        id: track
        visible: meter.value >= 0
        anchors.bottom: parent.bottom
        width: parent.width
        height: 6
        radius: 3
        color: Theme.hover
        Rectangle {
            visible: meter.value > 0
            width: Math.max(6, Math.round(parent.width * Math.min(1, meter.value)))
            height: 6
            radius: 3
            color: meter.critical ? Theme.danger : Theme.accent
        }
    }
}
