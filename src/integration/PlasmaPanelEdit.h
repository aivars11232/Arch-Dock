// SPDX-License-Identifier: GPL-3.0-or-later
// What an edge panel takes from a change made in Plasma's own edit mode or
// panel settings. Header only: PanelWindow follows such a change with it, and
// its tests check it.
#pragma once

#include "../PanelVisibility.h"
#include "../model/PanelEdgeSize.h"
#include "PlasmaPanelAdapter.h"

#include <QStringList>
#include <QVariantMap>

#include <algorithm>
#include <cmath>
#include <functional>

namespace ArchDock
{
// The settings a panel takes from an editing in Plasma's own settings that
// took Plasma's panel from `before` to `after`: what the editing changed and
// the panel's own settings (`record`) do not already say, of its edge,
// thickness and hiding, where along its edge it stands and how long it is.
// Nothing is taken from what Plasma could not say, before or after.
//
// A move to another screen goes back whole, its edge with it (the panel's
// settings keep their screen), and with it where the panel stood along its
// edge and how long it was. The thickness goes on the edge the panel ends
// on. On a move across, Panel Studio's transaction then turns only the size
// the editing did not give (one given is already for that edge, even when
// it equals the other size as it was) and takes the icons with the
// thickness, as for a change made in Panel Studio.
// The hiding is taken only by a panel that is switched on, and only as a
// Visibility the panel can have now (`visibilityModes`).
//
// Where along its edge, when the editing moved the panel there (its
// alignment changed, or at the start or end of its edge its offset or the
// edge Plasma holds it on): the panel takes the alignment Plasma ends with
// (on a move across Plasma keeps its own value, whose name then turns: its
// left is a side edge's end), and at the start or end its exact spot, as its
// own offset past Arch Dock's usual place on the edge it ends on
// (`usualOffsetOn` gives that place for an edge and the alignment there:
// 8 px in from the corner the panel stands at, plus the length and 8 px
// more of each switched-on panel listed before it at that corner of the
// edge and screen): whatever its length, a spot taken before Fill or Fit
// content was chosen is kept, and on a move along an edge Plasma keeps its
// offset, so the panel stays where Plasma shows it. A centred panel's
// offset moves nothing (Plasma does not use it there), and nothing is
// taken of the place where Plasma could not say its alignment.
//
// How long: which of Plasma's three length choices it has, Fill, Fit
// content or Custom, is taken; filling its edge, the panel keeps its own
// length. Set to a length, the panel takes the length Plasma shows when
// the editing changed the length mode or set a length, or moved a panel that
// does not fit its content to another edge. A length is set where Plasma's
// own length limits moved so that Plasma shows another length than the
// limits as they were would (`shownWithin` tells that, given two limits;
// without its answer any move of the limits counts). Plasma keeps the limits
// apart for the top and bottom and for the side edges and reads them back on
// a move across, so limits read along an edge of the other orientation set
// no length. Nor does Plasma's ruler, which moves both limits halfway
// towards the length the panel has (in the edit mode, with the room for its
// configure button) each time its position handle takes the panel out of
// the middle of its edge, and as far again away from it each time the
// handle brings the panel back (the Alignment menu's own moves of the panel
// move no limit, but after a drag its Centre for a panel at one end halves
// them): the limits alone tell that move, without asking Plasma
// (`plasmaRulerMovedTheLimits`), except after the runs of such moves listed
// in docs/KNOWN_LIMITATIONS.md, which are taken for a length set. The length
// taken is the one Plasma shows once its edit mode is closed, so not the
// edit-mode length with the room for its configure button, nor one of the
// limits themselves; the room still counts wherever the ruler moved the limits
// towards or away from the edit-mode length (out of the middle or back to it)
// after Arch Dock's reading and those limits give the length: after a length
// set followed by a move out of the middle or back to it, and where one of
// those runs of the ruler is taken. A length set, or the length mode changed
// to a set length, ends fitting the content (a move to another edge alone does
// not, and takes no length from a panel that fits its content). On a move
// across its thickness goes with that length, so that both stay as Plasma
// shows them.
//
// A panel that grows with its icons (Arch Dock gave Plasma the length set for
// it as the shorter limit and the room ahead of it as the longer one) takes a
// length only from a drag of the shorter limit's handle, whatever Plasma then
// shows; the longer limit and a move to another edge set none.
//
// Panel Studio's Apply or a preset kept during the editing can decide some of
// this meanwhile. Plasma's panel as it was then is `before` for what they
// decided, and `placeReadOn` and `lengthReadOn` are the edges Plasma's panel
// was on when the place and the length in `before` were read (empty: the
// edge in `before`).
//
// A size counts as the panel's settings can hold it, from `smallest` to
// `largest` (Panel Studio's Width and Height hold the same range): a panel
// Plasma made thinner than that is the thinnest, its icons following.
//
// Whether Plasma's ruler alone moved the panel's length limits from `before`
// to `after`. Each time its position handle takes the panel out of the
// middle of its edge, the ruler moves both limits halfway towards the
// length the panel has then in Plasma's edit mode; each time the handle
// brings it back to the middle, as far again away from that length. After
// a drag, the Alignment menu's Centre for a panel at one end halves them
// too, leaving the panel there; chosen again it centres the panel and moves
// none, but after a further drag it halves them once more, moving the panel
// as well. The menu's other moves of the panel move no limit. Plasma drops
// the fraction as it stores a halved limit, half a pixel at most, and each
// move back doubles what was dropped before. So
// both limits within a pixel of one or two such moves the same way, towards
// or away from one length within the limits as they were, are the ruler's,
// whatever alignment the panel ends with, and so are both within 2 px each of
// where they were (out and back again leaves a limit at most a pixel short; a
// person's drag of 2 px or less on each limit is taken for the ruler's too).
// A person's length set with one or two such moves before or after it ends
// there too, and is taken for the ruler's, where it moved the two limits by
// about the same amount and the length the moves take them towards or away
// from lies within the limits as they were: the two changes may differ by
// about 2 px where no move follows the set, 4 to 5 where one move out does,
// about 10 where two do, 1 where a move back does and none where two do, so a
// drag of one handle by that much counts too. Longer runs of the ruler's moves
// can leave the limits elsewhere, as can Plasma bringing the upper limit in
// where the ruler took it past the screen's end, and are then taken for a
// person's (they are listed in docs/KNOWN_LIMITATIONS.md, with the length sets
// taken for the ruler's). One limit exactly where it was, the other moved
// further, is a person's drag of one handle (the ruler moves the lower limit
// alone only where the panel is as long as the upper one, also listed there).
// Plasma holds the panel's length between its limits, so limits at one length,
// as Arch Dock sets them for a panel that fills its edge, the ruler does not
// move at all.
inline bool plasmaRulerMovedTheLimits(const PlasmaPanelHostSettings &before, const PlasmaPanelHostSettings &after)
{
    if (!before.minimumLength || !before.maximumLength || !after.minimumLength || !after.maximumLength ||
        *before.minimumLength == *before.maximumLength)
    {
        return false;
    }
    const double least = *before.minimumLength;
    const double most = *before.maximumLength;
    const double lowest = *after.minimumLength;
    const double highest = *after.maximumLength;
    const double low = std::abs(lowest - least);
    const double high = std::abs(highest - most);
    if (low <= 2 && high <= 2)
    {
        return true;
    }
    if (low == 0 || high == 0)
    {
        return false;
    }
    // How much of a limit's distance from that length a move leaves: half
    // once out of the middle, a quarter twice, twice as much once back to
    // it, four times twice.
    for (const double share : {0.5, 0.25, 2.0, 4.0})
    {
        // The length both limits moved towards or away from, as the two tell
        // it together, held within the limits as they were (std::min and
        // std::max, as std::clamp needs them in order).
        const double length = std::min(
            std::max(((lowest - share * least) + (highest - share * most)) / (2 * (1 - share)), least), most);
        if (std::abs(lowest - (share * least + (1 - share) * length)) <= 1 &&
            std::abs(highest - (share * most + (1 - share) * length)) <= 1)
        {
            return true;
        }
    }
    return false;
}

// The thickness set for a panel its decoration makes thicker (`shown` when
// Plasma's editing began), once the editing made it `dragged` thick. The
// panel's icons and its decoration follow the thickness set, and the
// decoration decides how thick the panel is: so set, it comes out about as
// thick as it was dragged. Icons that fill the panel are its thickness less
// 24 (PanelWindow's rule for a new thickness), others keep their share of it.
inline int thicknessSetByDrag(const QVariantMap &record, int shown, int dragged)
{
    const int set = record.value(isSideEdge(record.value(QStringLiteral("edge")).toString())
                                     ? QStringLiteral("width")
                                     : QStringLiteral("height"))
                        .toInt();
    if (shown <= set || set <= 0 || dragged == shown)
    {
        return dragged == shown ? set : dragged;
    }
    const double share = double(dragged) / shown;
    const int icon = record.value(QStringLiteral("iconSize"), 52).toInt();
    return icon == std::clamp(set - 24, 24, 128) ? qRound(icon * share) + 24 : qRound(set * share);
}

inline QVariantMap settingsFromPlasmaEdit(const QVariantMap &record,
                                          const PlasmaPanelHostSettings &before,
                                          const PlasmaPanelHostSettings &after,
                                          const std::function<int(const QString &, const QString &)> &usualOffsetOn,
                                          const QStringList &visibilityModes,
                                          int smallest,
                                          int largest,
                                          const QString &placeReadOn = {},
                                          const QString &lengthReadOn = {},
                                          const std::function<std::optional<int>(int, int)> &shownWithin = {})
{
    QVariantMap values;
    const QString recordEdge = record.value(QStringLiteral("edge")).toString();
    QString edge = recordEdge;
    const bool otherScreen = before.screen >= 0 && after.screen >= 0 && after.screen != before.screen;
    if (after.edge != before.edge && after.edge != recordEdge && !otherScreen)
    {
        edge = after.edge;
        values.insert(QStringLiteral("edge"), edge);
    }
    const QString recordThickness = isSideEdge(recordEdge) ? QStringLiteral("width")
                                                           : QStringLiteral("height");
    const int thickness = std::clamp(after.thickness, smallest, largest);
    if (thickness != std::clamp(before.thickness, smallest, largest) &&
        thickness != record.value(recordThickness).toInt())
    {
        values.insert(isSideEdge(edge) ? QStringLiteral("width") : QStringLiteral("height"),
                      thickness);
    }
    if (after.hiding != before.hiding && record.value(QStringLiteral("visible")).toBool())
    {
        const std::optional<PanelVisibilityMode> mode =
            panelVisibilityModeForPlasmaHiding(after.hiding);
        const QString name = mode ? panelVisibilityModeToString(*mode) : QString();
        if (mode && visibilityModes.contains(name) &&
            normalizedPanelVisibilityMode(
                record.value(QStringLiteral("visibilityMode")).toString()) != mode)
        {
            values.insert(QStringLiteral("visibilityMode"), name);
        }
    }
    if (otherScreen)
    {
        return values;
    }

    // Where along its edge: Plasma's alignment and, at the start or end of
    // the edge the panel ends on, its spot, both as Plasma shows them, once
    // the editing moved the panel.
    if (!before.alignment.isEmpty() && !after.alignment.isEmpty())
    {
        const QString placeEdge = placeReadOn.isEmpty() ? before.edge : placeReadOn;
        const bool centred = after.alignment == QLatin1String("center");
        const bool moved = after.alignment != before.alignment ||
            (!centred && (after.edge != placeEdge ||
                          (before.offset && after.offset && *after.offset != *before.offset)));
        const QString alignment = record.value(QStringLiteral("alignment")).toString();
        if (moved && after.alignment != (alignment.isEmpty() ? QStringLiteral("center") : alignment))
        {
            values.insert(QStringLiteral("alignment"), after.alignment);
        }
        if (moved && !centred && after.offset)
        {
            // As far as Panel Studio's Offset goes either way.
            const int offset = std::clamp(*after.offset - usualOffsetOn(edge, after.alignment),
                                          -kNativePanelMaximumDimension, kNativePanelMaximumDimension);
            if (offset != record.value(QStringLiteral("offset")).toInt())
            {
                values.insert(QStringLiteral("offset"), offset);
            }
        }
    }

    // How long: filling its edge, fitting its content or set to a length, as
    // the editing left it; set, the length Plasma shows, on the edge the
    // panel ends on.
    const bool modeChanged =
        !before.lengthMode.isEmpty() && !after.lengthMode.isEmpty() && after.lengthMode != before.lengthMode;
    const auto changed = [](const std::optional<int> &was, const std::optional<int> &is)
    {
        return was && is && *was != *is;
    };
    const QString lengthEdge = lengthReadOn.isEmpty() ? before.edge : lengthReadOn;
    // Which of Plasma's three length choices it has (panelLengthChoice): a
    // length set ends fitting and filling alike.
    const QString choice = panelLengthChoice(record);
    const bool fits = choice == QLatin1String("fit");
    const bool fills = choice == QLatin1String("fill");
    // A panel that grows with its icons: Arch Dock gave Plasma the length set
    // for it as the shorter limit and the room ahead of it as the longer one.
    // A drag of the shorter limit's handle sets its length, even where
    // nothing shown changes; the longer one is put back to the room at its
    // edge's next plan, and a move to another edge keeps the length set for
    // it. The ruler's own moves of the limits set nothing.
    const int heldLength =
        record.value(isSideEdge(recordEdge) ? QStringLiteral("height") : QStringLiteral("width")).toInt();
    if (choice == QLatin1String("fixed") && !modeChanged && after.lengthMode == QLatin1String("fixed") &&
        before.minimumLength && before.maximumLength && *before.minimumLength == heldLength &&
        *before.maximumLength > *before.minimumLength)
    {
        if (changed(before.minimumLength, after.minimumLength) &&
            isSideEdge(after.edge) == isSideEdge(lengthEdge) && !plasmaRulerMovedTheLimits(before, after))
        {
            const int length = std::clamp(*after.minimumLength, smallest, largest);
            if (length != heldLength)
            {
                values.insert(isSideEdge(edge) ? QStringLiteral("height") : QStringLiteral("width"), length);
            }
        }
        return values;
    }
    // A length set: the limits moved, not by the ruler alone, and with them
    // as they were Plasma would show the panel another length now (or cannot
    // say). Not known without the length Plasma shows, nor where the length
    // was read along an edge of the other orientation.
    bool lengthSet = after.shownLength.has_value() && isSideEdge(after.edge) == isSideEdge(lengthEdge) &&
        (changed(before.minimumLength, after.minimumLength) || changed(before.maximumLength, after.maximumLength)) &&
        !plasmaRulerMovedTheLimits(before, after);
    if (lengthSet && shownWithin && before.minimumLength && before.maximumLength)
    {
        const std::optional<int> shownBefore = shownWithin(*before.minimumLength, *before.maximumLength);
        lengthSet = !shownBefore || *shownBefore != *after.shownLength;
    }
    if (modeChanged && after.lengthMode == QLatin1String("fill"))
    {
        if (!fills)
            values.insert(QStringLiteral("lengthMode"), QStringLiteral("fill"));
    }
    else if ((modeChanged || lengthSet) && after.lengthMode == QLatin1String("fixed") && fits)
    {
        values.insert(QStringLiteral("dynamic"), false);
    }
    else if ((modeChanged || lengthSet) && after.lengthMode == QLatin1String("fixed") && fills)
    {
        values.insert(QStringLiteral("lengthMode"), QStringLiteral("fixed"));
    }
    else if (modeChanged && after.lengthMode == QLatin1String("fit") && !fits)
    {
        values.insert(QStringLiteral("dynamic"), true);
    }
    // A move to another edge alone takes the length Plasma shows there only
    // for a panel set to a length.
    if (after.lengthMode == QLatin1String("fixed") && after.shownLength &&
        (modeChanged || lengthSet || (after.edge != lengthEdge && !fits)))
    {
        // Measured against the length the panel's settings give it on its
        // own edge, which on a move across is its other size.
        const bool side = isSideEdge(edge);
        const int length = std::clamp(*after.shownLength, smallest, largest);
        if (length != record.value(isSideEdge(recordEdge) ? QStringLiteral("height")
                                                          : QStringLiteral("width")).toInt())
        {
            values.insert(side ? QStringLiteral("height") : QStringLiteral("width"), length);
            const QString thicknessKey = side ? QStringLiteral("width") : QStringLiteral("height");
            if (side != isSideEdge(recordEdge) && !values.contains(thicknessKey))
            {
                values.insert(thicknessKey, record.value(recordThickness).toInt());
            }
        }
    }
    return values;
}
}
