// PanelWindow: where native panels stand and when they hide. Placement (edge,
// alignment, length, thickness, offset) and visibility modes are normalized,
// applied to the Plasma panel and recorded with their outcome, and panels are
// hidden or restored to follow the visibility policy.

#include "PanelWindow.h"
#include "PanelWindowHelpers.h"

#include "../NativeContainmentLifecycle.h"
#include "../PanelPlacement.h"
#include "../PanelVisibility.h"
#include "../ScreenIdentity.h"
#include "../integration/PlasmaPanelAdapter.h"
#include "../integration/PlasmaPanelEdit.h"
#include "../integration/PlasmaPanelScreenGuard.h"
#include "../model/PanelEdgeSize.h"
#include "../model/PanelSettingsSchema.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDebug>
#include <QGuiApplication>
#include <QScopeGuard>
#include <QScreen>

#include <algorithm>
#include <functional>
#include <optional>
#include <utility>
#include "updates/UpdateHold.h"

using PanelWindowHelpers::isNativeDockPanelEdge;
using PanelWindowHelpers::panelTypeNeedsDockApplet;

namespace
{
// An edge panel as the others on its edge count it, from `value`, its
// settings.
ArchDock::EdgePanel edgePanelFrom(const QString &panelId, int screenIndex,
                                  const std::function<QVariant(const QString &)> &value)
{
    const QString edge = value(QStringLiteral("edge")).toString();
    const bool vertical = ArchDock::isSideEdge(edge);
    return {panelId,
            edge,
            screenIndex,
            value(vertical ? QStringLiteral("width") : QStringLiteral("height")).toInt(),
            value(QStringLiteral("visible")).toBool(),
            value(vertical ? QStringLiteral("height") : QStringLiteral("width")).toInt(),
            ArchDock::edgeEnd(edge, value(QStringLiteral("alignment")).toString(),
                              value(QStringLiteral("edgeHost")).toString() == QLatin1String("bar")),
            ArchDock::panelLengthChoice(value(QStringLiteral("dynamic")).toBool(),
                                        value(QStringLiteral("lengthMode")).toString())
                == QLatin1String("fill")};
}

// Whether a window there is shown on another screen than its own.
bool onAnotherScreen(const QRectF &frame, int ownScreen)
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    const auto shows = [&frame](const QScreen *screen) { return QRectF(screen->geometry()).contains(frame.center()); };
    return ownScreen >= 0 && ownScreen < screens.size() && !shows(screens.at(ownScreen)) &&
        std::any_of(screens.cbegin(), screens.cend(), shows);
}

QRect panelGeometryForVisibility(const QRect &screenGeometry,
                                 const ArchDock::NativePanelPlacement &placement)
{
    if (!screenGeometry.isValid())
    {
        return {};
    }

    const bool vertical = placement.edge == ArchDock::NativePanelEdge::Left ||
        placement.edge == ArchDock::NativePanelEdge::Right;
    const int axisStart = vertical ? screenGeometry.top() : screenGeometry.left();
    const int axisLength = vertical ? screenGeometry.height() : screenGeometry.width();
    const int crossLength = vertical ? screenGeometry.width() : screenGeometry.height();
    const int panelLength = placement.lengthMode == ArchDock::NativePanelLengthMode::Fill
        ? axisLength
        : qBound(1, placement.fixedLength, axisLength);
    const int thickness = qBound(1, placement.thickness, crossLength);
    // Plasma moves a panel by its offset only when it is set to a length and
    // stands at the start or end of its edge.
    const int offset = placement.lengthMode == ArchDock::NativePanelLengthMode::Fixed
        ? qMax(0, placement.offset) : 0;

    int requestedStart = axisStart;
    switch (placement.alignment)
    {
    case ArchDock::NativePanelAlignment::Start:
        requestedStart = axisStart + offset;
        break;
    case ArchDock::NativePanelAlignment::Center:
        requestedStart = axisStart + ((axisLength - panelLength) / 2);
        break;
    case ArchDock::NativePanelAlignment::End:
        requestedStart = axisStart + axisLength - panelLength - offset;
        break;
    }
    const int alongStart = qBound(
        axisStart, requestedStart, axisStart + axisLength - panelLength);

    switch (placement.edge)
    {
    case ArchDock::NativePanelEdge::Top:
        return {alongStart, screenGeometry.top(), panelLength, thickness};
    case ArchDock::NativePanelEdge::Bottom:
        return {alongStart,
                screenGeometry.bottom() - thickness + 1,
                panelLength,
                thickness};
    case ArchDock::NativePanelEdge::Left:
        return {screenGeometry.left(), alongStart, thickness, panelLength};
    case ArchDock::NativePanelEdge::Right:
        return {screenGeometry.right() - thickness + 1,
                alongStart,
                thickness,
                panelLength};
    }

    return {};
}

QString nativePlacementIssueCodeName(ArchDock::NativePlacementIssueCode code)
{
    switch (code)
    {
    case ArchDock::NativePlacementIssueCode::UnknownAlias:
        return QStringLiteral("unknown-alias");
    case ArchDock::NativePlacementIssueCode::OutOfRange:
        return QStringLiteral("out-of-range");
    case ArchDock::NativePlacementIssueCode::ConflictingValues:
        return QStringLiteral("conflicting-values");
    case ArchDock::NativePlacementIssueCode::MinimumExceedsMaximum:
        return QStringLiteral("minimum-exceeds-maximum");
    case ArchDock::NativePlacementIssueCode::FixedLengthOutsideRange:
        return QStringLiteral("fixed-length-outside-range");
    case ArchDock::NativePlacementIssueCode::CapabilityUnavailable:
        return QStringLiteral("capability-unavailable");
    }
    return QStringLiteral("unknown-issue");
}
}

void PanelWindow::recordNativePanelPlacementResult(
    const QString &panelId,
    ArchDock::PlasmaPanelPlacementApplyResult result)
{
    result.savedIntent = nativePanelPlacementIntent(panelId);
    QVariantMap structured = result.toVariantMap();
    structured.insert(QStringLiteral("panelId"), panelId);
    m_nativePanelPlacementResults.insert(panelId, structured);
    ++m_nativePlacementRevision;
    emit nativePlacementRevisionChanged();

    announceRevisions({{QStringLiteral("nativePlacementRevision"), m_nativePlacementRevision}});
}

QVariantMap PanelWindow::nativePanelPlacementStatus(const QString &panelId) const
{
    const auto result = m_nativePanelPlacementResults.constFind(panelId);
    if (result != m_nativePanelPlacementResults.cend())
    {
        return result.value();
    }
    return {
        {QStringLiteral("panelId"), panelId},
        {QStringLiteral("success"), false},
        {QStringLiteral("status"), QStringLiteral("not-attempted")},
        {QStringLiteral("errorCode"), QString{}},
        {QStringLiteral("requested"), QVariantMap{}},
        {QStringLiteral("applied"), QVariantMap{}},
        {QStringLiteral("unsupported"), QVariantList{}},
        {QStringLiteral("failed"), QVariantList{}},
        {QStringLiteral("savedIntent"), nativePanelPlacementIntent(panelId)},
        {QStringLiteral("hostState"), QVariantMap{}},
        {QStringLiteral("ownershipVerified"), false},
        {QStringLiteral("rollbackAttempted"), false},
        {QStringLiteral("rollbackSucceeded"), false},
        {QStringLiteral("rollbackErrorCode"), QString{}},
    };
}

void PanelWindow::recordNativePanelVisibilityResult(const QString &panelId,
                                                     QVariantMap result)
{
    result.insert(QStringLiteral("panelId"), panelId);
    m_nativePanelVisibilityResults.insert(panelId, std::move(result));
    notifyNativeVisibilityRevision();
}

void PanelWindow::notifyNativeVisibilityRevision()
{
    ++m_nativeVisibilityRevision;
    emit nativeVisibilityRevisionChanged();

    announceRevisions({{QStringLiteral("nativeVisibilityRevision"), m_nativeVisibilityRevision}});
}

QVariantMap PanelWindow::nativePanelVisibilityStatus(const QString &panelId) const
{
    const auto recorded = m_nativePanelVisibilityResults.constFind(panelId);
    if (recorded != m_nativePanelVisibilityResults.cend())
    {
        // Whether KWin's window list is there now, not when the result was
        // recorded: Panel Studio's line about Hide for maximized windows
        // waiting for it reads this.
        QVariantMap result = recorded.value();
        result.insert(QStringLiteral("watcherAvailable"), m_windowWatcher.available());
        return result;
    }

    const bool nativePanel = m_panelRegistry.panelIds().contains(panelId) &&
        isNativeDockPanelEdge(
            m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString());
    const ArchDock::NativeVisibilityCapabilities capabilities =
        nativeVisibilityCapabilities(panelId);
    return {
        {QStringLiteral("panelId"), panelId},
        {QStringLiteral("success"), false},
        {QStringLiteral("verified"), false},
        {QStringLiteral("status"), QStringLiteral("not-attempted")},
        {QStringLiteral("errorCode"), QString{}},
        {QStringLiteral("requestedMode"),
         nativePanel
             ? m_panelRegistry.panelValue(
                   panelId, QStringLiteral("visibilityMode")).toString()
             : QString{}},
        {QStringLiteral("effectiveMode"), QString{}},
        {QStringLiteral("hostMode"), QString{}},
        {QStringLiteral("supportedModes"),
         nativePanel
             ? ArchDock::supportedNativeVisibilityModes(capabilities)
             : QStringList{}},
        {QStringLiteral("watcherAvailable"), m_windowWatcher.available()},
        {QStringLiteral("fallbackAttempted"), false},
        {QStringLiteral("fallbackApplied"), false},
        {QStringLiteral("fallbackReason"), QString{}},
        {QStringLiteral("fallbackErrorCode"), QString{}},
        {QStringLiteral("ownershipVerified"), false},
        {QStringLiteral("rollbackAttempted"), false},
        {QStringLiteral("rollbackSucceeded"), false},
        {QStringLiteral("rollbackErrorCode"), QString{}},
    };
}

QVariantMap PanelWindow::nativePanelHostState(const QString &panelId, const QVariantMap &bounds)
{
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition || definition->host.kind != ArchDock::PanelHostKind::NativeEdge
        || definition->host.nativePanelId < 0 || definition->host.nativeOwnershipToken.isEmpty())
    {
        m_nativeHostReports.remove(panelId);
        return {{QStringLiteral("available"), false}};
    }
    NativeHostReport report;
    report.bounds = QRectF(bounds.value(QStringLiteral("x")).toDouble(), bounds.value(QStringLiteral("y")).toDouble(),
                           bounds.value(QStringLiteral("width")).toDouble(),
                           bounds.value(QStringLiteral("height")).toDouble());
    const QVariantMap state = m_windowWatcher.nativePanelState(report.bounds);
    // The dock in a copy Plasma's Clone Panel made is told about its own
    // window; the panel's place and length do not go by it.
    if (reportedByPanelCopy(panelId, bounds))
        return state;
    if (state.value(QStringLiteral("available")).toBool())
    {
        report.windowId = state.value(QStringLiteral("windowId")).toString();
    }
    report.natural = qMax(0, qRound(bounds.value(QStringLiteral("natural")).toDouble()));
    report.slot = qMax(0, qRound(bounds.value(QStringLiteral("slot")).toDouble()));
    report.thick = qRound(bounds.value(QStringLiteral("thick"), -1).toDouble());
    report.wearing = bounds.value(QStringLiteral("wearing")).toString();
    const auto previous = m_nativeHostReports.constFind(panelId);
    if (previous == m_nativeHostReports.cend() || previous->windowId != report.windowId
        || previous->natural - previous->slot != report.natural - report.slot
        || previous->thick != report.thick || previous->wearing != report.wearing)
    {
        m_edgePlanTimer.start();
    }
    const bool roomAsked = previous != m_nativeHostReports.cend() && previous->roomAsked;
    m_nativeHostReports.insert(panelId, report);
    if (shownFurtherIn(panelId))
    {
        m_nativeHostReports[panelId].roomAsked = roomAsked;
        if (!roomAsked)
        {
            m_edgeRoomTimer.start();
        }
    }
    return state;
}

QVariantMap PanelWindow::applyNativePanelVisibilityMode(
    const QString &panelId,
    const QString &visibilityMode)
{
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    if (profileBusy()) return {{QStringLiteral("success"), false}, {QStringLiteral("errorCode"), QStringLiteral("profile-recovery-or-apply-active")}};

    const bool nativePanel = m_panelRegistry.panelIds().contains(panelId) &&
        isNativeDockPanelEdge(
            m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString());
    const ArchDock::NativeVisibilityCapabilities capabilities =
        nativeVisibilityCapabilities(panelId);
    std::optional<ArchDock::PanelVisibilityMode> requestedMode =
        ArchDock::normalizedPanelVisibilityMode(visibilityMode);
    // As the panel's record has it (PanelDefinition::fromLegacyMap).
    if (requestedMode == ArchDock::PanelVisibilityMode::AutoHide && restsCollapsed(panelId))
        requestedMode = ArchDock::PanelVisibilityMode::DodgeActiveWindow;
    if (!nativePanel || !requestedMode.has_value())
    {
        QVariantMap result{
            {QStringLiteral("success"), false},
            {QStringLiteral("verified"), false},
            {QStringLiteral("status"),
             nativePanel ? QStringLiteral("failed") : QStringLiteral("unsupported")},
            {QStringLiteral("errorCode"),
             nativePanel
                 ? QStringLiteral("invalid-visibility-mode")
                 : QStringLiteral("visibility-unsupported-host")},
            {QStringLiteral("requestedMode"), visibilityMode},
            {QStringLiteral("effectiveMode"), QString{}},
            {QStringLiteral("hostMode"), QString{}},
            {QStringLiteral("supportedModes"),
             nativePanel
                 ? ArchDock::supportedNativeVisibilityModes(capabilities)
                 : QStringList{}},
            {QStringLiteral("watcherAvailable"), m_windowWatcher.available()},
            {QStringLiteral("fallbackAttempted"), false},
            {QStringLiteral("fallbackApplied"), false},
            {QStringLiteral("fallbackReason"), QString{}},
            {QStringLiteral("fallbackErrorCode"), QString{}},
            {QStringLiteral("ownershipVerified"), false},
            {QStringLiteral("rollbackAttempted"), false},
            {QStringLiteral("rollbackSucceeded"), false},
            {QStringLiteral("rollbackErrorCode"), QString{}},
        };
        recordNativePanelVisibilityResult(panelId, std::move(result));
        return nativePanelVisibilityStatus(panelId);
    }

    const QString canonicalMode = ArchDock::panelVisibilityModeToString(*requestedMode);
    synchronizeNativePanelVisibility(
        panelId,
        m_panelRegistry.panelValue(
            panelId, QStringLiteral("visible")).toBool(),
        true,
        requestedMode,
        {{QStringLiteral("visibilityMode"), canonicalMode}});
    return nativePanelVisibilityStatus(panelId);
}

