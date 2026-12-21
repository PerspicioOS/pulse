// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "historychart.h"

#include <QPainter>
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QSGRenderNode>
#include <cmath>

// Próximo valor redondo na escala de 1024 (10, 20, 50… KiB/s, 1, 2, 5… MiB/s), no mínimo 10 KiB/s
static double niceMaximum(double value)
{
    for (double unit = 1024; unit < 1e18; unit *= 1024)
        for (double n : {1, 2, 5, 10, 20, 50, 100, 200, 500})
            if (n * unit >= qMax(value, 10240.0))
                return n * unit;
    return value;
}

namespace {
// Com o desenho pelo processador tudo acontece na thread da interface: ler o item aqui é seguro
class ChartNode : public QSGRenderNode
{
public:
    explicit ChartNode(HistoryChart *chart) : m_chart(chart) {}
    QRectF rect() const override { return {0, 0, m_chart->width(), m_chart->height()}; }
    RenderingFlags flags() const override { return BoundedRectRendering; }
    void render(const RenderState *state) override
    {
        QSGRendererInterface *ri = m_chart->window()->rendererInterface();
        auto *p = static_cast<QPainter *>(ri->getResource(m_chart->window(), QSGRendererInterface::PainterResource));
        if (!p)
            return;
        p->save();
        if (const QRegion *clip = state->clipRegion(); clip && !clip->isEmpty())
            p->setClipRegion(*clip, Qt::ReplaceClip);   // antes da transformação: coordenadas da janela
        p->setTransform(matrix()->toTransform());
        p->setOpacity(inheritedOpacity());
        m_chart->paint(p);
        p->restore();
    }

private:
    HistoryChart *m_chart;
};
}

HistoryChart::HistoryChart(QQuickItem *parent) : QQuickItem(parent)
{
    setFlag(ItemHasContents);
    connect(Monitor::instance(), &Monitor::historyChanged, this, &HistoryChart::refresh);
    connect(this, &HistoryChart::styleChanged, this, &HistoryChart::refresh);
}

void HistoryChart::refresh()
{
    double top = m_fixed;
    if (top <= 0) {
        for (int i = 0; i < Monitor::HistorySize; ++i)
            for (Monitor::Metric m : {m_metric, m_second})
                if (m != Monitor::None)
                    top = std::fmax(top, double(Monitor::instance()->history(m, i)));   // fmax ignora NaN
        top = niceMaximum(top);
    }
    if (top != m_maximum) {
        m_maximum = top;
        emit maximumChanged();
    }
    update();
}

QSGNode *HistoryChart::updatePaintNode(QSGNode *old, UpdatePaintNodeData *)
{
    QSGNode *node = old ? old : new ChartNode(this);
    node->markDirty(QSGNode::DirtyMaterial);
    return node;
}

void HistoryChart::drawSeries(QPainter *p, Monitor::Metric metric, const QColor &color, bool filled) const
{
    constexpr int n = Monitor::HistorySize;
    const double w = width() - 1, h = height() - 2, step = w / (n - 1);
    QPolygonF run;
    run.reserve(n + 2);
    const auto flush = [&] {
        if (run.size() == 1)
            run.append(run.first() + QPointF(1, 0));
        if (run.size() > 1) {
            if (filled) {
                QPolygonF area = run;
                area.append({run.last().x(), h + 1});
                area.append({run.first().x(), h + 1});
                QColor fill = color;
                fill.setAlphaF(0.16f);
                p->setPen(Qt::NoPen);
                p->setBrush(fill);
                p->drawPolygon(area);
            }
            p->setBrush(Qt::NoBrush);
            p->setPen(QPen(color, 1.6, Qt::SolidLine, Qt::FlatCap, Qt::BevelJoin));
            p->drawPolyline(run);
        }
        run.clear();
    };
    for (int i = n - 1; i >= 0; --i) {
        const float v = Monitor::instance()->history(metric, i);
        if (std::isnan(v)) {
            flush();   // sem leitura: o traço é interrompido
            continue;
        }
        run.append({w - i * step, 1 + h * (1 - std::fmin(1.0, double(v) / m_maximum))});
    }
    flush();
}

void HistoryChart::paint(QPainter *p) const
{
    if (m_maximum <= 0)
        return;
    p->setPen(QPen(m_grid, 1));
    for (int i = 0; i <= 2; ++i) {
        const double y = 0.5 + std::floor((height() - 1) * i / 2);
        p->drawLine(QPointF(0, y), QPointF(width(), y));
    }
    p->setRenderHint(QPainter::Antialiasing);
    if (m_second != Monitor::None)
        drawSeries(p, m_second, m_secondLine, false);
    if (m_metric != Monitor::None)
        drawSeries(p, m_metric, m_line, true);
}
