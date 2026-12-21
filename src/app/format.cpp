// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "format.h"

#include <QLocale>
#include <cmath>

using namespace Qt::StringLiterals;

namespace {
const QLocale &locale()
{
    static const QLocale l;
    return l;
}
const auto kDash = u"—"_s;

// Uma casa decimal até 99,9; depois disso, número inteiro
void scale(double value, double &number, int &unit, int &decimals)
{
    unit = 0;
    while (value >= 1023.95 && unit < 5) {
        value /= 1024;
        ++unit;
    }
    decimals = unit == 0 || value >= 99.95 ? 0 : 1;
    const double f = decimals ? 10.0 : 1.0;
    number = std::round(value * f) / f;
}
}

QString Format::bytes(double value)
{
    if (!(value >= 0))
        return kDash;
    static const char16_t *const units[] = {u" B", u" KiB", u" MiB", u" GiB", u" TiB", u" PiB"};
    double n;
    int unit, decimals;
    scale(value, n, unit, decimals);
    return locale().toString(n, 'f', decimals) + QString::fromUtf16(units[unit]);
}

qint64 Format::bytesStep(double value)
{
    if (!(value >= 0))
        return -1;
    double n;
    int unit, decimals;
    scale(value, n, unit, decimals);
    return qint64(unit) * 1000000 + qint64(std::lround(n * 10));
}

QString Format::rate(double v) { return v >= 0 ? bytes(v) + u"/s"_s : kDash; }

int Format::percentStep(double v) { return v >= 0 ? int(std::lround(v * 10)) : -1; }

QString Format::percent(double v)
{
    return v >= 0 ? locale().toString(percentStep(v) / 10.0, 'f', 1) + u"%"_s : kDash;
}
