// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "hardware.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <map>
#include <set>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

namespace {

std::vector<std::string> entries(const std::string &path)
{
    std::vector<std::string> out;
    if (DIR *d = ::opendir(path.c_str())) {
        while (const dirent *e = ::readdir(d))
            if (e->d_name[0] != '.')
                out.emplace_back(e->d_name);
        ::closedir(d);
    }
    // hwmon10 depois de hwmon2, sda2 depois de sda1
    std::sort(out.begin(), out.end(), [](const std::string &a, const std::string &b) { return ::strverscmp(a.c_str(), b.c_str()) < 0; });
    return out;
}

bool exists(const std::string &path) { return ::access(path.c_str(), R_OK) == 0; }

std::string linkName(const std::string &path)
{
    char buffer[512];
    const ssize_t n = ::readlink(path.c_str(), buffer, sizeof buffer);
    if (n <= 0)
        return {};
    const std::string target(buffer, size_t(n));
    return target.substr(target.rfind('/') + 1);
}

bool suspended(const std::string &device) { return readLine(device + "/power/runtime_status") == "suspended"; }

std::string withoutPrefix(std::string s) { return s.substr(0, 2) == "0x" ? s.substr(2) : s; }

std::vector<std::string> gpuDirs(const Roots &roots)
{
    std::vector<std::string> out;
    for (const std::string &name : entries(roots.sys + "/class/drm"))
        if (name.compare(0, 4, "card") == 0 && name.find('-') == std::string::npos)
            out.push_back(roots.sys + "/class/drm/" + name);
    return out;
}

std::string gpuName(const std::string &dir)
{
    const std::string vendor = withoutPrefix(readLine(dir + "/device/vendor"));
    const std::string device = withoutPrefix(readLine(dir + "/device/device"));
    if (vendor.empty() || device.empty())
        return linkName(dir + "/device/driver");
    const std::string name = pciName("/usr/share/misc/pci.ids", vendor, device);
    return name.empty() ? "PCI " + vendor + ":" + device : name;
}

// mountinfo e udev escrevem espaços e outros sinais como \040 ou \x20
std::string unescape(std::string_view s)
{
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned code = 0;
        if (s[i] == '\\' && i + 3 < s.size()) {
            const bool hex = s[i + 1] == 'x';
            if (toNumber(hex ? s.substr(i + 2, 2) : s.substr(i + 1, 3), code, hex ? 16 : 8)) {
                out += char(code);
                i += 3;
                continue;
            }
        }
        out += s[i];
    }
    return out;
}

} // namespace

// ==================== GPU e temperaturas ====================
void Sensors::discover()
{
    m_ready = true;
    m_gpus.clear();
    m_probes.clear();

    for (const std::string &dir : gpuDirs(m_roots)) {
        Gpu g;
        g.dir = dir;
        g.info.driver = linkName(dir + "/device/driver");
        g.info.name = gpuName(dir);
        const std::string xe = dir + "/device/tile0/gt0";
        // Intel (i915 e xe): sem root, o kernel só informa por quanto tempo a placa ficou em repouso
        for (const std::string &p : {dir + "/gt/gt0/rc6_residency_ms", dir + "/power/rc6_residency_ms", xe + "/gtidle/idle_residency_ms"})
            if (g.idlePath.empty() && exists(p))
                g.idlePath = p;
        for (const std::string &p : {dir + "/gt_act_freq_mhz", xe + "/freq0/act_freq"})
            if (g.mhzPath.empty() && exists(p))
                g.mhzPath = p;
        g.info.maxMhz = std::max(readNumber(dir + "/gt_RP0_freq_mhz"), readNumber(xe + "/freq0/rp0_freq"));
        g.info.vramTotal = suspended(dir + "/device") ? -1 : readNumber(dir + "/device/mem_info_vram_total");
        m_gpus.push_back(std::move(g));
    }

    for (const std::string &name : entries(m_roots.sys + "/class/hwmon")) {
        const std::string dir = m_roots.sys + "/class/hwmon/" + name;
        const std::string chip = readLine(dir + "/name");
        // Em notebooks Dell, cada leitura deste sensor para o processador inteiro por alguns
        // milissegundos (SMI). O coretemp informa a mesma temperatura sem esse custo.
        if (chip == "dell_smm" || chip == "dell_smm_hwmon")
            continue;
        const size_t first = m_probes.size();
        bool package = false;
        for (const std::string &file : entries(dir)) {
            if (file.compare(0, 4, "temp") != 0 || file.size() < 6 || file.compare(file.size() - 6, 6, "_input") != 0)
                continue;
            Probe p;
            p.path = dir + "/" + file;
            p.status = dir + "/device";
            p.info.chip = chip;
            p.info.label = readLine(dir + "/" + file.substr(0, file.size() - 6) + "_label");
            package = package || p.info.label.compare(0, 7, "Package") == 0;
            m_probes.push_back(std::move(p));
        }
        // Com a temperatura do processador inteiro, as de cada núcleo só repetem a informação
        if (package)
            m_probes.erase(std::remove_if(m_probes.begin() + long(first), m_probes.end(),
                                          [](const Probe &p) { return p.info.label.compare(0, 4, "Core") == 0; }), m_probes.end());
    }
    if (m_probes.empty()) {
        for (const std::string &name : entries(m_roots.sys + "/class/thermal")) {
            if (name.compare(0, 12, "thermal_zone") != 0)
                continue;
            Probe p;
            p.path = m_roots.sys + "/class/thermal/" + name + "/temp";
            p.info.chip = readLine(m_roots.sys + "/class/thermal/" + name + "/type");
            m_probes.push_back(std::move(p));
        }
    }
}

