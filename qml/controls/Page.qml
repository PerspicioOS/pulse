// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import QtQuick.Controls.Basic

// Página rolável, com a mesma margem das páginas da PStore
Flickable {
    id: page

    default property alias content: column.data

    clip: true
    contentWidth: width
    contentHeight: column.implicitHeight + 22
    boundsBehavior: Flickable.StopAtBounds
    ScrollBar.vertical: ScrollBar {}

    Column {
        id: column
        x: 18
        y: 4
        width: page.width - 36
        spacing: 12
    }
}
