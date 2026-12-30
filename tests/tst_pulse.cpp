// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "app/format.h"
#include "app/processmodel.h"
#include "core/basics.h"
#include "core/hardware.h"
#include "core/processes.h"

#include <QAbstractItemModelTester>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include <csignal>
#include <cstring>
#include <sys/mman.h>
#include <sys/resource.h>
#include <sys/statvfs.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace Qt::StringLiterals;

namespace {

// Árvore falsa de /proc, /sys e /run
struct Tree
{
    QTemporaryDir dir;
    Roots roots{(dir.path() + "/proc").toStdString(), (dir.path() + "/sys").toStdString(), (dir.path() + "/run").toStdString()};
    void put(const QString &path, const QByteArray &data)
    {
        const QString full = dir.path() + u'/' + path;
        QDir().mkpath(QFileInfo(full).path());
        QFile f(full);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(data);
    }
};

// Processo filho que executa work() e espera ser encerrado
template<typename F> pid_t child(F work)
{
    int fds[2];
    if (::pipe(fds) != 0)
        return -1;
    const pid_t pid = ::fork();
    if (pid == 0) {
        ::signal(SIGTERM, SIG_DFL);   // o QtTest instala um tratador próprio
        ::close(fds[0]);
        work();
        if (::write(fds[1], "x", 1) != 1)
            ::_exit(1);
        for (;;)
            ::pause();
    }
    ::close(fds[1]);
    char c;
    const bool ok = ::read(fds[0], &c, 1) == 1;
    ::close(fds[0]);
    return ok ? pid : -1;
}

const ProcessInfo *find(const std::vector<ProcessInfo> &list, int pid)
{
    for (const ProcessInfo &p : list)
        if (p.key.pid == pid)
            return &p;
    return nullptr;
}

ProcessInfo fake(int pid, const QString &name, double cpu, qint64 rss, const QString &app = {})
{
    ProcessInfo p;
    p.key = {pid, quint64(pid) * 10};
    p.name = name;
    p.user = u"ana"_s;
    p.uid = ::geteuid();
    p.cpu = cpu;
    p.rss = rss;
    p.appId = app;
    p.appName = app;
    return p;
}

QStringList names(const ProcessModel &m)
{
    QStringList out;
    for (int i = 0; i < m.rowCount(); ++i)
        out << m.data(m.index(i), ProcessModel::NameRole).toString();
    return out;
}

} // namespace

class TestPulse : public QObject
{
    Q_OBJECT
private slots:
    // ---------- Leitura ----------
    void statWithStrangeName()
    {
        ProcStat s;
        QVERIFY(parseProcStat("42 (a) b (c)) S 7 42 42 0 -1 4194304 1 2 3 4 150 50 9 9 20 0 1 0 98765 1000 321 18446744073709551615 1", s));
        QCOMPARE(QByteArray(s.comm.data(), qsizetype(s.comm.size())), "a) b (c)"_ba);
        QCOMPARE(s.ppid, 7);
        QCOMPARE(s.ticks, 200u);
        QCOMPARE(s.start, 98765u);
        QCOMPARE(s.rssPages, 321);
        QVERIFY(!parseProcStat("42 (x) S 7", s));
        QVERIFY(!parseProcStat("", s));
    }

    void smapsRollup()
    {
        qint64 pss = 0, uss = 0;
        QVERIFY(parseSmapsRollup("0-1 ---p 0 0:0 0 [rollup]\nRss: 900 kB\nPss: 500 kB\nPss_Anon: 7 kB\nShared_Clean: 1 kB\n"
                                 "Private_Clean: 100 kB\nPrivate_Dirty: 200 kB\n", pss, uss));
        QCOMPARE(pss, 500 * 1024);
        QCOMPARE(uss, 300 * 1024);
        QVERIFY(!parseSmapsRollup("", pss, uss));
    }

