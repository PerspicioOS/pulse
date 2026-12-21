// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#pragma once

#include <QObject>
#include <QQmlEngine>
#include <QSettings>

// Preferências, em ~/.config/Perspicio/Pulse.conf ($XDG_CONFIG_HOME respeitado)
class Settings : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY changed)             // system, light, dark
    Q_PROPERTY(bool blur READ blur WRITE setBlur NOTIFY changed)
    Q_PROPERTY(int interval READ interval WRITE setInterval NOTIFY changed)        // ms, 500..10000
    Q_PROPERTY(QString memory READ memory WRITE setMemory NOTIFY changed)          // rss, pss, uss
    Q_PROPERTY(bool grouped READ grouped WRITE setGrouped NOTIFY changed)
    Q_PROPERTY(bool kernel READ kernel WRITE setKernel NOTIFY changed)

public:
    // Sem argumento padrão de propósito: assim o QML usa create() e a mesma instância do C++
    explicit Settings(QObject *parent);
    ~Settings() override;
    static Settings *instance();
    static Settings *create(QQmlEngine *, QJSEngine *);

    QString theme() const { return m_theme; }
    void setTheme(const QString &v) { store("window/theme", m_theme, v); }
    bool blur() const { return m_blur; }
    void setBlur(bool v) { store("window/blur", m_blur, v); }
    int interval() const { return m_interval; }
    void setInterval(int v) { store("monitor/interval", m_interval, qBound(500, v, 10000)); }
    QString memory() const { return m_memory; }
    void setMemory(const QString &v) { store("processes/memory", m_memory, v); }
    bool grouped() const { return m_grouped; }
    void setGrouped(bool v) { store("processes/grouped", m_grouped, v); }
    bool kernel() const { return m_kernel; }
    void setKernel(bool v) { store("processes/kernel", m_kernel, v); }

signals:
    void changed();

private:
    template<typename T> void store(const char *key, T &member, const T &value)
    {
        if (member == value)
            return;
        member = value;
        m_s.setValue(QLatin1StringView(key), value);
        emit changed();
    }
    QSettings m_s;
    QString m_theme, m_memory;
    bool m_blur, m_grouped, m_kernel;
    int m_interval;
};
