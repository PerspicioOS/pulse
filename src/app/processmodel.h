// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "core/processes.h"

#include <QAbstractListModel>
#include <QQmlEngine>
#include <QSet>
#include <QVariantMap>

// Lista de processos exibida. A cada leitura, a ordem nova é comparada com a atual e só as
// linhas cujo texto mudou são avisadas à interface; a lista nunca é reiniciada. Linhas entram
// e saem só no fim, porque as posições são reaproveitadas pelos processos seguintes.
class ProcessModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Use Monitor.processes")

    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY viewChanged)
    Q_PROPERTY(QString sortKey READ sortKey NOTIFY viewChanged)        // name, pid, user, cpu, memory
    Q_PROPERTY(bool descending READ descending NOTIFY viewChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY viewChanged)
    Q_PROPERTY(int processCount READ processCount NOTIFY viewChanged)
    Q_PROPERTY(QVariantMap selection READ selection NOTIFY selectionChanged)

public:
    enum Role { NameRole = Qt::UserRole + 1, PidRole, UserRole, CpuRole, MemoryRole, KindRole, ExpandedRole, SelectedRole };
    enum Kind { Process, Group, Child };
    enum Memory { Rss, Pss, Uss };

    explicit ProcessModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void update(std::vector<ProcessInfo> processes);
    void clear();
    // Seleciona este processo assim que a lista chegar (pulse --process)
    void show(int pid);
    void setOptions(Memory memory, bool grouped, bool kernel);

    QString search() const { return m_search; }
    void setSearch(const QString &text);
    QString sortKey() const { return m_sortKey; }
    bool descending() const { return m_descending; }
    bool ready() const { return m_ready; }
    int processCount() const { return m_count; }
    QVariantMap selection() const;

    Q_INVOKABLE void sortBy(const QString &key);
    Q_INVOKABLE void select(int row);
    Q_INVOKABLE void moveSelection(int delta);
    Q_INVOKABLE int selectedRow() const;
    Q_INVOKABLE void toggleGroup(int row);
    Q_INVOKABLE void clearSelection();
    // Guarda os processos da seleção no momento da pergunta; end() age só neles
    Q_INVOKABLE QVariantMap prepareEnd();
    Q_INVOKABLE QString end(bool force);

signals:
    void viewChanged();
    void selectionChanged();
    void revealed(int row);     // a linha pedida por show(): a lista rola até ela

private:
    struct Row
    {
        Kind kind = Process;
        ProcessKey key;         // vazio nos grupos
        QString app;            // ID do aplicativo, nos grupos
        QString name, user;
        double cpu = -1;
        qint64 memory = -1;
        int count = 1;
        bool expanded = false;
        // Valores como aparecem na tela
        int cpuStep = -1;
        qint64 memoryStep = -1;
        bool sameIdentity(const Row &o) const { return key == o.key && app == o.app && kind == o.kind; }
        bool looksLike(const Row &o) const;
    };

    void rebuild();
    void apply(std::vector<Row> rows);
    qint64 memoryOf(const ProcessInfo &p) const;
    bool less(const Row &a, const Row &b) const;
    bool isSelected(const Row &r) const;
    void notifySelected();
    std::vector<const ProcessInfo *> selectedProcesses() const;

    std::vector<ProcessInfo> m_all;
    std::vector<Row> m_rows;
    QSet<QString> m_expanded;
    QString m_search, m_sortKey;
    bool m_descending = true, m_ready = false;
    int m_count = 0;
    Memory m_memory = Rss;
    bool m_grouped = false, m_kernel = false;
    ProcessKey m_selected;
    int m_wanted = 0;           // PID pedido por show(), até aparecer
    int m_reveals = 0;
    QString m_selectedApp;
    std::vector<ProcessKey> m_ending;
    QString m_endingName;
};
