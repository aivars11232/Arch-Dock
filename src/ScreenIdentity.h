#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

class QScreen;

// Which screen a panel belongs on, across reboots and reconnections. A screen
// is named by a hash of its EDID manufacturer, model and serial, or by its
// output name when it has none; a saved panel finds its screen by that name
// first and falls back to its saved index.
namespace ArchDock
{
enum class ScreenResolutionReason
{
    NoScreens,
    StableIdMatch,
    StoredIndexFallback,
    BoundedIndexFallback,
};

struct ScreenResolution
{
    int index = -1;
    ScreenResolutionReason reason = ScreenResolutionReason::NoScreens;
    bool usedFallback = false;
};

QString persistentScreenId(const QScreen *screen);
ScreenResolution resolveScreen(const QStringList &screenIds,
                               const QString &requestedScreenId,
                               int fallbackIndex);
int resolvedScreenIndex(const QStringList &screenIds,
                        const QString &requestedScreenId,
                        int fallbackIndex);

// A monitor without a serial number (on Wayland none has one) is named by the
// connector it is at, so the same one at another connector has another name.
// These tell it by its make and model.
struct Monitor
{
    QString id;   // persistentScreenId()
    QString kind; // make and model, empty where either is not known
};
struct MonitorsSeen
{
    // The kind of each that was there, by its id, and the kinds of which there
    // were two at once: of those none can be told from the other.
    QHash<QString, QString> kinds;
    QStringList twins;

    bool operator==(const MonitorsSeen &) const = default;
};
QList<Monitor> monitorsPresent(const QList<QScreen *> &screens);
// With those that are there now, but for the ids `kept` as they were.
MonitorsSeen withMonitorsSeen(MonitorsSeen seen, const QList<Monitor> &present, const QStringList &kept = {});
// Of the ids the panels have (`named`), those whose monitor is at another
// connector now, each with its new one. Not one that is away or cannot be told,
// nor one at a connector where a panel stays that may belong there. All at once:
// with two monitors at each other's connectors, or each at the next one, a panel
// goes to a place another one leaves.
QHash<QString, QString> monitorsMoved(const MonitorsSeen &seen, const QList<Monitor> &present, const QStringList &named);
// Of the ids `named`, those where another monitor is now.
QStringList withAnotherMonitor(const MonitorsSeen &seen, const QList<Monitor> &present, const QStringList &named);
}
