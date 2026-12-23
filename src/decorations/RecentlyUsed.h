#pragma once

#include <QHash>
#include <QMutex>
#include <QString>

#include <list>
#include <memory>
#include <utility>

namespace ArchDock
{

// What was made or read last, by name, shared by everything that shows it:
// the same icon shown again (on another panel, after a panel is made anew)
// is not worked out again. The least recently used goes first.
template<typename T>
class RecentlyUsed
{
public:
    explicit RecentlyUsed(std::size_t most)
        : m_most(most)
    {
    }

    std::shared_ptr<const T> find(const QString &name)
    {
        QMutexLocker lock(&m_mutex);
        const auto found = m_index.constFind(name);
        if (found == m_index.constEnd()) return nullptr;
        m_order.splice(m_order.begin(), m_order, *found);
        return m_order.front().second;
    }

    void keep(const QString &name, std::shared_ptr<const T> value)
    {
        QMutexLocker lock(&m_mutex);
        const auto found = m_index.constFind(name);
        if (found != m_index.constEnd()) m_order.erase(*found);
        m_order.emplace_front(name, std::move(value));
        m_index.insert(name, m_order.begin());
        while (m_order.size() > m_most)
        {
            m_index.remove(m_order.back().first);
            m_order.pop_back();
        }
    }

private:
    using Entry = std::pair<QString, std::shared_ptr<const T>>;
    const std::size_t m_most;
    QMutex m_mutex;
    std::list<Entry> m_order;
    QHash<QString, typename std::list<Entry>::iterator> m_index;
};

} // namespace ArchDock
