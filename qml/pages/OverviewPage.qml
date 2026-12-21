// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import Pulse
import Perspicio.UI

// Quatro indicadores com o gráfico das últimas leituras
Item {
    id: page

    readonly property color secondColor: Theme.subtext
    readonly property string span: {
        const s = 60 * Settings.interval / 1000
        return s < 120 ? qsTr("últimos %1 s").arg(s) : qsTr("últimos %1 min").arg(s / 60)
    }

    component Key: Rectangle { width: 12; height: 3; radius: 1.5; anchors.verticalCenter: parent.verticalCenter }
    component Indicator: Rectangle {
        id: card
        property string title
        property string value
        property string detail
        property int metric
        property int second: Monitor.None
        property bool percent: false
        property string firstName
        property string secondName

        width: (grid.width - grid.spacing) / 2
        height: (grid.height - grid.spacing) / 2
        radius: Theme.menuRadius
        color: Theme.fieldBg

        Label {
            id: heading
            x: 16; y: 12
            text: card.title
            font.weight: Font.DemiBold
            Accessible.role: Accessible.Heading
        }
        Label {
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.baseline: heading.baseline
            font.pixelSize: Theme.fontCaption
            dim: true
            text: card.percent ? page.span : qsTr("escala: %1").arg(Monitor.rate(chart.maximum))
        }
        Label {
            id: number
            anchors.top: heading.bottom
            anchors.topMargin: 2
            x: 16
            text: card.value
            font.pixelSize: Theme.fontHeader
            font.weight: Font.DemiBold
            Accessible.name: card.title + ": " + card.value
        }
        Label {
            anchors.left: number.right
            anchors.leftMargin: 10
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.baseline: number.baseline
            horizontalAlignment: Text.AlignRight
            text: card.detail
            visible: card.percent
            dim: true
        }
        Row {
            visible: !card.percent
            anchors.right: parent.right
            anchors.rightMargin: 16
            anchors.verticalCenter: number.verticalCenter
            spacing: 6
            Key { color: Theme.accent }
            Label { text: card.firstName; dim: true; font.pixelSize: Theme.fontCaption }
            Item { width: 4; height: 1 }
            Key { color: page.secondColor }
            Label { text: card.secondName; dim: true; font.pixelSize: Theme.fontCaption }
        }
        HistoryChart {
            id: chart
            anchors.top: number.bottom
            anchors.topMargin: 10
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 14
            x: 16
            width: parent.width - 32
            metric: card.metric
            secondMetric: card.second
            fixedMaximum: card.percent ? 100 : 0
            lineColor: Theme.accent
            secondColor: page.secondColor
            gridColor: Theme.border
        }
    }

    Grid {
        id: grid
        x: 18
        y: 4
        width: page.width - 36
        height: page.height - 22
        columns: 2
        spacing: 12

        Indicator {
            title: qsTr("CPU")
            value: Monitor.percent(Monitor.cpu)
            detail: qsTr("%1 núcleos lógicos").arg(Monitor.coreCount)
            metric: Monitor.Cpu
            percent: true
        }
        Indicator {
            title: qsTr("Memória")
            value: Monitor.bytes(Monitor.memoryUsed)
            detail: qsTr("de %1").arg(Monitor.bytes(Monitor.memoryTotal))
            metric: Monitor.Memory
            percent: true
        }
        Indicator {
            title: qsTr("Disco")
            value: Monitor.rate(Monitor.diskIn < 0 ? -1 : Monitor.diskIn + Monitor.diskOut)
            metric: Monitor.DiskIn
            second: Monitor.DiskOut
            firstName: qsTr("Leitura")
            secondName: qsTr("Escrita")
        }
        Indicator {
            title: qsTr("Rede")
            value: Monitor.rate(Monitor.netIn < 0 ? -1 : Monitor.netIn + Monitor.netOut)
            metric: Monitor.NetIn
            second: Monitor.NetOut
            firstName: qsTr("Recepção")
            secondName: qsTr("Envio")
        }
    }
}
