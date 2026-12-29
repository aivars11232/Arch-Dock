// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QList>
#include <QRect>
#include <QString>

namespace ArchDock::Bars
{
// One bar asking for room along a screen edge.
struct BarRequest
{
    QString id;
    // Where along the edge it belongs: "start" (left, or top on a side
    // edge), "center" or "end".
    QString alignment = QStringLiteral("center");
    // Its place among the bars with the same alignment, nearer the edge's
    // start first.
    int order = 0;
    // How long it is along the edge, in pixels.
    int length = 0;
    // How far it is moved from where its alignment puts it: away from the
    // edge's start for a start bar, away from the end for an end bar, and
    // towards the end from the middle for a middle bar, as Plasma moves a
    // panel by its offset.
    int offset = 0;
    // One that fills takes what the others leave of the edge, in place of the
    // length and the offset above.
    bool fills = false;
};

// Where a bar stands along its edge: its start, from the edge's start, and
// how long it is there.
struct BarPlacement
{
    QString id;
    int start = 0;
    int length = 0;

    bool operator==(const BarPlacement &) const = default;
};

// How much of a screen edge is taken at its start and at its end, in pixels.
struct TakenEnds
{
    int start = 0;
    int end = 0;

    bool operator==(const TakenEnds &) const = default;
};

// Places one screen edge's bars side by side, `gap` apart and clear of the
// edge's taken ends: those aligned to the start from the start, those to
// the end from the end, the middle ones centred as one group, moved aside
// where the others already stand. Offsets and the middle are the whole
// edge's, so a bar clear of the taken ends stands as it would without them.
// Nothing is placed past the edge: the offsets give way first, then a bar
// that does not fit is shortened to the room left, down to nothing.
QList<BarPlacement> placeOnEdge(QList<BarRequest> bars, int edgeLength, int gap = 8, const TakenEnds &taken = {});

// How long the bar `id` is there at most, if it may be `length` long and the
// others stay as long as they are.
int longestOnEdge(QList<BarRequest> bars, const QString &id, int length, int edgeLength, int gap = 8, const TakenEnds &taken = {});

// How deep a bar set to `set` pixels is made for what stands on it, which asks
// for `wanted`: no less than set, and no more than 1.7 times that, or 120
// pixels (135 down a side) where that is more; `wider` times that for a look
// the viewer has made so much wider.
int grownThickness(int set, int wanted, bool vertical, double wider = 1);

// How much of a left or right edge of `screen` is taken at its top and its
// bottom by `across`, the panels and bars along the screen's top and bottom.
// `side` is where the side edge's bars stand, as deep as they are: only what
// reaches into it takes anything. All in one coordinate system.
TakenEnds takenAtCorners(const QRect &screen, const QRect &side, const QList<QRect> &across);
}