    void applicationFromCgroup_data()
    {
        QTest::addColumn<QByteArray>("text");
        QTest::addColumn<QString>("id");
        const QByteArray base = "0::/user.slice/user-1000.slice/user@1000.service/app.slice/";
        QTest::newRow("serviço") << base + "app-firefox@a1b2.service\n" << u"firefox"_s;
        QTest::newRow("escopo") << base + "app-org.kde.konsole-4312.scope\n" << u"org.kde.konsole"_s;
        QTest::newRow("dentro do escopo") << base + "app-org.kde.konsole-4312.scope/tab(4400).scope\n" << u"org.kde.konsole"_s;
        QTest::newRow("iniciador") << base + "app-flatpak-org.mozilla.firefox-987.scope\n" << u"org.mozilla.firefox"_s;
        QTest::newRow("hífen escapado") << base + "app-virt\\x2dmanager@x.service\n" << u"virt-manager"_s;
        QTest::newRow("autostart") << base + "app-pulse@autostart.service\n" << u"pulse"_s;
        QTest::newRow("serviço do sistema") << "0::/system.slice/cups.service\n"_ba << QString();
        QTest::newRow("sessão") << "0::/user.slice/user-1000.slice/session-2.scope\n"_ba << QString();
        QTest::newRow("app.slice só") << base << QString();
        QTest::newRow("cgroup v1") << "1:name=systemd:/app-x-1.scope\n"_ba << QString();
    }
    void applicationFromCgroup()
    {
        QFETCH(QByteArray, text);
        QFETCH(QString, id);
        QCOMPARE(appIdFromCgroup({text.data(), size_t(text.size())}), id);
    }

    void basicsFromTree()
    {
        Tree t;
        t.put(u"proc/meminfo"_s, "MemTotal: 8000 kB\nMemFree: 1000 kB\nMemAvailable: 5000 kB\nBuffers: 100 kB\nCached: 2000 kB\n"
                                 "SReclaimable: 300 kB\nSwapTotal: 4000 kB\nSwapFree: 3000 kB\n");
        t.put(u"proc/uptime"_s, "12345.67 1.0\n");
        t.put(u"sys/block/sda/device/x"_s, "");
        t.put(u"sys/class/net/eth0/device/x"_s, "");
        t.put(u"sys/class/net/tun0/mtu"_s, "1500");
        const QByteArray net = "Inter-| Receive | Transmit\n face |bytes\n";
        t.put(u"proc/stat"_s, "cpu 100 0 100 800 0 0 0 0 0 0\ncpu0 50 0 50 400 0 0 0 0 0 0\ncpu1 50 0 50 400 0 0 0 0 0 0\nintr 1\n");
        t.put(u"proc/diskstats"_s, "8 0 sda 1 0 1000 0 1 0 2000 0 0 0 0\n8 1 sda1 1 0 1000 0 1 0 2000 0 0 0 0\n");
        t.put(u"proc/net/dev"_s, net + "  lo: 5 0 0 0 0 0 0 0 5 0\neth0: 1000 1 0 0 0 0 0 0 500 1\ntun0: 1000 1 0 0 0 0 0 0 500 1\n");
        BasicSampler s(t.roots);
        Basics b = s.sample(1000);
        QCOMPARE(b.cpu, -1.0);        // ainda não há com o que comparar: indisponível, não zero
        QCOMPARE(b.diskIn, -1.0);
        QCOMPARE(b.netIn, -1.0);
        QCOMPARE(b.memory.available, 5000 * 1024);
        QCOMPARE(b.memory.cached, 2400 * 1024);
        QCOMPARE(b.uptime, 12345);

        // 2 s depois: cpu0 100% ocupado, cpu1 parado (parte em iowait)
        t.put(u"proc/stat"_s, "cpu 200 0 200 900 100 0 0 0 0 0\ncpu0 150 0 150 400 0 0 0 0 0 0\ncpu1 50 0 50 500 100 0 0 0 0 0\nintr 1\n");
        t.put(u"proc/diskstats"_s, "8 0 sda 1 0 5000 0 1 0 4000 0 0 0 0\n8 1 sda1 1 0 5000 0 1 0 4000 0 0 0 0\n");
        t.put(u"proc/net/dev"_s, net + "  lo: 9 0 0 0 0 0 0 0 9 0\neth0: 3000 1 0 0 0 0 0 0 1500 1\ntun0: 3000 1 0 0 0 0 0 0 1500 1\n");
        b = s.sample(3000);
        QCOMPARE(b.cpu, 50.0);
        QCOMPARE(b.cores, (std::vector<double>{100.0, 0.0}));
        QCOMPARE(b.disks.size(), 1u);              // a partição não conta em dobro
        QCOMPARE(b.diskIn, 4000 * 512 / 2.0);
        QCOMPARE(b.diskOut, 2000 * 512 / 2.0);
        QCOMPARE(b.networks.size(), 1u);           // lo e VPN não contam
        QCOMPARE(b.netIn, 1000.0);
        QCOMPARE(b.netOut, 500.0);

        s.restart();                               // depois de uma pausa
        QCOMPARE(s.sample(9000).cpu, -1.0);
    }

