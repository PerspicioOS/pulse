// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "reader.h"

#include <vector>

// ---------- Placas de vídeo e temperaturas (só com a seção Desempenho aberta) ----------
struct GpuInfo
{
    std::string name;
    std::string driver;
    double busy = -1;             // %
    bool estimated = false;       // Intel: tempo fora do repouso, não a ocupação dos motores
    bool asleep = false;          // desligada para economizar energia; não é acordada
    int64_t vramUsed = -1, vramTotal = -1;
    int64_t mhz = -1, maxMhz = -1;
};

struct Temperature
{
    std::string chip;             // nome do driver do sensor
    std::string label;
    double celsius = -1000;       // abaixo de -273: o sensor não respondeu
    bool valid() const { return celsius > -273; }
};

class Sensors
{
public:
    explicit Sensors(Roots roots) : m_roots(std::move(roots)) {}
    void sample(int64_t nowMs, std::vector<GpuInfo> &gpus, std::vector<Temperature> &temperatures);
    void restart() { m_ready = false; }

private:
    struct Gpu { GpuInfo info; std::string dir, idlePath, mhzPath; int64_t idle = -1, at = 0; };
    struct Probe { Temperature info; std::string path, status; };
    void discover();

    Roots m_roots;
    std::vector<Gpu> m_gpus;
    std::vector<Probe> m_probes;
    bool m_ready = false;
};

// ---------- Discos e partições ----------
struct Volume
{
    std::string device;           // sda1, nvme0n1p2
    std::string label, type, mount;
    int64_t size = -1;            // da partição
    int64_t total = -1, used = -1, free = -1;   // do sistema de arquivos montado
    bool operator==(const Volume &o) const
    {
        return device == o.device && label == o.label && type == o.type && mount == o.mount && size == o.size
            && total == o.total && used == o.used && free == o.free;
    }
};

struct Disk
{
    std::string device, model;
    int64_t size = -1;
    int rotational = -1;
    bool removable = false;
    std::vector<Volume> volumes;
    bool operator==(const Disk &o) const
    {
        return device == o.device && model == o.model && size == o.size && rotational == o.rotational
            && removable == o.removable && volumes == o.volumes;
    }
};

std::vector<Disk> readDisks(const Roots &roots);

// ---------- Sistema (lido uma vez) ----------
struct SystemInfo
{
    std::string distribution, kernel, architecture, hostname, computer, firmware, processor;
    int cores = -1, threads = -1;
    std::vector<std::string> gpus;
};

SystemInfo readSystem(const Roots &roots);
// "8086:3ea0" -> "Intel Corporation WhiskeyLake-U GT2 [UHD Graphics 620]", pela lista pci.ids do sistema
std::string pciName(const std::string &idsFile, const std::string &vendor, const std::string &device);
