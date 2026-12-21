// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "settings.h"

using namespace Qt::StringLiterals;

static Settings *g_instance = nullptr;

static QString oneOf(const QString &value, const QStringList &allowed)
{
    return allowed.contains(value) ? value : allowed.first();
}

Settings::Settings(QObject *parent)
    : QObject(parent)
    , m_s(u"Perspicio"_s, u"Pulse"_s)
    , m_theme(oneOf(m_s.value("window/theme").toString(), {u"system"_s, u"light"_s, u"dark"_s}))
    , m_memory(oneOf(m_s.value("processes/memory").toString(), {u"rss"_s, u"pss"_s, u"uss"_s}))
    , m_blur(m_s.value("window/blur", true).toBool())
    , m_grouped(m_s.value("processes/grouped", false).toBool())
    , m_kernel(m_s.value("processes/kernel", false).toBool())
    , m_interval(qBound(500, m_s.value("monitor/interval", 1000).toInt(), 10000))
{
    g_instance = this;
}

Settings::~Settings() { g_instance = nullptr; }
Settings *Settings::instance() { return g_instance; }

Settings *Settings::create(QQmlEngine *, QJSEngine *)
{
    QJSEngine::setObjectOwnership(g_instance, QJSEngine::CppOwnership);
    return g_instance;
}