QList<ArchDock::EdgePanel> PanelWindow::edgePanels() const
{
    QList<ArchDock::EdgePanel> panels;
    const QStringList panelIds = m_panelRegistry.panelIds();
    panels.reserve(panelIds.size());
    for (const QString &panelId : panelIds)
    {
        const QString edge = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString();
        if (!isNativeDockPanelEdge(edge))
        {
            continue;
        }
        panels.append(edgePanelFrom(panelId, screenIndexForPanel(panelId),
                                    [this, &panelId](const QString &key)
                                    { return m_panelRegistry.panelValue(panelId, key); }));
    }
    return panels;
}

PanelWindow::ProfilePanelContext PanelWindow::profilePanelContext(const QString &profileId,
                                                                  const ArchDock::PanelDefinition &saved) const
{
    ProfilePanelContext context{saved.toLegacyMap(), {}};
    if (!m_profileManager)
    {
        return context;
    }
    const QList<ArchDock::PanelDefinition> panels = m_profileManager->profilePanelDefinitions(profileId);
    for (const ArchDock::PanelDefinition &panel : panels)
    {
        if (!isNativeDockPanelEdge(panel.placement.edge))
        {
            continue;
        }
        const QVariantMap record = panel.toLegacyMap();
        int screenIndex = -1;
        (void)screenAreaFor(panel.host.screenId, panel.host.screenIndex, &screenIndex);
        context.edgePanels.append(edgePanelFrom(panel.identity.id, screenIndex,
                                                [&record](const QString &key) { return record.value(key); }));
    }
    return context;
}

int PanelWindow::usualNativePanelOffset(const QString &panelId, const QString &edge, int screenIndex,
                                        const QString &alignment, bool bar) const
{
    // On a screen Arch Dock knows, the panels before it count as its edge's
    // plan counts them, by the length they show: that is where the plan then
    // stands it. Its own Offset takes no room from them here.
    int found = -1;
    if (const std::optional<QRect> screen = screenAreaFor({}, screenIndex, &found))
    {
        ArchDock::EdgePlanPanel placed = edgePlanPanel(
            panelId,
            [this, &panelId, &alignment, bar](const QString &key) -> QVariant
            {
                if (key == QLatin1String("alignment"))
                {
                    return alignment;
                }
                if (key == QLatin1String("edgeHost"))
                {
                    return bar ? QStringLiteral("bar") : QString();
                }
                return m_panelRegistry.panelValue(panelId, key);
            },
            edge,
            found,
            *screen);
        placed.ownOffset = 0;
        const QList<ArchDock::EdgePlanEntry> plan = nativeEdgePlan(edge, found, *screen, placed);
        for (const ArchDock::EdgePlanEntry &entry : plan)
        {
            if (entry.id == panelId)
            {
                return entry.usual;
            }
        }
    }
    return usualOffsetAmong(edgePanels(), panelId, edge, screenIndex, alignment, bar);
}

int PanelWindow::usualOffsetAmong(QList<ArchDock::EdgePanel> panels, const QString &panelId,
                                  const QString &edge, int screenIndex, const QString &alignment, bool bar)
{
    for (ArchDock::EdgePanel &panel : panels)
    {
        if (panel.id == panelId)
        {
            panel.edge = edge;
            panel.screenIndex = screenIndex;
            panel.end = ArchDock::edgeEnd(edge, alignment, bar);
        }
    }
    return ArchDock::edgeOffset(panels, panelId);
}

std::optional<QRect> PanelWindow::screenAreaFor(const QString &screenId, int screenIndex, int *found) const
{
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (screens.isEmpty())
    {
        return std::nullopt;
    }
    QStringList screenIds;
    screenIds.reserve(screens.size());
    for (const QScreen *screen : screens)
    {
        screenIds.append(ArchDock::persistentScreenId(screen));
    }
    const int index = ArchDock::resolvedScreenIndex(screenIds, screenId, screenIndex);
    if (found)
    {
        *found = index;
    }
    return screens.at(index)->geometry();
}

std::optional<int> PanelWindow::screenLengthAlongEdge(const QString &screenId, int screenIndex,
                                                      const QString &edge) const
{
    const std::optional<QRect> area = screenAreaFor(screenId, screenIndex);
    if (!area)
    {
        return std::nullopt;
    }
    return ArchDock::isSideEdge(edge) ? area->height() : area->width();
}

namespace
{
// Where a window stands along `edge` of `screen`, from the edge's first
// corner.
ArchDock::EdgeSpan alongEdge(const QRectF &frame, const QRect &screen, bool sideEdge)
{
    return sideEdge ? ArchDock::EdgeSpan{qRound(frame.y() - screen.y()), qRound(frame.height())}
                    : ArchDock::EdgeSpan{qRound(frame.x() - screen.x()), qRound(frame.width())};
}

// How far from the screen's `edge` a window begins.
int clearanceFrom(const QString &edge, const QRectF &frame, const QRect &screen)
{
    if (edge == QLatin1String("top"))
    {
        return qRound(frame.top() - screen.y());
    }
    if (edge == QLatin1String("left"))
    {
        return qRound(frame.left() - screen.x());
    }
    if (edge == QLatin1String("right"))
    {
        return qRound(screen.x() + screen.width() - frame.right());
    }
    return qRound(screen.y() + screen.height() - frame.bottom());
}

// The corner of its edge a placement stands a panel Plasma holds at.
ArchDock::EdgeEnd placedEnd(const ArchDock::NativePanelPlacement &placement)
{
    if (placement.alignment == ArchDock::NativePanelAlignment::Center)
    {
        return ArchDock::EdgeEnd::Middle;
    }
    const bool sideEdge = placement.edge == ArchDock::NativePanelEdge::Left ||
        placement.edge == ArchDock::NativePanelEdge::Right;
    // Plasma stands a panel's start on a side edge at the bottom.
    return (placement.alignment == ArchDock::NativePanelAlignment::Start) != sideEdge ? ArchDock::EdgeEnd::First
                                                                                       : ArchDock::EdgeEnd::Last;
}
}

QString PanelWindow::wornLook(const std::function<QVariant(const QString &)> &value)
{
    QStringList worn;
    const QString decoration = value(QStringLiteral("panelDecoration")).toString().trimmed();
    if (!decoration.isEmpty())
    {
        worn.append(decoration);
    }
    // The theme as PanelRegistry reads it: a complete one before a panel's,
    // and an imported package's own.
    for (const QString &key : {QStringLiteral("completeThemeId"), QStringLiteral("panelThemeId"),
                               QStringLiteral("themePackageId")})
    {
        const QString theme = value(key).toString().trimmed();
        if (!theme.isEmpty())
        {
            worn.append(QStringLiteral("theme:") + theme);
            break;
        }
    }
    return worn.join(QLatin1Char('|'));
}

std::optional<int> PanelWindow::thicknessForLook(const QString &panelId, const QString &worn,
                                                 int acrossScreen) const
{
    if (worn.isEmpty())
    {
        return 0;
    }
    const auto report = m_nativeHostReports.constFind(panelId);
    if (report == m_nativeHostReports.cend() || report->thick < 0 || report->wearing != worn)
    {
        return std::nullopt;
    }
    // At most half the screen; what it wears is drawn to fit then.
    return acrossScreen > 0 ? std::min(report->thick, acrossScreen / 2) : report->thick;
}

ArchDock::EdgePlanPanel PanelWindow::edgePlanPanel(const QString &panelId,
                                                   const std::function<QVariant(const QString &)> &value,
                                                   const QString &edge, int screenIndex,
                                                   const QRect &screen) const
{
    const bool sideEdge = ArchDock::isSideEdge(edge);
    const int side = sideEdge ? screen.height() : screen.width();
    const bool bar = value(QStringLiteral("edgeHost")).toString() == QLatin1String("bar");
    const QString choice = ArchDock::panelLengthChoice(value(QStringLiteral("dynamic")).toBool(),
                                                       value(QStringLiteral("lengthMode")).toString());
    ArchDock::EdgePlanPanel panel;
    panel.id = panelId;
    panel.end = ArchDock::edgeEnd(edge, value(QStringLiteral("alignment")).toString(), bar);
    // A panel set to a length grows with its icons where Plasma holds it.
    panel.grows = !bar && choice == QLatin1String("fixed");
    const int length = value(sideEdge ? QStringLiteral("height") : QStringLiteral("width")).toInt();
    panel.setLength = choice == QLatin1String("fill") ? side : std::clamp(length, 0, side);
    // A bar's own offset goes to its layout.
    panel.ownOffset = bar ? 0
                          : ArchDock::PanelSettingsSchema::normalizePanelValue(
                                QStringLiteral("offset"), value(QStringLiteral("offset")))
                                .toInt();
    panel.depth = value(sideEdge ? QStringLiteral("width") : QStringLiteral("height")).toInt();
    if (!bar)
    {
        panel.depth = std::max(panel.depth,
                               thicknessForLook(panelId, wornLook(value), sideEdge ? screen.width() : screen.height())
                                   .value_or(0));
    }

    // Where its dock and KWin last showed it, while it stands on this edge
    // of this screen.
    if (bar || m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() != edge ||
        screenIndexForPanel(panelId) != screenIndex)
    {
        return panel;
    }
    if (const std::optional<QRectF> frame = nativePanelFrame(panelId); frame && frame->intersects(QRectF(screen)))
    {
        panel.frame = alongEdge(*frame, screen, sideEdge);
        panel.depth = qRound(sideEdge ? frame->width() : frame->height());
        panel.clearance = qMax(0, clearanceFrom(edge, *frame, screen));
        // Its icons need what its window has now and what its row still
        // lacks, or has to spare, where its dock tells that.
        if (panel.grows)
        {
            const NativeHostReport report = m_nativeHostReports.value(panelId);
            panel.wantedLength = panel.frame->length +
                (report.natural > 0 && report.slot > 0 ? report.natural - report.slot : 0);
        }
    }
    const auto asked = m_nativeEdgeAsked.constFind(panelId);
    if (asked != m_nativeEdgeAsked.cend() && asked->edge == edge)
    {
        panel.written = asked->written;
    }
    return panel;
}

QList<ArchDock::EdgePlanEntry> PanelWindow::nativeEdgePlan(const QString &edge, int screenIndex,
                                                           const QRect &screen,
                                                           const ArchDock::EdgePlanPanel &placed) const
{
    const bool sideEdge = ArchDock::isSideEdge(edge);
    QList<ArchDock::EdgePlanPanel> panels;
    // Arch Dock's panels in Plasma on this edge, matched to their windows. A
    // window KWin no longer knows (Plasma or KWin was started again) matches
    // none until the panel's dock has told of the new one.
    const QHash<QString, QRectF> frames = m_windowWatcher.nativePanelFrames();
    QSet<QString> ownWindows;
    bool allMatched = true;
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        if (panelId == placed.id)
        {
            panels.append(placed);
        }
        else if (m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() == edge &&
                 m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool() &&
                 screenIndexForPanel(panelId) == screenIndex)
        {
            panels.append(edgePlanPanel(
                panelId,
                [this, &panelId](const QString &key)
                {
                    return m_panelRegistry.panelValue(panelId, key);
                },
                edge,
                screenIndex,
                screen));
        }
        else
        {
            continue;
        }
        if (barHosted(panelId) || nativePanelId(panelId) < 0)
        {
            continue;
        }
        const auto report = m_nativeHostReports.constFind(panelId);
        if (report != m_nativeHostReports.cend() && frames.contains(report->windowId))
        {
            ownWindows.insert(report->windowId);
        }
        else
        {
            allMatched = false;
        }
    }
    // The other Plasma panel windows by the edge: Plasma's own panels, and
    // Arch Dock's on other edges. Until each of Arch Dock's panels in Plasma
    // on this edge is matched to its window, the windows lying along the
    // edge are not counted: one of them may be its own.
    QList<ArchDock::EdgeWall> walls;
    for (auto frame = frames.cbegin(); frame != frames.cend(); ++frame)
    {
        if (ownWindows.contains(frame.key()) || !frame->intersects(QRectF(screen)))
        {
            continue;
        }
        const bool lyingAlong = sideEdge ? frame->height() > frame->width() : frame->width() > frame->height();
        if (!allMatched && lyingAlong)
        {
            continue;
        }
        const int clearance = clearanceFrom(edge, *frame, screen);
        walls.append({alongEdge(*frame, screen, sideEdge),
                      qMax(0, clearance),
                      clearance + qRound(sideEdge ? frame->width() : frame->height())});
    }
    return ArchDock::planEdge(sideEdge ? screen.height() : screen.width(), panels, walls);
}

