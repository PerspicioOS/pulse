// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "processmodel.h"

#include "format.h"

#include <algorithm>
#include <unistd.h>

using namespace Qt::StringLiterals;

ProcessModel::ProcessModel(QObject *parent) : QAbstractListModel(parent), m_sortKey(u"cpu"_s) {}

int ProcessModel::rowCount(const QModelIndex &parent) const { return parent.isValid() ? 0 : int(m_rows.size()); }

QHash<int, QByteArray> ProcessModel::roleNames() const
{
    return {{NameRole, "name"}, {PidRole, "pid"}, {UserRole, "user"}, {CpuRole, "cpu"}, {MemoryRole, "memory"},
            {KindRole, "kind"}, {ExpandedRole, "expanded"}, {SelectedRole, "selected"}};
}

QVariant ProcessModel::data(const QModelIndex &index, int role) const
{
    if (index.row() < 0 || index.row() >= int(m_rows.size()))
        return {};
    const Row &r = m_rows[size_t(index.row())];
    switch (role) {
    case NameRole: return r.name;
    case PidRole: return r.kind == Group ? (r.count == 1 ? tr("1 processo") : tr("%1 processos").arg(r.count)) : QString::number(r.key.pid);
    case UserRole: return r.user;
    case CpuRole: return Format::percent(r.cpu);
    case MemoryRole: return Format::bytes(double(r.memory));
    case KindRole: return int(r.kind);
    case ExpandedRole: return r.expanded;
    case SelectedRole: return isSelected(r);
    }
    return {};
}

bool ProcessModel::Row::looksLike(const Row &o) const
{
    return sameIdentity(o) && cpuStep == o.cpuStep && memoryStep == o.memoryStep && count == o.count
        && expanded == o.expanded && name == o.name && user == o.user;
}

void ProcessModel::update(std::vector<ProcessInfo> processes)
{
    m_all = std::move(processes);
    m_ready = true;
    if (m_wanted > 0) {
        const auto found = std::find_if(m_all.cbegin(), m_all.cend(), [this](const ProcessInfo &p) { return p.key.pid == m_wanted; });
        if (found != m_all.cend()) {
            m_selected = found->key;
            m_selectedApp.clear();
            if (m_grouped && !found->appId.isEmpty())
                m_expanded.insert(found->appId);     // dentro do grupo, ele só aparece com o grupo aberto
            m_reveals = 2;                           // a ordem muda quando a segunda leitura mede a CPU
        }
        m_wanted = 0;
        rebuild();
        emit selectionChanged();
    } else {
        rebuild();
    }
    if (m_reveals > 0) {
        --m_reveals;
        if (const int row = selectedRow(); row >= 0)
            emit revealed(row);
    }
}

void ProcessModel::show(int pid) { m_wanted = pid; }

void ProcessModel::clear()
{
    m_all = {};
    m_ready = false;
    m_wanted = m_reveals = 0;
    apply({});
    m_rows.shrink_to_fit();
    clearSelection();
}

void ProcessModel::setOptions(Memory memory, bool grouped, bool kernel)
{
    if (memory == m_memory && grouped == m_grouped && kernel == m_kernel)
        return;
    m_memory = memory;
    m_grouped = grouped;
    m_kernel = kernel;
    if (m_ready)
        rebuild();
}

void ProcessModel::setSearch(const QString &text)
{
    if (text == m_search)
        return;
    m_search = text;
    rebuild();
}

void ProcessModel::sortBy(const QString &key)
{
    // Números começam pelo maior; textos, pela letra A
    m_descending = key == m_sortKey ? !m_descending : key == "cpu"_L1 || key == "memory"_L1;
    m_sortKey = key;
    rebuild();
}

qint64 ProcessModel::memoryOf(const ProcessInfo &p) const
{
    if (p.kernel)
        return -1;   // tarefas do kernel não têm memória própria
    return m_memory == Pss ? p.pss : m_memory == Uss ? p.uss : p.rss;
}

bool ProcessModel::less(const Row &a, const Row &b) const
{
    int c = 0;
    if (m_sortKey == "cpu"_L1)
        c = a.cpuStep < b.cpuStep ? -1 : a.cpuStep > b.cpuStep;
    else if (m_sortKey == "memory"_L1)
        c = a.memory < b.memory ? -1 : a.memory > b.memory;
    else if (m_sortKey == "user"_L1)
        c = a.user.compare(b.user);
    else if (m_sortKey == "name"_L1)
        c = a.name.compare(b.name, Qt::CaseInsensitive);
    if (c == 0 && m_sortKey != "pid"_L1) {
        // Empate: sempre a mesma ordem, para a lista não ficar pulando
        const int byName = a.name.compare(b.name, Qt::CaseInsensitive);
        return byName != 0 ? byName < 0 : a.key.pid < b.key.pid;
    }
    if (m_sortKey == "pid"_L1)
        c = a.key.pid < b.key.pid ? -1 : a.key.pid > b.key.pid;
    return m_descending ? c > 0 : c < 0;
}

