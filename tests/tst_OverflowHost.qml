import QtQuick
import QtQuick.Window
import QtTest
import org.kde.layershell 1.0 as LayerShell

// The clear window an always-shown Plasma edge panel's dock is drawn in
// (OverflowHost.qml), past the panel: the dock lies over the placeholder it
// leaves in the panel wherever Plasma moves it, and the window is deep
// enough for all the dock shows past the panel. Only one test shows the
// window; the others read its numbers without it (not wanted).
TestCase {
    id: testCase
    name: "OverflowHost"
    width: 600
    height: 200
    when: windowShown

    // A widget's container in the panel, and the placeholder the dock
    // leaves in it, thinner than the panel's window.
    Item {
        id: container
        x: 100
        y: 20
        width: 300
        height: 60
        Item {
            id: placeholder
            x: 10
            y: 4
            width: 200
            height: 48
        }
    }

    function makeHost(edge, reach) {
        const component = Qt.createComponent(Qt.resolvedUrl("../plasma-dock-widget/contents/ui/OverflowHost.qml"))
        verify(component.status === Component.Ready, component.errorString())
        const host = createTemporaryObject(component, testCase,
            { edge: edge, placeholder: placeholder, reach: reach, wanted: false })
        verify(host)
        verify(!host.visible, "a window not wanted is not shown")
        return host
    }

    function cleanup() {
        container.x = 100
        container.y = 20
        placeholder.x = 10
    }

    // Plasma moves the dock's container when a widget beside it grows or
    // goes: the dock drawn over the panel follows it there.
    function test_theDockFollowsItsPlaceholderThroughItsContainer() {
        const host = makeHost("bottom", 40)
        compare(host.placeholderInPanel, Qt.point(110, 24))
        container.x = 160
        tryCompare(host, "placeholderInPanel", Qt.point(170, 24))
        container.y = 26
        tryCompare(host, "placeholderInPanel", Qt.point(170, 30))
        const panelWindow = testCase.Window.window
        compare(host.dockPlace, Qt.point(panelWindow.x + 170 - host.origin.x, panelWindow.y + 30 - host.origin.y),
                "the dock lies over its placeholder in this window")
        placeholder.x = 30
        tryCompare(host, "placeholderInPanel", Qt.point(190, 30))
    }

    function test_theDockLiesWhereThePanelIsShown_data() {
        return [{ tag: "bottom", edge: "bottom", along: "x" }, { tag: "top", edge: "top", along: "x" },
                { tag: "left", edge: "left", along: "y" }, { tag: "right", edge: "right", along: "y" }]
    }

    // KWin may show the panel's window further along its edge than Qt has
    // it: the dock, the layer it is cut in and the pointer's places move
    // along with it, and nothing moves across the edge.
    function test_theDockLiesWhereThePanelIsShown(data) {
        const host = makeHost(data.edge, 40)
        const place = Qt.point(host.dockPlace.x, host.dockPlace.y)
        const layer = Qt.point(host.dockLayer.x, host.dockLayer.y)
        host.alongShift = -28
        const across = data.along === "x" ? "y" : "x"
        compare(host.dockPlace[data.along], place[data.along] - 28)
        compare(host.dockPlace[across], place[across])
        compare(host.dockLayer[data.along], layer[data.along] - 28)
        compare(host.dockLayer[across], layer[across])
        compare(Qt.point(host.layerPlace.x + host.dockLayer.x, host.layerPlace.y + host.dockLayer.y), host.dockPlace)
    }

    // As deep as the panel's window, which reaches the screen's edge across
    // a floating panel's gap, and the dock's reach past it, on every edge.
    function test_growthAloneIsDrawnWithinThePanelsLength_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" },
                { tag: "left", edge: "left" }, { tag: "right", edge: "right" }]
    }

    // The dock is drawn in a layer as long as the panel's window along the
    // edge and as deep as this window across it. Grown icons alone are cut
    // at the panel's ends there; the dock lies over its placeholder either
    // way.
    function test_growthAloneIsDrawnWithinThePanelsLength(data) {
        const host = makeHost(data.edge, 40)
        const panelWindow = testCase.Window.window
        const layer = host.dockLayer
        verify(layer)
        verify(!layer.clip, "stands and holograms are not cut")
        host.clipsAlong = true
        verify(layer.clip)
        if (data.edge === "bottom" || data.edge === "top") {
            compare(layer.x, panelWindow.x - host.origin.x)
            compare(layer.width, panelWindow.width)
            compare(layer.y, 0)
            compare(layer.height, host.height)
        } else {
            compare(layer.y, panelWindow.y - host.origin.y)
            compare(layer.height, panelWindow.height)
            compare(layer.x, 0)
            compare(layer.width, host.width)
        }
        compare(Qt.point(host.layerPlace.x + layer.x, host.layerPlace.y + layer.y), host.dockPlace)
        host.clipsAlong = false
        verify(!layer.clip)
        compare(Qt.point(host.layerPlace.x + layer.x, host.layerPlace.y + layer.y), host.dockPlace)
    }

    function test_asDeepAsThePanelWindowAndTheReach_data() {
        return [
            { tag: "bottom", edge: "bottom", across: "height" },
            { tag: "top", edge: "top", across: "height" },
            { tag: "left", edge: "left", across: "width" },
            { tag: "right", edge: "right", across: "width" }
        ]
    }

    function test_asDeepAsThePanelWindowAndTheReach(data) {
        const host = makeHost(data.edge, 40)
        const panelWindow = testCase.Window.window
        compare(host.depth, Math.ceil(panelWindow[data.across] + 40),
                "the placeholder alone (" + placeholder[data.across] + ") would cut what reaches past the panel")
    }

    // Plasma takes a removed panel apart while its placeholder still tells
    // about it: the window is not hidden in the middle of that, only when
    // it is over. A dock wanted again meanwhile stays where it is drawn.
    function test_hiddenOnlyOnceThePanelIsGone() {
        const host = makeHost("bottom", 40)
        host.wanted = true
        verify(host.hosting)
        verify(host.visible, "shown at once")
        host.wanted = false
        verify(!host.hosting)
        verify(host.visible, "not hidden from inside the change")
        tryCompare(host, "visible", false)

        host.wanted = true
        host.wanted = false
        host.wanted = true
        wait(0)
        verify(host.visible, "wanted again before it was hidden")

        host.placeholder = null
        verify(!host.hosting)
        verify(host.visible, "not hidden from inside the change")
        tryCompare(host, "visible", false)
    }

    // The window keeps Arch Dock's own kind, so KWin never counts it as a
    // Plasma panel (Arch Dock reads Plasma's panels from KWin's list).
    function test_keepsItsOwnKind() {
        const host = makeHost("bottom", 40)
        compare(host.LayerShell.Window.scope, "archdock-dock")
    }
}