std::optional<QRectF> PanelWindow::nativePanelFrame(const QString &panelId) const
{
    const auto report = m_nativeHostReports.constFind(panelId);
    const QHash<QString, QRectF> frames = m_windowWatcher.nativePanelFrames();
    const auto frame = report == m_nativeHostReports.cend() || report->windowId.isEmpty()
        ? frames.cend() : frames.constFind(report->windowId);
    return frame == frames.cend() ? std::nullopt : std::optional(*frame);
}

void PanelWindow::planEdgesAgain()
{
    // Never while an update holds changes: once it lets go of them. Never
    // inside a recovery pass, nor while Panel Studio's settings are taken
    // over or its draft is put up: once that is over. While a profile is
    // applied, or waits to be recovered, once profiles settle.
    if (ArchDock::Updates::UpdateHold::held())
    {
        return;
    }
    if (m_nativePanelRecoveryActive || m_settingsTransactionAdoptionActive || m_studioDraftHostBusy)
    {
        m_edgePlanTimer.start();
        return;
    }
    if (profileBusy())
    {
        return;
    }
    // An edge waits while Plasma's own settings or Panel Studio's draft edit
    // a panel on it: taking the editing places its panels again.
    const auto edgeOf = [this](const QString &panelId)
    {
        return std::pair(m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString(),
                         screenIndexForPanel(panelId));
    };
    QList<std::pair<QString, int>> edited;
    for (auto edit = m_plasmaPanelEdits.cbegin(); edit != m_plasmaPanelEdits.cend(); ++edit)
    {
        edited.append(edgeOf(edit.key()));
    }
    if (!m_studioDraftHost.panelId.isEmpty())
    {
        edited.append(edgeOf(m_studioDraftHost.panelId));
    }

    // A panel a preset is being tried on may stand on the trial's edge.
    const QString tried = m_presetAudition && m_presetAudition->state() != QStringLiteral("IDLE")
        ? m_presetAudition->status().value(QStringLiteral("panelId")).toString() : QString();

    struct Due
    {
        QString panelId;
        int longer = 0;
    };
    QList<Due> due;
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        const auto asked = m_nativeEdgeAsked.constFind(panelId);
        if (asked == m_nativeEdgeAsked.cend() || barHosted(panelId) || nativePanelId(panelId) < 0 ||
            !m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool() ||
            edited.contains(edgeOf(panelId)))
        {
            continue;
        }
        // Last placed on another edge, by a trial or a profile that was taken
        // back since: placed again, it is on its own edge's plan again.
        const bool elsewhere = asked->edge != m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString();
        if (elsewhere && panelId == tried)
        {
            continue;
        }
        // Plasma numbers its screens from the main one on, and its panels go
        // by those numbers: with another main screen a panel shows on another
        // than its own. Plasma is asked once to bring it back from there.
        bool astray = false;
        if (const std::optional<QRectF> frame = nativePanelFrame(panelId))
        {
            const std::pair place(m_nativeHostReports.value(panelId).windowId, *frame);
            if (!onAnotherScreen(*frame, screenIndexForPanel(panelId)))
            {
                m_broughtBackFrom.remove(panelId);
            }
            else if (panelId != tried && m_broughtBackFrom.value(panelId) != place)
            {
                astray = true;
                m_broughtBackFrom.insert(panelId, place);
            }
        }
        const ArchDock::NativePanelPlacementResult planned = normalizedNativePanelPlacement(panelId, {});
        if (!planned.placement)
        {
            continue;
        }
        const ArchDock::NativePanelPlacement &placement = *planned.placement;
        if (!elsewhere && !astray && placement.offset == asked->written.offset && placement.alignment == asked->alignment &&
            placement.minimumLength == asked->minimumLength && placement.maximumLength == asked->maximumLength &&
            placement.growsWithContent == asked->grows &&
            (placement.thickerStays || placement.thickness == asked->thickness))
        {
            continue;
        }
        due.append({panelId, placement.maximumLength - asked->maximumLength});
    }
    // The panels giving room up go first, so none is asked to grow into a
    // panel that has not moved yet.
    std::stable_sort(due.begin(),
                     due.end(),
                     [](const Due &one, const Due &other)
                     {
                         return one.longer < other.longer;
                     });
    for (const Due &panel : std::as_const(due))
    {
        synchronizeNativePanelPlacement(panel.panelId);
    }
}

bool PanelWindow::shownFurtherIn(const QString &panelId) const
{
    const auto report = m_nativeHostReports.constFind(panelId);
    const int screenIndex = screenIndexForPanel(panelId);
    const QList<QScreen *> screens = QGuiApplication::screens();
    if (report == m_nativeHostReports.cend() || !report->bounds.isValid() ||
        screenIndex < 0 || screenIndex >= screens.size())
    {
        return false;
    }
    const QString edge = m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString();
    const QRect screen = screens.at(screenIndex)->geometry();
    const bool sideEdge = ArchDock::isSideEdge(edge);
    // Its window is known by its place, which is what differs here: one as
    // large and as far along the edge that is no other panel's is its own.
    QSet<QString> others;
    for (auto other = m_nativeHostReports.cbegin(); other != m_nativeHostReports.cend(); ++other)
    {
        if (other.key() != panelId) others.insert(other->windowId);
    }
    const QHash<QString, QRectF> frames = m_windowWatcher.nativePanelFrames();
    for (auto frame = frames.cbegin(); frame != frames.cend(); ++frame)
    {
        const QRectF &shown = *frame;
        const QRectF &held = report->bounds;
        if (!others.contains(frame.key()) && qAbs(shown.width() - held.width()) < 1 &&
            qAbs(shown.height() - held.height()) < 1 &&
            qAbs(sideEdge ? shown.y() - held.y() : shown.x() - held.x()) < 1 &&
            clearanceFrom(edge, shown, screen) > clearanceFrom(edge, held, screen) + 1)
        {
            return true;
        }
    }
    return false;
}

void PanelWindow::decideEdgeRoomAgain()
{
    // Plasma gives the room on an edge to one Always visible panel, the
    // thickest, and asks a panel only after that panel itself moved. The one
    // that kept the room before is not asked as another comes to keep it:
    // both do then, and KWin stands them behind one another. While an update
    // holds changes, or a profile is applied or waits to be recovered, once
    // that is over, which starts this again.
    if (ArchDock::Updates::UpdateHold::held() || profileBusy())
    {
        return;
    }
    if (m_nativePanelRecoveryActive || m_settingsTransactionAdoptionActive || m_studioDraftHostBusy ||
        !m_plasmaPanelEdits.isEmpty())
    {
        m_edgeRoomTimer.start();
        return;
    }
    const auto edgeOf = [this](const QString &panelId)
    {
        return std::pair(m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString(),
                         screenIndexForPanel(panelId));
    };
    QList<std::pair<QString, int>> edges;
    for (auto report = m_nativeHostReports.begin(); report != m_nativeHostReports.end(); ++report)
    {
        if (!report->roomAsked && shownFurtherIn(report.key()))
        {
            report->roomAsked = true;
            edges.append(edgeOf(report.key()));
        }
    }
    const ArchDock::PlasmaPanelAdapter adapter(
        [this](const QString &script)
        {
            return evaluatePlasmaScriptResultOptional(script);
        });
    for (const QString &panelId : m_panelRegistry.panelIds())
    {
        if (edges.contains(edgeOf(panelId)) && !barHosted(panelId) &&
            m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool() &&
            adapter.decideRoomAgain(nativePanelId(panelId), panelId, nativeOwnershipToken(panelId)))
        {
            qInfo() << "Plasma decided again whether" << panelId << "keeps room on its edge";
        }
    }
}

bool PanelWindow::anotherPanelOnEdge(const QList<ArchDock::EdgePanel> &panels, const QString &panelId,
                                     const QString &edge, int screenIndex, bool filling)
{
    for (const ArchDock::EdgePanel &panel : panels)
    {
        if (panel.id == panelId || !panel.visible || panel.edge != edge || panel.screenIndex != screenIndex)
            continue;
        if (!filling || panel.fills)
            return true;
    }
    return false;
}

QStringList PanelWindow::plasmasOwnPanelEdges(int screenIndex, bool fresh) const
{
    if (!fresh)
    {
        const auto kept = m_plasmasOwnPanelEdges.constFind(screenIndex);
        if (kept != m_plasmasOwnPanelEdges.cend())
        {
            return *kept;
        }
    }
    m_plasmasOwnPanelEdges.remove(screenIndex);
    const std::optional<QStringList> edges = askPlasmasOwnPanelEdges(screenIndex);
    // Kept only while KWin reports Plasma's panels: nothing else says when
    // one comes, goes or moves.
    if (edges && m_windowWatcher.available())
    {
        m_plasmasOwnPanelEdges.insert(screenIndex, *edges);
    }
    return edges.value_or(QStringList{});
}

std::optional<QStringList> PanelWindow::askPlasmasOwnPanelEdges(int screenIndex) const
{
    const ArchDock::PlasmaPanelAdapter adapter(
        [this](const QString &script)
        {
            return evaluatePlasmaScriptResultOptional(script);
        });
    return adapter.edgesOfPlasmasOwnPanels(plasmaScreenNumber(screenIndex, adapter));
}

std::optional<QString> PanelWindow::plasmasPanelRefusal(const QString &panelId, const QString &edge,
                                                        int screenIndex, bool visible) const
{
    if (!visible || !isNativeDockPanelEdge(edge))
    {
        return std::nullopt;
    }
    // A panel that stood there before Plasma's came, or before this rule,
    // stays.
    const bool standsThere = m_panelRegistry.panelIds().contains(panelId) &&
        m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool() &&
        m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() == edge &&
        screenIndexForPanel(panelId) == screenIndex;
    if (standsThere || !plasmasOwnPanelEdges(screenIndex, true).contains(edge))
    {
        return std::nullopt;
    }
    return tr("Plasma's own panel stands on the screen's %1 edge: pick another edge, or move or remove "
              "Plasma's panel first").arg(edge);
}

std::optional<QString> PanelWindow::draftPlasmasPanelRefusal(
    const ArchDock::PanelSettingsTransactionDraft &draft) const
{
    const ArchDock::PanelDefinition &panel = draft.candidatePanel;
    if (panel.host.kind != ArchDock::PanelHostKind::NativeEdge)
    {
        return std::nullopt;
    }
    int screenIndex = -1;
    if (!screenAreaFor(panel.host.screenId, panel.host.screenIndex, &screenIndex))
    {
        return std::nullopt;
    }
    return plasmasPanelRefusal(panel.identity.id, panel.placement.edge, screenIndex, panel.visibility.visible);
}

bool PanelWindow::panelBeforeAtCorner(const QList<ArchDock::EdgePanel> &panels, const QString &panelId,
                                      const QString &edge, int screenIndex, ArchDock::EdgeEnd end)
{
    if (end == ArchDock::EdgeEnd::Middle)
    {
        return false;
    }
    for (const ArchDock::EdgePanel &panel : panels)
    {
        if (panel.id == panelId)
        {
            return false;
        }
        if (panel.visible && panel.edge == edge && panel.screenIndex == screenIndex && panel.end == end)
        {
            return true;
        }
    }
    return false;
}

ArchDock::NativeVisibilityCapabilities PanelWindow::nativeVisibilityCapabilities(
    const QString &panelId) const
{
    if (!m_panelRegistry.panelIds().contains(panelId) ||
        !isNativeDockPanelEdge(
            m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString()))
    {
        return {};
    }

    return {true, true, m_windowWatcher.available()};
}

ArchDock::NativeVisibilityCapabilities PanelWindow::nativeVisibilityCapabilities(
    const ArchDock::PanelDefinition &definition) const
{
    if (definition.host.kind != ArchDock::PanelHostKind::NativeEdge
        || !isNativeDockPanelEdge(definition.placement.edge))
    {
        return {};
    }

    return {true, true, m_windowWatcher.available()};
}

ArchDock::PanelVisibilityDecision PanelWindow::nativePanelVisibilityDecision(
    const QString &panelId,
    ArchDock::PanelVisibilityMode mode,
    bool visible,
    bool withGuards) const
{
    const auto definition = m_panelRegistry.panelDefinition(panelId);
    if (!definition || definition->host.kind != ArchDock::PanelHostKind::NativeEdge)
    {
        return ArchDock::PanelVisibilityDecision::Reveal;
    }

    return nativePanelVisibilityDecision(*definition, mode, visible, withGuards);
}

ArchDock::PanelVisibilityDecision PanelWindow::nativePanelVisibilityDecision(
    const ArchDock::PanelDefinition &definition,
    ArchDock::PanelVisibilityMode mode, bool visible, bool withGuards) const
{
    const auto screens = QGuiApplication::screens();
    QStringList ids;
    for (const auto *screen : screens) ids.append(ArchDock::persistentScreenId(screen));
    const int screenIndex = ArchDock::resolvedScreenIndex(ids, definition.host.screenId, definition.host.screenIndex);
    const QScreen *screen = screenIndex >= 0 && screenIndex < screens.size() ? screens.at(screenIndex) : nullptr;
    const ArchDock::NativePanelPlacementResult placementResult =
        normalizedNativePanelPlacement(definition);
    if (!screen || screenIndex < 0 || !placementResult.isValid() ||
        !placementResult.placement.has_value())
    {
        return ArchDock::PanelVisibilityDecision::Reveal;
    }

    ArchDock::PanelVisibilityInput input;
    input.mode = mode;
    input.panelGeometry = panelGeometryForVisibility(
        screen->geometry(), *placementResult.placement);
    input.panelScreenIndex = screenIndex;
    input.manualHideRequested = !visible;
    // A panel the user is actively using may not be concealed. The applet is
    // the only thing that knows a menu is open or a drag is in flight, so its
    // last reported guards are the input here, unless only the windows are
    // asked about.
    if (withGuards)
    {
        input.locks = m_panelInteractionGuards.value(definition.identity.id);
    }
    input.windows.reserve(m_windowModel.windows().size());
    for (const WindowItem &window : m_windowModel.windows())
    {
        // The number its screen has now: the reported one may be from before
        // a screen came or went.
        const int namedIndex = WindowWatcher::screenIndexOfOutput(window.outputName);
        input.windows.append({window.frameGeometry,
                              namedIndex >= 0 ? namedIndex : window.screenIndex,
                              window.active,
                              window.minimized,
                              window.maximized,
                              window.fullScreen});
    }
    return ArchDock::decidePanelVisibility(input);
}

