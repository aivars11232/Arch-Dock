// OverlayModel: badge, progress and attention applications tell of (the Unity
// launcher API on D-Bus), kept as long as the program that told them runs (a
// few minutes where it ends at once, as gdbus does), and Arch Dock's own short
// messages about an application.
#include "OverlayModel.h"

#include "../model/IconEntryIdentity.h"

#include <KService>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusServiceWatcher>
#include <QRegularExpression>
#include <algorithm>
#include <cmath>

namespace ArchDock
{
namespace
{
constexpr qint64 EndedKeptMs = 300000;

// Of each value the one told last.
template <typename Values> void takeLatest(Values &into, const Values &from)
{
    for (auto it = from.cbegin(); it != from.cend(); ++it)
        if (!into.contains(it.key()) || into.value(it.key()).told <= it->told) into.insert(it.key(), *it);
}

QString applicationKey(const QString &desktopId)
{
    static const QRegularExpression pattern(QStringLiteral("^[A-Za-z0-9][A-Za-z0-9._-]{0,247}\\.desktop$"));
    return pattern.match(desktopId).hasMatch()
        ? IconEntryIdentity::forApplication({}, desktopId) : QString{};
}
}

OverlayModel::OverlayModel(QObject *parent) : QObject(parent)
{
    m_clock.start();
    m_publish.setSingleShot(true);
    m_publish.setInterval(100);
    connect(&m_publish, &QTimer::timeout, this, [this] {
        if (m_dirty && m_publishing) { m_dirty = false; emit changed(); }
    });
    m_expiry.setParent(this);
    m_expiry.setObjectName(QStringLiteral("overlay-expiry"));
    connect(&m_expiry, &QTimer::timeout, this, [this] { expire(m_clock.elapsed()); });
    auto bus = QDBusConnection::sessionBus();
    bus.connect({}, {}, QStringLiteral("com.canonical.Unity.LauncherEntry"),
                QStringLiteral("Update"), this, SLOT(update(QString,QVariantMap)));
    auto *watcher = new QDBusServiceWatcher(this);
    watcher->setConnection(bus);
    watcher->setWatchMode(QDBusServiceWatcher::WatchForUnregistration);
    connect(watcher, &QDBusServiceWatcher::serviceUnregistered,
            this, &OverlayModel::removeSource);
    // The bus delivers ownership changes for unique names too, including
    // senders which do not own an application-specific well-known name.
    connect(this, &OverlayModel::changed, watcher, [this, watcher] {
        watcher->setWatchedServices(m_sources.keys());
    });
}

void OverlayModel::update(const QString &uri, const QVariantMap &values)
{
    if (!calledFromDBus() || !uri.startsWith(QStringLiteral("application://")))
        return;
    const QString id = uri.mid(14);
    if (applicationKey(id).isEmpty())
        return;
    const auto service = KService::serviceByStorageId(id);
    const QString sender = message().service();
    const bool known = m_sources.contains(sender);
    if (service && ingest(sender, service->storageId(), values, m_clock.elapsed()) && !known)
        askWhetherItRuns(sender);
}

// The bus tells of the end of a program it is asked to watch, but not of one
// that ended before it was asked.
void OverlayModel::askWhetherItRuns(const QString &sender)
{
    auto question = QDBusMessage::createMethodCall(QStringLiteral("org.freedesktop.DBus"),
        QStringLiteral("/org/freedesktop/DBus"), QStringLiteral("org.freedesktop.DBus"),
        QStringLiteral("NameHasOwner"));
    question << sender;
    auto *answer = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(question), this);
    connect(answer, &QDBusPendingCallWatcher::finished, this, [this, answer, sender] {
        answer->deleteLater();
        const QDBusPendingReply<bool> runs = *answer;
        if (runs.isValid() && !runs.value()) keepForAWhile(sender);
    });
}

void OverlayModel::keepForAWhile(const QString &sender)
{
    const auto source = m_sources.take(sender);
    for (auto it = source.cbegin(); it != source.cend(); ++it)
        if (m_ended.contains(it.key()) || m_ended.size() < 128) takeLatest(m_ended[it.key()], *it);
    scheduleExpiry();
}

