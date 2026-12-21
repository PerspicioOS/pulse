// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
import QtQuick
import Perspicio.UI

// Ícone de traço na cor do tema (src/app/glyphprovider.cpp)
Image {
    property string name
    property real size: 20

    width: size
    height: size
    sourceSize: Qt.size(Math.ceil(size * Screen.devicePixelRatio), Math.ceil(size * Screen.devicePixelRatio))
    source: name === "" ? "" : "image://glyph/" + name + "/" + Theme.text.toString().slice(-6)
}
