import QtQuick
import QtTest

// An Arch Dock bar's view (the bar shell's Bar.qml): the bar's containment
// fills the window, but for the room the window reaches past the bar's inner
// side for its dock's stands and holograms, where only what the dock shows
// takes the pointer, and the gap at the screen's edge a hiding bar's window
// covers, which takes the pointer with the bar. And the bar's widget window.
TestCase {
    id: testCase
    name: "BarView"
    width: 400
    height: 400
    when: windowShown

    Component {
        id: containmentComponent
        Item {
            property real wantedReach: 0
            property real wantedEdgeReach: 0
            property real wantedEndReach: 0
            property var shownPastRects: []
            property bool wantsEdgePointer: false
            property bool flipped: false
            readonly property bool pointerOnBar: parent !== null && parent.pointerOnBar === true
            property alias widgetPointed: widgetHover.hovered
            implicitWidth: 300
            implicitHeight: 60
            // One of its widgets, which feels the pointer itself.
            Item {
                x: 100
                width: 100
                height: parent.height
                HoverHandler { id: widgetHover }
            }
        }
    }

    // A window it is pointed at in (a TestCase itself is not shown).
    Component {
        id: windowComponent
        Window { width: 400; height: 400; visible: true }
    }

    function makeView(edge, reach, shown, gap) {
        const component = Qt.createComponent(Qt.resolvedUrl("../plasma-bar-shell/contents/views/Bar.qml"))
        verify(component.status === Component.Ready, component.errorString())
        const vertical = edge === "left" || edge === "right"
        const depth = 60 + reach + (gap || 0)
        const view = createTemporaryObject(component, testCase, {
            width: vertical ? depth : 300, height: vertical ? 300 : depth,
            vertical: vertical, edge: edge, barThickness: 60, edgeGap: gap || 0 })
        verify(view)
        view.containment = createTemporaryObject(containmentComponent, testCase,
            { wantedReach: reach, shownPastRects: shown || [] })
        return view
    }

    function inputShape(view) {
        for (let index = 0; index < view.data.length; ++index)
            if (view.data[index] && view.data[index].rects !== undefined)
                return view.data[index]
        return null
    }

    function compareRect(actual, x, y, width, height, what) {
        compare(Qt.rect(actual.x, actual.y, actual.width, actual.height), Qt.rect(x, y, width, height), what)
    }

    function test_theRoomLiesPastTheInnerSide_data() {
        return [
            { tag: "top", edge: "top", bar: [0, 0, 300, 60], shown: [10, 70, 20, 30], inWindow: [10, 70, 20, 30] },
            { tag: "bottom", edge: "bottom", bar: [0, 40, 300, 60], shown: [10, -30, 20, 30], inWindow: [10, 10, 20, 30] },
            { tag: "left", edge: "left", bar: [0, 0, 60, 300], shown: [70, 10, 30, 20], inWindow: [70, 10, 30, 20] },
            { tag: "right", edge: "right", bar: [40, 0, 60, 300], shown: [-30, 10, 30, 20], inWindow: [10, 10, 30, 20] }
        ]
    }

    function test_theRoomLiesPastTheInnerSide(data) {
        const s = data.shown
        const view = makeView(data.edge, 40, [Qt.rect(s[0], s[1], s[2], s[3])])
        const b = data.bar
        compareRect(view.containment, b[0], b[1], b[2], b[3], "the bar stays at its edge, as deep as it is")
        compare(view.wantedReach, 40, "the room the bar asks for is read from it")
        const shape = inputShape(view)
        verify(shape, "the view shapes the window's input")
        verify(shape.enabled, "with room past the bar, only parts of the window take the pointer")
        compare(shape.rects.length, 2)
        compareRect(shape.rects[0], b[0], b[1], b[2], b[3], "the bar takes the pointer")
        const w = data.inWindow
        compareRect(shape.rects[1], w[0], w[1], w[2], w[3], "and what the dock shows past it")
    }

    // A hiding bar off the screen's edge: its window also covers the gap
    // between the bar and the edge, where KWin shows it again; the bar keeps
    // its place off the edge, the gap is not room past it, and the gap takes
    // the pointer with the bar.
    function test_aHidingBarsWindowCoversItsEdgeGap_data() {
        return [
            { tag: "top", edge: "top", bar: [0, 8, 300, 60], band: [0, 0, 300, 68],
              shown: [10, 70, 20, 30], inWindow: [10, 78, 20, 30] },
            { tag: "bottom", edge: "bottom", bar: [0, 40, 300, 60], band: [0, 40, 300, 68],
              shown: [10, -30, 20, 30], inWindow: [10, 10, 20, 30] },
            { tag: "left", edge: "left", bar: [8, 0, 60, 300], band: [0, 0, 68, 300],
              shown: [70, 10, 30, 20], inWindow: [78, 10, 30, 20] },
            { tag: "right", edge: "right", bar: [40, 0, 60, 300], band: [40, 0, 68, 300],
              shown: [-30, 10, 30, 20], inWindow: [10, 10, 30, 20] }
        ]
    }

    function test_aHidingBarsWindowCoversItsEdgeGap(data) {
        const s = data.shown
        const view = makeView(data.edge, 40, [Qt.rect(s[0], s[1], s[2], s[3])], 8)
        const b = data.bar
        compareRect(view.containment, b[0], b[1], b[2], b[3], "the bar keeps its place off the edge")
        compare(view.reachPast, 40, "the gap is not room past the bar")
        const shape = inputShape(view)
        verify(shape.enabled)
        compare(shape.rects.length, 2)
        const band = data.band
        compareRect(shape.rects[0], band[0], band[1], band[2], band[3], "the bar and the gap take the pointer")
        const w = data.inWindow
        compareRect(shape.rects[1], w[0], w[1], w[2], w[3], "and what the dock shows past the bar")
    }

    // A bar always shown off the screen's edge, its glow shining into the
    // gap: its window covers that much of the gap, the bar keeps its place
    // off the edge, and the gap lets the pointer through to what lies under
    // it.
    function test_aGlowInTheEdgeGapLetsThePointerThrough_data() {
        return [
            { tag: "top", edge: "top", bar: [0, 8, 300, 60] },
            { tag: "bottom", edge: "bottom", bar: [0, 40, 300, 60] },
            { tag: "left", edge: "left", bar: [8, 0, 60, 300] },
            { tag: "right", edge: "right", bar: [40, 0, 60, 300] }
        ]
    }

    function test_aGlowInTheEdgeGapLetsThePointerThrough(data) {
        const view = makeView(data.edge, 40, [], 8)
        view.edgeGapTakesPointer = false
        const b = data.bar
        compareRect(view.containment, b[0], b[1], b[2], b[3], "the bar keeps its place off the edge")
        compare(view.reachPast, 40, "the gap is not room past the bar")
        const shape = inputShape(view)
        compare(shape.rects.length, 1)
        compareRect(shape.rects[0], b[0], b[1], b[2], b[3], "the bar alone takes the pointer")
        compare(view.wantedEdgeReach, 0, "a bar that asks for no room at the edge")
        view.containment.wantedEdgeReach = 20.4
        compare(view.wantedEdgeReach, 21, "how far the glow shines toward the edge is read from the bar")
    }

    // The bar knows the pointer is on it wherever that is: on its look, on a
    // widget that feels it itself, or in the gap at the screen's edge.
    function test_theBarFeelsThePointerOnItsWidgetsAndInItsGap() {
        const window = createTemporaryObject(windowComponent, testCase)
        const view = makeView("bottom", 0, [], 8)
        view.parent = window.contentItem
        verify(waitForRendering(window.contentItem))
        compare(view.wantsEdgePointer, false)
        view.containment.wantsEdgePointer = true
        compare(view.wantsEdgePointer, true, "read from the bar")
        mouseMove(window.contentItem, 390, 390)
        tryCompare(view.containment, "pointerOnBar", false)
        mouseMove(view, 20, 30)
        tryCompare(view.containment, "pointerOnBar", true)
        mouseMove(view, 150, 30)
        tryCompare(view.containment, "widgetPointed", true)
        compare(view.containment.pointerOnBar, true, "on a widget")
        mouseMove(view, 20, 65)
        tryCompare(view.containment, "widgetPointed", false)
        compare(view.containment.pointerOnBar, true, "in the gap at the edge")
        mouseMove(window.contentItem, 390, 390)
        tryCompare(view.containment, "pointerOnBar", false)
    }

    // With nothing past the bar the whole window is its outline: Plasma
    // places the bar's popups and tooltips against the outline's bounds, and
    // with none put them at the window's corner, over a bar on the left.
    function test_noRoomTheWholeBarIsTheOutline_data() {
        return [ { tag: "top", edge: "top" }, { tag: "bottom", edge: "bottom" },
                 { tag: "left", edge: "left" }, { tag: "right", edge: "right" } ]
    }

    function test_noRoomTheWholeBarIsTheOutline(data) {
        const view = makeView(data.edge, 0)
        const vertical = data.edge === "left" || data.edge === "right"
        compareRect(view.containment, 0, 0, vertical ? 60 : 300, vertical ? 300 : 60, "the bar fills its window")
        const shape = inputShape(view)
        verify(shape.enabled, "the window has an outline")
        compare(shape.rects.length, 1)
        compareRect(shape.rects[0], 0, 0, vertical ? 60 : 300, vertical ? 300 : 60, "the whole window, so all of it takes the pointer")
    }

    function test_theBarKeepsItsDepthWhileTheWindowGrows() {
        // The bar host sets the bar's depth before its window has grown.
        const view = makeView("top", 0)
        view.containment.wantedReach = 40
        compareRect(view.containment, 0, 0, 300, 60, "the bar keeps its depth")
        compare(inputShape(view).rects.length, 1, "the bar alone until the window grows")
        view.height = 100
        compare(view.reachPast, 40, "the room past the bar is what the window has grown by")
        compareRect(view.containment, 0, 0, 300, 60, "the bar stays at its edge")
        compareRect(inputShape(view).rects[0], 0, 0, 300, 60, "the bar takes the pointer, the room past it does not")
    }

    function test_editRoomAndReach() {
        const view = makeView("top", 40)
        view.editRoomBefore = 30
        view.width = 330
        compareRect(view.containment, 30, 0, 300, 60, "edit mode's room before the bar, the reach below it")
        compareRect(inputShape(view).rects[0], 0, 0, 330, 60, "the bar's band takes the pointer, edit room included")
        // Which end the + stands at goes by which way the bar runs.
        verify(!view.flipped)
        view.containment.flipped = true
        verify(view.flipped, "read by the bar host")
    }

    // A bar's glow shines past its ends: its window reaches as far there,
    // the bar keeps its place and its length, and the pointer passes through
    // to what lies beside the bar, but for the room edit mode's + stands in.
    function test_theGlowPastTheEndsLetsThePointerThrough_data() {
        return [ { tag: "top", edge: "top" }, { tag: "bottom", edge: "bottom" },
                 { tag: "left", edge: "left" }, { tag: "right", edge: "right" } ]
    }

    function test_theGlowPastTheEndsLetsThePointerThrough(data) {
        const vertical = data.edge === "left" || data.edge === "right"
        const view = makeView(data.edge, 40, [Qt.rect(20, -10, 20, 5)])
        view.edgeGapTakesPointer = false
        compare(view.wantedEndReach, 0, "a bar that asks for no room past its ends")
        view.containment.wantedEndReach = 49.2
        compare(view.wantedEndReach, 50, "how far the glow shines past the ends is read from the bar")
        view.glowRoomBefore = 50
        view.glowRoomAfter = 20
        if (vertical) view.height = 370; else view.width = 370
        const x = data.edge === "right" ? 40 : 0, y = data.edge === "bottom" ? 40 : 0
        compareRect(view.containment, vertical ? x : 50, vertical ? 50 : y, vertical ? 60 : 300, vertical ? 300 : 60,
                    "the bar keeps its place and its length")
        const shape = inputShape(view)
        compare(shape.rects.length, 2)
        compareRect(shape.rects[0], vertical ? x : 50, vertical ? 50 : y, vertical ? 60 : 300, vertical ? 300 : 60,
                    "the bar alone takes the pointer")
        compareRect(shape.rects[1], view.containment.x + 20, view.containment.y - 10, 20, 5,
                    "and what the dock shows past it, where it is shown")
        view.editRoomAfter = 30
        if (vertical) view.height = 380; else view.width = 380
        compareRect(view.containment, vertical ? x : 50, vertical ? 50 : y, vertical ? 60 : 300, vertical ? 300 : 60,
                    "with edit mode's room the bar still keeps its place")
        compareRect(shape.rects[0], vertical ? x : 50, vertical ? 50 : y, vertical ? 60 : 330, vertical ? 330 : 60,
                    "and the room of edit mode's + takes the pointer")
    }

    // A bar that hides is shown by the pointer hitting the screen's edge
    // anywhere along its window, the rooms of its glow included: a strip at
    // the edge takes the pointer there, so the bar knows it is on it and when
    // it has gone. The rest of the glow lets it through.
    function test_aHidingBarTakesThePointerAlongItsGlowAtTheEdge_data() {
        return [
            { tag: "top", edge: "top", before: [0, 0, 50, 2], after: [350, 0, 20, 2] },
            { tag: "bottom", edge: "bottom", before: [0, 106, 50, 2], after: [350, 106, 20, 2] },
            { tag: "left", edge: "left", before: [0, 0, 2, 50], after: [0, 350, 2, 20] },
            { tag: "right", edge: "right", before: [106, 0, 2, 50], after: [106, 350, 2, 20] }
        ]
    }

    function test_aHidingBarTakesThePointerAlongItsGlowAtTheEdge(data) {
        const vertical = data.edge === "left" || data.edge === "right"
        const view = makeView(data.edge, 40, [], 8)
        view.hides = true
        compare(inputShape(view).rects.length, 1, "with no glow past its ends, the bar alone")
        view.glowRoomBefore = 50
        view.glowRoomAfter = 20
        if (vertical) view.height = 370; else view.width = 370
        const shape = inputShape(view)
        compare(shape.rects.length, 3)
        const b = data.before, a = data.after
        compareRect(shape.rects[1], b[0], b[1], b[2], b[3], "the edge before the bar")
        compareRect(shape.rects[2], a[0], a[1], a[2], a[3], "the edge after the bar")
        view.editRoomAfter = 30
        if (vertical) view.height = 380; else view.width = 380
        compare(shape.rects.length, 2, "edit mode's room takes the pointer whole, past the glow")
        view.edgeGapTakesPointer = false
        compare(shape.rects.length, 1, "a bar that stays shown leaves the edge past its ends free")
        view.edgeGapTakesPointer = true
        compare(shape.rects.length, 2)
        view.hides = false
        compare(shape.rects.length, 1, "and so does one that never hides, whatever is said of the gap")
    }

    // A bar's corona, taking what the widget window asks of it.
    Component {
        id: coronaComponent
        QtObject {
            property var asked: []
            function putOnBarScreen(widgetWindow, barWindow) {
                asked = asked.concat([{ widgetWindow: widgetWindow, barWindow: barWindow,
                                        shown: widgetWindow.visible }])
            }
        }
    }
    Component {
        id: plasmoidComponent
        QtObject { property QtObject corona }
    }

    // On another display than the primary one the window opens beside its bar:
    // its screen is that of the bar's window, set before it shows.
    function test_theWidgetWindowOpensOnItsBarsScreen() {
        const component = Qt.createComponent(Qt.resolvedUrl("../plasma-bar-containment/contents/ui/WidgetWindow.qml"))
        verify(component.status === Component.Ready, component.errorString())
        const corona = createTemporaryObject(coronaComponent, testCase)
        const plasmoid = createTemporaryObject(plasmoidComponent, testCase, { corona: corona })
        const barWindow = testCase.Window.window
        const window = createTemporaryObject(component, testCase,
            { containment: plasmoid, barWindow: barWindow, screenHeight: 200 })
        verify(window)
        tryCompare(window, "shown", true)
        compare(corona.asked.length, 1)
        verify(corona.asked[0].widgetWindow.mainItem !== undefined, "the widget window itself is asked for")
        verify(barWindow && corona.asked[0].barWindow === barWindow)
        compare(corona.asked[0].shown, false, "before it shows")
        window.close()
        tryCompare(window, "shown", false)
    }

    // Widgets marked to be uninstalled in a bar's widget window wait a minute
    // there; the window is unloaded as it closes, so they go then.
    Component {
        id: explorerComponent
        QtObject {
            property var uninstalled: []
            function uninstall(plugin) { uninstalled = uninstalled.concat([plugin]) }
        }
    }

    function test_theWidgetWindowUninstallsAsItCloses() {
        const component = Qt.createComponent(Qt.resolvedUrl("../plasma-bar-containment/contents/ui/WidgetWindow.qml"))
        verify(component.status === Component.Ready, component.errorString())
        const explorer = createTemporaryObject(explorerComponent, testCase)
        const window = createTemporaryObject(component, testCase, { screenHeight: 200, widgetExplorer: explorer })
        verify(window)
        tryCompare(window, "shown", true)
        let pending = null
        for (let index = 0; index < window.data.length; ++index)
            if (window.data[index] && window.data[index].applets !== undefined)
                pending = window.data[index]
        verify(pending, "the widgets marked to be uninstalled are kept in the window")
        let uninstalledAtClose = -1
        window.closed.connect(() => uninstalledAtClose = explorer.uninstalled.length)
        pending.applets = ["org.example.one", "org.example.two"]
        pending.restart()
        compare(explorer.uninstalled.length, 0, "they wait while the window shows")
        window.close()
        tryCompare(window, "shown", false)
        compare(explorer.uninstalled, ["org.example.one", "org.example.two"])
        compare(uninstalledAtClose, 2, "before the bar is told the window closed")
        verify(!pending.running)
    }
}