bool OverlayModel::ingest(const QString &sender, const QString &desktopId,
                          const QVariantMap &values, qint64 now)
{
    const QString id = applicationKey(desktopId);
    if (!sender.startsWith(QLatin1Char(':')) || id.isEmpty()
        || values.isEmpty() || values.size() > 16 || now < 0)
        return false;
    QVariantMap accepted;
    for (auto it = values.cbegin(); it != values.cend(); ++it)
    {
        const auto &key = it.key();
        const auto &value = it.value();
        if (key == QStringLiteral("count"))
        {
            const int type = value.metaType().id();
            if (type != QMetaType::LongLong && type != QMetaType::Int
                && type != QMetaType::UInt && type != QMetaType::ULongLong)
                return false;
            bool ok = false;
            const qlonglong count = value.toLongLong(&ok);
            if (!ok || count < 0 || count > 1000000000) return false;
            accepted.insert(key, count);
        }
        else if (key == QStringLiteral("progress"))
        {
            if (value.metaType().id() != QMetaType::Double) return false;
            const double progress = value.toDouble();
            if (!std::isfinite(progress) || progress < 0 || progress > 1) return false;
            accepted.insert(key, progress);
        }
        else if (key == QStringLiteral("count-visible")
                 || key == QStringLiteral("progress-visible") || key == QStringLiteral("urgent"))
        {
            if (value.metaType().id() != QMetaType::Bool) return false;
            accepted.insert(key, value);
        }
    }
    if (accepted.isEmpty() || (!m_sources.contains(sender) && m_sources.size() >= 128)
        || (!m_sources.value(sender).contains(id) && m_sources.value(sender).size() >= 64))
        return false;
    auto &entry = m_sources[sender][id];
    for (auto it = accepted.cbegin(); it != accepted.cend(); ++it)
        entry.insert(it.key(), {it.value(), now});
    scheduleChange();
    // Ownership tracking must stay active even while rendering is concealed.
    const auto watchers = findChildren<QDBusServiceWatcher *>();
    if (!watchers.isEmpty()) watchers.first()->addWatchedService(sender);
    return true;
}

void OverlayModel::scheduleChange()
{
    m_dirty = true;
    if (m_publishing && !m_publish.isActive()) m_publish.start();
}

void OverlayModel::setPublishing(bool enabled)
{
    m_publishing = enabled;
    if (!enabled) m_publish.stop();
    else if (m_dirty) scheduleChange();
}

void OverlayModel::removeSource(const QString &sender)
{
    if (m_sources.remove(sender)) scheduleChange();
}

void OverlayModel::expire(qint64 now)
{
    bool changed = false;
    for (auto it = m_temporary.begin(); it != m_temporary.end();)
    {
        if (now >= it->expires) { it = m_temporary.erase(it); changed = true; }
        else ++it;
    }
    for (auto it = m_ended.begin(); it != m_ended.end();)
    {
        // All of an application's go together, counted from the one told last:
        // a script may say once that a bar shows, and then only how far it is.
        if (std::all_of(it->cbegin(), it->cend(), [now](const auto &value) { return now - value.told >= EndedKeptMs; }))
        {
            it = m_ended.erase(it);
            changed = true;
        }
        else ++it;
    }
    if (changed) scheduleChange();
    scheduleExpiry();
}

// A short message is looked at every second; what ended programs told goes
// some time in a minute, and nothing runs where there is neither.
void OverlayModel::scheduleExpiry()
{
    if (m_temporary.isEmpty() && m_ended.isEmpty()) { m_expiry.stop(); return; }
    const int interval = m_temporary.isEmpty() ? 60000 : 1000;
    if (!m_expiry.isActive() || m_expiry.interval() != interval) m_expiry.start(interval);
}

void OverlayModel::setTemporaryStatus(const QString &desktopId, const QString &text)
{
    const QString id = applicationKey(desktopId);
    if (id.isEmpty() || text.isEmpty() || text.size() > 160 || m_temporary.size() >= 128) return;
    m_temporary.insert(id, {text, m_clock.elapsed() + 5000});
    scheduleExpiry();
    scheduleChange();
}

bool OverlayModel::available() const { return !m_sources.isEmpty() || !m_ended.isEmpty(); }

QVariantMap OverlayModel::snapshot(const QString &desktopId) const
{
    const QString id = applicationKey(desktopId);
    // Two programs may tell of one application (a browser and its downloads):
    // of each value the one told last counts, as in Plasma's task manager.
    Values latest = m_ended.value(id);
    for (const auto &source : m_sources) takeLatest(latest, source.value(id));
    const bool told = !latest.isEmpty();
    QVariantMap values;
    for (auto it = latest.cbegin(); it != latest.cend(); ++it) values.insert(it.key(), it->value);
    QVariantMap result{{QStringLiteral("overlayAvailable"), told},
                       {QStringLiteral("badgeText"), QString{}},
                       {QStringLiteral("progress"), -1.0},
                       {QStringLiteral("urgent"), false},
                       {QStringLiteral("temporaryStatus"), m_temporary.value(id).text}};
    if (!told) return result;
    if (values.value(QStringLiteral("count-visible")).toBool()
        && values.value(QStringLiteral("count")).toLongLong() > 0)
        result[QStringLiteral("badgeText")] = values.value(QStringLiteral("count")).toString();
    if (values.value(QStringLiteral("progress-visible")).toBool()
        && values.contains(QStringLiteral("progress")))
        result[QStringLiteral("progress")] = values.value(QStringLiteral("progress"));
    result[QStringLiteral("urgent")] = values.value(QStringLiteral("urgent"), false);
    return result;
}
}
