// SPDX-License-Identifier: GPL-3.0-or-later
#include "bars/BarWidgets.h"

#include <QSet>
#include <QtTest>

using ArchDock::Bars::BarWidget;
using namespace ArchDock::Bars;

class BarWidgetsTest : public QObject
{
    Q_OBJECT

private slots:
    void entriesAreReadAndWrittenTheSameWay()
    {
        const QStringList entries{QStringLiteral("w1:org.kde.plasma.kickoff"), QStringLiteral("dock"),
                                  QStringLiteral("w2:org.kde.plasma.digitalclock")};
        const QList<BarWidget> widgets = barWidgetsFromEntries(entries);
        QCOMPARE(widgets.size(), 3);
        QCOMPARE(widgets.at(0), (BarWidget{QStringLiteral("w1"), QStringLiteral("org.kde.plasma.kickoff")}));
        QVERIFY(widgets.at(1).dock());
        QCOMPARE(widgets.at(2).plugin, QStringLiteral("org.kde.plasma.digitalclock"));
        QCOMPARE(barWidgetEntries(widgets), entries);
    }

    void theDockIsThereOnce()
    {
        // Missing: first.
        QList<BarWidget> widgets = barWidgetsFromEntries({QStringLiteral("w1:org.kde.plasma.digitalclock")});
        QCOMPARE(widgets.size(), 2);
        QVERIFY(widgets.first().dock());
        // Twice: once, where it first was.
        widgets = barWidgetsFromEntries({QStringLiteral("w1:org.kde.plasma.digitalclock"), QStringLiteral("dock"),
                                         QStringLiteral("dock")});
        QCOMPARE(widgets.size(), 2);
        QVERIFY(widgets.last().dock());
        // Every bar holds it, an Empty one too, whose dock shows its own items.
        widgets = barWidgetsFromEntries({});
        QCOMPARE(widgets.size(), 1);
        QVERIFY(widgets.first().dock());
    }

    void badEntriesAndRepeatedKeysAreLeftOut()
    {
        const QList<BarWidget> widgets = barWidgetsFromEntries({
            QStringLiteral("no colon"),
            QStringLiteral(":org.kde.plasma.digitalclock"),
            QStringLiteral("w 1:org.kde.plasma.digitalclock"),
            QStringLiteral("w1:org.kde plasma"),
            QStringLiteral("w2:org.archdock.dock"),
            QStringLiteral("w3:org.archdock.bar"),
            QStringLiteral("dock:org.kde.plasma.digitalclock"),
            QStringLiteral("w4:org.kde.plasma.digitalclock"),
            QStringLiteral("w4:org.kde.plasma.kickoff"),
        });
        // The dock, first as it was missing, and the one good widget.
        QCOMPARE(widgets.size(), 2);
        QVERIFY(widgets.first().dock());
        QCOMPARE(widgets.last(), (BarWidget{QStringLiteral("w4"), QStringLiteral("org.kde.plasma.digitalclock")}));
        QVERIFY(!validWidgetKey(QString(65, QLatin1Char('a'))));
        QVERIFY(validWidgetKey(QString(64, QLatin1Char('a'))));
    }

    void newKeysAreValidAndNeverTaken()
    {
        QList<BarWidget> widgets{{BarWidget::dockKey(), {}}};
        QSet<QString> keys;
        for (int count = 0; count < 200; ++count)
        {
            const QString key = newWidgetKey(widgets);
            QVERIFY(validWidgetKey(key));
            QVERIFY(!keys.contains(key));
            keys.insert(key);
            widgets.append({key, QStringLiteral("org.kde.plasma.digitalclock")});
        }
    }

    void aMovedWidgetStandsWhereItWasPut()
    {
        const QStringList order{QStringLiteral("1"), QStringLiteral("2"), QStringLiteral("3")};
        QCOMPARE(movedInOrder(order, QStringLiteral("1"), 1),
                 (QStringList{QStringLiteral("2"), QStringLiteral("1"), QStringLiteral("3")}));
        QCOMPARE(movedInOrder(order, QStringLiteral("3"), 0),
                 (QStringList{QStringLiteral("3"), QStringLiteral("1"), QStringLiteral("2")}));
        QCOMPARE(movedInOrder(order, QStringLiteral("1"), 99),
                 (QStringList{QStringLiteral("2"), QStringLiteral("3"), QStringLiteral("1")}));
        QCOMPARE(movedInOrder(order, QStringLiteral("4"), 0), order);
    }

