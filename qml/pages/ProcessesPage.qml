// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import Pulse
import Perspicio.UI

Item {
    id: page

    signal endRequested(bool force)

    readonly property var model: Monitor.processes
    readonly property var chosen: model.selection
    readonly property bool hasChosen: chosen.name !== undefined

    Connections {
        target: page.model
        // No centro: na beira, a próxima mudança de ordem já o tiraria da vista
        function onRevealed(row) { list.positionViewAtIndex(row, ListView.Center) }
    }

    // Espaço da seta que abre um grupo; sem agrupamento, não existe
    readonly property int indent: Settings.grouped ? 34 : 12
    // Larguras das colunas (o nome ocupa o que sobra)
    readonly property int pidWidth: 100
    readonly property int userWidth: 100
    readonly property int cpuWidth: 74
    readonly property int memoryWidth: 96

    component HeaderCell: Item {
        id: cell
        property string key
        property string text
        property bool alignRight: true
        readonly property bool current: page.model.sortKey === key
        height: 30
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Accessible.name: qsTr("Ordenar por %1").arg(text)
        Accessible.onPressAction: page.model.sortBy(key)
        Keys.onSpacePressed: page.model.sortBy(key)
        Keys.onReturnPressed: page.model.sortBy(key)
        Label {
            anchors.fill: parent
            verticalAlignment: Text.AlignVCenter
            horizontalAlignment: cell.alignRight ? Text.AlignRight : Text.AlignLeft
            text: cell.text + (cell.current ? (page.model.descending ? " ↓" : " ↑") : "")
            font.pixelSize: Theme.fontCaption
            font.weight: Font.DemiBold
            color: cell.current ? Theme.text : Theme.subtext
        }
        TapHandler { onTapped: page.model.sortBy(cell.key) }
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        FocusRing { shown: cell.activeFocus; radius: Theme.itemRadius }
    }

    Row {
        id: header
        x: 18 + page.indent
        width: list.width - page.indent - 14
        HeaderCell { key: "name"; text: qsTr("Nome"); alignRight: false; width: header.width - page.pidWidth - page.userWidth - page.cpuWidth - page.memoryWidth }
        HeaderCell { key: "pid"; text: qsTr("PID"); width: page.pidWidth }
        HeaderCell { key: "user"; text: qsTr("Usuário"); width: page.userWidth }
        HeaderCell { key: "cpu"; text: qsTr("CPU"); width: page.cpuWidth }
        HeaderCell { key: "memory"; text: Settings.memory.toUpperCase(); width: page.memoryWidth }
    }

    ListView {
        id: list
        anchors.top: header.bottom
        anchors.bottom: bar.top
        anchors.bottomMargin: 8
        x: 18
        width: page.width - 36
        clip: true
        model: page.model
        reuseItems: true
        cacheBuffer: 0
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {}

        activeFocusOnTab: true
        Accessible.role: Accessible.List
        Accessible.name: qsTr("Processos")
        function move(delta) {
            page.model.moveSelection(delta)
            positionViewAtIndex(page.model.selectedRow(), ListView.Contain)
        }
        Keys.onUpPressed: move(-1)
        Keys.onDownPressed: move(1)
        Keys.onPressed: event => {
            const rows = Math.max(1, Math.floor(height / 32) - 1)
            if (event.key === Qt.Key_PageDown) move(rows)
            else if (event.key === Qt.Key_PageUp) move(-rows)
            else if (event.key === Qt.Key_Home) move(-100000)
            else if (event.key === Qt.Key_End) move(100000)
            else if (event.key === Qt.Key_Delete) page.endRequested(event.modifiers & Qt.ShiftModifier)
            else if (event.key === Qt.Key_Return || event.key === Qt.Key_Space) page.model.toggleGroup(page.model.selectedRow())
            else return
            event.accepted = true
        }

        delegate: Rectangle {
            id: row
            required property int index
            required property string name
            required property string pid
            required property string user
            required property string cpu
            required property string memory
            required property int kind
            required property bool expanded
            required property bool selected
            readonly property bool group: kind === 1

            width: list.width
            height: 32
            radius: Theme.itemRadius
            color: selected ? Theme.selected : hover.hovered ? Theme.hover : "transparent"
            Accessible.role: Accessible.ListItem
            Accessible.name: qsTr("%1, PID %2, CPU %3, memória %4").arg(name).arg(pid).arg(cpu).arg(memory)
            Accessible.selected: selected

            HoverHandler { id: hover }
            TapHandler {
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onTapped: (point, button) => {
                    list.forceActiveFocus()
                    page.model.select(row.index)
                    if (button === Qt.RightButton) {
                        contextMenu.active = true
                        contextMenu.item.popup()
                    }
                }
                onDoubleTapped: page.model.toggleGroup(row.index)
            }

            Glyph {
                visible: row.group
                x: 9
                anchors.verticalCenter: parent.verticalCenter
                name: row.group ? (row.expanded ? "open" : "closed") : ""
                size: 18
                TapHandler { onTapped: page.model.toggleGroup(row.index) }
            }
            Label {
                x: row.kind === 2 ? 54 : page.indent
                width: cells.x - x - 8
                anchors.verticalCenter: parent.verticalCenter
                text: row.name
                font.weight: row.group ? Font.DemiBold : Font.Normal
            }
            Row {
                id: cells
                anchors.right: parent.right
                anchors.rightMargin: 14
                anchors.verticalCenter: parent.verticalCenter
                Label { width: page.pidWidth; horizontalAlignment: Text.AlignRight; text: row.pid; dim: true }
                Label { width: page.userWidth; leftPadding: 12; horizontalAlignment: Text.AlignRight; text: row.user; dim: true }
                Label { width: page.cpuWidth; horizontalAlignment: Text.AlignRight; text: row.cpu; font.pixelSize: Theme.fontSmall }
                Label { width: page.memoryWidth; horizontalAlignment: Text.AlignRight; text: row.memory; font.pixelSize: Theme.fontSmall }
            }
        }
    }

    Label {
        anchors.centerIn: list
        visible: page.model.ready && list.count === 0
        text: qsTr("Nenhum processo encontrado")
        color: Theme.subtext
    }

    Item {
        id: bar
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 14
        x: 18
        width: page.width - 36
        height: Theme.buttonHeight
        Label {
            anchors.left: parent.left
            anchors.leftMargin: 10
            anchors.right: endButton.visible ? endButton.left : parent.right
            anchors.rightMargin: 12
            anchors.verticalCenter: parent.verticalCenter
            dim: true
            text: {
                const c = page.chosen
                if (!page.hasChosen)
                    return page.model.ready ? qsTr("%1 processos").arg(page.model.processCount) : ""
                const who = c.group ? qsTr("%1 · processos: %2").arg(c.name).arg(c.count) : qsTr("%1 · PID %2").arg(c.name).arg(c.pid)
                if (c.kernel) return qsTr("%1 · tarefa do kernel, não pode ser encerrada").arg(who)
                return c.allowed ? who : qsTr("%1 · pertence a outro usuário").arg(who)
            }
        }
        PillButton {
            id: endButton
            anchors.right: parent.right
            visible: page.hasChosen && page.chosen.allowed
            text: qsTr("Encerrar…")
            onClicked: page.endRequested(false)
        }
    }

    Loader {
        id: contextMenu
        active: false
        sourceComponent: GlassMenu {
            GlassMenuItem { text: qsTr("Encerrar…"); enabled: page.hasChosen && page.chosen.allowed; onTriggered: page.endRequested(false) }
            GlassMenuItem { text: qsTr("Forçar encerramento…"); enabled: page.hasChosen && page.chosen.allowed; onTriggered: page.endRequested(true) }
        }
    }
}
