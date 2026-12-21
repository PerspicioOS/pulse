// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import Pulse
import Perspicio.UI

Page {
    id: page

    function kind(disk) {
        if (disk.removable) return qsTr("Removível")
        return disk.rotational === 1 ? qsTr("Disco rígido") : disk.rotational === 0 ? qsTr("SSD ou memória flash") : ""
    }

    Repeater {
        model: Monitor.storage
        Card {
            id: disk
            required property var modelData
            title: modelData.device === "" ? qsTr("Sistema em execução (sem disco próprio)")
                 : modelData.model !== "" ? modelData.model : modelData.device
            note: modelData.device === "" ? "" : [page.kind(modelData), modelData.device, Monitor.bytes(modelData.size)].filter(s => s !== "").join(" · ")
            spacing: 14
            Repeater {
                model: disk.modelData.volumes
                Column {
                    id: volume
                    required property var modelData
                    readonly property bool measured: modelData.total > 0
                    width: disk.width - 32
                    spacing: 4
                    Meter {
                        width: parent.width
                        label: volume.modelData.mount === "/" ? qsTr("Sistema (/)")
                             : volume.modelData.label !== "" ? volume.modelData.label
                             : volume.modelData.mount !== "" ? volume.modelData.mount : volume.modelData.device
                        valueText: volume.measured ? qsTr("%1 livres de %2").arg(Monitor.bytes(volume.modelData.free)).arg(Monitor.bytes(volume.modelData.total))
                                                   : Monitor.bytes(volume.modelData.size)
                        value: volume.measured ? volume.modelData.used / (volume.modelData.used + volume.modelData.free) : -1
                        critical: value > 0.9
                    }
                    Label {
                        width: parent.width
                        dim: true
                        font.pixelSize: Theme.fontCaption
                        text: [volume.modelData.device, volume.modelData.type || qsTr("formato desconhecido"),
                               volume.modelData.mount !== "" ? volume.modelData.mount
                               : volume.modelData.type === "swap" ? "" : qsTr("não montada")].filter(s => s !== "").join(" · ")
                    }
                }
            }
            Label { visible: disk.modelData.volumes.length === 0; text: qsTr("Sem partições reconhecidas"); dim: true }
        }
    }
    Label {
        visible: Monitor.storageReady && Monitor.storage.length === 0
        text: qsTr("Informações de armazenamento indisponíveis")
        color: Theme.subtext
    }
}
