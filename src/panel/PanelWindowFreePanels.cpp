// PanelWindow: free panels. Each free panel is an Arch Dock applet that Plasma
// hosts on the desktop; this creates, finds, verifies, configures and removes
// those hosts through Plasma scripts and keeps the registry in step with
// them.

#include "PanelWindow.h"
#include "PanelWindowHelpers.h"

#include "../persistence/PendingRemovalStore.h"
#include "../persistence/RemovedPanelStore.h"
#include "../presets/PresetApplication.h"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusInterface>
#include <QDBusReply>
#include <QDebug>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QScreen>
#include <QSysInfo>

#include <algorithm>
#include <limits>
#include <optional>
#include <unistd.h>
#include "updates/UpdateHold.h"

using PanelWindowHelpers::plasmaScriptStringLiteral;

namespace
{
// How long a removal report may wait to be confirmed and carried out: ten
// minutes (ARCHDOCK_REMOVAL_REPORT_LIFETIME_MS shortens it for tests).
qint64 removalReportLifetime()
{
    bool ok = false;
    const int chosen = qEnvironmentVariableIntValue("ARCHDOCK_REMOVAL_REPORT_LIFETIME_MS", &ok);
    return ok && chosen > 0 ? chosen : qint64(10) * 60 * 1000;
}

// How long after Plasma or Arch Dock started a widget not found, or one
// reported removed, is not taken for one deleted: ninety seconds
// (ARCHDOCK_START_GRACE_MS shortens it for tests).
qint64 startGrace()
{
    bool ok = false;
    const int chosen = qEnvironmentVariableIntValue("ARCHDOCK_START_GRACE_MS", &ok);
    return ok && chosen > 0 ? chosen : qint64(90000);
}

// The running plasmashell: its process number, and when it started, in clock
// ticks since the computer did; unknown when it cannot be read.
struct PlasmaProcess
{
    uint number = 0;
    qulonglong startTicks = 0;
};
std::optional<PlasmaProcess> plasmaProcess()
{
    QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
    if (!bus) return std::nullopt;
    const QDBusReply<uint> pid = bus->servicePid(QStringLiteral("org.kde.plasmashell"));
    if (!pid.isValid() || pid.value() == 0) return std::nullopt;
    QFile stat(QStringLiteral("/proc/%1/stat").arg(pid.value()));
    if (!stat.open(QIODevice::ReadOnly)) return std::nullopt;
    // The start time is the 22nd field, the 20th after the name in brackets.
    const QByteArray text = stat.readAll();
    const qsizetype nameEnd = text.lastIndexOf(')');
    if (nameEnd < 0) return std::nullopt;
    bool ok = false;
    const qulonglong startTicks = text.mid(nameEnd + 2).split(' ').value(19).toULongLong(&ok);
    if (!ok) return std::nullopt;
    return PlasmaProcess{pid.value(), startTicks};
}

// How long the running plasmashell has been running, in seconds; unknown
// when it cannot be read.
std::optional<double> plasmaShellAge()
{
    const std::optional<PlasmaProcess> plasma = plasmaProcess();
    QFile uptime(QStringLiteral("/proc/uptime"));
    if (!plasma || !uptime.open(QIODevice::ReadOnly)) return std::nullopt;
    bool ok = false;
    const double sinceBoot = uptime.readAll().split(' ').value(0).toDouble(&ok);
    const long ticksPerSecond = sysconf(_SC_CLK_TCK);
    if (!ok || ticksPerSecond <= 0) return std::nullopt;
    return sinceBoot - double(plasma->startTicks) / double(ticksPerSecond);
}

// What names this run of plasmashell and no other, for what is only true
// while it runs; empty when it is not known.
QString plasmaRun()
{
    const std::optional<PlasmaProcess> plasma = plasmaProcess();
    const QByteArray boot = QSysInfo::bootUniqueId();
    if (!plasma || boot.isEmpty()) return {};
    return QStringLiteral("%1/%2/%3").arg(QString::fromLatin1(boot)).arg(plasma->number).arg(plasma->startTicks);
}

ArchDock::FreePanelRemovalOutcome freePanelRemovalOutcome(
    const std::optional<int> &marker)
{
    if (!marker.has_value())
    {
        return ArchDock::FreePanelRemovalOutcome::QueryFailed;
    }
    if (*marker == 1)
    {
        return ArchDock::FreePanelRemovalOutcome::Removed;
    }
    if (*marker == 2)
    {
        return ArchDock::FreePanelRemovalOutcome::AlreadyAbsent;
    }
    return ArchDock::FreePanelRemovalOutcome::Refused;
}
}

void PanelWindow::synchronizeFreePanels(const QString &leftAlone)
{
    if (profileBusy()) return;

    ArchDock::FreePanelController controller(
        m_panelRegistry, freePanelHostOperations());
    // A free panel goes away only when its owner removes its widget (see
    // checkRequestedRemovals); a profile keeps its own copy. A widget that is
    // simply gone - Plasma lost it, say over a restart - is put back at the
    // panel's place with its current settings, once it has been missing on
    // checks at least half a minute apart. For ninety seconds after the
    // backend or Plasma starts nothing is put back, since Plasma may not
    // have restored its layout yet.
    const bool grace = m_freeHostGraceClock.isValid() && m_freeHostGraceClock.elapsed() < startGrace();
    bool recheck = false;
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        if (m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() !=
                QStringLiteral("free") ||
            panelId == leftAlone || m_removalRequested.contains(panelId))
        {
            continue;
        }

        const auto before = m_panelRegistry.panelDefinition(panelId);
        const ArchDock::FreePanelLifecycleResult result = controller.synchronize(panelId, false);
        // Found on another screen's desktop, where its owner dragged it while
        // Panel Studio showed a draft of it: it goes back to its place there.
        const auto now = m_panelRegistry.panelDefinition(panelId);
        if (before && now && before->host.freeDesktopContainmentId >= 0 && now->host.freeDesktopContainmentId >= 0 &&
            before->host.freeDesktopContainmentId != now->host.freeDesktopContainmentId)
        {
            if (m_studioDraftHost.panelId == panelId)
                m_studioDraftHost.followTo(now->host);
            for (StudioDraftHost &waiting : m_studioDraftRestores)
            {
                if (waiting.panelId == panelId)
                    waiting.followTo(now->host);
            }
        }
        if (result.success && result.outcome == ArchDock::FreePanelLifecycleOutcome::Deferred)
        {
            const auto missing = m_missingFreeHosts.constFind(panelId);
            if (missing == m_missingFreeHosts.constEnd())
            {
                QElapsedTimer since;
                since.start();
                m_missingFreeHosts.insert(panelId, since);
                qInfo() << "The desktop widget of free panel" << panelId
                        << "is not in Plasma's layout; checking again before putting it back.";
                recheck = true;
            }
            else if (grace || missing->elapsed() < 30000)
            {
                recheck = true;
            }
            else if (!m_restoredFreeHosts.contains(panelId))
            {
                m_restoredFreeHosts.insert(panelId);
                restoreFreePanelHost(controller, panelId);
            }
            continue;
        }
        // Plasma did not answer: nothing is known of the widget, so one
        // missing before stays noted. A Plasma that is gone is not asked
        // again; its return starts a new look.
        if (result.outcome == ArchDock::FreePanelLifecycleOutcome::QueryFailed)
        {
            qWarning() << "Could not ask Plasma about the widget of free panel"
                       << panelId << result.errorCode;
            const QDBusConnectionInterface *bus = QDBusConnection::sessionBus().interface();
            recheck = recheck || (bus && bus->isServiceRegistered(QStringLiteral("org.kde.plasmashell")).value());
            continue;
        }
        m_missingFreeHosts.remove(panelId);
        if (!result.success)
        {
            qWarning() << "Could not synchronize the free-panel Plasma host for"
                       << panelId << result.errorCode;
        }
        // Detached: a record that let go of its widget, left by an older
        // version or by a removal that could not finish.
        else if (result.outcome == ArchDock::FreePanelLifecycleOutcome::Detached)
        {
            // Its settings are kept first; without a kept copy it stays.
            const QVariantMap kept = m_panelRegistry.panelSnapshot(panelId);
            const QString cause = QStringLiteral("its widget was no longer on the desktop");
            QString keepError;
            const QString keptKey = keepRemovedPanelSettings(kept, cause, &keepError);
            if (keptKey.isEmpty())
                qWarning() << "Free panel" << panelId << "whose widget was no longer on the desktop stays:"
                           << "its settings could not be kept:" << keepError;
            else if (m_panelRegistry.removeDetachedFreePanel(panelId))
                reportRemovedPanel(kept, cause);
            else
            {
                forgetKeptPanelSettings(keptKey);
                qWarning() << "Could not remove free panel" << panelId
                           << "whose widget was no longer on the desktop.";
            }
        }
    }
    if (recheck && !m_freeHostRetryTimer.isActive())
    {
        m_freeHostRetryTimer.start();
    }
}