std::optional<bool> PanelWindow::nativePanelTemporarilyHidden(
    const QString &panelId,
    int containmentId) const
{
    if (!nativePanelIsOwned(panelId, containmentId))
    {
        return std::nullopt;
    }

    // Its hiding is one of the panel's stored settings: not read while its
    // screen is gone (PlasmaPanelScreenGuard.h).
    const int state = evaluatePlasmaScriptResult(
        QStringLiteral(
            "var panel = panelById(%1);"
            "if (!panel) { print('ARCHDOCK_RESULT:-1'); }"
            "else if %2 { print('ARCHDOCK_RESULT:%3'); }"
            "else {"
            "panel.currentConfigGroup = ['ArchDock'];"
            "var temporaryHidden = String(panel.readConfig('temporaryHidden', '0')) === '1';"
            "var hiding = panel.hiding;"
            "if (temporaryHidden && hiding !== 'autohide') { print('ARCHDOCK_RESULT:-2'); }"
            "else { print('ARCHDOCK_RESULT:' + String(temporaryHidden ? 1 : 0)); }"
            "}")
            .arg(containmentId)
            .arg(ArchDock::plasmaPanelScreenGone())
            .arg(ArchDock::kPlasmaPanelScreenUnavailable));
    if (state == 0 || state == 1)
    {
        return state == 1;
    }
    if (state == ArchDock::kPlasmaPanelScreenUnavailable)
    {
        return std::nullopt;
    }

    qWarning() << "Could not read a consistent temporary presentation for native panel"
               << panelId;
    return std::nullopt;
}

void PanelWindow::decideCoverPanelHiding(const QString &panelId)
{
    // Left to Plasma while its own settings change the panel; decided again
    // once their changes are taken (followPlasmaPanelEdit).
    if (m_plasmaPanelEdits.contains(panelId) || m_coverHidingUnanswered.contains(panelId))
    {
        return;
    }
    const std::optional<ArchDock::PanelVisibilityMode> mode =
        ArchDock::normalizedPanelVisibilityMode(
            m_panelRegistry.panelValue(
                panelId, QStringLiteral("visibilityMode")).toString());
    if (!mode.has_value() ||
        *mode != ArchDock::PanelVisibilityMode::HideForMaximizedOrFullscreen)
    {
        return;
    }
    const int containmentId = nativePanelId(panelId);
    const QString ownershipToken = nativeOwnershipToken(panelId).trimmed();
    if (containmentId < 0 || ownershipToken.isEmpty())
    {
        return;
    }
    const bool visible = m_panelRegistry.panelValue(
        panelId, QStringLiteral("visible")).toBool();
    // In use, a panel the windows would hide stays as Plasma has it: Plasma's
    // own auto-hide keeps a panel shown while the pointer, a drag or one of
    // its popups is on it, and showing it for the use alone would make room
    // for it, which shrinks a maximized window. A panel the windows call for
    // is shown at once.
    if (m_panelInteractionGuards.value(panelId) != ArchDock::PanelVisibilityLocks{} &&
        nativePanelVisibilityDecision(panelId, *mode, visible, false) ==
            ArchDock::PanelVisibilityDecision::Conceal)
    {
        return;
    }
    // The backend answers nobody while it waits for Plasma, and windows change
    // many times a second.
    reconcileNativePanelVisibility(
        panelId, containmentId, ownershipToken, *mode, visible, {}, true, 2000);
}

void PanelWindow::panelLeftAlone(const QString &panelId)
{
    m_panelsLeftAlone.insert(panelId);
    m_panelLeftAloneTimer.start();
}

void PanelWindow::decidePanelsLeftAlone()
{
    // Never inside a recovery, or while Panel Studio's settings are being
    // taken over: put off until it is over. While a profile is applied, or
    // waits to be recovered, the panels wait until profiles settle.
    if (m_nativePanelRecoveryActive || m_settingsTransactionAdoptionActive)
    {
        m_panelLeftAloneTimer.start();
        return;
    }
    if (profileBusy())
    {
        return;
    }
    const QSet<QString> panels = std::exchange(m_panelsLeftAlone, {});
    for (const QString &panelId : panels)
    {
        decideCoverPanelHiding(panelId);
    }
}

void PanelWindow::notePlasmaPanelEditing(const QString &panelId, bool editing)
{
    auto edit = m_plasmaPanelEdits.find(panelId);
    if (edit == m_plasmaPanelEdits.end())
    {
        // Plasma's own settings change only an edge panel Plasma holds
        // (one whose removal can still be undone too: its change waits for
        // the removal).
        if (!editing || nativePanelId(panelId) < 0 || barHosted(panelId) ||
            m_panelRegistry.panelValue(panelId, QStringLiteral("edge")).toString() ==
                QStringLiteral("free"))
        {
            return;
        }
        edit = m_plasmaPanelEdits.insert(panelId, {});
    }
    else if (edit->ended == !editing)
    {
        return;
    }
    edit->ended = !editing;
    edit->settleBy.reset();
    // Plasma is asked once the widget's report is answered, never inside it.
    m_plasmaPanelEditTimer.start(0);
}

void PanelWindow::takePlasmaPanelEdits()
{
    // Never inside a recovery pass, or while Panel Studio's settings are
    // being taken over: once that is over, the panels still left to Plasma
    // meanwhile. While a profile is applied, or waits to be recovered, once
    // profiles settle.
    if (m_nativePanelRecoveryActive || m_settingsTransactionAdoptionActive)
    {
        m_plasmaPanelEditTimer.start(100);
        return;
    }
    if (profileBusy())
    {
        return;
    }
    // In the order the panels are listed, as their usual places count each
    // other (a panel no longer listed last): a panel's own offset is taken
    // past the panels before it as their editing left them.
    QStringList panels;
    const QStringList listed = m_panelRegistry.panelIds();
    for (const QString &panelId : listed)
    {
        if (m_plasmaPanelEdits.contains(panelId))
        {
            panels.append(panelId);
        }
    }
    for (auto edit = m_plasmaPanelEdits.cbegin(); edit != m_plasmaPanelEdits.cend(); ++edit)
    {
        if (!listed.contains(edit.key()))
        {
            panels.append(edit.key());
        }
    }
    for (const QString &panelId : panels)
    {
        const auto edit = m_plasmaPanelEdits.find(panelId);
        if (edit == m_plasmaPanelEdits.end())
        {
            continue;
        }
        // Where Plasma held the panel when the editing began: what changes
        // from there is Plasma's own settings at work, not Arch Dock's own
        // hiding or a change made while Arch Dock was not watching.
        if (!edit->beforeRead && !edit->ended)
        {
            edit->before = plasmaPanelHostSettings(panelId);
            edit->beforeRead = true;
            if (edit->before)
            {
                edit->startEdge = edit->before->edge;
                edit->placeReadOn = edit->before->edge;
                edit->lengthReadOn = edit->before->edge;
            }
            else
            {
                qWarning() << "Could not read where Plasma held the panel of" << panelId
                           << "as its own settings began to change it; what they change is put back.";
            }
        }
        if (edit->ended && !plasmaPanelEditWaits(panelId))
        {
            // Its spot counts the panels before it by the length they show,
            // which Plasma's edit mode makes longer until a moment after it
            // closes.
            const bool settled = earlierPanelsSettled(panelId);
            if (!settled && !edit->settleBy)
            {
                edit->settleBy = QDeadlineTimer(1000);
            }
            if (!settled && !edit->settleBy->hasExpired())
            {
                m_plasmaPanelEditTimer.start(100);
                continue;
            }
            const bool waited = edit->settleBy.has_value();
            followPlasmaPanelEdit(panelId, edit->before);
            if (waited)
            {
                // The edge was not planned meanwhile.
                m_edgePlanTimer.start();
            }
        }
    }
}

bool PanelWindow::plasmaPanelEditWaits(const QString &panelId) const
{
    if (m_studioDraftHost.panelId == panelId ||
        (m_presetAudition && m_presetAudition->previewDefinition(panelId)) ||
        m_removalRequested.contains(panelId))
    {
        return true;
    }
    // A panel listed before it on its screen, whose editing is still open or
    // waits itself, is taken first: this one's usual place counts it.
    const QStringList listed = m_panelRegistry.panelIds();
    const qsizetype at = listed.indexOf(panelId);
    const int screen = screenIndexForPanel(panelId);
    for (qsizetype earlier = 0; earlier < at; ++earlier)
    {
        if (m_plasmaPanelEdits.contains(listed.at(earlier)) &&
            screenIndexForPanel(listed.at(earlier)) == screen)
        {
            return true;
        }
    }
    return false;
}

bool PanelWindow::earlierPanelsSettled(const QString &panelId) const
{
    const QHash<QString, QRectF> frames = m_windowWatcher.nativePanelFrames();
    const int screen = screenIndexForPanel(panelId);
    for (const QString &earlier : m_panelRegistry.panelIds())
    {
        if (earlier == panelId)
        {
            break;
        }
        const auto report = m_nativeHostReports.constFind(earlier);
        if (report == m_nativeHostReports.cend() || nativePanelId(earlier) < 0 || barHosted(earlier) ||
            !m_panelRegistry.panelValue(earlier, QStringLiteral("visible")).toBool() ||
            screenIndexForPanel(earlier) != screen)
        {
            continue;
        }
        // Its dock, KWin and Plasma name the same length once it is settled.
        const bool sideEdge =
            ArchDock::isSideEdge(m_panelRegistry.panelValue(earlier, QStringLiteral("edge")).toString());
        const auto lengthOf = [sideEdge](const QRectF &window)
        {
            return qRound(sideEdge ? window.height() : window.width());
        };
        const auto frame = frames.constFind(report->windowId);
        if (frame == frames.cend() || qAbs(lengthOf(*frame) - lengthOf(report->bounds)) > 1)
        {
            return false;
        }
        const std::optional<ArchDock::PlasmaPanelHostSettings> held = plasmaPanelHostSettings(earlier);
        if (held && held->shownLength && qAbs(lengthOf(*frame) - *held->shownLength) > 1)
        {
            return false;
        }
    }
    return true;
}

bool PanelWindow::plasmaPanelEditPending(const QString &panelId) const
{
    return m_plasmaPanelEdits.contains(panelId);
}

void PanelWindow::resumePlasmaPanelEdits()
{
    if (!m_plasmaPanelEdits.isEmpty())
    {
        m_plasmaPanelEditTimer.start(0);
    }
}