    // Two buttons that change places on a bar are two moves: its record shows
    // them one by one or both at once.
    void aBarKnowsItsOwnMoves()
    {
        const auto list = [](const char *names) { return QString::fromLatin1(names).split(QLatin1Char(' ')); };
        const QList<BarMove> moves{{QStringLiteral("1"), 4}, {QStringLiteral("4"), 0}};
        const QStringList kept = list("1 d 2 3 4");
        QCOMPARE(movesDone(kept, kept, moves), 0);
        QCOMPARE(movesDone(kept, list("d 2 3 4 1"), moves), 1);
        QCOMPARE(movesDone(kept, list("4 d 2 3 1"), moves), 2);
        QCOMPARE(movesDone(kept, list("1 d 3 2 4"), moves), 0);
        QCOMPARE(movesDone(list("d 2 3 4 1"), list("4 d 2 3 1"), moves.mid(1)), 1);
        // One that changed nothing, or was refused, does not hold up the next.
        QCOMPARE(movesDone(kept, kept, {{QStringLiteral("1"), 0}, moves.at(1)}), 1);
        QCOMPARE(movesDone(kept, list("4 1 d 2 3"), moves), 2);
        QCOMPARE(movesDone(kept, kept, {}), 0);
    }

    // A bar arranged by dragging: the dock (applet 2) in two groups with
    // widget 3 between them, widget 1 before and widget 4 after.
    void anArrangedBarFollowsANewOrder_data()
    {
        QTest::addColumn<QStringList>("order");
        QTest::addColumn<QStringList>("places");
        QTest::addColumn<QStringList>("gaps");
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        // As arranged: the same order changes nothing.
        QTest::newRow("same") << list("1 2 3 4") << list("1 group:a 3 group:b 4")
                              << list("1:10 group:b:20 3:30 4:40");
        // Two widgets changed places, and let go of their room.
        QTest::newRow("widgets") << list("1 2 4 3") << list("1 group:a group:b 4 3") << list("1:10 group:b:20");
        // A widget past the dock: the dock's groups keep their room.
        QTest::newRow("past the dock") << list("2 1 3 4") << list("group:a group:b 1 3 4")
                                       << list("group:b:20 3:30 4:40");
        // The dock itself, further than one place.
        QTest::newRow("the dock") << list("1 3 4 2") << list("1 3 4 group:a group:b") << list("1:10 3:30 4:40");
        // Another order altogether.
        QTest::newRow("all") << list("4 3 2 1") << list("4 3 group:a group:b 1") << QStringList{};
        // A widget added or removed moves nothing.
        QTest::newRow("added") << list("5 1 2 3 4") << list("1 group:a 3 group:b 4")
                               << list("1:10 group:b:20 3:30 4:40");
        QTest::newRow("removed") << list("1 2 4") << list("1 group:a 3 group:b 4")
                                 << list("1:10 group:b:20 3:30 4:40");
        // Another profile's bar, with other widgets in another order.
        QTest::newRow("changed and moved") << list("2 5 1 4") << list("group:a group:b 5 1 4")
                                           << list("group:b:20 3:30 4:40");
    }

    void anArrangedBarFollowsANewOrder()
    {
        QFETCH(QStringList, order);
        QFETCH(QStringList, places);
        QFETCH(QStringList, gaps);
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const BarArrangement kept{list("1 2 3 4"), list("1 group:a 3 group:b 4"), list("1:10 group:b:20 3:30 4:40")};
        const BarArrangement now = reorderedArrangement(kept, order, QStringLiteral("2"));
        QCOMPARE(now.order, order);
        QCOMPARE(now.places, places);
        QCOMPARE(now.gaps, gaps);
        const BarArrangement grouped{kept.order, kept.places, kept.gaps, list("a b")};
        QCOMPARE(reorderedArrangement(grouped, order, QStringLiteral("2")).groups, list("a b"));
        // A bar nothing was dragged on follows its record's order by itself.
        const BarArrangement plain{kept.order, {}, {}};
        QCOMPARE(reorderedArrangement(plain, order, QStringLiteral("2")).places, QStringList{});
    }