void PanelWindow::restoreFreePanelHost(const ArchDock::FreePanelController &controller,
                                       const QString &panelId)
{
    // The panel's saved screen where it still exists, else the dock's screen.
    const QList<QScreen *> screens = QGuiApplication::screens();
    const int savedScreen = m_panelRegistry.panelValue(panelId, QStringLiteral("screen")).toInt();
    const int screenIndex = screens.isEmpty()
        ? -1
        : qBound(0, savedScreen >= 0 && savedScreen < screens.size() ? savedScreen : m_settings.monitorIndex(),
                 screens.size() - 1);
    const ArchDock::FreePanelCreationResult result = controller.restore(panelId, screenIndex);
    if (!result.success)
    {
        qWarning() << "Could not put free panel" << panelId << "back on the desktop:"
                   << result.errorCode << result.failureStage << result.rollbackErrorCode;
        return;
    }
    m_missingFreeHosts.remove(panelId);
    qInfo() << "The desktop widget of free panel" << panelId
            << "was gone from Plasma; the panel is back on the desktop.";
    moveFreePanelToSavedPlace(panelId);
}

void PanelWindow::moveFreePanelToSavedPlace(const QString &panelId)
{
    // Where it stood; its size follows its look. A refused move leaves the
    // widget where Plasma placed it.
    if (const auto definition = runtimePanelDefinition(panelId))
    {
        const QVariantMap legacy = definition->toLegacyMap();
        const QVariantMap geometry{
            {QStringLiteral("height"), legacy.value(QStringLiteral("height"), 420).toDouble()},
            {QStringLiteral("width"), legacy.value(QStringLiteral("width"), 420).toDouble()},
            {QStringLiteral("x"), legacy.value(QStringLiteral("x"), 0).toDouble()},
            {QStringLiteral("y"), legacy.value(QStringLiteral("y"), 0).toDouble()}};
        QString geometryError;
        if (!setPresetFreeHostGeometry(*definition, geometry, &geometryError))
            qWarning() << "Free panel" << panelId << "is back on the desktop but not at its place:"
                       << geometryError;
    }
}

bool PanelWindow::removalUnderWay(const ArchDock::PanelDefinition &panel) const
{
    const auto report = m_removalRequested.constFind(panel.identity.id);
    return report != m_removalRequested.constEnd() && !report->putBack && !report->ownerToken.isEmpty() &&
        report->ownerToken == ArchDock::ProfileApplyTransaction::hostToken(panel);
}

void PanelWindow::panelRemovalRequested(const QString &panelId, bool removing)
{
    panelRemovalReported(panelId, removing, -1);
}

void PanelWindow::panelRemovalReported(const QString &panelId, bool removing, int appletId)
{
    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return;
    }
    // A bar of Arch Dock's own is removed by Arch Dock only: its widget
    // going away (the bar host closing, or rebuilding the bar) says nothing.
    if (barHosted(panelId))
    {
        return;
    }
    // Only the panel's own widget speaks for it. A second copy of the panel
    // (one put back while Plasma later restored the first, say) or a widget
    // Arch Dock itself took away going, or coming back, is not the panel
    // being removed or kept.
    const bool free = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() ==
        QStringLiteral("free");
    const int ownApplet = free
        ? m_panelRegistry.panelValue(panelId, QStringLiteral("freeDockAppletId")).toInt()
        : m_panelRegistry.panelValue(panelId, QStringLiteral("nativeDockAppletId")).toInt();
    if (appletId >= 0 && ownApplet >= 0 && appletId != ownApplet)
    {
        if (removing)
            qInfo().noquote() << QStringLiteral("A second copy of panel %1 (widget %2) was removed from Plasma; "
                                                "the panel itself (widget %3) stays.")
                                     .arg(panelId).arg(appletId).arg(ownApplet);
        return;
    }
    if (!removing)
    {
        endRemovalReport(panelId);
        // Kept after all: an editing in Plasma that waited for the removal
        // is taken now (one still open goes on).
        resumePlasmaPanelEdits();
        return;
    }
    // An editing of a panel being removed in Plasma waits for the removal:
    // undone, what it changed is taken; done, it goes with the panel.
    PendingRemoval pending;
    pending.appletId = appletId;
    pending.ownerToken = panelOwnershipToken(panelId);
    pending.received.start();
    // Plasma has only just started and is still setting up its layout (as
    // when the owner's panel was lost on 31 October): a widget going away
    // now is not taken for its owner removing the panel. It is watched like
    // any report (Plasma keeps a widget while its removal can still be
    // undone, so one early look would not do), and a widget confirmed gone
    // is put back instead. Arch Dock starting next to a Plasma that has run
    // for a while (started by this very report, say) takes the report as
    // it is; when Plasma's age is unknown, the start of either counts.
    if (m_freeHostGraceClock.isValid() && m_freeHostGraceClock.elapsed() < startGrace())
    {
        const std::optional<double> plasmaAge = plasmaShellAge();
        if (!plasmaAge.has_value() || *plasmaAge < 120.0)
        {
            qInfo() << "Panel" << panelId
                    << "was reported removed while Plasma or Arch Dock was starting;"
                    << "it is put back if it is really gone.";
            pending.putBack = true;
        }
    }
    m_removalRequested.insert(panelId, pending);
    saveRemovalReports();
    if (!m_removalCheckTimer.isActive())
    {
        m_removalCheckTimer.start();
    }
}

void PanelWindow::endRemovalReport(const QString &panelId)
{
    if (m_removalRequested.remove(panelId))
        saveRemovalReports();
}

void PanelWindow::saveRemovalReports() const
{
    // A panel put back once its widget is gone needs no report for that at
    // the next start, and one without a token could not be told from a newer
    // panel with its id.
    QList<ArchDock::PendingRemovalStore::Removal> waiting;
    for (auto report = m_removalRequested.cbegin(); report != m_removalRequested.cend(); ++report)
    {
        if (!report->putBack && !report->ownerToken.isEmpty())
            waiting.append(ArchDock::PendingRemovalStore::Removal{
                report.key(), report->appletId, report->ownerToken});
    }
    QString error;
    const ArchDock::PendingRemovalStore store;
    if (!store.save(waiting.isEmpty() ? QString{} : plasmaRun(), waiting, &error))
        qWarning() << "The removals waited for could not be written down; should Arch Dock stop before"
                   << "they are over, the panels come back:" << error;
}

void PanelWindow::takeUpRemovalReports()
{
    const ArchDock::PendingRemovalStore store;
    if (store.isEmpty())
        return;
    QString error;
    const QList<ArchDock::PendingRemovalStore::Removal> written = store.removals(plasmaRun(), &error);
    if (!error.isEmpty())
        qWarning() << "The removals waited for when Arch Dock stopped could not be read:" << error;
    for (const ArchDock::PendingRemovalStore::Removal &removal : written)
    {
        if (!m_panelRegistry.panelIds().contains(removal.panelId) ||
            panelOwnershipToken(removal.panelId) != removal.ownerToken)
        {
            continue;
        }
        PendingRemoval pending;
        pending.appletId = removal.appletId;
        pending.ownerToken = removal.ownerToken;
        pending.received.start();
        m_removalRequested.insert(removal.panelId, pending);
        qInfo() << "Panel" << removal.panelId
                << "was being removed in Plasma when Arch Dock stopped; its removal is waited for.";
    }
    // Those of another Plasma, or of a panel gone since, are dropped.
    saveRemovalReports();
    if (!m_removalRequested.isEmpty())
        m_removalCheckTimer.start();
}

