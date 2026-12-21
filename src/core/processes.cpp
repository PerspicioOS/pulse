// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "processes.h"

#include <QByteArray>
#include <QFile>
#include <QLocale>
#include <QStandardPaths>

#include <algorithm>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <dirent.h>
#include <fcntl.h>
#include <poll.h>
#include <pwd.h>
#include <sys/syscall.h>
#include <unistd.h>

#ifndef SYS_pidfd_send_signal
#define SYS_pidfd_send_signal 424
#endif
#ifndef SYS_pidfd_open
#define SYS_pidfd_open 434
#endif

bool parseProcStat(std::string_view text, ProcStat &out)
{
    // O nome pode conter espaços e parênteses: vale o último ')'
    const size_t open = text.find('(');
    const size_t close = text.rfind(')');
    if (open == std::string_view::npos || close == std::string_view::npos || close < open)
        return false;
    out.comm = text.substr(open + 1, close - open - 1);
    text.remove_prefix(close + 1);
    uint64_t utime = 0, stime = 0;
    bool ok = true;
    for (int field = 3; field <= 24 && ok; ++field) {
        const std::string_view word = nextWord(text);
        switch (field) {
        case 3: ok = !word.empty(); if (ok) out.state = word[0]; break;
        case 4: ok = toNumber(word, out.ppid); break;
        case 9: ok = toNumber(word, out.flags); break;
        case 14: ok = toNumber(word, utime); break;
        case 15: ok = toNumber(word, stime); break;
        case 22: ok = toNumber(word, out.start); break;
        case 24: ok = toNumber(word, out.rssPages); break;
        default: ok = !word.empty();
        }
    }
    out.ticks = utime + stime;
    return ok;
}

bool parseSmapsRollup(std::string_view text, qint64 &pss, qint64 &uss)
{
    pss = -1;
    qint64 priv = -1;
    nextLine(text);
    while (!text.empty()) {
        std::string_view line = nextLine(text);
        const std::string_view key = nextWord(line);
        qint64 kib = 0;
        if (key != "Pss:" && key != "Private_Clean:" && key != "Private_Dirty:")
            continue;
        if (!toNumber(nextWord(line), kib))
            return false;
        if (key == "Pss:")
            pss = kib * 1024;
        else
            priv = qMax<qint64>(priv, 0) + kib * 1024;
    }
    uss = priv;
    return pss >= 0 && uss >= 0;
}

static QString unescapeUnit(std::string_view s)
{
    QByteArray out;
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned code = 0;
        if (s[i] == '\\' && i + 3 < s.size() && s[i + 1] == 'x' && toNumber(s.substr(i + 2, 2), code, 16)) {
            out += char(code);
            i += 3;
        } else {
            out += s[i];
        }
    }
    return QString::fromUtf8(out);
}

QString appIdFromCgroup(std::string_view text)
{
    std::string_view path;
    while (!text.empty()) {
        const std::string_view line = nextLine(text);
        if (line.substr(0, 3) == "0::")   // cgroup v2
            path = line.substr(3);
    }
    QString found;
    while (!path.empty()) {
        const size_t slash = path.find('/');
        std::string_view unit = path.substr(0, slash);
        path.remove_prefix(slash == std::string_view::npos ? path.size() : slash + 1);
        if (unit.substr(0, 4) != "app-")
            continue;
        const size_t dot = unit.rfind('.');
        if (dot == std::string_view::npos)
            continue;
        const std::string_view type = unit.substr(dot);
        std::string_view id = unit.substr(4, dot - 4);
        if (type == ".scope") {
            const size_t dash = id.rfind('-');   // número aleatório no fim
            if (dash == std::string_view::npos)
                continue;
            id = id.substr(0, dash);
        } else if (type == ".service") {
            id = id.substr(0, id.find('@'));
        } else {
            continue;   // .slice
        }
        // Os hifens do próprio ID vêm escapados (\x2d): um hífen solto separa o iniciador
        const size_t dash = id.rfind('-');
        if (dash != std::string_view::npos)
            id.remove_prefix(dash + 1);
        if (!id.empty())
            found = unescapeUnit(id);
    }
    return found;
}

ProcessScanner::ProcessScanner(Roots roots)
    : m_roots(std::move(roots))
    , m_pageSize(::sysconf(_SC_PAGESIZE))
    , m_ticksPerSecond(::sysconf(_SC_CLK_TCK))
    , m_cpus(std::max(1L, ::sysconf(_SC_NPROCESSORS_ONLN)))
{
}

