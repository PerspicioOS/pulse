// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Pulse
import Perspicio.UI

GlassWindow {
    id: win

    readonly property bool modalOpen: (endDialog.item?.opened ?? false) || (about.item?.opened ?? false)
    readonly property var titles: ({
        overview: qsTr("Visão geral"), processes: qsTr("Processos"), performance: qsTr("Desempenho"),
        storage: qsTr("Armazenamento"), system: qsTr("Sistema")
    })
    readonly property var keys: Object.keys(titles)

    visible: true
    width: 920
    height: 600
    minimumWidth: 760
    minimumHeight: 460
    title: "Pulse"

    Binding { target: Theme; property: "scheme"; value: Settings.theme }
    Binding { target: Theme; property: "reduceTransparency"; value: !Settings.blur }

    function requestEnd(force) {
        const info = Monitor.processes.prepareEnd()
        if (info.name === undefined || !info.allowed)
            return
        endDialog.active = true
        endDialog.item.ask(info, force)
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0
        // Os botões da Perspicio UI não retêm o clique: sem isto, clicar num botão do diálogo
        // também acionaria o que está atrás dele
        enabled: !win.modalOpen

        Sidebar {
            title: "Pulse"
            cornerRadius: win.innerCornerRadius
            Layout.preferredWidth: 200
            Layout.fillHeight: true
            Repeater {
                model: win.keys
                SidebarItem {
                    required property string modelData
                    text: win.titles[modelData]
                    iconSource: "image://glyph/" + modelData + "/" + Theme.text.toString().slice(-6)
                    current: Monitor.page === modelData
                    onClicked: Monitor.page = modelData
                }
            }
        }

        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            TitleBar {
                leftMargin: 18
                Text {
                    Layout.fillWidth: true
                    text: win.titles[Monitor.page]
                    color: Theme.text
                    font.pixelSize: Theme.fontTitle
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                    Accessible.role: Accessible.Heading
                }
                Loader {
                    id: search
                    active: Monitor.page === "processes"
                    visible: active
                    Layout.preferredWidth: 230
                    Layout.preferredHeight: Theme.searchHeight
                    onActiveChanged: if (!active) Monitor.processes.search = ""
                    sourceComponent: SearchField {
                        placeholderText: qsTr("Pesquisar processos")
                        onTextChanged: Monitor.processes.search = text.trim()
                        Keys.onEscapePressed: clear()
                    }
                }
                IconButton {
                    id: menuButton
                    icon: "more"
                    accessibleName: qsTr("Menu")
                    onClicked: {
                        menu.active = true
                        menu.item.popup(menuButton, menuButton.width - Theme.menuWidth, menuButton.height + 4)
                    }
                }
            }

            // Só a seção aberta existe: as outras não ocupam memória nem recebem atualizações
            Loader {
                id: content
                Layout.fillWidth: true
                Layout.fillHeight: true
                sourceComponent: ({ overview: overview, processes: processes, performance: performance, storage: storage, system: system })[Monitor.page]
            }
        }
    }

    Component { id: overview; OverviewPage {} }
    Component { id: processes; ProcessesPage { onEndRequested: force => win.requestEnd(force) } }
    Component { id: performance; PerformancePage {} }
    Component { id: storage; StoragePage {} }
    Component { id: system; SystemPage {} }

    // Criados só quando usados
    Loader {
        id: menu
        active: false
        sourceComponent: MainMenu {
            onAboutRequested: { about.active = true; about.item.open() }
            onQuitRequested: win.close()
        }
    }
    Loader {
        id: endDialog
        active: false
        sourceComponent: ConfirmDialog {
            property bool force
            function ask(info, forced) {
                force = forced
                const name = info.name
                const lines = [info.group ? qsTr("Todos os processos deste aplicativo (%1) serão encerrados.").arg(info.count) : qsTr("PID %1, usuário %2.").arg(info.pid).arg(info.user)]
                lines.push(forced ? qsTr("Ele será interrompido na hora, sem chance de salvar nada.")
                                  : qsTr("O que não foi salvo pode ser perdido."))
                if (info.self) lines.push(qsTr("Este é o próprio Pulse."))
                if (info.session) lines.push(qsTr("Atenção: faz parte da área de trabalho. Encerrá-lo pode fechar a sua sessão e todos os aplicativos."))
                openWith(forced ? qsTr("Forçar o encerramento de %1?").arg(name) : qsTr("Encerrar %1?").arg(name),
                         lines.join("\n\n"), forced ? qsTr("Forçar") : qsTr("Encerrar"))
            }
            onConfirmed: toast.show(Monitor.processes.end(force))
        }
    }
    Loader {
        id: about
        active: false
        sourceComponent: AboutDialog {
            appName: "Pulse"
            version: Monitor.version
            iconSource: "qrc:/pulse/icons/pulse.svg"
            description: qsTr("Monitor de sistema do Perspicio OS")
            details: qsTr("Software livre · Licença MIT\nSem anúncios, sem rastreamento, sem internet.")
        }
    }

    component Cmd: Shortcut { enabled: !win.modalOpen }
    Cmd { sequence: "Ctrl+F"; onActivated: { Monitor.page = "processes"; search.item.forceActiveFocus() } }
    Cmd { sequence: "Ctrl+Q"; onActivated: win.close() }
    Instantiator {
        model: win.keys
        Cmd { required property int index; sequence: "Ctrl+" + (index + 1); onActivated: Monitor.page = win.keys[index] }
    }

    Toast {
        id: toast
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 30
        z: 100
    }
}