void PanelWindow::checkRequestedRemovals()
{
    if (profileBusy()) return;

    ArchDock::FreePanelController controller(
        m_panelRegistry, freePanelHostOperations());
    // Plasma may still be loading its layout after it or Arch Dock started:
    // a widget not found yet is not a widget deleted.
    const bool grace = m_freeHostGraceClock.isValid() && m_freeHostGraceClock.elapsed() < startGrace();
    const qint64 lifetime = removalReportLifetime();
    // The desktop is synchronized again only when a look changed something:
    // doing it on every look would start the edge panels' recovery over
    // each time, and its last attempt, the one that remakes a missing Plasma
    // panel, would never come while a report waits.
    bool changed = false;
    const QStringList requested = m_removalRequested.keys();
    for (const QString &panelId : requested)
    {
        // The calls below ask Plasma and can let other events run, which may
        // add or drop reports: each is read as a copy and written back.
        if (!m_removalRequested.contains(panelId))
            continue;
        if (!m_panelRegistry.panelIds().contains(panelId))
        {
            endRemovalReport(panelId);
            changed = true;
            continue;
        }
        PendingRemoval pending = m_removalRequested.value(panelId);
        // A newer panel that took the same id is not the one reported (a
        // record let go of its widget has no token, and stays the same one).
        const QString token = panelOwnershipToken(panelId);
        if (!token.isEmpty() && token != pending.ownerToken)
        {
            endRemovalReport(panelId);
            changed = true;
            continue;
        }
        const auto keepWaiting = [this, &panelId, &changed, lifetime](const PendingRemoval &state)
        {
            if (state.received.elapsed() > lifetime)
            {
                endRemovalReport(panelId);
                changed = true;
                if (state.putBack)
                    qInfo() << "Panel" << panelId << "stays: its widget was not removed after all.";
                else
                    qInfo() << "Panel" << panelId
                            << "stays: the removal reported for it was neither confirmed nor finished in time.";
                return;
            }
            const auto found = m_removalRequested.find(panelId);
            if (found != m_removalRequested.end())
                *found = state;
        };
        if (grace)
        {
            keepWaiting(pending);
            continue;
        }
        // Gone means deleted by Plasma: while a removal can still be undone,
        // the widget or the Plasma panel is still there.
        const bool free = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() ==
            QStringLiteral("free");
        if (free)
        {
            const ArchDock::FreePanelLifecycleResult result = controller.synchronize(panelId, false);
            if (!result.success)
            {
                // Plasma did not answer, or answered twice: nothing is decided.
                keepWaiting(pending);
                continue;
            }
            // Deferred: its widget is not in Plasma's layout. Detached: an
            // earlier try here let go of it already, then could not finish.
            if (result.outcome != ArchDock::FreePanelLifecycleOutcome::Deferred &&
                result.outcome != ArchDock::FreePanelLifecycleOutcome::Detached)
            {
                // Still on the desktop: the removal was undone, or never was.
                pending.missingSince.invalidate();
                keepWaiting(pending);
                continue;
            }
        }
        else
        {
            // A panel with no Plasma panel recorded has nothing to be found
            // gone: the report ends, and the recovery looks after the panel.
            const int native = nativePanelId(panelId);
            if (native < 0)
            {
                endRemovalReport(panelId);
                changed = true;
                continue;
            }
            const std::optional<bool> exists = nativePanelExistence(native);
            if (!exists.has_value())
            {
                keepWaiting(pending);
                continue;
            }
            if (*exists)
            {
                // The Plasma panel is there. Without its own Arch Dock widget
                // (only the widget was removed), the panel is not going: the
                // report ends and the widget is put back.
                const int dock = nativeDockAppletId(panelId);
                const std::optional<bool> present = dock >= 0
                    ? nativeDockAppletPresent(panelId, native, dock) : std::optional<bool>(true);
                if (!present.has_value())
                {
                    // Plasma did not answer: nothing is decided.
                    keepWaiting(pending);
                    continue;
                }
                if (!*present)
                {
                    endRemovalReport(panelId);
                    // Put back at once; the widget was the panel's only word
                    // on an editing in Plasma, which the new one goes on with.
                    putBackLostWidget(panelId);
                    changed = true;
                    qInfo() << "Edge panel" << panelId
                            << "lost only its Arch Dock widget, not its Plasma panel; the widget is put back.";
                    continue;
                }
                pending.missingSince.invalidate();
                keepWaiting(pending);
                continue;
            }
        }
        // Gone: confirmed only by a second look at least half a minute later,
        // with Plasma's desktops loaded.
        if (!pending.missingSince.isValid())
        {
            pending.missingSince.start();
            keepWaiting(pending);
            continue;
        }
        if (pending.missingSince.elapsed() < 30000 || !plasmaDesktopsLoaded())
        {
            keepWaiting(pending);
            continue;
        }
        if (pending.putBack)
        {
            // Reported while starting, and really gone: put back, not
            // removed. An edge panel's Plasma panel is made again by the
            // recovery the desktop synchronization below schedules; an
            // editing in Plasma its widget reported went with it, and is
            // let go so as not to hold that recovery up.
            endRemovalReport(panelId);
            if (!free)
                forgetPanelInteraction(panelId);
            // The recovery leaves a panel with a trial alone.
            endPresetTrialOf(panelId);
            changed = true;
            qInfo() << "Panel" << panelId
                    << "lost its widget while Plasma or Arch Dock was starting; it is put back.";
            if (free)
            {
                m_missingFreeHosts.remove(panelId);
                if (!m_restoredFreeHosts.contains(panelId))
                {
                    m_restoredFreeHosts.insert(panelId);
                    restoreFreePanelHost(controller, panelId);
                }
            }
            continue;
        }
        // From here the report stays until the panel is gone from Arch Dock
        // too: a step that fails is tried again about half a minute later,
        // and the panel is not put back meanwhile.
        if (!free && m_panelRegistry.isBuiltIn(panelId))
        {
            // Bottom, Top and Side stay in the panel list, hidden.
            if (!m_panelRegistry.updatePanelChecked(panelId, {{QStringLiteral("visible"), false}}))
            {
                qWarning() << "Could not hide edge panel" << panelId
                           << "after its Plasma panel was removed; trying again shortly.";
                pending.missingSince.start();
                keepWaiting(pending);
                continue;
            }
            endRemovalReport(panelId);
            // Its widget went with its Plasma panel, and so did a trial on it.
            forgetPanelInteraction(panelId);
            endPresetTrialOf(panelId);
            changed = true;
            qInfo() << "Edge panel" << panelId << "is hidden: its Plasma panel was removed.";
            continue;
        }
        // Its settings are kept before its record goes; without a kept copy
        // nothing is deleted (the report is looked at again later).
        const QVariantMap kept = m_panelRegistry.panelSnapshot(panelId);
        const QString cause = free ? QStringLiteral("its widget was removed in Plasma")
                                   : QStringLiteral("its Plasma panel was removed");
        QString keepError;
        const QString keptKey = keepRemovedPanelSettings(kept, cause, &keepError);
        if (keptKey.isEmpty())
        {
            qWarning().noquote() << QStringLiteral("Panel %1 is not removed: its settings could not be kept (%2).")
                                        .arg(panelId, keepError);
            pending.missingSince.invalidate();
            keepWaiting(pending);
            continue;
        }
        bool removed = false;
        if (free)
        {
            const ArchDock::FreePanelLifecycleResult detached = controller.synchronize(panelId, true);
            removed = detached.success && detached.outcome == ArchDock::FreePanelLifecycleOutcome::Detached
                && m_panelRegistry.removeDetachedFreePanel(panelId);
            m_missingFreeHosts.remove(panelId);
        }
        else
        {
            removed = m_panelRegistry.removePanel(panelId) && !m_panelRegistry.panelIds().contains(panelId);
        }
        // The record changed either way (a free one may have let go of its
        // widget even when it could not be deleted).
        changed = true;
        if (removed)
        {
            endRemovalReport(panelId);
            endPresetTrialOf(panelId);
            reportRemovedPanel(kept, cause);
        }
        else
        {
            forgetKeptPanelSettings(keptKey);
            qWarning() << "Could not remove panel" << panelId << "after Plasma removed it; trying again shortly.";
            pending.missingSince.start();
            keepWaiting(pending);
        }
    }
    if (m_removalRequested.isEmpty())
    {
        m_removalCheckTimer.stop();
    }
    // An editing that waited for a removal now settled is taken (the panel
    // kept) or let go (the panel gone).
    resumePlasmaPanelEdits();
    if (changed)
        updateDesktopSuite();
}

bool PanelWindow::plasmaDesktopsLoaded() const
{
    const std::optional<int> count = evaluatePlasmaScriptResultOptional(
        QStringLiteral("print('ARCHDOCK_RESULT:' + String(desktops().length));"));
    return count.has_value() && *count > 0;
}

QString PanelWindow::panelOwnershipToken(const QString &panelId) const
{
    const bool free = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() ==
        QStringLiteral("free");
    return m_panelRegistry.panelValue(panelId, free ? QStringLiteral("freeOwnershipToken")
                                                    : QStringLiteral("nativeOwnershipToken"))
        .toString().trimmed();
}

QString PanelWindow::keepRemovedPanelSettings(const QVariantMap &record, const QString &cause,
                                              QString *error)
{
    if (record.isEmpty())
    {
        if (error) *error = QStringLiteral("removed-panel-record-empty");
        return {};
    }
    const QStringList listed = m_panelRegistry.panelIds();
    const qsizetype place = listed.indexOf(record.value(QStringLiteral("id")).toString());
    ArchDock::RemovedPanelStore store;
    return store.keep(record, cause, error, place < 0 ? QStringList{} : listed.mid(place + 1));
}

void PanelWindow::forgetKeptPanelSettings(const QString &key)
{
    ArchDock::RemovedPanelStore store;
    QString error;
    if (!store.forget(key, &error))
        qWarning() << "A kept copy of a panel that was not removed stays listed:" << error;
}

void PanelWindow::reportRemovedPanel(const QVariantMap &record, const QString &cause)
{
    // Its widget went with it; a profile that brings the same number
    // back starts clean.
    forgetPanelInteraction(record.value(QStringLiteral("id")).toString());
    // The removal has gone through: only now does the oldest kept panel
    // make room for this one.
    ArchDock::RemovedPanelStore store;
    QString trimError;
    if (!store.trim(&trimError))
        qWarning() << "The list of removed panels could not be shortened:" << trimError;
    qInfo().noquote() << QStringLiteral("Panel \"%1\" (%2) is removed: %3. Its settings are kept; "
                                        "Panel Studio can bring it back (Panels, then Bring back).")
                             .arg(record.value(QStringLiteral("name")).toString(),
                                  record.value(QStringLiteral("id")).toString(), cause);
}

QVariantMap PanelWindow::createFreePanel()
{
    // While an update runs nothing is changed (UpdateHold), so the restart
    // that ends it cuts off nothing.
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    if (profileBusy()) return profileRefusedChange();

    const QList<QScreen *> screens = QGuiApplication::screens();
    ArchDock::FreePanelCreationRequest request;
    request.origin = ArchDock::FreePanelCreationOrigin::Studio;
    request.screenIndex = screens.isEmpty()
        ? -1
        : qBound(0, m_settings.monitorIndex(), screens.size() - 1);

    const ArchDock::FreePanelCreationResult result = createFreePanelTransaction(request);
    if (result.success)
    {
        showPanelSettings(result.panelId);
    }
    else
    {
        qWarning() << "Could not create the free-panel Plasma desktop host:"
                   << result.errorCode << result.failureStage
                   << result.rollbackErrorCode;
    }
    return result.toVariantMap();
}

