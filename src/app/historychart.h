// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include "monitor.h"

#include <QColor>
#include <QQuickItem>

class QPainter;

// Gráfico das últimas 60 leituras. Só é redesenhado quando chega uma leitura; sem animação.
// Desenha direto na janela (o QQuickPaintedItem guardaria duas cópias da imagem de cada gráfico),
// o que exige o desenho pelo processador escolhido em main.cpp.
class HistoryChart : public QQuickItem
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Monitor::Metric metric MEMBER m_metric NOTIFY styleChanged)
    Q_PROPERTY(Monitor::Metric secondMetric MEMBER m_second NOTIFY styleChanged)
    Q_PROPERTY(QColor lineColor MEMBER m_line NOTIFY styleChanged)
    Q_PROPERTY(QColor secondColor MEMBER m_secondLine NOTIFY styleChanged)
    Q_PROPERTY(QColor gridColor MEMBER m_grid NOTIFY styleChanged)
    // 0 = escala automática
    Q_PROPERTY(double fixedMaximum MEMBER m_fixed NOTIFY styleChanged)
    Q_PROPERTY(double maximum READ maximum NOTIFY maximumChanged)

public:
    explicit HistoryChart(QQuickItem *parent = nullptr);
    void paint(QPainter *painter) const;
    double maximum() const { return m_maximum; }

signals:
    void styleChanged();
    void maximumChanged();

protected:
    QSGNode *updatePaintNode(QSGNode *old, UpdatePaintNodeData *) override;

private:
    void refresh();
    void drawSeries(QPainter *painter, Monitor::Metric metric, const QColor &color, bool filled) const;

    Monitor::Metric m_metric = Monitor::None, m_second = Monitor::None;
    QColor m_line, m_secondLine, m_grid;
    double m_fixed = 0;
    double m_maximum = 0;
};