    // Panel Studio moves a segment of a bar arranged by dragging: the dock
    // (applet 2) in the groups a, b and c, widget 3 between the first two.
    void anArrangedBarFollowsItsSegments_data()
    {
        QTest::addColumn<QStringList>("groups");
        QTest::addColumn<QStringList>("places");
        QTest::addColumn<QStringList>("gaps");
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const QStringList arranged = list("group:a 3 group:b group:c 1");
        const QStringList room = list("group:a:10 3:20 group:b:30 group:c:40");
        QTest::newRow("same") << list("a b c") << arranged << room;
        QTest::newRow("one up") << list("b a c") << list("group:b 3 group:a group:c 1") << list("3:20 group:c:40");
        QTest::newRow("to the end") << list("b c a") << list("group:b 3 group:c group:a 1")
                                    << list("3:20 group:b:30 group:c:40");
        QTest::newRow("all") << list("c b a") << list("group:c 3 group:b group:a 1") << list("3:20");
        // One added or removed moves nothing, and is not in the way of a move.
        QTest::newRow("added") << list("d a b c") << arranged << room;
        QTest::newRow("removed") << list("a c") << arranged << room;
        QTest::newRow("added and moved") << list("b d a c") << list("group:b 3 group:a group:c 1")
                                         << list("3:20 group:c:40");
        // A record that lists no groups says nothing of their order.
        QTest::newRow("none") << QStringList{} << arranged << room;
    }

    void anArrangedBarFollowsItsSegments()
    {
        QFETCH(QStringList, groups);
        QFETCH(QStringList, places);
        QFETCH(QStringList, gaps);
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const QString dock = QStringLiteral("2");
        const BarArrangement kept{list("1 2 3"), list("group:a 3 group:b group:c 1"),
                                  list("group:a:10 3:20 group:b:30 group:c:40"), list("a b c")};
        const BarArrangement now = reorderedGroups(kept, groups, dock);
        QCOMPARE(now.order, kept.order);
        QCOMPARE(now.places, places);
        QCOMPARE(now.gaps, gaps);
        QCOMPARE(now.groups, groups.isEmpty() ? kept.groups : groups);

        // Nothing dragged: the bar follows its segments by itself.
        const BarArrangement plain{kept.order, {}, {}, kept.groups};
        QCOMPARE(reorderedGroups(plain, groups, dock).places, QStringList{});
        // A bar whose segments' order was never noted keeps its arrangement.
        const BarArrangement unknown{kept.order, kept.places, kept.gaps};
        QCOMPARE(reorderedGroups(unknown, groups, dock).places, kept.places);
    }

    // A segment made after the bar was arranged has no place named there: it
    // stands last, and moves from there.
    void aSegmentAddedToAnArrangedBarMoves()
    {
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const BarArrangement kept{list("1 2 3"), list("3 group:a 1"), list("3:20 group:a:30"), list("a b")};
        const BarArrangement now = reorderedGroups(kept, list("b a"), QStringLiteral("2"));
        QCOMPARE(now.places, list("3 group:b 1 group:a"));
        QCOMPARE(now.gaps, list("3:20"));
    }

