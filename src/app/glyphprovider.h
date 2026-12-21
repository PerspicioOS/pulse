// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QQuickImageProvider>

// Ícones de traço na cor do tema: "image://glyph/nome/RRGGBB". Mesma linguagem dos da PStore
// (grade de 24 × 24, traço arredondado de 1,8), mas desenhados direto, sem carregar o leitor
// de SVG, que ocuparia memória só para isso.
class GlyphProvider : public QQuickImageProvider
{
public:
    GlyphProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;
};