QVariantMap PanelWindow::createFreePanelFromTemplate(
    int containmentId,
    const QString &ownershipToken)
{
    if (const QVariantMap refusal = refusedTemplate(ownershipToken, QStringLiteral("free")); !refusal.isEmpty())
        return refusal;

    ArchDock::FreePanelCreationRequest request;
    request.origin = ArchDock::FreePanelCreationOrigin::TemplateBridge;
    request.bridgeContainmentId = containmentId;
    request.ownershipToken = ownershipToken;

    const ArchDock::FreePanelCreationResult result = createFreePanelTransaction(request);
    if (result.success)
    {
        showPanelSettings(result.panelId);
    }
    else
    {
        qWarning() << "Could not complete the free-panel template transaction:"
                   << result.errorCode << result.failureStage
                   << result.rollbackErrorCode;
    }
    return result.toVariantMap();
}

QVariantMap PanelWindow::adoptFreePanelApplet(
    int desktopContainmentId,
    int dockAppletId)
{
    // A widget added while an update runs asks again when Arch Dock is back.
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    if (profileBusy()) return profileRefusedChange();

    ArchDock::FreePanelCreationRequest request;
    request.origin = ArchDock::FreePanelCreationOrigin::ExistingApplet;
    request.existingDesktopContainmentId = desktopContainmentId;
    request.existingDockAppletId = dockAppletId;

    const ArchDock::FreePanelCreationResult result = createFreePanelTransaction(request);
    if (result.success)
    {
        showPanelSettings(result.panelId);
    }
    else
    {
        qWarning() << "Could not adopt the requesting free-panel desktop applet:"
                   << result.errorCode << result.failureStage
                   << result.rollbackErrorCode;
    }
    return result.toVariantMap();
}

ArchDock::FreePanelCreationResult PanelWindow::createFreePanelTransaction(
    const ArchDock::FreePanelCreationRequest &request, bool withPresetDefaults)
{
    notePlasmaPanelNumbers(ArchDock::PanelNumberStore::Kind::Free);
    ArchDock::FreePanelController controller(
        m_panelRegistry, freePanelHostOperations());
    const auto result = controller.create(request);
    if (withPresetDefaults && result.success && result.status != QStringLiteral("existing"))
    {
        QString defaultError;
        if (!applyPresetDefaultsToNewPanel(result.panelId, &defaultError))
            qWarning() << "Could not apply preset defaults to the new free panel" << result.panelId << defaultError;
        // Plasma chose its place. The widget tells of moves only once it has
        // stood a few seconds, so that place is read here, grown as it is then.
        savePlaceOfNewFreePanel(result.panelId);
    }
    return result;
}

bool PanelWindow::applyPresetDefaultsToNewPanel(const QString &panelId, QString *errorCode)
{
    using namespace ArchDock;
    const PresetDefaultStore store;
    auto defaults = store.load(errorCode);
    if (!defaults) return false;
    // A default whose preset is gone counts as none: the other still applies.
    const auto dropMissing = [this](const QString &kind, QString &presetId) {
        if (presetId.isEmpty() || !presetResource(kind, presetId).isEmpty()) return;
        qWarning() << "The default" << kind << "preset is not there and is left out:" << presetId;
        presetId.clear();
    };
    dropMissing(QStringLiteral("panel"), defaults->panelPresetId);
    dropMissing(QStringLiteral("icon"), defaults->iconPresetId);
    // So does one this panel cannot wear: a free panel's preset on an edge
    // panel, or the other way.
    const auto leavePanelPresetOut = [&](const QString &reason) {
        qWarning() << "The default panel preset is not for this panel and is left out:"
                   << defaults->panelPresetId << panelId << reason;
        defaults->panelPresetId.clear();
    };
    const auto created = m_panelRegistry.panelDefinition(panelId);
    const auto wanted = PanelPresetDefinition::fromVariantMap(
        presetResource(QStringLiteral("panel"), defaults->panelPresetId));
    if (created && wanted &&
        !wanted->compatibility.hostKinds.contains(PanelDefinition::hostKindName(created->host.kind)))
        leavePanelPresetOut(QStringLiteral("other-kind-of-panel"));
    if (defaults->panelPresetId.isEmpty() && defaults->iconPresetId.isEmpty()) return true;
    const auto prepare = [&] {
        const bool panel = !defaults->panelPresetId.isEmpty();
        return preparePresetPreview({{QStringLiteral("kind"), panel ? QStringLiteral("panel") : QStringLiteral("icon")},
            {QStringLiteral("presetId"), panel ? defaults->panelPresetId : defaults->iconPresetId},
            {QStringLiteral("panelId"), panelId},
            {QStringLiteral("useRecommendedIcons"), defaults->iconPresetId.isEmpty()}}, errorCode);
    };
    auto prepared = prepare();
    if (prepared && prepared->record.temporary)
    {
        prepared.reset();
        if (errorCode) *errorCode = QStringLiteral("new-panel-default-host-incompatible");
    }
    if (!prepared && !defaults->panelPresetId.isEmpty() && !defaults->iconPresetId.isEmpty())
    {
        leavePanelPresetOut(errorCode ? *errorCode : QString{});
        prepared = prepare();
    }
    if (!prepared) return false;
    if (!defaults->panelPresetId.isEmpty() && !defaults->iconPresetId.isEmpty())
    {
        const auto icons = preparePresetPreview({{QStringLiteral("kind"), QStringLiteral("icon")},
            {QStringLiteral("presetId"), defaults->iconPresetId}, {QStringLiteral("panelId"), panelId}}, errorCode);
        if (!icons || !icons->iconPreset) return false;
        prepared->recommendedIcons = icons->iconPreset;
        const auto draft = PresetApplication::preparePanel(prepared->draft.previousPanel, prepared->draft.previousGlobals,
            *prepared->panelPreset, {}, prepared->recommendedIcons, errorCode);
        if (!draft) return false;
        prepared->draft = *draft;
    }
    const auto operations = presetAuditionOperations();
    if (!operations.validateDraft(*prepared, errorCode)) return false;
    return operations.commitExisting(prepared->draft, errorCode);
}

ArchDock::FreePanelController::HostOperations PanelWindow::freePanelHostOperations() const
{
    ArchDock::FreePanelController::HostOperations operations;
    operations.verifiedBridgeScreen = [this](int containmentId, const QString &token)
    {
        return verifiedFreeTemplateBridgeScreen(containmentId, token);
    };
    operations.matchingHostCount = [this](const QString &panelId, const QString &token)
    {
        return freePanelHostMatchCount(panelId, token);
    };
    operations.panelHostCount = [this](const QString &panelId)
    {
        return freePanelWidgetCount(panelId);
    };
    operations.discoverOwnedHost = [this](const QString &panelId, const QString &token)
    {
        return discoverOwnedFreePanelHost(panelId, token);
    };
    operations.createConfiguredHost = [this](
        int screenIndex,
        const QString &panelId,
        const QString &token)
    {
        return createConfiguredFreePanelHost(screenIndex, panelId, token);
    };
    operations.configureAdoptedHost = [this](
        int containmentId,
        int appletId,
        const QString &panelId,
        const QString &token)
    {
        return configureAdoptedFreePanelHost(containmentId, appletId, panelId, token);
    };
    operations.verifyHost = [this](
        int containmentId,
        int appletId,
        const QString &panelId,
        const QString &token)
    {
        return freePanelHostVerification(containmentId, appletId, panelId, token);
    };
    operations.removeOwnedHost = [this](
        int containmentId,
        int appletId,
        const QString &panelId,
        const QString &token)
    {
        return removeOwnedFreePanelHost(containmentId, appletId, panelId, token);
    };
    operations.removeOwnedHostByIdentity = [this](
        const QString &panelId,
        const QString &token)
    {
        return removeOwnedFreePanelHostByIdentity(panelId, token);
    };
    operations.removeVerifiedBridge = [this](int containmentId, const QString &token)
    {
        return removeVerifiedFreeTemplateBridge(containmentId, token);
    };
    operations.screenIdForIndex = [this](int screenIndex)
    {
        return screenIdForIndex(screenIndex);
    };
    return operations;
}

std::optional<int> PanelWindow::verifiedFreeTemplateBridgeScreen(
    int containmentId,
    const QString &ownershipToken,
    const QString &action) const
{
    if (containmentId < 0 || ownershipToken.isEmpty())
    {
        return std::nullopt;
    }

    const QString script = QStringLiteral(R"JS(
const bridgePanel = panelById(%1);
let verifiedScreen = -1;
let matches = 0;
if (bridgePanel && Number(bridgePanel.id) === %1) {
    const controls = bridgePanel.widgets("org.archdock.control");
    for (let index = 0; index < controls.length; ++index) {
        const control = bridgePanel.widgetById(controls[index].id);
        if (!control || control.type !== "org.archdock.control")
            continue;
        control.currentConfigGroup = ["General"];
        if (String(control.readConfig("bootstrapAction", "")) ===
                %3 &&
            String(control.readConfig("bootstrapToken", "")) === %2 &&
            Number(control.readConfig("bootstrapPanelId", -1)) === %1) {
            const screen = Number(bridgePanel.screen);
            if (screen >= 0) {
                verifiedScreen = screen;
                ++matches;
            }
        }
    }
}
if (matches !== 1)
    verifiedScreen = -1;
print("ARCHDOCK_RESULT:" + String(verifiedScreen + 1));
)JS")
                               .arg(QString::number(containmentId), plasmaScriptStringLiteral(ownershipToken),
                                    plasmaScriptStringLiteral(action));
    const std::optional<int> marker = evaluatePlasmaScriptResultOptional(script);
    if (!marker.has_value() || *marker < 1)
    {
        return std::nullopt;
    }
    return screenIndexFromPlasma(*marker - 1);
}

