// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "core/basics.h"
#include "core/hardware.h"
#include "core/processes.h"

#include <QObject>
#include <memory>

class QTimer;

// O que cada seção precisa. Só isso é lido: com a Visão geral aberta, nenhum processo é
// percorrido e nenhum sensor é consultado.
struct Demand
{
    bool running = false;
    int intervalMs = 1000;
    bool processes = false;
    bool detailedMemory = false;
    bool sensors = false;
    bool storage = false;
    bool system = false;
};

struct Sample
{
    Basics basics;
    bool gap = false;                    // primeira leitura depois de uma pausa
    bool hasBasics = false;
    bool regular = false;                // leitura do ritmo normal: entra no histórico dos gráficos
    bool hasProcesses = false, hasSensors = false, hasStorage = false, hasSystem = false;
    std::vector<ProcessInfo> processes;
    std::vector<GpuInfo> gpus;
    std::vector<Temperature> temperatures;
    std::vector<Disk> disks;
    SystemInfo system;
};
using SamplePtr = std::shared_ptr<const Sample>;

// Vive na thread auxiliar. Parado, não tem temporizador ativo: consumo zero.
class Collector : public QObject
{
    Q_OBJECT
public:
    explicit Collector(Roots roots = {});
    void setDemand(const Demand &demand);

signals:
    void sampled(const SamplePtr &sample);

private:
    void tick(bool regular);
    Roots m_roots;
    Demand m_demand;
    BasicSampler m_basics;
    ProcessScanner m_scanner;
    Sensors m_sensors;
    QTimer *m_timer;
    int64_t m_basicsAt = 0, m_sensorsAt = 0, m_storageAt = 0;
    bool m_gap = true;
    bool m_systemRead = false;
    int m_warmup = 0;
};