    void nothingReadable()
    {
        Tree t;
        BasicSampler s(t.roots);
        s.sample(1000);
        const Basics b = s.sample(2000);
        QCOMPARE(b.cpu, -1.0);
        QVERIFY(!b.memory.valid());
        QCOMPARE(b.uptime, -1);
        std::vector<GpuInfo> g;
        std::vector<Temperature> c;
        Sensors(t.roots).sample(1000, g, c);
        QVERIFY(g.empty() && c.empty());
        QVERIFY(readDisks(t.roots).empty());
        QCOMPARE(Format::percent(-1), u"—"_s);
        QCOMPARE(Format::bytes(-1), u"—"_s);
    }

    void sensors()
    {
        Tree t;
        const QString h = u"sys/class/hwmon/"_s, d = u"sys/class/drm/"_s;
        t.put(h + "hwmon0/name", "coretemp\n");
        t.put(h + "hwmon0/temp1_input", "52000\n");
        t.put(h + "hwmon0/temp1_label", "Package id 0\n");
        t.put(h + "hwmon0/temp2_input", "51000\n");
        t.put(h + "hwmon0/temp2_label", "Core 0\n");
        t.put(h + "hwmon1/name", "dell_smm\n");
        t.put(h + "hwmon1/temp1_input", "50000\n");
        t.put(h + "hwmon2/name", "iwlwifi_1\n");
        t.put(h + "hwmon2/temp1_input", "");
        t.put(d + "card0/device/gpu_busy_percent", "37\n");
        t.put(d + "card0/device/mem_info_vram_used", "1000\n");
        t.put(d + "card0/device/mem_info_vram_total", "4000\n");
        t.put(d + "card0-HDMI-A-1/status", "connected\n");
        t.put(d + "card1/gt/gt0/rc6_residency_ms", "5000\n");
        t.put(d + "card2/device/gpu_busy_percent", "99\n");
        t.put(d + "card2/device/power/runtime_status", "suspended\n");
        Sensors s(t.roots);
        std::vector<GpuInfo> g;
        std::vector<Temperature> c;
        s.sample(1000, g, c);
        QCOMPARE(c.size(), 2u);                    // sem os núcleos repetidos e sem o dell_smm
        QCOMPARE(c[0].celsius, 52.0);
        QVERIFY(!c[1].valid());                    // sensor sem resposta
        QCOMPARE(g.size(), 3u);
        QCOMPARE(g[0].busy, 37.0);
        QCOMPARE(g[0].vramTotal, 4000);
        QCOMPARE(g[1].busy, -1.0);
        QVERIFY(g[2].asleep && g[2].busy < 0);     // não acorda a placa
        t.put(d + "card1/gt/gt0/rc6_residency_ms", "6500\n");
        s.sample(3000, g, c);
        QCOMPARE(g[1].busy, 25.0);                 // 1,5 s de repouso em 2 s
        QVERIFY(g[1].estimated);
    }

