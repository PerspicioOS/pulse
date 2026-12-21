// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "reader.h"

#include <unordered_map>
#include <vector>

// Indicadores lidos em todo ciclo: CPU, memória, disco, rede e tempo de atividade.
// Um valor negativo significa "indisponível": a interface mostra isso, nunca um número inventado.

struct MemoryInfo
{
    int64_t total = -1, available = -1, cached = -1, swapTotal = -1, swapFree = -1;   // bytes
    bool valid() const { return total > 0 && available >= 0; }
};

// Leitura e escrita de um disco, ou recepção e envio de uma interface de rede (bytes/s)
struct Rate
{
    std::string name;
    double in = -1;
    double out = -1;
};

struct Basics
{
    double cpu = -1;                 // % do total do processador
    std::vector<double> cores;       // % de cada núcleo lógico
    MemoryInfo memory;
    std::vector<Rate> disks;
    std::vector<Rate> networks;
    double diskIn = -1, diskOut = -1, netIn = -1, netOut = -1;
    int64_t uptime = -1;             // segundos
};

MemoryInfo parseMemInfo(std::string_view text);

class BasicSampler
{
public:
    explicit BasicSampler(Roots roots) : m_roots(std::move(roots)) {}

    Basics sample(int64_t nowMs);
    // Esquece a leitura anterior (depois de uma pausa): a próxima serve só de ponto de partida
    void restart();

private:
    struct CpuTimes { uint64_t total = 0, idle = 0; };
    struct Counter { uint64_t in = 0, out = 0; bool relevant = false; bool seen = false; };
    using Counters = std::unordered_map<std::string, Counter>;

    void readCpu(Basics &out);
    void readDisks(Basics &out, double seconds);
    void readNetworks(Basics &out, double seconds);
    void push(Counters &counters, std::string_view name, uint64_t in, uint64_t out, double seconds,
              std::vector<Rate> &rates, bool (BasicSampler::*relevant)(const std::string &) const);
    bool physicalDisk(const std::string &name) const;
    bool physicalNetwork(const std::string &name) const;

    Roots m_roots;
    Reader m_reader;
    OpenFile m_stat, m_mem, m_disk, m_net, m_uptime;
    std::vector<CpuTimes> m_cpu;     // [0] = total, [n + 1] = núcleo n
    Counters m_diskCounters, m_netCounters;
    int64_t m_last = 0;
};
