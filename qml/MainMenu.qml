// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import QtQml.Models
import Pulse
import Perspicio.UI

// Menu de três pontos: todas as configurações. Só é criado no primeiro uso.
GlassMenu {
    id: menu

    signal aboutRequested()
    signal quitRequested()

    // Opção com marca: a atual aparece com ✓
    component Choice: GlassMenuItem {
        property string label
        property bool on
        text: (on ? "✓   " : "      ") + label
        Accessible.checkable: true
        Accessible.checked: on
    }

    GlassMenu {
        title: qsTr("Atualizar a cada")
        Choice { label: qsTr("1 segundo"); on: Settings.interval === 1000; onTriggered: Settings.interval = 1000 }
        Choice { label: qsTr("2 segundos"); on: Settings.interval === 2000; onTriggered: Settings.interval = 2000 }
        Choice { label: qsTr("5 segundos"); on: Settings.interval === 5000; onTriggered: Settings.interval = 5000 }
        Choice { label: qsTr("10 segundos"); on: Settings.interval === 10000; onTriggered: Settings.interval = 10000 }
    }
    GlassMenu {
        title: qsTr("Memória dos processos")
        width: 300
        Choice { width: 288; label: qsTr("RSS: inclui partes compartilhadas"); on: Settings.memory === "rss"; onTriggered: Settings.memory = "rss" }
        Choice { width: 288; label: qsTr("PSS: divide as compartilhadas"); on: Settings.memory === "pss"; onTriggered: Settings.memory = "pss" }
        Choice { width: 288; label: qsTr("USS: só o que é exclusivo"); on: Settings.memory === "uss"; onTriggered: Settings.memory = "uss" }
    }
    Choice { label: qsTr("Agrupar por aplicativo"); on: Settings.grouped; onTriggered: Settings.grouped = !Settings.grouped }
    Choice { label: qsTr("Tarefas do kernel"); on: Settings.kernel; onTriggered: Settings.kernel = !Settings.kernel }
    GlassMenuSeparator {}
    GlassMenu {
        title: qsTr("Tema")
        Choice { label: qsTr("Igual ao sistema"); on: Settings.theme === "system"; onTriggered: Settings.theme = "system" }
        Choice { label: qsTr("Claro"); on: Settings.theme === "light"; onTriggered: Settings.theme = "light" }
        Choice { label: qsTr("Escuro"); on: Settings.theme === "dark"; onTriggered: Settings.theme = "dark" }
    }
    Choice { label: qsTr("Desfoque do fundo"); on: Settings.blur; onTriggered: Settings.blur = !Settings.blur }
    GlassMenuSeparator {}
    GlassMenuItem { text: qsTr("Sobre o Pulse"); onTriggered: menu.aboutRequested() }
    GlassMenuItem { text: qsTr("Sair"); onTriggered: menu.quitRequested() }
}
