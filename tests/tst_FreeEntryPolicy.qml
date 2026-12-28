import QtQuick
import QtTest
import "../plasma-dock-widget/contents/ui/FreeEntryPolicy.js" as FreeEntryPolicy

TestCase {
    name: "FreeEntryPolicy"

    function test_encodedUrl_data() {
        return [
            {
                tag: "encoded local path",
                appId: "free-url:file:///tmp/A%20B%23C%3F.txt",
                expected: "file:///tmp/A%20B%23C%3F.txt"
            },
            {
                tag: "folder",
                appId: "free-url:file:///tmp/Folder/",
                expected: "file:///tmp/Folder/"
            },
            {
                tag: "regular application",
                appId: "org.kde.dolphin",
                expected: ""
            },
            {
                tag: "empty payload",
                appId: "free-url:",
                expected: ""
            },
            {
                tag: "non-local URL",
                appId: "free-url:https://kde.org/",
                expected: ""
            }
        ];
    }

    function test_encodedUrl(data) {
        compare(FreeEntryPolicy.encodedUrl(data.appId), data.expected);
    }

    // A click opens the address the backend names for an entry, its own where
    // it names none.
    function test_openedUrl() {
        const id = "free-url:file:///usr/share/applications/a.desktop";
        const copy = "file:///tmp/share/applications/a.desktop";
        compare(FreeEntryPolicy.openedUrl([{ appId: id, openedUrl: copy }], id), copy);
        compare(FreeEntryPolicy.openedUrl([{ appId: id }], id), "file:///usr/share/applications/a.desktop");
        compare(FreeEntryPolicy.openedUrl([], id), "file:///usr/share/applications/a.desktop");
        compare(FreeEntryPolicy.openedUrl([{ appId: "org.example.a" }], "org.example.a"), "");
    }

    function test_interactionDoesNotDependOnServiceWatcher() {
        verify(FreeEntryPolicy.interactionEnabled(false));
        verify(!FreeEntryPolicy.interactionEnabled(true));
    }

    function test_freeEntriesSurviveTransientServiceFailure() {
        verify(FreeEntryPolicy.keepEntriesOnServiceFailure(true));
        verify(!FreeEntryPolicy.keepEntriesOnServiceFailure(false));
    }

    // Only free panels that show running applications
    // follow the task model; a launcher stays isolated from task churn.
    function test_onlyTaskBearingContentFollowsTheTaskModel() {
        verify(FreeEntryPolicy.followsTaskModel("tasks"));
        verify(FreeEntryPolicy.followsTaskModel(" Hybrid "));
        verify(!FreeEntryPolicy.followsTaskModel("launcher"));
        verify(!FreeEntryPolicy.followsTaskModel("empty"));
        verify(!FreeEntryPolicy.followsTaskModel(undefined));
    }

    readonly property var mixedEntries: [
        { appId: "free-url:file:///tmp/a.desktop",
          panelEntryId: "free-url:file:///tmp/a.desktop",
          runningAppId: "org.example.a" },
        { appId: "free-url:file:///tmp/Folder/",
          panelEntryId: "free-url:file:///tmp/Folder/" },
        { appId: "org.example.running", panelEntryId: "" }
    ]

    // An owned entry reorders and unpins by its panel id; a running-only entry
    // has none, so the applet must not send it to the panel operations.
    function test_panelEntryIdIsOnlyKnownForOwnedEntries() {
        compare(FreeEntryPolicy.panelEntryId(mixedEntries, "free-url:file:///tmp/Folder/"),
                "free-url:file:///tmp/Folder/");
        compare(FreeEntryPolicy.panelEntryId(mixedEntries, "org.example.running"), "");
        compare(FreeEntryPolicy.panelEntryId(mixedEntries, "unknown"), "");
        compare(FreeEntryPolicy.panelEntryId(null, "unknown"), "");
    }

    // Window actions on a pinned desktop entry with a running instance target
    // that instance; every other entry keeps its own id.
    function test_actionAppIdPrefersTheRunningInstance() {
        compare(FreeEntryPolicy.actionAppId(mixedEntries, "free-url:file:///tmp/a.desktop"),
                "org.example.a");
        compare(FreeEntryPolicy.actionAppId(mixedEntries, "free-url:file:///tmp/Folder/"),
                "free-url:file:///tmp/Folder/");
        compare(FreeEntryPolicy.actionAppId(mixedEntries, "org.example.running"),
                "org.example.running");
        compare(FreeEntryPolicy.actionAppId([], "x"), "x");
    }

    // Icons A, B, C and so on in a row 100 apart, along `way` from (0, 0).
    function rowAlong(count, way) {
        const row = [];
        for (let index = 0; index < count; ++index)
            row.push({ id: "ABCDEFGH"[index], x: 100 * index * way.x, y: 100 * index * way.y,
                       shown: true, seated: false, movable: true, segment: "" });
        return row;
    }
    // Icons round a ring, the first at the top, one after another clockwise.
    function ringOf(count, turn) {
        return rowAlong(count, { x: 0, y: 0 }).map(function(entry, index) {
            return Object.assign(entry, ringPoint(index, count, turn));
        });
    }
    function ringPoint(place, count, turn) {
        const angle = 2 * Math.PI * place / count - Math.PI / 2 + turn;
        return { x: 100 * Math.cos(angle), y: 100 * Math.sin(angle) };
    }

    // An icon dragged past a widget that stands between a bar's icons joins
    // those it was let go beside.
    function test_iconPassesWhatStandsBetweenABarsIcons_data() {
        return [
            { tag: "past it, its place among them kept", moved: "c", target: "d", before: null, heads: { "main~d": "c" } },
            { tag: "back past it", moved: "d", target: "c", before: null, heads: { "main~d": "e" } },
            { tag: "farther on", moved: "a", target: "e", before: "e", heads: ({}) },
            { tag: "to the front of those behind", moved: "a", target: "d", before: "d", heads: { "main~d": "a" } },
            { tag: "to the end of those before", moved: "a", target: "c", before: "d", heads: ({}) },
            { tag: "the first behind it to the last place", moved: "d", target: "f", before: "", heads: { "main~d": "e" } },
            { tag: "the only one of its part", moved: "g", target: "a", before: "a", heads: { "main~g": "" } },
            { tag: "beside another segment, to the end of its own", moved: "d", target: "x", before: "", heads: { "main~d": "e" } },
            { tag: "beside the segment before, to the front of its own", moved: "y", target: "g", before: "x", heads: { "other~y": "z" } },
            { tag: "nowhere new beside another segment", moved: "a", target: "x", before: null, heads: ({}) },
            { tag: "out of the seat to the front of those behind", moved: "s", target: "d", before: "d", heads: { "main~d": "s" } },
            { tag: "out of the seat to the last place", moved: "s", target: "f", before: "", heads: ({}) },
            { tag: "out of the seat, let go nowhere new", moved: "s", target: "d", before: null, heads: ({}) }
        ];
    }
    function test_iconPassesWhatStandsBetweenABarsIcons(data) {
        const parts = [{ id: "main", icons: ["a", "b", "c"] }, { id: "main~d", icons: ["d", "e", "f"] }, { id: "main~g", icons: ["g"] },
                       { id: "other", icons: ["x"] }, { id: "other~y", icons: ["y", "z"] }];
        compare(JSON.stringify(FreeEntryPolicy.partHeads(parts, data.moved, data.target, data.before)), JSON.stringify(data.heads));
    }

    function test_iconLandsWhereItIsLetGo_data() {
        return [
            { tag: "left-to-right", way: { x: 1, y: 0 } },
            { tag: "right-to-left", way: { x: -1, y: 0 } },
            { tag: "side-edge", way: { x: 0, y: 1 } },
            { tag: "turned", way: { x: 0.6, y: -0.8 } }
        ];
    }
    function test_iconLandsWhereItIsLetGo(data) {
        const row = rowAlong(4, data.way);
        // `at` counts the places along the row, `off` how far beside it.
        function put(movedId, targetId, at, off) {
            return FreeEntryPolicy.placeBefore(row, movedId, targetId,
                { x: 100 * at * data.way.x - (off || 0) * data.way.y,
                  y: 100 * at * data.way.y + (off || 0) * data.way.x }, false);
        }
        compare(put("A", "B", 1.3), "C", "the half of a gap nearer the icon before it");
        compare(put("A", "C", 1.7), "C", "the half nearer the icon after it");
        compare(put("D", "A", 0.3), "B", "the last icon into the first gap");
        compare(put("D", "A", -0.4), "A", "before the first icon");
        compare(put("A", "D", 3.2), "", "past the last icon");
        compare(put("A", "D", 2.8), "D");
        compare(put("B", "D", 3.4, 60), "", "past the last icon and beside the row");
        compare(put("A", "B", 0.8), null, "its own place, from the next icon's near side");
        compare(put("C", "B", 1.3), null, "its own place, from the icon before it");
        compare(put("C", "D", 2.8), null);
        compare(put("D", "C", 2.3), null, "the last icon at the end already");
        compare(put("A", "unknown", 1), null);
    }

    // On a bar a part of the icons can have been taken past the others: those
    // beside it there are not its neighbours in their order.
    function test_iconLandsBesideAPartTakenPastTheOthers_data() {
        return [
            { tag: "alone", icons: ["C"], way: { x: 1, y: 0 }, before: "C", after: "" },
            { tag: "alone, on a side edge", icons: ["C"], way: { x: 0, y: 1 }, before: "C", after: "" },
            { tag: "alone, the icons running back", icons: ["C"], way: { x: -1, y: 0 }, before: "C", after: "" },
            { tag: "of two", icons: ["C", "D"], way: { x: 1, y: 0 }, before: "C", after: "D" }
        ];
    }
    function test_iconLandsBesideAPartTakenPastTheOthers(data) {
        // C, or C and D, then a widget, then A and B.
        const row = rowAlong(2 + data.icons.length, data.way);
        for (const entry of row) {
            const at = 100 * (data.icons.includes(entry.id) ? data.icons.indexOf(entry.id) : row.indexOf(entry) + 3);
            entry.x = at * data.way.x;
            entry.y = at * data.way.y;
        }
        const bar = { parts: [{ id: "main", icons: ["A", "B"] }, { id: "main~C", icons: data.icons }], way: data.way };
        function put(at) {
            return FreeEntryPolicy.placeBefore(row, "A", "C", { x: at * data.way.x, y: at * data.way.y }, false, bar);
        }
        compare(put(-30), data.before, "on its near side");
        compare(put(30), data.after, "on its far side");
    }

    // Round a ring the last and the first icon are neighbours.
    function test_iconLandsBetweenNeighboursOfARing_data() {
        return [
            { tag: "three", count: 3, turn: 0 },
            { tag: "six", count: 6, turn: 0 },
            { tag: "six-turned", count: 6, turn: 2 }
        ];
    }
    function test_iconLandsBetweenNeighboursOfARing(data) {
        const row = ringOf(data.count, data.turn);
        const last = data.count - 1;
        function put(moved, target, place) {
            return FreeEntryPolicy.placeBefore(row, row[moved].id, row[target].id,
                ringPoint(place, data.count, data.turn), true);
        }
        compare(put(0, 1, 1.3), "C");
        compare(put(0, last, last + 0.3), "", "past the last icon");
        compare(put(last, 0, 0.3), "B");
        compare(put(1, 0, -0.3), "A", "before the first icon");
        compare(put(0, 1, 0.7), null, "its own place");
        if (data.count > 3)
            compare(put(1, last, last - 0.3), row[last].id);
    }

    // Beside an icon at the end of a grid's row, the next in order stands at
    // the start of the row below.
    function test_iconLandsBesideTheEndOfAGridsRow() {
        const grid = rowAlong(8, { x: 1, y: 0 }).map(function(entry, index) {
            return Object.assign(entry, { x: 100 * (index % 4), y: 100 * Math.floor(index / 4) });
        });
        function put(movedId, targetId, x, y) {
            return FreeEntryPolicy.placeBefore(grid, movedId, targetId, { x: x, y: y }, false);
        }
        compare(put("A", "D", 340, -15), "E", "past the row's end");
        compare(put("A", "D", 270, 15), "D", "before its last icon");
        compare(put("A", "E", -40, 85), "E", "before the next row's first icon");
        compare(put("A", "E", 30, 85), "F", "past the next row's first icon");
    }

    // An open path that has travelled shows the last icons before the first.
    function test_iconLandsWhereItIsLetGoOnATravelledPath() {
        const row = rowAlong(8, { x: 1, y: 0 });
        const drawn = ["G", "H", "A", "B", "C"];
        for (const entry of row) {
            const place = drawn.indexOf(entry.id);
            entry.shown = place >= 0;
            entry.x = 100 * Math.max(0, place);
        }
        function put(movedId, targetId, x) {
            return FreeEntryPolicy.placeBefore(row, movedId, targetId, { x: x, y: 0 }, false);
        }
        compare(put("A", "C", 430), "D", "past the last one drawn");
        compare(put("A", "C", 370), "C");
        compare(put("A", "G", -30), "G", "before the first one drawn");
        compare(put("A", "G", 30), "H");
    }

    function test_iconMovesAmongThoseItMayStandBeside() {
        const way = { x: 1, y: 0 };
        function put(row, movedId, targetId, at) {
            return FreeEntryPolicy.placeBefore(row, movedId, targetId, { x: 100 * at, y: 0 }, false);
        }
        // Two segments, A B C and D E: an icon stays within its own.
        const groups = rowAlong(5, way);
        for (const entry of groups)
            entry.segment = entry.x < 300 ? "one" : "two";
        compare(put(groups, "A", "C", 2.3), "", "the end of its segment");
        compare(put(groups, "A", "D", 2.7), "", "the same gap from its other side");
        compare(put(groups, "E", "C", 2.3), "D", "the start of its segment");
        compare(put(groups, "A", "D", 3.3), null, "another segment");
        compare(put(groups, "C", "D", 2.7), null, "its own place");

        // An application that is only running, after the panel's own icons.
        const running = rowAlong(4, way);
        running[3].movable = false;
        compare(put(running, "A", "C", 2.3), "", "the last of the panel's own");
        compare(put(running, "A", "D", 2.8), "");
        compare(put(running, "D", "A", 0.3), null, "it has no place to change");

        // B sits in the decoration's seat, away from the row: C stands next
        // to A, and B's place in the order moves nothing.
        const seat = rowAlong(4, way);
        Object.assign(seat[1], { seated: true, x: 500, y: -300 });
        seat[2].x = 100;
        seat[3].x = 200;
        compare(put(seat, "D", "A", 0.3), "C");
        compare(put(seat, "A", "C", 0.8), null, "its own place");
        compare(put(seat, "A", "D", 2.3), "");
        compare(put(seat, "B", "A", 0.3), "C", "the seated icon itself into the row");

        // C has travelled off its path: the icon let go past B stands
        // before it still.
        const travelled = rowAlong(4, way);
        travelled[2].shown = travelled[3].shown = false;
        compare(put(travelled, "A", "B", 1.3), "C");
        compare(put(rowAlong(2, way), "A", "B", 1.2), "", "two icons");
        compare(put(rowAlong(2, way), "B", "A", -0.2), "A");
    }
}
