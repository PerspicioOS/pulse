// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Cartão com título (mesmo fundo e raio dos cartões da PStore)
Rectangle {
    id: card

    property string title
    property string note
    property alias spacing: column.spacing
    default property alias content: column.data

    width: parent ? parent.width : implicitWidth
    implicitHeight: column.implicitHeight + 28
    radius: Theme.menuRadius
    color: Theme.fieldBg

    Column {
        id: column
        x: 16
        y: 14
        width: card.width - 32
        spacing: 10

        Item {
            width: parent.width
            height: heading.implicitHeight
            Label {
                id: heading
                width: Math.min(implicitWidth, parent.width - (noteText.text === "" ? 0 : 90))
                text: card.title
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
            }
            Label {
                id: noteText
                anchors.right: parent.right
                anchors.left: heading.right
                anchors.leftMargin: 12
                anchors.baseline: heading.baseline
                horizontalAlignment: Text.AlignRight
                text: card.note
                dim: true
            }
        }
    }
}