void PanelWindow::followPlasmaPanelEdit(
    const QString &panelId,
    std::optional<ArchDock::PlasmaPanelHostSettings> before)
{
    // Following Plasma is not held up by an update (UpdateHold.h), but
    // the restart waits while this waits on Plasma.
    const ArchDock::Updates::ChangeUnderWay followingPlasma;
    // A widget Plasma deleted during the editing that could not be put
    // back then is put back by a recovery once this is over.
    const PlasmaPanelEdit edit = m_plasmaPanelEdits.value(panelId);
    const bool widgetLost = edit.widgetLost;
    const auto putWidgetBack = qScopeGuard([this, widgetLost]
    {
        if (widgetLost)
        {
            scheduleNativePanelRecovery();
        }
    });
    m_plasmaPanelEdits.remove(panelId);
    const std::optional<ArchDock::PanelDefinition> definition =
        m_panelRegistry.panelDefinition(panelId);
    // A panel gone, no longer held by Plasma or being removed is left to
    // what looks after it then: a recovery pass, or its removal.
    if (!definition || nativePanelId(panelId) < 0 ||
        nativeOwnershipToken(panelId).trimmed().isEmpty() || barHosted(panelId) ||
        m_removalRequested.contains(panelId))
    {
        return;
    }
    const std::optional<ArchDock::PlasmaPanelHostSettings> after =
        plasmaPanelHostSettings(panelId);
    if (!after)
    {
        // Plasma could not say where it holds the panel (gone, or its screen
        // switched off): a recovery pass looks after it.
        qWarning() << "Could not read the Plasma panel of" << panelId
                   << "after Plasma's own settings changed it; it is put back.";
        m_nativePanelVisibilityStateCache.remove(panelId);
        scheduleNativePanelRecovery();
        return;
    }
    // What Arch Dock last set of the hiding may no longer be what Plasma
    // holds, even where the editing left it as it began (a hiding set in
    // Plasma before where it began was read): it is set again below.
    m_nativePanelVisibilityStateCache.remove(panelId);
    if (before)
    {
        // Sizes as Panel Studio's Width and Height can hold them.
        const ArchDock::PanelSettingsFieldDescriptor *width =
            ArchDock::PanelSettingsSchema::panelDescriptor(QStringLiteral("width"));
        const ArchDock::PanelSettingsFieldDescriptor *height =
            ArchDock::PanelSettingsSchema::panelDescriptor(QStringLiteral("height"));
        // Arch Dock's usual offset for the panel along an edge, aligned there
        // as Plasma names it, as if it stood there already (8 px, plus the
        // length and 8 px more of each switched-on panel listed before it at
        // that corner).
        const auto usualOffsetOn = [this, &panelId](const QString &edge, const QString &alignment)
        {
            return usualNativePanelOffset(panelId, edge, screenIndexForPanel(panelId), alignment, false);
        };
        // How long Plasma would show the panel now with other length limits.
        const auto shownWithin = [this, &panelId](int least, int most)
        {
            const ArchDock::PlasmaPanelAdapter adapter(
                [this](const QString &script)
                {
                    return evaluatePlasmaScriptResultOptional(script);
                });
            return adapter.readShownLengthWithin(nativePanelId(panelId), panelId,
                                                 nativeOwnershipToken(panelId).trimmed(), least, most);
        };
        // Plasma holds a panel longer than its screen's side to the side
        // (normalizedNativePanelPlacement): that is no length Plasma set,
        // and the saved one stays.
        QVariantMap own = definition->toLegacyMap();
        const QString lengthKey = ArchDock::isSideEdge(definition->placement.edge) ? QStringLiteral("height")
                                                                                   : QStringLiteral("width");
        if (const std::optional<int> side = screenLengthAlongEdge(
                definition->host.screenId, definition->host.screenIndex, definition->placement.edge))
            own.insert(lengthKey, std::min(own.value(lengthKey).toInt(), *side));
        // Where its decoration or skin makes the panel thicker than set, both
        // thicknesses are read as the thickness set for it.
        ArchDock::PlasmaPanelHostSettings from = *before;
        ArchDock::PlasmaPanelHostSettings to = *after;
        const int set = own.value(ArchDock::isSideEdge(definition->placement.edge) ? QStringLiteral("width")
                                                                                    : QStringLiteral("height"))
                            .toInt();
        if (from.thickness > set &&
            thicknessForLook(panelId, wornLook([&own](const QString &key) { return own.value(key); }), 0)
                    .value_or(from.thickness) > set)
        {
            to.thickness = ArchDock::thicknessSetByDrag(own, from.thickness, to.thickness);
            from.thickness = set;
        }
        const QVariantMap values = ArchDock::settingsFromPlasmaEdit(
            own, from, to, usualOffsetOn,
            ArchDock::supportedNativeVisibilityModes(nativeVisibilityCapabilities(panelId)),
            std::max(width->minimumValue.toInt(), height->minimumValue.toInt()),
            std::min(width->maximumValue.toInt(), height->maximumValue.toInt()),
            edit.placeReadOn, edit.lengthReadOn, shownWithin);
        if (!values.isEmpty())
        {
            // The sizes read are for the edge the panel ends on (a thickness
            // as large as the old length included), so a move across turns
            // none of them.
            const QVariantMap result = applyPanelSettingsChange(
                panelId, definition->settingsRevision, values, {}, true);
            if (result.value(QStringLiteral("success")).toBool())
            {
                qInfo() << "Panel" << panelId << "took what Plasma's own settings changed:" << values;
            }
            else
            {
                // A change the panel cannot take (a move to an edge its look
                // is not drawn along, say, which takes the thickness set for
                // that edge back with it) does not cost it the hiding set
                // with it: that is tried alone.
                QVariantMap hiding;
                const std::optional<ArchDock::PanelDefinition> current =
                    m_panelRegistry.panelDefinition(panelId);
                if (values.size() > 1 && values.contains(QStringLiteral("visibilityMode")) && current)
                {
                    hiding.insert(QStringLiteral("visibilityMode"),
                                  values.value(QStringLiteral("visibilityMode")));
                    if (!applyPanelSettingsChange(panelId, current->settingsRevision, hiding, {})
                             .value(QStringLiteral("success")).toBool())
                    {
                        hiding.clear();
                    }
                }
                qWarning() << "Panel" << panelId << "could not take what Plasma's own settings changed"
                           << values << result.value(QStringLiteral("errorCode")).toString()
                           << "; it took" << hiding << "and the rest is put back.";
            }
        }
        else if (*before != *after)
        {
            qInfo() << "Panel" << panelId << "takes nothing of what Plasma's own settings changed;"
                    << "it is put back.";
        }
    }
    // What Plasma holds the panel at and its own settings do not say (the
    // edge filled, a move to another screen, Windows go below, a thickness
    // under the smallest, a change refused) is put back from those settings.
    const ArchDock::PanelVisibilityMode mode = ArchDock::panelVisibilityModeFromString(
        m_panelRegistry.panelValue(panelId, QStringLiteral("visibilityMode")).toString());
    if (mode == ArchDock::PanelVisibilityMode::HideForMaximizedOrFullscreen)
    {
        decideCoverPanelHiding(panelId);
    }
    else
    {
        reconcileNativePanelVisibility(
            panelId, nativePanelId(panelId), nativeOwnershipToken(panelId).trimmed(), mode,
            m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool(), {}, true);
    }
    if (!synchronizeNativePanelPlacement(panelId))
    {
        qWarning() << "Could not put back the Plasma panel placement of" << panelId;
    }
}

std::optional<ArchDock::PlasmaPanelHostSettings> PanelWindow::plasmaPanelHostSettings(
    const QString &panelId) const
{
    const ArchDock::PlasmaPanelAdapter adapter(
        [this](const QString &script)
        {
            return evaluatePlasmaScriptResultOptional(script);
        });
    return adapter.readHostSettings(
        nativePanelId(panelId), panelId, nativeOwnershipToken(panelId).trimmed());
}

void PanelWindow::notePlasmaPanelHidingSet(const QString &panelId,
                                           const ArchDock::PlasmaPanelVisibilityApplyResult &applied,
                                           ArchDock::PlasmaPanelHidingMode requested)
{
    // Panel Studio's Visible switch, say, or a profile applied or put back:
    // what Plasma holds afterwards is Arch Dock's, so only a change from
    // there is one of Plasma's own settings. A hiding Plasma did not take
    // (refused, or undone again) leaves Plasma as it was.
    const auto edit = m_plasmaPanelEdits.find(panelId);
    if (edit != m_plasmaPanelEdits.end() && edit->before && applied.success())
    {
        edit->before->hiding = applied.actualHostMode.value_or(
            ArchDock::plasmaPanelHidingModeToString(requested));
    }
}

void PanelWindow::notePlasmaPanelPlacementDecided(const ArchDock::PanelSettingsTransactionDraft &draft)
{
    const QString panelId = draft.candidatePanel.identity.id;
    const auto edit = m_plasmaPanelEdits.find(panelId);
    if (edit == m_plasmaPanelEdits.end() || !edit->before)
    {
        return;
    }
    const QVariantMap previous = draft.previousPanel.toLegacyMap();
    const QVariantMap candidate = draft.candidatePanel.toLegacyMap();
    const auto size = [](const QVariantMap &panel, bool across)
    {
        const bool side = ArchDock::isSideEdge(panel.value(QStringLiteral("edge")).toString());
        return panel.value(side == across ? QStringLiteral("width") : QStringLiteral("height")).toInt();
    };
    const auto changed = [&previous, &candidate](const QString &key)
    {
        return previous.value(key) != candidate.value(key);
    };
    const bool edge = changed(QStringLiteral("edge"));
    const bool thick = size(previous, true) != size(candidate, true);
    // Where along its edge, its own offset 0 where it has none.
    const bool place = changed(QStringLiteral("alignment")) ||
        previous.value(QStringLiteral("offset")).toInt() != candidate.value(QStringLiteral("offset")).toInt();
    // How long: its length choice (Fill, Fit content or Custom) or the length.
    const bool howLong = ArchDock::panelLengthChoice(previous) != ArchDock::panelLengthChoice(candidate)
        || changed(QStringLiteral("dynamic")) || size(previous, false) != size(candidate, false);
    if (!edge && !thick && !place && !howLong)
    {
        return;
    }
    // Arch Dock does not place the panel meanwhile, so Plasma still holds
    // it as its settings left it: from there on, a change is theirs. Only
    // what this change decided starts afresh; what else the editing changed
    // is still taken, on the edge chosen too. But where this change chose
    // an edge other than the one Plasma holds the panel on, Plasma's place
    // and length along its edge say nothing of the one chosen, unless that
    // is the edge the editing began on and they were read there, or set
    // aside as read there (a change along it is then taken as on a move
    // along): they start afresh with the new edge, what they started from
    // set aside. Where a change chose the edge Plasma holds the panel on,
    // they are kept there: what was set aside comes back, unless Arch Dock's
    // own settings decided that part in between. The screen never starts
    // afresh: a move to another screen is still put back.
    const std::optional<ArchDock::PlasmaPanelHostSettings> now = plasmaPanelHostSettings(panelId);
    const auto current = m_plasmaPanelEdits.find(panelId);
    if (!now || current == m_plasmaPanelEdits.end() || !current->before)
    {
        return;
    }
    ArchDock::PlasmaPanelHostSettings &before = *current->before;
    if (edge)
    {
        before.edge = now->edge;
    }
    if (thick)
    {
        before.thickness = now->thickness;
    }
    // A new edge other than Plasma's reads a part again, but where Plasma
    // holds the panel on the edge the editing began on and the part was
    // read there, or set aside as read there: it goes on from that reading,
    // what was set aside coming back. Chosen the edge Plasma holds the panel
    // on, what was set aside comes back too.
    const QString chosen = candidate.value(QStringLiteral("edge")).toString();
    const bool onPlasmasEdge = edge && now->edge == chosen;
    const bool onTheStartEdge = edge && !onPlasmasEdge && now->edge == current->startEdge;
    const auto readThere = [&](const QString &readOn)
    {
        return onTheStartEdge && readOn == now->edge;
    };
    const auto setAsideThere = [&](const auto &setAside)
    {
        return onTheStartEdge && setAside && setAside->second == now->edge;
    };
    const auto readAgain = [&](const QString &readOn, const auto &setAside)
    {
        return edge && !onPlasmasEdge && !readThere(readOn) && !setAsideThere(setAside);
    };
    const auto comesBack = [&](const QString &readOn, const auto &setAside)
    {
        return setAside && (onPlasmasEdge || (!readThere(readOn) && setAsideThere(setAside)));
    };
    if (place || readAgain(current->placeReadOn, current->placeSetAside))
    {
        if (place)
        {
            current->placeSetAside.reset();
        }
        else if (!current->placeSetAside)
        {
            current->placeSetAside = std::pair{before, current->placeReadOn};
        }
        before.alignment = now->alignment;
        before.offset = now->offset;
        current->placeReadOn = now->edge;
    }
    else if (comesBack(current->placeReadOn, current->placeSetAside))
    {
        before.alignment = current->placeSetAside->first.alignment;
        before.offset = current->placeSetAside->first.offset;
        current->placeReadOn = current->placeSetAside->second;
        current->placeSetAside.reset();
    }
    if (howLong || readAgain(current->lengthReadOn, current->lengthSetAside))
    {
        if (howLong)
        {
            current->lengthSetAside.reset();
        }
        else if (!current->lengthSetAside)
        {
            current->lengthSetAside = std::pair{before, current->lengthReadOn};
        }
        before.lengthMode = now->lengthMode;
        before.shownLength = now->shownLength;
        before.minimumLength = now->minimumLength;
        before.maximumLength = now->maximumLength;
        current->lengthReadOn = now->edge;
    }
    else if (comesBack(current->lengthReadOn, current->lengthSetAside))
    {
        const ArchDock::PlasmaPanelHostSettings &was = current->lengthSetAside->first;
        before.lengthMode = was.lengthMode;
        before.shownLength = was.shownLength;
        before.minimumLength = was.minimumLength;
        before.maximumLength = was.maximumLength;
        current->lengthReadOn = current->lengthSetAside->second;
        current->lengthSetAside.reset();
    }
}

