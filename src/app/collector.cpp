// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "collector.h"

#include <QTimer>

namespace {
constexpr int kWarmupMs = 300;        // espera pela segunda leitura, que dá os primeiros valores
constexpr int kSensorsMs = 2000;
constexpr int kStorageMs = 10000;
}

Collector::Collector(Roots roots)
    : m_roots(roots), m_basics(roots), m_scanner(roots), m_sensors(roots), m_timer(new QTimer(this))
{
    connect(m_timer, &QTimer::timeout, this, [this] { tick(m_warmup == 0); });
}

void Collector::setDemand(const Demand &d)
{
    const Demand before = m_demand;
    m_demand = d;
    if (!d.running) {
        m_timer->stop();
        return;
    }
    if (!before.running) {
        // Voltando da pausa: a média do tempo parado não é um valor atual
        m_basics.restart();
        m_basicsAt = 0;
        m_gap = true;
    }
    const bool processesStarted = d.processes && (!before.processes || !before.running);
    const bool sensorsStarted = d.sensors && (!before.sensors || !before.running);
    if (processesStarted)
        m_scanner.restart();
    if (!d.processes && before.processes)
        m_scanner.restart();          // devolve a memória da lista
    if (sensorsStarted) {
        m_sensors.restart();
        m_sensorsAt = 0;
    }
    if (d.storage && !before.storage)
        m_storageAt = 0;

    const bool first = !before.running || processesStarted || sensorsStarted;
    const bool now = first || (d.storage && !before.storage) || (d.system && !m_systemRead)
                     || (d.detailedMemory && !before.detailedMemory);
    if (first)
        m_warmup = 1;
    if (now) {
        tick(false);
    } else if (d.intervalMs != before.intervalMs) {
        m_timer->start(d.intervalMs);
    }
}

void Collector::tick(bool regular)
{
    const int64_t now = monotonicMs();
    auto s = std::make_shared<Sample>();
    s->gap = m_gap;
    m_gap = false;
    s->regular = regular;
    // Trocar de seção não força uma leitura curta demais, que daria porcentagens sem precisão
    if (now - m_basicsAt >= kWarmupMs - 50) {
        s->basics = m_basics.sample(now);
        s->hasBasics = true;
        m_basicsAt = now;
    }
    if (m_demand.processes) {
        s->processes = m_scanner.scan(now, m_demand.detailedMemory);
        s->hasProcesses = true;
    }
    if (m_demand.sensors && (m_sensorsAt == 0 || m_warmup == 0) && now - m_sensorsAt >= kSensorsMs - 50) {
        m_sensors.sample(now, s->gpus, s->temperatures);
        s->hasSensors = true;
        m_sensorsAt = now;
    }
    if (m_demand.storage && (m_storageAt == 0 || now - m_storageAt >= kStorageMs)) {
        s->disks = readDisks(m_roots);
        s->hasStorage = true;
        m_storageAt = now;
    }
    if (m_demand.system && !m_systemRead) {
        s->system = readSystem(m_roots);
        s->hasSystem = true;
        m_systemRead = true;
    }
    emit sampled(s);

    const int next = m_warmup > 0 ? kWarmupMs : m_demand.intervalMs;
    m_warmup = 0;
    if (!m_timer->isActive() || m_timer->interval() != next)
        m_timer->start(next);
}