void ProcessModel::rebuild()
{
    std::vector<Row> singles;
    singles.reserve(m_all.size());
    QHash<QString, std::vector<Row>> groups;
    int count = 0;
    for (const ProcessInfo &p : m_all) {
        if (p.kernel && !m_kernel)
            continue;
        ++count;
        if (!m_search.isEmpty() && !p.name.contains(m_search, Qt::CaseInsensitive)
            && !p.appName.contains(m_search, Qt::CaseInsensitive) && !p.user.contains(m_search, Qt::CaseInsensitive)
            && !QString::number(p.key.pid).contains(m_search))
            continue;
        Row r;
        r.key = p.key;
        r.name = p.name;
        r.user = p.user;
        r.cpu = p.cpu;
        r.memory = memoryOf(p);
        r.cpuStep = Format::percentStep(r.cpu);
        r.memoryStep = Format::bytesStep(double(r.memory));
        if (m_grouped && !p.appId.isEmpty()) {
            r.app = p.appId;
            groups[p.appId].push_back(std::move(r));
        } else {
            singles.push_back(std::move(r));
        }
    }

    const auto order = [this](const Row &a, const Row &b) { return less(a, b); };
    if (m_grouped) {
        QHash<QString, QString> names;
        for (const ProcessInfo &p : m_all)
            if (!p.appId.isEmpty())
                names.insert(p.appId, p.appName);
        for (auto it = groups.cbegin(); it != groups.cend(); ++it) {
            Row g;
            g.kind = Group;
            g.app = it.key();
            g.name = names.value(it.key());
            g.count = int(it->size());
            g.expanded = m_expanded.contains(it.key());
            g.user = it->front().user;
            for (const Row &r : *it) {
                if (r.cpu >= 0)
                    g.cpu = qMax(g.cpu, 0.0) + r.cpu;
                if (r.memory >= 0)
                    g.memory = qMax<qint64>(g.memory, 0) + r.memory;
                if (r.user != g.user)
                    g.user = u"—"_s;
            }
            g.cpuStep = Format::percentStep(g.cpu);
            g.memoryStep = Format::bytesStep(double(g.memory));
            singles.push_back(std::move(g));
        }
    }
    std::sort(singles.begin(), singles.end(), order);

    std::vector<Row> rows;
    if (m_expanded.isEmpty() || !m_grouped) {
        rows = std::move(singles);
    } else {
        for (Row &r : singles) {
            const bool open = r.kind == Group && r.expanded;
            const QString app = r.app;
            rows.push_back(std::move(r));
            if (!open)
                continue;
            std::vector<Row> &children = groups[app];
            std::sort(children.begin(), children.end(), order);
            for (Row &c : children) {
                c.kind = Child;
                rows.push_back(std::move(c));
            }
        }
    }
    apply(std::move(rows));
    m_count = count;
    emit viewChanged();

    // O processo selecionado terminou
    if ((m_selected.pid != 0 || !m_selectedApp.isEmpty()) && selectedProcesses().empty())
        clearSelection();
}

void ProcessModel::apply(std::vector<Row> rows)
{
    const int before = int(m_rows.size()), after = int(rows.size()), common = qMin(before, after);
    std::vector<std::pair<int, int>> changed;
    for (int i = 0; i < common; ++i) {
        if (m_rows[size_t(i)].looksLike(rows[size_t(i)]))
            continue;
        if (!changed.empty() && changed.back().second == i - 1)
            changed.back().second = i;
        else
            changed.emplace_back(i, i);
    }
    if (after < before) {
        beginRemoveRows({}, after, before - 1);
        m_rows = std::move(rows);
        endRemoveRows();
    } else if (after > before) {
        beginInsertRows({}, before, after - 1);
        m_rows = std::move(rows);
        endInsertRows();
    } else {
        m_rows = std::move(rows);
    }
    for (const auto &[first, last] : changed)
        emit dataChanged(index(first), index(last));
}

// ---------- Seleção: acompanha o processo, não a posição na lista ----------
bool ProcessModel::isSelected(const Row &r) const
{
    return r.kind == Group ? !m_selectedApp.isEmpty() && r.app == m_selectedApp : m_selected.pid != 0 && r.key == m_selected;
}

