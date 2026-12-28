#pragma once

#include <QDBusContext>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QTimer>
#include <QVariantMap>

namespace ArchDock
{

// Runtime-only application feedback. This listens alongside Plasma; it never
// owns the notification service or derives unread counts from notifications.
class OverlayModel final : public QObject, protected QDBusContext
{
    Q_OBJECT
public:
    explicit OverlayModel(QObject *parent = nullptr);
    bool ingest(const QString &sender, const QString &desktopId,
                const QVariantMap &values, qint64 now);
    void removeSource(const QString &sender);
    // Of a program that ended before the bus could be asked to tell of its
    // end: what it told stays for a few minutes.
    void keepForAWhile(const QString &sender);
    // Drops the short messages (setTemporaryStatus) whose time is over, and
    // what programs told that ended at once (keepForAWhile).
    void expire(qint64 now);
    void setPublishing(bool enabled);
    void setTemporaryStatus(const QString &desktopId, const QString &text);
    [[nodiscard]] QVariantMap snapshot(const QString &desktopId) const;
    [[nodiscard]] bool available() const;

signals:
    void changed();

private slots:
    void update(const QString &uri, const QVariantMap &values);

private:
    // Each value a program told, and when.
    struct Value { QVariant value; qint64 told = 0; };
    struct Temporary { QString text; qint64 expires = 0; };
    using Values = QHash<QString, Value>;
    void scheduleChange();
    void askWhetherItRuns(const QString &sender);
    void scheduleExpiry();
    // By the program that told it, then by application.
    QHash<QString, QHash<QString, Values>> m_sources;
    // By application, what programs told that have ended.
    QHash<QString, Values> m_ended;
    QHash<QString, Temporary> m_temporary;
    QElapsedTimer m_clock;
    QTimer m_expiry;
    QTimer m_publish;
    bool m_publishing = true;
    bool m_dirty = false;
};

}