    void storage()
    {
        Tree t;
        const QString b = u"sys/block/"_s;
        const QByteArray here = t.dir.path().toUtf8();
        t.put(b + "loop0/size", "10");
        t.put(b + "dm-0/dev", "253:0\n");
        t.put(b + "sda/device/model", "Disco X  \n");
        t.put(b + "sda/size", "2000\n");
        t.put(b + "sda/queue/rotational", "1\n");
        t.put(b + "sda/sda1/partition", "1\n");
        t.put(b + "sda/sda1/size", "100\n");
        t.put(b + "sda/sda1/dev", "8:1\n");
        t.put(b + "sda/sda2/partition", "2\n");
        t.put(b + "sda/sda2/size", "1000\n");
        t.put(b + "sda/sda2/dev", "8:2\n");
        t.put(b + "sda/sda2/holders/dm-0/x", "");
        t.put(u"run/udev/data/b8:1"_s, "E:ID_FS_TYPE=vfat\nE:ID_FS_LABEL_ENC=MEU\\x20PEN\n");
        t.put(u"run/udev/data/b8:2"_s, "E:ID_FS_TYPE=crypto_LUKS\n");
        t.put(u"proc/self/mountinfo"_s, "28 1 253:0 / " + here + " rw - ext4 /dev/mapper/raiz rw\n");
        const std::vector<Disk> disks = readDisks(t.roots);
        QCOMPARE(disks.size(), 1u);
        QCOMPARE(disks[0].model, std::string("Disco X"));
        QCOMPARE(disks[0].size, 2000 * 512);
        QCOMPARE(disks[0].volumes.size(), 2u);
        QCOMPARE(disks[0].volumes[0].label, std::string("MEU PEN"));
        QVERIFY(disks[0].volumes[0].mount.empty());
        const Volume &v = disks[0].volumes[1];     // LUKS: montado por cima
        QCOMPARE(v.mount, here.toStdString());
        struct statvfs fs{};
        QCOMPARE(::statvfs(here.constData(), &fs), 0);
        QCOMPARE(v.total, qint64(fs.f_blocks) * qint64(fs.f_frsize));
    }

    // ---------- Precisão, com processos reais ----------
    void cpuOfRealProcess()
    {
        if (qEnvironmentVariableIsSet("PULSE_SKIP_TIMING"))
            QSKIP("Medição de tempo dispensada: depende de a máquina não estar sobrecarregada");
        const pid_t pid = child([] {});
        QVERIFY(pid > 0);
        const pid_t busy = ::fork();
        if (busy == 0)
            for (volatile unsigned i = 0;; i = i + 1) { }
        ProcessScanner s({});
        s.scan(monotonicMs(), false);
        rusage before{}, after{};
        QTest::qWait(2000);
        const std::vector<ProcessInfo> list = s.scan(monotonicMs(), false);
        const ProcessInfo *b = find(list, busy), *idle = find(list, pid);
        QVERIFY(b && idle);
        const double oneCore = 100.0 / double(::sysconf(_SC_NPROCESSORS_ONLN));
        // Com a máquina ocupada o processo não ganha um núcleo inteiro: compara com o que o kernel cobrou
        ::kill(busy, SIGKILL);
        ::getrusage(RUSAGE_CHILDREN, &before);
        ::waitpid(busy, nullptr, 0);
        ::getrusage(RUSAGE_CHILDREN, &after);
        const double charged = double(after.ru_utime.tv_sec - before.ru_utime.tv_sec) + double(after.ru_utime.tv_usec - before.ru_utime.tv_usec) / 1e6;
        qInfo("CPU medida: %.1f%% (um núcleo = %.1f%%; kernel cobrou %.2f s em ~2 s)", b->cpu, oneCore, charged);
        QVERIFY(qAbs(b->cpu - oneCore * qMin(1.0, charged / 2.0)) < oneCore * 0.08);
        QCOMPARE(idle->cpu, 0.0);
        ::kill(pid, SIGKILL);
        ::waitpid(pid, nullptr, 0);
    }

