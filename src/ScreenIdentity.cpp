// Stable screen identities and the screen a saved panel resolves to.
#include "ScreenIdentity.h"

#include <QCryptographicHash>
#include <QScreen>
#include <QtGlobal>

#include <utility>

namespace ArchDock
{
QString persistentScreenId(const QScreen *screen)
{
    if (!screen)
    {
        return {};
    }

    const QString serial = screen->serialNumber().trimmed();
    if (!serial.isEmpty())
    {
        const QByteArray identity = (screen->manufacturer().trimmed() + QChar::Null +
                                     screen->model().trimmed() + QChar::Null + serial)
                                        .toUtf8();
        return QStringLiteral("edid:") + QCryptographicHash::hash(
            identity,
            QCryptographicHash::Sha256).toHex();
    }

    const QString outputName = screen->name().trimmed();
    return outputName.isEmpty() ? QString{} : QStringLiteral("output:") + outputName;
}

ScreenResolution resolveScreen(const QStringList &screenIds,
                               const QString &requestedScreenId,
                               int fallbackIndex)
{
    if (screenIds.isEmpty())
    {
        return {};
    }

    const int boundedFallback = qBound(0, fallbackIndex, screenIds.size() - 1);
    if (!requestedScreenId.isEmpty())
    {
        if (screenIds.at(boundedFallback) == requestedScreenId)
        {
            return {boundedFallback, ScreenResolutionReason::StableIdMatch, false};
        }

        const int matchedIndex = screenIds.indexOf(requestedScreenId);
        if (matchedIndex >= 0)
        {
            return {matchedIndex, ScreenResolutionReason::StableIdMatch, false};
        }
    }

    const ScreenResolutionReason reason = fallbackIndex == boundedFallback
        ? ScreenResolutionReason::StoredIndexFallback
        : ScreenResolutionReason::BoundedIndexFallback;
    return {boundedFallback, reason, true};
}

int resolvedScreenIndex(const QStringList &screenIds,
                        const QString &requestedScreenId,
                        int fallbackIndex)
{
    return resolveScreen(screenIds, requestedScreenId, fallbackIndex).index;
}

QList<Monitor> monitorsPresent(const QList<QScreen *> &screens)
{
    QList<Monitor> present;
    for (const QScreen *screen : screens)
    {
        const QString maker = screen->manufacturer().trimmed(), model = screen->model().trimmed();
        present.append({persistentScreenId(screen),
                        maker.isEmpty() || model.isEmpty() ? QString{} : maker + QLatin1Char('\n') + model});
    }
    return present;
}

namespace
{
// Those named by their connector whose make and model are known.
QList<Monitor> tellable(QList<Monitor> present)
{
    present.removeIf([](const Monitor &monitor) { return monitor.kind.isEmpty() || !monitor.id.startsWith(QStringLiteral("output:")); });
    return present;
}
}

MonitorsSeen withMonitorsSeen(MonitorsSeen seen, const QList<Monitor> &present, const QStringList &kept)
{
    QStringList kinds;
    for (const Monitor &monitor : tellable(present))
    {
        if (kinds.contains(monitor.kind) && !seen.twins.contains(monitor.kind))
            seen.twins.append(monitor.kind);
        kinds.append(monitor.kind);
        if (!kept.contains(monitor.id))
            seen.kinds.insert(monitor.id, monitor.kind);
    }
    return seen;
}

QHash<QString, QString> monitorsMoved(const MonitorsSeen &seen, const QList<Monitor> &present, const QStringList &named)
{
    const MonitorsSeen now = withMonitorsSeen({{}, seen.twins}, present);
    QHash<QString, QString> moved;
    for (const QString &id : named)
    {
        const QString kind = seen.kinds.value(id), there = now.kinds.key(kind);
        if (!kind.isEmpty() && !there.isEmpty() && there != id && !now.twins.contains(kind))
            moved.insert(id, there);
    }
    // Where another panel stays, that one may belong; so where one cannot go,
    // those that would go to its place cannot either.
    for (bool again = true; std::exchange(again, false);)
        for (const QString &id : moved.keys())
            if (const QString there = moved.value(id); named.contains(there) && !moved.contains(there))
                again = moved.remove(id);
    return moved;
}

QStringList withAnotherMonitor(const MonitorsSeen &seen, const QList<Monitor> &present, const QStringList &named)
{
    QStringList ids;
    for (const Monitor &monitor : tellable(present))
    {
        const QString kind = seen.kinds.value(monitor.id);
        if (named.contains(monitor.id) && !kind.isEmpty() && kind != monitor.kind)
            ids.append(monitor.id);
    }
    return ids;
}
}
