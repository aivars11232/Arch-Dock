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

BarArrangement reorderedArrangement(const BarArrangement &kept, const QStringList &order, const QString &dock)
{
    BarArrangement result{order, kept.places, kept.gaps};
    // Only what the bar held before and holds now tells whether anything
    // moved: a widget added or removed leaves the others where they stand.
    const auto shared = [](const QStringList &names, const QStringList &others)
    {
        QStringList both;
        std::copy_if(names.cbegin(), names.cend(), std::back_inserter(both),
                     [&others](const QString &name) { return others.contains(name); });
        return both;
    };
    const QStringList stood = shared(kept.order, order);
    const QStringList stand = shared(order, kept.order);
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

    // The one that moved is the one without which nothing changed: either of
    // two that changed places, and beside the dock the widget. After more
    // than one move all the free room goes.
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
    if (moved.size() > 1)
        moved.removeOne(dock);
    result.gaps.removeIf([&moved, &dock](const QString &gap)
    {
        const QString place = gap.left(gap.lastIndexOf(QLatin1Char(':')));
        return moved.isEmpty() || moved.contains(place) || (groupPlace(place) && moved.contains(dock));
    });
    return result;
}

BarArrangement renamedArrangement(const BarArrangement &arrangement, const QHash<QString, QString> &names)
{
    const auto renamed = [&names](const QString &place) { return groupPlace(place) ? place : names.value(place); };
    BarArrangement result;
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