void Sensors::sample(int64_t now, std::vector<GpuInfo> &gpus, std::vector<Temperature> &temperatures)
{
    if (!m_ready)
        discover();
    gpus.clear();
    temperatures.clear();

    for (Gpu &g : m_gpus) {
        GpuInfo &i = g.info;
        i.busy = -1;
        i.vramUsed = i.mhz = -1;
        i.asleep = suspended(g.dir + "/device");   // ler os sensores acordaria a placa
        if (!i.asleep) {
            i.busy = double(readNumber(g.dir + "/device/gpu_busy_percent"));
            i.vramUsed = readNumber(g.dir + "/device/mem_info_vram_used");
            if (i.vramTotal < 0)
                i.vramTotal = readNumber(g.dir + "/device/mem_info_vram_total");
            if (!g.mhzPath.empty())
                i.mhz = readNumber(g.mhzPath);
            if (i.busy < 0 && !g.idlePath.empty()) {
                const int64_t idle = readNumber(g.idlePath);
                // Contador zerado = repouso desligado: não dá para estimar
                if (idle > 0 && g.idle > 0 && idle >= g.idle && now > g.at) {
                    i.busy = std::clamp(100.0 * (1.0 - double(idle - g.idle) / double(now - g.at)), 0.0, 100.0);
                    i.estimated = true;
                }
                g.idle = idle;
                g.at = now;
            }
        } else {
            g.idle = -1;
        }
        gpus.push_back(i);
    }

    for (Probe &p : m_probes) {
        constexpr int64_t none = -1000000;
        const int64_t milli = !p.status.empty() && suspended(p.status) ? none : readNumber(p.path, none);
        p.info.celsius = double(milli) / 1000.0;
        temperatures.push_back(p.info);
    }
}

// ==================== Armazenamento ====================
std::vector<Disk> readDisks(const Roots &roots)
{
    struct Mount { std::string point, type; };
    std::map<std::string, Mount> mounts;   // por "maior:menor" e também por "/dev/nome" (btrfs)
    Reader reader;
    Mount root;
    if (reader.read(roots.proc + "/self/mountinfo")) {
        std::string_view text = reader.text();
        while (!text.empty()) {
            // id pai maior:menor raiz ponto opções [extras] - tipo origem opções
            std::string_view line = nextLine(text);
            nextWord(line);
            nextWord(line);
            const std::string number(nextWord(line));
            nextWord(line);
            const std::string point = unescape(nextWord(line));
            const size_t dash = line.find(" - ");
            if (dash == std::string_view::npos)
                continue;
            line.remove_prefix(dash + 3);
            Mount m{point, std::string(nextWord(line))};
            const std::string source = unescape(nextWord(line));
            if (point == "/")
                root = m;
            // Montado em vários lugares: vale o caminho mais curto ("/" ganha de "/home" no btrfs)
            for (const std::string &key : {number, source}) {
                const auto it = mounts.find(key);
                if (it == mounts.end() || point.size() < it->second.point.size())
                    mounts[key] = m;
            }
        }
    }

    bool rootShown = false;
    const auto fill = [&](Volume &v) {
        struct statvfs fs{};
        if (::statvfs(v.mount.c_str(), &fs) != 0 || fs.f_blocks == 0)
            return;
        const auto unit = int64_t(fs.f_frsize);
        v.total = int64_t(fs.f_blocks) * unit;
        v.used = int64_t(fs.f_blocks - fs.f_bfree) * unit;
        v.free = int64_t(fs.f_bavail) * unit;   // sem a reserva do administrador, como no df
    };

    // Uma partição pode estar montada direto ou por cima de LUKS/LVM (holders)
    const auto describe = [&](const std::string &dir, const std::string &name) {
        Volume v;
        v.device = name;
        const int64_t sectors = readNumber(dir + "/size");
        v.size = sectors < 0 ? -1 : sectors * 512;
        std::vector<std::string> queue{dir};
        std::set<std::string> visited;
        while (!queue.empty() && v.mount.empty()) {
            const std::string at = queue.back();
            queue.pop_back();
            if (!visited.insert(at).second)
                continue;
            const std::string number = readLine(at + "/dev");
            const std::string node = "/dev/" + at.substr(at.rfind('/') + 1);
            if (reader.read(roots.run + "/udev/data/b" + number)) {
                std::string_view text = reader.text();
                while (!text.empty()) {
                    const std::string_view line = nextLine(text);
                    if (line.substr(0, 13) == "E:ID_FS_TYPE=")
                        v.type = unescape(line.substr(13));
                    else if (line.substr(0, 18) == "E:ID_FS_LABEL_ENC=")
                        v.label = unescape(line.substr(18));
                }
            }
            auto it = mounts.find(number);
            if (it == mounts.end())
                it = mounts.find(node);
            if (it != mounts.end()) {
                v.mount = it->second.point;
                v.type = it->second.type;
                rootShown = rootShown || v.mount == "/";
                fill(v);
            }
            for (const std::string &holder : entries(at + "/holders"))
                queue.push_back(roots.sys + "/block/" + holder);
        }
        return v;
    };

    std::vector<Disk> out;
    for (const std::string &name : entries(roots.sys + "/block")) {
        const std::string dir = roots.sys + "/block/" + name;
        if (::access((dir + "/device").c_str(), F_OK) != 0)
            continue;   // loop, zram, dm
        Disk d;
        d.device = name;
        const int64_t sectors = readNumber(dir + "/size");
        if (sectors == 0)
            continue;   // leitor de cartão vazio
        d.size = sectors < 0 ? -1 : sectors * 512;
        d.model = readLine(dir + "/device/model");
        if (d.model.empty())
            d.model = readLine(dir + "/device/name");   // cartões SD
        d.rotational = int(readNumber(dir + "/queue/rotational"));
        d.removable = readNumber(dir + "/removable") == 1;
        for (const std::string &part : entries(dir))
            if (exists(dir + "/" + part + "/partition"))
                d.volumes.push_back(describe(dir + "/" + part, part));
        if (d.volumes.empty()) {   // sistema de arquivos direto no disco, sem partições
            Volume v = describe(dir, name);
            if (!v.type.empty() || !v.mount.empty())
                d.volumes.push_back(std::move(v));
        }
        out.push_back(std::move(d));
    }
    // Sessão live: o "/" é uma camada temporária que não pertence a nenhum disco
    if (!rootShown && !root.point.empty()) {
        Volume v;
        v.mount = "/";
        v.type = root.type;
        fill(v);
        Disk d;
        d.volumes.push_back(std::move(v));
        out.push_back(std::move(d));
    }
    return out;
}