    // The one plain row of a bar is arranged as "main" whatever its segment is
    // called: with another segment beside it, or before it, its icons stay
    // where they were.
    void aPlainRowTakesItsSegmentsName()
    {
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const BarArrangement kept{list("1 2 3 4"), list("1 group:main 4 group:main~x%3Ay 3"),
                                  list("1:5 group:main:10 group:main~x%3Ay:20"), list("s")};
        BarArrangement now = reorderedGroups(kept, list("s n"), QStringLiteral("2"));
        QCOMPARE(now.places, list("1 group:s 4 group:s~x%3Ay 3"));
        QCOMPARE(now.gaps, list("1:5 group:s:10 group:s~x%3Ay:20"));
        // The new one moved in front of it.
        now = reorderedGroups(now, list("n s"), QStringLiteral("2"));
        QCOMPARE(now.places.first(), QStringLiteral("1"));
        QVERIFY(now.places.indexOf(QStringLiteral("group:n")) < now.places.indexOf(QStringLiteral("group:s")));
        QVERIFY(!now.places.contains(QStringLiteral("group:main")));
        // Made and put in front of it at once.
        QCOMPARE(reorderedGroups(kept, list("n s"), QStringLiteral("2")).places, list("1 group:s 4 group:s~x%3Ay 3"));
        // What a segment that is gone left behind is not taken for it.
        const BarArrangement left{list("1 2 5"), list("1 group:a 5 group:main"), {}, list("b")};
        QCOMPARE(reorderedGroups(left, list("b c"), QStringLiteral("2")).places, list("1 group:a 5 group:b"));
        // The segment called main back beside it, which went by that name meanwhile.
        QCOMPARE(reorderedGroups(left, list("main b"), QStringLiteral("2")).places.last(), QStringLiteral("group:b"));
        // One that came after the bar was arranged stands after the rest, and
        // stays there when the first one goes, and when that comes back.
        const BarArrangement late{list("2 3"), list("group:main 3"), list("group:main:9"), list("main b")};
        now = reorderedGroups(late, list("b"), QStringLiteral("2"));
        QCOMPARE(now.places, list("group:main 3 group:b"));
        now = reorderedGroups(now, list("main b"), QStringLiteral("2"));
        QCOMPARE(now.places, list("group:main 3 group:b"));
        QCOMPARE(now.gaps, late.gaps);
        // One called so itself is left alone.
        const BarArrangement own{list("1 2 3"), list("1 group:main 3"), {}, list("main")};
        QCOMPARE(reorderedGroups(own, list("main n"), QStringLiteral("2")).places, own.places);
    }

    // A group with a widget between its icons is in parts, which stay where they
    // are until that group moves: then it is one again.
    void aPartedGroupThatMovesIsOneAgain()
    {
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const BarArrangement kept{list("1 2 3"), list("group:a 3 group:a~x%3Ay group:b 1"),
                                  list("group:a~x%3Ay:20 1:10"), list("a b")};
        QCOMPARE(reorderedGroups(kept, list("a b c"), QStringLiteral("2")).places, kept.places);
        const BarArrangement now = reorderedGroups(kept, list("b a"), QStringLiteral("2"));
        QCOMPARE(now.places, list("group:b 3 group:a 1"));
        QCOMPARE(now.gaps, list("1:10"));
        // The dock moved in Studio's list takes all its parts along.
        QCOMPARE(reorderedArrangement(kept, list("2 1 3"), QStringLiteral("2")).places,
                 list("group:a group:a~x%3Ay group:b 1 3"));
    }

    // A bar taken away and brought back: its widgets have new applet ids.
    void anArrangementOutlivesItsWidgetsIds()
    {
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const BarArrangement kept{list("1 2 3"), list("3 group:a 1 group:b"), list("3:30 group:b:20 1:10"),
                                  list("b a")};
        const BarArrangement away = renamedArrangement(kept, {{QStringLiteral("1"), QStringLiteral("w1")},
                                                             {QStringLiteral("2"), BarWidget::dockKey()},
                                                             {QStringLiteral("3"), QStringLiteral("w3")}});
        QCOMPARE(away.order, list("w1 dock w3"));
        QCOMPARE(away.places, list("w3 group:a w1 group:b"));
        QCOMPARE(away.gaps, list("w3:30 group:b:20 w1:10"));
        QCOMPARE(away.groups, list("b a"));
        const BarArrangement back = renamedArrangement(away, {{QStringLiteral("w1"), QStringLiteral("11")},
                                                              {BarWidget::dockKey(), QStringLiteral("12")}});
        QCOMPARE(back.order, list("11 12"));
        QCOMPARE(back.places, list("group:a 11 group:b"));
        QCOMPARE(back.gaps, list("group:b:20 11:10"));
    }