std::optional<int> PanelWindow::freePanelHostMatchCount(
    const QString &panelId,
    const QString &ownershipToken) const
{
    if (panelId.isEmpty() || ownershipToken.isEmpty())
    {
        return std::nullopt;
    }

    const QString script = QStringLiteral(R"JS(
let matches = 0;
const allDesktops = desktops();
for (let desktopIndex = 0; desktopIndex < allDesktops.length; ++desktopIndex) {
    const desktop = desktopById(Number(allDesktops[desktopIndex].id));
    if (!desktop)
        continue;
    const docks = desktop.widgets("org.archdock.dock");
    for (let dockIndex = 0; dockIndex < docks.length; ++dockIndex) {
        const dock = desktop.widgetById(Number(docks[dockIndex].id));
        if (!dock || dock.type !== "org.archdock.dock")
            continue;
        dock.currentConfigGroup = ["General"];
        const bootstrap = String(dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
        if (String(dock.readConfig("panelId", "")) === %1 &&
            String(dock.readConfig("panelType", "")) === "empty" &&
            String(dock.readConfig("ownerToken", "")) === %2 &&
            (bootstrap === "false" || bootstrap === "0")) {
            ++matches;
        }
    }
}
print("ARCHDOCK_RESULT:" + String(matches));
)JS")
                               .arg(plasmaScriptStringLiteral(panelId))
                               .arg(plasmaScriptStringLiteral(ownershipToken));
    const std::optional<int> result = evaluatePlasmaScriptResultOptional(script);
    return result.has_value() && *result >= 0 ? result : std::nullopt;
}

void PanelWindow::notePlasmaPanelNumbers(ArchDock::PanelNumberStore::Kind kind)
{
    // The panel's own number in its ArchDock group, and the panel number every
    // Arch Dock widget carries, in panels and on desktops. Only whole ids of
    // the asked kind count, as in PanelNumberStore::numberOf.
    const QString script = QStringLiteral(R"JS(
const result = (function() {
    try {
        const pattern = new RegExp("^" + %1 + "-([1-9][0-9]{0,8})$");
        let highest = 0;
        const note = function(value) {
            const match = pattern.exec(String(value));
            if (match)
                highest = Math.max(highest, Number(match[1]));
        };
        const noteWidgets = function(holder) {
            const kinds = ["org.archdock.dock", "org.archdock.control"];
            for (let kindIndex = 0; kindIndex < kinds.length; ++kindIndex) {
                const found = holder.widgets(kinds[kindIndex]);
                for (let index = 0; index < found.length; ++index) {
                    const widget = holder.widgetById(Number(found[index].id));
                    if (!widget)
                        continue;
                    widget.currentConfigGroup = ["General"];
                    note(widget.readConfig("panelId", ""));
                }
            }
        };
        const allPanels = panels();
        for (let index = 0; index < allPanels.length; ++index) {
            const panel = panelById(Number(allPanels[index].id));
            if (!panel)
                continue;
            panel.currentConfigGroup = ["ArchDock"];
            note(panel.readConfig("panelId", ""));
            noteWidgets(panel);
        }
        const allDesktops = desktops();
        for (let index = 0; index < allDesktops.length; ++index) {
            const desktop = desktopById(Number(allDesktops[index].id));
            if (desktop)
                noteWidgets(desktop);
        }
        return highest;
    } catch (error) {
        return -1;
    }
})();
print("ARCHDOCK_RESULT:" + String(result));
)JS")
                               .arg(plasmaScriptStringLiteral(
                                   kind == ArchDock::PanelNumberStore::Kind::Free ? QStringLiteral("free")
                                                                                 : QStringLiteral("panel")));
    const std::optional<int> highest = evaluatePlasmaScriptResultOptional(script);
    if (!highest || *highest < 0)
    {
        qWarning() << "Plasma did not say which panel numbers its widgets carry; the new panel is made without it";
        return;
    }
    m_panelRegistry.notePanelNumbersShown(kind, *highest);
}

// Every Arch Dock widget on a desktop that shows this panel, whatever its
// owner token: a panel is never given a second widget.
std::optional<int> PanelWindow::freePanelWidgetCount(const QString &panelId) const
{
    if (panelId.isEmpty())
    {
        return std::nullopt;
    }

    const QString script = QStringLiteral(R"JS(
let matches = 0;
const allDesktops = desktops();
for (let desktopIndex = 0; desktopIndex < allDesktops.length; ++desktopIndex) {
    const desktop = desktopById(Number(allDesktops[desktopIndex].id));
    if (!desktop)
        continue;
    const docks = desktop.widgets("org.archdock.dock");
    for (let dockIndex = 0; dockIndex < docks.length; ++dockIndex) {
        const dock = desktop.widgetById(Number(docks[dockIndex].id));
        if (!dock || dock.type !== "org.archdock.dock")
            continue;
        dock.currentConfigGroup = ["General"];
        if (String(dock.readConfig("panelId", "")) === %1)
            ++matches;
    }
}
print("ARCHDOCK_RESULT:" + String(matches));
)JS")
                               .arg(plasmaScriptStringLiteral(panelId));
    const std::optional<int> result = evaluatePlasmaScriptResultOptional(script);
    return result.has_value() && *result >= 0 ? result : std::nullopt;
}

ArchDock::FreePanelHostDiscoveryResult PanelWindow::discoverOwnedFreePanelHost(
    const QString &panelId,
    const QString &ownershipToken) const
{
    ArchDock::FreePanelHostDiscoveryResult result;
    if (panelId.isEmpty() || ownershipToken.isEmpty())
    {
        return result;
    }

    const QString script = QStringLiteral(R"JS(
const matches = [];
const allDesktops = desktops();
for (let desktopIndex = 0; desktopIndex < allDesktops.length; ++desktopIndex) {
    const desktop = desktopById(Number(allDesktops[desktopIndex].id));
    if (!desktop)
        continue;
    const docks = desktop.widgets("org.archdock.dock");
    for (let dockIndex = 0; dockIndex < docks.length; ++dockIndex) {
        const dock = desktop.widgetById(Number(docks[dockIndex].id));
        if (!dock || dock.type !== "org.archdock.dock")
            continue;
        dock.currentConfigGroup = ["General"];
        const bootstrap = String(dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
        if (String(dock.readConfig("panelId", "")) === %1 &&
            String(dock.readConfig("panelType", "")) === "empty" &&
            String(dock.readConfig("ownerToken", "")) === %2 &&
            (bootstrap === "false" || bootstrap === "0")) {
            matches.push({
                desktopContainmentId: Number(desktop.id),
                dockAppletId: Number(dock.id),
                screenIndex: Number(desktop.screen)
            });
        }
    }
}
let payload = { outcome: matches.length === 0 ? "missing" : "conflict" };
if (matches.length === 1) {
    payload = {
        outcome: "unique",
        desktopContainmentId: matches[0].desktopContainmentId,
        dockAppletId: matches[0].dockAppletId,
        screenIndex: matches[0].screenIndex
    };
}
print("ARCHDOCK_FREE_HOST_RESULT:" + JSON.stringify(payload));
)JS")
                               .arg(plasmaScriptStringLiteral(panelId))
                               .arg(plasmaScriptStringLiteral(ownershipToken));

    QDBusInterface shell(
        QStringLiteral("org.kde.plasmashell"),
        QStringLiteral("/PlasmaShell"),
        QStringLiteral("org.kde.PlasmaShell"),
        QDBusConnection::sessionBus());
    if (!shell.isValid())
    {
        return result;
    }

    const QDBusReply<QString> reply = shell.call(QStringLiteral("evaluateScript"), script);
    if (!reply.isValid())
    {
        qWarning() << "Plasma free-host discovery script failed:"
                   << reply.error().message();
        return result;
    }

    static const QRegularExpression pattern(
        QStringLiteral("\\AARCHDOCK_FREE_HOST_RESULT:(\\{.*\\})\\z"));
    const QRegularExpressionMatch match = pattern.match(reply.value().trimmed());
    if (!match.hasMatch())
    {
        qWarning() << "Plasma free-host discovery returned an unverified result:"
                   << reply.value().trimmed();
        return result;
    }

    QJsonParseError parseError;
    const QJsonDocument document = QJsonDocument::fromJson(
        match.captured(1).toUtf8(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject())
    {
        return result;
    }

    const QJsonObject payload = document.object();
    const QString outcome = payload.value(QStringLiteral("outcome")).toString();
    if (outcome == QStringLiteral("missing"))
    {
        result.outcome = ArchDock::FreePanelHostDiscoveryOutcome::Missing;
        return result;
    }
    if (outcome == QStringLiteral("conflict"))
    {
        result.outcome = ArchDock::FreePanelHostDiscoveryOutcome::Conflict;
        return result;
    }
    if (outcome != QStringLiteral("unique"))
    {
        return result;
    }

    const int desktopContainmentId = payload.value(
        QStringLiteral("desktopContainmentId")).toInt(-1);
    const int dockAppletId = payload.value(QStringLiteral("dockAppletId")).toInt(-1);
    const int screenIndex = payload.value(QStringLiteral("screenIndex")).toInt(-1);
    if (desktopContainmentId < 0 || dockAppletId < 0)
    {
        return result;
    }

    result.outcome = ArchDock::FreePanelHostDiscoveryOutcome::Unique;
    result.host = {desktopContainmentId, dockAppletId};
    result.screenIndex = screenIndexFromPlasma(screenIndex);
    return result;
}

ArchDock::FreePanelHostMutationResult PanelWindow::createConfiguredFreePanelHost(
    int screenIndex,
    const QString &panelId,
    const QString &ownershipToken) const
{
    ArchDock::FreePanelHostMutationResult result;
    result.screenIndex = screenIndex;
    if (screenIndex < 0 || panelId.isEmpty() || ownershipToken.isEmpty())
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
        return result;
    }

    const int plasmaScreen = plasmaScreenNumber(screenIndex);
    const std::optional<int> desktopContainmentId = evaluatePlasmaScriptResultOptional(
        QStringLiteral(
            "const desktop = desktopForScreen(%1); "
            "print('ARCHDOCK_RESULT:' + String(desktop ? Number(desktop.id) : -1));")
            .arg(plasmaScreen));
    if (!desktopContainmentId.has_value())
    {
        return result;
    }
    if (*desktopContainmentId < 0)
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
        return result;
    }
    result.host.desktopContainmentId = *desktopContainmentId;

    const QString panel = plasmaScriptStringLiteral(panelId);
    const QString token = plasmaScriptStringLiteral(ownershipToken);
    const QString script = QStringLiteral(R"JS(
const desktop = desktopForScreen(%1);
let marker = 0;
if (desktop && Number(desktop.id) === %2) {
    const size = Math.round(gridUnit * 22);
    let dock = null;
    try {
        dock = desktop.addWidget(
            "org.archdock.dock",
            Math.round(gridUnit * 9),
            Math.round(gridUnit * 7),
            size,
            size);
    } catch (error) {
        dock = null;
    }
    if (dock) {
        const candidateId = Number(dock.id);
        if (candidateId < 0) {
            marker = -2147483648;
        }
        try {
            dock.currentConfigGroup = ["General"];
            dock.writeConfig("ownerToken", %4);
            dock.writeConfig("panelId", %3);
            dock.writeConfig("panelType", "empty");
            dock.writeConfig("bootstrapFreeDock", false);
            dock.reloadConfig();
            const bootstrap = String(dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
            if (candidateId >= 0 && dock.type === "org.archdock.dock" &&
                String(dock.readConfig("panelId", "")) === %3 &&
                String(dock.readConfig("panelType", "")) === "empty" &&
                String(dock.readConfig("ownerToken", "")) === %4 &&
                (bootstrap === "false" || bootstrap === "0")) {
                marker = candidateId + 1;
            }
        } catch (error) {
        }

        if (marker <= 0 && candidateId >= 0) {
            const currentDock = desktop.widgetById(candidateId);
            let transactionOwned = false;
            if (currentDock && currentDock.type === "org.archdock.dock") {
                currentDock.currentConfigGroup = ["General"];
                transactionOwned =
                    String(currentDock.readConfig("panelId", "")) === %3 &&
                    String(currentDock.readConfig("ownerToken", "")) === %4;
            }
            if (transactionOwned) {
                try {
                    currentDock.remove();
                } catch (error) {
                }
            }
            marker = desktop.widgetById(candidateId) ? -(candidateId + 1) : 0;
        }
    }
}
print("ARCHDOCK_RESULT:" + String(marker));
)JS")
                               .arg(plasmaScreen)
                               .arg(*desktopContainmentId)
                               .arg(panel)
                               .arg(token);
    const std::optional<int> marker = evaluatePlasmaScriptResultOptional(script);
    if (!marker.has_value() || *marker == std::numeric_limits<int>::min())
    {
        return result;
    }
    if (*marker == 0)
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
        return result;
    }
    if (*marker > 0)
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::Verified;
        result.host.dockAppletId = *marker - 1;
        return result;
    }
    result.outcome = ArchDock::FreePanelHostMutationOutcome::CandidateUnverified;
    result.host.dockAppletId = -*marker - 1;
    return result;
}

