// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "collector.h"
#include "processmodel.h"

#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QThread>
#include <QVariantList>
#include <array>

// Ponte entre a coleta (thread auxiliar) e a interface. Guarda os últimos valores e o histórico
// curto dos gráficos, e decide o que precisa ser lido conforme a seção aberta e a janela.
class Monitor : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(ProcessModel *processes READ processes CONSTANT)

    // Indicadores: percentuais e bytes; negativo = indisponível
    Q_PROPERTY(double cpu READ cpu NOTIFY sampled)
    Q_PROPERTY(QList<double> cores READ cores NOTIFY sampled)
    Q_PROPERTY(int coreCount READ coreCount NOTIFY layoutChanged)
    Q_PROPERTY(double memoryUsed READ memoryUsed NOTIFY sampled)
    Q_PROPERTY(double memoryTotal READ memoryTotal NOTIFY sampled)
    Q_PROPERTY(double memoryAvailable READ memoryAvailable NOTIFY sampled)
    Q_PROPERTY(double memoryCached READ memoryCached NOTIFY sampled)
    Q_PROPERTY(double swapUsed READ swapUsed NOTIFY sampled)
    Q_PROPERTY(double swapTotal READ swapTotal NOTIFY sampled)
    Q_PROPERTY(double diskIn READ diskIn NOTIFY sampled)
    Q_PROPERTY(double diskOut READ diskOut NOTIFY sampled)
    Q_PROPERTY(double netIn READ netIn NOTIFY sampled)
    Q_PROPERTY(double netOut READ netOut NOTIFY sampled)
    Q_PROPERTY(QString uptime READ uptime NOTIFY sampled)

    // Listas de tamanho estável: a interface repete pela contagem e lê cada item pelo índice
    Q_PROPERTY(QVariantList disks READ disks NOTIFY sampled)
    Q_PROPERTY(QVariantList networks READ networks NOTIFY sampled)
    Q_PROPERTY(int diskCount READ diskCount NOTIFY layoutChanged)
    Q_PROPERTY(int networkCount READ networkCount NOTIFY layoutChanged)
    Q_PROPERTY(QVariantList gpus READ gpus NOTIFY sensorsChanged)
    Q_PROPERTY(QVariantList temperatures READ temperatures NOTIFY sensorsChanged)
    Q_PROPERTY(int gpuCount READ gpuCount NOTIFY layoutChanged)
    Q_PROPERTY(int temperatureCount READ temperatureCount NOTIFY layoutChanged)
    Q_PROPERTY(bool sensorsReady READ sensorsReady NOTIFY layoutChanged)

    Q_PROPERTY(QVariantList storage READ storage NOTIFY storageChanged)
    Q_PROPERTY(bool storageReady READ storageReady NOTIFY storageChanged)
    Q_PROPERTY(QVariantList system READ system NOTIFY systemChanged)

public:
    enum Metric { None, Cpu, Memory, DiskIn, DiskOut, NetIn, NetOut, MetricCount };
    Q_ENUM(Metric)
    static constexpr int HistorySize = 60;

    explicit Monitor(QObject *parent);
    ~Monitor() override;
    static Monitor *instance();
    static Monitor *create(QQmlEngine *, QJSEngine *);

    void setWindow(QQuickWindow *window);
    bool running() const { return m_demand.running; }

    QString version() const { return QStringLiteral(PULSE_VERSION); }
    QString page() const { return m_page; }
    void setPage(const QString &page);
    ProcessModel *processes() { return &m_processes; }

    double cpu() const { return m_basics.cpu; }
    QList<double> cores() const { return {m_basics.cores.begin(), m_basics.cores.end()}; }
    int coreCount() const { return m_coreCount; }
    double memoryUsed() const { return m_basics.memory.valid() ? double(m_basics.memory.total - m_basics.memory.available) : -1; }
    double memoryTotal() const { return double(m_basics.memory.total); }
    double memoryAvailable() const { return double(m_basics.memory.available); }
    double memoryCached() const { return double(m_basics.memory.cached); }
    double swapUsed() const { return m_basics.memory.swapTotal < 0 ? -1 : double(m_basics.memory.swapTotal - m_basics.memory.swapFree); }
    double swapTotal() const { return double(m_basics.memory.swapTotal); }
    double diskIn() const { return m_basics.diskIn; }
    double diskOut() const { return m_basics.diskOut; }
    double netIn() const { return m_basics.netIn; }
    double netOut() const { return m_basics.netOut; }
    QString uptime() const;
    QVariantList disks() const { return rates(m_basics.disks); }
    QVariantList networks() const { return rates(m_basics.networks); }
    int diskCount() const { return m_diskCount; }
    int networkCount() const { return m_networkCount; }
    QVariantList gpus() const { return m_gpus; }
    QVariantList temperatures() const { return m_temperatures; }
    int gpuCount() const { return int(m_gpus.size()); }
    int temperatureCount() const { return int(m_temperatures.size()); }
    bool sensorsReady() const { return m_sensorsReady; }
    QVariantList storage() const { return m_storage; }
    bool storageReady() const { return m_storageReady; }
    QVariantList system() const { return m_system; }

    // Valor de n leituras atrás (0 = a mais recente); NaN = sem leitura
    float history(Metric metric, int ago) const;

    Q_INVOKABLE QString bytes(double v) const;
    Q_INVOKABLE QString rate(double v) const;
    Q_INVOKABLE QString percent(double v) const;

signals:
    void pageChanged();
    void sampled();
    void historyChanged();
    void layoutChanged();
    void sensorsChanged();
    void storageChanged();
    void systemChanged();

protected:
    bool eventFilter(QObject *object, QEvent *event) override;

private:
    void receive(const SamplePtr &sample);
    void remember(bool gap);
    void updateDemand();
    static QVariantList rates(const std::vector<Rate> &list);

    QThread m_thread;
    Collector *m_collector;
    ProcessModel m_processes;
    QPointer<QQuickWindow> m_window;
    bool m_minimized = false;
    Demand m_demand;
    QString m_page;

    Basics m_basics;
    int m_coreCount = 0, m_diskCount = 0, m_networkCount = 0;
    std::array<std::array<float, HistorySize>, MetricCount> m_history;
    int m_head = 0;
    QVariantList m_gpus, m_temperatures, m_storage, m_system;
    std::vector<Disk> m_disks;
    bool m_sensorsReady = false, m_storageReady = false;
};
