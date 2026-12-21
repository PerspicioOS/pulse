// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "monitor.h"

#include "format.h"
#include "settings.h"

#include <QEvent>
#include <cmath>
#include <limits>

using namespace Qt::StringLiterals;

static Monitor *g_instance = nullptr;
Monitor *Monitor::instance() { return g_instance; }

Monitor *Monitor::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
    return g_instance;
}

static QString text(const std::string &s) { return QString::fromStdString(s); }

Monitor::Monitor(QObject *parent) : QObject(parent), m_collector(new Collector), m_page(u"overview"_s)
{
    g_instance = this;
    for (auto &h : m_history)
        h.fill(std::numeric_limits<float>::quiet_NaN());
    qRegisterMetaType<SamplePtr>();
    m_thread.setObjectName(u"pulse-coleta"_s);
    m_thread.setStackSize(512 * 1024);
    m_collector->moveToThread(&m_thread);
    connect(&m_thread, &QThread::finished, m_collector, &QObject::deleteLater);
    connect(m_collector, &Collector::sampled, this, &Monitor::receive);
    connect(Settings::instance(), &Settings::changed, this, &Monitor::updateDemand);
    m_thread.start(QThread::LowPriority);
}

Monitor::~Monitor()
{
    m_thread.quit();
    m_thread.wait();
    g_instance = nullptr;
}

// ---------- Quando ler ----------
void Monitor::setWindow(QQuickWindow *window)
{
    m_window = window;
    window->installEventFilter(this);
    connect(window, &QWindow::visibilityChanged, this, [this](QWindow::Visibility v) {
        m_minimized = v == QWindow::Minimized;
        updateDemand();
    });
    // No Wayland o compositor não avisa que a janela foi restaurada: voltar a ter foco é o sinal
    connect(window, &QWindow::activeChanged, this, [this] {
        if (m_window && m_window->isActive()) {
            m_minimized = false;
            updateDemand();
        }
    });
    updateDemand();
}

bool Monitor::eventFilter(QObject *object, QEvent *event)
{
    // Janela coberta, em outra área de trabalho ou minimizada: deixa de estar exposta
    if (object == m_window && event->type() == QEvent::Expose)
        QMetaObject::invokeMethod(this, &Monitor::updateDemand, Qt::QueuedConnection);
    return false;
}

void Monitor::setPage(const QString &page)
{
    if (page == m_page)
        return;
    m_page = page;
    if (page != "processes"_L1)
        m_processes.clear();
    if (page != "performance"_L1) {
        m_gpus.clear();
        m_temperatures.clear();
        m_sensorsReady = false;
        emit sensorsChanged();
        emit layoutChanged();
    }
    emit pageChanged();
    updateDemand();
}

void Monitor::updateDemand()
{
    const Settings *s = Settings::instance();
    const auto memory = s->memory() == "pss"_L1 ? ProcessModel::Pss : s->memory() == "uss"_L1 ? ProcessModel::Uss : ProcessModel::Rss;
    m_processes.setOptions(memory, s->grouped(), s->kernel());

    Demand d;
    d.running = m_window && m_window->isVisible() && m_window->isExposed() && !m_minimized;
    d.intervalMs = s->interval();
    d.processes = m_page == "processes"_L1;
    d.detailedMemory = d.processes && memory != ProcessModel::Rss;
    d.sensors = m_page == "performance"_L1;
    d.storage = m_page == "storage"_L1;
    d.system = m_page == "system"_L1;
    if (d.running == m_demand.running && d.intervalMs == m_demand.intervalMs && d.processes == m_demand.processes
        && d.detailedMemory == m_demand.detailedMemory && d.sensors == m_demand.sensors && d.storage == m_demand.storage
        && d.system == m_demand.system)
        return;
    // Leituras com outro intervalo deixariam o eixo de tempo dos gráficos errado
    if (d.intervalMs != m_demand.intervalMs) {
        for (auto &h : m_history)
            h.fill(std::numeric_limits<float>::quiet_NaN());
        emit historyChanged();
    }
    m_demand = d;
    QMetaObject::invokeMethod(m_collector, [c = m_collector, d] { c->setDemand(d); }, Qt::QueuedConnection);
}