    void widgetsMadeOnABarTakeTheirOwnPlaces()
    {
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const BarArrangement kept{list("1 2 3"), list("3 group:a 1 2"), list("3:30 1:10"), {}};
        const auto id = [](int number) { return QString::number(number); };
        // Brought back under another id: the place and the room it had.
        BarArrangement now = arrangementWithReturned(kept, list("1 2 7"), {{id(3), id(7)}}, {});
        QCOMPARE(now.order, list("1 2 7"));
        QCOMPARE(now.places, list("7 group:a 1 2"));
        QCOMPARE(now.gaps, list("7:30 1:10"));
        // Its old id is another widget's by now, which stays where it is.
        now = arrangementWithReturned(kept, list("1 2 3 7"), {{id(3), id(7)}}, {});
        QCOMPARE(now.places, kept.places);
        // A new widget with the id of one long gone is new to the bar.
        now = arrangementWithReturned(kept, list("1 2 3"), {}, {id(3)});
        QCOMPARE(now.order, list("1 2"));
        QCOMPARE(now.places, list("group:a 1 2"));
        QCOMPARE(now.gaps, list("1:10"));
        // Unless the one that had it comes back beside it.
        now = arrangementWithReturned(kept, list("1 2 3 7"), {{id(3), id(7)}}, {id(3)});
        QCOMPARE(now.places, list("7 group:a 1 2"));
        // Two brought back, each with the id the other had: each in its own
        // place, with its own room.
        const BarArrangement away{list("4 2 3"), list("4 group:a 3"), list("4:30 3:10"), {}};
        now = arrangementWithReturned(away, list("3 2 4"), {{id(4), id(3)}, {id(3), id(4)}}, {});
        QCOMPARE(now.order, list("3 2 4"));
        QCOMPARE(now.places, list("3 group:a 4"));
        QCOMPARE(now.gaps, list("3:30 4:10"));
        // One of them brought back with the id of the one still away.
        now = arrangementWithReturned(away, list("3 2"), {{id(4), id(3)}}, {});
        QCOMPARE(now.order, list("3 2"));
        QCOMPARE(now.places, list("3 group:a"));
        QCOMPARE(now.gaps, list("3:30"));
    }

    // A drag Arch Dock refused is undone on the bar, but not over anything
    // arranged there since.
    void aRefusedMoveGivesTheBarItsPlacesBack()
    {
        const auto list = [](const char *text) { return QString::fromLatin1(text).split(QLatin1Char(' ')); };
        const BarArrangement before{list("1 2 3"), list("3 group:a 1"), list("3:30"), list("a")};
        const BarArrangement dragged{list("1 2 3"), list("group:a 1 3"), list("1:12"), list("a")};
        QCOMPARE(arrangementWithoutMove(dragged, before, dragged), before);
        // A bar never arranged before follows its record again.
        const BarArrangement plain{list("1 2 3"), {}, {}, list("a")};
        QCOMPARE(arrangementWithoutMove(dragged, plain, dragged), plain);
        // What the record changed meanwhile stays.
        const BarArrangement grown{list("1 2 3 4"), dragged.places, dragged.gaps, list("a b")};
        QCOMPARE(arrangementWithoutMove(grown, before, dragged),
                 (BarArrangement{grown.order, before.places, before.gaps, grown.groups}));
        const BarArrangement moved{list("1 2 3"), list("1 group:a 3"), list("1:12"), list("a")};
        QCOMPARE(arrangementWithoutMove(moved, before, dragged), moved);
        const BarArrangement shifted{list("1 2 3"), dragged.places, list("1:40"), list("a")};
        QCOMPARE(arrangementWithoutMove(shifted, before, dragged), shifted);
    }
};

QTEST_GUILESS_MAIN(BarWidgetsTest)
#include "BarWidgetsTest.moc"