// ==================== Sistema ====================
std::string pciName(const std::string &idsFile, const std::string &vendor, const std::string &device)
{
    FILE *f = std::fopen(idsFile.c_str(), "re");
    if (!f)
        return {};
    // O arquivo tem mais de 1 MB: lido linha a linha, sem carregar tudo
    char line[512];
    std::string vendorName, result;
    while (std::fgets(line, sizeof line, f)) {
        const std::string_view text(line);
        if (vendorName.empty()) {
            if (text.size() > 6 && text.substr(0, 4) == vendor && text[4] == ' ')
                vendorName = trimmed(text.substr(4));
            continue;
        }
        if (text[0] == '#' || text[0] == '\n')
            continue;
        if (text[0] != '\t') {
            result = vendorName + " (" + vendor + ":" + device + ")";
            break;
        }
        if (text.size() > 6 && text[1] != '\t' && text.substr(1, 4) == device) {
            result = vendorName + " " + std::string(trimmed(text.substr(5)));
            break;
        }
    }
    std::fclose(f);
    return result;
}

SystemInfo readSystem(const Roots &roots)
{
    SystemInfo s;
    Reader reader;
    if (reader.read("/etc/os-release") || reader.read("/usr/lib/os-release")) {
        std::string_view text = reader.text();
        while (!text.empty()) {
            std::string_view line = nextLine(text);
            if (line.substr(0, 12) != "PRETTY_NAME=")
                continue;
            line.remove_prefix(12);
            if (line.size() >= 2 && (line.front() == '"' || line.front() == '\''))
                line = line.substr(1, line.size() - 2);
            s.distribution = line;
        }
    }
    utsname u{};
    if (::uname(&u) == 0) {
        s.kernel = std::string(u.sysname) + " " + u.release;
        s.architecture = u.machine;
        s.hostname = u.nodename;
    }
    if (reader.read(roots.proc + "/cpuinfo")) {
        std::string_view text = reader.text();
        std::set<std::pair<std::string, std::string>> cores;
        std::string physical;
        int threads = 0;
        while (!text.empty()) {
            const std::string_view line = nextLine(text);
            const size_t colon = line.find(':');
            if (colon == std::string_view::npos)
                continue;
            const std::string_view key = trimmed(line.substr(0, colon));
            const std::string value(trimmed(line.substr(colon + 1)));
            if (key == "processor") ++threads;
            else if (key == "model name" && s.processor.empty()) s.processor = value;
            else if (key == "physical id") physical = value;
            else if (key == "core id") cores.emplace(physical, value);
        }
        if (threads > 0)
            s.threads = threads;
        if (!cores.empty())
            s.cores = int(cores.size());
    }
    const std::string dmi = roots.sys + "/class/dmi/id/";
    const std::string vendor = readLine(dmi + "sys_vendor");
    const std::string product = readLine(dmi + "product_name");
    s.computer = std::string(trimmed(vendor + " " + product));
    s.firmware = readLine(dmi + "bios_version");
    for (const std::string &dir : gpuDirs(roots))
        s.gpus.push_back(gpuName(dir));
    return s;
}
