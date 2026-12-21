// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "reader.h"

#include <QHash>
#include <QString>
#include <vector>

// Um processo é identificado por PID + instante de início: o PID sozinho pode ser reutilizado
struct ProcessKey
{
    int pid = 0;
    quint64 start = 0;
    bool operator==(const ProcessKey &o) const { return pid == o.pid && start == o.start; }
};
inline size_t qHash(const ProcessKey &k, size_t seed = 0) { return qHashMulti(seed, k.pid, k.start); }

struct ProcessInfo
{
    ProcessKey key;
    uint uid = 0;
    bool kernel = false;
    QString name;
    QString user;
    QString appId;        // vazio quando o aplicativo não pode ser identificado com segurança
    QString appName;
    double cpu = -1;      // % do total do processador
    qint64 rss = -1;      // bytes; -1 = indisponível (sem permissão, ou ainda não lido)
    qint64 pss = -1;
    qint64 uss = -1;
};

struct ProcStat
{
    std::string_view comm;
    char state = '?';
    int ppid = 0;
    unsigned flags = 0;
    uint64_t ticks = 0;   // utime + stime
    uint64_t start = 0;
    int64_t rssPages = 0;
};

bool parseProcStat(std::string_view text, ProcStat &out);
bool parseSmapsRollup(std::string_view text, qint64 &pss, qint64 &uss);

// Aplicativo a que o processo pertence, pelo cgroup que o ambiente gráfico criou para ele
// (convenção do systemd: app[-iniciador]-<ID>-<número>.scope e app[-iniciador]-<ID>[@...].service).
// Nomes e parentesco de processos não são usados: não são prova confiável.
QString appIdFromCgroup(std::string_view text);

class ProcessScanner
{
public:
    explicit ProcessScanner(Roots roots);
    ~ProcessScanner();
    ProcessScanner(const ProcessScanner &) = delete;
    ProcessScanner &operator=(const ProcessScanner &) = delete;

    // detailed: PSS e USS também. Cada leitura percorre toda a memória do processo, então depois
    // da primeira passada elas são renovadas aos poucos, até budgetMs por ciclo.
    std::vector<ProcessInfo> scan(int64_t nowMs, bool detailed, int budgetMs = 3);
    void restart();

private:
    struct Entry
    {
        ProcessInfo info;
        uint64_t ticks = 0;
        int64_t detailAt = 0;
        unsigned round = 0;
    };

    void identify(Entry &entry, std::string_view comm, const char *dir);
    void readDetail(Entry &entry, int64_t nowMs);
    QString userName(uint uid);
    QString appName(const QString &id);

    Roots m_roots;
    Reader m_reader;
    int m_proc = -1;
    QHash<int, Entry> m_entries;
    QHash<uint, QString> m_users;
    QHash<QString, QString> m_apps;
    int64_t m_last = 0;
    unsigned m_round = 0;
    const long m_pageSize;
    const long m_ticksPerSecond;
    const long m_cpus;
};

enum class EndResult { Sent, Gone, Changed, Denied, Failed };

// Pede o encerramento (SIGTERM) ou força (SIGKILL). Usa pidfd: o sinal vai para o processo
// conferido, mesmo que o PID seja reutilizado no meio da operação.
EndResult endProcess(const ProcessKey &key, bool force);