ArchDock::FreePanelHostMutationResult PanelWindow::configureAdoptedFreePanelHost(
    int desktopContainmentId,
    int dockAppletId,
    const QString &panelId,
    const QString &ownershipToken) const
{
    ArchDock::FreePanelHostMutationResult result;
    result.host = {desktopContainmentId, dockAppletId};
    if (desktopContainmentId < 0 || dockAppletId < 0 || panelId.isEmpty() ||
        ownershipToken.isEmpty())
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
        return result;
    }

    const QString panel = plasmaScriptStringLiteral(panelId);
    const QString token = plasmaScriptStringLiteral(ownershipToken);
    const QString script = QStringLiteral(R"JS(
const desktop = desktopById(%1);
const dock = desktop ? desktop.widgetById(%2) : null;
let marker = 0;
if (desktop && Number(desktop.id) === %1 && dock && Number(dock.id) === %2 &&
    dock.type === "org.archdock.dock") {
    dock.currentConfigGroup = ["General"];
    const originalPanelId = String(dock.readConfig("panelId", ""));
    const originalPanelType = String(dock.readConfig("panelType", ""));
    const originalOwnerToken = String(dock.readConfig("ownerToken", ""));
    const originalBootstrap = String(
        dock.readConfig("bootstrapFreeDock", false)).toLowerCase();
    if (originalPanelId === "" && originalOwnerToken === "" &&
        (originalBootstrap === "true" || originalBootstrap === "1")) {
        const screen = Number(desktop.screen);
        if (screen >= 0) {
            try {
                dock.writeConfig("ownerToken", %4);
                dock.writeConfig("panelId", %3);
                dock.writeConfig("panelType", "empty");
                dock.writeConfig("bootstrapFreeDock", false);
                dock.reloadConfig();
                const bootstrap = String(
                    dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
                if (String(dock.readConfig("panelId", "")) === %3 &&
                    String(dock.readConfig("panelType", "")) === "empty" &&
                    String(dock.readConfig("ownerToken", "")) === %4 &&
                    (bootstrap === "false" || bootstrap === "0")) {
                    marker = screen + 1;
                }
            } catch (error) {
            }

            if (marker === 0) {
                try {
                    dock.writeConfig("panelId", originalPanelId);
                    dock.writeConfig("panelType", originalPanelType);
                    dock.writeConfig("ownerToken", originalOwnerToken);
                    dock.writeConfig(
                        "bootstrapFreeDock",
                        originalBootstrap === "true" || originalBootstrap === "1");
                    dock.reloadConfig();
                } catch (error) {
                }
                const restoredBootstrap = String(
                    dock.readConfig("bootstrapFreeDock", false)).toLowerCase();
                const restored =
                    String(dock.readConfig("panelId", "")) === originalPanelId &&
                    String(dock.readConfig("panelType", "")) === originalPanelType &&
                    String(dock.readConfig("ownerToken", "")) === originalOwnerToken &&
                    restoredBootstrap === originalBootstrap;
                marker = restored ? 0 : -1;
            }
        }
    }
}
print("ARCHDOCK_RESULT:" + String(marker));
)JS")
                               .arg(desktopContainmentId)
                               .arg(dockAppletId)
                               .arg(panel)
                               .arg(token);
    const std::optional<int> marker = evaluatePlasmaScriptResultOptional(script);
    if (!marker.has_value())
    {
        return result;
    }
    if (*marker > 0)
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::Verified;
        result.screenIndex = screenIndexFromPlasma(*marker - 1);
    }
    else if (*marker == 0)
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::NoHost;
    }
    else
    {
        result.outcome = ArchDock::FreePanelHostMutationOutcome::CandidateUnverified;
    }
    return result;
}

