// SPDX-License-Identifier: GPL-3.0-or-later
#include "bars/BarLayout.h"

#include <QtTest>

using ArchDock::Bars::BarPlacement;
using ArchDock::Bars::BarRequest;
using ArchDock::Bars::grownThickness;
using ArchDock::Bars::longestOnEdge;
using ArchDock::Bars::placeOnEdge;
using ArchDock::Bars::takenAtCorners;
using ArchDock::Bars::TakenEnds;

class BarLayoutTest : public QObject
{
    Q_OBJECT

private:
    static BarPlacement find(const QList<BarPlacement> &placed, const QString &id)
    {
        for (const BarPlacement &placement : placed)
            if (placement.id == id)
                return placement;
        return {};
    }

    static BarRequest bar(const char *id, const char *alignment, int order, int length, int offset = 0)
    {
        return {QString::fromLatin1(id), QString::fromLatin1(alignment), order, length, offset};
    }

private slots:
    void aMiddleBarIsCentred()
    {
        const auto placed = placeOnEdge({bar("dock", "center", 0, 600)}, 1920);
        QCOMPARE(find(placed, QStringLiteral("dock")), (BarPlacement{QStringLiteral("dock"), 660, 600}));
    }

    void barsStandSideBySideFromTheirEnds()
    {
        // Two at the start, in their order whatever the list's, and one at
        // the end: side by side, a gap apart.
        const auto placed = placeOnEdge({bar("b", "start", 1, 300), bar("a", "start", 0, 200),
                                         bar("z", "end", 0, 400)}, 1920);
        QCOMPARE(find(placed, QStringLiteral("a")), (BarPlacement{QStringLiteral("a"), 0, 200}));
        QCOMPARE(find(placed, QStringLiteral("b")), (BarPlacement{QStringLiteral("b"), 208, 300}));
        QCOMPARE(find(placed, QStringLiteral("z")), (BarPlacement{QStringLiteral("z"), 1520, 400}));
        // In from the ends when asked.
        const auto inset = placeOnEdge({bar("a", "start", 0, 200), bar("z", "end", 0, 400)}, 1920, 8, {12, 12});
        QCOMPARE(find(inset, QStringLiteral("a")).start, 12);
        QCOMPARE(find(inset, QStringLiteral("z")).start, 1508);
    }

    void theMiddleGroupMovesAsideOfTheOthers()
    {
        // Centred, the two middle bars would lie over the long start bar:
        // they stand right of it instead.
        const auto placed = placeOnEdge({bar("long", "start", 0, 900), bar("m1", "center", 0, 300),
                                         bar("m2", "center", 1, 300)}, 1920);
        QCOMPARE(find(placed, QStringLiteral("m1")), (BarPlacement{QStringLiteral("m1"), 908, 300}));
        QCOMPARE(find(placed, QStringLiteral("m2")), (BarPlacement{QStringLiteral("m2"), 1216, 300}));
    }

    // One that fills its edge gives way to the others there, wherever it is
    // listed, and has the whole of it alone, whatever its offset.
    void aFillingBarTakesWhatTheOthersLeave()
    {
        const auto filling = [](const char *alignment, int order, int offset = 0)
        {
            BarRequest request = bar("full", alignment, order, 1920, offset);
            request.fills = true;
            return request;
        };
        const auto full = QStringLiteral("full");
        for (const char *alignment : {"start", "center", "end"})
        {
            QCOMPARE(find(placeOnEdge({filling(alignment, 0, 40)}, 1920), full), (BarPlacement{full, 0, 1920}));
            QCOMPARE(find(placeOnEdge({filling(alignment, 0)}, 1080, 8, {40, 60}), full), (BarPlacement{full, 40, 980}));
            for (const char *other : {"start", "center", "end"})
                for (const int order : {0, 2})
                {
                    const auto placed = placeOnEdge({filling(alignment, 1), bar("dock", other, order, 300)}, 1920);
                    const BarPlacement dock = find(placed, QStringLiteral("dock")), rest = find(placed, full);
                    QCOMPARE(dock.length, 300);
                    QCOMPARE(rest.length, 1612);
                    QCOMPARE(std::min(dock.start, rest.start), 0);
                    QCOMPARE(std::max(dock.start, rest.start), dock.start > rest.start ? 1620 : 308);
                }
        }
        // Two of them share it, and one beside it may grow into its room.
        const QList<BarRequest> two{filling("center", 0), bar("dock", "center", 1, 300)};
        QCOMPARE(longestOnEdge(two, QStringLiteral("dock"), 900, 1920), 900);
        QCOMPARE(longestOnEdge(two, full, 1920, 1920), 1612);
        auto second = filling("center", 1);
        second.id = QStringLiteral("second");
        const auto halves = placeOnEdge({filling("center", 0), second}, 1920);
        QCOMPARE(find(halves, full), (BarPlacement{full, 0, 956}));
        QCOMPARE(find(halves, second.id), (BarPlacement{second.id, 964, 956}));
    }

