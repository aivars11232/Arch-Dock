import QtQuick
import QtQuick.Window
import QtTest
import "../plasma-dock-widget/contents/ui/DockWindowPolicy.js" as DockWindowPolicy
import "../plasma-dock-widget/contents/ui/SceneDefinition.js" as SceneDefinition
import "../plasma-dock-widget/contents/ui" as Dock
import "../qml/runtime/VisibilityStatus.js" as VisibilityStatus

TestCase {
    id: testCase
    name: "DockWindowPolicy"
    width: 400; height: 300
    when: windowShown

    // Only a Plasma edge panel always shown draws its stands and holograms
    // in Arch Dock's window over the panel; a bar never does.
    function test_overlayOnlyForPlasmaPanels() {
        verify(DockWindowPolicy.overlayWanted(true, true, "always"))
        verify(DockWindowPolicy.overlayWanted(true, true, undefined))
        verify(!DockWindowPolicy.overlayWanted(true, true, "auto-hide"))
        verify(!DockWindowPolicy.overlayWanted(true, false, "always"))
        verify(!DockWindowPolicy.overlayWanted(false, true, "always"), "a bar or a free panel")
    }

    // A Plasma edge panel switched off (Panels > Behavior > Visible) is
    // hidden by Plasma as an auto-hiding one is, and Plasma keeps a panel
    // shown while Arch Dock's window over it shows: its dock is drawn in the
    // panel and goes with it. Switched on again, it is drawn over the panel
    // again. Until Arch Dock answers, a panel counts as switched on. Bars and
    // free panels never use that window, switched on or off.
    // On the dock: inside its box, or over what it shows past the panel
    // while the panel is open.
    function test_pointOnDock() {
        const past = [Qt.rect(60, -60, 40, 60)]
        verify(DockWindowPolicy.pointOnDock(Qt.point(10, 10), 160, 40, past, true), "in the box")
        verify(DockWindowPolicy.pointOnDock(Qt.point(10, 10), 160, 40, past, false), "in the box, collapsed")
        verify(DockWindowPolicy.pointOnDock(Qt.point(80, -30), 160, 40, past, true), "over a hanging icon")
        verify(!DockWindowPolicy.pointOnDock(Qt.point(80, -30), 160, 40, past, false), "collapsed: not the dock")
        verify(!DockWindowPolicy.pointOnDock(Qt.point(20, -30), 160, 40, past, true), "past the panel, nothing there")
        verify(!DockWindowPolicy.pointOnDock(Qt.point(160, 10), 160, 40, [], true), "just past the box")
        verify(!DockWindowPolicy.pointOnDock(undefined, 160, 40, past, true), "no point")
    }

    Component {
        id: hoverWindowComponent
        Window {
            width: 200
            height: 200
            visible: true
            property alias dock: dockBox
            property alias hover: dockHover
            // A dock 40 px deep at the window's foot, an icon hanging 60 px
            // past it (its own pointer area), as on an edge panel.
            Item {
                id: dockBox
                x: 20
                y: 120
                width: 160
                height: 40
                property var shown: [Qt.rect(60, -60, 40, 60)]
                property bool open: true
                containmentMask: QtObject {
                    function contains(point: point): bool {
                        return DockWindowPolicy.pointOnDock(point, dockBox.width, dockBox.height,
                                                            dockBox.shown, dockBox.open)
                    }
                }
                HoverHandler { id: dockHover }
                MouseArea { x: 60; y: -60; width: 40; height: 60; hoverEnabled: true }
            }
        }
    }

    // The dock's hover holds while the pointer is on its hanging icon past
    // the panel, and lets go elsewhere past the panel or once collapsed.
    function test_pointingAtWhatHangsPastThePanelStaysOnTheDock() {
        const window = createTemporaryObject(hoverWindowComponent, testCase)
        verify(window !== null)
        verify(waitForRendering(window.contentItem))
        mouseMove(window.contentItem, 100, 140)
        tryVerify(function() { return window.hover.hovered }, 3000, "in the panel")
        mouseMove(window.contentItem, 100, 90)
        wait(100)
        verify(window.hover.hovered, "on the hanging icon")
        mouseMove(window.contentItem, 30, 90)
        tryVerify(function() { return !window.hover.hovered }, 3000, "past the panel, nothing there")
        window.dock.open = false
        mouseMove(window.contentItem, 100, 90)
        wait(100)
        verify(!window.hover.hovered, "a collapsed panel's hanging place is not the dock")
    }

    function test_aSwitchedOffPanelDrawsInItsPanel() {
        verify(!DockWindowPolicy.overlayWanted(true, true, "always", false), "switched off")
        verify(DockWindowPolicy.overlayWanted(true, true, "always", true), "switched on again")
        verify(DockWindowPolicy.overlayWanted(true, true, "always", undefined), "before Arch Dock answers")
        verify(!DockWindowPolicy.overlayWanted(true, true, "auto-hide", true))
        verify(!DockWindowPolicy.overlayWanted(true, false, "always", true), "no stands or holograms")
        verify(!DockWindowPolicy.overlayWanted(false, true, "always", true), "a bar or a free panel")
        verify(!DockWindowPolicy.overlayWanted(false, true, "always", false), "a bar or a free panel switched off")
    }

    // How far an icon grown by the magnification, swollen by its animation
    // and moved by its hop reaches past its panel's inner side: the panel's
    // thickness centred on the row of cells.
    function test_growthReachesPastThePanel() {
        fuzzyCompare(DockWindowPolicy.iconReachPast(76, 62, 1.65, 1, 0), 13.15, 0.001)
        compare(DockWindowPolicy.iconReachPast(76, 62, 1, 1, 0), 0, "ungrown, a cell fits")
        compare(DockWindowPolicy.iconReachPast(76, 62, 1, 1.16, 0), 0, "swollen a little, it still fits")
        verify(DockWindowPolicy.iconReachPast(76, 62, 1.65, 1.16, 0) > 13.15, "swollen and grown")
        fuzzyCompare(DockWindowPolicy.iconReachPast(76, 62, 1, 1.06, 17.36), 12.22, 0.001)
        compare(DockWindowPolicy.iconReachPast(76, 90, 1, 1, 0), 7, "a cell thicker than the panel")
        verify(DockWindowPolicy.iconReachPast(0, 62, 1, 1, 0) > 0, "a panel without a thickness yet")
        // The window rules read any reason to reach past the same way.
        verify(DockWindowPolicy.overlayWanted(true, true, "always", true))
        verify(!DockWindowPolicy.overlayWanted(true, true, "auto-hide", true))
        verify(!DockWindowPolicy.overlayWanted(true, true, "dodge", true))
        verify(!DockWindowPolicy.overlayWanted(true, true, "cover", true))
        verify(!DockWindowPolicy.overlayWanted(true, true, "always", false))
        verify(DockWindowPolicy.barReachWanted(true, true))
        verify(!DockWindowPolicy.barReachWanted(false, true))
    }

    // How far a glow is drawn past the dock's side at the screen's edge: the
    // glow's box in the scene, the scene's place in the dock, and the dock's
    // size, on each edge.
    function test_glowPastTheSideAtTheScreensEdge() {
        const glow = Qt.rect(-60, -70, 720, 200)
        compare(DockWindowPolicy.glowPastEdgeSide("bottom", glow, 0, 5, 600, 76), 59)
        compare(DockWindowPolicy.glowPastEdgeSide("top", glow, 0, 5, 600, 76), 65)
        const tall = Qt.rect(-50, -60, 170, 720)
        compare(DockWindowPolicy.glowPastEdgeSide("left", tall, 4, 0, 76, 600), 46)
        compare(DockWindowPolicy.glowPastEdgeSide("right", tall, 4, 0, 76, 600), 48)
        compare(DockWindowPolicy.glowPastEdgeSide("bottom", Qt.rect(0, 0, 0, 0), 0, 5, 600, 2), 0, "no glow")
        compare(DockWindowPolicy.glowPastEdgeSide("bottom", Qt.rect(0, 10, 600, 40), 0, 5, 600, 76), 0,
                "a glow inside the dock")
    }

    // How far a glow is drawn past the ends of a bar that starts before its
    // dock's scene and ends after it.
    function test_glowPastTheBarsEnds() {
        const glow = Qt.rect(-160, -70, 980, 200)
        compare(DockWindowPolicy.glowPastEnds(false, glow, -100, 760), 60)
        compare(DockWindowPolicy.glowPastEnds(false, glow, -110, 750), 70, "the end it reaches further past")
        compare(DockWindowPolicy.glowPastEnds(true, Qt.rect(-70, -160, 200, 980), -100, 760), 60)
        compare(DockWindowPolicy.glowPastEnds(false, Qt.rect(0, 0, 0, 0), 5, -5), 0, "no glow")
        compare(DockWindowPolicy.glowPastEnds(false, Qt.rect(0, 0, 600, 60), -100, 760), 0, "a glow inside the bar")
    }

    // Every bar with stands or holograms reaches past itself in its own
    // window, whether it hides at times or not.
    function test_everyBarWithStandsOrHologramsReachesPast() {
        verify(DockWindowPolicy.barReachWanted(true, true))
        verify(!DockWindowPolicy.barReachWanted(true, false))
        verify(!DockWindowPolicy.barReachWanted(false, true))
    }

    // A place on the screen is taken from where the widget area lies on the
    // screen (below a top panel, beside a side one, or at the screen's start
    // on a right-to-left desktop); a command without a space (an older Arch
    // Dock's) is already in the widget area.
    function test_freePlaceOnTheScreen() {
        compare(DockWindowPolicy.freeTarget({ x: 128, y: 210 }, { x: 0, y: 66 }, "screen"), { x: 128, y: 144 })
        compare(DockWindowPolicy.freeTarget({ x: 128, y: 210 }, { x: 48, y: 66 }, "screen"), { x: 80, y: 144 })
        compare(DockWindowPolicy.freeTarget({ x: 128, y: 210 }, { x: 0, y: 66 }, undefined), { x: 128, y: 210 })
        compare(DockWindowPolicy.freeTarget({ x: 128, y: 210 }, null, "screen"), { x: 128, y: 210 })
    }

    // A place in a panel's own room keeps to the widget area's edge, as
    // Plasma keeps its widgets: never under a top or side panel.
    function test_freePlaceKeepsOutOfThePanelsRoom() {
        compare(DockWindowPolicy.freeTarget({ x: 128, y: 10 }, { x: 0, y: 82 }, "screen"), { x: 128, y: 0 })
        compare(DockWindowPolicy.freeTarget({ x: 20, y: 210 }, { x: 48, y: 0 }, "screen"), { x: 0, y: 210 })
        compare(DockWindowPolicy.freeTarget({ x: 128, y: 10 }, { x: 0, y: 82 }, undefined), { x: 128, y: 10 },
                "an older command is not changed")
    }

    // Panel Studio's orange line about what Plasma cuts is shown exactly when
    // the dock draws its stands or holograms inside a Plasma panel that cuts
    // them: never where the see-through window draws them whole.
    function test_studioLineFollowsTheDocksWindow() {
        for (const held of [true, false]) {
            for (const visible of [true, false, undefined]) {
                for (const mode of ["always", "auto-hide", "dodge", "cover"]) {
                    for (const shape of ["none", "disc"]) {
                        for (const holograms of [false, true]) {
                            for (const beam of [true, false]) {
                                const standsOrHolograms = shape !== "none" || holograms
                                const over = DockWindowPolicy.overlayWanted(held, standsOrHolograms, mode, visible)
                                const inside = held && standsOrHolograms && visible !== false && !over
                                const hangs = shape !== "none" || (holograms && beam)
                                const line = VisibilityStatus.plasmaCut({ plasmaHeld: held, visible: visible,
                                    visibilityMode: mode, pedestalShape: shape, hologramIcons: holograms,
                                    hologramBeam: beam })
                                const tag = JSON.stringify([held, visible, mode, shape, holograms, beam])
                                if (line.length > 0)
                                    verify(inside, "a line only where the panel cuts: " + tag)
                                verify(!(over && line.length > 0), "no line over the see-through window: " + tag)
                                if (inside && hangs)
                                    verify(line.length > 0, "every cut is named: " + tag)
                                if (inside && !hangs)
                                    compare(line, "", tag)
                            }
                        }
                    }
                }
            }
        }
    }

    // Plasma editing the panel the dock stands in: its edit mode, or the
    // panel's own settings open.
    function test_plasmaEditing() {
        verify(DockWindowPolicy.plasmaEditing(true, false))
        verify(DockWindowPolicy.plasmaEditing(false, true))
        verify(DockWindowPolicy.plasmaEditing(true, true))
        verify(!DockWindowPolicy.plasmaEditing(false, false))
        verify(!DockWindowPolicy.plasmaEditing(undefined, undefined))
    }

    // A Plasma panel moved in Plasma's own edit mode is drawn for the edge
    // Plasma holds it at, its row and its stands' side alike, until Arch
    // Dock follows the move; without that edge, for the edge its settings
    // say. A free panel has no screen edge.
    function test_sceneDrawnForTheEdgePlasmaHolds() {
        const host = { freeSurface: false, vertical: true, effectiveRendererTier: "procedural2d",
                       nativeScenePadding: 8, baseCellSize: 48 }
        const moved = SceneDefinition.build({ edge: "bottom" }, Object.assign({ screenEdge: "right" }, host))
        compare(moved.edge, "left")
        compare(moved.screenEdge, "right")
        compare(SceneDefinition.build({ edge: "right" }, host).screenEdge, "right")
        compare(SceneDefinition.build({ edge: "bottom" }, Object.assign({}, host, { screenEdge: "" }))
                    .screenEdge, "bottom")
        compare(SceneDefinition.build({ edge: "bottom" },
                                      Object.assign({}, host, { freeSurface: true, screenEdge: "right" }))
                    .screenEdge, "")
    }

    // Panel Studio's hold and the panel's drops: whom they hold, and the
    // panel's own drop switch found and moved.
    function test_holdsTheEditedPanelShownAndItsDropsOff() {
        verify(DockWindowPolicy.holdsPanelShown(true, true, true, true))
        verify(!DockWindowPolicy.holdsPanelShown(false, true, true, true))
        verify(!DockWindowPolicy.holdsPanelShown(true, false, true, true))
        verify(!DockWindowPolicy.holdsPanelShown(true, undefined, true, true))
        verify(!DockWindowPolicy.holdsPanelShown(true, true, false, true))
        verify(!DockWindowPolicy.holdsPanelShown(true, true, true, false))
        verify(DockWindowPolicy.holdsPanelDropsOff(true, false))
        verify(!DockWindowPolicy.holdsPanelDropsOff(true, true))
        verify(!DockWindowPolicy.holdsPanelDropsOff(false, false))
        const panel = { appletRequestsInhibitDnD: false, parent: null }
        const item = { parent: { parent: panel } }
        compare(DockWindowPolicy.panelDropSwitch(item), panel)
        compare(DockWindowPolicy.panelDropSwitch({ parent: { parent: null } }), null)
        DockWindowPolicy.holdDropSwitch(null, panel)
        verify(panel.appletRequestsInhibitDnD)
        const other = { appletRequestsInhibitDnD: false }
        DockWindowPolicy.holdDropSwitch(panel, other)
        verify(!panel.appletRequestsInhibitDnD && other.appletRequestsInhibitDnD)
        DockWindowPolicy.holdDropSwitch(other, null)
        verify(!other.appletRequestsInhibitDnD)
    }

    // Panel Studio's Length for a Plasma panel, under Plasma's own names, as
    // Arch Dock keeps it (panelLengthChoice): Fit content decides fitting,
    // and until Arch Dock answers a panel fits its content.
    function test_plasmaLengthChoice() {
        compare(DockWindowPolicy.plasmaLengthChoice(false, false, "fixed"), "", "not in a Plasma panel")
        compare(DockWindowPolicy.plasmaLengthChoice(true, true, "fill"), "fit")
        compare(DockWindowPolicy.plasmaLengthChoice(true, undefined, ""), "fit", "not answered yet")
        compare(DockWindowPolicy.plasmaLengthChoice(true, false, " Fill "), "fill")
        compare(DockWindowPolicy.plasmaLengthChoice(true, false, "fixed"), "fixed")
        compare(DockWindowPolicy.plasmaLengthChoice(true, false, undefined), "fixed", "kept before the choice")
    }

    // What a dock asks its Plasma panel for along the edge. Set to a length
    // (Custom), its whole look at full size, held to the screen's side:
    // Plasma then grows the panel with its icons, up to the room Arch Dock
    // gives it. Fitting its content the same: Plasma makes the panel as
    // long as that, up to the whole edge. At Fill, its look as drawn.
    // Outside a Plasma panel, nothing: its own size counts.
    function test_edgeLengthAsked() {
        compare(DockWindowPolicy.edgeLengthAsked("", 300, 900, 1280), -1, "not in a Plasma panel")
        compare(DockWindowPolicy.edgeLengthAsked("fit", 300, 900, 1280), 900, "Fit content")
        compare(DockWindowPolicy.edgeLengthAsked("fit", 1248, 1500, 1280), 1280, "Fit content, longer than the side")
        compare(DockWindowPolicy.edgeLengthAsked("fit", 300, 0, 1280), 300, "Fit content, nothing to ask for yet")
        compare(DockWindowPolicy.edgeLengthAsked("fill", 300, 900, 1280), 300, "Fill")
        compare(DockWindowPolicy.edgeLengthAsked("fixed", 300, 900, 1280), 900, "Custom")
        compare(DockWindowPolicy.edgeLengthAsked("fixed", 300, 1500, 1280), 1280, "held to the screen's side")
        compare(DockWindowPolicy.edgeLengthAsked("fixed", 300, 900, 0), 900, "no screen known")
        compare(DockWindowPolicy.edgeLengthAsked("fixed", 300, 0, 1280), 300, "nothing to ask for yet")
        compare(DockWindowPolicy.edgeLengthAsked("fixed", 300, NaN, 1280), 300)
    }

    // How thick the dock asks its Plasma panel to be: what its decoration
    // wants with Plasma's margins, nothing without one, and not known until
    // Arch Dock has answered and the decoration is made.
    function test_thicknessAsked() {
        compare(DockWindowPolicy.plasmaMargin(76, 68), 8)
        compare(DockWindowPolicy.plasmaMargin(68, 68), 0)
        compare(DockWindowPolicy.plasmaMargin(148, 68), 0, "the dock not as large as its panel yet")
        compare(DockWindowPolicy.plasmaMargin(68, 140), 0)
        compare(DockWindowPolicy.plasmaMargin(76, 0), 0)
        compare(DockWindowPolicy.plasmaMargin(NaN, 68), 0)
        compare(DockWindowPolicy.thicknessAsked(true, 140, 8), 148)
        compare(DockWindowPolicy.thicknessAsked(true, 140.2, 0), 141)
        compare(DockWindowPolicy.thicknessAsked(true, 0, 8), 0)
        compare(DockWindowPolicy.thicknessAsked(true, -1, 8), -1)
        compare(DockWindowPolicy.thicknessAsked(false, 140, 8), -1)
        compare(DockWindowPolicy.thicknessAsked(false, 0, 8), -1)
        compare(DockWindowPolicy.thicknessAsked(true, undefined, 8), -1)
    }


    // Plasma's own desktop, asked for more room than it has: it leaves the
    // widget as it stands and no longer follows what it asks, also when it
    // then asks for less. A free panel takes its place there again.
    function test_takeDesktopRoom() {
        let desktop = null
        try {
            desktop = Qt.createQmlObject(`
                import QtQuick
                import QtQuick.Layouts
                import org.kde.plasma.private.containmentlayoutmanager as Desktop
                Desktop.AppletsLayout {
                    property alias panel: held
                    width: 1280; height: 534
                    cellWidth: 16; cellHeight: 16
                    minimumItemWidth: 32; minimumItemHeight: 32
                    defaultItemWidth: 100; defaultItemHeight: 100
                    Desktop.ItemContainer {
                        id: held
                        property real asksWidth: 865
                        property real asksHeight: 560
                        x: 162; y: 126; width: 434; height: 434
                        Layout.minimumWidth: asksWidth
                        Layout.minimumHeight: asksHeight
                    }
                }`, testCase)
        } catch (error) {
            skip("Plasma's desktop module is not installed")
        }
        const panel = desktop.panel
        desktop.positionItem(panel)
        verify(!desktop.itemIsManaged(panel), "no room for all of it")
        panel.asksWidth = 844
        panel.asksHeight = 461
        wait(50)
        compare(panel.width, 434, "Plasma does not follow it")

        verify(DockWindowPolicy.takeDesktopRoom(panel, desktop, 844, 461))
        verify(desktop.itemIsManaged(panel))
        verify(panel.width >= 844 && panel.height >= 461, "as large as it asks")
        verify(panel.y + panel.height <= desktop.height, "on the desktop")

        // From then on Plasma follows it, and it is left alone.
        const x = panel.x
        verify(!DockWindowPolicy.takeDesktopRoom(panel, desktop, 1200, 500))
        compare(panel.x, x)
        panel.asksWidth = 900
        tryVerify(function() { return panel.width >= 900 })

        // One that is large enough stays where it was put, as does one its
        // owner is moving, and a panel outside Plasma's desktop.
        desktop.releaseSpace(panel)
        verify(!DockWindowPolicy.takeDesktopRoom(panel, desktop, 844, 461))
        verify(!desktop.itemIsManaged(panel))
        verify(!DockWindowPolicy.takeDesktopRoom({ editMode: true, width: 10, height: 10 }, desktop, 844, 461))
        verify(!DockWindowPolicy.takeDesktopRoom(null, null, 844, 461))
        verify(!DockWindowPolicy.takeDesktopRoom({ width: 10, height: 10 }, {}, 844, 461))
        desktop.destroy()
    }

    Component {
        id: frameHold
        Dock.DesktopFrameHold {}
    }

    // On Plasma's own desktop: a panel's icon held, clicked, or pressed and
    // then switched off under the pointer opens no edit frame, but in Plasma's
    // edit mode.
    function test_noEditFrameFromAPress_data() {
        return [{ tag: "as Plasma has it", held: false }, { tag: "held", held: true }]
    }
    function test_noEditFrameFromAPress(data) {
        let desktop = null
        try {
            desktop = Qt.createQmlObject(`
                import QtQuick
                import org.kde.plasma.private.containmentlayoutmanager as Desktop
                Desktop.AppletsLayout {
                    property alias panel: held
                    property alias icon: pressed
                    property int clicks: 0
                    readonly property int manual: Desktop.ItemContainer.Manual
                    readonly property int afterHold: Desktop.ItemContainer.AfterPressAndHold
                    width: 400; height: 300
                    Desktop.ItemContainer {
                        id: held
                        x: 50; y: 50; width: 200; height: 150
                        editModeCondition: Desktop.ItemContainer.AfterPressAndHold
                        contentItem: Item {
                            MouseArea { id: pressed; width: 60; height: 60; onClicked: parent.parent.parent.clicks += 1 }
                        }
                    }
                }`, testCase.parent) // (what stands in a TestCase is never seen)
        } catch (error) {
            skip("Plasma's desktop module is not installed")
        }
        const panel = desktop.panel, icon = desktop.icon, long = Application.styleHints.mousePressAndHoldInterval + 300
        const hold = createTemporaryObject(frameHold, testCase, { target: data.held ? panel : null })
        compare(panel.editModeCondition, data.held ? desktop.manual : desktop.afterHold)
        waitForRendering(desktop, 500)
        mousePress(icon, 20, 20)
        wait(long)
        compare(panel.editMode, !data.held, "held")
        mouseRelease(icon, 20, 20)
        panel.cancelEdit()
        mousePress(icon, 20, 20)
        icon.enabled = false
        mouseRelease(icon, 20, 20)
        wait(long)
        verify(!panel.editMode, "switched off under the pointer")
        panel.cancelEdit()
        icon.enabled = true
        const before = desktop.clicks
        mouseClick(icon, 20, 20)
        compare(desktop.clicks, before + 1, "a click stays the icon's")
        panel.cancelEdit()
        hold.plasmaEditMode = true
        compare(panel.editModeCondition, desktop.afterHold, "Plasma's own again in its edit mode")
        hold.plasmaEditMode = false
        compare(panel.editModeCondition, data.held ? desktop.manual : desktop.afterHold)
        desktop.destroy()
    }

    // A row longer than its panel for the moment the panel grows stays where
    // it stands: held at the corner the panel stands at, which on a side
    // edge is the lower one for a panel at its start.
    function test_growthShift() {
        compare(DockWindowPolicy.growthShift(68, false, "start"), 34)
        compare(DockWindowPolicy.growthShift(68, false, "end"), -34)
        compare(DockWindowPolicy.growthShift(68, true, "start"), -34)
        compare(DockWindowPolicy.growthShift(68, true, "end"), 34)
        compare(DockWindowPolicy.growthShift(68, false, "center"), 0, "grows to both sides alike")
        compare(DockWindowPolicy.growthShift(68, false, ""), 0)
        compare(DockWindowPolicy.growthShift(-20, false, "start"), 0, "the panel is long enough")
        compare(DockWindowPolicy.growthShift(NaN, false, "start"), 0)
    }

    // How far along its edge KWin shows the panel's window from where Qt has
    // it: down a side panel, along a row; as before while the answer does
    // not tell, and never across the edge.
    function test_alongShift() {
        const asked = { x: 1188, y: 68, width: 92, height: 664 }
        const seen = { available: true, windowId: "w", hidden: false, x: 1180, y: 40 }
        compare(DockWindowPolicy.alongShift(seen, asked, "right", 0), -28)
        compare(DockWindowPolicy.alongShift(seen, asked, "left", 0), -28)
        compare(DockWindowPolicy.alongShift(seen, asked, "bottom", 0), -8)
        compare(DockWindowPolicy.alongShift({ available: true, x: 1188, y: 68.4 }, asked, "right", -28), 0)
        compare(DockWindowPolicy.alongShift({ available: false }, asked, "right", -28), -28)
        compare(DockWindowPolicy.alongShift({ available: true }, asked, "right", -28), -28, "an older Arch Dock's answer")
        compare(DockWindowPolicy.alongShift({}, asked, "right", -28), -28)
        compare(DockWindowPolicy.alongShift(null, asked, "right", 0), 0)
        compare(DockWindowPolicy.alongShift(seen, {}, "right", 0), 0)
        compare(DockWindowPolicy.alongShift({ available: true, x: 0, y: NaN }, asked, "right", 5), 5)
    }

    // Whether a widget stands for the most part on the hilt of a bar's blade.
    function test_onSpan() {
        verify(DockWindowPolicy.onSpan([0, 167], 18, 35))
        verify(DockWindowPolicy.onSpan([0, 167], 140, 40), "more than half of it")
        verify(!DockWindowPolicy.onSpan([0, 167], 160, 40))
        verify(!DockWindowPolicy.onSpan([600, 760], 560, 60), "before it")
        verify(DockWindowPolicy.onSpan([600, 760], 640, 60))
        verify(!DockWindowPolicy.onSpan(null, 18, 35), "no hilt")
        verify(!DockWindowPolicy.onSpan([0, 167], 18, 0), "nothing there")
    }
}