bool PanelWindow::reconcileNativePanelVisibility(
    const QString &panelId,
    int containmentId,
    const QString &ownershipToken,
    ArchDock::PanelVisibilityMode requestedMode,
    bool visible,
    QVariantMap persistValues,
    bool followingWindows,
    int answerWithinMs)
{
    if (barHosted(panelId))
    {
        return persistBarVisibility(panelId, requestedMode, persistValues);
    }
    const ArchDock::NativeVisibilityCapabilities capabilities =
        nativeVisibilityCapabilities(panelId);
    const QString requestedModeName = ArchDock::panelVisibilityModeToString(requestedMode);
    const QStringList supportedModes = ArchDock::supportedNativeVisibilityModes(capabilities);
    const ArchDock::PanelVisibilityDecision decision = nativePanelVisibilityDecision(
        panelId, requestedMode, visible);
    // Without KWin's window reports (while KWin restarts, say) a panel set to
    // Hide for maximized windows is decided on the windows known, none then:
    // shown for the moment, or hidden when switched off. Nothing of it is
    // saved, and the panel follows the windows again once they are reported.
    // The modes offered stay those the window watcher allows.
    ArchDock::NativeVisibilityCapabilities deciding = capabilities;
    deciding.coverController = true;
    const ArchDock::NativeVisibilityResolution resolution =
        ArchDock::resolveNativeVisibility(
            requestedMode, decision, !visible, deciding);

    const auto persistence = [this, panelId](const QVariantMap &values)
        -> ArchDock::PlasmaPanelPersistence
    {
        if (values.isEmpty())
        {
            return {};
        }
        return [this, panelId, values]
        {
            return m_panelRegistry.updatePanelChecked(panelId, values);
        };
    };
    // The mode is part of it: two modes can have Plasma's panel the same for
    // the moment (Hide for maximized windows while it is shown, and Always
    // visible), and what is reported of the panel names the mode.
    const auto stateKey = [containmentId](ArchDock::PanelVisibilityMode mode,
                                          ArchDock::PlasmaPanelHidingMode hostMode,
                                          bool temporaryHidden)
    {
        return QStringLiteral("%1|%2|%3|%4")
            .arg(containmentId)
            .arg(ArchDock::panelVisibilityModeToString(mode),
                 ArchDock::plasmaPanelHidingModeToString(hostMode))
            .arg(temporaryHidden ? 1 : 0);
    };
    const auto structuredResult = [&](const ArchDock::PlasmaPanelVisibilityApplyResult &applied,
                                      ArchDock::PanelVisibilityMode effectiveMode,
                                      ArchDock::PlasmaPanelHidingMode requestedHostMode,
                                      bool fallbackAttempted,
                                      const QString &fallbackReason,
                                      const QString &fallbackErrorCode,
                                      const QVariantMap &requestedApply = QVariantMap{})
    {
        QVariantMap structured = applied.toVariantMap();
        structured.insert(QStringLiteral("verified"),
                          applied.success() && applied.ownershipVerified);
        structured.insert(QStringLiteral("requestedMode"), requestedModeName);
        structured.insert(
            QStringLiteral("effectiveMode"),
            ArchDock::panelVisibilityModeToString(effectiveMode));
        structured.insert(
            QStringLiteral("hostMode"),
            applied.actualHostMode.value_or(
                ArchDock::plasmaPanelHidingModeToString(requestedHostMode)));
        structured.insert(QStringLiteral("supportedModes"), supportedModes);
        structured.insert(QStringLiteral("watcherAvailable"), m_windowWatcher.available());
        structured.insert(QStringLiteral("fallbackAttempted"), fallbackAttempted);
        structured.insert(QStringLiteral("fallbackApplied"),
                          fallbackAttempted && applied.success());
        structured.insert(QStringLiteral("fallbackReason"), fallbackReason);
        structured.insert(QStringLiteral("fallbackErrorCode"), fallbackErrorCode);
        if (!requestedApply.isEmpty())
        {
            structured.insert(QStringLiteral("requestedApply"), requestedApply);
        }
        return structured;
    };

    if (containmentId < 0 || ownershipToken.trimmed().isEmpty())
    {
        QVariantMap failed{
            {QStringLiteral("success"), false},
            {QStringLiteral("verified"), false},
            {QStringLiteral("status"), QStringLiteral("failed")},
            {QStringLiteral("errorCode"),
             containmentId < 0
                 ? QStringLiteral("containment-missing")
                 : QStringLiteral("ownership-token-missing")},
            {QStringLiteral("requestedMode"), requestedModeName},
            {QStringLiteral("effectiveMode"), QString{}},
            {QStringLiteral("hostMode"), QString{}},
            {QStringLiteral("supportedModes"), supportedModes},
            {QStringLiteral("watcherAvailable"), m_windowWatcher.available()},
            {QStringLiteral("fallbackAttempted"), false},
            {QStringLiteral("fallbackApplied"), false},
            {QStringLiteral("fallbackReason"), QString{}},
            {QStringLiteral("fallbackErrorCode"), QString{}},
            {QStringLiteral("ownershipVerified"), false},
            {QStringLiteral("rollbackAttempted"), false},
            {QStringLiteral("rollbackSucceeded"), false},
            {QStringLiteral("rollbackErrorCode"), QString{}},
        };
        recordNativePanelVisibilityResult(panelId, std::move(failed));
        return false;
    }

    const bool fallbackRequired = resolution.fallbackApplied;
    const ArchDock::PanelVisibilityMode targetMode = fallbackRequired
        ? ArchDock::PanelVisibilityMode::AlwaysVisible
        : resolution.effectiveMode;
    const ArchDock::PlasmaPanelHidingMode targetHostMode = resolution.hostMode;
    const bool targetTemporaryHidden = fallbackRequired ? false : !visible;
    QVariantMap targetPersistence = persistValues;
    if (fallbackRequired)
    {
        targetPersistence.insert(QStringLiteral("visibilityMode"), QStringLiteral("always"));
        targetPersistence.insert(QStringLiteral("visible"), true);
    }

    const QString requestedStateKey = stateKey(targetMode, targetHostMode, targetTemporaryHidden);
    if (!fallbackRequired && targetPersistence.isEmpty() &&
        m_nativePanelVisibilityStateCache.value(panelId) == requestedStateKey)
    {
        return true;
    }

    const ArchDock::PlasmaPanelAdapter adapter(
        [this, &panelId, answerWithinMs](const QString &script)
        {
            const std::optional<int> answer =
                evaluatePlasmaScriptResultOptional(script, true, {}, answerWithinMs);
            if (!answer && answerWithinMs >= 0)
            {
                m_coverHidingUnanswered.insert(panelId);
                m_coverHidingRetryTimer.start();
            }
            return answer;
        });
    ArchDock::PlasmaPanelVisibilityApplyResult applied = adapter.applyVisibility(
        containmentId,
        panelId,
        ownershipToken,
        targetHostMode,
        targetTemporaryHidden,
        persistence(targetPersistence));
    notePlasmaPanelHidingSet(panelId, applied, targetHostMode);

    if (applied.success())
    {
        m_nativePanelVisibilityStateCache.insert(panelId, requestedStateKey);
        QVariantMap structured = structuredResult(
            applied,
            targetMode,
            targetHostMode,
            fallbackRequired,
            fallbackRequired ? resolution.errorCode : QString{},
            QString{});
        if (fallbackRequired)
        {
            structured.insert(QStringLiteral("status"), QStringLiteral("fallback-applied"));
            structured.insert(QStringLiteral("errorCode"), resolution.errorCode);
            if (panelId == QStringLiteral("bottom") && m_settings.autoHide())
            {
                m_settings.setAutoHide(false);
            }
        }
        recordNativePanelVisibilityResult(panelId, std::move(structured));
        return true;
    }

    m_nativePanelVisibilityStateCache.remove(panelId);
    const QVariantMap requestedApply = applied.toVariantMap();
    if (fallbackRequired || !applied.ownershipVerified ||
        (requestedMode == ArchDock::PanelVisibilityMode::AlwaysVisible && visible))
    {
        QVariantMap structured = structuredResult(
            applied,
            targetMode,
            targetHostMode,
            fallbackRequired,
            fallbackRequired ? resolution.errorCode : applied.errorCode,
            fallbackRequired ? applied.errorCode : QString{});
        if (fallbackRequired)
        {
            structured.insert(QStringLiteral("status"), QStringLiteral("fallback-failed"));
        }
        recordNativePanelVisibilityResult(panelId, std::move(structured));
        return false;
    }

    if (followingWindows)
    {
        // Decided from the windows (a change of them, or the panel left
        // alone), put back after Plasma's own settings changed the panel, or
        // set anew by a pass over the panels: what Plasma did not take is
        // reported and tried again at the next decision, never saved as
        // Always visible in its place.
        recordNativePanelVisibilityResult(
            panelId,
            structuredResult(applied, targetMode, targetHostMode, false,
                             applied.errorCode, QString{}));
        return false;
    }

    QVariantMap fallbackPersistence = persistValues;
    fallbackPersistence.insert(QStringLiteral("visibilityMode"), QStringLiteral("always"));
    fallbackPersistence.insert(QStringLiteral("visible"), true);
    ArchDock::PlasmaPanelVisibilityApplyResult fallback = adapter.applyVisibility(
        containmentId,
        panelId,
        ownershipToken,
        ArchDock::PlasmaPanelHidingMode::None,
        false,
        persistence(fallbackPersistence));
    notePlasmaPanelHidingSet(panelId, fallback, ArchDock::PlasmaPanelHidingMode::None);
    QVariantMap structured = structuredResult(
        fallback,
        ArchDock::PanelVisibilityMode::AlwaysVisible,
        ArchDock::PlasmaPanelHidingMode::None,
        true,
        applied.errorCode,
        fallback.success() ? QString{} : fallback.errorCode,
        requestedApply);
    if (fallback.success())
    {
        structured.insert(QStringLiteral("status"), QStringLiteral("fallback-applied"));
        structured.insert(QStringLiteral("errorCode"), applied.errorCode);
        m_nativePanelVisibilityStateCache.insert(
            panelId,
            stateKey(ArchDock::PanelVisibilityMode::AlwaysVisible,
                     ArchDock::PlasmaPanelHidingMode::None, false));
        if (panelId == QStringLiteral("bottom") && m_settings.autoHide())
        {
            m_settings.setAutoHide(false);
        }
    }
    else
    {
        structured.insert(QStringLiteral("status"), QStringLiteral("fallback-failed"));
    }
    recordNativePanelVisibilityResult(panelId, std::move(structured));
    return fallback.success();
}

bool PanelWindow::synchronizeNativePanelVisibility(const QString &panelId,
                                                   bool visible,
                                                   bool allowMissingHostRecovery,
                                                   std::optional<ArchDock::PanelVisibilityMode> requestedMode,
                                                   QVariantMap persistValues)
{
    if (barHosted(panelId))
    {
        return persistBarVisibility(panelId, requestedMode, persistValues);
    }
    int containmentId = nativePanelId(panelId);
    const QString type = m_panelRegistry.panelValue(
        panelId, QStringLiteral("type")).toString();
    QString ownershipToken = nativeOwnershipToken(panelId).trimmed();
    bool ownedFromDiscovery = false;

    if (!ownershipToken.isEmpty())
    {
        const NativePanelDiscoveryResult discovery = discoverNativePanel(
            panelId, ownershipToken, type);
        switch (discovery.status)
        {
        case NativePanelDiscoveryStatus::QueryFailed:
            qWarning() << "Could not query owned native panels for" << panelId;
            return false;
        case NativePanelDiscoveryStatus::HostConflict:
            if (!m_panelRegistry.recordNativePanelRecoveryConflict(
                    panelId, ownershipToken, QStringLiteral("multiple-owned-hosts")))
            {
                qWarning() << "Could not persist native host conflict for" << panelId;
            }
            return false;
        case NativePanelDiscoveryStatus::RendererConflict:
            if (!m_panelRegistry.recordNativePanelRecoveryConflict(
                    panelId, ownershipToken, QStringLiteral("multiple-or-unverified-renderers")))
            {
                qWarning() << "Could not persist native renderer conflict for" << panelId;
            }
            return false;
        case NativePanelDiscoveryStatus::Missing:
            if (!allowMissingHostRecovery)
            {
                return true;
            }
            if (!m_panelRegistry.detachMissingNativePanelAssociation(
                    panelId, ownershipToken, visible))
            {
                qWarning() << "Could not detach the missing native panel association for"
                           << panelId;
                return false;
            }
            containmentId = -1;
            ownershipToken.clear();
            break;
        case NativePanelDiscoveryStatus::Unique:
            if (!m_panelRegistry.rebindRecoveredNativePanelAssociation(
                    panelId,
                    discovery.containmentId,
                    discovery.dockAppletId,
                    ownershipToken))
            {
                qWarning() << "Could not persist the recovered native panel association for"
                           << panelId;
                return false;
            }
            containmentId = discovery.containmentId;
            ownedFromDiscovery = true;
            // The type saved for the panel is the one its owner chose last.
            if (discovery.dockShowsOtherType && !attachNativeDockApplet(panelId, containmentId))
            {
                qWarning() << "Could not give the dock of" << panelId << "its panel's content type";
                return false;
            }
            break;
        }
    }

    if (ownedFromDiscovery && !allowMissingHostRecovery)
    {
        return true;
    }

    ArchDock::NativeContainmentLifecycleState state;
    state.recordVisible = visible;

    if (containmentId < 0)
    {
        state.hostStatus = ArchDock::NativeContainmentHostStatus::Missing;
    }
    else if (ownedFromDiscovery)
    {
        state.hostStatus = ArchDock::NativeContainmentHostStatus::Owned;
    }
    else
    {
        const std::optional<bool> containmentExists = nativePanelExistence(containmentId);
        if (!containmentExists.has_value())
        {
            qWarning() << "Could not query the stored native panel for" << panelId;
            return false;
        }
        if (!*containmentExists)
        {
            state.hostStatus = ArchDock::NativeContainmentHostStatus::Missing;
        }
        else if (adoptNativePanelOwnership(panelId, containmentId))
        {
            state.hostStatus = ArchDock::NativeContainmentHostStatus::Owned;
        }
        else
        {
            state.hostStatus = ArchDock::NativeContainmentHostStatus::UnownedOrUnverified;
        }
    }

    if (state.hostStatus == ArchDock::NativeContainmentHostStatus::Owned)
    {
        state.rendererAttached = !panelTypeNeedsDockApplet(type) ||
            (ownedFromDiscovery
                 ? nativeDockAppletId(panelId) >= 0
                 : nativeDockAppletIsOwned(
                       panelId, containmentId, nativeDockAppletId(panelId)));
        const std::optional<bool> temporarilyHidden =
            nativePanelTemporarilyHidden(panelId, containmentId);
        if (!temporarilyHidden.has_value())
        {
            return false;
        }
        state.presentation = *temporarilyHidden
            ? ArchDock::NativeContainmentPresentation::Hidden
            : ArchDock::NativeContainmentPresentation::Shown;
    }

    if (state.hostStatus == ArchDock::NativeContainmentHostStatus::Missing &&
        !allowMissingHostRecovery)
    {
        return true;
    }

    ArchDock::NativeContainmentLifecycleIntent intent =
        ArchDock::nativeContainmentLifecycleIntent(
            ArchDock::NativeContainmentLifecycleRequest::Synchronize,
            state);
    if (intent == ArchDock::NativeContainmentLifecycleIntent::AttachRenderer)
    {
        if (!attachVerifiedNativeDockApplet(panelId, containmentId, type))
        {
            return false;
        }
        state.rendererAttached = true;
        intent = ArchDock::nativeContainmentLifecycleIntent(
            ArchDock::NativeContainmentLifecycleRequest::Synchronize,
            state);
    }

    // What is reported of a panel that has no Plasma panel to hide or show.
    const auto recordWithoutHost = [&](bool success, const QString &status, const QString &errorCode)
    {
        recordNativePanelVisibilityResult(panelId, {
            {QStringLiteral("success"), success},
            {QStringLiteral("verified"), success},
            {QStringLiteral("status"), status},
            {QStringLiteral("errorCode"), errorCode},
            {QStringLiteral("requestedMode"),
             ArchDock::panelVisibilityModeToString(
                 requestedMode.value_or(
                     ArchDock::panelVisibilityModeFromString(
                         m_panelRegistry.panelValue(
                             panelId, QStringLiteral("visibilityMode")).toString())))},
            {QStringLiteral("effectiveMode"), QString{}},
            {QStringLiteral("hostMode"), QString{}},
            {QStringLiteral("supportedModes"),
             ArchDock::supportedNativeVisibilityModes(nativeVisibilityCapabilities(panelId))},
            {QStringLiteral("watcherAvailable"), m_windowWatcher.available()},
            {QStringLiteral("fallbackAttempted"), false},
            {QStringLiteral("fallbackApplied"), false},
            {QStringLiteral("fallbackReason"), QString{}},
            {QStringLiteral("fallbackErrorCode"), QString{}},
            {QStringLiteral("ownershipVerified"), false},
            {QStringLiteral("rollbackAttempted"), false},
            {QStringLiteral("rollbackSucceeded"), false},
            {QStringLiteral("rollbackErrorCode"), QString{}},
        });
    };

    switch (intent)
    {
    case ArchDock::NativeContainmentLifecycleIntent::NoAction:
        if (state.hostStatus == ArchDock::NativeContainmentHostStatus::UnownedOrUnverified)
        {
            qWarning() << "Refusing to change visibility of an unowned native panel for" << panelId;
            return false;
        }
        if (state.hostStatus == ArchDock::NativeContainmentHostStatus::Missing)
        {
            const bool persisted = persistValues.isEmpty() ||
                m_panelRegistry.updatePanelChecked(panelId, persistValues);
            if (!persistValues.isEmpty())
            {
                recordWithoutHost(false, QStringLiteral("deferred-no-host"),
                                  persisted ? QStringLiteral("containment-missing")
                                            : QStringLiteral("persistence-failed"));
            }
            return persisted;
        }
        break;
    case ArchDock::NativeContainmentLifecycleIntent::ShowHost:
        break;
    case ArchDock::NativeContainmentLifecycleIntent::RemoveHostPermanently:
    {
        QVariantMap switchedOff = persistValues;
        switchedOff.insert(QStringLiteral("visible"), false);
        switchedOff.insert(QStringLiteral("nativeRecoveryState"), QStringLiteral("detached"));
        switchedOff.insert(QStringLiteral("nativeRecoveryError"), QStringLiteral("switched-off"));
        if (removeNativePanelHost(panelId, switchedOff))
        {
            // Its widget went with it, and a panel made later may get the
            // same number in Plasma.
            m_nativePanelVisibilityStateCache.remove(panelId);
            forgetPanelInteraction(panelId);
            recordWithoutHost(true, QStringLiteral("switched-off"), {});
            return true;
        }
        // Plasma did not remove it (its layout is locked, or it did not
        // answer): hidden as well as Plasma hides a panel, until a recovery
        // pass can remove it.
        qWarning() << "Switched off, the Plasma panel of" << panelId
                   << "could not be removed yet; it is hidden until then.";
        if (!m_nativePanelRecoveryActive)
        {
            scheduleNativePanelRecovery();
        }
        break;
    }
    case ArchDock::NativeContainmentLifecycleIntent::RecreateMissingHost:
        if (!ensureNativePanel(panelId))
        {
            return false;
        }
        containmentId = nativePanelId(panelId);
        ownershipToken = nativeOwnershipToken(panelId).trimmed();
        break;
    case ArchDock::NativeContainmentLifecycleIntent::CreateHost:
    case ArchDock::NativeContainmentLifecycleIntent::AttachRenderer:
        qWarning() << "Unexpected native visibility lifecycle intent for" << panelId;
        return false;
    }

    const ArchDock::PanelVisibilityMode effectiveRequestedMode = requestedMode.value_or(
        ArchDock::panelVisibilityModeFromString(
            m_panelRegistry.panelValue(
                panelId, QStringLiteral("visibilityMode")).toString()));
    // Without a mode or a value to save nobody asked for a change: Plasma is
    // only given the panel's own settings again, and they stay as they are
    // where it does not take them.
    const bool nothingAsked = !requestedMode && persistValues.isEmpty();
    return reconcileNativePanelVisibility(
        panelId,
        containmentId,
        ownershipToken,
        effectiveRequestedMode,
        visible,
        std::move(persistValues),
        nothingAsked);
}

