// PanelIconCapacity: how many icons fit a panel's shape at a 16 pixel gap.
// The shapes' lengths follow LayoutEngine.js (curvedTrack, starPoint,
// ellipsePoint).
#include "PanelIconCapacity.h"

#include "PanelDefinition.h"

#include <QList>
#include <QPointF>
#include <QStringList>

#include <algorithm>
#include <cmath>

namespace
{
// A track's length for a radius of 1, and whether it closes on itself;
// nullopt for a layout that is not one track. A 3D panel stretched sideways
// or up and down (`stretchX`, `stretchY`) moves where its icons stand, not
// the icons, so its track is measured stretched.
struct Track
{
    double perRadius = 0;
    bool closed = true;
    // A Möbius band's two loops cross: each keeps a slot's gap at both of
    // its ends there, two slots in all (LayoutEngine.lobeProgress).
    int crossingGaps = 0;
    // A decoration's hilt in the middle of an open path (decorationHiltReach),
    // and the icons' spacing, which is kept beside it.
    double hiltReach = 0;
    double spacing = 0;
    // How much longer the panel's own stretch makes the path. The hilt is
    // stretched with it, the icons are not.
    double stretched = 1;
};

// A Möbius band's middle line as LayoutEngine.mobiusLine() draws it: a
// lemniscate of Bernoulli made a little fuller, reaching 1.25 of the radius
// either way.
constexpr double mobiusFullness = 1.15;
constexpr double mobiusReach = 1.25;
// How tall an ellipse is drawn against its width, as LayoutEngine.js draws it
// (ellipseHeight).
constexpr double ellipseHeight = 0.62;

std::optional<Track> trackFor(const QString &layout, int polygonSides, double stretchX, double stretchY,
                              double seen)
{
    QList<QPointF> outline;
    bool closed = true;
    const auto onCircle = [&outline](double fromDegrees, double sweepDegrees, int steps, double height = 1) {
        for (int step = 0; step <= steps; ++step)
        {
            const double turn = (fromDegrees + sweepDegrees * step / steps) * M_PI / 180;
            outline.append(QPointF(std::cos(turn), height * std::sin(turn)));
        }
    };
    static const QStringList polygons{QStringLiteral("polygon"), QStringLiteral("triangle"),
        QStringLiteral("square"), QStringLiteral("pentagon"), QStringLiteral("hexagon"),
        QStringLiteral("octagon")};
    int crossingGaps = 0;
    if (layout == QStringLiteral("circular") || layout == QStringLiteral("ring"))
    {
        onCircle(0, 360, 720);
    }
    else if (layout == QStringLiteral("ellipse"))
    {
        onCircle(0, 360, 720, ellipseHeight);
    }
    else if (layout == QStringLiteral("mobius"))
    {
        for (int step = 0; step <= 720; ++step)
        {
            const double turn = M_PI / 2 - 2 * M_PI * step / 720;
            const double sine = std::sin(turn), cosine = std::cos(turn), divisor = 1 + sine * sine;
            outline.append(QPointF(mobiusReach * cosine / divisor,
                                   mobiusReach * mobiusFullness * sine * cosine / divisor));
        }
        crossingGaps = 2;
    }
    else if (polygons.contains(layout) || layout == QStringLiteral("star"))
    {
        int sides = std::clamp(polygonSides, 3, 12);
        if (layout == QStringLiteral("triangle")) sides = 3;
        if (layout == QStringLiteral("square")) sides = 4;
        if (layout == QStringLiteral("pentagon")) sides = 5;
        if (layout == QStringLiteral("hexagon")) sides = 6;
        if (layout == QStringLiteral("octagon")) sides = 8;
        // A star is the six-pointed Star of David whatever the corner count,
        // as LayoutEngine.starPoint() draws it: its points on the radius, its
        // notches where its two triangles cross, 1 / √3 of the way out.
        const bool star = layout == QStringLiteral("star");
        if (star) sides = 6;
        const double notch = 1 / std::sqrt(3.0);
        const int corners = star ? 2 * sides : sides;
        for (int corner = 0; corner <= corners; ++corner)
        {
            const double reach = star && corner % 2 ? notch : 1.0;
            const double turn = -M_PI / 2 + corner * 2 * M_PI / corners;
            outline.append(QPointF(reach * std::cos(turn), reach * std::sin(turn)));
        }
    }
    else
    {
        // The open paths' sweeps, as LayoutEngine.pathSweeps draws them.
        closed = false;
        if (layout == QStringLiteral("arc")) onCircle(205, 130, 260);
        else if (layout == QStringLiteral("semicircle")) onCircle(180, 180, 360);
        else if (layout == QStringLiteral("fan")) onCircle(-148, 116, 232);
        else if (layout == QStringLiteral("radial")) onCircle(-150, 300, 600);
        else return std::nullopt;
    }
    double length = 0;
    for (int index = 1; index < outline.size(); ++index)
        length += std::hypot((outline[index].x() - outline[index - 1].x()) * stretchX,
                             (outline[index].y() - outline[index - 1].y()) * stretchY);
    const double drawn = std::isfinite(seen) && seen > 0 ? seen : 1.0;
    // Round a Möbius band's tight loop ends neighbours a slot apart along it
    // stand a little closer in a straight line: 5 % of it is kept for that.
    if (crossingGaps > 0)
        length *= 0.95;
    return Track{length * drawn, closed, crossingGaps};
}

// How a panel stretches its track: a 3D panel's sideways and up-and-down
// scale, 1 elsewhere.
QPointF stretchOf(const ArchDock::PanelDefinition &definition)
{
    if (definition.surface.rendererTier != QStringLiteral("true3d"))
        return QPointF(1, 1);
    const auto value = [&definition](const char *key) {
        const double number = definition.surface.parameters3D.value(QLatin1String(key), 1.0).toDouble();
        return std::isfinite(number) && number > 0 ? number : 1.0;
    };
    return QPointF(value("scaleX"), value("scaleY"));
}

// The radius the icons are drawn at: never less than three quarters of an
// icon, as the layout draws it.
double drawnRadius(int radius, int iconSize)
{
    return std::max(0.75 * iconSize, double(radius));
}

// How much of an open path a hilt in its middle keeps free, from the middle of
// the icon on one side to the other's, as PanelScene.hiltRoomAt reckons it.
double hiltRoom(const Track &track, int iconSize)
{
    return track.stretched
        * (2 * track.hiltReach * std::max(6.0, iconSize / 1.7) + iconSize + std::max(4.0, track.spacing));
}

// How far apart icons beside a hilt stand once they are closed up: side by
// side in the layout, which knows nothing of a stretch, and as drawn.
double besideHilt(const Track &track, int iconSize)
{
    return iconSize * std::max(1.0, track.stretched);
}

// How many icons stand on a track of this length. Beside a hilt they close up
// until they touch, as many places on one side as on the other
// (LayoutEngine.hiltPlacement).
int placesOn(const Track &track, double length, int iconSize)
{
    const int places = int(std::floor(length / (iconSize + ArchDock::panelIconGap) + 1e-9))
        + (track.closed ? 0 : 1) - track.crossingGaps;
    if (track.hiltReach <= 0)
        return std::max(1, places);
    const double side = (length - hiltRoom(track, iconSize)) / 2;
    return std::min(places, side < -1e-6 ? 0 : 2 * (int(std::floor(side / besideHilt(track, iconSize) + 1e-9)) + 1));
}

// The least length of a track that `count` icons fit on.
double lengthFor(const Track &track, int count, int iconSize)
{
    const int spans = (track.closed ? count : count - 1) + track.crossingGaps;
    const double length = spans * double(iconSize + ArchDock::panelIconGap);
    return track.hiltReach <= 0 ? length
        : std::max(length, hiltRoom(track, iconSize) + 2.0 * ((count + 1) / 2 - 1) * besideHilt(track, iconSize));
}

std::optional<int> leastRadius(const std::optional<Track> &track, int count, int iconSize)
{
    if (!track || iconSize <= 0 || count <= 0)
        return std::nullopt;
    return std::max(0, int(std::ceil(lengthFor(*track, count, iconSize) / track->perRadius - 1e-9)));
}

std::optional<int> largestIcon(const std::optional<Track> &track, int count, int radius)
{
    // One icon alone on an open path fits at any size.
    if (!track || count <= 0 || lengthFor(*track, count, 1) <= 0)
        return std::nullopt;
    // The largest size up to which every one fits: past a size that does not,
    // very large icons fit again, as the drawn radius grows with them.
    std::optional<int> largest;
    for (int size = 1; size <= 512; ++size)
    {
        if (track->perRadius * drawnRadius(radius, size) + 1e-9 * size < lengthFor(*track, count, size))
            break;
        largest = size;
    }
    return largest;
}

// A panel's own track: stretched, and with its decoration's hilt. A skin or a
// baked platform wears no decoration.
std::optional<Track> trackOf(const ArchDock::PanelDefinition &definition, double seen)
{
    const QPointF stretch = stretchOf(definition);
    auto track = trackFor(definition.layout.pathType, definition.layout.polygonSides,
                          stretch.x(), stretch.y(), seen);
    const QString &tier = definition.surface.rendererTier;
    if (track && !track->closed && tier != QStringLiteral("skinned2d") && tier != QStringLiteral("baked2.5d"))
    {
        track->hiltReach = ArchDock::decorationHiltReach(
            definition.surface.parameters3D.value(QStringLiteral("panelDecoration")).toString());
        track->spacing = definition.iconStyle.spacing;
        if (const auto plain = trackFor(definition.layout.pathType, definition.layout.polygonSides, 1, 1, seen))
            track->stretched = track->perRadius / plain->perRadius;
    }
    return track;
}

// How many slots a panel's track holds, not rounded down: the room a change
// may not take from icons that already have too little.
std::optional<double> spaceOf(const ArchDock::PanelDefinition &definition, double seen)
{
    const auto track = trackOf(definition, seen);
    const int size = definition.iconStyle.size;
    if (!track || size <= 0)
        return std::nullopt;
    const double length = track->perRadius * drawnRadius(definition.layout.radius, size);
    const double fitting = length / (size + ArchDock::panelIconGap);
    // Both without the one place more that an open path has, so that a hilt
    // that takes a place always leaves less.
    return track->hiltReach <= 0 ? fitting
        : std::min(fitting, (length - hiltRoom(*track, size)) / besideHilt(*track, size));
}

// Whether one of a panel's own icons sits in its decoration's launcher seat
// instead of in the row, as PanelScene.seatedIndex decides it: only a flat
// panel shows the seat. (A row in segments has none either, nor a limit.)
bool iconInSeat(const ArchDock::PanelDefinition &definition)
{
    if (definition.surface.rendererTier == QStringLiteral("true3d")
        || definition.surface.rendererTier == QStringLiteral("baked2.5d"))
        return false;
    const QVariantMap &values = definition.surface.parameters3D;
    return ArchDock::decorationHasSeat(values.value(QStringLiteral("panelDecoration")).toString())
        && definition.content.canonicalEntryOrder().contains(
            values.value(QStringLiteral("panelDecorationSeat")).toString().trimmed());
}
}

