// SPDX-License-Identifier: GPL-3.0-or-later
#include "BarLayout.h"

#include <algorithm>

namespace ArchDock::Bars
{
namespace
{
QList<BarRequest> group(const QList<BarRequest> &bars, const QString &alignment)
{
    QList<BarRequest> result;
    for (const BarRequest &bar : bars)
    {
        const QString wanted = bar.alignment == QStringLiteral("start") || bar.alignment == QStringLiteral("end")
            ? bar.alignment : QStringLiteral("center");
        if (wanted == alignment)
            result.append(bar);
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const BarRequest &a, const BarRequest &b) { return a.order < b.order; });
    return result;
}

// What one that fills its edge is left at least, whatever the offsets of the
// others there.
constexpr int LeastFilling = 200;
}

QList<BarPlacement> placeOnEdge(QList<BarRequest> bars, int edgeLength, int gap, const TakenEnds &taken)
{
    const int first = std::max(0, taken.start);
    const int last = std::max(first, edgeLength - std::max(0, taken.end));
    gap = std::max(0, gap);
    int left = last - first - gap * std::max(0, int(bars.size()) - 1), filling = 0;
    for (const BarRequest &bar : std::as_const(bars))
    {
        if (bar.fills)
            ++filling;
        else
            left -= std::max(0, bar.length);
    }
    QList<BarRequest> starts = group(bars, QStringLiteral("start"));
    QList<BarRequest> ends = group(bars, QStringLiteral("end"));
    QList<BarRequest> middle = group(bars, QStringLiteral("center"));
    // An offset takes only what the lengths leave: one set on a larger screen
    // would else push its bar, or those behind it, out of the edge. What is
    // taken at the edge's end counts toward it (`free`).
    left = std::max(0, left);
    int spare = std::max(0, left - filling * LeastFilling);
    const auto hold = [&](BarRequest &bar, int free) {
        bar.offset = bar.fills ? 0 : std::min(std::max(0, bar.offset), free + spare);
        const int takes = std::max(0, bar.offset - free);
        spare -= takes;
        left -= takes;
    };
    for (int index = 0; index < starts.size(); ++index)
        hold(starts[index], index == 0 ? first : 0);
    for (int index = int(ends.size()) - 1; index >= 0; --index)
        hold(ends[index], index == ends.size() - 1 ? edgeLength - last : 0);
    // (The first one's moves the whole group, which stops at the others.)
    for (int index = 0; index < middle.size(); ++index)
        if (index > 0 || middle.at(index).fills || (filling > 0 && middle.at(index).offset > 0))
            hold(middle[index], 0);
    for (QList<BarRequest> *bars : {&starts, &ends, &middle})
        for (BarRequest &bar : *bars)
            if (bar.fills)
                bar.length = left / filling;
    QList<BarPlacement> placed;

    // From the start, each after the one before.
    int cursor = 0;
    for (const BarRequest &bar : std::as_const(starts))
    {
        const int start = std::clamp(cursor + std::max(0, bar.offset), first, last);
        const int length = std::clamp(bar.length, 0, last - start);
        placed.append({bar.id, start, length});
        cursor = start + length + gap;
    }
    const int startTaken = std::clamp(cursor, first, last);

    // From the end, each before the one after; never into the start group.
    cursor = edgeLength;
    QList<BarPlacement> endPlaced;
    for (auto it = ends.crbegin(); it != ends.crend(); ++it)
    {
        const int end = std::clamp(cursor - std::max(0, it->offset), startTaken, last);
        const int length = std::clamp(it->length, 0, end - startTaken);
        endPlaced.prepend({it->id, end - length, length});
        cursor = end - length - gap;
    }
    placed.append(endPlaced);
    const int endTaken = std::clamp(cursor, startTaken, last);

    // The middle group centred and moved by its first bar's offset, kept in
    // the room the others leave.
    if (!middle.isEmpty())
    {
        int wanted = 0;
        for (int index = 0; index < middle.size(); ++index)
        {
            wanted += std::max(0, middle.at(index).length);
            if (index > 0)
                wanted += gap + std::max(0, middle.at(index).offset);
        }
        int start = (edgeLength - wanted) / 2 + middle.constFirst().offset;
        start = std::clamp(start, startTaken, std::max(startTaken, endTaken - wanted));
        for (int index = 0; index < middle.size(); ++index)
        {
            const BarRequest &bar = middle.at(index);
            if (index > 0)
                start = std::min(endTaken, start + std::max(0, bar.offset));
            const int length = std::clamp(bar.length, 0, std::max(0, endTaken - start));
            placed.append({bar.id, start, length});
            start = std::min(endTaken, start + length + gap);
        }
    }
    return placed;
}

int longestOnEdge(QList<BarRequest> bars, const QString &id, int length, int edgeLength, int gap, const TakenEnds &taken)
{
    for (BarRequest &bar : bars)
        if (bar.id == id)
            bar.length = length;
    for (const BarPlacement &placement : placeOnEdge(bars, edgeLength, gap, taken))
        if (placement.id == id)
            return placement.length;
    return 0;
}

int grownThickness(int set, int wanted, bool vertical, double wider)
{
    return std::max(set, std::min(wanted, int(std::max(set * 17 / 10, vertical ? 135 : 120) * std::clamp(wider, 1.0, 2.0))));
}

TakenEnds takenAtCorners(const QRect &screen, const QRect &side, const QList<QRect> &across)
{
    TakenEnds taken;
    for (const QRect &rect : across)
    {
        // One most of the screen deep stands at a side, not along the top or
        // the bottom.
        const QRect shared = rect.intersected(screen);
        if (!shared.intersects(side) || shared.height() >= screen.height() * 3 / 5)
            continue;
        // A floating panel stands a little off its edge, and one of two along
        // the same edge on top of the other; one well inside the screen
        // belongs to neither edge.
        const int above = shared.top() - screen.top();
        const int below = screen.bottom() - shared.bottom();
        if (std::min(above, below) >= screen.height() / 5)
            continue;
        if (above <= below)
            taken.start = std::max(taken.start, above + shared.height());
        else
            taken.end = std::max(taken.end, below + shared.height());
    }
    return taken;
}
}
