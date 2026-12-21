// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Linha "nome … valor"
Item {
    id: row

    property string label
    property string value

    width: parent ? parent.width : implicitWidth
    implicitHeight: Math.max(name.implicitHeight, content.implicitHeight)
    Accessible.role: Accessible.StaticText
    Accessible.name: label + ": " + value

    Label {
        id: name
        width: parent.width * 0.4
        text: row.label
        color: Theme.subtext
    }
    Label {
        id: content
        anchors.right: parent.right
        width: parent.width * 0.6 - 12
        horizontalAlignment: Text.AlignRight
        text: row.value
        wrapMode: Text.Wrap
        elide: Text.ElideNone
    }
}
