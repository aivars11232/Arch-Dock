import QtQuick
import QtQuick.Effects
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0

// An Arch Dock bar's view (the bar shell's Bar.qml): the bar's containment
// fills the window, but for the room the window reaches past the bar's inner
// side for its dock's stands and holograms, where only what the dock shows
// takes the pointer, and the gap at the screen's edge a hiding bar's window
// covers, which takes the pointer with the bar. And the bar's widget window, and
// the buttons of its power widget on a blade's hilt.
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
            property real mostLong: 0
            property real roomLong: 0
            property real fillsAsk: 0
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

    // What the bar host says goes on to the bar.
    function test_theBarIsToldHowLongItMayBe() {
        const view = makeView("bottom", 0)
        view.mostLong = 1200
        compare(view.containment.mostLong, 1200)
        view.roomLong = 1600
        compare(view.containment.roomLong, 1600)
    }

    // A bar as long as what it holds also gives a widget that fills, a list of
    // tasks, the length it asks for. A bar set to a length need not grow for it.
    function test_whatFillsAsksForItsLengthOnABarThatFits() {
        const view = makeView("bottom", 0)
        compare(view.wantedLength, 300)
        compare(view.fittingLength, 300)
        view.containment.fillsAsk = 199.5
        compare(view.wantedLength, 300)
        compare(view.fittingLength, 500)
        const side = makeView("left", 0)
        side.containment.fillsAsk = 40
        compare(side.fittingLength, 100)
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

    // Plasma's power widget as the bar sees it: buttons in a row, each with its
    // name and what it asks the session for, and nothing behind them here.
    Component {
        id: powerComponent
        Item {
            id: power
            property var pressed: []
            property int madeAnew: 0
            property var names: ["lockScreen", "requestLogout", "requestShutDown"]
            property var unshown: ["switchUser"]
            readonly property var plasmoid: QtObject {
                property string pluginName: "org.kde.plasma.lock_logout"
                property string title: "Lock/Logout"
                property string icon: "system-shutdown"
                property var contextualActions: []
                readonly property var configuration: QtObject {
                    property var actionsOrder: []
                    property int written: 0
                    function writeConfig() { ++written }
                    onActionsOrderChanged: power.fullRepresentationItem.buildOrderedModel()
                }
                signal activated()
                signal contextualActionsAboutToShow()
            }
            readonly property Item fullRepresentationItem: Item {
                parent: power
                width: 120
                height: 40
                function performOperation(operation) { power.pressed = power.pressed.concat([operation]) }
                // Its list has every button it knows, those not shown too.
                function buildOrderedModel() {
                    ++power.madeAnew
                    const order = power.plasmoid.configuration.actionsOrder
                    buttonList.clear()
                    order.concat(power.names.concat(power.unshown).filter(name => !order.includes(name)))
                        .forEach(name => buttonList.append({ configKey: name, icon: "icon-of-" + name }))
                }
                Component.onCompleted: buildOrderedModel()
                Repeater {
                    model: ListModel { id: buttonList }
                    Item {
                        required property int index
                        required property var model
                        readonly property string configKey: model.configKey
                        readonly property string operation: "do-" + configKey
                        readonly property string mainText: "Name of " + configKey
                        readonly property string subText: "What it does"
                        readonly property bool containsMouse: index === 1
                        visible: !power.unshown.includes(configKey)
                    }
                }
            }
        }
    }
    Component {
        id: iconKeeperComponent
        QtObject {
            property var kept: ({})
            function ownIcons(applet) { return Object.assign({}, kept) }
            function setOwnIcon(applet, button, icon) {
                const next = Object.assign({}, kept)
                if (icon.length > 0)
                    next[button] = icon
                else
                    delete next[button]
                kept = next
            }
        }
    }

    function makePower(properties) {
        const component = Qt.createComponent(Qt.resolvedUrl("../plasma-bar-containment/contents/ui/SessionButtons.qml"))
        verify(component.status === Component.Ready, component.errorString())
        const window = createTemporaryObject(windowComponent, testCase)
        verify(waitForRendering(window.contentItem))
        const applet = createTemporaryObject(powerComponent, window.contentItem, properties || {})
        const handle = createTemporaryObject(containmentHandle, window.contentItem)
        const keeper = createTemporaryObject(iconKeeperComponent, testCase)
        const session = createTemporaryObject(component, window.contentItem, {
            plasmaApplet: applet.plasmoid, applet: applet, corona: keeper, handle: handle, edge: 4,
            look: { decoration: "plasma-blade-blue", choices: {}, halfWidth: 24 } })
        verify(session)
        tryVerify(() => session.buttons.length === applet.names.length)
        return { session: session, applet: applet, handle: handle, keeper: keeper }
    }
    Component {
        id: containmentHandle
        Item { x: 180; y: 340; width: 40; height: 40 }
    }
    function windowOf(session) {
        for (let index = 0; index < session.data.length; ++index)
            if (session.data[index] && session.data[index].item && session.data[index].item.objectName === "hilt-buttons-window")
                return session.data[index].item
        return null
    }
    function find(item, name) {
        for (const child of item.children) {
            const found = child.objectName === name ? child : find(child, name)
            if (found)
                return found
        }
        return null
    }

    // The power widget is one button, with the power symbol, which the others
    // come out of and go back into: on a hilt, and in the bar's row, on glass
    // or as pieces of a skin.
    function test_thePowerButtonOpensTheOthers_data() {
        return [{ tag: "on a hilt", onHilt: true, look: { decoration: "plasma-blade-blue", choices: {}, halfWidth: 24 } },
                { tag: "in the row", onHilt: false, look: { decoration: "skin", choices: {}, halfWidth: 19, size: 38 } },
                { tag: "on glass", onHilt: false, look: { decoration: "", glass: ({}), choices: {}, halfWidth: 30, size: 60 } }]
    }
    function test_thePowerButtonOpensTheOthers(data) {
        const made = makePower(), session = made.session, applet = made.applet
        compare(session.folds, true)
        session.onHilt = data.onHilt
        session.look = data.look
        compare(session.hiltIcon, "system-shutdown")
        compare(applet.enabled, false, "the widget under it does nothing of its own")
        session.toggle()
        compare(session.open, true)
        const window = windowOf(session), content = window.contentItem
        verify(window)
        const drawing = find(content, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        tryCompare(drawing, "out", 1)
        // In a line up from the hilt's, whole in their window.
        const at = made.handle.mapToGlobal(20, 20)
        applet.names.forEach(function(name, index) {
            const piece = find(content, "hilt-button-" + name)
            verify(piece && piece.enabled, name)
            // On glass nothing but its bubble and its symbol is drawn.
            compare(find(content, "glass-button-" + index) !== null, data.look.glass !== undefined, name)
            const middle = piece.mapToItem(content, piece.width / 2, piece.height / 2)
            fuzzyCompare(middle.x + window.x, at.x, 1.01, name)
            fuzzyCompare(middle.y + window.y, at.y - (index + 1) * drawing.step, 1.01, name)
            verify(middle.y - piece.height / 2 >= 0 && middle.x - piece.width / 2 >= 0
                   && middle.x + piece.width / 2 <= content.width, name)
        })
        // One of them pressed asks for what it stands for, and all go.
        const second = find(content, "hilt-button-requestLogout")
        mouseClick(second, second.width / 2, second.height / 2)
        compare(applet.pressed, ["do-requestLogout"])
        compare(session.open, false)
        compare(window.visible, false)

        // Again, and back in by the hilt's button, by Escape, and as the bar is
        // edited, with nothing asked for.
        for (const leave of [() => session.toggle(), () => keyClick(Qt.Key_Escape), () => session.still = false]) {
            session.toggle()
            tryCompare(drawing, "out", 1)
            compare(window.visible, true)
            leave()
            compare(session.open, false)
            tryCompare(window, "visible", false)
            compare(drawing.out, 0)
        }
        session.toggle()
        compare(session.open, false, "not while the bar is edited")
        compare(applet.pressed.length, 1)
    }

    // More of them than the screen has room for beside a deep bar are smaller, the
    // first still at the rim of the one they come out of.
    function test_theyAllFitOnTheScreen() {
        const made = makePower({ names: ["a", "b", "c", "d", "e", "f", "g"] }), session = made.session
        const size = 150
        session.look = { decoration: "starship-console", choices: {}, halfWidth: 72, size: size,
                         stand: [{ at: "end", s: 1, x: 0, y: 0, size: size, toEnd: 100 }], barEdge: 80 }
        session.onHilt = true
        session.toggle()
        const window = windowOf(session), content = window.contentItem, drawing = find(content, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        tryCompare(drawing, "out", 1)
        verify(window.fit < 1, window.fit)
        const at = made.handle.mapToGlobal(20, 20), under = 400 - 360
        const from = name => at.y - window.y - find(content, "hilt-button-" + name).mapToItem(content, 0, 0).y - find(content, "hilt-button-" + name).height / 2
        const last = from("g") + drawing.size / 2
        verify(last + under <= Screen.height && last + under > Screen.height - 20, "the last ends on the screen: " + [last, Screen.height])
        // No nearer than one of the full size would stand there.
        verify(from("a") - drawing.size / 2 >= (drawing.step - drawing.size / 2) / window.fit - 1,
               "the first is clear of the button on the bar")
        verify(from("a") - drawing.size / 2 <= size / 2 + drawing.step - drawing.size + 1, "and next to it")
        session.toggle()
        tryCompare(window, "visible", false)
        // Two of them are as large as that one.
        session.look = Object.assign({}, session.look, { halfWidth: 24, size: 48, stand: null })
        compare(window.fit, 1)
        compare(drawing.size, 48)
    }

    Component { id: lightComponent; MultiEffect {} }

    // What draws them as light has room for its halo, in which a press is
    // beside them.
    function test_theirHaloIsNotCutOff() {
        const made = makePower(), session = made.session
        const look = { decoration: "wizard-emerald", choices: {}, halfWidth: 24, size: 40 }
        session.look = look
        session.onHilt = true
        session.toggle()
        const window = windowOf(session), content = window.contentItem, drawing = find(content, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        tryCompare(drawing, "out", 1)
        const wide = window.width, high = window.height
        session.toggle()
        tryCompare(window, "visible", false)
        session.look = Object.assign({ hologram: lightComponent, halo: 52 }, look)
        session.toggle()
        tryCompare(drawing, "out", 1, 20000)
        compare(window.margin, 52)
        compare(window.width - wide, 2 * (52 - window.shade))
        compare(window.height - high, 52 - window.shade)
        mousePress(content, window.width / 2 + drawing.size / 2 + 4, window.height / 2)
        compare(session.open, true, "their shadow is theirs")
        mouseRelease(content, window.width / 2 + drawing.size / 2 + 4, window.height / 2)
        if (!session.open)
            session.toggle()
        tryCompare(drawing, "out", 1, 20000)
        mousePress(content, 4, window.height / 2)
        compare(session.open, false)
        mouseRelease(content, 4, window.height / 2)
    }

    // A crown on each of them rises past its rim: to the side on a bar at the
    // screen's left or right, past the last of them on one at the bottom.
    function test_theirCrownsAreNotCutOff() {
        const made = makePower(), session = made.session
        session.look = { decoration: "royal-crown", choices: {}, halfWidth: 22.2, size: 50 }
        session.onHilt = true
        session.toggle()
        const window = windowOf(session), drawing = find(window.contentItem, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        for (const id of ["royal-crown", "golden-throne", "bright-gold-crown", "sapphire-crown"]) for (const size of [40, 50, 96]) {
            session.look = { decoration: id, choices: {}, halfWidth: 0.444 * size, size: size }
            compare(drawing.size, size)
            // (Its stone is 1.7 times as far from the button's middle as its rim.)
            verify(window.margin >= 0.35 * size + 1, id + ", " + size + ": " + window.margin)
        }
    }

    // The one the keyboard was on is let go of as they go: nothing of it moves
    // on out of sight.
    function test_theKeyboardLetsGoOfThem() {
        const made = makePower(), session = made.session
        session.onHilt = true
        session.toggle()
        const window = windowOf(session), drawing = find(window.contentItem, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        tryCompare(drawing, "out", 1)
        keyClick(Qt.Key_Up)
        compare(drawing.pointed, 0)
        keyClick(Qt.Key_Escape)
        tryCompare(window, "visible", false)
        compare(drawing.pointed, -1)
    }

    // Enter starts the one that is lit, never another: the arrows go on from
    // the one the pointer rests on, and the pointer takes over when it moves.
    function test_enterStartsTheOneThatIsLit() {
        const made = makePower(), session = made.session
        session.onHilt = true
        session.toggle()
        const window = windowOf(session), content = window.contentItem, drawing = find(content, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        tryCompare(drawing, "out", 1)
        const over = function(index, off) { mouseMove(find(content, "hilt-button-" + window.buttons[index].key), (off || 0) + 15, 15) }
        verify(window.buttons.length > 2)
        let started = ""
        window.pressed.connect(key => started = key)
        over(1)
        tryCompare(drawing, "pointed", 1)
        keyClick(Qt.Key_Up)
        compare(drawing.pointed, 2, "on from the one under the pointer")
        keyClick(Qt.Key_Down)
        keyClick(Qt.Key_Down)
        compare(drawing.pointed, 0)
        over(1, 2)
        tryCompare(drawing, "pointed", 1)
        keyClick(Qt.Key_Return)
        compare(started, "", "it is the pointer's")
        compare(session.open, true)
        keyClick(Qt.Key_Up)
        const lit = window.buttons[drawing.pointed].key
        compare(drawing.pointed, 2)
        keyClick(Qt.Key_Return)
        tryCompare(window, "visible", false)
        compare(started, lit)
    }

    // Pressed and let go of beside it: nothing starts, and it is not lit.
    function test_oneThatIsLetGoOfIsNotLit() {
        const made = makePower(), session = made.session
        session.onHilt = true
        session.toggle()
        const window = windowOf(session), content = window.contentItem, drawing = find(content, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        tryCompare(drawing, "out", 1)
        const button = find(content, "hilt-button-" + window.buttons[1].key)
        mouseMove(button, 15, 15)
        tryCompare(drawing, "pointed", 1)
        mousePress(button, 15, 15)
        for (const away of [20, 60, 90]) mouseMove(button, 15 + away, 15, -1, Qt.LeftButton)
        mouseRelease(button, 105, 15)
        compare(session.open, true)
        compare(drawing.pointed, -1)
    }

    // The bar grows by an icon while they are out: they go, for the button they
    // came out of is no longer there. A pixel is nothing.
    function test_theyGoWhenTheirButtonIsMoved() {
        const made = makePower(), session = made.session
        session.onHilt = true
        session.toggle()
        const window = windowOf(session), drawing = find(window.contentItem, "hilt-buttons")
        tryCompare(drawing, "ready", true, 20000)
        tryCompare(drawing, "out", 1)
        made.handle.x += 1
        compare(session.open, true)
        made.handle.x += 60
        compare(session.open, false)
        compare(window.visible, false)
        // And come out where it is now.
        session.toggle()
        tryCompare(drawing, "out", 1)
        fuzzyCompare(window.middle.x, made.handle.mapToGlobal(20, 20).x, 1.01)
    }

    // A power widget with one button shown is that button, and acts itself.
    function test_aSinglePowerButtonIsItself() {
        const made = makePower({ names: ["requestShutDown"] }), session = made.session
        session.onHilt = true
        compare(session.folds, false)
        compare(session.hiltIcon, "icon-of-requestShutDown")
        compare(made.applet.enabled, true)
        session.toggle()
        compare(session.open, false)
    }

    // Icons of the viewer's own, for the button the menu was opened on.
    function test_powerButtonsTakeIconsOfOnesOwn() {
        const made = makePower(), session = made.session, plasmoid = made.applet.plasmoid
        const actions = plasmoid.contextualActions
        compare(actions.length, 2)
        plasmoid.contextualActionsAboutToShow()
        compare(session.pointed.key, "open")
        compare(actions[0].visible, true)
        verify(actions[0].text.includes("Lock/Logout"))
        compare(actions[1].visible, false, "it has the widget's own icon")
        session.setIcon("open", "/home/me/power.svg")
        compare(made.keeper.kept, { open: "/home/me/power.svg" })
        compare(session.hiltIcon, "/home/me/power.svg")
        plasmoid.contextualActionsAboutToShow()
        compare(actions[1].visible, true)
        actions[1].trigger()
        compare(made.keeper.kept, {})
        compare(session.hiltIcon, "system-shutdown")
        session.setIcon("lockScreen", "moon")
        compare(session.buttons[0].own, true)
        const before = made.applet.madeAnew
        session.setIcon("lockScreen", "")
        compare(session.buttons[0].own, false)
        verify(made.applet.madeAnew > before, "the widget's own icons are put back")
    }

    // Their order is the widget's own setting, the buttons not shown kept in it.
    function test_powerButtonsTakeAnotherOrder() {
        const made = makePower(), session = made.session, settings = made.applet.plasmoid.configuration
        const keys = () => session.buttons.map(button => button.key).join(" ")
        session.onHilt = true
        compare(keys(), "lockScreen requestLogout requestShutDown")
        session.moveButton("lockScreen", -1)
        compare(settings.actionsOrder.length, 0, "the first goes no further")
        session.moveButton("requestShutDown", 1)
        compare(settings.actionsOrder.length, 0, "nor the last")
        session.moveButton("requestShutDown", -1)
        tryVerify(() => keys() === "lockScreen requestShutDown requestLogout")
        compare(settings.written, 1)
        compare(Array.from(settings.actionsOrder).sort(), made.applet.names.concat(made.applet.unshown).sort())
        session.moveButton("lockScreen", 1)
        tryVerify(() => keys() === "requestShutDown lockScreen requestLogout")
        session.setIcon("requestLogout", "door")
        session.moveButton("requestLogout", -1)
        tryVerify(() => keys() === "requestShutDown requestLogout lockScreen")
        compare(session.buttons[1].icon, "door", "one with an icon of the viewer's own keeps it")
    }

    // The colours chosen for them reach what is drawn.
    function test_powerButtonsTakeColoursOfOnesOwn() {
        const made = makePower(), session = made.session
        session.onHilt = true
        compare(session.buttons[1].colour, "")
        session.colours = { requestLogout: { button: "#aa3311", symbol: "" }, open: { button: "", symbol: "#22cc44" } }
        compare(session.buttons.map(button => button.colour).join(), ",#aa3311,")
        session.toggle()
        const content = windowOf(session).contentItem, drawing = find(content, "hilt-buttons")
        compare(drawing.icons.map(icon => icon.colour).join(), ",#aa3311,")
        tryCompare(drawing, "ready", true, 20000)
        // The menu of one of them leads to all their colours and their order.
        const asked = createTemporaryObject(spyComponent, testCase, { target: session, signalName: "settingsWanted" })
        windowOf(session).settingsWanted()
        compare(asked.count, 1)
    }
    Component { id: spyComponent; SignalSpy { } }

    // The window with the buttons' colours, their order and how they move: what
    // is chosen for one, or for all, is told with the other colour as it was.
    function test_theButtonsWindow() {
        const component = Qt.createComponent(Qt.resolvedUrl("../plasma-bar-containment/contents/ui/ButtonSettings.qml"))
        verify(component.status === Component.Ready, component.errorString())
        const sign = Qt.resolvedUrl("data/sign-power.svg").toString()
        const row = (key, more) => Object.assign({ token: "one", key: key, title: "Title " + key, icon: sign, launcher: false,
                                                   own: false, sub: false, colour: "", symbolColour: "" }, more || {})
        const rows = [row("launcher", { token: "menu", launcher: true, own: true }), row("open", { colour: "#112233" }),
                      row("lockScreen", { sub: true }), row("requestShutDown", { sub: true })]
        const window = createTemporaryObject(component, null, {
            look: { decoration: "wizard-emerald", choices: {}, halfWidth: 24, size: 40 }, rows: rows,
            movement: { hover: "grow", click: "none", opening: "", speed: 1 } })
        verify(window)
        const told = []
        window.coloured.connect((row, colour, symbol) => told.push([row.key, colour, symbol].join("|")))
        window.moved.connect((row, by) => told.push(row.key + " " + by))
        window.iconWanted.connect(row => told.push("icon " + row.key))
        window.iconDropped.connect(row => told.push("no icon " + row.key))
        window.movementChosen.connect((kind, value) => told.push(kind + " " + value))
        const tells = (act, all) => { told.length = 0; act(); compare(told, all) }
        window.show()
        const line = key => find(window.contentItem, "button-row-" + key)
        tryVerify(() => line("requestShutDown") !== null)
        tells(() => find(line("open"), "symbol-colour").accepted("#00ff7f"), ["open|#112233|#00ff7f"])
        const swatch = find(line("open"), "button-colour"), dialog = Array.from(swatch.resources).find(own => own.selectedColor !== undefined)
        compare(swatch.color, "#112233")
        // A colour looked at in KDE's colour window and not taken.
        dialog.selectedColor = "#445566"
        compare(swatch.color, "#445566")
        tells(() => dialog.rejected(), [])
        compare(swatch.color, "#112233")
        // As designed it is green, and its symbol nearly white.
        const green = find(line("launcher"), "button-colour").color, light = find(line("launcher"), "symbol-colour").color
        verify(green.g > 1.3 * green.r && green.g > 1.1 * green.b, green)
        verify(Math.min(light.r, light.g, light.b) > 0.7, light)
        window.look = { decoration: "plasma-blade-blue", choices: {}, halfWidth: 24, size: 40 }
        const dark = find(line("launcher"), "button-colour").color
        verify(Math.max(dark.r, dark.g, dark.b) < 0.3, dark)
        // (A slice of wood: what its picture leaves clear is no part of it.)
        window.look = { decoration: "oak-branch", choices: {}, halfWidth: 24, size: 40 }
        const wood = find(line("launcher"), "button-colour").color
        verify(wood.r > 0.7 && wood.r > wood.b, wood)
        tells(() => find(window.contentItem, "all-button-colours").accepted("#ff0000"),
              ["launcher|#ff0000|", "open|#ff0000|", "lockScreen|#ff0000|", "requestShutDown|#ff0000|"])

        // A picture of one's own keeps its colours, and nothing is offered for
        // them; a sign has its own.
        window.look = { decoration: "wizard-emerald", choices: {}, halfWidth: 24, size: 40 }
        window.rows = [Object.assign({}, rows[0], { icon: Qt.resolvedUrl("data/truth-glyph-logo.svg").toString() })].concat(rows.slice(1))
        tryVerify(() => !find(line("launcher"), "symbol-colour").enabled, 10000)
        compare(find(line("launcher"), "symbol-colour").opacity, 0)
        tryVerify(() => find(line("open"), "hilt-buttons").ready, 10000)
        verify(find(line("launcher"), "button-colour").enabled && find(line("open"), "symbol-colour").enabled)
        window.rows = rows

        // A place on or back, not past the others it stands among.
        tells(() => { line("launcher").stepped(-1); line("open").stepped(1); line("lockScreen").stepped(-1) }, [])
        tells(() => { line("launcher").stepped(1); line("requestShutDown").stepped(-1) }, ["launcher 1", "requestShutDown -1"])
        // They follow the order on the panel.
        const above = (one, other) => line(one).mapToItem(null, 0, 0).y < line(other).mapToItem(null, 0, 0).y
        verify(above("launcher", "open") && above("open", "lockScreen"))
        const moved = line("open")
        window.rows = [rows[1], rows[0], rows[3], rows[2]]
        compare(line("open"), moved, "the same one, for the keyboard to go on with")
        tryVerify(() => above("open", "launcher") && above("launcher", "requestShutDown") && above("requestShutDown", "lockScreen"))

        // Its own icon and colours again, only where there are others.
        compare(find(line("lockScreen"), "as-designed").enabled, false)
        tells(() => find(line("open"), "as-designed").clicked(), ["open||"])
        tells(() => find(line("launcher"), "as-designed").clicked(), ["no icon launcher"])
        tells(() => find(line("launcher"), "icon").clicked(), ["icon launcher"])

        // A theme gives every one its colours; the one worn is marked.
        const themes = window.themes, theme = k => find(window.contentItem, "theme-" + k)
        verify(themes.length >= 12)
        compare(theme(0).worn, false)
        tells(() => theme(0).clicked(), ["open||"])
        for (let k = 1; k < themes.length; ++k) {
            const given = window.rows.map((row, n) => [row.key].concat(themes[k].of(row.key, n)))
            verify(given.every(own => /^#[0-9a-f]{6}$/.test(own[1]) && /^#[0-9a-f]{6}$/.test(own[2])), themes[k].name)
            tells(() => theme(k).clicked(), given.map(own => own.join("|")))
            window.rows = window.rows.map((row, n) => Object.assign({}, row, { colour: given[n][1], symbolColour: given[n][2] }))
            compare(themes.filter((own, n) => theme(n).worn).length, 1)
            compare(theme(k).worn, true)
        }

        // How they move.
        compare(find(window.contentItem, "movement-hover").currentText, "Grows")
        for (const kind of ["hover", "click", "opening"]) {
            const box = find(window.contentItem, "movement-" + kind), ways = window.movements.find(own => own.kind === kind).ways
            compare(box.count, ways.length)
            tells(() => box.activated(2), [kind + " " + ways[2][0]])
        }
        const speed = find(window.contentItem, "movement-speed")
        verify(speed.visible)
        window.movement = { hover: "none", click: "none", opening: "none", speed: 1 }
        verify(!speed.visible, "nothing moves")
        // Coming out is there only where one comes out of another.
        window.movement = { hover: "none", click: "none", opening: "", speed: 1 }
        verify(speed.visible)
        window.comesOut = false
        tryVerify(() => find(window.contentItem, "movement-opening") === null)
        verify(find(window.contentItem, "movement-click").visible && !speed.visible)
        window.comesOut = true
        tryVerify(() => find(window.contentItem, "movement-opening") !== null)
        window.pace = 0
        compare(find(window.contentItem, "movements").visible, false, "nor can it, with the animations off")

        // The keyboard's way with a row's handle: each step is one on the
        // panel, and the list follows that.
        window.rows = rows
        tryVerify(() => above("launcher", "open"))
        const grip = item => {
            for (const child of item.children) {
                const found = child.reorderModeActive !== undefined ? child : grip(child)
                if (found)
                    return found
            }
            return null
        }
        const handle = grip(line("open"))
        verify(handle)
        tells(() => handle.moveRequested(1, 0), ["open -1"])
        verify(above("launcher", "open"), "not before the panel has it so")
        window.close()
    }

    // On a bar with its look alone they are bubbles of glass, and the menu's an
    // icon like the dock's own: nothing is offered that changes nothing there.
    function test_theButtonsWindowOfAPlainBar() {
        const component = Qt.createComponent(Qt.resolvedUrl("../plasma-bar-containment/contents/ui/ButtonSettings.qml"))
        verify(component.status === Component.Ready, component.errorString())
        const row = (key, launcher, sub) => ({ token: launcher ? "menu" : "one", key: key, title: "Title " + key, icon: "system-shutdown",
                                               launcher: launcher, own: false, sub: sub, colour: "", symbolColour: "" })
        const window = createTemporaryObject(component, null, {
            look: { decoration: "", choices: {}, halfWidth: 24, size: 40, glass: { under: { r: 0.2, g: 0.4, b: 0.6 }, lightInk: true, shape: "round" } },
            rows: [row("launcher", true, false), row("open", false, false), row("lockScreen", false, true)],
            movement: { hover: "grow", click: "none", opening: "", speed: 1 } })
        verify(window)
        const told = []
        window.coloured.connect((own, colour, symbol) => told.push([own.key, colour, symbol].join("|")))
        const tells = (act, all) => { told.length = 0; act(); compare(told, all) }
        window.show()
        const line = key => find(window.contentItem, "button-row-" + key)
        tryVerify(() => line("lockScreen") !== null)
        // Each is seen as it is on the bar.
        for (const key of ["open", "lockScreen"]) {
            tryVerify(() => find(line(key), "glass-button-0") !== null)
            verify(find(line(key), "glass-button-0").visible && !find(line(key), "plain-icon").visible)
            compare(find(line(key), "button-colour").color, "#336699")
            compare(find(line(key), "symbol-colour").color, "#fcfcfc")
        }
        verify(find(line("launcher"), "plain-icon").visible)
        verify(!find(line("launcher"), "button-colour").enabled && !find(line("launcher"), "symbol-colour").enabled)
        verify(find(line("launcher"), "icon").enabled)
        // Its colours are nobody's: neither from a theme nor from "all".
        const gold = window.themes.findIndex(own => own.name === "Gold")
        tells(() => find(window.contentItem, "theme-" + gold).clicked(), ["open|#d9a93a|#1b1408", "lockScreen|#d9a93a|#1b1408"])
        tells(() => find(window.contentItem, "all-button-colours").accepted("#ff0000"), ["open|#ff0000|", "lockScreen|#ff0000|"])
        window.rows = window.rows.map(own => own.launcher ? own : Object.assign({}, own, { colour: "#d9a93a", symbolColour: "#1b1408" }))
        verify(find(window.contentItem, "theme-" + gold).worn)
        // Escape ends moving one with the keys, and after that closes the window.
        const grip = item => { for (const child of item.children) { const own = child.reorderModeActive !== undefined ? child : grip(child); if (own) return own } return null }
        const handle = grip(line("open"))
        verify(handle)
        window.requestActivate()
        tryVerify(() => window.active)
        handle.forceActiveFocus()
        handle.reorderModeActive = true
        keyClick(Qt.Key_Escape)
        verify(!handle.reorderModeActive && window.visible)
        keyClick(Qt.Key_Escape)
        verify(!window.visible)
        window.show()
        // How they come out is theirs to choose, and how fast.
        verify(find(window.contentItem, "movement-hover") === null && find(window.contentItem, "movement-click") === null)
        compare(find(window.contentItem, "movement-opening").count, 6)
        const speed = find(window.contentItem, "movement-speed")
        verify(speed.visible)
        window.movement = { hover: "grow", click: "bounce", opening: "none", speed: 1 }
        verify(!speed.visible)
        // With nothing that comes out, and with the menu's alone.
        window.comesOut = false
        compare(find(window.contentItem, "movements").visible, false)
        window.rows = window.rows.slice(0, 1)
        verify(!find(window.contentItem, "theme-0").visible && !find(window.contentItem, "all-button-colours").visible)
        window.close()
    }
}
