// SPDX-License-Identifier: GPL-3.0-or-later
#include "BarWidgets.h"

#include <QRandomGenerator>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>
#include <iterator>

namespace ArchDock::Bars
{
namespace
{
// A place along a bar that is one of the dock's groups of icons.
bool groupPlace(const QString &place)
{
    return place.startsWith(QLatin1String("group:"));
}

// The names that are among the others too, in their own order: only what the
// bar held before and holds now tells whether anything moved.
QStringList sharedNames(const QStringList &names, const QStringList &others)
{
    QStringList both;
    std::copy_if(names.cbegin(), names.cend(), std::back_inserter(both),
                 [&others](const QString &name) { return others.contains(name); });
    return both;
}

// Which of the same names moved between two orders: the one without which
// nothing changed, or either of two that changed places; none after more than
// one move.
QStringList movedNames(const QStringList &stood, const QStringList &stand)
{
    QStringList moved;
    for (const QString &name : stand)
    {
        QStringList before = stood;
        QStringList after = stand;
        before.removeOne(name);
        after.removeOne(name);
        if (before == after)
            moved.append(name);
    }
    return moved;
}
}

bool validWidgetKey(const QString &key)
{
    static const QRegularExpression grammar(QStringLiteral("\\A[A-Za-z0-9_-]{1,64}\\z"));
    return key != BarWidget::dockKey() && grammar.match(key).hasMatch();
}

bool validWidgetPlugin(const QString &plugin)
{
    static const QRegularExpression grammar(QStringLiteral("\\A[A-Za-z0-9._-]{1,128}\\z"));
    return plugin != QLatin1String("org.archdock.dock") && plugin != QLatin1String("org.archdock.bar")
        && grammar.match(plugin).hasMatch();
}

QList<BarWidget> normalizedBarWidgets(const QList<BarWidget> &widgets)
{
    QList<BarWidget> result;
    QSet<QString> keys;
    bool dock = false;
    for (const BarWidget &widget : widgets)
    {
        if (widget.dock())
        {
            if (!dock)
                result.append({BarWidget::dockKey(), {}});
            dock = true;
            continue;
        }
        if (!validWidgetKey(widget.key) || !validWidgetPlugin(widget.plugin) || keys.contains(widget.key))
            continue;
        keys.insert(widget.key);
        result.append(widget);
    }
    if (!dock)
        result.prepend({BarWidget::dockKey(), {}});
    return result;
}

QList<BarWidget> barWidgetsFromEntries(const QStringList &entries)
{
    QList<BarWidget> widgets;
    for (const QString &entry : entries)
    {
        const QString trimmed = entry.trimmed();
        if (trimmed == BarWidget::dockKey())
        {
            widgets.append({trimmed, {}});
            continue;
        }
        const qsizetype colon = trimmed.indexOf(QLatin1Char(':'));
        if (colon > 0)
            widgets.append({trimmed.left(colon), trimmed.mid(colon + 1)});
    }
    return normalizedBarWidgets(widgets);
}

QStringList barWidgetEntries(const QList<BarWidget> &widgets)
{
    QStringList entries;
    for (const BarWidget &widget : widgets)
        entries.append(widget.dock() ? widget.key : widget.key + QLatin1Char(':') + widget.plugin);
    return entries;
}

QStringList movedInOrder(const QStringList &order, const QString &name, int index)
{
    QStringList moved = order;
    if (moved.removeOne(name))
        moved.insert(std::clamp<qsizetype>(index, 0, moved.size()), name);
    return moved;
}

qsizetype movesDone(const QStringList &kept, const QStringList &order, const QList<BarMove> &moves)
{
    for (qsizetype first = 0; first < moves.size(); ++first)
    {
        QStringList expected = kept;
        for (qsizetype k = first; k < moves.size(); ++k)
        {
            expected = movedInOrder(expected, moves.at(k).name, moves.at(k).index);
            if (expected == order)
                return k + 1;
            // It has the order it had: the first is still to come.
            if (order == kept)
                return 0;
        }
    }
    return 0;
}

BarArrangement reorderedArrangement(const BarArrangement &kept, const QStringList &order, const QString &dock)
{
    BarArrangement result{order, kept.places, kept.gaps, kept.groups};
    // A widget added or removed leaves the others where they stand.
    const QStringList stood = sharedNames(kept.order, order);
    const QStringList stand = sharedNames(order, kept.order);
    if (kept.places.isEmpty() || stood == stand)
        return result;

    result.places.clear();
    for (const QString &name : order)
    {
        if (name == dock)
            std::copy_if(kept.places.cbegin(), kept.places.cend(), std::back_inserter(result.places), groupPlace);
        else
            result.places.append(name);
    }

    // Of the dock and a widget that changed places the widget moved. After
    // more than one move all the free room goes.
    QStringList moved = movedNames(stood, stand);
    if (moved.size() > 1)
        moved.removeOne(dock);
    result.gaps.removeIf([&moved, &dock](const QString &gap)
    {
        const QString place = gap.left(gap.lastIndexOf(QLatin1Char(':')));
        return moved.isEmpty() || moved.contains(place) || (groupPlace(place) && moved.contains(dock));
    });
    return result;
}

BarArrangement reorderedGroups(const BarArrangement &kept, const QStringList &groups, const QString &dock)
{
    if (groups.isEmpty())
        return kept;
    BarArrangement result = kept;
    result.groups = groups;
    // The one plain row of a bar is arranged as "main", whatever its segment is
    // called (nameNow in the bar's main.qml): it takes that name now, while it
    // is known which segment it was.
    if (!kept.groups.isEmpty() && groups != kept.groups)
    {
        const auto segment = [](const QString &place) { return place.mid(6).section(QLatin1Char('~'), 0, 0); };
        const auto named = [&](const QString &name)
        {
            return std::any_of(result.places.cbegin(), result.places.cend(), [&](const QString &place)
                               { return groupPlace(place) && segment(place) == name; });
        };
        const QString plain = QStringLiteral("main");
        const auto stray = std::find_if(result.places.cbegin(), result.places.cend(), [&](const QString &place)
                                        { return groupPlace(place) && !kept.groups.contains(segment(place)) && !groups.contains(segment(place)); });
        // (Any other may have been left behind by a segment that is gone.)
        const QString was = named(plain) && !kept.groups.contains(plain) ? plain
            : stray != result.places.cend() ? segment(*stray) : QString();
        if (!was.isEmpty() && !named(kept.groups.first()))
        {
            const auto rename = [&](QString &place)
            {
                if (groupPlace(place) && segment(place.section(QLatin1Char(':'), 0, 1)) == was)
                    place.replace(6, was.size(), kept.groups.first());
            };
            std::for_each(result.places.begin(), result.places.end(), rename);
            std::for_each(result.gaps.begin(), result.gaps.end(), rename);
        }
    }
    if (kept.places.isEmpty() || kept.groups.isEmpty() || groups == kept.groups)
        return result;

    const auto placeOf = [](const QString &group) { return QStringLiteral("group:") + group; };
    // What came to the bar after it was arranged stands after the rest, as
    // the bar draws it; its place is named now, so it can change, and is known
    // from that of a segment that goes.
    const auto name = [&result](const QString &place)
    {
        if (!result.places.contains(place))
            result.places.append(place);
    };
    for (const QString &held : kept.order)
    {
        if (held != dock)
        {
            name(held);
            continue;
        }
        for (const QString &group : kept.groups)
            name(placeOf(group));
    }
    const QStringList stood = sharedNames(kept.groups, groups);
    const QStringList stand = sharedNames(groups, kept.groups);
    if (stood == stand)
        return result;

    QStringList standing;
    for (const QString &group : stand)
        if (const QString place = placeOf(group); result.places.contains(place))
            standing.append(place);
    qsizetype next = 0;
    for (QString &place : result.places)
        if (next < standing.size() && standing.contains(place))
            place = standing.at(next++);

    // Parts of a group that moved, with widgets between them, are one again.
    const QStringList moved = movedNames(stood, stand);
    const auto partOfMoved = [&](const QString &place)
    {
        const qsizetype cut = place.indexOf(QLatin1Char('~'));
        return cut > 0 && standing.contains(place.left(cut)) && (moved.isEmpty() || moved.contains(place.mid(6, cut - 6)));
    };
    result.places.removeIf(partOfMoved);
    result.gaps.removeIf([&](const QString &gap)
    {
        const QString place = gap.left(gap.lastIndexOf(QLatin1Char(':')));
        if (partOfMoved(place))
            return true;
        return moved.isEmpty() ? standing.contains(place)
                               : std::any_of(moved.cbegin(), moved.cend(),
                                             [&](const QString &group) { return place == placeOf(group); });
    });
    return result;
}

BarArrangement renamedArrangement(const BarArrangement &arrangement, const QHash<QString, QString> &names)
{
    const auto renamed = [&names](const QString &place) { return groupPlace(place) ? place : names.value(place); };
    BarArrangement result;
    result.groups = arrangement.groups;
    for (const QString &name : arrangement.order)
        if (const QString other = names.value(name); !other.isEmpty())
            result.order.append(other);
    for (const QString &place : arrangement.places)
        if (const QString other = renamed(place); !other.isEmpty())
            result.places.append(other);
    for (const QString &gap : arrangement.gaps)
    {
        const qsizetype colon = gap.lastIndexOf(QLatin1Char(':'));
        if (const QString other = colon > 0 ? renamed(gap.left(colon)) : QString(); !other.isEmpty())
            result.gaps.append(other + gap.mid(colon));
    }
    return result;
}

BarArrangement arrangementWithReturned(const BarArrangement &kept, const QStringList &ids,
                                       const QHash<QString, QString> &returned, const QStringList &fresh)
{
    QHash<QString, QString> names;
    const QStringList held = kept.order + kept.places;
    for (const QString &name : held)
    {
        // An id given to a widget just made says nothing of who held the place.
        const bool leftOver = fresh.contains(name)
            || std::find(returned.cbegin(), returned.cend(), name) != returned.cend();
        const QString other = ids.contains(name) && !leftOver ? name
                                                              : returned.value(name, leftOver ? QString() : name);
        if (!other.isEmpty())
            names.insert(name, other);
    }
    return renamedArrangement(kept, names);
}

BarArrangement arrangementWithoutMove(const BarArrangement &now, const BarArrangement &before,
                                      const BarArrangement &dragged)
{
    if (now.places != dragged.places || now.gaps != dragged.gaps)
        return now;
    return {now.order, before.places, before.gaps, now.groups};
}

QString newWidgetKey(const QList<BarWidget> &widgets)
{
    QSet<QString> taken;
    for (const BarWidget &widget : widgets)
        taken.insert(widget.key);
    for (;;)
    {
        const QString key = QStringLiteral("w%1").arg(QRandomGenerator::global()->generate(), 8, 16, QLatin1Char('0'));
        if (!taken.contains(key))
            return key;
    }
}
}
