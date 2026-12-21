// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import Pulse
import Perspicio.UI

Page {
    Card {
        title: qsTr("Este computador")
        spacing: 14
        ValueRow { label: qsTr("Tempo de atividade"); value: Monitor.uptime }
        Repeater {
            model: Monitor.system
            ValueRow {
                required property var modelData
                label: modelData.label
                value: modelData.value !== "" ? modelData.value : qsTr("Indisponível")
            }
        }
    }
}
