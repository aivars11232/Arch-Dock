// Normalization and validation of native panel placements.
#include "PanelPlacement.h"

#include <QtGlobal>

#include <algorithm>
#include <limits>
#include <utility>

namespace ArchDock
{
namespace
{
QString normalizedAlias(const QString &value)
{
    QString alias = value.trimmed().toLower();
    alias.remove(QLatin1Char('-'));
    alias.remove(QLatin1Char('_'));
    alias.remove(QLatin1Char(' '));
    return alias;
}

std::optional<NativePanelEdge> normalizedEdge(const QString &value)
{
    const QString alias = normalizedAlias(value);
    if (alias.isEmpty() || alias == QStringLiteral("bottom") ||
        alias == QStringLiteral("bottomedge"))
    {
        return NativePanelEdge::Bottom;
    }
    if (alias == QStringLiteral("top") || alias == QStringLiteral("topedge"))
    {
        return NativePanelEdge::Top;
    }
    if (alias == QStringLiteral("left") || alias == QStringLiteral("leftedge"))
    {
        return NativePanelEdge::Left;
    }
    if (alias == QStringLiteral("right") || alias == QStringLiteral("rightedge"))
    {
        return NativePanelEdge::Right;
    }
    return std::nullopt;
}

std::optional<NativePanelAlignment> normalizedAlignment(const QString &value,
                                                        NativePanelEdge edge)
{
    const QString alias = normalizedAlias(value);
    if (alias.isEmpty() || alias == QStringLiteral("center") ||
        alias == QStringLiteral("centre"))
    {
        return NativePanelAlignment::Center;
    }
    if (alias == QStringLiteral("start"))
    {
        return NativePanelAlignment::Start;
    }
    if (alias == QStringLiteral("end"))
    {
        return NativePanelAlignment::End;
    }

    const bool vertical = edge == NativePanelEdge::Left || edge == NativePanelEdge::Right;
    if ((!vertical && alias == QStringLiteral("left")) ||
        (vertical && (alias == QStringLiteral("right") || alias == QStringLiteral("top"))))
    {
        return NativePanelAlignment::Start;
    }
    if ((!vertical && alias == QStringLiteral("right")) ||
        (vertical && (alias == QStringLiteral("left") || alias == QStringLiteral("bottom"))))
    {
        return NativePanelAlignment::End;
    }
    return std::nullopt;
}

std::optional<NativePanelLengthMode> normalizedLengthMode(const QString &value)
{
    const QString alias = normalizedAlias(value);
    if (alias.isEmpty() || alias == QStringLiteral("fixed") ||
        alias == QStringLiteral("custom"))
    {
        return NativePanelLengthMode::Fixed;
    }
    if (alias == QStringLiteral("fit") || alias == QStringLiteral("dynamic") ||
        alias == QStringLiteral("auto"))
    {
        return NativePanelLengthMode::Fit;
    }
    if (alias == QStringLiteral("fill") || alias == QStringLiteral("full"))
    {
        return NativePanelLengthMode::Fill;
    }
    return std::nullopt;
}

std::optional<NativePanelVisibilityMode> normalizedVisibilityMode(const QString &value)
{
    const QString alias = normalizedAlias(value);
    if (alias.isEmpty() || alias == QStringLiteral("always") ||
        alias == QStringLiteral("none") || alias == QStringLiteral("visible"))
    {
        return NativePanelVisibilityMode::Always;
    }
    if (alias == QStringLiteral("autohide"))
    {
        return NativePanelVisibilityMode::AutoHide;
    }
    if (alias == QStringLiteral("dodge") || alias == QStringLiteral("dodgewindows"))
    {
        return NativePanelVisibilityMode::Dodge;
    }
    if (alias == QStringLiteral("cover"))
    {
        return NativePanelVisibilityMode::Cover;
    }
    return std::nullopt;
}

std::optional<NativePanelReservedSpace> normalizedReservedSpace(const QString &value)
{
    const QString alias = normalizedAlias(value);
    if (alias.isEmpty() || alias == QStringLiteral("automatic") ||
        alias == QStringLiteral("auto"))
    {
        return NativePanelReservedSpace::Automatic;
    }
    if (alias == QStringLiteral("reserve") || alias == QStringLiteral("reserved") ||
        alias == QStringLiteral("exclusive"))
    {
        return NativePanelReservedSpace::Reserve;
    }
    if (alias == QStringLiteral("donotreserve") || alias == QStringLiteral("noreserve") ||
        alias == QStringLiteral("overlay") || alias == QStringLiteral("windowsgobelow"))
    {
        return NativePanelReservedSpace::DoNotReserve;
    }
    return std::nullopt;
}

void addIssue(QList<NativePlacementIssue> *issues,
              NativePlacementField field,
              NativePlacementIssueKind kind,
              NativePlacementIssueCode code)
{
    issues->append({field, kind, code});
}

bool hasIssueKind(const QList<NativePlacementIssue> &issues, NativePlacementIssueKind kind)
{
    return std::any_of(
        issues.cbegin(),
        issues.cend(),
        [kind](const NativePlacementIssue &issue)
        {
            return issue.kind == kind;
        });
}
}

bool NativePanelPlacementResult::isValid() const
{
    return placement.has_value() &&
        !hasIssueKind(issues, NativePlacementIssueKind::ValidationError);
}

bool NativePanelPlacementResult::isSupported() const
{
    return isValid() &&
        !hasIssueKind(issues, NativePlacementIssueKind::UnsupportedRequest);
}

NativePanelPlacement defaultNativePanelPlacement()
{
    return {};
}

NativePanelPlacementResult normalizeNativePanelPlacement(
    const NativePanelPlacementRequest &request,
    const NativePlacementCapabilities &capabilities)
{
    NativePanelPlacement placement = defaultNativePanelPlacement();
    QList<NativePlacementIssue> issues;

    placement.screen.stableId = request.screenStableId.trimmed();
    placement.screen.fallbackIndex = request.screenFallbackIndex;
    placement.offset = request.offset;
    placement.thickness = request.thickness;
    placement.minimumLength = request.minimumLength;
    placement.maximumLength = request.maximumLength;
    placement.fixedLength = request.fixedLength;
    placement.floatingMargin = request.floatingMargin;

    if (request.screenFallbackIndex < 0)
    {
        addIssue(&issues,
                 NativePlacementField::ScreenFallbackIndex,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::OutOfRange);
    }
    if (request.offset < 0)
    {
        addIssue(&issues,
                 NativePlacementField::Offset,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::OutOfRange);
    }
    if (request.thickness < kNativePanelMinimumDimension ||
        request.thickness > kNativePanelMaximumDimension)
    {
        addIssue(&issues,
                 NativePlacementField::Thickness,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::OutOfRange);
    }
    if (request.minimumLength < kNativePanelMinimumDimension ||
        request.minimumLength > kNativePanelMaximumDimension)
    {
        addIssue(&issues,
                 NativePlacementField::MinimumLength,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::OutOfRange);
    }
    if (request.maximumLength < kNativePanelMinimumDimension ||
        request.maximumLength > kNativePanelMaximumDimension)
    {
        addIssue(&issues,
                 NativePlacementField::MaximumLength,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::OutOfRange);
    }
    if (request.fixedLength < kNativePanelMinimumDimension ||
        request.fixedLength > kNativePanelMaximumDimension)
    {
        addIssue(&issues,
                 NativePlacementField::FixedLength,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::OutOfRange);
    }
    if (request.floatingMargin < 0)
    {
        addIssue(&issues,
                 NativePlacementField::FloatingMargin,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::OutOfRange);
    }

    const std::optional<NativePanelEdge> edge = normalizedEdge(request.edge);
    if (edge.has_value())
    {
        placement.edge = *edge;
    }
    else
    {
        addIssue(&issues,
                 NativePlacementField::Edge,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::UnknownAlias);
    }

    const std::optional<NativePanelAlignment> alignment = normalizedAlignment(
        request.alignment, placement.edge);
    if (alignment.has_value())
    {
        placement.alignment = *alignment;
    }
    else
    {
        addIssue(&issues,
                 NativePlacementField::Alignment,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::UnknownAlias);
    }

    const std::optional<NativePanelLengthMode> lengthMode = normalizedLengthMode(
        request.lengthMode);
    if (lengthMode.has_value())
    {
        placement.lengthMode = *lengthMode;
    }
    else
    {
        addIssue(&issues,
                 NativePlacementField::LengthMode,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::UnknownAlias);
    }
    if (request.dynamicLength.has_value())
    {
        const NativePanelLengthMode dynamicMode = *request.dynamicLength
            ? NativePanelLengthMode::Fit
            : NativePanelLengthMode::Fixed;
        if (!request.lengthMode.trimmed().isEmpty() && lengthMode.has_value() &&
            *lengthMode != dynamicMode)
        {
            addIssue(&issues,
                     NativePlacementField::LengthMode,
                     NativePlacementIssueKind::ValidationError,
                     NativePlacementIssueCode::ConflictingValues);
        }
        else
        {
            placement.lengthMode = dynamicMode;
        }
    }

    const std::optional<NativePanelVisibilityMode> visibilityMode =
        normalizedVisibilityMode(request.visibilityMode);
    if (visibilityMode.has_value())
    {
        placement.visibilityMode = *visibilityMode;
    }
    else
    {
        addIssue(&issues,
                 NativePlacementField::VisibilityMode,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::UnknownAlias);
    }

    const std::optional<NativePanelReservedSpace> reservedSpace =
        normalizedReservedSpace(request.reservedSpace);
    if (reservedSpace.has_value())
    {
        placement.reservedSpace = *reservedSpace;
    }
    else
    {
        addIssue(&issues,
                 NativePlacementField::ReservedSpace,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::UnknownAlias);
    }

    if (request.minimumLength > request.maximumLength)
    {
        addIssue(&issues,
                 NativePlacementField::MaximumLength,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::MinimumExceedsMaximum);
    }
    if (request.fixedLength < request.minimumLength ||
        request.fixedLength > request.maximumLength)
    {
        addIssue(&issues,
                 NativePlacementField::FixedLength,
                 NativePlacementIssueKind::ValidationError,
                 NativePlacementIssueCode::FixedLengthOutsideRange);
    }

    if (request.floatingMargin > 0 && !capabilities.supportsFloatingMargin)
    {
        addIssue(&issues,
                 NativePlacementField::FloatingMargin,
                 NativePlacementIssueKind::UnsupportedRequest,
                 NativePlacementIssueCode::CapabilityUnavailable);
    }
    if (reservedSpace.has_value() &&
        *reservedSpace != NativePanelReservedSpace::Automatic &&
        !capabilities.supportsReservedSpace)
    {
        addIssue(&issues,
                 NativePlacementField::ReservedSpace,
                 NativePlacementIssueKind::UnsupportedRequest,
                 NativePlacementIssueCode::CapabilityUnavailable);
    }

    NativePanelPlacementResult result;
    result.issues = issues;
    if (!hasIssueKind(issues, NativePlacementIssueKind::ValidationError))
    {
        result.placement = placement;
    }
    return result;
}

int edgeReserve(const QList<EdgePanel> &panels, const QString &edge, int screenIndex)
{
    int reserve = 8;
    for (const EdgePanel &panel : panels)
    {
        if (panel.visible && panel.edge == edge && panel.screenIndex == screenIndex)
        {
            reserve += qMax(0, panel.thickness) + 8;
        }
    }
    return reserve;
}

EdgeEnd edgeEnd(const QString &edge, const QString &alignment, bool bar)
{
    const std::optional<NativePanelEdge> placedEdge = normalizedEdge(edge);
    if (!placedEdge)
    {
        return EdgeEnd::Middle;
    }
    const std::optional<NativePanelAlignment> placed = normalizedAlignment(alignment, *placedEdge);
    if (!placed || *placed == NativePanelAlignment::Center)
    {
        return EdgeEnd::Middle;
    }
    const bool side = *placedEdge == NativePanelEdge::Left || *placedEdge == NativePanelEdge::Right;
    const bool start = *placed == NativePanelAlignment::Start;
    // Plasma's own "right" on a side edge, where it stands a panel's start,
    // is the bottom.
    return start != (side && !bar) ? EdgeEnd::First : EdgeEnd::Last;
}

int edgeOffset(const QList<EdgePanel> &panels, const QString &panelId)
{
    const auto current = std::find_if(
        panels.cbegin(),
        panels.cend(),
        [&panelId](const EdgePanel &panel)
        {
            return panel.id == panelId;
        });
    if (current == panels.cend() || current->end == EdgeEnd::Middle)
    {
        return 8;
    }

    int offset = 8;
    for (auto panel = panels.cbegin(); panel != current; ++panel)
    {
        if (panel->visible && panel->edge == current->edge &&
            panel->screenIndex == current->screenIndex && panel->end == current->end)
        {
            offset += qMax(0, panel->length) + 8;
        }
    }
    return offset;
}

namespace
{
// The gap a panel keeps from the screen's far end and from every other
// panel along its edge: the 8 px Plasma keeps between a floating panel and
// its corner.
constexpr int kEdgeGap = 8;

// A stretch [from, to) along an edge that something stands in, or that is
// free.
struct Stretch
{
    int from = 0;
    int to = 0;
};

Stretch withGaps(const EdgeSpan &span)
{
    return {span.start - kEdgeGap, span.end() + kEdgeGap};
}

// The same stretch counted from the edge's other corner.
Stretch turned(const Stretch &stretch, int side)
{
    return {side - stretch.to, side - stretch.from};
}

// The stretch of the edge KWin lays a panel out in. Usually the whole side;
// but where a side panel keeping its room was laid out first, KWin starts the
// panel's room at the end of that side panel's window. Where KWin shows the
// panel against where Plasma was last asked to stand it tells which. A
// reading that lands neither on the screen's corner nor on the end of a
// window at that corner comes from a report not yet up to date, and is not
// taken.
std::pair<int, int> layoutRoom(int side, const EdgePlanPanel &panel, const QList<EdgeWall> &walls)
{
    if (!panel.frame || !panel.written)
    {
        return {0, side};
    }
    QList<int> starts{0};
    QList<int> ends{side};
    for (const EdgeWall &wall : walls)
    {
        if (qAbs(wall.along.start) <= 1)
        {
            starts.append(wall.along.end());
        }
        if (qAbs(wall.along.end() - side) <= 1)
        {
            ends.append(wall.along.start);
        }
    }
    const EdgeSpan &frame = *panel.frame;
    const int offset = panel.written->offset;
    switch (panel.written->at)
    {
    case EdgeEnd::First:
        for (const int start : std::as_const(starts))
        {
            if (qAbs(frame.start - offset - start) <= 1)
            {
                return {start, side};
            }
        }
        break;
    case EdgeEnd::Last:
        for (const int end : std::as_const(ends))
        {
            if (qAbs(frame.end() + offset - end) <= 1)
            {
                return {0, end};
            }
        }
        break;
    case EdgeEnd::Middle:
        for (const int start : std::as_const(starts))
        {
            for (const int end : std::as_const(ends))
            {
                if (qAbs(2 * frame.start + frame.length - start - end) <= 2)
                {
                    return {start, end};
                }
            }
        }
        break;
    }
    return {0, side};
}

// The free stretches of [from, to) that nothing in `taken` stands in, in
// order along the edge.
QList<Stretch> freeStretches(int from, int to, QList<Stretch> taken)
{
    std::sort(taken.begin(),
              taken.end(),
              [](const Stretch &one, const Stretch &other)
              {
                  return one.from < other.from;
              });
    QList<Stretch> free;
    int cursor = from;
    for (const Stretch &stretch : std::as_const(taken))
    {
        if (cursor >= to)
        {
            break;
        }
        if (stretch.to <= cursor)
        {
            continue;
        }
        if (stretch.from > cursor)
        {
            free.append({cursor, qMin(stretch.from, to)});
        }
        cursor = qMax(cursor, stretch.to);
    }
    if (cursor < to)
    {
        free.append({cursor, to});
    }
    return free;
}

// The free stretch a panel wanting to stand at `spot` goes to: the one the
// spot lies in, else the next one further from its corner, else the last
// one before the spot.
std::optional<Stretch> stretchFrom(const QList<Stretch> &free, int spot)
{
    for (const Stretch &stretch : free)
    {
        if (stretch.to > spot)
        {
            return stretch;
        }
    }
    if (free.isEmpty())
    {
        return std::nullopt;
    }
    return free.constLast();
}

// The free stretch around `centre`, or the one nearest to it.
std::optional<Stretch> stretchAround(const QList<Stretch> &free, int centre)
{
    std::optional<Stretch> nearest;
    int nearestDistance = std::numeric_limits<int>::max();
    for (const Stretch &stretch : free)
    {
        const int distance = centre < stretch.from ? stretch.from - centre
            : centre >= stretch.to                 ? centre - stretch.to + 1
                                                   : 0;
        if (distance < nearestDistance)
        {
            nearestDistance = distance;
            nearest = stretch;
        }
    }
    return nearest;
}
}

QList<EdgePlanEntry> planEdge(int side, const QList<EdgePlanPanel> &panels, const QList<EdgeWall> &walls)
{
    QList<EdgePlanEntry> plan;
    if (side <= 0)
    {
        return plan;
    }

    QList<std::pair<int, int>> rooms;
    for (const EdgePlanPanel &panel : panels)
    {
        rooms.append(layoutRoom(side, panel, walls));
    }

    // The length a panel keeps room for before its own turn: the length a
    // panel that does not grow shows, the length set for one that does.
    const auto lengthBefore = [](const EdgePlanPanel &panel)
    {
        if (!panel.grows && panel.frame)
        {
            return panel.frame->length;
        }
        if (!panel.grows && panel.shownLength > 0)
        {
            return panel.shownLength;
        }
        return qMax(0, panel.setLength);
    };
    // A panel's usual place, from where KWin starts its room: 8 px, then the
    // length and 8 px more of each panel before it at its corner (as planned,
    // where planned already).
    const auto usualPlace = [&](qsizetype index)
    {
        const EdgePlanPanel &panel = panels.at(index);
        if (panel.end == EdgeEnd::Middle)
        {
            return kEdgeGap;
        }
        int usual = kEdgeGap;
        for (qsizetype before = 0; before < index; ++before)
        {
            if (panels.at(before).end == panel.end)
            {
                usual += (before < plan.size() ? plan.at(before).span.length
                                               : lengthBefore(panels.at(before))) +
                    kEdgeGap;
            }
        }
        return usual;
    };
    // The same plus its own Offset. A centred panel's offset is 8 px whatever
    // its own: Plasma centres it.
    const auto fromCorner = [&](qsizetype index)
    {
        const EdgePlanPanel &panel = panels.at(index);
        return usualPlace(index) + (panel.end == EdgeEnd::Middle ? 0 : panel.ownOffset);
    };
    // Where a panel stands before its own turn: where KWin shows one that
    // does not grow, else at its usual place, at the length it keeps room
    // for.
    const auto footprint = [&](qsizetype index) -> EdgeSpan
    {
        const EdgePlanPanel &panel = panels.at(index);
        if (!panel.grows && panel.frame)
        {
            return *panel.frame;
        }
        const auto [roomStart, roomEnd] = rooms.at(index);
        const int length = lengthBefore(panel);
        const int spot = qMax(0, fromCorner(index));
        switch (panel.end)
        {
        case EdgeEnd::First:
            return {roomStart + spot, length};
        case EdgeEnd::Last:
            return {roomEnd - spot - length, length};
        case EdgeEnd::Middle:
            break;
        }
        return {roomStart + (roomEnd - roomStart - length) / 2, length};
    };
    // The free room a panel keeps its gaps in: 8 px from both ends of the
    // screen, or the whole side for a panel set too long for that.
    const auto keepsGaps = [side](const EdgePlanPanel &panel)
    {
        return qMax(0, panel.setLength) <= side - 2 * kEdgeGap;
    };
    // Other panels' windows standing in a panel's strip, with the gap.
    const auto wallsInStrip = [&walls](const EdgePlanPanel &panel)
    {
        QList<Stretch> taken;
        for (const EdgeWall &wall : walls)
        {
            if (wall.clearance < panel.clearance + panel.depth && wall.reach > panel.clearance)
            {
                taken.append(withGaps(wall.along));
            }
        }
        return taken;
    };

    for (qsizetype index = 0; index < panels.size(); ++index)
    {
        const EdgePlanPanel &panel = panels.at(index);
        const auto [roomStart, roomEnd] = rooms.at(index);
        const int setLength = qMax(0, panel.setLength);
        const int usualOffset = fromCorner(index);
        EdgePlanEntry entry;
        entry.id = panel.id;
        entry.grows = panel.grows;
        entry.at = panel.end;
        entry.usual = usualPlace(index);
        entry.minimumLength = setLength;
        entry.maximumLength = setLength;
        if (!panel.grows)
        {
            entry.offset = panel.end == EdgeEnd::Middle ? usualOffset : qMax(0, usualOffset);
            entry.span = footprint(index);
            plan.append(entry);
            continue;
        }

        // What stands in its way, each with the gap: other panels' windows
        // in its strip, the panels planned before it, and the panels after
        // it at another corner at the length set for them. Panels after it
        // at its own corner keep their room ahead of it.
        QList<Stretch> taken = wallsInStrip(panel);
        for (const EdgePlanEntry &planned : std::as_const(plan))
        {
            taken.append(withGaps(planned.span));
        }
        int keptAhead = 0;
        for (qsizetype after = index + 1; after < panels.size(); ++after)
        {
            const EdgePlanPanel &later = panels.at(after);
            if (later.end != panel.end)
            {
                taken.append(withGaps(footprint(after)));
            }
            else if (panel.end != EdgeEnd::Middle)
            {
                keptAhead += qMax(0, kEdgeGap + later.ownOffset) + lengthBefore(later);
            }
        }
        const int length = qMax(setLength, panel.wantedLength);
        const bool gaps = keepsGaps(panel);

        if (panel.end == EdgeEnd::Middle)
        {
            const QList<Stretch> free =
                freeStretches(gaps ? kEdgeGap : 0, gaps ? side - kEdgeGap : side, taken);
            int planned = setLength;
            int start = roomStart + (roomEnd - roomStart - planned) / 2;
            bool centred = true;
            if (const std::optional<Stretch> room = stretchAround(free, (roomStart + roomEnd) / 2))
            {
                planned = qMin(length, qMax(setLength, room->to - room->from));
                start = roomStart + (roomEnd - roomStart - planned) / 2;
                if (start < room->from || start + planned > room->to)
                {
                    // It cannot stay centred: it moves out of the middle as
                    // little as it must, and never past the screen's end
                    // (set longer than its free room, it then stands over
                    // what is in its way as little as it can).
                    centred = false;
                    start = qMax(room->from, qMin(start, room->to - planned));
                    start = qMax(0, qMin(start, (gaps ? side - kEdgeGap : side) - planned));
                }
            }
            entry.at = centred ? EdgeEnd::Middle : EdgeEnd::First;
            entry.offset = centred ? usualOffset : start - roomStart;
            entry.span = {start, planned};
            plan.append(entry);
            continue;
        }

        // Counted from its own corner, so a panel at the last corner is
        // planned as one at the first.
        const bool fromLast = panel.end == EdgeEnd::Last;
        const int cornerRoom = fromLast ? side - roomEnd : roomStart;
        QList<Stretch> ahead;
        for (const Stretch &stretch : std::as_const(taken))
        {
            ahead.append(fromLast ? turned(stretch, side) : stretch);
        }
        const int nearest = gaps ? cornerRoom + qBound(0, usualOffset, kEdgeGap) : 0;
        const int farthest = gaps ? side - kEdgeGap : side;
        int start = qBound(nearest, cornerRoom + qMax(0, usualOffset), farthest);
        int planned = setLength;
        if (const std::optional<Stretch> room = stretchFrom(freeStretches(nearest, farthest, ahead), start))
        {
            // A spot where something stands moves past it, away from its
            // corner; a panel whose icons need more than the room ahead moves
            // back as far as it needs.
            start = qBound(room->from, start, room->to);
            const int usable = room->to - keptAhead;
            if (start + length <= usable)
            {
                planned = length;
            }
            else
            {
                planned = qMin(length, qMax(setLength, usable - room->from));
                start = qMax(room->from, usable - planned);
            }
        }
        // Never past the screen's end: set longer than its free room, it
        // stands over what is in its way as little as it can.
        start = qMax(0, qMin(start, farthest - planned));
        entry.offset = start - cornerRoom;
        entry.span = fromLast ? EdgeSpan{side - start - planned, planned} : EdgeSpan{start, planned};
        plan.append(entry);
    }

    // Plasma's longer limit for each growing panel: as far as it may grow
    // before it reaches something, with every panel now planned.
    for (qsizetype index = 0; index < plan.size(); ++index)
    {
        EdgePlanEntry &entry = plan[index];
        if (!entry.grows)
        {
            continue;
        }
        const EdgePlanPanel &panel = panels.at(index);
        const bool gaps = keepsGaps(panel);
        QList<Stretch> taken = wallsInStrip(panel);
        for (qsizetype other = 0; other < plan.size(); ++other)
        {
            if (other != index)
            {
                taken.append(withGaps(plan.at(other).span));
            }
        }
        int longest = entry.span.length;
        if (entry.at == EdgeEnd::Middle)
        {
            // A centred panel grows to both sides alike.
            const auto [roomStart, roomEnd] = rooms.at(index);
            const int centre = (roomStart + roomEnd) / 2;
            const QList<Stretch> free =
                freeStretches(gaps ? kEdgeGap : 0, gaps ? side - kEdgeGap : side, taken);
            if (const std::optional<Stretch> room = stretchAround(free, centre))
            {
                longest = 2 * qMin(centre - room->from, room->to - centre);
            }
        }
        else
        {
            const bool fromLast = entry.at == EdgeEnd::Last;
            const int start = fromLast ? side - entry.span.end() : entry.span.start;
            int reach = gaps ? side - kEdgeGap : side;
            for (const Stretch &stretch : std::as_const(taken))
            {
                const Stretch counted = fromLast ? turned(stretch, side) : stretch;
                if (counted.from > start)
                {
                    reach = qMin(reach, counted.from);
                }
            }
            longest = reach - start;
        }
        entry.maximumLength = qMax(
            entry.minimumLength,
            qMin(qMax(longest, entry.span.length), kNativePanelMaximumDimension));
    }
    return plan;
}
}
