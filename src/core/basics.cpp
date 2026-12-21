// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "basics.h"

#include <algorithm>
#include <unistd.h>

MemoryInfo parseMemInfo(std::string_view text)
{
    MemoryInfo m;
    int64_t cached = -1, reclaimable = 0, buffers = 0;
    while (!text.empty()) {
        std::string_view line = nextLine(text);
        const std::string_view key = nextWord(line);
        int64_t kib = 0;
        if (!toNumber(nextWord(line), kib))
            continue;
        const int64_t bytes = kib * 1024;
        if (key == "MemTotal:") m.total = bytes;
        else if (key == "MemAvailable:") m.available = bytes;
        else if (key == "Buffers:") buffers = bytes;
        else if (key == "Cached:") cached = bytes;
        else if (key == "SReclaimable:") reclaimable = bytes;
        else if (key == "SwapTotal:") m.swapTotal = bytes;
        else if (key == "SwapFree:") m.swapFree = bytes;
    }
    if (cached >= 0)
        m.cached = cached + buffers + reclaimable;
    return m;
}

void BasicSampler::restart()
{
    m_cpu.clear();
    m_diskCounters.clear();
    m_netCounters.clear();
    m_last = 0;
}

Basics BasicSampler::sample(int64_t nowMs)
{
    Basics out;
    const double seconds = m_last > 0 ? double(nowMs - m_last) / 1000.0 : 0;
    readCpu(out);
    if (m_mem.read(m_roots.proc + "/meminfo", m_reader))
        out.memory = parseMemInfo(m_reader.text());
    readDisks(out, seconds);
    readNetworks(out, seconds);
    if (m_uptime.read(m_roots.proc + "/uptime", m_reader)) {
        std::string_view text = m_reader.text();
        toNumber(nextWord(text), out.uptime);
    }
    m_last = nowMs;
    return out;
}

void BasicSampler::readCpu(Basics &out)
{
    if (!m_stat.read(m_roots.proc + "/stat", m_reader))
        return;
    std::string_view text = m_reader.text();
    while (!text.empty()) {
        std::string_view line = nextLine(text);
        std::string_view name = nextWord(line);
        if (name.substr(0, 3) != "cpu")
            break;   // as linhas de CPU vêm sempre primeiro
        size_t index = 0;
        if (name.size() > 3) {
            if (!toNumber(name.substr(3), index))
                continue;
            ++index;
        }
        // user nice system idle iowait irq softirq steal (guest já está contado em user)
        CpuTimes now;
        for (int i = 0; i < 8; ++i) {
            uint64_t v = 0;
            if (!toNumber(nextWord(line), v))
                break;
            now.total += v;
            if (i == 3 || i == 4)
                now.idle += v;
        }
        if (index >= m_cpu.size())
            m_cpu.resize(index + 1);
        CpuTimes &before = m_cpu[index];
        double percent = -1;
        if (before.total > 0 && now.total > before.total) {
            const double total = double(now.total - before.total);
            const double idle = now.idle > before.idle ? double(now.idle - before.idle) : 0;   // iowait pode diminuir
            percent = std::clamp(100.0 * (1.0 - idle / total), 0.0, 100.0);
        }
        before = now;
        if (index == 0) {
            out.cpu = percent;
        } else {
            if (out.cores.size() < index)
                out.cores.resize(index, -1);   // núcleo desligado fica como indisponível
            out.cores[index - 1] = percent;
        }
    }
}

// Só discos de verdade: partições, loop, zram e volumes dm/md contariam os mesmos bytes de novo
bool BasicSampler::physicalDisk(const std::string &name) const
{
    return ::access((m_roots.sys + "/block/" + name + "/device").c_str(), F_OK) == 0;
}

// Só placas de verdade: VPN, pontes e contêineres passam pela placa e contariam em dobro
bool BasicSampler::physicalNetwork(const std::string &name) const
{
    return ::access((m_roots.sys + "/class/net/" + name + "/device").c_str(), F_OK) == 0;
}

void BasicSampler::push(Counters &counters, std::string_view nameView, uint64_t in, uint64_t out, double seconds,
                        std::vector<Rate> &rates, bool (BasicSampler::*relevant)(const std::string &) const)
{
    std::string name(nameView);
    auto it = counters.find(name);
    if (it == counters.end()) {
        it = counters.emplace(name, Counter{}).first;
        it->second.relevant = (this->*relevant)(name);
    }
    Counter &c = it->second;
    if (!c.relevant)
        return;
    Rate rate{std::move(name), -1, -1};
    if (c.seen && seconds > 0 && in >= c.in && out >= c.out) {
        rate.in = double(in - c.in) / seconds;
        rate.out = double(out - c.out) / seconds;
    }
    c.in = in;
    c.out = out;
    c.seen = true;
    rates.push_back(std::move(rate));
}

static void addUp(const std::vector<Rate> &rates, double &in, double &out)
{
    for (const Rate &r : rates) {
        if (r.in < 0)
            continue;
        in = std::max(in, 0.0) + r.in;
        out = std::max(out, 0.0) + r.out;
    }
}

void BasicSampler::readDisks(Basics &out, double seconds)
{
    if (!m_disk.read(m_roots.proc + "/diskstats", m_reader))
        return;
    std::string_view text = m_reader.text();
    while (!text.empty()) {
        std::string_view line = nextLine(text);
        nextWord(line);
        nextWord(line);
        const std::string_view name = nextWord(line);
        // leituras, juntadas, setores lidos, ms, escritas, juntadas, setores escritos
        uint64_t v[7] = {};
        bool ok = !name.empty();
        for (uint64_t &x : v)
            ok = ok && toNumber(nextWord(line), x);
        if (ok)
            push(m_diskCounters, name, v[2] * 512, v[6] * 512, seconds, out.disks, &BasicSampler::physicalDisk);
    }
    addUp(out.disks, out.diskIn, out.diskOut);
}

void BasicSampler::readNetworks(Basics &out, double seconds)
{
    if (!m_net.read(m_roots.proc + "/net/dev", m_reader))
        return;
    std::string_view text = m_reader.text();
    nextLine(text);
    nextLine(text);
    while (!text.empty()) {
        std::string_view line = nextLine(text);
        const size_t colon = line.rfind(':');
        if (colon == std::string_view::npos)
            continue;
        const std::string_view name = trimmed(line.substr(0, colon));
        line.remove_prefix(colon + 1);
        uint64_t v[9] = {};
        bool ok = true;
        for (uint64_t &x : v)
            ok = ok && toNumber(nextWord(line), x);
        if (ok)
            push(m_netCounters, name, v[0], v[8], seconds, out.networks, &BasicSampler::physicalNetwork);
    }
    addUp(out.networks, out.netIn, out.netOut);
}