ArchDock::NativePanelPlacementResult PanelWindow::normalizedNativePanelPlacement(
    const QString &panelId, const QVariantMap &overrides) const
{
    const auto definition = runtimePanelDefinition(panelId);
    return definition ? normalizedNativePanelPlacement(*definition, overrides)
        : ArchDock::normalizeNativePanelPlacement({});
}

ArchDock::NativePanelPlacementResult PanelWindow::normalizedNativePanelPlacement(
    const ArchDock::PanelDefinition &definition,
    const QVariantMap &overrides) const
{
    const QString panelId = definition.identity.id;
    const QVariantMap stored = definition.toLegacyMap();
    const ArchDock::NativePanelPlacement defaults = ArchDock::defaultNativePanelPlacement();
    const auto value = [&stored, &overrides](const QString &key)
    {
        return overrides.contains(key)
            ? overrides.value(key)
            : stored.value(key);
    };
    ArchDock::NativePanelPlacementRequest request;
    request.screenStableId = value(QStringLiteral("screenId")).toString();
    request.screenFallbackIndex = overrides.contains(QStringLiteral("screen"))
        ? overrides.value(QStringLiteral("screen")).toInt()
        : definition.host.screenIndex;
    request.edge = value(QStringLiteral("edge")).toString();
    request.alignment = value(QStringLiteral("alignment")).toString();
    request.visibilityMode = value(QStringLiteral("visibilityMode")).toString();

    const bool vertical = request.edge == QStringLiteral("left") ||
        request.edge == QStringLiteral("right");
    const QVariant thickness = value(
        vertical ? QStringLiteral("width") : QStringLiteral("height"));
    const QVariant length = value(
        vertical ? QStringLiteral("height") : QStringLiteral("width"));
    request.thickness = thickness.isValid() ? thickness.toInt() : defaults.thickness;
    // Its own length, held to its screen's side along the edge: longer, the
    // panel would run past the screen's end. The saved length stays.
    const std::optional<int> side =
        screenLengthAlongEdge(request.screenStableId, request.screenFallbackIndex, request.edge);
    const int ownLength = length.isValid() ? length.toInt() : defaults.fixedLength;
    request.fixedLength = side ? std::min(ownLength, *side) : ownLength;
    // Plasma's three length choices. Filling the edge, Plasma's two length
    // limits are the panel's own length, which Plasma's Custom then shows.
    request.lengthMode = ArchDock::panelLengthChoice(value(QStringLiteral("dynamic")).toBool(),
                                                     value(QStringLiteral("lengthMode")).toString());
    if (request.lengthMode == QLatin1String("fill"))
    {
        request.minimumLength = request.fixedLength;
        request.maximumLength = request.fixedLength;
    }
    else
    {
        // As long as its own length at least and, fitting its content, as
        // far as its screen's side.
        const int reach = request.lengthMode == QLatin1String("fit") ? side.value_or(0) : 0;
        request.maximumLength = std::min(std::max({request.maximumLength, request.fixedLength, reach}),
                                         ArchDock::kNativePanelMaximumDimension);
    }

    // Arch Dock's usual place along the edge: 8 px in from the corner it
    // stands at, plus the length and 8 px more of each switched-on panel
    // listed before it at that corner, so it stands past them.
    request.offset = usualNativePanelOffset(panelId, request.edge, request.screenFallbackIndex,
                                            request.alignment,
                                            value(QStringLiteral("edgeHost")).toString() == QLatin1String("bar"));

    const QVariant floatingMargin = value(QStringLiteral("floatingMargin"));
    if (floatingMargin.isValid())
    {
        request.floatingMargin = floatingMargin.toInt();
    }
    ArchDock::NativePanelPlacementResult result = ArchDock::normalizeNativePanelPlacement(request);
    // A bar keeps the usual offset: its own goes to its layout.
    if (!result.placement || value(QStringLiteral("edgeHost")).toString() == QLatin1String("bar"))
    {
        return result;
    }
    ArchDock::NativePanelPlacement &placement = *result.placement;
    // A decoration rising past its band (a launcher seat, spires, a crown)
    // makes the panel as thick as holds it whole, and a skin as thick as
    // holds the icons at their size, never thinner than set. Until the dock
    // has told how thick that is (Arch Dock or the dock just started, another
    // decoration or theme just chosen), a panel Plasma holds thicker stays so.
    const std::optional<int> forLook = thicknessForLook(
        panelId, wornLook(value),
        screenLengthAlongEdge(request.screenStableId, request.screenFallbackIndex,
                              vertical ? QStringLiteral("top") : QStringLiteral("left"))
            .value_or(0));
    placement.thickness = std::max(placement.thickness, forLook.value_or(0));
    placement.thickerStays = !forLook.has_value();
    // On a screen Arch Dock knows, a panel Plasma holds stands where its
    // edge's plan puts it (ArchDock::planEdge). Set to a length, it grows
    // with its icons: Plasma gets the length set for it as the shorter
    // limit and the free room ahead of it as the longer one, and the panel
    // moves back along the edge where its icons need more room than lies
    // ahead. At the start or end of its edge (however its settings spell
    // it), a panel that does not grow stands its own offset past its usual
    // place, the panels before it counted by the length they show.
    int screenIndex = -1;
    const std::optional<QRect> screen =
        screenAreaFor(request.screenStableId, request.screenFallbackIndex, &screenIndex);
    if (screen && side)
    {
        const ArchDock::EdgePlanPanel placed = edgePlanPanel(panelId, value, request.edge, screenIndex, *screen);
        const QList<ArchDock::EdgePlanEntry> plan = nativeEdgePlan(request.edge, screenIndex, *screen, placed);
        const auto entry = std::find_if(plan.cbegin(),
                                        plan.cend(),
                                        [&panelId](const ArchDock::EdgePlanEntry &planned)
                                        {
                                            return planned.id == panelId;
                                        });
        if (entry != plan.cend() && entry->grows &&
            placement.lengthMode == ArchDock::NativePanelLengthMode::Fixed)
        {
            placement.growsWithContent = true;
            placement.minimumLength = entry->minimumLength;
            placement.maximumLength = entry->maximumLength;
            // Plasma centres a panel in the middle whatever its offset: the
            // usual one is written, no more than the room on either side.
            placement.offset = entry->at == ArchDock::EdgeEnd::Middle
                ? std::min(entry->offset, std::max(0, (*side - placement.fixedLength) / 2))
                : entry->offset;
            // A panel moved out of the middle is asked for at the first
            // corner, as Plasma spells it on its edge.
            if (entry->at != ArchDock::EdgeEnd::Middle &&
                placement.alignment == ArchDock::NativePanelAlignment::Center)
            {
                placement.alignment = ArchDock::isSideEdge(request.edge) ? ArchDock::NativePanelAlignment::End
                                                                          : ArchDock::NativePanelAlignment::Start;
            }
            return result;
        }
        if (entry != plan.cend() && placement.alignment != ArchDock::NativePanelAlignment::Center)
        {
            placement.offset = std::clamp(entry->offset, 0, std::max(0, *side - placement.fixedLength));
            return result;
        }
    }
    // Its own offset past the usual place, as far as Panel Studio's Offset
    // goes, no further along than it still fits on its screen and never past
    // the corner.
    if (placement.alignment != ArchDock::NativePanelAlignment::Center)
    {
        const int own = ArchDock::PanelSettingsSchema::normalizePanelValue(
                            QStringLiteral("offset"), value(QStringLiteral("offset"))).toInt();
        const int wanted = placement.offset + own;
        placement.offset = side ? std::clamp(wanted, 0, std::max(0, *side - placement.fixedLength))
                                : std::max(0, wanted);
    }
    else if (side && placement.lengthMode == ArchDock::NativePanelLengthMode::Fixed)
    {
        // Plasma centres a panel in the middle whatever its offset: the usual
        // one is written, no more than the room on either side.
        placement.offset = std::min(placement.offset, std::max(0, (*side - placement.fixedLength) / 2));
    }
    return result;
}

QVariantMap PanelWindow::nativePanelPlacementIntent(const QString &panelId) const
{
    if (!m_panelRegistry.panelIds().contains(panelId))
    {
        return {};
    }

    QVariantMap intent;
    static const QStringList keys{
        QStringLiteral("edge"),
        QStringLiteral("screen"),
        QStringLiteral("screenId"),
        QStringLiteral("alignment"),
        QStringLiteral("dynamic"),
        QStringLiteral("width"),
        QStringLiteral("height"),
        QStringLiteral("floatingMargin"),
    };
    for (const QString &key : keys)
    {
        const QVariant stored = m_panelRegistry.panelValue(panelId, key);
        if (stored.isValid())
        {
            intent.insert(key, stored);
        }
    }
    // The length choice it has; a panel saved before the choice came has the
    // one its Fit content switch gives it.
    intent.insert(QStringLiteral("lengthMode"),
                  ArchDock::panelLengthChoice(
                      m_panelRegistry.panelValue(panelId, QStringLiteral("dynamic")).toBool(),
                      m_panelRegistry.panelValue(panelId, QStringLiteral("lengthMode")).toString()));
    intent.insert(QStringLiteral("offset"), nativePanelOffset(panelId));
    return intent;
}