ArchDock::FreePanelHostVerificationOutcome PanelWindow::freePanelHostVerification(
    int desktopContainmentId,
    int dockAppletId,
    const QString &panelId,
    const QString &ownershipToken) const
{
    if (desktopContainmentId < 0 || dockAppletId < 0 || panelId.isEmpty() ||
        ownershipToken.isEmpty())
    {
        return ArchDock::FreePanelHostVerificationOutcome::UnownedOrUnverified;
    }

    const QString script = QStringLiteral(R"JS(
const desktop = desktopById(%1);
const dock = desktop ? desktop.widgetById(%2) : null;
let outcome = 0;
if (desktop && Number(desktop.id) === %1 && dock && Number(dock.id) === %2 &&
    dock.type === "org.archdock.dock") {
    outcome = -1;
    dock.currentConfigGroup = ["General"];
    const bootstrap = String(dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
    if (String(dock.readConfig("panelId", "")) === %3 &&
        String(dock.readConfig("panelType", "")) === "empty" &&
        String(dock.readConfig("ownerToken", "")) === %4 &&
        (bootstrap === "false" || bootstrap === "0")) {
        outcome = 1;
    }
} else if (dock) {
    outcome = -1;
}
print("ARCHDOCK_RESULT:" + String(outcome));
)JS")
                               .arg(desktopContainmentId)
                               .arg(dockAppletId)
                               .arg(plasmaScriptStringLiteral(panelId))
                               .arg(plasmaScriptStringLiteral(ownershipToken));
    const std::optional<int> result = evaluatePlasmaScriptResultOptional(script);
    if (!result.has_value())
    {
        return ArchDock::FreePanelHostVerificationOutcome::QueryFailed;
    }
    if (*result == 1)
    {
        return ArchDock::FreePanelHostVerificationOutcome::Owned;
    }
    if (*result == 0)
    {
        return ArchDock::FreePanelHostVerificationOutcome::Missing;
    }
    return ArchDock::FreePanelHostVerificationOutcome::UnownedOrUnverified;
}

ArchDock::FreePanelRemovalOutcome PanelWindow::removeOwnedFreePanelHost(
    int desktopContainmentId,
    int dockAppletId,
    const QString &panelId,
    const QString &ownershipToken) const
{
    if (desktopContainmentId < 0 || dockAppletId < 0 || panelId.isEmpty() ||
        ownershipToken.isEmpty())
    {
        return ArchDock::FreePanelRemovalOutcome::Refused;
    }

    const QString removalScript = QStringLiteral(R"JS(
function ownedMatches() {
    const matches = [];
    const allDesktops = desktops();
    for (let desktopIndex = 0; desktopIndex < allDesktops.length; ++desktopIndex) {
        const desktop = desktopById(Number(allDesktops[desktopIndex].id));
        if (!desktop)
            continue;
        const docks = desktop.widgets("org.archdock.dock");
        for (let dockIndex = 0; dockIndex < docks.length; ++dockIndex) {
            const dock = desktop.widgetById(Number(docks[dockIndex].id));
            if (!dock || dock.type !== "org.archdock.dock")
                continue;
            dock.currentConfigGroup = ["General"];
            const bootstrap = String(
                dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
            if (String(dock.readConfig("panelId", "")) === %3 &&
                String(dock.readConfig("panelType", "")) === "empty" &&
                String(dock.readConfig("ownerToken", "")) === %4 &&
                (bootstrap === "false" || bootstrap === "0")) {
                matches.push({
                    desktopContainmentId: Number(desktop.id),
                    dockAppletId: Number(dock.id)
                });
            }
        }
    }
    return matches;
}

const matches = ownedMatches();
let outcome = matches.length === 0 ? 2 : 0;
if (matches.length === 1 &&
    matches[0].desktopContainmentId === %1 &&
    matches[0].dockAppletId === %2) {
    const desktop = desktopById(%1);
    const dock = desktop ? desktop.widgetById(%2) : null;
    if (desktop && Number(desktop.id) === %1 && dock && Number(dock.id) === %2 &&
        dock.type === "org.archdock.dock") {
        dock.currentConfigGroup = ["General"];
        const bootstrap = String(
            dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
        if (String(dock.readConfig("panelId", "")) === %3 &&
            String(dock.readConfig("panelType", "")) === "empty" &&
            String(dock.readConfig("ownerToken", "")) === %4 &&
            (bootstrap === "false" || bootstrap === "0")) {
            dock.remove();
            outcome = 1;
        }
    }
}
print("ARCHDOCK_RESULT:" + String(outcome));
)JS")
                               .arg(desktopContainmentId)
                               .arg(dockAppletId)
                               .arg(plasmaScriptStringLiteral(panelId))
                               .arg(plasmaScriptStringLiteral(ownershipToken));
    const ArchDock::FreePanelRemovalOutcome removalOutcome =
        freePanelRemovalOutcome(evaluatePlasmaScriptResultOptional(removalScript));
    if (removalOutcome != ArchDock::FreePanelRemovalOutcome::Removed)
    {
        return removalOutcome;
    }

    // Plasma applet destruction is deferred. Verify absence in a separate D-Bus turn.
    const QString verificationScript = QStringLiteral(R"JS(
const desktop = desktopById(%1);
let outcome = -1;
if (desktop && Number(desktop.id) === %1) {
    outcome = desktop.widgetById(%2) ? 0 : 1;
}
print("ARCHDOCK_RESULT:" + String(outcome));
)JS")
                                           .arg(desktopContainmentId)
                                           .arg(dockAppletId);
    const std::optional<int> verificationResult =
        evaluatePlasmaScriptResultOptional(verificationScript);
    if (!verificationResult.has_value() || *verificationResult < 0)
    {
        return ArchDock::FreePanelRemovalOutcome::QueryFailed;
    }
    return *verificationResult == 1
        ? ArchDock::FreePanelRemovalOutcome::Removed
        : ArchDock::FreePanelRemovalOutcome::Refused;
}

ArchDock::FreePanelRemovalOutcome PanelWindow::removeOwnedFreePanelHostByIdentity(
    const QString &panelId,
    const QString &ownershipToken) const
{
    if (panelId.isEmpty() || ownershipToken.isEmpty())
    {
        return ArchDock::FreePanelRemovalOutcome::Refused;
    }

    const QString script = QStringLiteral(R"JS(
let matches = 0;
let matchingDesktopId = -1;
let matchingAppletId = -1;
const allDesktops = desktops();
for (let desktopIndex = 0; desktopIndex < allDesktops.length; ++desktopIndex) {
    const desktop = desktopById(Number(allDesktops[desktopIndex].id));
    if (!desktop)
        continue;
    const docks = desktop.widgets("org.archdock.dock");
    for (let dockIndex = 0; dockIndex < docks.length; ++dockIndex) {
        const dock = desktop.widgetById(Number(docks[dockIndex].id));
        if (!dock || dock.type !== "org.archdock.dock")
            continue;
        dock.currentConfigGroup = ["General"];
        const bootstrap = String(dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
        if (String(dock.readConfig("panelId", "")) === %1 &&
            String(dock.readConfig("panelType", "")) === "empty" &&
            String(dock.readConfig("ownerToken", "")) === %2 &&
            (bootstrap === "false" || bootstrap === "0")) {
            ++matches;
            matchingDesktopId = Number(desktop.id);
            matchingAppletId = Number(dock.id);
        }
    }
}

let outcome = matches === 0 ? 2 : 0;
if (matches === 1) {
    const desktop = desktopById(matchingDesktopId);
    const dock = desktop ? desktop.widgetById(matchingAppletId) : null;
    if (!desktop || !dock) {
        outcome = 2;
    } else if (dock.type === "org.archdock.dock") {
        dock.currentConfigGroup = ["General"];
        const bootstrap = String(dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
        if (String(dock.readConfig("panelId", "")) === %1 &&
            String(dock.readConfig("panelType", "")) === "empty" &&
            String(dock.readConfig("ownerToken", "")) === %2 &&
            (bootstrap === "false" || bootstrap === "0")) {
            dock.remove();
            outcome = 1;
        }
    }
}
print("ARCHDOCK_RESULT:" + String(outcome));
)JS")
                               .arg(plasmaScriptStringLiteral(panelId))
                               .arg(plasmaScriptStringLiteral(ownershipToken));
    const ArchDock::FreePanelRemovalOutcome removalOutcome =
        freePanelRemovalOutcome(evaluatePlasmaScriptResultOptional(script));
    if (removalOutcome != ArchDock::FreePanelRemovalOutcome::Removed)
    {
        return removalOutcome;
    }

    // Plasma takes the widget away after the script has run: whether it is
    // gone shows in a script of its own.
    const std::optional<int> left = freePanelHostMatchCount(panelId, ownershipToken);
    if (!left.has_value())
    {
        return ArchDock::FreePanelRemovalOutcome::QueryFailed;
    }
    return *left == 0
        ? ArchDock::FreePanelRemovalOutcome::Removed
        : ArchDock::FreePanelRemovalOutcome::Refused;
}

std::optional<int> PanelWindow::removeEveryOwnedFreePanelHost(
    const QString &panelId,
    const QString &ownershipToken) const
{
    if (panelId.isEmpty() || ownershipToken.isEmpty())
    {
        return std::nullopt;
    }
    // Every widget showing this panel under its token, the same match as
    // discovery: used when the owner removes a panel that has two copies on
    // the desktop. Answers how many were removed. Plasma takes a widget away
    // after the script has run, so the answer is the count removed, not a
    // count of what is left; nothing is removed (and -1 answered) while the
    // desktop or a copy is locked, when Plasma would refuse.
    const QString script = QStringLiteral(R"JS(
const allDesktops = desktops();
const found = [];
let locked = false;
for (let desktopIndex = 0; desktopIndex < allDesktops.length; ++desktopIndex) {
    const desktop = desktopById(Number(allDesktops[desktopIndex].id));
    if (!desktop)
        continue;
    const docks = desktop.widgets("org.archdock.dock");
    for (let dockIndex = 0; dockIndex < docks.length; ++dockIndex) {
        const dock = desktop.widgetById(Number(docks[dockIndex].id));
        if (!dock || dock.type !== "org.archdock.dock")
            continue;
        dock.currentConfigGroup = ["General"];
        const bootstrap = String(dock.readConfig("bootstrapFreeDock", true)).toLowerCase();
        if (String(dock.readConfig("panelId", "")) === %1 &&
            String(dock.readConfig("panelType", "")) === "empty" &&
            String(dock.readConfig("ownerToken", "")) === %2 &&
            (bootstrap === "false" || bootstrap === "0")) {
            found.push(dock);
            locked = locked || desktop.locked === true || dock.locked === true;
        }
    }
}
if (!locked)
    for (const dock of found)
        dock.remove();
print("ARCHDOCK_RESULT:" + String(locked ? -1 : found.length));
)JS")
                               .arg(plasmaScriptStringLiteral(panelId))
                               .arg(plasmaScriptStringLiteral(ownershipToken));
    const std::optional<int> removed = evaluatePlasmaScriptResultOptional(script);
    return removed.has_value() && *removed >= 0 ? removed : std::nullopt;
}

ArchDock::FreePanelRemovalOutcome PanelWindow::removeVerifiedFreeTemplateBridge(
    int containmentId,
    const QString &ownershipToken,
    const QString &action) const
{
    if (containmentId < 0 || ownershipToken.isEmpty())
    {
        return ArchDock::FreePanelRemovalOutcome::Refused;
    }

    const QString script = QStringLiteral(R"JS(
let outcome = 0;
const bridgePanel = panelById(%1);
if (!bridgePanel) {
    outcome = 2;
} else if (Number(bridgePanel.id) === %1) {
    const controls = bridgePanel.widgets("org.archdock.control");
    let matchingControlId = -1;
    let matches = 0;
    for (let index = 0; index < controls.length; ++index) {
        const control = bridgePanel.widgetById(controls[index].id);
        if (!control || control.type !== "org.archdock.control")
            continue;
        control.currentConfigGroup = ["General"];
        if (String(control.readConfig("bootstrapAction", "")) ===
                %3 &&
            String(control.readConfig("bootstrapToken", "")) === %2 &&
            Number(control.readConfig("bootstrapPanelId", -1)) === %1) {
            matchingControlId = Number(control.id);
            ++matches;
        }
    }
    if (matches === 1) {
        const currentPanel = panelById(%1);
        const control = currentPanel ? currentPanel.widgetById(matchingControlId) : null;
        if (currentPanel && Number(currentPanel.id) === %1 && control &&
            control.type === "org.archdock.control") {
            control.currentConfigGroup = ["General"];
            if (String(control.readConfig("bootstrapAction", "")) ===
                    %3 &&
                String(control.readConfig("bootstrapToken", "")) === %2 &&
                Number(control.readConfig("bootstrapPanelId", -1)) === %1) {
                currentPanel.remove();
                outcome = panelById(%1) ? 0 : 1;
            }
        }
    }
}
print("ARCHDOCK_RESULT:" + String(outcome));
)JS")
                               .arg(QString::number(containmentId), plasmaScriptStringLiteral(ownershipToken),
                                    plasmaScriptStringLiteral(action));
    return freePanelRemovalOutcome(evaluatePlasmaScriptResultOptional(script));
}

bool PanelWindow::freePanelShownForNow(const QString &panelId) const
{
    const bool drafted = m_studioDraftHostBusy ||
        std::any_of(m_studioDraftRestores.cbegin(), m_studioDraftRestores.cend(),
                    [&panelId](const StudioDraftHost &host) { return host.panelId == panelId; });
    return drafted || (m_presetAudition && m_presetAudition->state() != QStringLiteral("IDLE") &&
        m_presetAudition->status().value(QStringLiteral("panelId")).toString() == panelId);
}

bool PanelWindow::freePanelInHand(const QString &panelId) const
{
    return m_studioDraftHost.panelId == panelId || freePanelShownForNow(panelId) || editedInPlasma(panelId);
}

bool PanelWindow::followFreePanel(const QString &panelId)
{
    const auto before = m_panelRegistry.panelDefinition(panelId);
    if (!before || before->host.kind != ArchDock::PanelHostKind::FreeDesktop)
        return false;
    (void)ArchDock::FreePanelController(m_panelRegistry, freePanelHostOperations()).synchronize(panelId, false);
    const auto after = m_panelRegistry.panelDefinition(panelId);
    return after && after->host != before->host;
}

bool PanelWindow::followDraftedFreePanel(ArchDock::PanelSettingsTransactionDraft &draft)
{
    ArchDock::PanelDefinition &previous = draft.previousPanel;
    const QString &panelId = previous.identity.id;
    const ArchDock::PanelHost &host = previous.host;
    if (host.kind != ArchDock::PanelHostKind::FreeDesktop || host.freeOwnershipToken.isEmpty())
        return false;
    if (freePanelHostVerification(host.freeDesktopContainmentId, host.freeDockAppletId, panelId,
                                  host.freeOwnershipToken) == ArchDock::FreePanelHostVerificationOutcome::Missing)
    {
        (void)followFreePanel(panelId);
    }
    const auto now = m_panelRegistry.panelDefinition(panelId);
    if (!now || now->host == host)
        return false;
    ArchDock::PanelDefinition compared = *now;
    compared.host = host;
    compared.settingsRevision = previous.settingsRevision;
    if (compared != previous)
        return false;
    previous = *now;
    draft.candidatePanel.host = now->host;
    draft.candidatePanel.settingsRevision = now->settingsRevision + 1;
    return true;
}

void PanelWindow::freePanelMoved(const QString &panelId)
{
    if (ArchDock::Updates::UpdateHold::held() || profileBusy())
        return;
    const auto stored = m_panelRegistry.panelDefinition(panelId);
    if (!stored)
        return;
    // A trial that puts the panel back leaves nothing new to save; one of
    // icons leaves it where its owner moved it.
    if (freePanelShownForNow(panelId))
    {
        savePlaceOfNewFreePanel(panelId);
        return;
    }
    // The widget tells of a move once: Apply, which keeps the panel where it
    // was moved to, saves the place, and Cancel puts the panel back.
    if (m_studioDraftHost.panelId == panelId)
    {
        m_studioDraftHost.movedByHand = true;
        return;
    }
    if (editedInPlasma(panelId))
    {
        savePlaceOfNewFreePanel(panelId);
        return;
    }
    // On a desktop that shows on no screen, taken once it shows again.
    bool shown = true;
    if (saveFreePanelPlace(*stored, &shown) && !shown)
        m_placesOutOfSight.insert(panelId);
}

bool PanelWindow::editedInPlasma(const QString &panelId) const
{
    return m_panelInteractionGuards.value(panelId).editMode;
}

void PanelWindow::savePlaceOfNewFreePanel(const QString &panelId)
{
    // One wait for each panel, however often it is asked for.
    if (m_placesAwaited.contains(panelId))
        return;
    m_placesAwaited.insert(panelId);
    QTimer::singleShot(4000, this, [this, panelId]
    {
        m_placesAwaited.remove(panelId);
        if (!m_panelRegistry.panelIds().contains(panelId))
            return;
        if (freePanelInHand(panelId) || profileBusy() || ArchDock::Updates::UpdateHold::held())
            savePlaceOfNewFreePanel(panelId);
        else
            freePanelMoved(panelId);
    });
}

bool PanelWindow::saveFreePanelPlace(const ArchDock::PanelDefinition &panel, bool *shown)
{
    const QString &panelId = panel.identity.id;
    QString error;
    bool answered = false;
    int plasmaScreen = -1;
    auto geometry = presetFreeHostGeometry(panel, &error, &answered, &plasmaScreen);
    // The desktop of an activity left for another one stands beside the screen,
    // or where a quick change of activities stopped it, and its widgets with it.
    if (geometry && plasmaScreen == -1)
    {
        if (shown) *shown = false;
        return true;
    }
    // Dragged onto another screen, its widget stands on that screen's desktop:
    // found there by its token, and read again. With another screen made the
    // main one its own desktop shows on another than before.
    const bool elsewhere = geometry
        ? plasmaScreen >= 0 && QGuiApplication::screens().size() > 1 &&
            screenIndexFromPlasma(plasmaScreen) != screenIndexForPanel(panelId)
        : answered;
    if (elsewhere && followFreePanel(panelId))
    {
        if (const auto found = m_panelRegistry.panelDefinition(panelId))
            geometry = presetFreeHostGeometry(*found, &error, &answered);
    }
    if (!geometry)
    {
        qWarning() << "The place free panel" << panelId << "was moved to could not be read:" << error;
        return answered;
    }
    // The same place again writes nothing.
    saveFreePanelPosition(panelId, qRound(geometry->value(QStringLiteral("x")).toDouble()),
                          qRound(geometry->value(QStringLiteral("y")).toDouble()));
    return true;
}

void PanelWindow::saveFreePanelPlaces()
{
    if (ArchDock::Updates::UpdateHold::held() || profileBusy())
        return;
    const auto panels = m_panelRegistry.panelDefinitions();
    for (const auto &panel : panels)
    {
        const QString &panelId = panel.identity.id;
        if (panel.host.kind != ArchDock::PanelHostKind::FreeDesktop ||
            !ArchDock::ProfileApplyTransaction::hosted(panel) || removalUnderWay(panel) || freePanelInHand(panelId))
            continue;
        // A Plasma that does not answer is not asked for every panel.
        if (!saveFreePanelPlace(panel))
            return;
    }
}

void PanelWindow::saveFreePanelPosition(const QString &panelId, int x, int y)
{
    if (ArchDock::Updates::UpdateHold::held())
        return;
    if (profileBusy()) return;

    if (m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() != QStringLiteral("free"))
        return;
    m_panelRegistry.updatePanel(panelId, {
        {QStringLiteral("x"), qMax(0, x)},
        {QStringLiteral("y"), qMax(0, y)}});
}
