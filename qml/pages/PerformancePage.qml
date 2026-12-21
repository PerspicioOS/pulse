// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
pragma ComponentBehavior: Bound
import QtQuick
import Pulse
import Perspicio.UI

Page {
    id: page

    function sensorName(t) {
        const chips = {
            coretemp: qsTr("Processador"), k10temp: qsTr("Processador"), zenpower: qsTr("Processador"), cpu_thermal: qsTr("Processador"),
            x86_pkg_temp: qsTr("Processador"), nvme: qsTr("SSD NVMe"), drivetemp: qsTr("Disco"), amdgpu: qsTr("Placa de vídeo"),
            nouveau: qsTr("Placa de vídeo"), radeon: qsTr("Placa de vídeo"), acpitz: qsTr("Placa-mãe (ACPI)")
        }
        const chip = chips[t.chip] ?? (t.chip.startsWith("iwlwifi") ? qsTr("Wi-Fi") : t.chip.startsWith("pch_") ? qsTr("Chipset") : t.chip)
        return t.label === "" || t.label.startsWith("Package") ? chip : chip + " · " + t.label
    }

    Card {
        title: qsTr("Processador")
        note: Monitor.percent(Monitor.cpu)
        Grid {
            id: cores
            width: parent.width
            columns: Math.max(1, Math.min(4, Monitor.coreCount, Math.floor(width / 150)))
            columnSpacing: 20
            rowSpacing: 10
            Repeater {
                model: Monitor.coreCount
                Meter {
                    required property int index
                    readonly property real percent: Monitor.cores[index] ?? -1
                    width: (cores.width - cores.columnSpacing * (cores.columns - 1)) / cores.columns
                    label: qsTr("Núcleo %1").arg(index + 1)
                    valueText: Monitor.percent(percent)
                    value: percent / 100
                }
            }
        }
    }

    Card {
        title: qsTr("Memória")
        Meter {
            width: parent.width
            label: qsTr("RAM em uso")
            valueText: qsTr("%1 de %2").arg(Monitor.bytes(Monitor.memoryUsed)).arg(Monitor.bytes(Monitor.memoryTotal))
            value: Monitor.memoryUsed / Monitor.memoryTotal
            critical: value > 0.9
        }
        Meter {
            width: parent.width
            label: qsTr("Swap")
            valueText: Monitor.swapTotal === 0 ? qsTr("Não configurada")
                     : Monitor.swapTotal < 0 ? qsTr("Indisponível")
                     : qsTr("%1 de %2").arg(Monitor.bytes(Monitor.swapUsed)).arg(Monitor.bytes(Monitor.swapTotal))
            value: Monitor.swapTotal > 0 ? Monitor.swapUsed / Monitor.swapTotal : -1
        }
        ValueRow { label: qsTr("Disponível"); value: Monitor.bytes(Monitor.memoryAvailable) }
        ValueRow { label: qsTr("Cache (liberado quando preciso)"); value: Monitor.bytes(Monitor.memoryCached) }
    }

    Repeater {
        model: Monitor.gpuCount
        Card {
            id: gpu
            required property int index
            readonly property var info: Monitor.gpus[index] ?? ({})
            title: qsTr("Placa de vídeo")
            note: info.name ?? ""
            Meter {
                width: parent.width
                label: gpu.info.estimated ? qsTr("Tempo ativa (estimativa: fora do repouso)") : qsTr("Uso")
                valueText: gpu.info.asleep ? qsTr("Em repouso (desligada)") : gpu.info.busy >= 0 ? Monitor.percent(gpu.info.busy) : qsTr("Indisponível")
                value: (gpu.info.busy ?? -1) / 100
            }
            Meter {
                visible: gpu.info.vramTotal > 0 && gpu.info.vramUsed >= 0
                width: parent.width
                label: qsTr("Memória de vídeo")
                valueText: qsTr("%1 de %2").arg(Monitor.bytes(gpu.info.vramUsed)).arg(Monitor.bytes(gpu.info.vramTotal))
                value: gpu.info.vramUsed / gpu.info.vramTotal
            }
            ValueRow {
                visible: gpu.info.mhz >= 0
                label: qsTr("Frequência")
                value: gpu.info.maxMhz > 0 ? qsTr("%1 de %2 MHz").arg(gpu.info.mhz).arg(gpu.info.maxMhz) : qsTr("%1 MHz").arg(gpu.info.mhz)
            }
        }
    }
    Card {
        visible: Monitor.sensorsReady && Monitor.gpuCount === 0
        title: qsTr("Placa de vídeo")
        note: qsTr("Indisponível")
    }

    Card {
        title: qsTr("Temperaturas")
        note: Monitor.sensorsReady && Monitor.temperatureCount === 0 ? qsTr("Indisponível") : ""
        Repeater {
            model: Monitor.temperatureCount
            ValueRow {
                required property int index
                readonly property var info: Monitor.temperatures[index] ?? ({ chip: "", label: "" })
                label: page.sensorName(info)
                value: info.value === undefined ? qsTr("Indisponível") : qsTr("%1 °C").arg(info.value)
            }
        }
    }

    component RateCard: Card {
        id: card
        property int count
        property var list
        property string inName
        property string outName
        note: count === 0 ? qsTr("Indisponível") : ""
        Repeater {
            model: card.count
            ValueRow {
                required property int index
                readonly property var info: card.list[index] ?? ({ name: "", in: -1, out: -1 })
                label: info.name
                value: qsTr("%1 %2   ·   %3 %4").arg(card.inName).arg(Monitor.rate(info.in)).arg(card.outName).arg(Monitor.rate(info.out))
            }
        }
    }
    RateCard { title: qsTr("Disco"); count: Monitor.diskCount; list: Monitor.disks; inName: qsTr("Leitura"); outName: qsTr("Escrita") }
    RateCard { title: qsTr("Rede"); count: Monitor.networkCount; list: Monitor.networks; inName: qsTr("Recepção"); outName: qsTr("Envio") }
}