// ---------- O que chegou ----------
void Monitor::receive(const SamplePtr &s)
{
    if (s->hasBasics) {
        m_basics = s->basics;
        if (s->regular || s->gap)
            remember(s->gap);
    }
    if (s->hasProcesses && m_demand.processes)
        m_processes.update(s->processes);

    const int cores = int(m_basics.cores.size()), disks = int(m_basics.disks.size()), nets = int(m_basics.networks.size());
    bool layout = cores != m_coreCount || disks != m_diskCount || nets != m_networkCount;
    m_coreCount = cores;
    m_diskCount = disks;
    m_networkCount = nets;

    if (s->hasSensors && m_demand.sensors) {
        QVariantList gpus, temperatures;
        for (const GpuInfo &g : s->gpus)
            gpus.append(QVariantMap{{u"name"_s, text(g.name)}, {u"driver"_s, text(g.driver)}, {u"busy"_s, g.busy},
                                    {u"estimated"_s, g.estimated}, {u"asleep"_s, g.asleep},
                                    {u"vramUsed"_s, double(g.vramUsed)}, {u"vramTotal"_s, double(g.vramTotal)},
                                    {u"mhz"_s, int(g.mhz)}, {u"maxMhz"_s, int(g.maxMhz)}});
        for (const Temperature &t : s->temperatures)
            temperatures.append(QVariantMap{{u"chip"_s, text(t.chip)}, {u"label"_s, text(t.label)},
                                            {u"value"_s, t.valid() ? QVariant(qRound(t.celsius)) : QVariant()}});
        layout = layout || !m_sensorsReady || gpus.size() != m_gpus.size() || temperatures.size() != m_temperatures.size();
        m_sensorsReady = true;
        if (gpus != m_gpus || temperatures != m_temperatures) {
            m_gpus = gpus;
            m_temperatures = temperatures;
            emit sensorsChanged();
        }
    }
    if (layout)
        emit layoutChanged();
    if (s->hasBasics)
        emit sampled();

    if (s->hasStorage && (!m_storageReady || s->disks != m_disks)) {
        m_disks = s->disks;
        m_storageReady = true;
        m_storage.clear();
        for (const Disk &d : m_disks) {
            QVariantList volumes;
            for (const Volume &v : d.volumes)
                volumes.append(QVariantMap{{u"device"_s, text(v.device)}, {u"label"_s, text(v.label)}, {u"type"_s, text(v.type)},
                                           {u"mount"_s, text(v.mount)}, {u"size"_s, double(v.size)}, {u"total"_s, double(v.total)},
                                           {u"used"_s, double(v.used)}, {u"free"_s, double(v.free)}});
            m_storage.append(QVariantMap{{u"device"_s, text(d.device)}, {u"model"_s, text(d.model)}, {u"size"_s, double(d.size)},
                                         {u"rotational"_s, d.rotational}, {u"removable"_s, d.removable}, {u"volumes"_s, volumes}});
        }
        emit storageChanged();
    }
    if (s->hasSystem) {
        const SystemInfo &i = s->system;
        const auto row = [this](const QString &label, const QString &value) {
            m_system.append(QVariantMap{{u"label"_s, label}, {u"value"_s, value}});
        };
        m_system.clear();
        row(tr("Distribuição"), text(i.distribution));
        row(tr("Kernel"), text(i.kernel));
        row(tr("Arquitetura"), text(i.architecture));
        row(tr("Nome do computador"), text(i.hostname));
        row(tr("Modelo"), text(i.computer));
        row(tr("Firmware"), text(i.firmware));
        QString cpu = text(i.processor);
        if (!cpu.isEmpty() && i.threads > 0)
            cpu += i.cores > 0 ? tr("\n%1 núcleos, %2 linhas de execução").arg(i.cores).arg(i.threads)
                               : tr("\n%1 linhas de execução").arg(i.threads);
        row(tr("Processador"), cpu);
        row(tr("Memória"), m_basics.memory.total > 0 ? Format::bytes(double(m_basics.memory.total)) : QString());
        QStringList gpus;
        for (const std::string &g : i.gpus)
            gpus << text(g);
        row(tr("Placa de vídeo"), gpus.join(u'\n'));
        emit systemChanged();
    }
}

void Monitor::remember(bool gap)
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const auto known = [nan](double v) { return v >= 0 ? float(v) : nan; };
    m_head = (m_head + 1) % HistorySize;
    const auto put = [&](Metric m, double v) { m_history[m][size_t(m_head)] = gap ? nan : known(v); };
    put(Cpu, m_basics.cpu);
    put(Memory, memoryUsed() >= 0 ? 100.0 * memoryUsed() / memoryTotal() : -1);
    put(DiskIn, m_basics.diskIn);
    put(DiskOut, m_basics.diskOut);
    put(NetIn, m_basics.netIn);
    put(NetOut, m_basics.netOut);
    emit historyChanged();
}

float Monitor::history(Metric metric, int ago) const
{
    return m_history[metric][size_t((m_head - ago + HistorySize) % HistorySize)];
}

QVariantList Monitor::rates(const std::vector<Rate> &list)
{
    QVariantList out;
    for (const Rate &r : list)
        out.append(QVariantMap{{u"name"_s, text(r.name)}, {u"in"_s, r.in}, {u"out"_s, r.out}});
    return out;
}

QString Monitor::uptime() const
{
    const qint64 s = m_basics.uptime;
    if (s < 0)
        return u"—"_s;
    const qint64 days = s / 86400, hours = s / 3600 % 24, minutes = s / 60 % 60;
    QString out;
    if (days > 0)
        out += days == 1 ? tr("1 dia, ") : tr("%1 dias, ").arg(days);
    if (days > 0 || hours > 0)
        out += tr("%1 h ").arg(hours);
    return out + tr("%1 min").arg(minutes);
}

QString Monitor::bytes(double v) const { return Format::bytes(v); }
QString Monitor::rate(double v) const { return Format::rate(v); }
QString Monitor::percent(double v) const { return Format::percent(v); }