    void memoryOfRealProcess()
    {
        constexpr size_t size = 64 << 20;
        // 64 MiB compartilhados com o filho e 64 MiB só dele
        void *shared = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);
        std::memset(shared, 1, size);
        const pid_t pid = child([&] {
            void *own = ::mmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
            std::memset(own, 2, size);
            for (size_t i = 0; i < size; i += 4096)
                static_cast<volatile char *>(shared)[i] = 3;
        });
        QVERIFY(pid > 0);
        ProcessScanner s({});
        const std::vector<ProcessInfo> list = s.scan(monotonicMs(), true);
        const ProcessInfo *p = find(list, pid);
        QVERIFY(p);
        const double mib = 1 << 20;
        qInfo("RSS %.1f, PSS %.1f, USS %.1f MiB (esperado: ~128, ~96 e ~64, mais o próprio programa)", p->rss / mib, p->pss / mib, p->uss / mib);
        QVERIFY(p->rss / mib > 127 && p->rss / mib < 150);
        QVERIFY(p->pss / mib > 95 && p->pss / mib < 106);
        QVERIFY(p->uss / mib > 63 && p->uss / mib < 70);
        ::kill(pid, SIGKILL);
        ::waitpid(pid, nullptr, 0);
        ::munmap(shared, size);
    }

    // ---------- Encerramento ----------
    void endRealProcess()
    {
        const pid_t pid = child([] {});
        ProcessScanner s({});
        const std::vector<ProcessInfo> list = s.scan(monotonicMs(), false);
        const ProcessInfo *p = find(list, pid);
        QVERIFY(p);
        // Mesmo PID, outro início: é como se o PID tivesse sido reutilizado. Não pode ser tocado
        QCOMPARE(endProcess({pid, p->key.start + 1}, true), EndResult::Changed);
        QTest::qWait(50);
        QCOMPARE(::waitpid(pid, nullptr, WNOHANG), 0);
        int status = 0;
        QCOMPARE(endProcess(p->key, false), EndResult::Sent);
        QCOMPARE(::waitpid(pid, &status, 0), pid);
        QVERIFY(WIFSIGNALED(status) && WTERMSIG(status) == SIGTERM);
        QCOMPARE(endProcess(p->key, false), EndResult::Gone);
    }

    void forceStubbornProcess()
    {
        const pid_t pid = child([] { ::signal(SIGTERM, SIG_IGN); });
        ProcessScanner s({});
        const std::vector<ProcessInfo> list = s.scan(monotonicMs(), false);
        const ProcessKey key = find(list, pid)->key;
        QCOMPARE(endProcess(key, false), EndResult::Sent);
        QTest::qWait(50);
        QCOMPARE(::waitpid(pid, nullptr, WNOHANG), 0);
        QCOMPARE(endProcess(key, true), EndResult::Sent);
        QCOMPARE(::waitpid(pid, nullptr, 0), pid);
    }

    void refuseOtherUsers()
    {
        QCOMPARE(endProcess({1, 0}, true), EndResult::Denied);
        if (::geteuid() == 0)
            QSKIP("Executado como root: não há processo proibido");
        ProcessScanner s({});
        for (const ProcessInfo &p : s.scan(monotonicMs(), true)) {
            if (p.uid == ::geteuid() || p.kernel || p.key.pid == 1)
                continue;
            QCOMPARE(p.pss, -1);                                // sem permissão: indisponível
            ::kill(p.key.pid, 0);
            QCOMPARE(errno, EPERM);
            // Sinal 0 acima provou que é proibido; o pedido real tem de voltar como negado
            QCOMPARE(endProcess(p.key, false), EndResult::Denied);
            return;
        }
        QSKIP("Nenhum processo de outro usuário visível");
    }

    // ---------- Lista ----------
    void incrementalList()
    {
        ProcessModel m;
        QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
        QSignalSpy reset(&m, &QAbstractItemModel::modelReset), changed(&m, &QAbstractItemModel::dataChanged),
            inserted(&m, &QAbstractItemModel::rowsInserted), removed(&m, &QAbstractItemModel::rowsRemoved);
        const qint64 mib = 1 << 20;
        std::vector<ProcessInfo> list{fake(1, u"a"_s, 1, 10 * mib), fake(2, u"b"_s, 5, 20 * mib), fake(3, u"c"_s, 3, 30 * mib)};
        m.update(list);
        QCOMPARE(names(m), (QStringList{u"b"_s, u"c"_s, u"a"_s}));
        QCOMPARE(inserted.size(), 1);
        // Nada visível mudou: nenhum aviso
        list[0].cpu = 1.001;
        list[0].rss += 100;
        m.update(list);
        QCOMPARE(changed.size(), 0);
        // Só uma linha mudou
        list[2].cpu = 3.5;
        m.update(list);
        QCOMPARE(changed.size(), 1);
        QCOMPARE(changed[0][0].toModelIndex().row(), 1);
        QCOMPARE(changed[0][1].toModelIndex().row(), 1);
        // A seleção segue o processo quando a ordem muda
        m.select(0);
        QCOMPARE(m.selection().value(u"pid"_s).toInt(), 2);
        list[1].cpu = 0;
        m.update(list);
        QCOMPARE(m.selectedRow(), 2);
        // O selecionado terminou, e outro processo com o mesmo PID nasceu
        list[1].key.start += 1;
        m.update(list);
        QVERIFY(m.selection().isEmpty());
        list.pop_back();
        m.update(list);
        QCOMPARE(removed.size(), 1);
        QCOMPARE(reset.size(), 0);
    }

    void showOneProcess()
    {
        ProcessModel m;
        QSignalSpy revealed(&m, &ProcessModel::revealed);
        std::vector<ProcessInfo> list{fake(1, u"a"_s, 9, 100), fake(2, u"b"_s, 5, 100, u"app"_s), fake(3, u"c"_s, 3, 100, u"app"_s)};
        m.show(2);
        QVERIFY(m.selection().isEmpty());
        m.update(list);
        QCOMPARE(m.selection().value(u"pid"_s).toInt(), 2);
        QCOMPARE(revealed.size(), 1);
        QCOMPARE(revealed.at(0).at(0).toInt(), 1);
        // A CPU medida na segunda leitura muda a ordem: a linha é mostrada de novo, e só mais essa vez
        list[1].cpu = 50;
        m.update(list);
        m.update(list);
        QCOMPARE(revealed.size(), 2);
        QCOMPARE(revealed.at(1).at(0).toInt(), 0);
        // Dentro de um grupo
        ProcessModel grouped;
        grouped.setOptions(ProcessModel::Rss, true, false);
        grouped.show(3);
        grouped.update(list);
        QCOMPARE(names(grouped), (QStringList{u"app"_s, u"b"_s, u"c"_s, u"a"_s}));
        QCOMPARE(grouped.selectedRow(), 2);
        // Terminou antes de a lista chegar
        ProcessModel gone;
        gone.show(77);
        gone.update(list);
        QVERIFY(gone.selection().isEmpty());
        QCOMPARE(gone.selectedRow(), -1);
    }

    void groupsAndSearch()
    {
        ProcessModel m;
        QAbstractItemModelTester tester(&m, QAbstractItemModelTester::FailureReportingMode::QtTest);
        m.setOptions(ProcessModel::Rss, true, false);
        ProcessInfo kernel = fake(9, u"kworker"_s, 0, 0);
        kernel.kernel = true;
        m.update({fake(1, u"web"_s, 1, 100, u"navegador"_s), fake(2, u"aba"_s, 2, 200, u"navegador"_s), fake(3, u"bash"_s, 0, 50), kernel});
        QCOMPARE(names(m), (QStringList{u"navegador"_s, u"bash"_s}));
        QCOMPARE(m.data(m.index(0), ProcessModel::MemoryRole).toString(), Format::bytes(300));
        m.toggleGroup(0);
        QCOMPARE(names(m), (QStringList{u"navegador"_s, u"aba"_s, u"web"_s, u"bash"_s}));
        m.select(0);
        QCOMPARE(m.selection().value(u"count"_s).toInt(), 2);
        m.setSearch(u"BASH"_s);
        QCOMPARE(names(m), QStringList{u"bash"_s});
        m.setSearch({});
        m.setOptions(ProcessModel::Pss, false, true);
        QCOMPARE(m.rowCount(), 4);
        QCOMPARE(m.data(m.index(0), ProcessModel::MemoryRole).toString(), u"—"_s);   // PSS não lido
    }

    void sizes()
    {
        QCOMPARE(Format::bytesStep(1024.0 * 1024), 2000010);
        QVERIFY(Format::bytes(1024.0 * 1024 * 1.5).endsWith(u" MiB"_s));
        QVERIFY(Format::bytes(1024.0 * 1024 - 1).endsWith(u"MiB"_s));   // não "1024 KiB"
    }
};

QTEST_GUILESS_MAIN(TestPulse)
#include "tst_pulse.moc"