    void offsetsMoveBarsAsPlasmaMovesPanels()
    {
        const auto placed = placeOnEdge({bar("s", "start", 0, 200, 30), bar("m", "center", 0, 400, 100),
                                         bar("e", "end", 0, 300, 20)}, 1920);
        QCOMPARE(find(placed, QStringLiteral("s")).start, 30);
        QCOMPARE(find(placed, QStringLiteral("m")).start, 860);
        QCOMPARE(find(placed, QStringLiteral("e")).start, 1600);
    }

    // An offset set on a larger screen gives way before any bar on the edge is
    // shorter for it.
    void anOffsetTooLargeForTheEdgeGivesWay()
    {
        const auto at = [](const QList<BarRequest> &bars, const char *id, const TakenEnds &taken = {}) {
            const BarPlacement placed = find(placeOnEdge(bars, 1920, 8, taken), QString::fromLatin1(id));
            return std::pair{placed.start, placed.length};
        };
        for (const int offset : {1700, 1920, 4096})
        {
            QCOMPARE(at({bar("s", "start", 0, 900, offset)}, "s"), (std::pair{1020, 900}));
            QCOMPARE(at({bar("e", "end", 0, 900, offset)}, "e"), (std::pair{0, 900}));
            QCOMPARE(at({bar("s", "start", 0, 900, offset)}, "s", {40, 60}), (std::pair{960, 900}));
            QCOMPARE(at({bar("e", "end", 0, 900, offset)}, "e", {40, 60}), (std::pair{40, 900}));
            // Those beside it keep their lengths too.
            const QList<BarRequest> three{bar("s", "start", 0, 300, offset), bar("m", "center", 0, 500), bar("e", "end", 0, 200)};
            QCOMPARE(at(three, "s"), (std::pair{904, 300}));
            QCOMPARE(at(three, "m"), (std::pair{1212, 500}));
            QCOMPARE(at(three, "e"), (std::pair{1720, 200}));
            const QList<BarRequest> two{bar("m1", "center", 0, 300), bar("m2", "center", 1, 300, offset)};
            QCOMPARE(at(two, "m1"), (std::pair{0, 300}));
            QCOMPARE(at(two, "m2"), (std::pair{1620, 300}));
            // One that fills the edge is left some room.
            BarRequest full = bar("full", "end", 0, 1920);
            full.fills = true;
            for (const char *alignment : {"start", "center"})
            {
                QCOMPARE(at({bar("dock", alignment, 0, 300, offset), full}, "full").second, 200);
                QCOMPARE(at({bar("dock", alignment, 0, 300, offset), full}, "dock").second, 300);
            }
        }
        // One that may grow does so into what its offset takes, as one in the
        // middle does.
        QCOMPARE(longestOnEdge({bar("s", "start", 0, 300, 500)}, QStringLiteral("s"), 1920, 1920), 1920);
    }

    void nothingGoesPastTheEdgeOrOverAnother()
    {
        // Too much for the edge: the last one is shortened to the room left.
        const auto placed = placeOnEdge({bar("a", "start", 0, 800), bar("b", "start", 1, 800)}, 1200);
        QCOMPARE(find(placed, QStringLiteral("a")), (BarPlacement{QStringLiteral("a"), 0, 800}));
        QCOMPARE(find(placed, QStringLiteral("b")), (BarPlacement{QStringLiteral("b"), 808, 392}));
        // An end bar never runs into the start group, nor a middle one
        // into either.
        const auto crowded = placeOnEdge({bar("s", "start", 0, 700), bar("e", "end", 0, 300),
                                          bar("m", "center", 0, 500)}, 1200);
        const BarPlacement s = find(crowded, QStringLiteral("s"));
        const BarPlacement e = find(crowded, QStringLiteral("e"));
        const BarPlacement m = find(crowded, QStringLiteral("m"));
        QCOMPARE(e, (BarPlacement{QStringLiteral("e"), 900, 300}));
        QVERIFY(m.start >= s.start + s.length + 8);
        QVERIFY(m.start + m.length + 8 <= e.start);
        QCOMPARE(m.length, 184);
        for (const BarPlacement &placement : crowded)
            QVERIFY(placement.start >= 0 && placement.start + placement.length <= 1200);
    }

    // How long one may be beside the others, whatever its length is now: free
    // room on it gives way to that before anything on it is past its end.
    void aBarIsToldTheRoomTheOthersLeave()
    {
        const QList<BarRequest> two{bar("s", "start", 0, 1000), bar("e", "end", 0, 300)};
        QCOMPARE(longestOnEdge(two, QStringLiteral("e"), 1000, 1920), 912);
        QCOMPARE(longestOnEdge(two, QStringLiteral("e"), 500, 1920), 500);
        QCOMPARE(longestOnEdge(two, QStringLiteral("s"), 1200, 1920), 1200);
        QCOMPARE(longestOnEdge({bar("s", "start", 0, 500), bar("m", "center", 0, 40)}, QStringLiteral("m"), 1600, 1920), 1412);
        QCOMPARE(longestOnEdge(two, QStringLiteral("e"), 1000, 1920, 8, {0, 60}), 852);
        QCOMPARE(longestOnEdge(two, QStringLiteral("gone"), 1000, 1920), 0);
    }