namespace ArchDock
{
std::optional<int> panelIconCapacity(const QString &layout, int radius, int iconSize, int polygonSides,
                                     double stretchX, double stretchY, double seen)
{
    const auto track = trackFor(layout, polygonSides, stretchX, stretchY, seen);
    if (!track || iconSize <= 0)
        return std::nullopt;
    return placesOn(*track, track->perRadius * drawnRadius(radius, iconSize), iconSize);
}

std::optional<int> panelIconCapacity(const PanelDefinition &definition, double seen)
{
    if (definition.host.kind == PanelHostKind::NativeEdge)
        return edgePanelIconLimit;
    const auto track = trackOf(definition, seen);
    const int size = definition.iconStyle.size;
    if (!track || size <= 0)
        return std::nullopt;
    return placesOn(*track, track->perRadius * drawnRadius(definition.layout.radius, size), size);
}

std::optional<int> panelMinimumRadius(const QString &layout, int count, int iconSize, int polygonSides,
                                      double stretchX, double stretchY, double seen)
{
    return leastRadius(trackFor(layout, polygonSides, stretchX, stretchY, seen), count, iconSize);
}

std::optional<int> panelMaximumIconSize(const QString &layout, int count, int radius, int polygonSides,
                                        double stretchX, double stretchY, double seen)
{
    return largestIcon(trackFor(layout, polygonSides, stretchX, stretchY, seen), count, radius);
}

std::optional<int> panelMinimumRadius(const PanelDefinition &definition, double seen)
{
    return leastRadius(trackOf(definition, seen), panelIconCount(definition), definition.iconStyle.size);
}

std::optional<int> panelMaximumIconSize(const PanelDefinition &definition, double seen)
{
    return largestIcon(trackOf(definition, seen), panelIconCount(definition), definition.layout.radius);
}

bool decorationHasSeat(const QString &decoration)
{
    return decoration.trimmed() == QStringLiteral("raptor-hull");
}

bool decorationHasHilt(const QString &decoration)
{
    static const QStringList blades{
        QStringLiteral("plasma-blade-blue"), QStringLiteral("plasma-blade-green"),
        QStringLiteral("plasma-blade-red"), QStringLiteral("plasma-blade-violet"),
        QStringLiteral("twin-plasma-blade")};
    return blades.contains(decoration.trimmed());
}

double decorationHiltReach(const QString &decoration)
{
    return decoration.trimmed() == QStringLiteral("twin-plasma-blade") ? 2.1 : 0.0;
}

bool decorationHangsIcons(const QString &decoration)
{
    static const QStringList hanging{
        QStringLiteral("twisted-vine"), QStringLiteral("grapevine"), QStringLiteral("jungle-liana"),
        QStringLiteral("oak-branch"), QStringLiteral("birch-branch"), QStringLiteral("plane-tree-branch"),
        QStringLiteral("mossy-trunk"), QStringLiteral("old-oak-trunk"), QStringLiteral("enchanted-moss")};
    return hanging.contains(decoration.trimmed());
}

int panelIconCount(const PanelDefinition &definition)
{
    const int icons = int(definition.content.canonicalEntryOrder().size());
    return definition.host.kind != PanelHostKind::NativeEdge && iconInSeat(definition) ? icons - 1 : icons;
}

std::optional<QString> panelIconRoomRefusal(const PanelDefinition &before, const PanelDefinition &after,
                                            double seenBefore, double seenAfter)
{
    // An edge panel's row is drawn to fit its edge at any size.
    if (after.host.kind == PanelHostKind::NativeEdge)
        return std::nullopt;
    const int icons = panelIconCount(after);
    const std::optional<int> room = panelIconCapacity(after, seenAfter);
    const std::optional<double> space = spaceOf(after, seenAfter);
    const std::optional<double> had = spaceOf(before, seenBefore);
    // An icon that leaves the decoration's seat needs a place in the row.
    const bool leftSeat = iconInSeat(before) && !iconInSeat(after);
    if (!room || !space || icons <= *room || (!leftSeat && had && *space >= *had - 1e-9))
        return std::nullopt;
    const auto radius = panelMinimumRadius(after, seenAfter);
    const auto size = panelMaximumIconSize(after, seenAfter);
    const QString fitting = *room > 0
        ? QStringLiteral("its %1 icons fit only %2 here").arg(icons).arg(*room)
        : QStringLiteral("there is no room for its icons here");
    return QStringLiteral("%1: they need a radius of %2 or more, or icons of %3 or less")
        .arg(fitting,
             radius ? QString::number(*radius) : QStringLiteral("-"),
             size ? QString::number(*size) : QStringLiteral("-"));
}

void growPanelToFitIcons(const PanelDefinition &before, PanelDefinition &after,
                         double seenBefore, double seenAfter)
{
    if (!panelIconRoomRefusal(before, after, seenBefore, seenAfter))
        return;
    if (const auto least = panelMinimumRadius(after, seenAfter))
        after.layout.radius = std::max(after.layout.radius, *least);
}
}
