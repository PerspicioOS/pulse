// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QString>

// Números no formato regional do sistema. Um valor negativo é "indisponível" e vira um traço.
namespace Format {

QString bytes(double value);          // "1,2 GiB" (múltiplos de 1024)
QString rate(double bytesPerSecond);  // "340 KiB/s"
QString percent(double value);        // "3,4%"
// Muda só quando o texto de bytes() mudaria: evita avisar a interface à toa
qint64 bytesStep(double value);
int percentStep(double value);

}
