// SPDX-License-Identifier: LicenseRef-EliasSteurerTachiom OR AGPL-3.0-only

#pragma once

#include <QDebug>
#include <QObject>
#include <QQmlEngine>
#include <QTimer>

class RAM : public QObject {
    Q_OBJECT

    Q_PROPERTY(float usage READ usage NOTIFY usageChanged)
    Q_PROPERTY(quint64 usedPhysicalMemory READ usedPhysicalMemory NOTIFY usedPhysicalMemoryChanged)
    Q_PROPERTY(quint64 totalPhysicalMemory READ totalPhysicalMemory NOTIFY totalPhysicalMemoryChanged)
    Q_PROPERTY(quint64 usedVirtualMemory READ usedVirtualMemory NOTIFY usedVirtualMemoryChanged)
    Q_PROPERTY(quint64 totalVirtualMemory READ totalVirtualMemory NOTIFY totalVirtualMemoryChanged)
    Q_PROPERTY(quint64 usedPagingMemory READ usedPagingMemory NOTIFY usedPagingMemoryChanged)
    Q_PROPERTY(quint64 totalPagingMemory READ totalPagingMemory NOTIFY totalPagingMemoryChanged)
    QML_ELEMENT

public:
    explicit RAM(QObject* parent = nullptr);

    // total memory usage in percent
    float usage() const
    {
        return m_usage;
    }

    // used physical memory in byte
    quint64 usedPhysicalMemory() const
    {
        return m_usedPhysicalMemory;
    }

    // total physical memory in byte
    quint64 totalPhysicalMemory() const
    {
        return m_totalPhysicalMemory;
    }

    // total virtual memory in byte
    quint64 totalVirtualMemory() const
    {
        return m_totalVirtualMemory;
    }

    // used virtual memory in byte
    quint64 usedVirtualMemory() const
    {
        return m_usedVirtualMemory;
    }

    // used paging memory in byte
    quint64 usedPagingMemory() const
    {
        return m_usedPagingMemory;
    }

    // total paging memory in byte
    quint64 totalPagingMemory() const
    {
        return m_totalPagingMemory;
    }

signals:

    void usageChanged(float usage);

    void usedPhysicalMemoryChanged(quint64 usedPhysicalMemory);

    void usedVirtualMemoryChanged(quint64 usedVirtualMemory);

    void usedPagingMemoryChanged(quint64 usedPagingMemory);

    void totalPhysicalMemoryChanged(quint64 totalPhysicalMemory);

    void totalVirtualMemoryChanged(quint64 totalVirtualMemory);

    void totalPagingMemoryChanged(quint64 totalPagingMemory);

private slots:
    void update();

    void setUsage(float usage)
    {
        if (qFuzzyCompare(m_usage, usage))
            return;

        m_usage = usage;
        emit usageChanged(m_usage);
    }

    void setUsedPhysicalMemory(quint64 usedPhysicalMemory)
    {
        if (usedPhysicalMemory == m_usedPhysicalMemory)
            return;

        m_usedPhysicalMemory = usedPhysicalMemory;
        emit usedPhysicalMemoryChanged(m_usedPhysicalMemory);
    }

    void setTotalPhysicalMemory(quint64 totalPhysicalMemory)
    {
        if (totalPhysicalMemory == m_totalPhysicalMemory)
            return;

        m_totalPhysicalMemory = totalPhysicalMemory;
        emit totalPhysicalMemoryChanged(m_totalPhysicalMemory);
    }

    void setUsedVirtualMemory(quint64 usedVirtualMemory)
    {
        if (usedVirtualMemory == m_usedVirtualMemory)
            return;

        m_usedVirtualMemory = usedVirtualMemory;
        emit usedVirtualMemoryChanged(m_usedVirtualMemory);
    }

    void setTotalVirtualMemory(quint64 totalVirtualMemory)
    {
        if (totalVirtualMemory == m_totalVirtualMemory)
            return;

        m_totalVirtualMemory = totalVirtualMemory;
        emit totalVirtualMemoryChanged(m_totalVirtualMemory);
    }

    void setUsedPagingMemory(quint64 usedPagingMemory)
    {
        if (usedPagingMemory == m_usedPagingMemory)
            return;

        m_usedPagingMemory = usedPagingMemory;
        emit usedPagingMemoryChanged(m_usedPagingMemory);
    }

    void setTotalPagingMemory(quint64 totalPagingMemory)
    {
        if (totalPagingMemory == m_totalPagingMemory)
            return;

        m_totalPagingMemory = totalPagingMemory;
        emit totalPagingMemoryChanged(m_totalPagingMemory);
    }

private:
    float m_usage = -1.f;
    quint64 m_usedPhysicalMemory = 0ul;
    quint64 m_totalVirtualMemory = 0ul;
    quint64 m_totalPhysicalMemory = 0ul;
    quint64 m_usedVirtualMemory = 0ul;
    quint64 m_usedPagingMemory = 0ul;
    quint64 m_totalPagingMemory = 0ul;

    QTimer m_updateTimer;
    int m_tickRate = 1000;
};