int ProcessModel::selectedRow() const
{
    for (size_t i = 0; i < m_rows.size(); ++i)
        if (isSelected(m_rows[i]))
            return int(i);
    return -1;
}

void ProcessModel::notifySelected()
{
    const int row = selectedRow();
    if (row >= 0)
        emit dataChanged(index(row), index(row), {SelectedRole});
}

void ProcessModel::select(int row)
{
    if (row < 0 || row >= int(m_rows.size()))
        return;
    const int old = selectedRow();
    const Row &r = m_rows[size_t(row)];
    m_selected = r.kind == Group ? ProcessKey{} : r.key;
    m_selectedApp = r.kind == Group ? r.app : QString();
    if (old >= 0)
        emit dataChanged(index(old), index(old), {SelectedRole});
    notifySelected();
    emit selectionChanged();
}

void ProcessModel::moveSelection(int delta)
{
    if (m_rows.empty())
        return;
    const int row = selectedRow();
    select(row < 0 ? 0 : qBound(0, row + delta, int(m_rows.size()) - 1));
}

void ProcessModel::clearSelection()
{
    if (m_selected.pid == 0 && m_selectedApp.isEmpty())
        return;
    const int old = selectedRow();
    m_selected = {};
    m_selectedApp.clear();
    if (old >= 0)
        emit dataChanged(index(old), index(old), {SelectedRole});
    emit selectionChanged();
}

void ProcessModel::toggleGroup(int row)
{
    if (row < 0 || row >= int(m_rows.size()) || m_rows[size_t(row)].kind != Group)
        return;
    const QString app = m_rows[size_t(row)].app;
    if (!m_expanded.remove(app))
        m_expanded.insert(app);
    rebuild();
}

std::vector<const ProcessInfo *> ProcessModel::selectedProcesses() const
{
    std::vector<const ProcessInfo *> out;
    for (const ProcessInfo &p : m_all)
        if (m_selectedApp.isEmpty() ? m_selected.pid != 0 && p.key == m_selected : p.appId == m_selectedApp)
            out.push_back(&p);
    return out;
}

QVariantMap ProcessModel::selection() const
{
    const auto list = selectedProcesses();
    if (list.empty())
        return {};
    const ProcessInfo &p = *list.front();
    const bool group = !m_selectedApp.isEmpty();
    const bool mine = std::all_of(list.begin(), list.end(), [](const ProcessInfo *q) { return q->uid == ::geteuid() && !q->kernel; });
    return {{u"name"_s, group ? p.appName : p.name}, {u"pid"_s, p.key.pid}, {u"user"_s, p.user}, {u"group"_s, group},
            {u"count"_s, int(list.size())}, {u"kernel"_s, p.kernel}, {u"allowed"_s, mine}};
}

// ---------- Encerramento ----------
QVariantMap ProcessModel::prepareEnd()
{
    m_ending.clear();
    QVariantMap info = selection();
    if (info.isEmpty())
        return info;
    static const QStringList session = {u"plasmashell"_s, u"kwin_wayland"_s, u"kwin_x11"_s, u"ksmserver"_s, u"plasma_session"_s,
                                        u"startplasma-wayland"_s, u"startplasma-x11"_s, u"systemd"_s, u"dbus-daemon"_s,
                                        u"dbus-broker"_s, u"dbus-broker-launch"_s, u"Xwayland"_s, u"pipewire"_s};
    bool risky = false, self = false;
    for (const ProcessInfo *p : selectedProcesses()) {
        m_ending.push_back(p->key);
        risky = risky || session.contains(p->name);
        self = self || p->key.pid == ::getpid();
    }
    m_endingName = info.value(u"name"_s).toString();
    info.insert(u"session"_s, risky);
    info.insert(u"self"_s, self);
    return info;
}

QString ProcessModel::end(bool force)
{
    int sent = 0, gone = 0;
    EndResult problem = EndResult::Sent;
    for (const ProcessKey &key : std::exchange(m_ending, {})) {
        const EndResult r = endProcess(key, force);
        if (r == EndResult::Sent)
            ++sent;
        else if (r == EndResult::Gone || r == EndResult::Changed)
            ++gone;
        else
            problem = r;
    }
    if (problem == EndResult::Denied)
        return tr("O sistema não permite encerrar %1.").arg(m_endingName);
    if (problem == EndResult::Failed)
        return tr("Não foi possível encerrar %1.").arg(m_endingName);
    if (sent == 0)
        return gone > 0 ? tr("%1 já tinha terminado.").arg(m_endingName) : QString();
    return force ? tr("%1 foi encerrado à força.").arg(m_endingName) : tr("Pedido de encerramento enviado a %1.").arg(m_endingName);
}