ArchDock::PlasmaPanelPlacementApplyResult PanelWindow::applyNativePanelPlacementTransaction(
    const QString &panelId,
    int containmentId,
    const QString &ownershipToken,
    const QVariantMap &values,
    bool persistIntent)
{
    ArchDock::PlasmaPanelPlacementApplyResult result;
    result.savedIntent = nativePanelPlacementIntent(panelId);
    const auto definition = persistIntent ? m_panelRegistry.panelDefinition(panelId)
                                          : runtimePanelDefinition(panelId);
    if (!definition || definition->host.kind != ArchDock::PanelHostKind::NativeEdge)
    {
        result.errorCode = QStringLiteral("placement-invalid-panel");
        return result;
    }
    // A bar of Arch Dock's own has no Plasma panel: the bar host places it
    // from its record.
    const bool bar = definition->host.edgeHost == QLatin1String("bar");
    if (!bar && containmentId < 0)
    {
        result.errorCode = QStringLiteral("containment-missing");
        return result;
    }
    if (!bar && ownershipToken.trimmed().isEmpty())
    {
        result.errorCode = QStringLiteral("ownership-token-missing");
        return result;
    }

    const ArchDock::NativePanelPlacementResult normalized =
        normalizedNativePanelPlacement(*definition, values);
    if (!normalized.isValid() || !normalized.placement.has_value())
    {
        result.status = QStringLiteral("failed");
        for (const ArchDock::NativePlacementIssue &issue : normalized.issues)
        {
            if (issue.kind != ArchDock::NativePlacementIssueKind::ValidationError)
            {
                continue;
            }
            ArchDock::PlasmaPanelFieldResult field;
            field.field = issue.field;
            field.requestedValue = values.value(
                ArchDock::nativePlacementFieldName(issue.field)).toString();
            field.failure = ArchDock::PlasmaPanelApplyFailure::InvalidRequest;
            result.fields.append(field);
            if (result.errorCode == QLatin1String("invalid-result"))
            {
                result.errorCode = QStringLiteral("validation-%1").arg(
                    nativePlacementIssueCodeName(issue.code));
            }
            qWarning() << "Native Plasma placement validation failed for" << panelId
                       << "field" << ArchDock::nativePlacementFieldName(issue.field)
                       << "issue" << nativePlacementIssueCodeName(issue.code);
        }
        if (result.errorCode == QLatin1String("invalid-result"))
        {
            result.errorCode = QStringLiteral("placement-invalid");
        }
        return result;
    }
    if (!normalized.isSupported())
    {
        result.status = QStringLiteral("unsupported");
        for (const ArchDock::NativePlacementIssue &issue : normalized.issues)
        {
            if (issue.kind == ArchDock::NativePlacementIssueKind::UnsupportedRequest)
            {
                ArchDock::PlasmaPanelFieldResult field;
                field.field = issue.field;
                field.requestedValue = values.value(
                    ArchDock::nativePlacementFieldName(issue.field)).toString();
                field.status = ArchDock::PlasmaPanelApplyStatus::Unsupported;
                field.failure = ArchDock::PlasmaPanelApplyFailure::PropertyUnsupported;
                result.fields.append(field);
                if (result.errorCode == QLatin1String("invalid-result"))
                {
                    result.errorCode = QStringLiteral("unsupported-%1").arg(
                        nativePlacementIssueCodeName(issue.code));
                }
                qWarning() << "Refusing unsupported normalized native panel placement for"
                           << panelId
                           << "field" << ArchDock::nativePlacementFieldName(issue.field)
                           << "issue" << nativePlacementIssueCodeName(issue.code);
            }
        }
        if (result.errorCode == QLatin1String("invalid-result"))
        {
            result.errorCode = QStringLiteral("placement-unsupported");
        }
        return result;
    }
    if (bar)
    {
        if (persistIntent && !m_panelRegistry.updatePanelChecked(panelId, values))
        {
            result.errorCode = QStringLiteral("persistence-failed");
            return result;
        }
        result.status = QStringLiteral("applied");
        result.errorCode.clear();
        result.ownershipVerified = true;
        result.savedIntent = nativePanelPlacementIntent(panelId);
        scheduleBarRecordsUpdate();
        return result;
    }

    const bool backgroundRecovery = m_nativePanelRecoveryActive && !persistIntent;
    const QVariantMap capturedIntent = definition->toPersistedMap();
    const std::function<bool()> stillCurrent = backgroundRecovery
        ? std::function<bool()>([this, panelId, capturedIntent] {
              const auto current = runtimePanelDefinition(panelId);
              return current && current->toPersistedMap() == capturedIntent;
          })
        : std::function<bool()>{};
    const ArchDock::PlasmaPanelAdapter adapter(
        [this, backgroundRecovery, stillCurrent](const QString &script)
        {
            return evaluatePlasmaScriptResultOptional(script, backgroundRecovery, stillCurrent);
        });
    ArchDock::PlasmaPanelPersistence persistence;
    if (persistIntent)
    {
        persistence = [this, panelId, values]
        {
            return m_panelRegistry.updatePanelChecked(panelId, values);
        };
    }
    try
    {
        result = adapter.applyPlacement(
            containmentId,
            panelId,
            ownershipToken,
            onPlasmasScreen(*normalized.placement, adapter),
            std::move(persistence));
    }
    catch (const PanelWindowHelpers::PlasmaScriptSuperseded &)
    {
        // The foreground operation already owns the newer state. Unwind the
        // stale adapter before it can restore its old native-host snapshot.
        result.status = QStringLiteral("superseded");
        result.errorCode = QStringLiteral("native-placement-intent-changed");
        result.savedIntent = nativePanelPlacementIntent(panelId);
        return result;
    }
    result.savedIntent = nativePanelPlacementIntent(panelId);
    // Where Plasma now stands the panel, for its edge's next plan.
    if (result.success())
    {
        const ArchDock::NativePanelPlacement &asked = *normalized.placement;
        m_nativeEdgeAsked.insert(panelId,
                                 {values.value(QStringLiteral("edge"),
                                               m_panelRegistry.panelValue(panelId, QStringLiteral("edge")))
                                      .toString(),
                                  {placedEnd(asked), asked.offset},
                                  asked.alignment,
                                  asked.minimumLength,
                                  asked.maximumLength,
                                  asked.growsWithContent,
                                  asked.thickerStays ? std::nullopt : std::optional<int>(asked.thickness)});
    }

    for (const ArchDock::PlasmaPanelFieldResult &field : result.fields)
    {
        if (field.status == ArchDock::PlasmaPanelApplyStatus::Applied)
        {
            continue;
        }
        if (field.status == ArchDock::PlasmaPanelApplyStatus::Unsupported)
        {
            qWarning() << "Unsupported native Plasma placement field for" << panelId
                       << "field" << ArchDock::nativePlacementFieldName(field.field)
                       << "requested" << field.requestedValue
                       << "host" << field.hostValue.value_or(QStringLiteral("<unavailable>"))
                       << "reason" << ArchDock::plasmaPanelApplyFailureName(field.failure);
            continue;
        }

        qWarning() << "Failed to apply native Plasma placement field for" << panelId
                   << "field" << ArchDock::nativePlacementFieldName(field.field)
                   << "requested" << field.requestedValue
                   << "observed"
                   << field.actualValue.value_or(QStringLiteral("<unavailable>"))
                   << "final-host"
                   << field.hostValue.value_or(QStringLiteral("<unavailable>"))
                   << "reason" << ArchDock::plasmaPanelApplyFailureName(field.failure);
    }
    if (result.success())
    {
        qInfo() << "Native Plasma placement applied and read back for" << panelId
                << "host" << result.hostState;
    }
    else
    {
        qWarning() << "Native Plasma placement transaction ended for" << panelId
                   << "status" << result.status
                   << "error" << result.errorCode
                   << "rollback-attempted" << result.rollbackAttempted
                   << "rollback-succeeded" << result.rollbackSucceeded
                   << "rollback-error" << result.rollbackErrorCode
                   << "saved-intent" << result.savedIntent
                   << "final-host" << result.hostState;
    }
    return result;
}

QVariantMap PanelWindow::applyNativePanelPlacementDraft(const QString &panelId,
                                                        const QVariantMap &values)
{
    // While an update runs nothing is changed (UpdateHold), so the restart
    // that ends it cuts off nothing.
    if (ArchDock::Updates::UpdateHold::held())
        return ArchDock::Updates::UpdateHold::refusedChange();
    if (profileBusy()) return {{QStringLiteral("success"), false}, {QStringLiteral("errorCode"), QStringLiteral("profile-recovery-or-apply-active")}};

    QVariantMap candidate = values;
    for (auto iterator = candidate.cbegin(); iterator != candidate.cend(); ++iterator)
    {
        if (ArchDock::PanelSettingsSchema::supportsMutationInterface(
                ArchDock::PanelSettingsFieldScope::Panel,
                iterator.key(),
                QStringLiteral("native-placement")))
        {
            continue;
        }
        ArchDock::PlasmaPanelPlacementApplyResult invalid;
        invalid.errorCode = QStringLiteral("unsupported-draft-key-%1").arg(iterator.key());
        recordNativePanelPlacementResult(panelId, invalid);
        return nativePanelPlacementStatus(panelId);
    }
    // A panel moved between a top or bottom edge and a side edge keeps its
    // thickness and length, as Panel Studio moves it (PanelEdgeSize.h).
    if (const auto stored = m_panelRegistry.panelDefinition(panelId))
        ArchDock::keepThicknessAcrossEdges(stored->toLegacyMap(), &candidate);

    if (candidate.contains(QStringLiteral("floatingMargin")) &&
        candidate.value(QStringLiteral("floatingMargin")).toInt() > 0)
    {
        ArchDock::PlasmaPanelPlacementApplyResult unsupported;
        unsupported.status = QStringLiteral("unsupported");
        unsupported.errorCode = QStringLiteral("unsupported-capability-unavailable");
        ArchDock::PlasmaPanelFieldResult field;
        field.field = ArchDock::NativePlacementField::FloatingMargin;
        field.status = ArchDock::PlasmaPanelApplyStatus::Unsupported;
        field.requestedValue = candidate.value(
            QStringLiteral("floatingMargin")).toString();
        field.failure = ArchDock::PlasmaPanelApplyFailure::PropertyUnsupported;
        unsupported.fields.append(field);
        recordNativePanelPlacementResult(panelId, std::move(unsupported));
        return nativePanelPlacementStatus(panelId);
    }

    if (candidate.contains(QStringLiteral("screen")))
    {
        const int requestedScreen = candidate.value(QStringLiteral("screen")).toInt();
        const QList<QScreen *> screens = QGuiApplication::screens();
        if (requestedScreen < 0 || requestedScreen >= screens.size())
        {
            ArchDock::PlasmaPanelPlacementApplyResult invalid;
            invalid.errorCode = QStringLiteral("screen-out-of-range");
            recordNativePanelPlacementResult(panelId, invalid);
            return nativePanelPlacementStatus(panelId);
        }
        candidate.insert(
            QStringLiteral("screenId"),
            ArchDock::persistentScreenId(screens.at(requestedScreen)));
    }
    if (const auto refusal = plasmasPanelRefusal(
            panelId,
            candidate.value(QStringLiteral("edge"), m_panelRegistry.panelValue(panelId, QStringLiteral("edge")))
                .toString().trimmed().toLower(),
            candidate.value(QStringLiteral("screen"), screenIndexForPanel(panelId)).toInt(),
            m_panelRegistry.panelValue(panelId, QStringLiteral("visible")).toBool()))
    {
        qWarning().noquote() << "Panel" << panelId << "stays where it is:" << *refusal;
        ArchDock::PlasmaPanelPlacementApplyResult refused;
        refused.errorCode = QStringLiteral("plasma-panel-on-edge");
        recordNativePanelPlacementResult(panelId, refused);
        return nativePanelPlacementStatus(panelId);
    }

    ArchDock::PlasmaPanelPlacementApplyResult result = applyNativePanelPlacementTransaction(
        panelId,
        nativePanelId(panelId),
        nativeOwnershipToken(panelId).trimmed(),
        candidate,
        true);
    recordNativePanelPlacementResult(panelId, std::move(result));
    return nativePanelPlacementStatus(panelId);
}

bool PanelWindow::applyNativePanelPlacement(const QString &panelId,
                                            int containmentId,
                                            const QString &ownershipToken,
                                            QString *errorCode)
{
    ArchDock::PlasmaPanelPlacementApplyResult result = applyNativePanelPlacementTransaction(
        panelId, containmentId, ownershipToken, {}, false);
    if (errorCode)
    {
        *errorCode = result.errorCode;
    }
    if (result.status == QLatin1String("superseded"))
    {
        // Preserve the foreground result; a fresh pass reconciles current
        // intent. The obsolete pass must not publish failure over that result.
        scheduleNativePanelRecovery();
        return true;
    }
    const bool success = result.success();
    recordNativePanelPlacementResult(panelId, std::move(result));
    return success;
}

bool PanelWindow::synchronizeNativePanelPlacement(const QString &panelId)
{
    const int containmentId = nativePanelId(panelId);
    if (containmentId < 0)
    {
        return true;
    }

    const QString ownershipToken = nativeOwnershipToken(panelId).trimmed();
    if (ownershipToken.isEmpty())
    {
        ArchDock::PlasmaPanelPlacementApplyResult failed;
        failed.errorCode = QStringLiteral("ownership-token-missing");
        recordNativePanelPlacementResult(panelId, std::move(failed));
        return false;
    }
    return applyNativePanelPlacement(panelId, containmentId, ownershipToken);
}