ProcessScanner::~ProcessScanner()
{
    if (m_proc >= 0)
        ::close(m_proc);
}

void ProcessScanner::restart()
{
    m_entries.clear();
    m_entries.squeeze();
    m_last = 0;
}

std::vector<ProcessInfo> ProcessScanner::scan(int64_t nowMs, bool detailed, int budgetMs)
{
    std::vector<ProcessInfo> out;
    if (m_proc < 0)
        m_proc = ::open(m_roots.proc.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    DIR *dir = m_proc >= 0 ? ::fdopendir(::openat(m_proc, ".", O_RDONLY | O_DIRECTORY | O_CLOEXEC)) : nullptr;
    if (!dir)
        return out;

    const double elapsedTicks = m_last > 0 ? double(nowMs - m_last) / 1000.0 * double(m_ticksPerSecond) * double(m_cpus) : 0;
    ++m_round;
    std::vector<Entry *> stale;   // candidatos a renovar PSS/USS
    char path[64];

    while (const dirent *d = ::readdir(dir)) {
        if (d->d_name[0] < '1' || d->d_name[0] > '9')
            continue;
        int pid = 0;
        if (!toNumber(std::string_view(d->d_name), pid))
            continue;
        std::snprintf(path, sizeof path, "%d/stat", pid);
        ProcStat st;
        if (!m_reader.read(m_proc, path) || !parseProcStat(m_reader.text(), st))
            continue;   // terminou enquanto a lista era lida

        Entry &e = m_entries[pid];
        const bool fresh = e.info.key.pid == 0 || e.info.key.start != st.start;
        if (fresh) {
            e = Entry{};
            e.info.key = {pid, st.start};
        }
        // Nascido depois da leitura anterior: todo o tempo de CPU dele é deste intervalo
        if (elapsedTicks > 0 && st.ticks >= e.ticks)
            e.info.cpu = std::min(100.0, 100.0 * double(st.ticks - e.ticks) / elapsedTicks);
        else
            e.info.cpu = -1;
        e.ticks = st.ticks;
        e.info.rss = st.rssPages * m_pageSize;
        e.info.kernel = st.flags & 0x00200000;   // PF_KTHREAD
        e.round = m_round;
        // Dono, nome e aplicativo quase nunca mudam (exec, setuid): conferidos a cada 8 ciclos
        if (fresh || (unsigned(pid) + m_round) % 8 == 0) {
            const std::string comm(st.comm);
            std::snprintf(path, sizeof path, "%d", pid);
            identify(e, comm, path);
        }
    }
    ::closedir(dir);

    for (auto it = m_entries.begin(); it != m_entries.end();)
        it = it->round == m_round ? std::next(it) : m_entries.erase(it);

    if (detailed) {
        for (Entry &e : m_entries) {
            if (e.info.kernel)
                continue;
            if (e.detailAt == 0)
                readDetail(e, nowMs);
            else if (nowMs - e.detailAt >= 10000)
                stale.push_back(&e);
        }
        std::sort(stale.begin(), stale.end(), [](const Entry *a, const Entry *b) { return a->detailAt < b->detailAt; });
        const int64_t limit = monotonicMs() + budgetMs;
        for (Entry *e : stale) {
            if (monotonicMs() >= limit)
                break;
            readDetail(*e, nowMs);
        }
    }

    out.reserve(size_t(m_entries.size()));
    for (const Entry &e : std::as_const(m_entries))
        out.push_back(e.info);
    m_last = nowMs;
    return out;
}

void ProcessScanner::identify(Entry &e, std::string_view comm, const char *dir)
{
    char path[80];
    QString name = QString::fromUtf8(comm.data(), qsizetype(comm.size()));
    // O kernel corta o nome em 15 letras: o resto vem da linha de comando, se combinar com ele
    if (comm.size() == 15 && !e.info.kernel) {
        std::snprintf(path, sizeof path, "%s/cmdline", dir);
        if (m_reader.read(m_proc, path)) {
            std::string_view program = m_reader.text();
            program = program.substr(0, program.find('\0'));
            program.remove_prefix(program.rfind('/') + 1);   // npos + 1 == 0
            if (program.size() < 64 && program.substr(0, 15) == comm)
                name = QString::fromUtf8(program.data(), qsizetype(program.size()));
        }
    }
    if (name != e.info.name)
        e.info.name = name;

    std::snprintf(path, sizeof path, "%s/status", dir);
    if (m_reader.read(m_proc, path)) {
        const std::string_view text = m_reader.text();
        const size_t at = text.find("\nUid:");
        if (at != std::string_view::npos) {
            std::string_view rest = text.substr(at + 5);
            nextWord(rest);                                   // real
            uint uid = 0;
            if (toNumber(nextWord(rest), uid)) {              // efetivo
                e.info.uid = uid;
                e.info.user = userName(uid);
            }
        }
    }
    if (e.info.kernel)
        return;
    std::snprintf(path, sizeof path, "%s/cgroup", dir);
    const QString app = m_reader.read(m_proc, path) ? appIdFromCgroup(m_reader.text()) : QString();
    if (app != e.info.appId) {
        e.info.appId = app;
        e.info.appName = app.isEmpty() ? QString() : appName(app);
    }
}

void ProcessScanner::readDetail(Entry &e, int64_t nowMs)
{
    char path[64];
    std::snprintf(path, sizeof path, "%d/smaps_rollup", e.info.key.pid);
    if (!m_reader.read(m_proc, path) || !parseSmapsRollup(m_reader.text(), e.info.pss, e.info.uss))
        e.info.pss = e.info.uss = -1;   // de outro usuário: o kernel não permite ler
    e.detailAt = std::max<int64_t>(nowMs, 1);
}

QString ProcessScanner::userName(uint uid)
{
    auto it = m_users.constFind(uid);
    if (it != m_users.constEnd())
        return *it;
    passwd pw{};
    passwd *found = nullptr;
    char buffer[4096];
    QString name = QString::number(uid);
    if (::getpwuid_r(uid, &pw, buffer, sizeof buffer, &found) == 0 && found)
        name = QString::fromLocal8Bit(pw.pw_name);
    return *m_users.insert(uid, name);
}

// Nome do arquivo .desktop do aplicativo; sem ele, mostra o próprio ID
QString ProcessScanner::appName(const QString &id)
{
    auto it = m_apps.constFind(id);
    if (it != m_apps.constEnd())
        return *it;
    QString name;
    const QString file = id.contains(u'/') ? QString()
        : QStandardPaths::locate(QStandardPaths::ApplicationsLocation, id + QStringLiteral(".desktop"));
    QFile f(file);
    if (!file.isEmpty() && f.open(QIODevice::ReadOnly)) {
        const QByteArray locale = QLocale::system().name().toUtf8();
        const QByteArray exact = "Name[" + locale + "]=";
        const QByteArray language = "Name[" + locale.left(locale.indexOf('_')) + "]=";
        int rank = 0;
        bool entry = false;
        while (!f.atEnd()) {
            const QByteArray line = f.readLine().trimmed();
            if (line.startsWith('[')) {
                if (entry)
                    break;
                entry = line == "[Desktop Entry]";
                continue;
            }
            const int now = line.startsWith(exact) ? 3 : line.startsWith(language) ? 2 : line.startsWith("Name=") ? 1 : 0;
            if (entry && now > rank) {
                rank = now;
                name = QString::fromUtf8(line.mid(line.indexOf('=') + 1).trimmed());
            }
        }
    }
    return *m_apps.insert(id, name.isEmpty() ? id : name);
}

EndResult endProcess(const ProcessKey &key, bool force)
{
    if (key.pid <= 1)
        return EndResult::Denied;
    const int fd = int(::syscall(SYS_pidfd_open, key.pid, 0));
    if (fd < 0)
        return errno == ESRCH ? EndResult::Gone : EndResult::Failed;

    // 1) O PID, agora preso pelo pidfd, ainda é o processo que a pessoa viu?
    Reader reader;
    ProcStat st;
    const bool same = reader.read("/proc/" + std::to_string(key.pid) + "/stat")
                      && parseProcStat(reader.text(), st) && st.start == key.start;
    // 2) O processo do pidfd continua vivo? Então o PID não foi trocado entre os dois passos
    pollfd p{fd, POLLIN, 0};
    const bool ended = ::poll(&p, 1, 0) != 0;

    EndResult result = EndResult::Sent;
    if (ended)
        result = EndResult::Gone;
    else if (!same)
        result = EndResult::Changed;
    else if (::syscall(SYS_pidfd_send_signal, fd, force ? SIGKILL : SIGTERM, nullptr, 0) != 0)
        result = errno == ESRCH ? EndResult::Gone : errno == EPERM ? EndResult::Denied : EndResult::Failed;
    ::close(fd);
    return result;
}
