// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace ArchDock::Bars
{
// One thing an Arch Dock bar holds, in its place along the bar: Arch Dock's
// dock, or a Plasma widget by its plugin id with a key of its own, under which
// the bar host keeps the widget's settings.
struct BarWidget
{
    QString key;
    QString plugin;
    // Settings a widget moved from a Plasma panel brings with it, by group
    // ("General", "" for the widget's own) and name, as Plasma keeps them;
    // the bar host gives them to the widget it makes.
    QVariantMap settings = {};

    [[nodiscard]] bool dock() const { return key == dockKey(); }
    static QString dockKey() { return QStringLiteral("dock"); }
    bool operator==(const BarWidget &) const = default;
};

// A widget's key: letters, digits, "-" and "_", at most 64 of them, and
// never the dock's.
bool validWidgetKey(const QString &key);
// A Plasma widget's plugin id: letters, digits, ".", "-" and "_", at most 128
// of them, and never Arch Dock's own dock or bar.
bool validWidgetPlugin(const QString &plugin);

// The list as a bar keeps it: widgets with a bad key or plugin id, and later
// ones with a key already used, are left out; the dock is there once, first
// when it was missing. Every bar holds its dock: an Empty bar's shows the
// bar's own items.
QList<BarWidget> normalizedBarWidgets(const QList<BarWidget> &widgets);

// The list read from a panel record's entries, "dock" and "<key>:<plugin
// id>", and written back the same way.
QList<BarWidget> barWidgetsFromEntries(const QStringList &entries);
QStringList barWidgetEntries(const QList<BarWidget> &widgets);

// How a bar stands arranged, as its containment keeps it in its settings
// AppletOrder, Arrangement, AppletGaps and GroupOrder: what it holds in its
// record's order, the places along it, once anything on it was dragged, of
// its widgets and of its dock's groups of icons ("group:<id>", and
// "group:<id>~<icon>" for one that goes on behind a widget), the free room
// kept before them ("<place>:<pixels>"), and the ids of the dock's groups in
// its record's order. The widgets and the dock go by one name each in the
// first three: their applet ids there, their keys while the bar is away.
struct BarArrangement
{
    QStringList order;
    QStringList places;
    QStringList gaps;
    QStringList groups = {};

    bool operator==(const BarArrangement &) const = default;
};

// An order with one of its names moved to another place in it, as the
// backend moves a widget in a bar's record.
QStringList movedInOrder(const QStringList &order, const QString &name, int index);

// One such move.
struct BarMove
{
    QString name;
    int index = 0;
};
// Of the moves a bar asked for, one after the other, how many brought its record
// from the order `kept` to `order`, which may show more than one at once; 0 where
// none did, but something else.
qsizetype movesDone(const QStringList &kept, const QStringList &order, const QList<BarMove> &moves);

// A bar's arrangement once its record's order was changed elsewhere than by
// dragging on the bar (in Panel Studio, by a profile): what was arranged
// follows the new order, the dock's groups of icons together in the dock's
// place, and what moved lets go of the free room it kept. A widget added or
// removed alone rearranges nothing.
BarArrangement reorderedArrangement(const BarArrangement &kept, const QStringList &order, const QString &dock);

// A bar's arrangement once its record lists the dock's groups of icons in
// `groups`: groups in another order than the bar followed last change places
// with each other, in the places groups hold, and what moved lets go of the
// free room it kept. A group added or removed alone rearranges nothing, nor
// does a record that lists none.
BarArrangement reorderedGroups(const BarArrangement &kept, const QStringList &groups, const QString &dock);

// An arrangement with its widgets and its dock called by other names, given
// by the ones they have; what has no other name is left out.
BarArrangement renamedArrangement(const BarArrangement &arrangement, const QHash<QString, QString> &names);

// A bar's arrangement once widgets were made on it: `ids` are the ones the
// bar's widgets have now, `returned` gives those of the ones brought back by
// the ids they had when they left, and `fresh` are those of new ones. A
// widget brought back takes its old place, unless one that stayed has that id
// by now; the id of one just made that is named already is left of the widget
// that had it before.
BarArrangement arrangementWithReturned(const BarArrangement &kept, const QStringList &ids,
                                       const QHash<QString, QString> &returned, const QStringList &fresh);

// A bar's arrangement once Arch Dock refused a move made by dragging on it:
// the places and the free room from `before` the drag, while the bar still
// stands as the drag left it (`dragged`). One arranged anew since then stays
// as it stands `now`.
BarArrangement arrangementWithoutMove(const BarArrangement &now, const BarArrangement &before,
                                      const BarArrangement &dragged);

// A key no widget in the list has yet.
QString newWidgetKey(const QList<BarWidget> &widgets);
}
