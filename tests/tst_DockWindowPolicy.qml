import QtQuick
import QtTest
import "../plasma-dock-widget/contents/ui/DockWindowPolicy.js" as DockWindowPolicy
import "../qml/runtime/VisibilityStatus.js" as VisibilityStatus

TestCase {
    name: "DockWindowPolicy"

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
}
