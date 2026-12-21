// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
// Mesmo desenho do IconButton da PStore e do ToolbarButton da Perspicio UI (34 × 34, raio 10)
import QtQuick
import Perspicio.UI

Rectangle {
    id: btn

    property string icon
    property string accessibleName
    signal clicked()

    implicitWidth: Theme.toolbarButtonSize
    implicitHeight: Theme.toolbarButtonSize
    radius: Theme.itemRadius
    color: tap.pressed ? Theme.selected : (hover.hovered ? Theme.hover : "transparent")

    activeFocusOnTab: true
    Accessible.role: Accessible.Button
    Accessible.name: accessibleName
    Accessible.onPressAction: clicked()
    Keys.onPressed: event => {
        if (event.key === Qt.Key_Space || event.key === Qt.Key_Return || event.key === Qt.Key_Enter) {
            btn.clicked()
            event.accepted = true
        }
    }

    Glyph { anchors.centerIn: parent; name: btn.icon }
    HoverHandler { id: hover; cursorShape: Qt.PointingHandCursor }
    TapHandler { id: tap; onTapped: btn.clicked() }
    FocusRing { shown: btn.activeFocus; radius: btn.radius + 3 }
}
