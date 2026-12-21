// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "glyphprovider.h"

#include <QPainter>
#include <QPainterPath>

QImage GlyphProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QStringView name = QStringView(id).left(id.indexOf(u'/'));
    const QColor color(u'#' + id.section(u'/', 1, 1).left(6));
    const int side = requestedSize.width() > 0 ? requestedSize.width() : 24;
    QImage image(side, side, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    if (size)
        *size = image.size();

    QPainterPath path, dots;
    const auto line = [&path](std::initializer_list<QPointF> points) {
        path.moveTo(*points.begin());
        for (const QPointF *p = points.begin() + 1; p != points.end(); ++p)
            path.lineTo(*p);
    };
    if (name == u"overview") {
        line({{3.5, 12.5}, {7.5, 12.5}, {10, 6}, {14, 18.5}, {16.5, 12.5}, {20.5, 12.5}});
    } else if (name == u"processes") {
        for (double y : {6.5, 12.0, 17.5}) {
            line({{9, y}, {20, y}});
            dots.addEllipse(QPointF(5, y), 1.3, 1.3);
        }
    } else if (name == u"performance") {
        line({{5, 19.5}, {5, 13}});
        line({{9.7, 19.5}, {9.7, 8.5}});
        line({{14.3, 19.5}, {14.3, 11}});
        line({{19, 19.5}, {19, 4.5}});
    } else if (name == u"storage") {
        path.addRoundedRect(QRectF(3.5, 5, 17, 14), 2.5, 2.5);
        line({{3.5, 13.5}, {20.5, 13.5}});
        dots.addEllipse(QPointF(16.8, 16.3), 1.1, 1.1);
    } else if (name == u"system") {
        path.addRoundedRect(QRectF(3.5, 4.5, 17, 11.5), 2, 2);
        line({{8.5, 19.8}, {15.5, 19.8}});
        line({{12, 16}, {12, 19.8}});
    } else if (name == u"more") {
        for (double x : {5.0, 12.0, 19.0})
            dots.addEllipse(QPointF(x, 12), 1.8, 1.8);
    } else if (name == u"open") {
        line({{7, 9.5}, {12, 14.5}, {17, 9.5}});
    } else if (name == u"closed") {
        line({{9.5, 7}, {14.5, 12}, {9.5, 17}});
    }

    QPainter p(&image);
    p.setRenderHint(QPainter::Antialiasing);
    p.scale(side / 24.0, side / 24.0);
    p.strokePath(path, QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.fillPath(dots, color);
    return image;
}