    void takenEndsMoveOnlyBarsThatReachThem()
    {
        const TakenEnds taken{40, 60};
        // One as long as the room left fills it, wherever it is aligned.
        for (const char *alignment : {"start", "center", "end"})
            QCOMPARE(find(placeOnEdge({bar("full", alignment, 0, 980)}, 1080, 8, taken), QStringLiteral("full")),
                     (BarPlacement{QStringLiteral("full"), 40, 980}));
        // Longer ones are held to the room, those at an end begin past what
        // is taken there.
        QCOMPARE(find(placeOnEdge({bar("long", "center", 0, 1080)}, 1080, 8, taken), QStringLiteral("long")),
                 (BarPlacement{QStringLiteral("long"), 40, 980}));
        const auto ends = placeOnEdge({bar("s", "start", 0, 200), bar("e", "end", 0, 300)}, 1080, 8, taken);
        QCOMPARE(find(ends, QStringLiteral("s")), (BarPlacement{QStringLiteral("s"), 40, 200}));
        QCOMPARE(find(ends, QStringLiteral("e")), (BarPlacement{QStringLiteral("e"), 720, 300}));
        // A short one in the middle, and those moved clear by their offsets,
        // stand where they would without them.
        const auto clear = placeOnEdge({bar("s", "start", 0, 200, 50), bar("m", "center", 0, 300),
                                        bar("e", "end", 0, 200, 70)}, 1080, 8, taken);
        QCOMPARE(find(clear, QStringLiteral("s")), (BarPlacement{QStringLiteral("s"), 50, 200}));
        QCOMPARE(find(clear, QStringLiteral("m")), (BarPlacement{QStringLiteral("m"), 390, 300}));
        QCOMPARE(find(clear, QStringLiteral("e")), (BarPlacement{QStringLiteral("e"), 810, 200}));
        // Nothing left: nothing is placed past it.
        QCOMPARE(find(placeOnEdge({bar("x", "center", 0, 300)}, 100, 8, taken), QStringLiteral("x")).length, 0);
    }

    void whatReachesACornerTakesItFromTheSideEdge()
    {
        // The second screen of two, and a bar 50 deep on its left edge.
        const QRect screen(1920, 0, 1280, 720);
        const QRect side(1920, 0, 50, 720);
        // A panel along the whole bottom, and a bar from the top left corner.
        QCOMPARE(takenAtCorners(screen, side, {QRect(1920, 676, 1280, 44), QRect(1920, 0, 500, 60)}),
                 (TakenEnds{60, 44}));
        // The deepest one counts, a floating one with the gap under it.
        QCOMPARE(takenAtCorners(screen, side, {QRect(1920, 676, 1280, 44), QRect(1928, 652, 1264, 60)}),
                 (TakenEnds{0, 68}));
        // Two along the same edge, one on top of the other, take the depth of
        // both; one well inside the screen takes nothing.
        QCOMPARE(takenAtCorners(screen, side, {QRect(1920, 676, 1280, 44), QRect(1920, 646, 1280, 30),
                                               QRect(1920, 340, 1280, 44)}), (TakenEnds{0, 74}));
        // Beside the bar, on the other screen, or a panel tall at the side:
        // nothing.
        QCOMPARE(takenAtCorners(screen, side, {QRect(1970, 676, 800, 44), QRect(0, 676, 1920, 44),
                                               QRect(1920, 0, 400, 720)}), TakenEnds{});
        // The right edge's corners are its own.
        QCOMPARE(takenAtCorners(screen, QRect(3140, 0, 60, 720), {QRect(1920, 0, 500, 60), QRect(2700, 644, 500, 76)}),
                 (TakenEnds{0, 76}));
    }

    // What stands on a bar makes it deeper than it was set, but not without
    // end, and never thinner.
    void aBarGrowsForWhatStandsOnIt()
    {
        QCOMPARE(grownThickness(70, 0, false), 70);
        QCOMPARE(grownThickness(70, 52, false), 70);
        QCOMPARE(grownThickness(70, 113, false), 113);
        QCOMPARE(grownThickness(70, 400, false), 120);
        QCOMPARE(grownThickness(100, 400, false), 170);
        QCOMPARE(grownThickness(70, 400, true), 135);
        QCOMPARE(grownThickness(200, 180, true), 200);
        // A look made wider has that much more room.
        QCOMPARE(grownThickness(70, 400, false, 1.5), 180);
        QCOMPARE(grownThickness(70, 150, false, 1.5), 150);
        QCOMPARE(grownThickness(70, 400, false, 0), 120);
    }

    void anUnknownAlignmentIsTheMiddle()
    {
        const auto placed = placeOnEdge({bar("x", "sideways", 0, 100)}, 1000);
        QCOMPARE(find(placed, QStringLiteral("x")).start, 450);
    }
};

QTEST_GUILESS_MAIN(BarLayoutTest)
#include "BarLayoutTest.moc"
