import QtQuick 2.15
import QtQuick.Window
import QtTest 1.3
import ArchDock.Rendering 1.0
import "../qml/ArchDock/Rendering/ContourFrames.js" as ContourFrames
import "../qml/ArchDock/Rendering/PlatformGeometry.js" as PlatformGeometry

TestCase {
    id: testCase

    name: "PanelScene"

    // The glows' own numbers: how far each effect blurs at a reach, and how
    // much the panel's glow scales its look.
    Component {
        id: glowEffectComponent
        GlowEffect {}
    }
    Component {
        id: hologramEffectComponent
        HologramEffect {}
    }
    when: windowShown
    width: 360
    height: 320

    Component {
        id: sceneComponent

        PanelScene {}
    }

    function test_inheritedSegmentPreservesScene() {
        const ordinary = createTemporaryObject(sceneComponent, testCase, {
            panelDefinition: definition(), orderedEntries: entries()
        })
        const inherited = createTemporaryObject(sceneComponent, testCase, {
            panelDefinition: definition({ segments: [{ id: "main", source: "inherited",
                padding: -1, spacing: -1, background: "inherited", corners: "inherited",
                presentation: "open", motionProfile: "" }] }), orderedEntries: entries()
        })
        verify(ordinary && inherited)
        verify(!inherited.segmentedScene)
        compare(inherited.width, ordinary.width)
        compare(inherited.height, ordinary.height)
        compare(JSON.stringify(inherited.entryRects), JSON.stringify(ordinary.entryRects))
        compare(JSON.stringify(inherited.popupAnchors), JSON.stringify(ordinary.popupAnchors))
        wait(50)
        verify(grabImage(inherited).equals(grabImage(ordinary)))
    }

    function test_segmentMotionChangesPixelsAndHonorsReducedMotion() {
        const items = entries().slice(0, 1)
        items[0].segmentId = "main"
        const config = definition({ segments: [{ id: "main", order: 0,
            background: "solid", color: "#226688", padding: 20,
            spacing: -1, corners: "rounded", presentation: "open", motionProfile: "pulse" }] })
        const window = createTemporaryObject(motionWindowComponent, testCase)
        verify(waitForRendering(window.contentItem))
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 70, y: 80, panelDefinition: config, orderedEntries: items,
            animationProfiles: { animationProfiles: [{ id: "pulse", target: "icon", trigger: "hover-hold",
                reducedMotion: { mode: "none" }, tracks: [{ id: "scale", property: "scale",
                    from: 1, to: 1.16, duration: 250, easing: "linear" }] }] }
        })
        verify(scene)
        mouseMove(window.contentItem, 350, 300)
        wait(30)
        const before = grabImage(scene)
        const segment = scene.segmentSurfaces.itemAt(0)
        mouseMove(segment, segment.width / 2, segment.height / 2)
        tryVerify(function() { return segment.visualMotion.scale > 1.05 })
        wait(30)
        verify(!grabImage(scene).equals(before), "segment motion must change the rendered frame")
        scene.panelDefinition = Object.assign({}, config, { reducedMotion: true })
        tryCompare(scene.segmentSurfaces.itemAt(0), "reducedMotion", true)
        tryVerify(function() { return scene.segmentSurfaces.itemAt(0).visualMotion.scale === 1 })
        wait(30)
        const still = grabImage(scene)
        wait(150)
        verify(grabImage(scene).equals(still))
    }

    Component {
        id: motionWindowComponent
        Window { width: 360; height: 320; visible: true }
    }

    Component {
        id: pointerEntryComponent
        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            enabled: parent.sceneInputEnabled
            onEntered: parent.sceneContext.scene.runtimeState = ({ hoveredEntry: parent.sceneIndex })
            onExited: parent.sceneContext.scene.runtimeState = ({ hoveredEntry: -1 })
        }
    }

    function test_closedSegmentKeepsEntryHover() {
        const window = createTemporaryObject(motionWindowComponent, testCase)
        verify(waitForRendering(window.contentItem))
        const items = entries().slice(0, 1)
        items[0].segmentId = "main"
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 70, y: 80, orderedEntries: items, entryDelegate: pointerEntryComponent,
            panelDefinition: definition({ reducedMotion: false, segments: [{ id: "main", order: 0,
                background: "solid", color: "#226688", padding: 20, spacing: -1,
                corners: "rounded", presentation: "closed", motionProfile: "" }] })
        })
        scene.entryDelegateContext = { scene: scene }
        const segment = scene.segmentSurfaces.itemAt(0)
        mouseMove(window.contentItem, 350, 300)
        tryCompare(segment, "expanded", false)
        mouseMove(segment, segment.width / 2, segment.height / 2)
        tryVerify(function() { return scene.runtimeState.hoveredEntry === 0 })
        wait(200)
        compare(segment.expanded, true)
        compare(scene.entryItemAt(0).sceneInputEnabled, true)
        mouseMove(window.contentItem, 350, 300)
        tryCompare(segment, "expanded", false)
    }

    function test_contentRefreshPreservesHoveredSegment_data() {
        return [{ tag: "animated", reducedMotion: false },
                { tag: "reduced-motion", reducedMotion: true }]
    }

    function test_contentRefreshPreservesHoveredSegment(data) {
        failOnWarning(/Binding loop detected/)
        const window = createTemporaryObject(motionWindowComponent, testCase)
        verify(waitForRendering(window.contentItem))
        mouseMove(window.contentItem, 350, 300)
        const items = entries().slice(0, 1)
        items[0].segmentId = "main"
        const config = definition({ reducedMotion: data.reducedMotion, segments: [{
            id: "main", order: 0, background: "solid", color: "#226688",
            padding: 20, spacing: -1, corners: "rounded", presentation: "closed"
        }] })
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 70, y: 80, orderedEntries: items, entryDelegate: pointerEntryComponent,
            panelDefinition: config
        })
        scene.entryDelegateContext = { scene: scene }
        const segment = scene.segmentSurfaces.itemAt(0)
        compare(segment.expanded, false)
        mouseMove(segment, segment.width / 2, segment.height / 2)
        tryVerify(function() { return scene.runtimeState.hoveredEntry === 0 })
        compare(segment.expanded, true)
        let surfaceChanges = 0
        segment.expandedChanged.connect(function() { ++surfaceChanges })

        // Content snapshots recompute segment geometry/definition without
        // changing the requested presentation. They must not reset it and
        // hide the hovered entry while its visibility binding is evaluating.
        scene.orderedEntries = JSON.parse(JSON.stringify(items))
        scene.panelDefinition = JSON.parse(JSON.stringify(config))
        compare(surfaceChanges, 0)
        compare(scene.runtimeState.hoveredEntry, 0)
        compare(segment.expanded, true)

        // Real preference changes still use the controller's interaction
        // guards, then settle closed once the pointer leaves.
        const open = JSON.parse(JSON.stringify(config))
        open.segments[0].presentation = "open"
        scene.panelDefinition = open
        scene.panelDefinition = config
        compare(surfaceChanges, 0)
        compare(segment.expanded, true)
        mouseMove(window.contentItem, 350, 300)
        tryCompare(segment, "expanded", false)
    }

    function test_independentSegmentsOwnSurfacesAndInput() {
        const items = entries()
        items[0].segmentId = "launchers"
        items[1].segmentId = "tasks"
        items[2].segmentId = "tasks"
        const scene = createTemporaryObject(sceneComponent, testCase, {
            panelDefinition: definition({ reducedMotion: true, segments: [
                { id: "launchers", order: 0, padding: 8, spacing: 2,
                  background: "solid", color: "#226688", corners: "square", presentation: "open" },
                { id: "tasks", order: 1, padding: 20, spacing: 14,
                  background: "solid", color: "#883322", corners: "capsule", presentation: "closed" }
            ] }), orderedEntries: items, entryDelegate: hostEntryComponent
        })
        verify(scene !== null)
        verify(scene.segmentedScene)
        compare(scene.segmentSurfaces.count, 2)
        const first = scene.segmentSurfaces.itemAt(0)
        const second = scene.segmentSurfaces.itemAt(1)
        compare(first.cornerRadius, 0)
        compare(second.cornerRadius, second.height / 2)
        verify(second.x >= first.x + first.width)
        tryVerify(function() { return !second.expanded })
        verify(scene.entryItemAt(0).sceneInputEnabled)
        verify(!scene.entryItemAt(1).sceneInputEnabled)
        verify(!scene.entryItemAt(2).visible)
        second.forceOpen = true
        tryVerify(function() { return second.expanded })
        tryVerify(function() { return scene.entryItemAt(1).sceneInputEnabled })
        const owner = scene.entryItemAt(1)
        const updated = JSON.parse(JSON.stringify(items))
        updated[1].active = false
        scene.orderedEntries = updated
        compare(scene.entryItemAt(1), owner)
        compare(scene.segmentSurfaces.itemAt(1), second)
        scene.runtimeState = { popupOpen: true }
        second.forceOpen = false
        verify(second.expanded)
        scene.runtimeState = {}
        tryVerify(function() { return !second.expanded })
        compare(scene.entryGeometryAt(1).segmentId, "tasks")
        compare(scene.entryGeometryAt(0).segmentId, "launchers")
    }

    Component {
        id: hostEntryComponent

        Rectangle {
            property var bridgedEntry: parent.sceneEntry
            property int bridgedIndex: parent.sceneIndex
            property bool bridgedInputEnabled: parent.sceneInputEnabled

            objectName: "host-entry-" + bridgedIndex
            anchors.fill: parent
            color: bridgedInputEnabled ? "#44ff88" : "#ff8844"
        }
    }

    // While the entries travel the drawn outline keeps
    // still; when the whole panel turns, the painting turns as one piece at
    // once instead of being painted again a few frames after the icons moved.
    function test_surfaceKeepsStillWhileEntriesTravelAndTurnsWhole() {
        const scene = createTemporaryObject(sceneComponent, testCase, {
            panelDefinition: definition({ layout: "hexagon", panelRotationMode: "none",
                                          panelMotionTarget: "items" }),
            orderedEntries: entries(),
            hostCapabilities: { available: true,
                                renderer: { effectiveTier: "procedural2d", fallbackApplied: false },
                                rotation: { available: true, support: "arbitrary" } },
            entryDelegateContext: { hostKind: "free" },
            rotationAnimationEnabled: false
        })
        verify(scene)
        const surface = scene.visualPanel
        verify(surface && surface.surfacePath, "the procedural surface is drawn")
        const outline = JSON.stringify(surface.surfacePath)
        const bounds = scene.entryGeometryAt(0).entryBounds
        // This harness window is not shown, so a step lands at once.
        compare(scene.takeWheel(120, 0), 1)
        compare(scene.entryTravel, 1)
        compare(JSON.stringify(surface.surfacePath), outline, "the outline did not move")
        compare(surface.canvasTurn, 0)
        verify(Math.hypot(scene.entryGeometryAt(0).entryBounds.x - bounds.x,
                          scene.entryGeometryAt(0).entryBounds.y - bounds.y) > 10,
               "the entry moved along the outline")

        scene.panelDefinition = definition({ layout: "hexagon", panelRotationMode: "none",
                                             panelMotionTarget: "panel" })
        compare(scene.takeWheel(120, 0), 1)
        compare(scene.effectiveLayoutAngle, 15)
        compare(JSON.stringify(surface.surfacePath), outline,
                "the outline is painted at its resting angle")
        compare(surface.canvasTurn, 15, "and the painting turns with the panel")
        compare(surface.drawnAngle, 0)
    }

    function definition(overrides) {
        const result = {
            schemaVersion: 2,
            id: "free-test",
            edge: "bottom",
            layout: "horizontal",
            layoutScale: 1,
            layoutAngle: 0,
            layoutRadius: 100,
            layoutRows: 2,
            layoutPadding: 12,
            pathSides: 6,
            pathOrientation: "upright",
            rendererTier: "procedural2d",
            panelThemeId: "",
            appearance: "glass",
            color: "#33566d",
            opacity: 0.9,
            iconSize: 36,
            spacing: 6,
            iconShape: "rounded",
            revealZone: 8,
            revealHandle: "edge-strip"
        }
        const additions = overrides || ({})
        for (const key of Object.keys(additions))
            result[key] = additions[key]
        return result
    }

    function entries() {
        return [
            { id: "org.example.one", displayName: "One", active: false },
            { id: "org.example.two", displayName: "Two", active: true },
            {
                id: "org.example.three",
                displayName: "Three",
                active: false,
                minimized: true
            }
        ]
    }

    function chassisThemeDefinition() {
        const packageRoot = Qt.resolvedUrl(
            "../assets/themes/sci-fi-chassis-dark/")
        const sourceRect = { x: 0, y: 0, width: 1200, height: 160 }
        return {
            format: "org.archdock.theme",
            version: 2,
            id: "sci-fi-chassis-dark",
            valid: true,
            loadable: true,
            status: "valid",
            assets: [
                {
                    id: "surface",
                    naturalSize: { width: 1200, height: 160 }
                },
                {
                    id: "glow",
                    naturalSize: { width: 1200, height: 160 }
                },
                {
                    id: "input-mask",
                    naturalSize: { width: 1200, height: 160 }
                }
            ],
            layers: [{
                id: "glow-open",
                asset: "glow",
                role: "glow",
                sourceRect: sourceRect,
                opacity: 1,
                blendMode: "source-over"
            }],
            states: [{ id: "open", layers: ["glow-open"] }],
            slices: [{
                id: "open-horizontal",
                asset: "surface",
                state: "open",
                orientation: "horizontal",
                sourceRect: sourceRect,
                fixedStart: 152,
                fixedEnd: 152,
                centerMode: "stretch"
            }],
            contentRegions: [{
                id: "open-content",
                state: "open",
                orientation: "horizontal",
                shape: "rect",
                rect: { x: 168, y: 36, width: 864, height: 88 },
                baseline: 72
            }],
            inputMasks: [{
                id: "open-input",
                asset: "input-mask",
                state: "open",
                orientation: "horizontal",
                threshold: 0.5
            }],
            effectMargins: { left: 14, top: 12, right: 14, bottom: 14 },
            assetPaths: {
                surface: packageRoot + "assets/surface.svg",
                glow: packageRoot + "assets/glow.svg",
                "input-mask": packageRoot + "masks/input.svg"
            }
        }
    }

    // `parent`: where it is made; by default this test case, which is never
    // shown, so its items read as not visible.
    function createScene(properties, parent) {
        const values = {
            panelDefinition: definition(),
            runtimeState: {
                hovered: false,
                hoveredEntry: 1,
                rendererFallback: ""
            },
            orderedEntries: entries(),
            hostCapabilities: {
                available: true,
                renderer: {
                    effectiveTier: "procedural2d",
                    fallbackApplied: false
                }
            },
            themeDefinition: ({}),
            iconStyleDefinition: ({}),
            animationProfiles: ({ reducedMotion: true }),
            screenBounds: { x: 0, y: 0, width: 1280, height: 720 },
            availableBounds: { x: 0, y: 0, width: 1280, height: 680 }
        }
        const additions = properties || ({})
        for (const key of Object.keys(additions))
            values[key] = additions[key]
        const scene = createTemporaryObject(sceneComponent, parent || testCase, values)
        verify(scene !== null)
        wait(0)
        return scene
    }

    // A window it is seen in, for what is drawn to read as visible.
    function shownParent() {
        const window = createTemporaryObject(motionWindowComponent, testCase)
        verify(waitForRendering(window.contentItem))
        return window.contentItem
    }

    function test_wheelSpinKeepsItsPlaceWhileThePointerStays() {
        // A notch taken holds the wheel at that spot for a second, though
        // what was under it moved on; a pointer that moved, or a pause,
        // gives the wheel back to whatever lies under it.
        const scene = createScene()
        verify(!scene.wheelLatched(Qt.point(100, 40)), "nothing taken yet")
        scene.lastWheelInput = { angleDelta: 120, pixelDelta: 0, at: Date.now(), x: 100, y: 40 }
        verify(scene.wheelLatched(Qt.point(100, 40)), "the same spot")
        verify(scene.wheelLatched(Qt.point(103, 42)), "a hand's tremble")
        verify(!scene.wheelLatched(Qt.point(110, 40)), "a pointer that moved")
        scene.lastWheelInput = { angleDelta: 120, pixelDelta: 0, at: Date.now() - scene.wheelLatchMs - 1, x: 100, y: 40 }
        verify(!scene.wheelLatched(Qt.point(100, 40)), "after a pause")
    }

    function test_deterministicFixedData() {
        const first = createScene()
        const second = createScene()
        compare(JSON.stringify(first.layoutGeometry),
                JSON.stringify(second.layoutGeometry))
        compare(JSON.stringify(first.contentBounds),
                JSON.stringify(second.contentBounds))
        compare(JSON.stringify(first.effectBounds),
                JSON.stringify(second.effectBounds))
        compare(JSON.stringify(first.inputRegion),
                JSON.stringify(second.inputRegion))
        compare(JSON.stringify(first.revealHandle),
                JSON.stringify(second.revealHandle))
        compare(JSON.stringify(first.popupAnchors),
                JSON.stringify(second.popupAnchors))
        for (let index = 0; index < first.entryCount; ++index) {
            compare(JSON.stringify(first.entryGeometryAt(index)),
                    JSON.stringify(second.entryGeometryAt(index)))
        }
    }

    function test_invalidAndMissingThemesUseSafeFallback() {
        const missing = createScene({
            panelDefinition: definition({
                rendererTier: "skinned2d",
                panelThemeId: "missing-theme"
            }),
            hostCapabilities: ({ available: true }),
            themeDefinition: ({})
        })
        compare(missing.effectiveRendererTier, "procedural2d")
        compare(missing.fallbackApplied, true)
        compare(missing.fallbackReason, "theme-unavailable")
        verify(missing.visualPanel !== null)
        compare(missing.visualPanel.rendererReady, true)

        const invalid = createScene({
            panelDefinition: definition({
                rendererTier: "skinned2d",
                panelThemeId: "broken-theme"
            }),
            hostCapabilities: ({ available: true }),
            themeDefinition: ({
                id: "broken-theme",
                valid: false,
                status: "invalid"
            })
        })
        compare(invalid.effectiveRendererTier, "procedural2d")
        compare(invalid.fallbackApplied, true)
        compare(invalid.fallbackReason, "theme-unavailable")

        const incompleteTheme = createScene({
            panelDefinition: definition({
                rendererTier: "skinned2d",
                panelThemeId: "valid-theme"
            }),
            hostCapabilities: ({ available: true }),
            themeDefinition: ({ id: "valid-theme", valid: true })
        })
        compare(incompleteTheme.effectiveRendererTier, "procedural2d")
        compare(incompleteTheme.fallbackApplied, true)
        compare(incompleteTheme.fallbackReason, "theme-contract-invalid")

        const missingLegacyAsset = createScene({
            panelDefinition: definition({
                themeAsset: "file:///missing/arch-dock-theme.svg"
            }),
            themeDefinition: ({})
        })
        compare(missingLegacyAsset.effectiveRendererTier, "procedural2d")
        compare(missingLegacyAsset.fallbackApplied, true)
        compare(missingLegacyAsset.fallbackReason, "theme-unavailable")
    }

    function test_nestedDefinitionContractIsAccepted() {
        const scene = createScene({
            panelDefinition: {
                layout: {
                    pathType: "ring",
                    scale: 1,
                    angle: 0,
                    radius: 90,
                    rows: 2,
                    padding: 10,
                    polygonSides: 6,
                    orientation: "tangent"
                },
                placement: { edge: "right" },
                visibility: { revealZone: 7 },
                presentation: { revealHandle: "bar" },
                surface: {
                    rendererTier: "procedural2d",
                    appearance: "minimal",
                    opacity: 0.8
                },
                iconStyle: { size: 32, spacing: 5, shape: "circle" }
            }
        })
        compare(scene.layoutPath, "ring")
        compare(scene.layoutRadius, 90)
        compare(scene.pathOrientation, "tangent")
        compare(scene.iconSize, 32)
        compare(scene.iconSpacing, 5)
        compare(scene.iconShape, "circle")
        compare(scene.appearance, "minimal")
        compare(scene.revealHandle.edge, "right")
        compare(scene.revealHandle.mode, "bar")
        compare(scene.revealHandle.width, 7)
    }

    function test_procedural2DProducesVisiblePixels() {
        const scene = createScene()
        wait(20)
        const image = grabImage(scene)
        compare(image.width, scene.width)
        compare(image.height, scene.height)
        const first = scene.entryGeometryAt(0)
        const centerX = Math.round(first.position.x + scene.iconSize / 2)
        const centerY = Math.round(first.position.y + scene.iconSize / 2)
        verify(image.alpha(centerX, centerY) > 0,
               "the fixed procedural entry was not rendered")
        const trackGapX = Math.round(
            scene.layoutPadding + scene.iconSize + scene.iconSpacing / 2)
        verify(image.alpha(trackGapX, Math.round(scene.height / 2)) > 0,
               "the procedural panel surface was not rendered")
        verify(scene.visualPanel.rendererReady)
    }

    function test_skinned2DWrapsLayoutInSafeThemeGeometry() {
        const scene = createScene({
            panelDefinition: definition({
                rendererTier: "skinned2d",
                panelThemeId: "sci-fi-chassis-dark",
                color: "#44ddea",
                glowIntensity: 1.35
            }),
            runtimeState: {
                hovered: true,
                hoveredEntry: 1,
                rendererFallback: "",
                presentationState: "open",
                transitionState: "closing",
                presentationProgress: 0.4
            },
            hostCapabilities: {
                available: true,
                renderer: {
                    effectiveTier: "skinned2d",
                    fallbackApplied: false
                }
            },
            themeDefinition: chassisThemeDefinition(),
            animationProfiles: ({ reducedMotion: false })
        })
        tryVerify(function() {
            return scene.effectiveRendererTier === "skinned2d"
        }, 3000)

        compare(scene.fallbackApplied, false)
        compare(scene.fallbackReason, "")
        compare(scene.presentationState, "open")
        compare(scene.contentBounds.width, scene.layoutGeometry.width)
        compare(scene.contentBounds.height, scene.layoutGeometry.height)
        verify(scene.contentBounds.x > 0)
        verify(scene.contentBounds.y > 0)
        verify(scene.width > scene.contentBounds.width)
        verify(scene.height > scene.contentBounds.height)
        compare(scene.visualBounds.width, scene.width)
        compare(scene.visualBounds.height, scene.height)
        verify(scene.effectBounds.width > scene.visualBounds.width)
        verify(scene.effectBounds.height > scene.visualBounds.height)

        const first = scene.entryGeometryAt(0)
        verify(first.position.x >= scene.contentBounds.x)
        verify(first.position.y >= scene.contentBounds.y)
        verify(scene.popupAnchors.entries[0].x >= scene.contentBounds.x)
        verify(scene.contains(Qt.point(scene.width / 2, scene.height / 2)))
        verify(!scene.contains(Qt.point(0, 0)))
        verify(scene.visualPanel.rendererReady)
        compare(scene.visualPanel.hovered, true)
        compare(scene.visualPanel.transitionState, "closing")
        compare(scene.visualPanel.presentationProgress, 0.4)
        compare(scene.visualPanel.tintColor, "#44ddea")
        compare(scene.visualPanel.glowIntensity, 1.35)
        compare(scene.visualPanel.reducedMotion, false)
    }

    // App icons never stand on a blade of light's hilt: a middle hilt parts an
    // edge panel's row; along a bar it takes free room, then the widgets',
    // and parts the icons only in a bar full of them. A hilt at a bar's start
    // is where its menu stands, and its icons start after it.
    function test_iconsStayOffAHilt() {
        const twin = definition({ panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false })
        const edge = createScene({ panelDefinition: twin })
        verify(edge.middleHilt)
        const room = edge.hiltRoomAt(1)
        verify(room > 2 * edge.hiltHalfLength(edge.layoutGeometry.iconSize), room)
        const middles = [0, 1, 2].map(function(index) {
            const entry = edge.entryGeometryAt(index)
            return entry.position.x + edge.layoutGeometry.iconSize / 2
        })
        fuzzyCompare(middles[2] - middles[1], room, 0.01, "two on one side, one on the other")
        verify(middles[1] - middles[0] < room)
        const plain = createScene({ panelDefinition: definition({ panelDecoration: "raptor-hull" }) })
        compare(plain.hiltRoomAt(1), 0)

        const bar = { surfaceSpanBefore: 120, surfaceSpanAfter: 500, surfaceSpanThickness: 76 }
        const along = createScene(Object.assign({ panelDefinition: twin }, bar))
        const half = along.hiltHalfLength(along.iconSize), icons = along.barGroups[0].length
        along.segmentPlaces = { main: 120 }
        tryVerify(function() { return along.barHiltAt >= 0 }, 1000)
        verify(!along.barHiltParts)
        verify(along.barHiltAt - half >= 120 + icons, "after the icons, " + along.barHiltAt)
        // A widget there is given its place while there is room beside it...
        along.barWidgetSpans = [[120 + icons, along.barHiltAt + half + 40]]
        tryVerify(function() { return along.barHiltAt - half >= 120 + icons + 40 }, 1000)
        verify(!along.barHiltParts)
        // ...and stands on the hilt when there is none anywhere, in a bar of
        // a set length.
        along.barSetLength = along.barLength
        along.barWidgetSpans = [[0, 120], [120 + icons, along.barLength]]
        wait(50)
        verify(!along.barHiltParts)
        verify(along.barHiltAt - half >= 120 + icons)
        // Where there is room for them to, its icons part instead: also for
        // the glass round the widgets.
        along.barWidgetSpans = [[0, 120], [120 + icons + 1.9 * half, along.barLength - 1.9 * half]]
        wait(50)
        verify(!along.barHiltParts)
        const glass = along.barGlassRoom + 2
        along.barWidgetSpans = [[0, 120], [120 + icons + 1.9 * half + glass, along.barLength - 1.9 * half - glass]]
        tryVerify(function() { return along.barHiltParts }, 1000)
        along.barWidgetSpans = [[0, 120], [120 + icons, along.barLength]]
        along.barSetLength = 0
        tryVerify(function() { return along.barHiltParts }, 1000, "a bar that fits what it holds grows")
        // Icons from end to end: their row is parted.
        along.surfaceSpanBefore = 10
        along.surfaceSpanAfter = 10
        along.segmentPlaces = { main: 10 }
        tryVerify(function() { return along.barHiltParts }, 1000)
        compare(along.barHiltGroup, "main")

        const one = createScene(Object.assign({ panelDefinition: definition({
            panelDecoration: "plasma-blade-blue", panelDecorationAnimation: false }) }, bar))
        compare(one.barEndCaps.start, 1.55 * one.barWidgetRoom.start)
        compare(one.barEndCaps.end, 2 * one.barWidgetRoom.start)
        tryVerify(function() { return one.barHiltSpan !== null }, 5000)
        compare(one.barHiltSpan[0], 0)
        verify(one.barHiltSpan[1] > 3 * one.barWidgetRoom.start, one.barHiltSpan[1])
        compare(one.hiltRoomAt(1), 0, "its icons are clear of it already")
        // The bar's launcher stands as that end piece, and only the hilt on
        // the bar itself is made for it.
        const half1 = one.barWidgetRoom.start
        // The band starts 4 pixels in from the bar's end, and that with it.
        compare(one.barLauncherPlace.places.length, 1)
        fuzzyCompare(one.barLauncherPlace.places[0], 4 + 0.72 * half1, 0.01)
        fuzzyCompare(one.barLauncherPlace.size, 1.44 * half1, 0.01)
        compare(one.surfaceDecorationChoices.hiltPieces, undefined)
        const plainHilt = one.barHiltSpan[1]
        const menu = { icon: "start-here", button: false }, power = { icon: "system-shutdown", button: true }
        one.hiltPieces = JSON.stringify([menu])
        compare(one.surfaceDecorationChoices.hiltPieces, [menu])
        compare(one.decorationChoices.hiltPieces, undefined)
        compare(one.barEndCaps.start, 1.55 * half1)
        tryVerify(function() { return one.barHiltSpan[1] > plainHilt + 0.4 * half1 }, 5000)
        // The power widget's button is the next piece, the hilt longer by it;
        // the band stays as wide. Those that come out of it are drawn as the
        // hilt is.
        const hilt1 = one.barHiltSpan[1], longer = 1.6 * half1
        one.hiltPieces = JSON.stringify([menu, power])
        fuzzyCompare(one.barLauncherPlace.places[0], 4 + 0.72 * half1, 0.01)
        fuzzyCompare(one.barLauncherPlace.places[1], 4 + 0.72 * half1 + longer, 0.01)
        fuzzyCompare(one.barEndCaps.start, 1.55 * half1 + longer, 0.01)
        tryVerify(function() { return Math.abs(one.barHiltSpan[1] - hilt1 - longer) < 2 }, 5000)
        compare(one.barWidgetRoom.start, half1)
        compare(one.barLauncherPlace.look.decoration, "plasma-blade-blue")
        // (By which the window of their colours draws them in its cells.)
        compare(one.barLauncherPlace.look.size, one.barLauncherPlace.size)
        fuzzyCompare(one.barLauncherPlace.look.halfWidth, half1, 0.01)
        compare(one.barLauncherPlace.look.choices.hiltPieces, undefined)
        one.hiltPieces = JSON.stringify([menu])
        // In the middle of a hilt there, and then no room is kept for it at
        // the bar's start.
        tryVerify(function() { return along.barLauncherPlace !== null }, 5000)
        fuzzyCompare(along.barLauncherPlace.places[0], (along.barHiltSpan[0] + along.barHiltSpan[1]) / 2, 0.01)
        compare(along.barEndCaps.start, 0)
        const parted = along.hiltHalfLength(40)
        along.hiltPieces = JSON.stringify([menu, power])
        fuzzyCompare(along.hiltHalfLength(40) - parted, 0.88 * along.barFit.halfWidth, 0.01, "it grows both ways")
        fuzzyCompare(along.barLauncherPlace.places[1] - along.barLauncherPlace.places[0], 1.76 * along.barWidgetRoom.start, 0.01)
        along.hiltPieces = "[]"
        compare(edge.barLauncherPlace, null, "no bar, no launcher")
        // How light the bar is is not measured on the hilt alone. (Seen through
        // as one with its button, it is drawn only where it is shown.)
        const shown = createTemporaryObject(motionWindowComponent, testCase)
        one.parent = shown.contentItem
        tryVerify(function() { return shown.contentItem.visible && one.visible }, 5000)
        one.measureSurfaceTone()
        tryVerify(function() { return one.surfaceLightness >= 0 }, 5000)
        verify(one.surfaceLightness > 0.42, "a blade of light measured " + one.surfaceLightness)
        one.surfaceLightness = -1
        one.bladesOut = 0
        one.measureSurfaceTone()
        wait(300)
        compare(one.surfaceLightness, -1)
        one.bladesOut = 1
        tryVerify(function() { return one.surfaceLightness > 0.42 }, 5000)
    }

    function row(count) {
        const result = []
        for (let index = 0; index < count; ++index)
            result.push({ id: "org.example.row" + index, displayName: "Row " + index, active: false })
        return result
    }

    // A bar draws a middle hilt the same way whatever stood in it before: its
    // icons parted for one icon too many close up again once that one goes.
    // Where the icons leave no place wide enough, though there is free room
    // on both sides of them, they stay parted, and nothing goes back and
    // forth.
    function test_aBarsIconsCloseUpOnceTheHiltHasRoom() {
        const pitch = 42, eight = 8 * pitch - 6
        const bar = createScene({
            panelDefinition: definition({ panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false }),
            orderedEntries: row(8), surfaceSpanThickness: 76 })
        const half = bar.hiltHalfLength(bar.iconSize), need = 2 * (half + 4)
        let length = eight + need + 10
        // As a bar of a set length lays it out, its icons first.
        bar.barSetLength = length
        bar.surfaceSpanAfter = Qt.binding(function() { return Math.max(0, bar.barSetLength - bar.width) })
        bar.segmentPlaces = { main: 0 }
        tryVerify(function() { return bar.barHiltAt >= eight + half }, 1000)
        verify(!bar.barHiltParts)
        fuzzyCompare(bar.barLength, length, 0.01)
        fuzzyCompare(bar.barGroups[0].length, eight, 0.01)
        for (let round = 0; round < 2; ++round) {
            bar.orderedEntries = row(9)
            tryVerify(function() { return bar.barHiltParts }, 1000, "nine icons leave the hilt no room")
            wait(50)
            verify(bar.barHiltParts)
            bar.orderedEntries = row(8)
            tryVerify(function() { return !bar.barHiltParts && bar.barHiltAt >= eight + half }, 1000,
                      "eight do, in round " + round)
        }
        // So does a longer bar.
        bar.orderedEntries = row(9)
        tryVerify(function() { return bar.barHiltParts }, 1000)
        bar.barSetLength = length + pitch
        tryVerify(function() { return !bar.barHiltParts && bar.barHiltAt >= eight + pitch + half }, 1000)

        // Its icons in the middle, between two spacers.
        length = eight + pitch + 1.5 * need
        bar.barSetLength = length
        bar.segmentPlaces = Qt.binding(function() { return { main: (length - bar.barGroups[0].length) / 2 } })
        tryVerify(function() { return bar.barHiltParts }, 1000)
        wait(100)
        let turns = 0
        bar.barHiltPartsChanged.connect(function() { ++turns })
        bar.orderedEntries = row(8)
        wait(300)
        verify(bar.barHiltParts, "no place on either side is wide enough")
        verify(turns <= 2, "closed up and parted " + turns + " times")
    }

    // The icons a bar's hilt parts stand clear of it on both sides, one more
    // before it than after with an odd number of them, and the bar's place
    // for them holds the hilt too: a single icon has it after itself.
    function test_aPartedGroupStandsClearOfTheHilt() {
        const twin = { panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false }
        const start = 22
        const check = function(bar, count, tag) {
            tryVerify(function() { return bar.barHiltParts && bar.barHiltAt >= 0 }, 1000, tag + ": parted")
            wait(200)
            verify(bar.barHiltParts, tag + ": stays parted")
            const half = bar.hiltHalfLength(bar.iconSize), from = bar.barHiltAt - half, to = bar.barHiltAt + half
            const end = start + bar.barGroups[0].length
            compare(bar.barHiltGroup, bar.barGroups[0].id)
            let before = 0
            for (let index = 0; index < count; ++index) {
                const rect = bar.entryRects[index]
                const near = bar.surfaceSpanBefore + rect.x, far = near + rect.width
                verify(far <= from + 0.5 || near >= to - 0.5, tag + ": icon " + index + " at " + near + " to " + far
                       + " is clear of the hilt at " + from + " to " + to)
                verify(near >= start - 0.5 && far <= end + 0.5, tag + ": icon " + index + " is in its group's place")
                if (far <= from + 0.5) ++before
            }
            compare(before, Math.ceil(count / 2), tag + ": icons before the hilt")
            verify(from >= start && to <= end + 0.5, tag + ": the hilt is in its group's place")
        }
        const bar = createScene({ panelDefinition: definition(twin), orderedEntries: row(9),
            surfaceSpanBefore: 10, surfaceSpanAfter: 10, surfaceSpanThickness: 76, segmentPlaces: { main: start } })
        for (const count of [9, 8, 3, 1]) {
            bar.orderedEntries = row(count)
            check(bar, count, count + " icons")
            // The scene also holds its padding and the empty place after an
            // odd row: a bar ending with its icons is told how much that is.
            fuzzyCompare(bar.barRoomAtEnd, bar.barGroupsStart + (count === 9 || count === 3 ? 42 : 0), 1.01, count + " icons")
        }
        // Holding nothing it has one icon's place in the bar.
        bar.orderedEntries = []
        fuzzyCompare(bar.barGroupsStart + bar.barGroups[0].length + bar.barRoomAtEnd, bar.width, 1.01, "no icon")

        // In a group with a spacing of its own as well.
        const members = row(4).map(function(entry, index) {
            return Object.assign(entry, { segmentId: index < 3 ? "one" : "two" }) })
        const split = createScene({
            panelDefinition: definition(Object.assign({ segments: [
                { id: "one", source: "inherited", order: 0, spacing: 20 },
                { id: "two", source: "inherited", order: 1 }] }, twin)),
            orderedEntries: members, surfaceSpanBefore: 10, surfaceSpanAfter: 10, surfaceSpanThickness: 76 })
        split.segmentPlaces = Qt.binding(function() {
            return { one: start, two: start + split.barGroups[0].length + 6 } })
        check(split, 3, "a segment")
    }

    // With no icon a bar that fits what it holds is as long as the buttons in
    // the look's middle need, and longer it has them in its own middle.
    function test_aBarWithoutIconsHoldsItsButtons() {
        const start = 22
        const bar = createScene({
            panelDefinition: definition({ panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false }), orderedEntries: [],
            hiltPieces: JSON.stringify([{ icon: "start-here", button: false }, { icon: "system-shutdown", button: true }]),
            surfaceSpanBefore: 10, surfaceSpanThickness: 76, segmentPlaces: { main: start } })
        verify(bar.middleHilt)
        const fits = function() { return Math.max(0, 2 * start + bar.barGroups[0].length - 10 - bar.width) }
        const held = function(tag) {
            const half = bar.hiltHalfLength(bar.iconSize * bar.layoutScale)
            tryVerify(function() { return bar.barHiltAt >= half && bar.barHiltAt + half <= bar.barLength }, 2000,
                      tag + ": " + half + " to either side of " + bar.barHiltAt + " in " + bar.barLength)
        }
        bar.surfaceSpanAfter = Qt.binding(fits)
        held("as it comes")
        let turns = 0
        bar.barHiltPartsChanged.connect(function() { ++turns })
        wait(400)
        held("at rest")
        compare(turns, 0, "it stays so")
        bar.barSetLength = 900
        bar.surfaceSpanAfter = 890 - bar.width
        tryVerify(function() { return !bar.barHiltParts && Math.abs(bar.barHiltAt - 450) < 1 }, 2000, "in the middle of a long one")
        wait(200)
        verify(!bar.barHiltParts)
        bar.barSetLength = 0
        bar.surfaceSpanAfter = Qt.binding(fits)
        tryVerify(function() { return bar.barHiltParts }, 2000)
        held("short again")
    }

    Component {
        id: rowLayoutComponent
        Timer { interval: 30 }
    }

    // The bar lays its row out anew a frame after its icons close up. Until
    // then they stand where they did: at the bar's end they leave the room
    // before them only once they have moved back there.
    function test_aBarsIconsAtItsEndCloseUpToo() {
        const nine = 9 * 42 - 6
        const bar = createScene({
            panelDefinition: definition({ panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false }),
            orderedEntries: row(9), surfaceSpanThickness: 76 })
        const half = bar.hiltHalfLength(bar.iconSize), need = 2 * (half + 4)
        bar.surfaceSpanAfter = Qt.binding(function() { return bar.barSetLength - bar.width })
        const layout = createTemporaryObject(rowLayoutComponent, testCase)
        layout.triggered.connect(function() {
            bar.segmentPlaces = { main: bar.barSetLength - bar.barGroups[0].length }
        })
        bar.barGroupsChanged.connect(function() { layout.restart() })
        bar.barLengthChanged.connect(function() { layout.restart() })
        for (let round = 0; round < 2; ++round) {
            bar.barSetLength = nine + need - 2
            tryVerify(function() { return bar.barHiltParts }, 1000, "no room for the hilt")
            wait(200)
            verify(bar.barHiltParts)
            bar.barSetLength = nine + need + 3
            tryVerify(function() { return !bar.barHiltParts && bar.barHiltAt >= half
                && bar.barHiltAt <= need + 3 - half }, 1000, "room before the icons, in round " + round)
            wait(200)
            verify(!bar.barHiltParts, "and they stay whole")
        }
    }

    // A bar that fits its icons is longer by the hilt's gap: that is no room
    // the icons leave, and an icon less does not close them up.
    function test_aFittingBarKeepsItsIconsParted() {
        const bar = createScene({
            panelDefinition: definition({ panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false }),
            orderedEntries: row(9), surfaceSpanBefore: 10, surfaceSpanAfter: 10, surfaceSpanThickness: 76,
            segmentPlaces: { main: 22 } })
        tryVerify(function() { return bar.barHiltParts }, 1000)
        wait(150)
        let turns = 0
        bar.barHiltPartsChanged.connect(function() { ++turns })
        bar.orderedEntries = row(8)
        wait(250)
        bar.orderedEntries = row(9)
        wait(250)
        verify(bar.barHiltParts)
        compare(turns, 0)
    }

    // Icons keep clear of the hilt as it is drawn, however large they are on
    // their panel.
    function test_aHiltsLengthIsAsDrawn() {
        const scene = createScene({ panelDefinition: definition({ panelDecoration: "twin-plasma-blade",
            panelDecorationAnimation: false, iconSize: 52 }), panelThickness: 60 })
        verify(scene.middleHilt)
        fuzzyCompare(scene.hiltHalfLength(52), scene.bladeHilt.mouth * 52 / 1.7, 0.01)
    }

    // On a panel of segments it goes with the pointer too, from the gap it
    // stands in, and through the panel's middle.
    function test_aHiltSlidThroughSegments() {
        const segment = function(id, order) { return { id: id, order: order, source: "custom", background: "inherited",
            corners: "inherited", padding: -1, spacing: -1, presentation: "open", motionProfile: "", entryIds: [] } }
        const entries = row(8).map(function(entry, index) {
            return Object.assign(entry, { segmentId: index < 4 ? "main" : "files" })
        })
        const scene = segmentedEdgeScene("bottom",
            { panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false,
              segments: [segment("main", 0), segment("files", 1)] },
            { orderedEntries: entries, hiltSlidable: true })
        verify(scene.segmentedScene)
        const before = function() {
            const at = scene.segmentLayout.hiltAt
            return scene.segmentLayout.entries.filter(function(entry) { return entry.x < at }).length
        }
        tryVerify(function() { return scene.hiltSlides }, 5000)
        const from = before(), slot = scene.hiltRowSlot
        fuzzyCompare(slot, scene.layoutGeometry.iconSize + scene.layoutGeometry.spacing, 0.01)
        verify(from > 0 && from < 8 && from !== 4)
        scene.holdHilt()
        scene.slideHilt(0.2 * slot, 800)
        compare(before(), from, "it stays until the pointer has gone half a place")
        for (let away = 1 - from; away < 8 - from; ++away) {
            scene.slideHilt(away * slot, 800)
            // Between two segments it stands beside the last icon of the one.
            verify(Math.abs(before() - (from + away)) <= (from + away === 4 ? 1 : 0), from + away)
            verify(scene.hiltSlid.place !== 0.5)
        }
        // Let go between the segments and held again, it goes on from where
        // it stands beside them.
        scene.slideHilt((4 - from) * slot, 800)
        const beside = before()
        verify(beside !== 4)
        scene.dropHilt()
        scene.holdHilt()
        scene.slideHilt(-slot, 800)
        compare(before(), beside - 1)
        scene.dropHilt()
        // In a segment with a spacing of its own it goes along with the
        // pointer as well.
        const wide = segment("main", 0)
        wide.spacing = 48
        const spaced = segmentedEdgeScene("bottom", { panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false,
            segments: [wide] }, { orderedEntries: row(8), hiltSlidable: true })
        tryVerify(function() { return spaced.hiltSlides }, 5000)
        const step = Math.abs(spaced.entryRects[1].x - spaced.entryRects[0].x)
        const at = spaced.segmentLayout.hiltAt
        spaced.holdHilt()
        spaced.slideHilt(2 * step, 1000)
        fuzzyCompare(spaced.segmentLayout.hiltAt - at, 2 * step, 0.5)
    }

    // On a closed panel nothing of its icons can be seen: what moves on them
    // rests, their own motions too, in a blade's hilt as behind a shut clip.
    function test_iconsOfAClosedPanelRest_data() {
        return [{ tag: "blade", look: { collapseMechanism: "collapse-horizontal", panelDecoration: "plasma-blade-blue",
                                         panelDecorationAnimation: false } },
                { tag: "clip", look: { collapseMechanism: "collapse-horizontal" } },
                { tag: "split", look: { collapseMechanism: "split" } }]
    }
    function test_iconsOfAClosedPanelRest(data) {
        const scene = createScene({ panelDefinition: definition(Object.assign({ presentationMode: "collapsed" }, data.look)),
            orderedEntries: row(3), runtimeState: { presentationState: "open" } }, shownParent())
        const entry = function() { return scene.entryItemAt(0) }
        tryVerify(function() { return scene.entriesMoving && entry() && entry().sceneVisible }, 5000)
        scene.runtimeState = { presentationState: "collapsed" }
        tryVerify(function() { return !scene.entriesMoving && !entry().sceneVisible }, 5000)
        verify(scene.entriesAnimatable, "the panel itself is there")
        scene.runtimeState = { presentationState: "open" }
        tryVerify(function() { return scene.entriesMoving && entry().sceneVisible }, 5000)
        // As it begins to close it is told closed for a moment, before its
        // progress starts: no motion begins anew for that.
        if (data.tag === "blade") return
        scene.animationProfiles = { reducedMotion: false }
        let rests = 0
        entry().sceneVisibleChanged.connect(function() { ++rests })
        scene.runtimeState = { presentationState: "collapsed", transitionState: "closing", presentationProgress: -1 }
        scene.runtimeState = { presentationState: "collapsed", transitionState: "closing", presentationProgress: 0 }
        wait(50)
        compare(rests, 0)
        // One made while it rests closed holds still from the start.
        const closed = createScene({ panelDefinition: definition(Object.assign({ presentationMode: "collapsed" }, data.look)),
            orderedEntries: row(3), runtimeState: { presentationState: "collapsed" } }, scene.parent)
        tryVerify(function() { return closed.collapseProgress === 1 && !closed.entriesMoving }, 2000)
    }

    // The viewer slides a hilt by hand: in a row it goes from gap to gap, the
    // icons stepping aside, and rests in the middle again when let go there.
    // Where it is let go is told, and it stays there until the panel's own
    // settings say the same.
    function test_aHiltSlidThroughARow() {
        const twin = function(place) { return definition(Object.assign({
            panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false },
            place === undefined ? ({}) : { panelDecorationHandlePlace: place })) }
        const scene = createScene({ panelDefinition: twin(), orderedEntries: row(5) })
        const told = []
        scene.hiltPlaced.connect(function(place) { told.push(place) })
        const before = function() {
            const x = scene.entryRects.map(function(rect) { return rect.x + rect.width / 2 })
            for (let index = 1; index < x.length; ++index)
                if (x[index] - x[index - 1] > scene.hiltRowSlot + 1) return index
            return -1
        }
        compare(scene.hiltBefore, -1)
        compare(before(), 3, "in the middle, the row's last place left empty")
        scene.holdHilt()
        verify(!scene.hiltHeld, "it slides only where the dock lets it")
        scene.hiltSlidable = true
        tryVerify(function() { return scene.hiltSlides }, 5000)
        const slot = scene.hiltRowSlot
        fuzzyCompare(slot, scene.layoutGeometry.iconSize + scene.layoutGeometry.spacing, 0.01)
        scene.holdHilt()
        verify(scene.hiltHeld)
        scene.slideHilt(-1.4 * slot, 400)
        compare(scene.hiltBefore, 1)
        tryVerify(function() { return before() === 1 }, 1000)
        scene.slideHilt(-20 * slot, 400)
        compare(scene.hiltBefore, 1, "never past the last icon")
        scene.slideHilt(1.5 * slot, 400)
        compare(scene.hiltBefore, 4)
        scene.slideHilt(0.1 * slot, 400)
        compare(scene.hiltBefore, -1, "the middle")
        scene.slideHilt(0.6 * slot, 400)
        compare(scene.hiltBefore, 3)
        compare(told.length, 0, "nothing is told while it is held")
        scene.dropHilt()
        compare(told, ["0.6000"])
        compare(scene.hiltBefore, 3, "it stays where it was let go")
        scene.panelDefinition = twin(0.6)
        compare(scene.hiltSlid, null)
        compare(scene.hiltBefore, 3)
        // Held and let go again without a move: nothing to tell.
        scene.holdHilt()
        scene.dropHilt()
        compare(told.length, 1)
        // The panel would not take it.
        scene.holdHilt()
        scene.slideHilt(-2 * slot, 400)
        compare(scene.hiltBefore, 1)
        scene.dropHilt()
        compare(told.length, 2)
        scene.returnHilt()
        compare(scene.hiltBefore, 3)
        // A row that lost icons keeps its share of them.
        scene.orderedEntries = row(2)
        compare(scene.hiltBefore, 1)
        scene.orderedEntries = row(1)
        compare(scene.hiltBefore, -1)
        // A ring has no gap to slide it to.
        const ring = createScene({ panelDefinition: definition({ panelDecoration: "twin-plasma-blade",
            panelDecorationAnimation: false, layout: "circle", panelDecorationHandlePlace: 0.2 }),
            orderedEntries: row(5), hiltSlidable: true })
        compare(ring.hiltBefore, -1)
        verify(!ring.hiltSlides)
    }

    // What stands at one of the panel's ends goes with the pointer that holds
    // it and rolls on to its place when that lets go; set to the other end it
    // rolls there. Icons make room where it passes.
    function test_theyAreSeenOnTheirWay_data() {
        return [
            { tag: "decoration", own: { panelDecoration: "wizard-emerald", panelDecorationAnimation: false }, skin: false },
            { tag: "skin", own: { rendererTier: "skinned2d", panelThemeId: "sci-fi-chassis-dark", iconSize: 52, layoutPadding: 18 }, skin: true }
        ]
    }
    function test_theyAreSeenOnTheirWay(data) {
        const scene = createScene(Object.assign({
            panelDefinition: definition(data.own), surfaceSpanBefore: 200, surfaceSpanAfter: 500, surfaceSpanThickness: 76, hiltSlidable: true,
            hiltPieces: JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }]),
            animationProfiles: { reducedMotion: false }
        }, data.skin ? { hostCapabilities: { available: true, renderer: { effectiveTier: "skinned2d", fallbackApplied: false } },
                         themeDefinition: chassisThemeDefinition() } : {}), shownParent())
        const told = []
        scene.hiltPlaced.connect(function(place) { told.push(place) })
        tryVerify(function() { return scene.hiltSlides && scene.barLauncherPlace && scene.barLauncherPlace.places.length === 2
            && (data.skin || scene.buttonsDrawn) }, 30000)
        compare(scene.hiltShare, 0)
        compare(scene.hiltPasses.length, 0)
        const length = scene.barLength, travel = scene.barLauncherPlace.places[1] - scene.barLauncherPlace.places[0]
        scene.holdHilt(false)
        scene.slideHilt(0.25 * travel, length)
        fuzzyCompare(scene.hiltShare, 0.25, 0.03)
        compare(scene.hiltSide, "start")
        tryVerify(function() { return scene.hiltPasses.length === 2 && scene.hiltPasses[0].much > 0.9 }, 5000)
        verify(scene.besideHilt(scene.hiltPasses[0].along, 40) < 0.5, "what stands there makes room")
        compare(scene.besideHilt(scene.hiltPasses[0].along + 200, 40), 1)
        // Let go before the middle it goes back.
        scene.dropHilt()
        verify(scene.hiltShare > 0.1)
        tryCompare(scene, "hiltShare", 0, 3000)
        compare(told, [])
        // Past it, on to the other end.
        scene.holdHilt(false)
        scene.slideHilt(0.7 * travel, length)
        fuzzyCompare(scene.hiltShare, 0.7, 0.03)
        compare(scene.hiltSide, "end")
        scene.dropHilt()
        compare(told, ["end"])
        tryCompare(scene, "hiltShare", 1, 3000)
        // Set back in Panel Studio it rolls there too; at rest nothing is left.
        let most = 0, between = 0
        scene.hiltShareChanged.connect(function() {
            most = Math.max(most, scene.hiltShare)
            if (scene.hiltShare > 0.02 && scene.hiltShare < 0.98) ++between
        })
        scene.panelDefinition = definition(Object.assign({ panelDecorationHandleSide: "end" }, data.own))
        compare(scene.hiltShare, 1)
        between = 0
        scene.panelDefinition = definition(data.own)
        tryVerify(function() { return between > 0 }, 5000)
        tryCompare(scene, "hiltShare", 0, 3000)
        tryCompare(scene, "hiltPasses", [], 5000)
        // Another way of going there is shown once, and changes nothing.
        most = 0
        scene.panelDefinition = definition(Object.assign({ panelDecorationSlide: "second" }, data.own))
        tryVerify(function() { return most > 0.999 }, 15000)
        compare(scene.hiltSide, "start")
        tryCompare(scene, "hiltShare", 0, 15000)
        // (Its last few milliseconds.)
        wait(200)
        compare(scene.hiltShare, 0)
        compare(told, ["end"])
        // Not what comes with another look, nor with the panel's saved settings
        // after those it starts with.
        between = 0
        for (const first of [{ panelDecoration: "alien-area" }, { builtInDefaults: true }]) {
            scene.panelDefinition = definition(Object.assign({}, data.own, { panelDecorationHandleSide: "end", panelDecorationSlide: "third" }, first))
            wait(100)
            scene.panelDefinition = definition(data.own)
            wait(300)
            compare(scene.hiltShare, 0)
        }
        compare(between, 0)
        // With reduced motion they are at once where they belong.
        scene.animationProfiles = { reducedMotion: true }
        scene.panelDefinition = definition(Object.assign({ panelDecorationHandleSide: "end" }, data.own))
        compare(scene.hiltShare, 1)
    }

    // Nothing is seen on a blade's hilt on its way, from one end of it to the
    // other, nor where a single one's light is not; its icons change their
    // order while that is in.
    function test_nothingIsSeenOnAPassingHilt_data() {
        return [{ tag: "single", look: "plasma-blade-blue" }, { tag: "along its light", look: "plasma-blade-blue", way: "third" }, { tag: "twin", look: "twin-plasma-blade" }]
    }
    function test_nothingIsSeenOnAPassingHilt(data) {
        const scene = createScene({
            panelDefinition: definition({ panelDecoration: data.look, panelDecorationAnimation: false, iconSize: 40, panelDecorationSlide: data.way || "first" }), orderedEntries: row(6),
            surfaceSpanBefore: 200, surfaceSpanAfter: 500, surfaceSpanThickness: 76, hiltSlidable: true,
            hiltPieces: JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }]),
            animationProfiles: { reducedMotion: false }
        }, shownParent())
        tryVerify(function() { return scene.hiltSlides && scene.barLauncherPlace && scene.visualPanel.baker.blades.length > 0 }, 30000)
        const blades = scene.visualPanel.baker.blades, twin = blades.length === 2
        const long = twin ? Math.abs(blades[0].x - blades[1].x) : blades[0].behind
        verify(long > 60, "a hilt is long: " + long)
        scene.holdHilt(false)
        scene.slideHilt(0.25 * scene.barLength, scene.barLength)
        tryVerify(function() { return scene.hiltPasses.length === 1 && scene.hiltPasses[0].much > 0.99 }, 5000)
        const pass = scene.hiltPasses[0]
        fuzzyCompare(pass.radius, long / 2, 0.01, "it keeps its shape")
        // (None is as large as its icon may be: nothing lies on it.)
        const seen = function(where) {
            const now = scene.hiltPasses[0]
            for (let k = 0; now && k < 6; ++k) {
                const item = findChild(scene, "panel-entry-" + k), at = item.x + item.width / 2 - scene.surfaceBox.x + item.bladeRide.x
                if (item.bladeRide.share > 0.001) verify(Math.abs(at - now.along) >= now.radius + item.bladeRide.share * item.width / 2 - 14, where + " " + k + " lies on it")
            }
        }
        const all = () => [0, 1, 2, 3, 4, 5].map(k => findChild(scene, "panel-entry-" + k).bladeRide.share)
        seen("slid")
        if (!twin) {
            let wrong = 0
            // (A bubble told for the row as it stood lies where that goes.)
            const inset = scene.surfaceLineInset, glassAt = () => scene.glassOnSurface.map(place => place.x - inset)
            scene.barGlassPlaces = [{ x: 500, y: 4, width: 100, height: 40, back: scene.runsBack }]
            compare(glassAt(), [500])
            const turned = scene.runsBack, before = [0, 1, 2, 3, 4, 5].map(k => { const item = findChild(scene, "panel-entry-" + k); return item.x + item.bladeRide.x })
            // The row turns round with nothing of it seen, or with the hilt at
            // the other end, where all of it is in its place either way.
            scene.runsBackChanged.connect(function() {
                Qt.callLater(function() { if (scene.hiltShare < 0.999 && Math.max(...all()) > 0.05) ++wrong })
            })
            const go = function(share) {
                scene.slideHilt(share * (scene.barLength - long), scene.barLength)
                wait(30)
                seen(share)
            }
            // What stands on it is told of the same room all the way, whichever
            // end the picture is made for meanwhile.
            const laid = () => [scene.barHiltSpan, scene.barLength, scene.barWidgetRoom.clearStart, scene.barWidgetRoom.clearEnd, scene.barWidgetRoom.iconStart, scene.barWidgetRoom.iconEnd]
                .concat([0, 5].map(k => findChild(scene, "panel-entry-" + k).x)).toString().split(",").map(Number)
            const same = function(where) { laid().forEach((at, k) => fuzzyCompare(at, first[k], 1.5, where + ": " + laid() + " | " + first)) }
            go(0.3)
            const first = laid()
            for (const share of [0.4, 0.5, 0.6, 0.7, 0.8, 0.9]) {
                go(share)
                if (data.way) same(share)
            }
            if (data.way) {
                tryVerify(function() { return scene.bladeMadeBack }, 5000, "the picture is made for the other end")
                wait(100)
                same("made anew")
                seen("made anew")
            }
            if (data.way) {
                verify(!scene.runsBack)
                scene.slideHilt(2 * scene.barLength, scene.barLength)
                tryCompare(scene, "hiltShare", 1)
            }
            tryVerify(function() { return scene.runsBack !== turned }, 5000)
            compare(glassAt(), [scene.barLength - 600])
            scene.barGlassPlaces = [{ x: 500, y: 4, width: 100, height: 40, back: scene.runsBack }]
            compare(glassAt(), [500])
            wait(700)
            compare(wrong, 0)
            seen("turned")
        }
        scene.dropHilt()
        tryCompare(scene, "hiltPasses", [], 8000)
    }

    // A single blade's hilt goes over to the panel's other end once it is
    // slid past the middle.
    function test_aHiltSlidToTheOtherEnd() {
        const blade = { panelDecoration: "plasma-blade-blue", panelDecorationAnimation: false }
        const scene = createScene({ panelDefinition: definition(blade), orderedEntries: row(5), hiltSlidable: true })
        const told = []
        scene.hiltPlaced.connect(function(place) { told.push(place) })
        tryVerify(function() { return scene.hiltSlides }, 5000)
        const icons = scene.entryRects
        const turned = JSON.stringify(icons.slice().reverse())
        compare(scene.surfaceDecorationChoices.hiltEnd, undefined)
        verify(!scene.runsBack)
        scene.holdHilt()
        scene.slideHilt(120, 300)
        compare(scene.hiltSide, "start")
        scene.slideHilt(160, 300)
        compare(scene.hiltSide, "end")
        compare(scene.surfaceDecorationChoices.hiltEnd, "end")
        compare(scene.decorationChoices.hiltEnd, undefined, "its stands' hilts stay as they are")
        // The panel starts at the hilt: its first icon stands next to that.
        tryVerify(function() { return scene.runsBack }, 5000)
        compare(JSON.stringify(scene.entryRects), turned)
        scene.dropHilt()
        compare(told, ["end"])
        scene.panelDefinition = definition(Object.assign({ panelDecorationHandleSide: "end" }, blade))
        compare(scene.hiltSlid, null)
        compare(scene.hiltSide, "end")
        // (Its way is as long as the panel without the hilt itself.)
        scene.holdHilt()
        const middle = (300 - scene.hiltHeldBack) / 2
        verify(middle > 100 && middle <= 150, middle)
        scene.slideHilt(-(middle - 6), 300)
        compare(scene.hiltSide, "end")
        scene.slideHilt(-(middle + 6), 300)
        compare(scene.hiltSide, "start")
        scene.dropHilt()
        compare(told, ["end", "start"])
        tryVerify(function() { return !scene.runsBack }, 5000)
        compare(JSON.stringify(scene.entryRects), JSON.stringify(icons))
        // A row on a curve has two ends as well; a ring has none, whatever
        // was set before.
        const other = Object.assign({ panelDecorationHandleSide: "end" }, blade)
        for (const layout of ["arc", "semicircle", "ribbon", "circle", "spiral", "grid"]) {
            const path = createScene({ panelDefinition: definition(Object.assign({ layout: layout }, other)),
                                       orderedEntries: row(5) })
            const open = ["arc", "semicircle", "ribbon"].includes(path.layoutPath)
            compare(path.layoutPath, layout)
            compare(path.hiltSide, open ? "end" : "start", layout)
            if (open) tryVerify(function() { return path.runsBack }, 5000, layout)
            else verify(!path.runsBack, layout)
            // Where it has nowhere to go it cannot be taken hold of.
            path.hiltSlidable = true
            if (open) tryVerify(function() { return path.hiltSlides }, 5000, layout)
            else tryVerify(function() { return path.visualPanel && path.visualPanel.rendererReady === true
                                               && !path.hiltSlides }, 5000, layout)
        }
        // A look with no hilt has none to slide.
        const hull = createScene({ panelDefinition: definition({ panelDecoration: "raptor-hull" }), orderedEntries: row(5),
                                   hiltSlidable: true })
        wait(50)
        verify(!hull.hiltSlides)
        compare(hull.surfaceDecorationChoices.hiltEnd, undefined)
    }

    // A bar with its hilt at its end runs from there: what the bar reads of its
    // ends stays counted from the hilt, and the application launcher stands in
    // it where it is drawn.
    function test_aBarRunsFromItsHilt() {
        const bar = function(side) {
            const made = createScene({ panelDefinition: definition({ panelDecoration: "plasma-blade-blue",
                                     panelDecorationAnimation: false, panelDecorationHandleSide: side,
                                     layout: "horizontal", segments: twoSegments() }),
                                 orderedEntries: segmentedEntries(), surfaceSpanThickness: 76,
                                 surfaceSpanBefore: 200,
                                 segmentPlaces: side === "end" ? { main: 700, files: 500 } : { main: 500, files: 700 } })
            made.surfaceSpanAfter = Qt.binding(function() { return 1000 - 200 - made.width })
            return made
        }
        const one = bar("start"), other = bar("end")
        tryVerify(function() { return one.barHiltSpan !== null && other.runsBack && other.barHiltSpan !== null }, 5000)
        verify(!one.runsBack)
        compare(other.barLength, one.barLength)
        compare(JSON.stringify(other.barEndCaps), JSON.stringify(one.barEndCaps))
        fuzzyCompare(other.barLauncherPlace.places[0], other.barLength - one.barLauncherPlace.places[0], 0.01)
        fuzzyCompare(other.barHiltSpan[1], other.barLength, 0.01)
        fuzzyCompare(other.barHiltSpan[1] - other.barHiltSpan[0], one.barHiltSpan[1], 3)
        // The groups in their own order, and each one's first icon last.
        compare(other.barGroups.map(function(group) { return group.id }), ["main", "files"])
        compare(JSON.stringify(other.barGroups), JSON.stringify(one.barGroups))
        const at = other.entryRects.map(function(rect) { return rect.x })
        verify(at[2] < at[1] && at[1] < at[0], JSON.stringify(at))
        const before = one.entryRects.map(function(rect) { return rect.x })
        verify(before[0] < before[1] && before[1] < before[2], JSON.stringify(before))
    }

    // A bar's icons stand after its launcher, whose place its look has once it
    // is drawn round the icons: that comes to rest, the look drawn no more.
    // (Where the icons stand here, this one's arches measure a little higher
    // and lower by turns.)
    function test_aBarsIconsAndButtonsComeToRest() {
        const pieces = JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }])
        const bar = createScene({ panelDefinition: definition({ panelDecorationAnimation: false, panelDecoration: "wizard-emerald", iconSize: 60 }),
                                  orderedEntries: row(6), surfaceSpanThickness: 76, hiltPieces: pieces })
        bar.surfaceSpanBefore = Qt.binding(function() { return bar.barHiltSpan ? 0.45 + bar.barHiltSpan[1] : 60 })
        bar.surfaceSpanAfter = Qt.binding(function() { return 1186 - bar.surfaceSpanBefore - bar.width })
        tryVerify(function() { return bar.buttonsDrawn !== null }, 30000)
        const spy = createTemporaryObject(drawings, testCase, { target: bar.visualPanel.baker })
        let before = -1
        for (let second = 0; second < 4 && spy.count !== before; ++second) {
            before = spy.count
            wait(1000)
        }
        compare(spy.count, before, "drawn again and again")
        for (const end of ["start", "end"]) fuzzyCompare(bar.buttonHolds[end], bar.buttonHoldsDrawn[end], 1.01, end)
    }
    Component { id: drawings; SignalSpy { signalName: "baked" } }

    // A bar's launcher and power button are parts of any decoration it wears:
    // its icons stand between or after them, and they change ends by hand.
    function test_aBarsButtonsAreItsEnds() {
        const pieces = JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }])
        const bar = function(own, held) {
            const made = createScene({ panelDefinition: definition(Object.assign({ panelDecorationAnimation: false }, own)),
                                 orderedEntries: row(6), surfaceSpanThickness: 76, surfaceSpanBefore: 388, hiltSlidable: true,
                                 segmentPlaces: { main: 400 }, hiltPieces: held === undefined ? pieces : held })
            made.surfaceSpanAfter = Qt.binding(function() { return 1000 - 388 - made.width })
            return made
        }
        const ends = bar({ panelDecoration: "wizard-emerald" }), length = 1000, told = []
        ends.hiltPlaced.connect(function(place) { told.push(place) })
        tryVerify(function() { return ends.buttonsDrawn !== null && ends.buttonsDrawn.pieces.length === 2 }, 30000)
        fuzzyCompare(ends.barLength, length, 0.01)
        const place = ends.barLauncherPlace
        verify(place.handle && place.both && !place.conjures)
        verify(place.places[0] > place.size / 2 && place.places[0] < 100, "the launcher at its start: " + place.places[0])
        verify(place.places[1] < length - place.size / 2 && place.places[1] > length - 100, "the button at its end: " + place.places[1])
        verify(ends.barHiltSpan[0] === 0 && ends.barHiltSpan[1] > place.places[0] + place.size / 2, "room for it: " + ends.barHiltSpan)
        verify(ends.barHiltEndSpan[1] === length && ends.barHiltEndSpan[0] < place.places[1] - place.size / 2, "and for the other")
        verify(ends.barWidgetRoom.end >= ends.barHiltEndSpan[1] - ends.barHiltEndSpan[0] - 0.01)
        verify(!ends.runsBack)
        // Slid past the middle they change ends, from whichever was held.
        verify(ends.hiltSlides)
        ends.holdHilt(true)
        ends.slideHilt(-300, length)
        compare(ends.hiltSide, "start")
        ends.slideHilt(-600, length)
        compare(ends.hiltSide, "end")
        ends.dropHilt()
        compare(told, ["end"])
        tryVerify(function() { return ends.barLauncherPlace.places[0] > length - 100 && ends.barLauncherPlace.places[1] < 100 }, 5000)
        verify(!ends.runsBack, "its icons stay as they are")

        // Side by side when asked.
        const beside = bar({ panelDecoration: "wizard-emerald", panelDecorationButtons: "together" })
        tryVerify(function() { return beside.buttonsDrawn !== null }, 30000)
        verify(!beside.barLauncherPlace.both && beside.barHiltEndSpan === null)
        fuzzyCompare(beside.barLauncherPlace.places[1] - beside.barLauncherPlace.places[0], beside.barLauncherPlace.size * 1.05,
                     beside.barLauncherPlace.size * 0.12)
        // The heads of a hull that rises far into the screen are its ends, and no
        // larger beside its icons than any other button.
        const hull = bar({ panelDecoration: "raptor-hull" })
        tryVerify(function() { return hull.buttonsDrawn !== null }, 30000)
        verify(!hull.middleHilt && hull.hiltSlides && hull.barLauncherPlace.both && hull.barHiltEndSpan !== null)
        verify(hull.barLauncherPlace.size <= 1.15 * hull.barFit.icon + 0.01, hull.barLauncherPlace.size)
        // All of them behind a wand's light.
        const wand = bar({ panelDecoration: "knotted-wand" })
        tryVerify(function() { return wand.buttonsDrawn !== null }, 30000)
        verify(wand.barLauncherPlace.conjures && !wand.barLauncherPlace.both)
        compare(wand.barLauncherPlace.places[0], wand.barLauncherPlace.places[1])
        verify(wand.barLauncherPlace.places[0] > length - 100)
        // A bar without either has the look as it is, and a panel no such thing.
        const none = bar({ panelDecoration: "wizard-emerald" }, "[]")
        wait(300)
        compare(none.barHiltSpan, null)
        compare(none.barHiltEndSpan, null)
        compare(JSON.stringify(none.surfaceDecorationChoices), JSON.stringify(none.decorationChoices))
        const panel = createScene({ panelDefinition: definition({ panelDecoration: "wizard-emerald" }), orderedEntries: row(5),
                                    hiltPieces: pieces, hiltSlidable: true })
        wait(50)
        compare(panel.barLauncherPlace, null)
        verify(!panel.hiltSlides)
        compare(JSON.stringify(panel.surfaceDecorationChoices), JSON.stringify(panel.decorationChoices))
    }

    // Until its first picture is made a bar is laid out by how large its buttons
    // will be on it: guessed otherwise, the bar changed its length once more as
    // the picture came.
    function test_aBarsButtonsAreGuessedAsTheyAreDrawn_data() {
        const rows = []
        for (const look of ["oak-branch", "birch-branch", "holo-rail", "alien-core", "carina-nebula", "plasma-conduit", "wizard-emerald", "raptor-hull"])
            for (const edge of ["bottom", "left"]) rows.push({ tag: look + " " + edge, look: look, edge: edge })
        return rows
    }
    function test_aBarsButtonsAreGuessedAsTheyAreDrawn(data) {
        const down = data.edge === "left"
        const bar = createScene({ panelDefinition: definition({ panelDecoration: data.look, panelDecorationAnimation: false, iconSize: 48, layout: down ? "vertical" : "horizontal" }),
            orderedEntries: row(4), surfaceSpanThickness: 90, surfaceSpanBefore: 200, surfaceSpanAfter: 400, screenEdge: data.edge, barVertical: down,
            hiltPieces: JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }]) })
        const guessed = bar.buttonHoldsDrawn
        compare(bar.buttonsDrawn, null)
        tryVerify(function() { return bar.buttonsDrawn !== null }, 30000)
        for (const end of ["start", "end"])
            fuzzyCompare(guessed[end], bar.buttonHoldsDrawn[end], 12, end + ": guessed " + guessed[end] + ", drawn " + bar.buttonHoldsDrawn[end])
    }

    // Among widgets a dock without an icon keeps no room for one, at the bar's
    // end neither.
    function test_aBarOfWidgetsAloneIsAsLongAsTheyAre() {
        const bar = createScene({ panelDefinition: definition({ iconSize: 52 }), orderedEntries: [], surfaceSpanThickness: 60, barEmptyRoom: false })
        compare(bar.barGroups[0].length, 0)
        fuzzyCompare(bar.barRoomAtEnd, bar.width - bar.barGroupsStart, 0.01)
        bar.barEmptyRoom = true
        fuzzyCompare(bar.barRoomAtEnd, bar.width - bar.barGroupsStart - bar.iconSize, 0.01)
    }

    // Along a bar it goes over the free room with the pointer and parts the
    // icons it comes to; the bar keeps its length.
    function test_aHiltSlidAlongABar() {
        const twin = { panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false }
        const bar = createScene({ panelDefinition: definition(twin), orderedEntries: row(6), surfaceSpanThickness: 76,
                                  hiltSlidable: true, barSetLength: 1000 })
        const length = 1000, start = 400
        const told = []
        bar.hiltPlaced.connect(function(place) { told.push(Number(place)) })
        // The scene's own padding lies before its icons.
        bar.surfaceSpanBefore = start - 12
        bar.surfaceSpanAfter = Qt.binding(function() { return length - start + 12 - bar.width })
        bar.segmentPlaces = { main: start }
        const half = bar.hiltHalfLength(bar.iconSize), icons = 6 * 42 - 6
        tryVerify(function() { return bar.barHiltAt >= 0 && bar.hiltSlides }, 5000)
        verify(!bar.barHiltParts)
        const from = bar.barHiltAt
        bar.holdHilt()
        bar.slideHilt(150 - from, length)
        tryVerify(function() { return Math.abs(bar.barHiltAt - 150) < 1 }, 1000)
        verify(!bar.barHiltParts)
        // Over the icons it parts them where it is.
        bar.slideHilt(start + 60 - from, length)
        tryVerify(function() { return bar.barHiltParts }, 1000)
        compare(bar.hiltBefore, 1)
        bar.slideHilt(start + icons - 10 - from, length)
        tryVerify(function() { return bar.barHiltParts && bar.hiltBefore >= 3 }, 1000)
        fuzzyCompare(bar.barLength, length, 0.01)
        // The icons part of it stand clear of it.
        wait(150)
        for (const rect of bar.entryRects) {
            const near = bar.surfaceSpanBefore + rect.x
            verify(near + rect.width <= bar.barHiltAt - half + 0.5 || near >= bar.barHiltAt + half - 0.5,
                   near + " is clear of the hilt at " + bar.barHiltAt)
        }
        // Past them they close up.
        bar.slideHilt(850 - from, length)
        tryVerify(function() { return !bar.barHiltParts && Math.abs(bar.barHiltAt - 850) < 1 }, 1000)
        bar.dropHilt()
        compare(told, [0.85])
        bar.panelDefinition = definition(Object.assign({ panelDecorationHandlePlace: 0.85 }, twin))
        compare(bar.hiltSlid, null)
        wait(150)
        fuzzyCompare(bar.barHiltAt, 850, 1)
        // In the bar's middle it finds its own place again.
        bar.holdHilt()
        bar.slideHilt(-345, length)
        compare(bar.hiltPlace, 0.5)
        bar.dropHilt()
        compare(told, [0.85, 0.5])
        tryVerify(function() { return Math.abs(bar.barHiltAt - from) < 1 }, 1000)
    }

    // Widgets put between the icons of a bar part them: each part is a group
    // the bar gives a place of its own, in the same look, and no icon leaves its
    // segment. Where the row can be parted is half way between two icons.
    function test_aBarsIconsPartRoundWidgets_data() {
        return [{ tag: "flat", more: ({}) }, { tag: "down a side", more: { barVertical: true, screenEdge: "right" }, own: { layout: "vertical" } },
                { tag: "a decoration", more: ({}), own: { panelDecoration: "oak-branch" } }]
    }
    function test_aBarsIconsPartRoundWidgets(data) {
        const bar = createScene(Object.assign({ panelDefinition: definition(data.own || ({})), orderedEntries: row(6), surfaceSpanBefore: 100,
                                                surfaceSpanAfter: 300, surfaceSpanThickness: 76 }, data.more))
        verify(waitForRendering(bar))
        const names = bar.orderedEntries.map(function(entry) { return String(entry.id || entry.appId) })
        const along = function(index) { const rect = bar.entryRects[index]; return bar.barVertical ? rect.y + rect.height / 2 : rect.x + rect.width / 2 }
        compare(bar.barGroups.length, 1)
        const whole = bar.barGroups[0], pitch = along(1) - along(0)
        verify(pitch > 0)
        compare(whole.icons, names)
        compare(whole.borders.length, 5)
        whole.borders.forEach(function(border, k) {
            compare(border.part, "main~" + encodeURIComponent(names[k + 1]))
            fuzzyCompare(border.at, (k + 0.5) * pitch + (whole.length - 5 * pitch) / 2, 0.6)
        })
        const part = whole.borders[2].part
        bar.barCuts = [part, "main~gone"]
        compare(bar.barGroups.map(function(group) { return group.id }), ["main", part])
        compare(bar.barGroups.map(function(group) { return group.icons.length }), [3, 3])
        fuzzyCompare(bar.barGroups[0].length, bar.barGroups[1].length, 0.6)
        const places = { main: 120 }
        places[part] = 420
        bar.segmentPlaces = places
        tryVerify(function() { return Math.abs(along(3) - along(0) - 300) < 1 }, 2000)
        fuzzyCompare(along(2) - along(0), 2 * pitch, 0.6)
        fuzzyCompare(along(5) - along(3), 2 * pitch, 0.6)
        verify(bar.surfaceSpanned)
        compare(bar.orderedEntries.filter(function(entry) { return String(entry.segmentId || "main") !== "main" }).length, 0)
        // Nothing between them any more: one row again.
        bar.barCuts = []
        compare(bar.barGroups.length, 1)
        // Nor is what its one segment is called of any matter to it.
        const segment = { id: "segment-1", order: 0, source: "all", background: "inherited", corners: "inherited" }
        bar.panelDefinition = definition(Object.assign({ segments: [segment] }, data.own || ({})))
        bar.orderedEntries = row(6).map(function(entry) { return Object.assign({ segmentId: "segment-1" }, entry) })
        compare(bar.segmentDefinitions.map(function(one) { return one.id }), ["segment-1"])
        compare(bar.barGroups.map(function(group) { return group.id }), ["main"])
        bar.barCuts = [part]
        compare(bar.barGroups.map(function(group) { return group.id }), ["main", part])
        compare(bar.barSegments, ["main"])
        compare(bar.barRowSegment, "segment-1")
        // Its own name, with a look of its own.
        bar.barCuts = []
        bar.panelDefinition = definition(Object.assign({ segments: [Object.assign({}, segment, { background: "solid", color: "#223344" })] }, data.own || ({})))
        compare(bar.barSegments, bar.barGroups.map(function(group) { return String(group.id) }))
        // On a panel that is no bar there is nothing to part.
        const free = createScene({ panelDefinition: definition(), orderedEntries: row(6), barCuts: [part] })
        verify(!free.segmentedScene)
    }

    // What stands on a bar is longer than its room on the edge: the bar has the
    // icons, and the gaps between them, drawn smaller, and is still told how long
    // they are as set. The bar itself stays as deep.
    function test_aFullBarsIconsAreDrawnSmaller_data() {
        return [{ tag: "flat" }, { tag: "down a side", more: { barVertical: true, screenEdge: "right" }, own: { layout: "vertical" } },
                { tag: "parted", cuts: true }, { tag: "a decoration", own: { panelDecoration: "oak-branch" } },
                { tag: "a blade", own: { panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false } }]
    }
    function test_aFullBarsIconsAreDrawnSmaller(data) {
        const bar = createScene(Object.assign({ panelDefinition: definition(data.own || ({})), orderedEntries: row(12), surfaceSpanBefore: 0,
                                                surfaceSpanAfter: 300, surfaceSpanThickness: 76 }, data.more || ({})))
        if (data.cuts) bar.barCuts = ["main~" + encodeURIComponent(String(bar.orderedEntries[5].id || bar.orderedEntries[5].appId))]
        verify(waitForRendering(bar))
        const sum = function(key) { return bar.barGroups.reduce(function(sum, group) { return sum + group[key] }, 0) }
        const whole = sum("length"), size = bar.layoutGeometry.iconSize, deep = bar.barThicknessWanted
        verify(whole > 0)
        fuzzyCompare(sum("whole"), whole, 0.01)
        for (const fit of [0.6, 0.25]) {
            bar.barLengthFit = fit
            wait(50)
            fuzzyCompare(sum("length"), whole * fit, 1)
            fuzzyCompare(sum("whole"), whole, 1 / fit)
            fuzzyCompare(bar.layoutGeometry.iconSize, size * fit, 0.01)
            for (const rect of bar.entryRects) fuzzyCompare(bar.barVertical ? rect.height : rect.width, size * fit, 0.01)
            compare(bar.barThicknessWanted, deep)
            compare(bar.edgeLengthShort, 0)
        }
        bar.barLengthFit = 1
        wait(50)
        fuzzyCompare(sum("length"), whole, 0.01)
    }

    // A look spans a bar because the bar has a depth, not because of where the
    // scene stands in it: that follows from the icons, whose size is the look's.
    function test_aLookSpansABarByItsDepthAlone() {
        const bar = createScene({ panelDefinition: definition({ panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false }),
                                  orderedEntries: row(6), surfaceSpanBefore: 100, surfaceSpanAfter: 300 })
        verify(!bar.surfaceSpanned)
        bar.surfaceSpanThickness = 76
        verify(bar.surfaceSpanned)
        verify(bar.barFit !== null)
        bar.surfaceSpanBefore = 0
        bar.surfaceSpanAfter = 0
        verify(bar.surfaceSpanned)
    }

    // The panel drawn along an Arch Dock bar keeps the bar's widgets inside
    // it: clear of the flat band's round ends and inside its sides. How
    // light it is drawn is measured from the drawing, for the widgets' text.
    function test_barBandKeepsWidgetsInsideAndMeasuresItsLightness() {
        const bar = { surfaceSpanBefore: 120, surfaceSpanAfter: 200, surfaceSpanThickness: 76 }
        const dark = createScene(Object.assign({
            panelDefinition: definition({ color: "#0b1016", opacity: 1 })
        }, bar))
        verify(dark.surfaceSpanned)
        verify(waitForRendering(dark))
        compare(dark.barWidgetRoom.start, 34)
        compare(dark.barWidgetRoom.end, 34)
        compare(dark.barWidgetRoom.sideStart, 4)
        compare(dark.barWidgetRoom.sideEnd, 4)
        // The dock's own padding keeps its icons clear of a round end.
        compare(dark.barDockRoom.start, 0)
        compare(dark.barDockRoom.end, 0)
        // The round ends are the launcher's and the power button's, whichever
        // stands there, and the hidden-icons button's where neither does.
        compare(dark.barEndCaps.start, 0)
        compare(dark.barEndCaps.end, 68)
        dark.hiltPieces = JSON.stringify([{ icon: "start-here-kde", colour: "", symbolColour: "", button: false }])
        compare(dark.barEndCaps.start, 68)
        compare(dark.barEndCaps.end, 68)
        fuzzyCompare(dark.barLauncherPlace.places[0], 34, 0.01)
        verify(dark.barLauncherPlace.plain)
        dark.hiltPieces = JSON.stringify([{ icon: "start-here-kde", colour: "", symbolColour: "", button: false },
                                          { icon: "system-shutdown", colour: "", symbolColour: "", button: true }])
        compare(dark.barEndCaps.end, 0)
        fuzzyCompare(dark.barLauncherPlace.places[1], dark.barLength - 34, 0.01)
        verify(dark.barWidgetRoom.end >= 68)
        dark.hiltPieces = "[]"
        tryVerify(function() { return dark.surfaceLightness >= 0 }, 5000)
        verify(dark.surfaceLightness < 0.42, "a dark band measured " + dark.surfaceLightness)
        const light = createScene(Object.assign({
            panelDefinition: definition({ color: "#eef3f6", opacity: 1 })
        }, bar))
        tryVerify(function() { return light.surfaceLightness >= 0 }, 5000)
        verify(light.surfaceLightness >= 0.42, "a light band measured " + light.surfaceLightness)
        // Off a bar nothing is kept clear and nothing is measured.
        const free = createScene({ panelDefinition: definition({ color: "#0b1016", opacity: 1 }) })
        compare(free.barWidgetRoom.sideStart, 0)
        compare(free.barEndCaps.start, 0)
        wait(800)
        compare(free.surfaceLightness, -1)
    }

    // A decoration given other colours, or a look another picture, palette or
    // a hologram's light, is measured again: the widgets' text follows it.
    function test_barLightnessFollowsTheLooksOwnColours() {
        const bar = { surfaceSpanBefore: 120, surfaceSpanAfter: 200, surfaceSpanThickness: 76 }
        const decorated = function(main) {
            return definition({ panelDecoration: "starship-hull", panelDecorationAnimation: false,
                                panelDecorationMain: main })
        }
        const scene = createScene(Object.assign({ panelDefinition: decorated("#101010") }, bar))
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker
            && scene.visualPanel.rendererReady }, 30000)
        wait(100)
        scene.surfaceLightness = -1
        scene.measureSurfaceTone()
        tryVerify(function() { return scene.surfaceLightness >= 0 }, 5000)
        const dark = scene.surfaceLightness
        verify(dark < 0.42, "a dark hull measured " + dark)
        scene.panelDefinition = decorated("#f4f4f4")
        tryVerify(function() { return scene.surfaceLightness > dark + 0.15 }, 30000,
                  "a light hull is measured again")
        // While the pictures of a loop come one after another too.
        scene.surfaceLightness = -1
        for (let k = 0; k < 20 && scene.surfaceLightness < 0; ++k) {
            scene.visualPanel.baker.baked()
            wait(100)
        }
        verify(scene.surfaceLightness > dark + 0.15, "measured " + scene.surfaceLightness)

        const plain = createScene(Object.assign({ panelDefinition: definition() }, bar))
        for (const [setting, value] of [["panelPicture", "/nonexistent/other.png"], ["panelPictureDepth", 0.2],
                                        ["panelPictureLevel", 0.9], ["panelPictureContrast", 0.9],
                                        ["panelPictureSmoothing", 0.6], ["panelPictureRise", "dark"],
                                        ["panelLookColour", "green"], ["panelLookBackground", 1],
                                        ["hologramPanel", true], ["hologramPanelColours", "ice"], ["opacity", 0.4]]) {
            plain.panelDefinition = definition()
            const key = plain.surfaceToneKey
            verify(key.length > 0)
            const changed = {}
            changed[setting] = value
            plain.panelDefinition = definition(changed)
            verify(plain.surfaceToneKey !== key, setting + " is measured again")
        }
    }

    function test_barWidgetsStandInsideALeaningDecoration_data() {
        return [{ tag: "bottom", edge: "bottom", outFirst: true }, { tag: "top", edge: "top", outFirst: false },
                { tag: "left", edge: "left", side: true, outFirst: false },
                { tag: "right", edge: "right", side: true, outFirst: true }]
    }

    // The console's band reaches farther into the screen from its line than
    // toward the screen's edge, and the line itself runs nearer that edge: a
    // bar's widgets stand in the band, on every edge.
    function test_barWidgetsStandInsideALeaningDecoration(data) {
        const scene = createScene({
            panelDefinition: definition({ panelDecoration: "starship-console", panelDecorationAnimation: false,
                                          edge: data.side ? "left" : "bottom", screenEdge: data.edge,
                                          layout: data.side ? "vertical" : "horizontal" }),
            surfaceSpanBefore: 120, surfaceSpanAfter: 200, surfaceSpanThickness: 76 })
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker
            && scene.visualPanel.baker.reachOut > 0 }, 30000)
        const baker = scene.visualPanel.baker
        verify(baker.reachOut > baker.reachIn + 3, baker.reachOut + " into the screen, " + baker.reachIn + " out of it")
        // Down a side they are given as much as they can still be read on.
        const room = scene.barWidgetRoom, more = Math.max(0, scene.leastWidgetRoom - baker.reachOut - baker.reachIn) / 2
        verify(scene.leastWidgetRoom >= (data.side ? 30 : 28) && scene.leastWidgetRoom <= (data.side ? 40 : 28), "least " + scene.leastWidgetRoom)
        verify(scene.barFit.toEdge > 3)
        fuzzyCompare(data.outFirst ? room.sideStart : room.sideEnd, 38 + scene.barFit.toEdge - baker.reachOut - more, 0.01)
        fuzzyCompare(data.outFirst ? room.sideEnd : room.sideStart, 38 - scene.barFit.toEdge - baker.reachIn - more, 0.01)
    }

    // The first icon of a bar stands on the panel, not on what its look draws
    // out thin at its end, at either end of the bar.
    function test_theFirstIconStandsOnThePanel_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" }, { tag: "left", edge: "left" }, { tag: "right", edge: "right" }]
    }
    function test_theFirstIconStandsOnThePanel(data) {
        const side = data.edge === "left" || data.edge === "right"
        const room = function(look) {
            const scene = createScene({ panelDefinition: definition({ panelDecoration: look, panelDecorationAnimation: false, edge: data.edge, screenEdge: data.edge,
                                                                      layout: side ? "vertical" : "horizontal" }),
                                        surfaceSpanBefore: 120, surfaceSpanAfter: 600, surfaceSpanThickness: 76 })
            tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0 }, 30000)
            return Object.assign({ half: Number(scene.visualPanel.halfWidth) }, scene.barWidgetRoom)
        }
        const hull = room("raptor-hull"), cruiser = room("star-cruiser-hull")
        for (const own of [hull.iconStart, hull.iconEnd]) fuzzyCompare(own, 4 + 3.15 * hull.half, 0.1 * hull.half)
        // One end of this one is as wide as it gets.
        const ends = [cruiser.iconStart, cruiser.iconEnd].sort(function(a, b) { return a - b })
        verify(ends[0] < 4 + 0.6 * cruiser.half && ends[1] > 4 + 2.4 * cruiser.half, ends)
        compare(room("starship-console").iconStart, 0)
    }

    // On an upright bar a clock's date goes from side to side of its bubble:
    // one that comes to a point keeps more room there than on a lying bar.
    function test_aPointedBubbleHoldsADateOnAnUprightBar() {
        const room = function(side, shape) {
            const scene = createScene({ panelDefinition: definition({ panelDecoration: "raptor-hull", panelDecorationAnimation: false, barGlassShape: shape,
                                                                      edge: side ? "left" : "bottom", layout: side ? "vertical" : "horizontal" }),
                                        surfaceSpanBefore: 120, surfaceSpanAfter: 600, surfaceSpanThickness: 76 })
            tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0 }, 30000)
            return scene.barGlassRoom
        }
        compare(room(false, "panel"), 10)
        const upright = room(true, "panel")
        verify(upright > 12 && upright < 20, upright)
        // (Round ends leave a date's corners a little less room than square ones.)
        const round = room(true, "round")
        verify(round >= 8 && round < 14, round)
    }

    // Nor are they larger beside its icons on a look much wider than those are.
    function test_barWidgetsAreAsLargeAsItsIcons_data() {
        const rows = []
        for (const look of ["starship-biomech", "driftwood", "carina-nebula", "white-gold-tiara", "starship-hull"])
            for (const edge of ["bottom", "right"]) rows.push({ tag: edge + " " + look, look: look, edge: edge })
        return rows
    }
    function test_barWidgetsAreAsLargeAsItsIcons(data) {
        const side = data.edge === "right"
        const scene = createScene({ panelDefinition: definition({ panelDecoration: data.look, panelDecorationAnimation: false, iconSize: 48, edge: data.edge,
                                                                  screenEdge: data.edge, layout: side ? "vertical" : "horizontal" }),
                                    orderedEntries: row(5), surfaceSpanBefore: 60, surfaceSpanAfter: 600, surfaceSpanThickness: 64, barHasWidgets: true })
        const thick = Math.max(64, Math.min(scene.barThicknessWanted, side ? 135 : 120)), least = side ? 40 : 28
        scene.surfaceSpanThickness = thick
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0 }, 30000)
        const room = scene.barWidgetRoom, high = thick - room.sideStart - room.sideEnd
        verify(high >= least && high <= Math.max(least + 9, 1.1 * scene.barFit.icon) + 0.01, "widgets " + high + " high beside icons of " + scene.barFit.icon)
        verify(room.air >= 0 && room.air <= Math.min(room.sideStart, room.sideEnd) + 0.01, "air " + room.air)
    }

    function test_barWidgetsStandInsideTheBandItself_data() {
        return [{ tag: "arches over the icons, curls at the ends", look: "wizard-emerald", from: 24, to: 34 },
                { tag: "spires", look: "gothic-cathedral", from: 26, to: 36 },
                { tag: "a hull that rises over the icons", look: "royal-crown", from: 34, to: 46 },
                { tag: "a plain band, inside the line round it", look: "alien-pods-white", from: 28, to: 31 },
                { tag: "a branch, too thin to read on", look: "oak-branch", from: 26, to: 28 },
                { tag: "a blade", look: "plasma-blade-blue", from: 24, to: 28 }]
    }
    // A bar's widgets are no higher than the band they stand on, however far
    // its look rises elsewhere.
    function test_barWidgetsStandInsideTheBandItself(data) {
        const scene = createScene({ panelDefinition: definition({ panelDecoration: data.look, panelDecorationAnimation: false }),
                                    orderedEntries: row(5), surfaceSpanBefore: 60, surfaceSpanAfter: 600, surfaceSpanThickness: 76 })
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0 }, 30000)
        const room = scene.barWidgetRoom, high = 76 - room.sideStart - room.sideEnd
        verify(high >= data.from - 0.01 && high <= data.to + 0.01, "widgets " + high + " high")
    }

    function test_aBarsIconsStandInsideItsLook_data() {
        const rows = []
        for (const own of [{ look: "wizard-emerald", least: 38 }, { look: "royal-crown", least: 44 }, { look: "starship-console", least: 38 },
                           { look: "crimson-gold-banner", least: 44 }, { look: "alien-pods-white", least: 52 }])
            for (const edge of ["bottom", "top", "left", "right"])
                rows.push(Object.assign({ tag: own.look + " " + edge, edge: edge }, own))
        return rows
    }
    // They are as large as was set where they fit, and no smaller than they
    // have to be; the look is drawn as large as the bar holds, its line beside
    // the bar's middle where it rises farther one way.
    function test_aBarsIconsStandInsideItsLook(data) {
        const side = data.edge === "left" || data.edge === "right", thick = 76
        const scene = createScene({ panelDefinition: definition({ panelDecoration: data.look, panelDecorationAnimation: false, iconSize: 52,
                                        edge: data.edge, screenEdge: data.edge, layout: side ? "vertical" : "horizontal" }),
                                    orderedEntries: row(5), surfaceSpanBefore: 60, surfaceSpanAfter: 600, surfaceSpanThickness: thick,
                                    barVertical: side })
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0 }, 30000)
        const surface = scene.visualPanel, box = scene.surfaceBox, half = surface.baker.drawnHalfWidth, rect = scene.entryRects[1]
        // From the screen's edge into the screen, the bar's own box round 0.
        const into = { bottom: -1, top: 1, left: 1, right: -1 }[data.edge]
        const middle = side ? box.x + box.width / 2 : box.y + box.height / 2
        const at = into * ((side ? rect.x + rect.width / 2 : rect.y + rect.height / 2) - middle), size = side ? rect.width : rect.height
        const point = surface.decorationPath.points[0], line = into * ((side ? point.x + box.x : point.y + box.y) - middle)
        verify(size >= data.least && size <= 52, "icon " + size)
        verify(Math.abs(at) + size / 2 <= thick / 2, "in the bar: " + at)
        fuzzyCompare(half, scene.barFit.halfWidth, 0.02 * half, "drawn as wide as was reckoned")
        verify(line + surface.baker.designedOut * half <= thick / 2 - 3.5 && surface.baker.designedIn * half - line <= thick / 2 - 3.5,
               "the look in the bar, its line at " + line)
        // Inside the outline over its middle and over its corners.
        const contour = DecorationCatalogue.decoration(data.look).contour
        for (const off of [0, 0.3, 0.6]) for (const way of [1, -1]) {
            const edges = ContourFrames.edgesAt(contour, 1500 + way * off * size / 2, null, 3000, false, [1500], half, true)
            verify(at + size / 2 <= line + edges.outer * half + 0.6, off + ": " + (at + size / 2) + " past " + (line + edges.outer * half))
            verify(at - size / 2 >= line - edges.inner * half - 0.6, off + ": " + (at - size / 2) + " past " + (line - edges.inner * half))
        }
        // In the middle of the arch or tooth it has to itself, the first of
        // them whole too.
        const over = ContourFrames.edgesAt(contour, 1500, null, 3000, false, [1500], half, true), bay = DecorationReach.reaches[data.look][4]
        if (bay > 0) {
            verify(Math.abs(at - line - (over.outer - over.inner) / 2 * half) <= 0.21 * half + 0.6, "in its middle: " + (at - line))
            for (const end of ["Start", "End"])
                verify(scene.barWidgetRoom["icon" + end] + size / 2 >= scene.barWidgetRoom["clear" + end] + bay * half - 0.6, end)
        } else compare(scene.barWidgetRoom.iconStart, 0)
        // Its widgets stand on the same band.
        const room = scene.barWidgetRoom, first = data.edge === "bottom" || data.edge === "right"
        verify((first ? room.sideEnd : room.sideStart) >= thick / 2 + line - surface.baker.designedIn * half - 0.6)
        verify(thick - (first ? room.sideStart : room.sideEnd) <= thick / 2 + line + surface.baker.designedOut * half + 0.6)
    }
    function test_iconsHangBesideABranch_data() {
        const rows = []
        for (const look of ["oak-branch", "twisted-vine", "old-oak-trunk", "enchanted-moss"])
            for (const edge of ["bottom", "top", "left", "right"]) rows.push({ tag: look + " " + edge, look: look, edge: edge })
        return rows
    }
    // Beside a branch or a vine, on the side away from the screen's edge, and
    // in the bar, which is made deep enough for its widgets inside the wood.
    function test_iconsHangBesideABranch(data) {
        const side = data.edge === "left" || data.edge === "right"
        const scene = createScene({ panelDefinition: definition({ panelDecoration: data.look, panelDecorationAnimation: false, iconSize: 48,
                                        edge: data.edge, screenEdge: data.edge, layout: side ? "vertical" : "horizontal" }),
                                    orderedEntries: row(5), surfaceSpanBefore: 60, surfaceSpanAfter: 600, surfaceSpanThickness: 70,
                                    barVertical: side, barHasWidgets: true })
        verify(scene.barHolds > 0)
        verify(scene.barThicknessWanted > 90, "the bar is to be " + scene.barThicknessWanted)
        // (Without widgets too: its wood is to be as thick as what hangs from it asks.)
        scene.barHasWidgets = false
        verify(scene.barThicknessWanted > 1.9 * 48, "and " + scene.barThicknessWanted + " without widgets")
        verify(scene.barForm.full && scene.barFit.hung)
        scene.barHasWidgets = true
        const thick = Math.min(side ? 135 : 120, scene.barThicknessWanted)
        scene.surfaceSpanThickness = thick
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0
                                      && Math.abs(scene.visualPanel.baker.drawnHalfWidth - scene.barFit.halfWidth) < 0.02 * scene.barFit.halfWidth }, 30000)
        const surface = scene.visualPanel, box = scene.surfaceBox, half = surface.baker.drawnHalfWidth, rect = scene.entryRects[1]
        // From the screen's edge into the screen, the bar's own box round 0.
        const into = { bottom: -1, top: 1, left: 1, right: -1 }[data.edge]
        const middle = side ? box.x + box.width / 2 : box.y + box.height / 2
        const at = into * ((side ? rect.x + rect.width / 2 : rect.y + rect.height / 2) - middle), size = side ? rect.width : rect.height
        const point = surface.decorationPath.points[0], line = into * ((side ? point.x + box.x : point.y + box.y) - middle)
        const wood = DecorationReach.hanging[data.look]
        verify(size >= 0.84 * 48 && size <= 48, "icon " + size)
        verify(at + size / 2 <= thick / 2 - 3, "in the bar: " + (at + size / 2) + " of " + thick / 2)
        verify(at - size / 2 >= line + wood[2] * half, "clear of the wood: " + (at - size / 2) + " over " + (line + wood[2] * half))
        verify(line - wood[1] * half >= -thick / 2 + 3, "the wood in the bar")
        // Its widgets stand in the wood, not beside it.
        const room = scene.barWidgetRoom, first = data.edge === "bottom" || data.edge === "right"
        const low = (first ? room.sideEnd : room.sideStart) - thick / 2, high = thick / 2 - (first ? room.sideStart : room.sideEnd)
        verify(low >= line - wood[1] * half - 0.6 && high <= line + wood[2] * half + 0.6, low + " to " + high)
        verify(high - low >= (side ? 40 : 24) - 0.6, "widgets " + (high - low))
    }
    // A bar's look made wider (Studio's Body width): the bar is to grow for it,
    // and in one that has, the look is as many times as wide while the icons and
    // the room of the widgets stay as they are; on a bar that does not grow for
    // what is on it too. Not without a look.
    function test_aBarsBodyMadeWider_data() {
        const rows = []
        for (const look of ["castle-battlement", "golden-throne", "oak-branch", "wizard-emerald", "bamboo-grove", "plasma-blade-red"])
            for (const edge of ["bottom", "right"]) rows.push({ tag: look + " " + edge, look: look, edge: edge })
        return rows
    }
    function test_aBarsBodyMadeWider(data) {
        const side = data.edge === "right", most = side ? 135 : 120, set = 70
        const made = function(own, icons) {
            const scene = createScene({ panelDefinition: definition(Object.assign({ panelDecoration: data.look, panelDecorationAnimation: false, iconSize: 48,
                                            edge: data.edge, screenEdge: data.edge, layout: side ? "vertical" : "horizontal" }, own)),
                                        orderedEntries: row(4), surfaceSpanBefore: 60, surfaceSpanAfter: 600, barSetThickness: set, surfaceSpanThickness: set,
                                        barVertical: side, barHasWidgets: true })
            const wider = scene.barBodyWidth
            scene.surfaceSpanThickness = Math.max(set, Math.min(scene.barThicknessWanted, most * wider))
            if (own.panelDecoration !== "")
                tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0
                                              && Math.abs(scene.visualPanel.baker.drawnHalfWidth - scene.barFit.halfWidth) < 0.03 * scene.barFit.halfWidth }, 30000)
            return scene
        }
        const measure = function(scene) {
            const room = scene.barWidgetRoom, rect = scene.entryRects[1]
            return { icon: side ? rect.width : rect.height, room: scene.surfaceSpanThickness - room.sideStart - room.sideEnd, air: room.air,
                     half: scene.visualPanel.baker.drawnHalfWidth }
        }
        for (const [grows, times] of [[true, 1.5], [true, 2], [false, 1.5]]) {
            const usual = made({ barGrows: grows }), was = measure(usual)
            compare(usual.barWiderBy, 1)
            compare(usual.barBandWider, 0)
            const wide = made({ barBodyWidth: times, barGrows: grows }), now = measure(wide), told = times + (grows ? ": " : ", not growing: ")
            fuzzyCompare(wide.barWiderBy, times, 0.03 * times, told + "as many times as wide")
            fuzzyCompare(now.half, times * was.half, 0.04 * times * was.half, told + "and drawn so")
            // (A thin blade has the room for it already.)
            verify(wide.barThicknessWanted > 1.3 * now.half, told + "the bar is to be " + wide.barThicknessWanted)
            verify(wide.surfaceSpanThickness > usual.surfaceSpanThickness + 10 || data.look === "plasma-blade-red", told + "the bar has grown")
            fuzzyCompare(now.icon, was.icon, 1.01, told + "the icons")
            fuzzyCompare(now.room, was.room, 2.01, told + "the widgets' room")
            // (Where the band had been narrower than they are, their bubbles
            // stand in it now, not over its edges.)
            if (grows) fuzzyCompare(now.air, was.air, 1.01, told + "the bubbles' room")
        }
        const plain = made({ barBodyWidth: 2, panelDecoration: "" })
        compare(plain.barBodyWidth, 1)
        compare(plain.barWiderBy, 1)
    }
    // A blade's launcher and power button are as large as the blade is made
    // wide: twice as large on one twice as wide.
    function test_aWiderBladesButtonsGrowWithIt_data() {
        return ["plasma-blade-red", "twin-plasma-blade"].map(function(look) { return { tag: look } })
    }
    function test_aWiderBladesButtonsGrowWithIt(data) {
        const sizes = [1, 2].map(function(times) {
            const scene = createScene({ panelDefinition: definition({ panelDecoration: data.tag, panelDecorationAnimation: false, iconSize: 48, edge: "bottom",
                                                                      screenEdge: "bottom", barBodyWidth: times }),
                                        orderedEntries: row(4), surfaceSpanBefore: 60, surfaceSpanAfter: 600, barSetThickness: 44, surfaceSpanThickness: 44,
                                        barHasWidgets: true, hiltPieces: JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }]) })
            scene.surfaceSpanThickness = Math.max(44, scene.barThicknessWanted)
            tryVerify(function() { return scene.barLauncherPlace && scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.buttonPictures.length === 2
                                          && Math.abs(scene.visualPanel.baker.drawnHalfWidth - scene.barFit.halfWidth) < 0.03 * scene.barFit.halfWidth }, 30000)
            fuzzyCompare(findChild(scene, "panel-decoration-buttons").size, scene.barLauncherPlace.size, 1)
            return scene.barLauncherPlace.size
        })
        fuzzyCompare(sizes[1], 2 * sizes[0], 1)
    }
    // Its relief and thickness are told to the look on a bar alone.
    function test_aBarsLookInDepth() {
        const own = { panelDecoration: "castle-battlement", panelDecorationAnimation: false, barRelief: 0, barBodyThickness: 1.6 }
        const bar = createScene({ panelDefinition: definition(own), orderedEntries: row(3), surfaceSpanBefore: 60, surfaceSpanAfter: 300, surfaceSpanThickness: 76 })
        compare(bar.decorationChoices.relief, 0)
        compare(bar.decorationChoices.thickness, 1.6)
        bar.panelDefinition = definition(Object.assign({}, own, { barRelief: 1, barBodyThickness: 9 }))
        compare(bar.decorationChoices.relief, undefined)
        compare(bar.decorationChoices.thickness, 2)
        const free = createScene({ panelDefinition: definition(own), orderedEntries: row(3) })
        compare(free.decorationChoices.relief, undefined)
        compare(free.decorationChoices.thickness, undefined)
    }
    // One the pointer comes onto swings by the twig it hangs from, the way the
    // pointer went, and settles while that rests on it; where the pointer finds
    // it does not move.
    function test_aHangingIconSwings_data() {
        return ["bottom", "left"].map(function(edge) { return { tag: edge, edge: edge } })
    }
    function test_aHangingIconSwings(data) {
        const side = data.edge === "left", worn = function(more) {
            return definition(Object.assign({ panelDecoration: "oak-branch", panelDecorationAnimation: false, iconSize: 48, animationSpeed: 3, iconAnimation: "scale",
                                              edge: data.edge, screenEdge: data.edge, layout: side ? "vertical" : "horizontal" }, more))
        }
        const pointed = function(k, more) { return Object.assign({ hovered: k >= 0, hoveredEntry: k, rendererFallback: "" }, more) }
        const scene = createScene({ panelDefinition: worn(), orderedEntries: row(5), surfaceSpanBefore: 60, surfaceSpanAfter: 600, surfaceSpanThickness: 110,
                                    barVertical: side, runtimeState: pointed(-1), animationProfiles: { reducedMotion: false } })
        tryVerify(function() { return scene.iconsSwing }, 5000)
        const icon = function(k) { return scene.entryItemAt(k) }
        const foot = function(k) { const own = icon(k).delegateItem; return own.mapToItem(scene, own.width / 2, own.height) }
        const top = function(k) { const own = icon(k).delegateItem; return own.mapToItem(scene, own.width / 2, 0) }
        const all = [0, 1, 2, 3, 4], still = function() { return all.every(function(k) { return icon(k).swung === 0 }) }
        verify(still())
        const place = [top(1), foot(1), icon(1).mapToItem(scene, 0, 0)]
        let least = 0, most = 0, off = 0, others = 0
        icon(1).swungChanged.connect(function() {
            least = Math.min(least, icon(1).swung)
            most = Math.max(most, icon(1).swung)
            off = Math.max(off, Math.abs(top(1).x - place[0].x) + Math.abs(top(1).y - place[0].y), Math.abs(icon(1).mapToItem(scene, 0, 0).x - place[2].x))
            others = Math.max(others, Math.abs(icon(0).swung) + Math.abs(icon(2).swung))
        })
        scene.runtimeState = pointed(1)
        tryVerify(function() { return Math.abs(icon(1).swung) > 6 }, 2000)
        verify(Math.abs(foot(1).x - place[1].x) > 4, "its foot goes aside")
        tryVerify(still, 8000, "it settles with the pointer on it")
        verify(least < -4 && most > 4 && least > -16 && most < 16, "to both sides: " + [least, most])
        verify(off < 0.01, "it hangs where it hung")
        compare(others, 0)
        fuzzyCompare(foot(1).x, place[1].x, 0.001)
        // On to the next one: that swings the same way first, and back again.
        if (!side) for (const step of [[2, -1], [3, -1], [2, 1]]) {
            scene.runtimeState = pointed(step[0])
            tryVerify(function() { return Math.abs(icon(step[0]).swung) > 2 }, 2000)
            compare(Math.sign(icon(step[0]).swung), step[1])
            tryVerify(still, 8000)
        }
        // Not where the icons are not to move, not while the panel is edited or
        // its hilt is held, and not on a look its icons stand on.
        const rests = function(why) {
            scene.runtimeState = Object.assign({}, scene.runtimeState, { hoveredEntry: -1 })
            scene.runtimeState = Object.assign({}, scene.runtimeState, { hoveredEntry: 3 })
            wait(80)
            verify(still(), why)
            scene.runtimeState = pointed(-1)
        }
        scene.runtimeState = pointed(-1, { editMode: true })
        rests("edited")
        scene.hiltHeld = true
        verify(!icon(1).sceneInputEnabled, "the pointer holds the hilt")
        verify(icon(1).sceneRevealed, "it is there as before: nothing appears as the hilt is let go of")
        rests("held")
        scene.hiltHeld = false
        verify(icon(1).sceneInputEnabled)
        scene.panelDefinition = worn({ iconAnimation: "none" })
        rests("no animation")
        scene.panelDefinition = worn({ panelDecoration: "wizard-emerald" })
        rests("another look")
        scene.panelDefinition = worn()
        scene.animationProfiles = { reducedMotion: true }
        rests("reduced motion")
    }
    // On a bar that is not to grow the clock keeps its room on a branch at the
    // screen's edge, and its glass is not cut off there.
    function test_widgetsOnABranchThatDoesNotGrow_data() {
        const rows = []
        for (const look of ["oak-branch", "twisted-vine"]) for (const thick of [48, 76]) rows.push({ tag: look + " " + thick, look: look, thick: thick })
        return rows
    }
    function test_widgetsOnABranchThatDoesNotGrow(data) {
        const scene = createScene({ panelDefinition: definition({ panelDecoration: data.look, panelDecorationAnimation: false, iconSize: 48, barGrows: false }),
                                    orderedEntries: row(5), surfaceSpanBefore: 60, surfaceSpanAfter: 600, surfaceSpanThickness: data.thick, barHasWidgets: true })
        compare(scene.barThicknessWanted, 0)
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.reachOut > 0 }, 30000)
        const room = scene.barWidgetRoom, high = data.thick - room.sideStart - room.sideEnd
        verify(high >= 28 - 0.01, "room " + high)
        verify(room.air >= 0 && room.air <= Math.min(room.sideStart, room.sideEnd) + 0.001, "air " + room.air + " of " + [room.sideStart, room.sideEnd])
    }
    // What is meant to be thinner than its icons leaves them as they are.
    function test_iconsOnAThinLookKeepTheirSize_data() {
        return [{ tag: "knotted-wand" }, { tag: "racing-broom" }, { tag: "plasma-blade-blue" }]
    }
    function test_iconsOnAThinLookKeepTheirSize(data) {
        const scene = createScene({ panelDefinition: definition({ panelDecoration: data.tag, panelDecorationAnimation: false, iconSize: 52 }),
                                    orderedEntries: row(5), surfaceSpanBefore: 60, surfaceSpanAfter: 600, surfaceSpanThickness: 76 })
        compare(scene.entryRects[1].height, 52)
        compare(scene.lookIconFit, 1)
    }

    // Its band comes to a point beside the button at its end: the widgets end
    // where it is as wide as they are high.
    function test_barWidgetsEndBeforeAPointedEnd() {
        const pieces = JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }])
        const bar = function(look, buttons, side) {
            const made = createScene({ panelDefinition: definition({ panelDecoration: look, panelDecorationAnimation: false,
                                                                     panelDecorationHandleSide: side || "start" }),
                                       orderedEntries: row(5), surfaceSpanBefore: 100, surfaceSpanAfter: 600, surfaceSpanThickness: 76,
                                       hiltPieces: buttons })
            tryVerify(function() { return made.visualPanel && made.visualPanel.baker && made.visualPanel.baker.reachOut > 0 }, 30000)
            return made
        }
        const held = bar("wizard-emerald", pieces), half = held.visualPanel.baker.drawnHalfWidth
        for (const end of ["clearStart", "clearEnd"])
            fuzzyCompare(held.barWidgetRoom[end], held.buttonHolds.end + (1.6 - 0.3) * half, 0.25 * half, end)
        const plain = bar("wizard-emerald", "[]")
        verify(plain.barWidgetRoom.clearEnd > 1.6 * half && plain.barWidgetRoom.clearEnd < 3.2 * half, plain.barWidgetRoom.clearEnd)
        // One cut off square is as wide right from its end, and on a broom they
        // may stand on the bristles.
        for (const look of ["bamboo-grove", "racing-broom"]) verify(bar(look, "[]").barWidgetRoom.clearEnd < 10, look)
        // With its buttons that broom ends in its handle's cap at one end or
        // the other: nothing stands on it, the tray's own button neither.
        for (const side of ["start", "end"]) {
            const broom = bar("racing-broom", pieces, side), cap = side === "start" ? "Start" : "End", other = side === "start" ? "End" : "Start"
            const room = broom.barWidgetRoom, half = broom.visualPanel.baker.drawnHalfWidth
            verify(room["clear" + cap] > 1.15 * half && room["clear" + cap] < 3.4 * half, side + ": " + room["clear" + cap])
            verify(room["clear" + other] < 10, side + ": " + room["clear" + other])
            verify(room.end > 1.15 * half, side + ": " + room.end)
            compare(broom.barEndCaps.end, 0)
        }
        // A blade's hilt is where the bar's row starts, at whichever end: what
        // stands at the other stands right at that.
        const lit = bar("plasma-blade-blue", pieces, "start"), one = lit.barWidgetRoom, other = bar("plasma-blade-blue", pieces, "end").barWidgetRoom
        // What stands next to it starts where its hilt ends.
        fuzzyCompare(one.clearStart, lit.barHiltSpan[1], 2)
        for (const end of ["clearStart", "clearEnd"]) fuzzyCompare(other[end], one[end], 1, end)
        verify(one.clearEnd < one.clearStart / 2, JSON.stringify(one))
    }

    // A Plasma-held edge panel draws its look as the panel itself, as a bar
    // does: a band as deep as the panel but for a little room at its sides,
    // its line from one end of the dock to the other between its round ends'
    // middles - not only between the end icons' middles, which hid its ends.
    function test_plasmaEdgePanelBandRunsTheWholePanel() {
        const scene = createScene({ panelDefinition: definition({}), panelThickness: 44 })
        verify(scene.edgePanelBand)
        verify(!scene.surfaceSpanned)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        compare(Number(surface.geometry.bandWidth), 36)
        const points = surface.surfacePath.points
        fuzzyCompare(points[0].x, 18, 0.01)
        fuzzyCompare(points[points.length - 1].x, surface.width - 18, 0.01)
        // Elsewhere the look keeps its own line, from the first icon's middle.
        const plain = createScene({ panelDefinition: definition({}) })
        verify(!plain.edgePanelBand)
        verify(plain.visualPanel.surfacePath.points[0].x > 18)
    }

    function test_edgePanelSetToALengthRunsItsLookAlongIt_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "left", edge: "left" }]
    }

    // A Plasma-held edge panel set to a length (Fit content off) is the dock
    // all along: its scene and its band run the length, its row centred.
    function test_edgePanelSetToALengthRunsItsLookAlongIt(data) {
        const side = data.edge === "left"
        const scene = createScene({ panelDefinition: definition(side
            ? { edge: "left", layout: "vertical", screenEdge: "left" } : { screenEdge: "bottom" }),
            panelThickness: 44 }, shownParent())
        verify((side ? scene.height : scene.width) < 280)
        scene.panelLength = 300
        tryVerify(function() { return Math.abs((side ? scene.height : scene.width) - 300) < 0.5 })
        const first = scene.entryGeometryAt(0).entryBounds
        const last = scene.entryGeometryAt(scene.entryCount - 1).entryBounds
        const start = side ? first.y : first.x
        const end = side ? last.y + last.height : last.x + last.width
        fuzzyCompare(start, 300 - end, 1)
        const points = scene.visualPanel.surfacePath.points
        fuzzyCompare(points[0][side ? "y" : "x"], 18, 0.01)
        fuzzyCompare(points[points.length - 1][side ? "y" : "x"], 300 - 18, 0.01)
        // Drawn 12 px in from each end: another colour than the white window
        // behind (a grab holds it).
        verify(waitForRendering(scene))
        tryVerify(function() {
            const image = grabImage(scene)
            const middle = Math.round(side ? scene.width / 2 : scene.height / 2)
            const drawn = function(along) {
                const c = side ? image.pixel(middle, along) : image.pixel(along, middle)
                return Math.max(c.r, c.g, c.b) < 0.95
            }
            return drawn(12) && drawn(300 - 13)
        }, 3000, "the look is drawn 12 px in from each end")
    }

    // A row longer than the panel's length is drawn smaller until it fits.
    function test_edgePanelSetToALengthDrawsALongRowSmaller() {
        const items = []
        for (let k = 0; k < 14; ++k)
            items.push({ id: "org.example.many-" + k, displayName: "Entry " + k, active: false })
        const scene = createScene({ panelDefinition: definition({ screenEdge: "bottom" }), orderedEntries: items,
                                    panelThickness: 44 })
        verify(scene.width > 300)
        scene.panelLength = 300
        tryVerify(function() { return Math.abs(scene.width - 300) < 1 })
        for (let index = 0; index < items.length; ++index) {
            const rect = scene.entryGeometryAt(index).entryBounds
            verify(rect.x >= -0.5 && rect.x + rect.width <= 300.5, "entry " + index + " at " + rect.x)
        }
        verify(scene.layoutGeometry.iconSize < 36)
    }

    function test_edgePanelSetToALengthKnowsItsRowAtFullSize_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "left", edge: "left" }]
    }

    // A row drawn smaller to fit its panel's length knows how much longer it
    // is at full size: the dock asks Plasma for that much more, so the panel
    // grows with its icons. Whatever the length, the row at full size comes
    // out the same.
    function test_edgePanelSetToALengthKnowsItsRowAtFullSize(data) {
        const side = data.edge === "left"
        const items = []
        for (let k = 0; k < 14; ++k)
            items.push({ id: "org.example.many-" + k, displayName: "Entry " + k, active: false })
        const scene = createScene({ panelDefinition: definition(side
            ? { edge: "left", layout: "vertical", screenEdge: "left" } : { screenEdge: "bottom" }),
            orderedEntries: items, panelThickness: 44 })
        const along = function() { return side ? scene.height : scene.width }
        const whole = along()
        verify(whole > 450, "the row is " + whole + " long")
        compare(scene.edgeLengthShort, 0)
        for (const length of [300, 450, whole + 100]) {
            scene.panelLength = length
            tryVerify(function() { return Math.abs(along() - length) < 1 }, 3000, "drawn " + length + " long")
            fuzzyCompare(along() - scene.edgeLengthExtra + scene.edgeLengthShort, whole, 1)
        }
        compare(scene.edgeLengthShort, 0, "room to spare")
    }

    function manyEntries(count, segmented) {
        const items = []
        for (let k = 0; k < count; ++k)
            items.push({ id: "org.example.many-" + k, displayName: "Entry " + k, active: false,
                         segmentId: segmented ? segmentedEntries()[k % 3].segmentId : "" })
        return items
    }

    function test_aRowFarTooLongForItsPanelIsDrawnWhole_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "left", edge: "left" },
                { tag: "segmented", edge: "bottom", segmented: true }]
    }

    // Where even 16 px icons would not fit, the row is drawn smaller still:
    // every icon stays inside the panel, and apart from the next.
    function test_aRowFarTooLongForItsPanelIsDrawnWhole(data) {
        const side = data.edge === "left"
        const own = side ? { edge: "left", layout: "vertical", screenEdge: "left" } : { screenEdge: "bottom" }
        if (data.segmented) own.segments = twoSegments()
        const scene = createScene({ panelDefinition: definition(own),
                                    orderedEntries: manyEntries(30, data.segmented), panelThickness: 44 })
        const along = function() { return side ? scene.height : scene.width }
        const whole = along()
        verify(whole > 1000, "the row is " + whole + " long")
        scene.panelLength = 400
        tryVerify(function() { return along() <= 401 }, 3000, "drawn within the panel")
        verify(scene.layoutGeometry.iconSize < 16, "icons are " + scene.layoutGeometry.iconSize)
        let last = -1
        const starts = []
        for (let index = 0; index < 30; ++index) {
            const rect = scene.entryGeometryAt(index).entryBounds
            const start = side ? rect.y : rect.x, size = side ? rect.height : rect.width
            verify(start >= -0.5 && start + size <= 400.5, "entry " + index + " at " + start)
            starts.push(start)
        }
        starts.sort(function(a, b) { return a - b })
        for (let index = 1; index < 30; ++index)
            verify(starts[index] - starts[index - 1] >= scene.layoutGeometry.iconSize - 0.01, "icons keep apart")
        fuzzyCompare(along() - scene.edgeLengthExtra + scene.edgeLengthShort, whole, 1)
        // A scale that would draw places under 16 px keeps them at 16 at full
        // size, set to a length or not.
        scene.panelDefinition = definition(Object.assign({}, own, { layoutScale: 0.25 }))
        scene.orderedEntries = manyEntries(3, data.segmented)
        tryCompare(scene.layoutGeometry, "iconSize", 16)
        compare(scene.edgeLengthFit, 1)
    }

    // A skin's ends stand outside its row and are as deep as the panel: the
    // whole skin is drawn to fit the panel's length, and the dock asks for
    // the whole skin at full size, whatever the length.
    function test_aSkinFitsItsPanelsLengthWithItsEnds() {
        const scene = skinnedEdgeScene("bottom", {}, { orderedEntries: manyEntries(14) })
        tryVerify(function() { return scene.effectiveRendererTier === "skinned2d" }, 3000)
        const whole = scene.width
        verify(whole > scene.layoutGeometry.width + 10, "the ends reach out")
        for (const length of [500, 250, whole + 100]) {
            scene.panelLength = length
            tryVerify(function() { return scene.edgeLengthSet && scene.width <= length + 1 }, 3000,
                      "within " + length + ", is " + scene.width)
            verify(scene.width > Math.min(length, whole) - 3, "no smaller than it needs, is " + scene.width)
            fuzzyCompare(scene.width - scene.edgeLengthExtra + scene.edgeLengthShort, whole, 1.5)
        }
    }

    // An icon as the dock's own read it: the fit its scene hands it.
    Component {
        id: fitEntryComponent
        Item {
            readonly property real handedFit: Number(parent.sceneRowFit)
            objectName: "fit-entry-" + parent.sceneIndex
        }
    }

    // A row drawn smaller to fit a panel's length tells its icons how much
    // smaller its places are drawn: the dock's cell is the scene's icon
    // size, so drawn that much smaller it is its place, and neighbours keep
    // the gap between their places apart. A row that fits tells them 1.
    function test_edgePanelSetToALengthHandsItsIconsTheFit() {
        const items = manyEntries(14)
        const scene = createScene({ panelDefinition: definition({ screenEdge: "bottom" }), orderedEntries: items,
                                    panelThickness: 44, entryDelegate: fitEntryComponent })
        tryVerify(function() { return findChild(scene, "fit-entry-13") !== null })
        fuzzyCompare(findChild(scene, "fit-entry-0").handedFit, 1, 1e-9)
        for (const length of [300, 200]) {
            scene.panelLength = length
            tryVerify(function() { return Math.abs(scene.width - length) < 1 })
            const fit = scene.edgeLengthFit
            verify(fit > 0.2 && fit < 0.7, "fit " + fit)
            for (let index = 0; index < items.length; ++index)
                fuzzyCompare(findChild(scene, "fit-entry-" + index).handedFit, fit, 1e-9)
            const first = scene.entryGeometryAt(0).entryBounds
            const second = scene.entryGeometryAt(1).entryBounds
            fuzzyCompare(first.width, 36 * fit, 0.01)
            fuzzyCompare(second.x - first.x, (36 + 6) * fit, 0.01)
        }
    }

    // The icons of a free panel grow with its Layout scale, and with them what
    // they reach past their places over a stand or in a hologram's light: the
    // scene keeps room for all of it.
    function test_iconsOverStandsHaveRoomAtEveryLayoutScale_data() {
        return [
            { tag: "hologram", look: { hologramIcons: true }, reach: "hologramLayout" },
            { tag: "column", look: { pedestalShape: "column" }, reach: "pedestalLayout" }
        ]
    }
    function test_iconsOverStandsHaveRoomAtEveryLayoutScale(data) {
        const usual = createScene({ panelDefinition: definition(Object.assign({ edge: "free", layout: "ring", iconSize: 52 }, data.look)) })
        verify(usual.pedestalHeadroom.top > 20)
        for (const scale of [0.5, 1.5, 2.5]) {
            const scene = createScene({ panelDefinition: definition(Object.assign(
                { edge: "free", layout: "ring", iconSize: 52, layoutScale: scale }, data.look)) })
            const needed = PlatformGeometry[data.reach](scene.settings, 52 * scale, true, "")
            verify(scene.pedestalHeadroom.top >= needed.above, scale + ": " + scene.pedestalHeadroom.top + " for " + needed.above)
            verify(Math.abs(scene.pedestalHeadroom.top - usual.pedestalHeadroom.top * scale) < 8,
                   scale + ": " + scene.pedestalHeadroom.top + ", at 1 " + usual.pedestalHeadroom.top)
        }
    }

    // A row drawn smaller shows each icon where an icon of its drawn size
    // shows itself: over its stand or in its hologram's light it takes the
    // pointer no further out than it is drawn, and the scene keeps room for
    // it only as far as it reaches.
    function test_aRowDrawnSmallerShowsItsIconsAtTheirDrawnSize() {
        const items = manyEntries(14)
        const reach = function(scene) {
            const cell = scene.entryRects[0], shown = scene.entryShownRects[0]
            return { out: cell.y - shown.y, side: cell.x - shown.x,
                     room: scene.pedestalHeadroom.top, across: scene.pedestalHeadroom.left }
        }
        for (const look of [{ hologramIcons: true }, { pedestalShape: "column" }]) {
            const squeezed = createScene({ panelDefinition: definition(Object.assign({ screenEdge: "bottom" }, look)),
                                           orderedEntries: items, panelThickness: 44, panelLength: 300 })
            tryVerify(function() {
                return squeezed.edgeLengthFit > 0.3 && squeezed.edgeLengthFit < 0.7
                    && squeezed.entryShownRects.length === items.length
            })
            const fit = squeezed.edgeLengthFit
            const drawn = createScene({
                panelDefinition: definition(Object.assign({ screenEdge: "bottom", iconSize: 36 * fit }, look)),
                orderedEntries: items, panelThickness: 44 })
            tryVerify(function() { return drawn.entryShownRects.length === items.length })
            const own = reach(drawn), shown = reach(squeezed)
            verify(own.out > 0 && own.room > 0, JSON.stringify(look) + " reaches out " + JSON.stringify(own))
            for (const key of ["out", "side", "room", "across"])
                fuzzyCompare(shown[key], own[key], 0.01)
        }
    }

    // A length acts on Plasma-held edge panels alone: free panels and bars
    // keep their own.
    function test_aLengthActsOnPlasmaEdgePanelsAlone() {
        const freeOwn = createScene({ panelDefinition: definition({}), panelThickness: 44,
                                      entryDelegateContext: ({ hostKind: "free" }) })
        const free = createScene({ panelDefinition: definition({}), panelThickness: 44, panelLength: 600,
                                   entryDelegateContext: ({ hostKind: "free" }) })
        compare(free.width, freeOwn.width)
        const bar = { surfaceSpanBefore: 100, surfaceSpanAfter: 400, surfaceSpanThickness: 76 }
        const barOwn = createScene(Object.assign({ panelDefinition: definition({}) }, bar))
        const barSet = createScene(Object.assign({ panelDefinition: definition({}), panelLength: 600 }, bar))
        compare(barSet.width, barOwn.width)
        const plain = createScene({ panelDefinition: definition({}), panelThickness: 44 })
        verify(plain.width < 600)
    }

    // An entry that draws nothing, so the band's own look can be read.
    Component {
        id: bareEntryComponent
        Item {}
    }

    // An edge panel's flat look on `edge`, without its icons, in `parent`.
    function lookBand(edge, own, parent, x) {
        const side = edge === "left" || edge === "right"
        return createScene({ x: x || 0, entryDelegate: bareEntryComponent, panelThickness: 44,
            panelDefinition: definition(Object.assign({ screenEdge: edge, opacity: 1, panelPictureDepth: 0 },
                side ? { edge: edge, layout: "vertical" } : {}, own || ({}))) }, parent)
    }

    function test_sidePanelPictureRunsAlongTheBand_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" },
                { tag: "left", edge: "left" }, { tag: "right", edge: "right" }]
    }

    // A picture's repeats run along the band on every edge: red and blue
    // (the test picture's halves) take turns along a side panel too, where
    // only an upright strip of each repeat (red) showed.
    function test_sidePanelPictureRunsAlongTheBand(data) {
        const side = data.edge === "left" || data.edge === "right"
        const picture = String(Qt.resolvedUrl("fixtures/pictures/red-blue.png"))
        const scene = lookBand(data.edge, { appearance: "picture", panelPicture: picture }, shownParent())
        verify(waitForRendering(scene))
        tryVerify(function() {
            const image = grabImage(scene)
            const length = side ? scene.height : scene.width
            const middle = Math.round(side ? scene.width / 2 : scene.height / 2)
            let reds = 0, blues = 0, changes = 0, last = ""
            for (let along = 22; along < length - 22; along += 2) {
                const c = side ? image.pixel(middle, along) : image.pixel(along, middle)
                const colour = c.r > 0.6 && c.b < 0.4 ? "red" : c.b > 0.6 && c.r < 0.4 ? "blue" : ""
                if (colour === "red") ++reds
                if (colour === "blue") ++blues
                if (colour.length && last.length && colour !== last) ++changes
                if (colour.length) last = colour
            }
            return reds >= 5 && blues >= 5 && changes >= 1
        }, 5000, "red and blue take turns along the band")
    }

    function test_sidePanelLookIsTheBottomPanelsTurned_data() {
        const rows = []
        for (const look of ["glass", "metallic", "pedestal", "plate"])
            for (const edge of ["left", "right"])
                rows.push({ tag: look + "-" + edge, look: look, edge: edge })
        return rows
    }

    // A side panel's flat look is the bottom panel's turned a quarter
    // clockwise: across the band, the side band's colours (averaged along
    // it) are the bottom band's. The shine ran down the side band's middle
    // and a slab's depth showed only at its bottom end.
    function test_sidePanelLookIsTheBottomPanelsTurned(data) {
        const parent = shownParent()
        const flat = lookBand("bottom", { appearance: data.look }, parent, 0)
        const side = lookBand(data.edge, { appearance: data.look }, parent, 200)
        compare(side.width, flat.height)
        compare(side.height, flat.width)
        verify(waitForRendering(flat))
        verify(waitForRendering(side))
        let worst = 1
        tryVerify(function() {
            const a = grabImage(flat), b = grabImage(side)
            worst = 0
            for (let y = 2; y < flat.height - 2; ++y) {
                const sumA = [0, 0, 0], sumB = [0, 0, 0]
                let count = 0
                for (let x = 24; x < flat.width - 24; x += 2) {
                    const ca = a.pixel(x, y), cb = b.pixel(flat.height - 1 - y, x)
                    sumA[0] += ca.r; sumA[1] += ca.g; sumA[2] += ca.b
                    sumB[0] += cb.r; sumB[1] += cb.g; sumB[2] += cb.b
                    ++count
                }
                for (let k = 0; k < 3; ++k)
                    worst = Math.max(worst, Math.abs(sumA[k] - sumB[k]) / count)
            }
            return worst < 0.05
        }, 5000, "the side band's colours across it are the bottom band's (worst " + worst + ")")
    }

    // Only a band running down the screen is turned: a bottom band and a
    // free panel's vertical row are drawn as before.
    function test_onlyASideBandIsTurned() {
        verify(!lookBand("bottom", { appearance: "glass" }).visualPanel.bandRunsDown)
        verify(lookBand("right", { appearance: "glass" }).visualPanel.bandRunsDown)
        const free = createScene({ panelDefinition: definition({ layout: "vertical", edge: "left" }),
                                   entryDelegateContext: ({ hostKind: "free" }) })
        verify(!free.visualPanel.bandRunsDown)
    }

    // The panel's main segment (Inherited) and a Solid red one; with
    // segmentedEntries() it holds the third entry.
    function twoSegments(extra) {
        return [{ id: "main", source: "inherited", order: 0, entryIds: [], background: "inherited",
                  corners: "inherited", padding: -1, spacing: -1, presentation: "open", motionProfile: "" },
                Object.assign({ id: "files", source: "custom", order: 1, entryIds: ["org.example.three"],
                  background: "solid", color: "#ff0000", corners: "square", padding: -1, spacing: -1,
                  presentation: "open", motionProfile: "" }, extra || ({}))]
    }

    function segmentedEntries() {
        const items = entries()
        items[2].segmentId = "files"
        return items
    }

    // A Plasma-held edge panel on `edge`, split into twoSegments(), in a
    // window it is seen in.
    function segmentedEdgeScene(edge, own, extra) {
        const side = edge === "left" || edge === "right"
        return createScene(Object.assign({
            panelDefinition: definition(Object.assign({ screenEdge: edge, segments: twoSegments() },
                side ? { edge: edge, layout: "vertical" } : {}, own || ({}))),
            orderedEntries: segmentedEntries(), panelThickness: 44
        }, extra || ({})), shownParent())
    }

    function test_segmentedEdgePanelDrawsItsLookAlongTheWholePanel_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" },
                { tag: "left", edge: "left" }, { tag: "right", edge: "right" }]
    }

    // A Plasma-held edge panel split into segments draws its look along the
    // whole panel, as a segmented bar does: one band from end to end, the
    // gaps between its segments included. An Inherited segment draws
    // nothing of its own over it, a Solid one its own background.
    function test_segmentedEdgePanelDrawsItsLookAlongTheWholePanel(data) {
        const side = data.edge === "left" || data.edge === "right"
        const scene = segmentedEdgeScene(data.edge)
        verify(scene.segmentedScene)
        verify(scene.edgePanelBand)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        verify(surface.visible, "the panel's own look is drawn")
        compare(Number(surface.geometry.bandWidth), 36)
        compare(surface.geometry.bandToEnds, true)
        const along = side ? "y" : "x"
        const extent = side ? surface.height : surface.width
        const points = surface.surfacePath.points
        fuzzyCompare(points[0][along], 18, 0.01)
        fuzzyCompare(points[points.length - 1][along], extent - 18, 0.01)
        const main = scene.segmentSurfaces.itemAt(0), files = scene.segmentSurfaces.itemAt(1)
        verify(main.visible && files.visible)
        const own = findChild(main, "procedural-surface-fallback")
        verify(!own || !own.visible, "an Inherited segment draws nothing of its own over the band")
        // On the band's middle line: in the gap between the segments, and a
        // few pixels in from the panel's start. The Solid segment's padding
        // shows its own red. (A grab holds the white window behind the scene:
        // drawn means another colour than that white.)
        const runs = scene.segmentLayout.segments
        const gap = side ? (runs[0].y + runs[0].height + runs[1].y) / 2
                         : (runs[0].x + runs[0].width + runs[1].x) / 2
        const middle = side ? scene.width / 2 : scene.height / 2
        const at = function(image, position) {
            return side ? image.pixel(Math.round(middle), Math.round(position))
                        : image.pixel(Math.round(position), Math.round(middle))
        }
        const solidStart = (side ? runs[1].y : runs[1].x) + 4
        const drawn = function(colour) { return Math.max(colour.r, colour.g, colour.b) < 0.95 }
        tryVerify(function() {
            const image = grabImage(scene)
            const red = at(image, solidStart)
            return drawn(at(image, gap)) && drawn(at(image, 4)) && red.r > 0.6 && red.g < 0.3
        }, 3000, "the band runs through the gap and to the panel's end; the Solid segment is red")
    }

    // A segmented edge panel wears its picture and its holographic panel
    // along the whole panel.
    function test_segmentedEdgePanelShowsItsPictureAndHologram() {
        const picture = String(Qt.resolvedUrl("fixtures/pictures/red-blue.png"))
        const pictured = segmentedEdgeScene("bottom", { appearance: "picture", panelPicture: picture, opacity: 1 })
        tryVerify(function() { return pictured.visualPanel && pictured.visualPanel.visible })
        compare(String(pictured.visualPanel.materialSource), picture)
        const runs = pictured.segmentLayout.segments
        const gap = Math.round((runs[0].x + runs[0].width + runs[1].x) / 2)
        // Red or blue (the white window behind has no colour channel low).
        tryVerify(function() {
            const colour = grabImage(pictured).pixel(gap, Math.round(pictured.height / 2))
            return Math.min(colour.r, colour.g, colour.b) < 0.5
        }, 4000, "the picture is drawn between the segments")
        const hologram = segmentedEdgeScene("bottom", { hologramPanel: true })
        tryVerify(function() { return hologram.visualPanel && hologram.visualPanel.parent.visible })
        tryVerify(function() { return findChild(hologram, "procedural-surface-layer").layer.enabled },
                  3000, "the band is drawn as a holographic panel")
    }

    // Off Plasma-held edge panels segments are drawn as before: a free row's
    // as strips of their own with no glow, a bar's under the look drawn
    // along the bar, an Inherited one there showing nothing of its own.
    function test_segmentsOffEdgePanelsDrawAsBefore() {
        const free = createScene({ panelDefinition: definition({ panelGlow: 0.6, segments: twoSegments() }),
                                   orderedEntries: segmentedEntries(), panelThickness: 44,
                                   entryDelegateContext: ({ hostKind: "free" }) }, shownParent())
        verify(free.segmentedScene)
        verify(!free.edgePanelBand)
        verify(!free.visualPanel || !free.visualPanel.visible)
        const strip = findChild(free.segmentSurfaces.itemAt(0), "procedural-surface-fallback")
        verify(strip && strip.visible, "a free row's Inherited segment draws its own strip")
        verify(!free.panelGlows)
        const bar = createScene({ panelDefinition: definition({ panelGlow: 0.6, segments: twoSegments() }),
                                  orderedEntries: segmentedEntries(), surfaceSpanBefore: 100,
                                  surfaceSpanAfter: 400, surfaceSpanThickness: 76 }, shownParent())
        verify(bar.surfaceSpanned)
        verify(!bar.segmentSurfaces.itemAt(0).visible, "a bar's Inherited segment shows nothing of its own")
        verify(bar.segmentSurfaces.itemAt(1).visible)
        verify(bar.panelGlows)
        // The Solid one empties: the bar gives it no place, and no box in its
        // colour is left behind.
        bar.segmentPlaces = { main: 100 }
        bar.orderedEntries = segmentedEntries().slice(0, 2)
        compare(bar.segmentLayout.segments[1].id, "files")
        verify(!bar.segmentSurfaces.itemAt(1).visible, "an empty segment draws nothing in a bar")
        compare(bar.segmentLayout.geometry.width, bar.segmentLayout.segments[0].width)
    }

    // A segment told to rest closed showed nothing at all under a bar's look:
    // no band, no grip to point at, and its icons gone until a widget's window
    // opened. One with a background of its own closes to its grip as before.
    function test_aBarsSegmentIsNeverClosedOutOfSight() {
        const segments = twoSegments()
        for (const own of segments)
            own.presentation = "closed"
        const bar = createScene({ panelDefinition: definition({ segments: segments }), orderedEntries: segmentedEntries(),
                                  runtimeState: { hoveredEntry: -1 }, surfaceSpanBefore: 100, surfaceSpanAfter: 400,
                                  surfaceSpanThickness: 76 }, shownParent())
        verify(bar.segmentSurfaces.itemAt(1).visible)
        tryCompare(bar.segmentSurfaces.itemAt(1), "expanded", false)
        verify(!bar.segmentSurfaces.itemAt(0).visible)
        verify(bar.segmentSurfaces.itemAt(0).expanded)
        verify(bar.entryItemAt(0).visible, "its icon stays on the bar")
    }

    // An empty dock keeps an icon's room in a bar for its sign, and none where
    // it shows none (among the bar's widgets).
    function test_anEmptyDockAmongWidgetsTakesNoRoom() {
        const bar = createScene({ panelDefinition: definition({}), orderedEntries: [], surfaceSpanBefore: 100,
                                  surfaceSpanAfter: 400, surfaceSpanThickness: 76 }, shownParent())
        compare(bar.barGroups.length, 1)
        compare(bar.barGroups[0].length, bar.iconSize)
        bar.barEmptyRoom = false
        compare(bar.barGroups[0].length, 0)
        bar.orderedEntries = segmentedEntries().slice(0, 1)
        verify(bar.barGroups[0].length > 0, "an icon has its room again")
    }

    // A free row's segments draw the panel's look as the whole panel would:
    // in its palette, its sky, its pace and its glow, and with no motion while
    // the panel cannot be seen.
    function test_freeSegmentsWearTheLooksOwnSettingsAndRest() {
        const look = { appearance: "lightning", reducedMotion: false, panelLookColour: "crimson",
                       lookMotionSpeed: 1.5, glowIntensity: 0.4, sparkleIntensity: 0.6 }
        const segmented = function(own) {
            return definition(Object.assign({}, look, { segments: twoSegments() }, own || ({})))
        }
        const scene = createScene({ panelDefinition: segmented(), orderedEntries: segmentedEntries(),
                                    animationProfiles: ({}),
                                    entryDelegateContext: ({ hostKind: "free" }) }, shownParent())
        verify(scene.segmentedScene && !scene.lookAlongPanel)
        const segment = scene.segmentSurfaces.itemAt(0)
        const strip = findChild(segment, "procedural-surface-fallback").item
        verify(strip && strip.visible)
        const whole = createScene({ panelDefinition: definition(look), animationProfiles: ({}),
                                    entryDelegateContext: ({ hostKind: "free" }) }, shownParent()).visualPanel
        verify(String(strip.materialSource).endsWith("lightning-crimson.png"), strip.materialSource)
        compare(String(strip.materialSource), String(whole.materialSource))
        compare(strip.lightningBackground, 0.5)
        compare(strip.lightningBackground, whole.lightningBackground)
        compare(strip.motionPace, 1.5)
        compare(strip.motionPace, whole.motionPace)
        compare(strip.lookGlow, 0.4)
        compare(strip.lookGlow, whole.lookGlow)
        compare(strip.sparkleIntensity, 0.6)
        compare(strip.sparkleIntensity, whole.sparkleIntensity)
        scene.panelDefinition = segmented({ panelLookBackground: 0.9 })
        const changed = findChild(scene.segmentSurfaces.itemAt(0), "procedural-surface-fallback").item
        compare(changed.lightningBackground, 0.9)

        tryVerify(function() { return changed.materialAnimationActive }, 3000, "seen, the look moves")
        scene.sceneResting = true
        verify(!changed.materialAnimationActive, "a panel that cannot be seen rests")
        verify(!scene.segmentSurfaces.itemAt(0).concealed, "it still takes input")
        scene.sceneResting = false
        verify(changed.materialAnimationActive)
        scene.sceneConcealed = true
        verify(!changed.materialAnimationActive)
    }

    function test_solidSegmentDeeperThanItsEdgePanelIsDrawnWhole_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" },
                { tag: "left", edge: "left" }, { tag: "right", edge: "right" }]
    }

    // A Solid segment deeper than the Plasma-held edge panel it stands on
    // (its icon cell and twice its padding thicker than the panel) was drawn
    // at that depth across the panel's middle, and cut flat where the
    // panel's window and the screen end. It is drawn as deep as the window
    // holds it round the panel's middle, along its own length; hovered, any
    // Solid segment swells only as far as that: one with room for its whole
    // swell swells as before. Where no window is known (Panel Studio's preview)
    // nothing cuts it, and it keeps its own depth, as a free panel's and a
    // bar's do, whatever window they are in.
    function test_solidSegmentDeeperThanItsEdgePanelIsDrawnWhole(data) {
        const side = data.edge === "left" || data.edge === "right"
        const deep = { padding: 20, corners: "capsule", motionProfile: "pulse" }
        const pulse = { animationProfiles: [{ id: "pulse", target: "icon", trigger: "hover-hold",
            reducedMotion: { mode: "none" }, tracks: [{ id: "scale", property: "scale",
                from: 1, to: 1.16, duration: 250, easing: "linear" }] }] }
        const scene = segmentedEdgeScene(data.edge, { iconSize: 24, segments: twoSegments(deep) },
                                         { animationProfiles: pulse })
        verify(scene.edgePanelBand)
        const files = scene.segmentSurfaces.itemAt(1)
        const thickness = scene.panelThickness
        const own = side ? files.width : files.height
        verify(own >= thickness + 20, "the segment is deeper than its panel")
        // The panel across the scene: its thickness in the middle of the box
        // the scene centres on the panel, where the segment's middle is too.
        const across = side ? scene.width : scene.height
        const middle = files.mapToItem(scene, files.width / 2, files.height / 2)
        fuzzyCompare(side ? middle.x : middle.y, across / 2, 0.5)
        const at = function(image, position) {
            return side ? image.pixel(Math.round(position), Math.round(middle.y))
                        : image.pixel(Math.round(middle.x), Math.round(position))
        }
        const red = function(colour) { return colour.r > 0.6 && colour.g < 0.3 && colour.b < 0.3 }
        // Across the segment's middle: red in its padding just inside `room`
        // round the panel's middle, and none just past it.
        const whole = function(image, room) {
            const start = (across - room) / 2, end = (across + room) / 2
            return red(at(image, start + 3)) && red(at(image, end - 4))
                && !red(at(image, start - 2)) && !red(at(image, end + 1))
        }
        // Plasma's window round the panel of `target`, `before` and `after`
        // it across.
        const windowRoundOf = function(target, before, after) {
            const middle = (side ? target.width : target.height) / 2
            const start = middle - thickness / 2 - before, depth = thickness + before + after
            target.hostWindowRect = side ? Qt.rect(start, -10, depth, target.height + 20)
                                         : Qt.rect(-10, start, target.width + 20, depth)
        }
        const windowRound = function(before, after) { windowRoundOf(scene, before, after) }
        // A panel that does not float: its window just as deep as the panel.
        windowRound(0, 0)
        tryVerify(function() { return whole(grabImage(scene), thickness) }, 3000,
                  "the Solid segment is drawn within its panel's window, not past it")
        const background = findChild(files, "segment-own-background")
        verify(background && background.visible)
        const drawn = function() {
            const box = background.mapToItem(scene, 0, 0, background.width, background.height)
            return { start: side ? box.x : box.y, depth: side ? box.width : box.height,
                     length: side ? box.height : box.width }
        }
        fuzzyCompare(drawn().start, (across - thickness) / 2, 0.5)
        fuzzyCompare(drawn().depth, thickness, 0.5)
        fuzzyCompare(drawn().length, side ? files.height : files.width, 0.5)
        const depthBecomes = function(depth, message) {
            tryVerify(function() { return Math.abs(drawn().depth - depth) < 0.5 }, 1000, message)
        }
        windowRound(6, 6)
        depthBecomes(thickness + 12, "round a floating panel, as deep as its window")
        tryVerify(function() { return whole(grabImage(scene), thickness + 12) }, 3000,
                  "drawn whole within the window round a floating panel")
        windowRound(12, 0)
        depthBecomes(thickness, "a window reaching past the panel on one side only: as deep as the panel")
        windowRound(12, 12)
        depthBecomes(own, "a window deeper than the segment leaves it its own depth")
        scene.hostWindowRect = Qt.rect(0, 0, 0, 0)
        depthBecomes(own, "no window known (Panel Studio's preview): nothing cuts it, it keeps its own depth")
        windowRound(0, 0)
        depthBecomes(thickness, "back in a window as deep as the panel")
        mouseMove(files, files.width / 2, files.height / 2)
        tryVerify(function() { return files.visualMotion.scale > 1.12 }, 3000, "the pulse runs")
        wait(50)
        verify(whole(grabImage(scene), thickness), "swollen by its pulse, it stays within its panel's window")
        depthBecomes(thickness, "filling its window, the swollen segment does not grow")
        // Round a window with room past the segment, its swell grows into
        // that room and no further (its pulse alone would take it deeper).
        verify(own * 1.16 > thickness + 24 + 2, "the pulse reaches past the room")
        windowRound(12, 12)
        depthBecomes(thickness + 24, "swollen in a deeper window, it grows as far as the window holds it")
        // A shallow Solid segment, its whole swell within its panel, still
        // swells as far as its pulse takes it.
        const shallowScene = segmentedEdgeScene(data.edge, { iconSize: 24,
            segments: twoSegments({ padding: 2, corners: "capsule", motionProfile: "pulse" }) },
            { animationProfiles: pulse })
        const shallow = shallowScene.segmentSurfaces.itemAt(1)
        const shallowOwn = side ? shallow.width : shallow.height
        verify(shallowOwn > 0 && shallowOwn * 1.16 < thickness - 2, "the shallow segment swells within its panel")
        windowRoundOf(shallowScene, 0, 0)
        const shallowBackground = findChild(shallow, "segment-own-background")
        verify(shallowBackground && shallowBackground.visible)
        mouseMove(shallow, shallow.width / 2, shallow.height / 2)
        tryVerify(function() {
            const box = shallowBackground.mapToItem(shallowScene, 0, 0, shallowBackground.width,
                                                    shallowBackground.height)
            return Math.abs((side ? box.width : box.height) - shallowOwn * 1.16) < 0.5
        }, 3000, "a shallow segment keeps its whole swell")
        if (data.edge !== "bottom")
            return
        const free = createScene({ panelDefinition: definition({ iconSize: 24, segments: twoSegments(deep) }),
                                   orderedEntries: segmentedEntries(), panelThickness: 44,
                                   entryDelegateContext: ({ hostKind: "free" }) }, shownParent())
        const bar = createScene({ panelDefinition: definition({ iconSize: 24, segments: twoSegments(deep) }),
                                  orderedEntries: segmentedEntries(), surfaceSpanBefore: 100,
                                  surfaceSpanAfter: 400, surfaceSpanThickness: 44 }, shownParent())
        for (const other of [free, bar]) {
            // A window as deep as the panel round them: theirs is never
            // measured, and nothing of theirs is drawn smaller for it.
            const segment = other.segmentSurfaces.itemAt(1)
            verify(segment.height > thickness + 10, "the segment is deeper than the window")
            windowRoundOf(other, 0, 0)
            const background = findChild(segment, "segment-own-background")
            verify(background && background.visible)
            compare(background.width, segment.width)
            compare(background.height, segment.height)
        }
    }

    // A closed Inherited segment on an edge panel keeps its grip over the
    // band and opens under the pointer (the bar's rule of hiding such a
    // segment whole is not taken over).
    function test_closedInheritedSegmentOnAnEdgePanelOpensOnHover() {
        const window = createTemporaryObject(motionWindowComponent, testCase)
        verify(waitForRendering(window.contentItem))
        const items = entries().slice(0, 1)
        items[0].segmentId = "main"
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 70, y: 80, orderedEntries: items, entryDelegate: pointerEntryComponent, panelThickness: 44,
            panelDefinition: definition({ reducedMotion: false, segments: [{ id: "main", order: 0,
                background: "inherited", padding: 20, spacing: -1, corners: "inherited",
                presentation: "closed", motionProfile: "" }] })
        })
        scene.entryDelegateContext = { scene: scene }
        verify(scene.edgePanelBand)
        const segment = scene.segmentSurfaces.itemAt(0)
        verify(segment.visible)
        mouseMove(window.contentItem, 350, 300)
        tryCompare(segment, "expanded", false)
        mouseMove(segment, segment.width / 2, segment.height / 2)
        tryVerify(function() { return scene.runtimeState.hoveredEntry === 0 })
        tryCompare(segment, "expanded", true)
        compare(scene.entryItemAt(0).sceneInputEnabled, true)
        mouseMove(window.contentItem, 350, 300)
        tryCompare(segment, "expanded", false)
    }

    // A skin along a bar is drawn whole, as deep as the bar: its ends and
    // rims keep the bar's widgets in its content region, a dock at the bar's
    // end keeps clear of its ends, and the icons are drawn small enough to
    // stand in its content region.
    function test_barSkinIsDrawnWholeAsDeepAsTheBar() {
        const scene = createScene({
            panelDefinition: definition({ rendererTier: "skinned2d", panelThemeId: "sci-fi-chassis-dark",
                iconSize: 52, layoutPadding: 18 }),
            hostCapabilities: { available: true, renderer: { effectiveTier: "skinned2d", fallbackApplied: false } },
            themeDefinition: chassisThemeDefinition(),
            surfaceSpanBefore: 100, surfaceSpanAfter: 400, surfaceSpanThickness: 76
        }, shownParent())
        tryVerify(function() { return scene.effectiveRendererTier === "skinned2d" }, 3000)
        verify(waitForRendering(scene))
        verify(scene.skinSpansBar)
        const scale = 76 / 160
        compare(scene.surfaceBox.height, 76)
        fuzzyCompare(scene.barWidgetRoom.start, 168 * scale, 0.001)
        fuzzyCompare(scene.barWidgetRoom.end, 168 * scale, 0.001)
        fuzzyCompare(scene.barWidgetRoom.sideStart, 36 * scale, 0.001)
        fuzzyCompare(scene.barWidgetRoom.sideEnd, 36 * scale, 0.001)
        // Its end is the bar's hidden-icons button, its start nobody's while
        // the bar has no application menu.
        compare(scene.barEndCaps.start, 0)
        fuzzyCompare(scene.barEndCaps.end, 152 * scale, 0.001)
        fuzzyCompare(scene.barDockRoom.start, 168 * scale - 18, 0.001)
        // Its own icons are told to be drawn as small as their places.
        fuzzyCompare(scene.rowFit, (88 * scale - 4) / 52, 0.001)
        verify(scene.layoutGeometry.iconSize <= 88 * scale - 4 + 0.001,
               "an icon " + scene.layoutGeometry.iconSize + " px high in a content region "
               + 88 * scale + " px high")
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.rendererReady }, 3000)
        compare(scene.visualPanel.height, 76)
        // The skin's ends are drawn whole, scaled with its depth.
        fuzzyCompare(scene.visualPanel.fixedStartPixels, 152 * scale, 0.001)
        fuzzyCompare(scene.visualPanel.fixedEndPixels, 152 * scale, 0.001)
        tryVerify(function() { return scene.surfaceLightness >= 0 }, 5000)
        verify(scene.surfaceLightness < 0.42, "the chassis measured " + scene.surfaceLightness)
        // Resting closed by its split nothing of it is seen to measure; it is
        // once it opens.
        scene.panelDefinition = Object.assign({}, scene.panelDefinition,
            { presentationMode: "collapsed", collapseMechanism: "split" })
        scene.runtimeState = { presentationState: "collapsed" }
        tryCompare(scene, "collapseProgress", 1)
        scene.surfaceLightness = -1
        scene.measureSurfaceTone()
        tryVerify(function() { return scene.surfaceToneAwaited }, 5000)
        wait(700)
        compare(scene.surfaceLightness, -1)
        scene.runtimeState = { presentationState: "open" }
        tryVerify(function() { return scene.surfaceLightness >= 0 && scene.surfaceLightness < 0.42 }, 5000)
    }

    // The launcher and the power button are plates on a skin's end pieces, one
    // on each unless they are wanted side by side.
    function test_barSkinHoldsTheButtonsOnItsEnds() {
        const pieces = [{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }]
        const bar = function(own, held) {
            return createScene({
                panelDefinition: definition(Object.assign({ rendererTier: "skinned2d", panelThemeId: "sci-fi-chassis-dark",
                    iconSize: 52, layoutPadding: 18 }, own)),
                hostCapabilities: { available: true, renderer: { effectiveTier: "skinned2d", fallbackApplied: false } },
                themeDefinition: chassisThemeDefinition(), hiltPieces: JSON.stringify(held),
                surfaceSpanBefore: 100, surfaceSpanAfter: 400, surfaceSpanThickness: 76
            }, shownParent())
        }
        const plates = function(scene) {
            return [0, 1].map(k => findChild(scene, "skin-button-" + k)).filter(plate => plate !== null)
        }
        const scale = 76 / 160, cap = 168 * scale
        const both = bar({}, pieces)
        tryVerify(function() { return plates(both).length === 2 && plates(both).every(plate => plate.ready) }, 8000)
        const place = both.barLauncherPlace, length = both.barLength
        verify(place.both && !place.conjures)
        fuzzyCompare(place.places[0], length - place.places[1], 1)
        verify(place.places[0] - place.size / 2 >= 0 && place.places[0] + place.size / 2 <= cap,
               "the launcher " + place.places[0] + " on an end " + cap + " long")
        // (Whole pixels: buttonHolds.)
        fuzzyCompare(both.barEndCaps.start, cap, 1)
        // The power button has the end, where the hidden icons' would be.
        compare(both.barEndCaps.end, 0)
        verify(both.barWidgetRoom.end >= cap - 0.001)
        plates(both).forEach(function(plate, k) {
            compare(plate.icons.length, 1)
            verify(!plate.joined, "nothing reaches out of it")
            fuzzyCompare(plate.middleOf(0).x, place.places[k], 0.01)
            fuzzyCompare(plate.middleOf(0).y, 38, 0.01)
            verify(!plate.parent.layer.enabled)
        })
        compare(both.barLauncherPlace.look.hologram, null)
        // On a holographic panel they are light as it is, and so are those
        // that come out of one.
        both.panelDefinition = Object.assign({}, both.panelDefinition, { hologramPanel: true })
        tryVerify(function() { return plates(both).length === 2 && plates(both).every(plate => plate.parent.layer.enabled) }, 5000)
        verify(both.barLauncherPlace.look.hologram)
        // The power button alone keeps its own end.
        const one = bar({}, pieces.slice(1))
        tryVerify(function() { return plates(one).length === 1 }, 5000)
        fuzzyCompare(one.barLauncherPlace.places[0], place.places[1], 1)
        compare(one.barEndCaps.end, 0)
        // Side by side, both within the row's start.
        const beside = bar({ panelDecorationButtons: "together" }, pieces)
        tryVerify(function() { return plates(beside).length === 2 }, 5000)
        verify(!beside.barLauncherPlace.both && beside.barHiltEndSpan === null)
        verify(beside.barLauncherPlace.places[1] - beside.barLauncherPlace.places[0] >= beside.barLauncherPlace.size)
        verify(beside.barEndCaps.start >= beside.barLauncherPlace.places[1] + beside.barLauncherPlace.size / 2)
        // None without either.
        const none = bar({}, [])
        wait(100)
        compare(plates(none).length, 0)
        compare(none.barHiltSpan, null)
    }

    // The one under the pointer moves, on a decoration's picture and on a
    // skin's end alike; with animations off none does.
    function test_theBarsButtonsMove_data() {
        return [
            { tag: "decoration", own: { panelDecoration: "wizard-emerald", panelDecorationAnimation: false }, skin: false },
            { tag: "skin", own: { rendererTier: "skinned2d", panelThemeId: "sci-fi-chassis-dark", iconSize: 52, layoutPadding: 18 }, skin: true }
        ]
    }

    function test_theBarsButtonsMove(data) {
        const scene = createScene(Object.assign({
            panelDefinition: definition(data.own), surfaceSpanBefore: 100, surfaceSpanAfter: 400, surfaceSpanThickness: 76,
            hiltPieces: JSON.stringify([{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }]),
            buttonMotion: { hover: "grow", click: "press", pace: 40 }, animationProfiles: { reducedMotion: false }
        }, data.skin ? { hostCapabilities: { available: true, renderer: { effectiveTier: "skinned2d", fallbackApplied: false } },
                         themeDefinition: chassisThemeDefinition() } : {}), shownParent())
        const shown = function(k) {
            const plate = findChild(scene, "skin-button-" + k)
            return plate ? findChild(plate, "button-picture-0") : findChild(scene, "button-picture-" + k)
        }
        tryVerify(function() { return shown(0) !== null && shown(1) !== null }, 20000)
        compare(shown(1).parent.way.x, 0)
        compare(shown(1).parent.way.y, -1, "one that rises goes into the screen")
        scene.buttonPointed = 1
        tryVerify(function() { return shown(1).grown > 1.02 }, 2000)
        compare(shown(0).grown, 1, "the other stays as it is")
        scene.buttonPressed = 1
        tryVerify(function() { return shown(1).squeezed < 0.9 }, 2000)
        scene.buttonPressed = -1
        scene.buttonPointed = -1
        tryVerify(function() { return shown(1).grown === 1 && Math.abs(shown(1).squeezed - 1) < 0.001 }, 2000)
        compare(scene.barLauncherPlace.look.still, false)
        scene.animationProfiles = { reducedMotion: true }
        compare(scene.barLauncherPlace.look.still, true)
        scene.buttonPointed = 0
        wait(80)
        compare(shown(0).grown, 1)
    }

    // An edge panel that holds its icons whole lets them move across its row
    // only within its thickness; along the row, and on free panels and bars,
    // the effects' room stays as it was.
    function test_aHidingEdgePanelKeepsMotionInside() {
        const held = createScene({ panelDefinition: definition({ layoutPadding: 40 }), panelThickness: 60,
                                   motionKeptInPanel: true })
        const open = createScene({ panelDefinition: definition({ layoutPadding: 40 }), panelThickness: 60 })
        verify(held.motionWithinPanel && !open.motionWithinPanel)
        verify(held.entryCount > 0)
        for (let index = 0; index < held.entryCount; ++index) {
            const room = held.entryGeometryAt(index).effectAllowance
            const cell = held.entryRects[index]
            const expected = (60 - cell.height) / 2
            fuzzyCompare(room.top, expected, 0.5)
            fuzzyCompare(room.bottom, expected, 0.5)
            const wide = open.entryGeometryAt(index).effectAllowance
            fuzzyCompare(room.left, wide.left, 0.001)
            fuzzyCompare(room.right, wide.right, 0.001)
            verify(wide.top >= 40, "without the hold the room is the padding's: " + wide.top)
        }
        const free = createScene({ panelDefinition: definition({ layoutPadding: 40 }), panelThickness: 60,
                                   motionKeptInPanel: true, entryDelegateContext: ({ hostKind: "free" }) })
        verify(!free.motionWithinPanel)
        verify(free.entryGeometryAt(0).effectAllowance.top >= 40)
        const bar = createScene({ panelDefinition: definition({ layoutPadding: 40 }), panelThickness: 60,
                                  motionKeptInPanel: true, surfaceSpanBefore: 100, surfaceSpanAfter: 400,
                                  surfaceSpanThickness: 60 })
        verify(!bar.motionWithinPanel)
        verify(bar.entryGeometryAt(0).effectAllowance.top >= 40)
    }

    function test_panelGlowCountsAsReachingPast_data() {
        const decoration = "raptor-hull"
        const flat = { panelGlow: 0.6 }
        const generated = { scene3D: { generated: ({}) } }
        return [
            { tag: "flat-glass", own: flat, glows: true },
            { tag: "flat-no-glow", own: { panelGlow: 0 }, glows: false },
            { tag: "flat-organic", own: { panelGlow: 0.6, appearance: "organic" }, glows: false },
            { tag: "flat-decorated", own: { panelGlow: 0.6, panelDecoration: decoration }, glows: false },
            { tag: "skin", own: flat, skin: true, glows: true },
            { tag: "skin-decoration-set", own: { panelGlow: 0.6, panelDecoration: decoration }, skin: true, glows: true },
            { tag: "hologram", own: { hologramPanel: true }, glows: true },
            { tag: "hologram-no-glow", own: { hologramPanel: true, hologramPanelGlow: 0 }, glows: false },
            { tag: "hologram-decorated", own: { hologramPanel: true, panelDecoration: decoration }, glows: true },
            { tag: "3d-glass", own: { panelGlow: 0.6, scene3DMaterial: "glass" }, tier: "true3d", theme: generated, glows: true },
            { tag: "3d-river", own: { panelGlow: 0.6, scene3DTexture: "river" }, tier: "true3d", theme: generated, glows: false },
            { tag: "3d-theme-organic", own: { panelGlow: 0.6, appearance: "organic" }, tier: "true3d", theme: generated, glows: false },
            { tag: "3d-organic-no-texture", own: { panelGlow: 0.6, scene3DMaterial: "organic", scene3DTexture: "none" },
              tier: "true3d", theme: generated, glows: true },
            { tag: "3d-picture-without-picture", own: { panelGlow: 0.6, scene3DTexture: "picture" },
              tier: "true3d", theme: generated, glows: true },
            { tag: "3d-decorated-generated", own: { panelGlow: 0.6, panelDecoration: decoration },
              tier: "true3d", theme: generated, glows: false },
            // Plasma in 3D shines by this glow; made light, by its hologram's.
            { tag: "3d-plasma", own: { panelGlow: 0.6, panelDecoration: "plasma-blade-blue" },
              tier: "true3d", theme: generated, glows: true },
            { tag: "3d-plasma-no-glow", own: { panelGlow: 0, panelDecoration: "plasma-blade-blue" },
              tier: "true3d", theme: generated, glows: false },
            { tag: "flat-plasma", own: { panelGlow: 0.6, panelDecoration: "plasma-blade-blue" }, glows: false },
            { tag: "3d-decorated-own-theme", own: { panelGlow: 0.6, panelDecoration: decoration },
              tier: "true3d", theme: { scene3D: ({}) }, glows: true },
            // A segmented edge panel draws its band whole, and its glow
            // with it; a free row's segments draw strips with no glow.
            { tag: "segments", own: { panelGlow: 0.6, segments: [{ id: "main", order: 0, background: "solid",
              color: "#226688", padding: 20, spacing: -1, corners: "rounded", presentation: "open" }] },
              thickness: 44, glows: true },
            { tag: "segments-on-a-free-panel", own: { panelGlow: 0.6, segments: [{ id: "main", order: 0,
              background: "solid", color: "#226688", padding: 20, spacing: -1, corners: "rounded",
              presentation: "open" }] }, thickness: 44, free: true, glows: false },
            { tag: "segments-without-a-thickness", own: { panelGlow: 0.6, segments: [{ id: "main", order: 0,
              background: "solid", color: "#226688", padding: 20, spacing: -1, corners: "rounded",
              presentation: "open" }] }, glows: false },
            { tag: "segments-in-a-bar", own: { panelGlow: 0.6, segments: [{ id: "main", order: 0, background: "solid",
              color: "#226688", padding: 20, spacing: -1, corners: "rounded", presentation: "open" }] },
              bar: true, glows: true }
        ]
    }

    // Whether the panel's own glow, or its holographic panel's, is drawn and
    // so reaches past an edge panel: read from the settings as each look
    // draws it.
    function test_panelGlowCountsAsReachingPast(data) {
        const values = { panelDefinition: definition(Object.assign({}, data.skin
            ? { rendererTier: "skinned2d", panelThemeId: "sci-fi-chassis-dark" }
            : data.tier ? { rendererTier: data.tier } : {}, data.own)) }
        if (data.skin) {
            values.hostCapabilities = { available: true,
                renderer: { effectiveTier: "skinned2d", fallbackApplied: false } }
            values.themeDefinition = chassisThemeDefinition()
        } else if (data.tier) {
            values.hostCapabilities = { available: true, renderer: { effectiveTier: data.tier } }
            values.themeDefinition = data.theme
        }
        if (data.thickness)
            values.panelThickness = data.thickness
        if (data.free)
            values.entryDelegateContext = { hostKind: "free" }
        if (data.bar) {
            values.surfaceSpanBefore = 100
            values.surfaceSpanAfter = 400
            values.surfaceSpanThickness = 76
        }
        const scene = createScene(values)
        if (data.skin)
            tryVerify(function() { return scene.effectiveRendererTier === "skinned2d" }, 3000)
        compare(scene.panelGlows, data.glows)
    }

    function glowAt(reach) {
        const effect = createTemporaryObject(glowEffectComponent, testCase, { reach: reach })
        verify(effect)
        return { halo: effect.blurMax, scale: effect.shadowScale }
    }

    function hologramHaloAt(reach) {
        const effect = createTemporaryObject(hologramEffectComponent, testCase, { glowReach: reach })
        verify(effect)
        const glow = findChild(effect, "hologram-glow")
        verify(glow)
        return glow.blurMax
    }

    function glowingEdgeScene(edge, own, extra) {
        const side = edge === "left" || edge === "right"
        return createScene(Object.assign({
            panelDefinition: definition(Object.assign({ panelGlow: 1, panelGlowReach: 1, screenEdge: edge },
                side ? { edge: edge, layout: "vertical" } : {}, own || ({}))),
            panelThickness: 44
        }, extra || ({})))
    }

    // Drawn in software there are no shaders: a panel with a glow round it, as
    // a hologram, or fading before a window's edge stays to be seen.
    function test_effectsLeaveThePanelSeenInSoftware_data() {
        return [{ tag: "glow", extra: { panelGlow: 0.6 } }, { tag: "hologram", extra: { hologramPanel: true } },
                { tag: "fade", edge: true, extra: { panelGlow: 1 } },
                { tag: "holographic decoration", own: { panelDecoration: "raptor-hull", panelDecorationAnimation: false }, extra: { hologramPanel: true } }]
    }
    function test_effectsLeaveThePanelSeenInSoftware(data) {
        if (GraphicsInfo.api !== GraphicsInfo.Software) skip("drawn with its effects here")
        const drawn = function(extra) {
            const ground = createTemporaryQmlObject('import QtQuick; Rectangle { width: 360; height: 200; color: "black" }', shownParent())
            const own = Object.assign({ appearance: "metallic" }, data.own || {}, extra)
            const scene = data.edge
                ? createScene({ panelDefinition: definition(Object.assign({ screenEdge: "bottom" }, own)), panelThickness: 44,
                                roomPastPanel: false }, ground)
                : createScene({ panelDefinition: definition(own) }, ground)
            scene.x = 60
            scene.y = 60
            if (own.panelDecoration)
                tryVerify(() => scene.visualPanel && scene.visualPanel.baker && scene.visualPanel.baker.revision > 0 && !scene.visualPanel.baker.busy, 30000)
            wait(700)
            const image = grabImage(ground), box = scene.surfaceBox
            const colours = []
            for (let y = 60 + box.y; y < 60 + box.y + box.height; y += 2)
                for (let x = 60 + box.x; x < 60 + box.x + box.width; x += 2) {
                    const colour = image.pixel(Math.round(x), Math.round(y))
                    colours.push([colour.r, colour.g, colour.b])
                }
            scene.destroy()
            return colours
        }
        const plain = drawn({}), withEffect = drawn(data.extra)
        let seen = 0, left = 0
        plain.forEach(function(colour, index) {
            if (Math.max.apply(null, colour) < 0.1) return
            ++seen
            if (colour.every((part, k) => Math.abs(part - withEffect[index][k]) < 0.1)) ++left
        })
        verify(seen > 200, "something to see: " + seen)
        verify(left > seen * 0.9, left + " of " + seen + " points left")
    }

    function test_edgeBandDrawsNoLookGlowForNeonOrAurora_data() {
        return [{ tag: "neon", look: "neon" }, { tag: "aurora", look: "aurora" }]
    }

    // An edge panel's or a bar's flat look is a band drawn without a halo, so
    // that its light stays in the panel: the flat renderer leaves the look's
    // halo out wherever its look is drawn as a band (PanelProcedural2D, whose
    // rule edgeBandsOfferNoNeonOrAuroraGlow holds). Neon's glow is all halo
    // and Aurora's light is in its curtains, so neither glow changes the band,
    // which is why Panel Studio offers neither there. A free panel's look is
    // no band, and keeps its halo. (The offscreen grab draws no Canvas
    // shadow, so the halo is told by the band it depends on, not by pixels.)
    function test_edgeBandDrawsNoLookGlowForNeonOrAurora(data) {
        for (const glow of [0, 2]) {
            const band = createScene({
                panelDefinition: definition({ appearance: data.look, glowIntensity: glow }), panelThickness: 44 })
            verify(band.edgePanelBand)
            tryCompare(band.visualPanel, "materialReady", true)
            compare(band.visualPanel.lookGlow, glow)
            verify(Number(band.visualPanel.geometry.bandWidth) > 0, data.look + ": the look is drawn as a band")
        }
        const free = createScene({ panelDefinition: definition({ appearance: data.look, glowIntensity: 2 }),
                                   entryDelegateContext: { hostKind: "free" } })
        verify(!free.edgePanelBand)
        tryCompare(free.visualPanel, "materialReady", true)
        verify(!(Number(free.visualPanel.geometry.bandWidth || 0) > 0), data.look + ": a free panel's look is no band")
    }

    Component {
        id: flatLookComponent
        Window {
            property alias look: look
            width: 700; height: 700
            visible: true
            color: "#5a6f92"
            PanelProcedural2D { id: look; appearance: "organic"; panelOpacity: 1 }
        }
    }

    // A free panel's flat look alone, painted: moss, which has no plain spot,
    // where no other is asked for.
    function paintedLook(layout, count, appearance, radius, iconSize) {
        const view = createTemporaryObject(flatLookComponent, testCase)
        const canvas = findChild(view.look, "procedural-surface-canvas")
        let begun = 0, done = 0
        canvas.paint.connect(() => ++begun)
        canvas.painted.connect(() => ++done)
        view.look.appearance = appearance || "organic"
        view.look.layout = layout
        view.look.geometry = LayoutEngine.metrics(layout, count, iconSize || 52, 8, 1, radius || 120, 2, 18, false, 0, 4)
        tryCompare(view.look, "materialReady", true)
        // Painted once more with the picture there.
        const before = begun
        canvas.requestPaint()
        tryVerify(() => begun > before && done >= begun, 5000, "painted")
        wait(50)
        return view
    }

    // How bright a look's halo is and how dark the sky behind its light are drawn
    // into the picture: changed alone, it is painted anew.
    function test_whatIsPaintedIntoALookIsPaintedAnew_data() {
        return [{ tag: "a halo", look: "neon", setting: "glowIntensity", value: 0.3 },
                { tag: "a sky", look: "lightning", setting: "lightningBackground", value: 0.9 },
                { tag: "a sky behind curtains", look: "aurora", setting: "lightningBackground", value: 0.1 }]
    }
    function test_whatIsPaintedIntoALookIsPaintedAnew(data) {
        const view = paintedLook("horizontal", 5, data.look)
        let done = 0
        findChild(view.look, "procedural-surface-canvas").painted.connect(() => ++done)
        view.look[data.setting] = data.value
        tryVerify(() => done > 0, 3000, "painted anew")
    }

    // Along a bar a look stands out where the viewer asks for it, and is drawn as
    // ever at 0; Studio offers what is seen on it (LayoutEngine.depthOfLook):
    // there it changes what is drawn plainly, and nothing past the band's ends.
    function test_aBarsPaperStandsOut_data() {
        return ["glass", "crystal", "neon", "minimal", "plasma", "lightning", "aurora", "lime", "floating-glass", "metallic", "futuristic",
                "organic", "platform", "plate", "pedestal", "river", "magma"].map(function(look) { return { tag: look, look: look } })
    }
    function test_aBarsPaperStandsOut(data) {
        if (GraphicsInfo.api === GraphicsInfo.Software) skip("drawn flat in software")
        const seen = LayoutEngine.depthOfLook(data.look)
        for (const layout of ["horizontal", "vertical"]) {
            const view = createTemporaryObject(flatLookComponent, testCase), look = view.look, side = layout === "vertical"
            look.reducedMotion = true
            look.appearance = data.look
            look.layout = layout
            look.geometry = Object.assign({}, LayoutEngine.metrics(layout, 5, 48, 8, 1, 120, 2, 18, false, 0, 4),
                                          { width: side ? 76 : 640, height: side ? 640 : 76, bandWidth: 70, bandToEnds: true })
            const depth = function() { return findChild(look, "procedural-paper-depth") }
            const canvas = findChild(look, "procedural-surface-canvas")
            tryCompare(look, "materialReady", true, 20000)
            let done = 0
            canvas.painted.connect(() => ++done)
            canvas.requestPaint()
            tryVerify(function() { return done > 0 }, 5000)
            wait(100)
            compare(depth(), null)
            const flat = grabImage(view.contentItem), band = look.paperBand, round = Math.min(band.width, band.height) / 2
            fuzzyCompare(round, 35, 0.01)
            verify(Math.max(band.width, band.height) > 600, String(band))
            // How much of it differs, of 255, inside the band and past it.
            const changed = function(relief, thickness) {
                look.paperRelief = relief
                look.paperThickness = thickness
                tryVerify(function() { return depth() !== null }, 3000)
                wait(100)
                const now = grabImage(view.contentItem)
                let sum = 0, count = 0, past = 0
                for (let y = 1; y < (side ? 700 : 90); y += 2) for (let x = 1; x < (side ? 90 : 700); x += 2) {
                    const off = Math.max(Math.abs(flat.red(x, y) - now.red(x, y)), Math.abs(flat.green(x, y) - now.green(x, y)), Math.abs(flat.blue(x, y) - now.blue(x, y)))
                    const away = Math.hypot(x + 0.5 - Math.max(band.x + round, Math.min(band.x + band.width - round, x + 0.5)),
                                            y + 0.5 - Math.max(band.y + round, Math.min(band.y + band.height - round, y + 0.5)))
                    if (away < round) { sum += off; ++count } else if (away > round + 1.5) past = Math.max(past, off)
                }
                compare(past, 0, "past the band")
                verify(count > 5000)
                return sum / count
            }
            const told = [seen.relief ? changed(1, 0) : 0, seen.thickness ? changed(0, 0.3) : 0, seen.thickness ? changed(0, 1) : 0]
            console.info("PAPER", data.look, layout, told.map(function(value) { return value.toFixed(1) }).join(" "))
            if (seen.relief) verify(told[0] > 3, "relief " + told[0])
            if (seen.thickness) verify(told[1] > 2 && told[2] > told[1] + 1, "thickness " + told)
            // As flat as before again.
            look.paperRelief = look.paperThickness = 0
            tryVerify(function() { return depth() === null }, 3000)
            wait(50)
            verify(grabImage(view.contentItem).equals(flat), "as before")
        }
    }
    // They are a bar's: told to its look, and to no other panel's.
    function test_aBarsPaperIsToldOfItsDepth() {
        const own = { appearance: "platform", barPaperRelief: 0.4, barPaperThickness: 7 }
        const bar = createScene({ panelDefinition: definition(own), orderedEntries: row(3), surfaceSpanBefore: 20, surfaceSpanAfter: 120, surfaceSpanThickness: 76 })
        compare(bar.visualPanel.paperRelief, 0.4)
        compare(bar.visualPanel.paperThickness, 1)
        const free = createScene({ panelDefinition: definition(own), orderedEntries: row(3) })
        compare(free.visualPanel.paperRelief, 0)
        compare(free.visualPanel.paperThickness, 0)
    }

    // A spiral's texture ends where its line does: no piece of it sticks out
    // past the bend.
    function test_aSpiralsTextureStaysInsideItsLine() {
        const view = paintedLook("spiral", 16)
        const image = grabImage(view.contentItem), points = view.look.surfacePath.points
        const reach = view.look.surfaceStyle.lineWidth / 2 + 1.6, outside = []
        for (let i = 1; i < points.length - 1; ++i) {
            const along = Math.atan2(points[i + 1].y - points[i - 1].y, points[i + 1].x - points[i - 1].x)
            for (const side of [-1, 1]) {
                for (const on of [-6, -3, 0, 3, 6]) {
                    const x = points[i].x + Math.cos(along) * on - Math.sin(along) * reach * side
                    const y = points[i].y + Math.sin(along) * on + Math.cos(along) * reach * side
                    if (Math.abs(image.green(x, y) - 0x6f) > 12) outside.push(i + ":" + side)
                }
            }
        }
        compare(outside.join(", "), "")
    }

    // The texture goes round a corner and an open line's end too, where no
    // straight piece of it reaches.
    function test_theTextureGoesRoundCornersAndEnds() {
        for (const layout of ["square", "arc"]) {
            const view = paintedLook(layout, 5)
            const image = grabImage(view.contentItem), points = view.look.surfacePath.points
            const half = view.look.surfaceStyle.lineWidth / 2
            // The square's lowest corner, and past the arc's end.
            const last = points.length - 1
            const at = layout === "square" ? points.reduce((low, point) => point.y > low.y ? point : low) : points[last]
            const away = layout === "square" ? Math.PI / 2
                : Math.atan2(at.y - points[last - 1].y, at.x - points[last - 1].x)
            const greens = []
            for (let turn = -0.4; turn <= 0.41; turn += 0.1)
                for (const far of [0.5, 0.65, 0.8])
                    greens.push(image.green(at.x + Math.cos(away + turn) * half * far, at.y + Math.sin(away + turn) * half * far))
            verify(Math.max(...greens) - Math.min(...greens) > 25, layout + ": " + greens.join(" "))
        }
    }

    // The texture runs from a shape's start half the way round and back,
    // mirrored, so the corner halfway looks the same on both its sides, also
    // where that corner's distance and the half differ by a rounding.
    function test_theTextureGoesRoundTheCornerHalfway() {
        const radii = { short: 0, long: 0 }
        for (let radius = 90; radius <= 170; ++radius) {
            const points = LayoutEngine.surface("square", LayoutEngine.metrics("square", 5, 52, 8, 1, radius, 2, 18, false, 0, 4), 0, 4).points
            const sides = points.map((point, at) => {
                const next = points[(at + 1) % points.length]
                return Math.hypot(next.x - point.x, next.y - point.y)
            })
            const at = sides[0] + sides[1], half = (at + sides[2] + sides[3]) / 2
            if (at < half) radii.short = radius
            else if (at > half) radii.long = radius
        }
        for (const which of ["short", "long"]) {
            verify(radii[which] > 0, which)
            const view = paintedLook("square", 5, "organic", radii[which])
            const image = grabImage(view.contentItem), points = view.look.surfacePath.points
            const corner = points[2], middle = view.look.width / 2, wide = view.look.surfaceStyle.lineWidth / 2
            fuzzyCompare(corner.x, middle, 0.5)
            const inward = corner.y > middle ? -1 : 1
            let uneven = 0, seen = 0
            for (let down = 3; down < wide * 1.3; ++down)
                for (let aside = 0; aside < Math.min(down, wide * 1.3 - down); ++aside, ++seen)
                    uneven += Math.abs(image.green(corner.x - aside - 0.5, corner.y + inward * down)
                                       - image.green(corner.x + aside + 0.5, corner.y + inward * down))
            verify(uneven / seen < 8, which + ": " + uneven / seen)
        }
    }

    function test_aTightCurveHasNoGapsInItsTexture_data() {
        return [{ tag: "curve", layout: "horizontal-curve", icons: 2 },
                { tag: "small ring", layout: "ring", icons: 3, radius: 96, size: 128 }]
    }

    // On a tight curve the pieces of the texture part on the bend's outer
    // side: they overlap as far as that, also where the texture starts and
    // turns back, so the plain colour under them shows in no wedges there.
    function test_aTightCurveHasNoGapsInItsTexture(data) {
        const view = paintedLook(data.layout, data.icons, "pedestal", data.radius, data.size)
        const image = grabImage(view.contentItem)
        // The colour as the look shades it, with itself.
        const plain = Qt.color(view.look.surfaceStyle.stroke)
        let bare = 0
        for (let y = 0; y < view.look.height; ++y)
            for (let x = 0; x < view.look.width; ++x)
                if (Math.abs(image.red(x, y) - plain.r * plain.r * 255) < 2 && Math.abs(image.green(x, y) - plain.g * plain.g * 255) < 2
                        && Math.abs(image.blue(x, y) - plain.b * plain.b * 255) < 2)
                    ++bare
        verify(bare < 5, "bare: " + bare)
    }

    function test_lightRunsSmoothlyAlongAFlatLook_data() {
        // An aurora's own curtains are uneven.
        return [{ tag: "magma", most: 1 }, { tag: "river", most: 1 }, { tag: "aurora", most: 6 }]
    }

    // The light sliding along a magma or a river, and an aurora's own light,
    // run on evenly round a ring: where two pieces of it meet they show
    // neither as beads nor as stripes.
    function test_lightRunsSmoothlyAlongAFlatLook(data) {
        const view = paintedLook("ring", 8, data.tag)
        const gleams = findChild(view.look, "procedural-material-energy")
        if (data.tag === "aurora") gleams.visible = false
        else findChild(view.look, "procedural-surface-canvas").visible = false
        const middle = view.look.width / 2, radius = view.look.geometry.radius, half = view.look.surfaceStyle.lineWidth / 2
        function greenAt(image, radians, across) {
            return image.green(middle + Math.cos(radians) * (radius + across), middle + Math.sin(radians) * (radius + across))
        }
        // The brightest line round the ring.
        let image = null, along = 0, best = 0
        tryVerify(() => {
            image = grabImage(view.contentItem)
            for (let across = -half * 0.7; across <= half * 0.7; across += 1)
                for (let turn = 0; turn < 24; ++turn) {
                    const light = Math.abs(greenAt(image, turn * Math.PI / 12, across) - 0x6f)
                    if (light > best) { best = light; along = across }
                }
            return best > 20
        }, 5000, "lit")
        // Away from it, across the round ends of the pieces.
        const greens = []
        for (let step = 0; step < 720; ++step)
            greens.push([-2, -1, 0, 1, 2].reduce((sum, side) => sum + greenAt(image, step * Math.PI / 360, along + side), 0) / 5)
        let ripple = 0
        for (let step = 0; step < 720; ++step)
            ripple += Math.abs(greens[(step + 5) % 720] - (greens[step] + greens[(step + 10) % 720]) / 2) / 720
        verify(ripple < data.most, data.tag + ": " + ripple)
    }

    function test_edgeGlowIsDrawnPastThePanel_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" },
                { tag: "left", edge: "left" }, { tag: "right", edge: "right" },
                { tag: "bottom-segmented", edge: "bottom", segmented: true },
                { tag: "top-segmented", edge: "top", segmented: true },
                { tag: "left-segmented", edge: "left", segmented: true },
                { tag: "right-segmented", edge: "right", segmented: true }]
    }

    // A flat edge panel's glow is drawn as far as its halo reaches round the
    // panel's band, across and along: the window past the panel is made that
    // deep.
    function test_edgeGlowIsDrawnPastThePanel(data) {
        const glow = glowAt(1)
        const scene = glowingEdgeScene(data.edge, data.segmented ? { segments: twoSegments() } : {},
                                       data.segmented ? { orderedEntries: segmentedEntries() } : {})
        compare(scene.segmentedScene, data.segmented === true)
        verify(scene.edgePanelBand)
        const side = data.edge === "left" || data.edge === "right"
        const box = scene.surfaceBox, drawn = scene.drawnBounds
        const across = 36 / 2 * glow.scale + glow.halo
        const along = (side ? box.height : box.width) / 2 * glow.scale + glow.halo
        const middleAcross = side ? box.x + box.width / 2 : box.y + box.height / 2
        const middleAlong = side ? box.y + box.height / 2 : box.x + box.width / 2
        const drawnAcrossStart = side ? drawn.x : drawn.y
        const drawnAcrossEnd = side ? drawn.x + drawn.width : drawn.y + drawn.height
        const drawnAlongStart = side ? drawn.y : drawn.x
        const drawnAlongEnd = side ? drawn.y + drawn.height : drawn.x + drawn.width
        verify(drawnAcrossStart <= middleAcross - across + 0.5 && drawnAcrossEnd >= middleAcross + across - 0.5,
               "across " + [drawnAcrossStart, drawnAcrossEnd] + " holds " + [middleAcross - across, middleAcross + across])
        verify(drawnAlongStart <= middleAlong - along + 0.5 && drawnAlongEnd >= middleAlong + along - 0.5,
               "along " + [drawnAlongStart, drawnAlongEnd] + " holds " + [middleAlong - along, middleAlong + along])
    }

    // The same for a bar's band, a skin along a bar and a holographic panel;
    // a small reach holds a small halo; free panels, previews and 3D panels
    // are drawn as before.
    function test_edgeGlowRoomOnBarsHologramsAndNowhereElse() {
        const glow = glowAt(1)
        const bar = createScene({ panelDefinition: definition({ panelGlow: 1, panelGlowReach: 1 }),
                                  surfaceSpanBefore: 120, surfaceSpanAfter: 200, surfaceSpanThickness: 76 })
        const barMiddle = bar.surfaceBox.y + bar.surfaceBox.height / 2
        verify(bar.drawnBounds.y <= barMiddle - (68 / 2 * glow.scale + glow.halo) + 0.5, "a bar's band")
        const skinBar = createScene({
            panelDefinition: definition({ rendererTier: "skinned2d", panelThemeId: "sci-fi-chassis-dark",
                                          panelGlow: 1, panelGlowReach: 1 }),
            hostCapabilities: { available: true, renderer: { effectiveTier: "skinned2d", fallbackApplied: false } },
            themeDefinition: chassisThemeDefinition(),
            surfaceSpanBefore: 120, surfaceSpanAfter: 200, surfaceSpanThickness: 76 })
        tryVerify(function() { return skinBar.effectiveRendererTier === "skinned2d" }, 3000)
        const skinMiddle = skinBar.surfaceBox.y + skinBar.surfaceBox.height / 2
        verify(skinBar.drawnBounds.y <= skinMiddle - (76 / 2 * glow.scale + glow.halo) + 0.5, "a skin along a bar")
        const hologram = glowingEdgeScene("bottom", { panelGlow: 0, hologramPanel: true, hologramPanelGlowReach: 1 })
        const hologramMiddle = hologram.surfaceBox.y + hologram.surfaceBox.height / 2
        verify(hologram.drawnBounds.y <= hologramMiddle - (18 + hologramHaloAt(1)) + 0.5, "a holographic panel")
        // The reach sets how far: half and whole, each as far as its halo.
        for (const reach of [0.5, 1]) {
            const at = glowAt(reach)
            const scene = glowingEdgeScene("bottom", { panelGlowReach: reach })
            const middle = scene.surfaceBox.y + scene.surfaceBox.height / 2
            fuzzyCompare(scene.drawnBounds.y, Math.min(scene.effectBounds.y, middle - (18 * at.scale + at.halo)), 0.5)
        }
        verify(glowAt(0.5).halo < glow.halo)
        // A free panel, a preview without a thickness and a 3D panel: as before.
        const freeGlowing = createScene({ panelDefinition: definition({ panelGlow: 1, panelGlowReach: 1 }),
                                          panelThickness: 44, entryDelegateContext: ({ hostKind: "free" }) })
        const freePlain = createScene({ panelDefinition: definition({ panelGlow: 0 }),
                                        panelThickness: 44, entryDelegateContext: ({ hostKind: "free" }) })
        compare(JSON.stringify(freeGlowing.drawnBounds), JSON.stringify(freePlain.drawnBounds))
        const preview = createScene({ panelDefinition: definition({ panelGlow: 1, panelGlowReach: 1 }) })
        const shown = preview.drawnBounds, effect = preview.effectBounds
        compare([shown.x, shown.y, shown.width, shown.height], [effect.x, effect.y, effect.width, effect.height])
        const threeD = { rendererTier: "true3d" }
        const caps = { available: true, renderer: { effectiveTier: "true3d" } }
        const glowing3D = createScene({ panelDefinition: definition(Object.assign({ panelGlow: 1, panelGlowReach: 1 }, threeD)),
                                        hostCapabilities: caps, panelThickness: 44 })
        compare(glowing3D.edgeGlowBounds.width, 0, "a 3D view keeps its glow's room itself")
    }

    function test_edgeGlowFadesBeforeAWindowItCannotPass_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" },
                { tag: "left", edge: "left" }, { tag: "right", edge: "right" },
                { tag: "bottom-segmented", edge: "bottom", segmented: true },
                { tag: "top-segmented", edge: "top", segmented: true },
                { tag: "left-segmented", edge: "left", segmented: true },
                { tag: "right-segmented", edge: "right", segmented: true }]
    }

    // A Plasma-held flat panel with no window past it fades its glow out over
    // the last pixels before its window's inner edge; the look and its
    // decoration are drawn in the holder that fades.
    function test_edgeGlowFadesBeforeAWindowItCannotPass(data) {
        const scene = glowingEdgeScene(data.edge, data.segmented ? { segments: twoSegments() } : {},
            Object.assign({ roomPastPanel: false }, data.segmented ? { orderedEntries: segmentedEntries() } : {}))
        compare(scene.segmentedScene, data.segmented === true)
        verify(scene.edgePanelBand)
        const side = data.edge === "left" || data.edge === "right"
        const inward = data.edge === "bottom" || data.edge === "right"
        const extent = side ? scene.width : scene.height
        const fade = scene.edgeGlowFade
        verify(fade !== null, "a fade where no window reaches")
        compare(fade.gone, inward ? Math.ceil((extent - 44) / 2) : Math.floor((extent + 44) / 2))
        compare(fade.whole, fade.gone + (inward ? 3 : -3))
        compare(fade.acrossX, side)
        const drawn = scene.drawnBounds
        const rect = fade.rect
        if (side) {
            compare(inward ? rect.x : rect.x + rect.width, fade.gone)
            verify(rect.y <= drawn.y && rect.y + rect.height >= drawn.y + drawn.height)
        } else {
            compare(inward ? rect.y : rect.y + rect.height, fade.gone)
            verify(rect.x <= drawn.x && rect.x + rect.width >= drawn.x + drawn.width)
        }
        // The panel's own holder (each segment's surface has one too).
        let holder = scene.visualPanel
        while (holder && holder.objectName !== "panel-glow-fade") holder = holder.parent
        verify(holder)
        compare(holder.objectName, "panel-glow-fade")
        compare(Qt.rect(holder.x, holder.y, holder.width, holder.height), rect)
        verify(holder.layer.enabled)
        verify(findChild(holder, "procedural-surface-fallback"))
        verify(findChild(holder, "panel-decoration-layer"))
        // With a window past the panel nothing fades and nothing moves.
        scene.roomPastPanel = true
        compare(scene.edgeGlowFade, null)
        verify(!holder.layer.enabled)
        compare(Qt.rect(holder.x, holder.y, holder.width, holder.height),
                Qt.rect(0, 0, scene.surfaceBox.width, scene.surfaceBox.height))
    }

    function test_edgeGlowFadesAtTheHostWindowsEdge_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "top", edge: "top" },
                { tag: "left", edge: "left" }, { tag: "right", edge: "right" }]
    }

    // Plasma keeps margins round a panel's dock, so its window is larger than
    // the dock: the glow fades at the window's real inner edge, where the
    // host says it is, not at the dock's.
    function test_edgeGlowFadesAtTheHostWindowsEdge(data) {
        const scene = glowingEdgeScene(data.edge, {}, { roomPastPanel: false })
        const side = data.edge === "left" || data.edge === "right"
        const inward = data.edge === "bottom" || data.edge === "right"
        // A window 10 px larger than the scene on every side.
        scene.hostWindowRect = Qt.rect(-10, -10, scene.width + 20, scene.height + 20)
        const fade = scene.edgeGlowFade
        verify(fade !== null)
        const extent = side ? scene.width : scene.height
        compare(fade.gone, inward ? -10 : extent + 10)
        compare(fade.whole, fade.gone + (inward ? 3 : -3))
        const rect = fade.rect
        compare(side ? (inward ? rect.x : rect.x + rect.width) : (inward ? rect.y : rect.y + rect.height), fade.gone)
    }

    // No fade along a bar, on a free panel, without a glow, or over a 3D view.
    function test_edgeGlowFadesOnlyOnFlatPlasmaPanels() {
        const bar = createScene({ panelDefinition: definition({ panelGlow: 1 }), roomPastPanel: false,
                                  surfaceSpanBefore: 100, surfaceSpanAfter: 400, surfaceSpanThickness: 60 })
        compare(bar.edgeGlowFade, null)
        const free = createScene({ panelDefinition: definition({ panelGlow: 1 }), roomPastPanel: false,
                                   panelThickness: 44, entryDelegateContext: ({ hostKind: "free" }) })
        compare(free.edgeGlowFade, null)
        compare(glowingEdgeScene("bottom", { panelGlow: 0 }, { roomPastPanel: false }).edgeGlowFade, null)
        const threeD = glowingEdgeScene("bottom", { rendererTier: "true3d" },
            { roomPastPanel: false, hostCapabilities: { available: true, renderer: { effectiveTier: "true3d" } } })
        compare(threeD.edgeGlowFade, null)
    }

    // A Plasma-held edge panel wearing the chassis skin: not free, not in a
    // bar, 76 px thick across its edge.
    function skinnedEdgeScene(edge, settings, extra) {
        return createScene(Object.assign({
            panelDefinition: definition(Object.assign({ rendererTier: "skinned2d",
                panelThemeId: "sci-fi-chassis-dark", screenEdge: edge }, settings)),
            hostCapabilities: { available: true,
                renderer: { effectiveTier: "skinned2d", fallbackApplied: false } },
            themeDefinition: chassisThemeDefinition(),
            panelThickness: 76
        }, extra || ({})))
    }

    function test_edgeEntriesPointAwayFromTheirScreenEdge_data() {
        return [
            { tag: "bottom", edge: "bottom", x: 0, y: -1 },
            { tag: "top", edge: "top", x: 0, y: 1 },
            { tag: "left", edge: "left", x: 1, y: 0 },
            { tag: "right", edge: "right", x: -1, y: 0 },
            { tag: "top-segmented", edge: "top", x: 0, y: 1, segmented: true },
            { tag: "right-segmented", edge: "right", x: -1, y: 0, segmented: true }
        ]
    }

    // An edge panel's entries take their outward side (Jump's hop, where a
    // window list or folder opens) from the panel's real screen edge, into
    // the screen, though the dock lays every row out as a bottom or left one.
    function test_edgeEntriesPointAwayFromTheirScreenEdge(data) {
        const side = data.edge === "left" || data.edge === "right"
        const own = { screenEdge: data.edge, edge: side ? "left" : "bottom", layout: side ? "vertical" : "horizontal" }
        if (data.segmented)
            own.segments = twoSegments()
        const scene = createScene(Object.assign({ panelDefinition: definition(own), panelThickness: 44 },
                                                data.segmented ? { orderedEntries: segmentedEntries() } : {}))
        tryVerify(function() { return scene.entryCount > 0 })
        if (data.segmented)
            verify(scene.segmentedScene, "split into its segments")
        for (const index of data.segmented ? [0, 2] : [0]) {
            const normal = scene.entryGeometryAt(index).outwardNormal
            verify(normal && normal.x * data.x + normal.y * data.y > 0.9,
                   data.edge + " entry " + index + ": " + JSON.stringify(normal))
        }
    }

    // A free panel keeps its own placement's outward side.
    function test_freePanelEntriesKeepTheirOwnOutwardSide() {
        const free = createScene({ panelDefinition: definition({ screenEdge: "top" }),
                                   entryDelegateContext: ({ hostKind: "free" }) })
        compare(free.normalEdge, free.placementEdge)
    }

    function test_skinnedEdgePanelDrawsItsIconsWhole_data() {
        const stands = { pedestalShape: "column", pedestalLift: 2, pedestalSize: 2 }
        const holograms = { hologramIcons: true }
        return [
            { tag: "bottom-stands", edge: "bottom", settings: stands },
            { tag: "top-stands", edge: "top", settings: stands },
            { tag: "bottom-holograms", edge: "bottom", settings: holograms },
            { tag: "top-holograms", edge: "top", settings: holograms }
        ]
    }

    // An edge panel wearing a skin is drawn as far as its icons over their
    // stands and its holograms reach, away from the screen's edge, as a
    // panel in a flat look is: its window is made that deep.
    function test_skinnedEdgePanelDrawsItsIconsWhole(data) {
        const scene = skinnedEdgeScene(data.edge, data.settings)
        tryVerify(function() { return scene.effectiveRendererTier === "skinned2d" }, 3000)
        verify(scene.skinMetadataUsable && !scene.skinSpansBar, "drawn by the skin's own measures")
        const drawn = scene.drawnBounds
        const hangs = data.edge === "top"
        function within(near, far, what) {
            if (hangs)
                verify(far <= drawn.y + drawn.height + 0.5,
                       what + " reaches " + far + ", drawn to " + (drawn.y + drawn.height))
            else
                verify(near >= drawn.y - 0.5, what + " reaches " + near + ", drawn from " + drawn.y)
        }
        for (let index = 0; index < scene.entryCount; ++index) {
            tryVerify(function() { return scene.entryItemAt(index) && scene.entryItemAt(index).delegateItem })
            const icon = scene.entryItemAt(index).delegateItem
            verify(icon.iconRaise > 0, "entry " + index + " floats away from its cell")
            const rest = icon.restingIconRect
            const place = icon.mapToItem(scene, rest.x, rest.y, rest.width, rest.height)
            within(place.y, place.y + place.height, "entry " + index + "'s icon")
            const shown = scene.entryShownRects[index]
            within(shown.y, shown.y + shown.height, "entry " + index + "'s pointer area")
            if (data.settings.hologramIcons === true) {
                verify(icon.hologramLight, "entry " + index + " stands in its projector's light")
                const cell = scene.entryRects[index]
                const reach = icon.hologramLayout.above
                within(cell.y - reach, cell.y + cell.height + reach, "entry " + index + "'s light and glow")
            }
        }
        const box = scene.contentBounds, room = scene.pedestalHeadroom
        within(box.y - room.top, box.y + box.height + room.bottom, "the stands' room round the icons")
    }

    function test_edgeSkinIsDrawnWholeAsThickAsItsPanel_data() {
        return [
            { tag: "bottom", edge: "bottom", thickness: 68 },
            { tag: "top", edge: "top", thickness: 68 },
            { tag: "grown", edge: "bottom", thickness: 117 }
        ]
    }

    // A skin on a panel Plasma holds is drawn whole, exactly as thick as the
    // panel, its end pieces not stretched; its icons stand in its middle,
    // inside its rims and between its ends, drawn smaller until the panel is
    // as thick as it asks to be (thicknessWanted), then at the size set.
    function test_edgeSkinIsDrawnWholeAsThickAsItsPanel(data) {
        const scene = skinnedEdgeScene(data.edge, { iconSize: 60, layoutPadding: 40 },
            { panelThickness: data.thickness, setThickness: 68, entryDelegate: fitEntryComponent })
        tryVerify(function() { return scene.effectiveRendererTier === "skinned2d" }, 3000)
        verify(scene.skinFitsEdgePanel && !scene.skinSpansBar)
        const scale = data.thickness / 160
        fuzzyCompare(scene.height, data.thickness, 0.001)
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.rendererReady }, 3000)
        fuzzyCompare(scene.visualPanel.height, data.thickness, 0.001)
        fuzzyCompare(scene.visualPanel.fixedStartPixels, 152 * scale, 0.001)
        fuzzyCompare(scene.visualPanel.fixedEndPixels, 152 * scale, 0.001)
        compare(scene.thicknessWanted, 117)
        const fit = data.thickness < 117 ? (88 * scale - 4) / 60 : 1
        fuzzyCompare(scene.rowFit, fit, 0.001)
        verify(scene.entryCount > 1)
        for (let index = 0; index < scene.entryCount; ++index) {
            const cell = scene.entryRects[index]
            fuzzyCompare(cell.height, 60 * fit, 0.01)
            fuzzyCompare(cell.y + cell.height / 2, 80 * scale, 0.6)
            verify(cell.y >= 36 * scale - 0.5 && cell.y + cell.height <= 124 * scale + 0.5,
                   "icon " + index + " inside the rims")
            verify(cell.x >= 152 * scale && cell.x + cell.width <= scene.width - 152 * scale,
                   "icon " + index + " between the ends")
            tryVerify(function() { return findChild(scene, "fit-entry-" + index) !== null })
            fuzzyCompare(findChild(scene, "fit-entry-" + index).handedFit, fit, 0.001)
        }
        // Drawn as far as its icons grow and hop, past the skin.
        const drawn = scene.drawnBounds, room = scene.contentBounds
        verify(room.y < 0 && drawn.y <= room.y + 0.5
               && drawn.y + drawn.height >= room.y + room.height - 0.5)
    }

    function test_skinAsksForRoomForItsIcons_data() {
        return [
            { tag: "fits", icon: 36, set: 76, wanted: 0 },
            { tag: "about-fits", icon: 60, set: 110, wanted: 0 },
            { tag: "too-thin", icon: 60, set: 100, wanted: 117 },
            { tag: "side", icon: 60, set: 68, wanted: 0, place: "side" },
            { tag: "free", icon: 60, set: 68, wanted: 0, place: "free" },
            { tag: "bar", icon: 60, set: 68, wanted: 0, place: "bar" }
        ]
    }

    // A skin asks for a thicker panel where its icons would have to be drawn
    // clearly smaller inside it: on a top or bottom panel Plasma holds only.
    function test_skinAsksForRoomForItsIcons(data) {
        const side = data.place === "side"
        const scene = skinnedEdgeScene(side ? "left" : "bottom",
            Object.assign({ iconSize: data.icon }, side ? { edge: "left", layout: "vertical" } : {}),
            Object.assign({ panelThickness: data.set, setThickness: data.set },
                data.place === "free" ? { entryDelegateContext: ({ hostKind: "free" }) } : {},
                data.place === "bar" ? { panelThickness: 0, setThickness: 0, surfaceSpanBefore: 100,
                                         surfaceSpanAfter: 400, surfaceSpanThickness: data.set } : {}))
        verify(scene.entryCount > 0)
        compare(scene.thicknessWanted, data.wanted)
        compare(scene.skinFitsEdgePanel, data.place === undefined)
    }

    function test_iconRoomOnlyOnPlasmaHeldEdgePanels_data() {
        const stands = { pedestalShape: "column", pedestalLift: 2, pedestalSize: 2 }
        return [
            { tag: "free-skin-stands", place: "free", skin: true, settings: stands },
            { tag: "free-skin-holograms", place: "free", skin: true, settings: { hologramIcons: true } },
            { tag: "free-flat-stands", place: "free", skin: false, settings: stands },
            { tag: "bar-skin-stands", place: "bar", skin: true, settings: stands },
            { tag: "edge-flat-bottom", place: "edge", skin: false, edge: "bottom", settings: stands },
            { tag: "edge-flat-top", place: "edge", skin: false, edge: "top", settings: stands },
            { tag: "edge-skin-left", place: "side", skin: true, edge: "left", settings: stands },
            { tag: "edge-skin-right", place: "side", skin: true, edge: "right", settings: stands }
        ]
    }

    // Free panels are drawn exactly as before. A bar's skin and an edge
    // panel's flat look hold their stands' room already; a side panel's skin
    // has no sideways art, so its flat look holds the room inward.
    function test_iconRoomOnlyOnPlasmaHeldEdgePanels(data) {
        const own = Object.assign({}, data.skin
            ? { rendererTier: "skinned2d", panelThemeId: "sci-fi-chassis-dark" } : {},
            data.settings,
            data.place === "side" ? { edge: "left", layout: "vertical", screenEdge: data.edge }
            : data.edge ? { screenEdge: data.edge } : {})
        const values = { panelDefinition: definition(own) }
        if (data.skin) {
            values.hostCapabilities = { available: true,
                renderer: { effectiveTier: "skinned2d", fallbackApplied: false } }
            values.themeDefinition = chassisThemeDefinition()
        }
        if (data.place === "free") {
            values.panelThickness = 76
            values.entryDelegateContext = { hostKind: "free" }
        } else if (data.place === "bar") {
            values.surfaceSpanBefore = 100
            values.surfaceSpanAfter = 400
            values.surfaceSpanThickness = 76
        } else {
            values.panelThickness = 76
        }
        const scene = createScene(values)
        if (data.place === "side") {
            tryCompare(scene, "fallbackReason", "theme-orientation-unavailable", 3000)
            compare(scene.effectiveRendererTier, "procedural2d")
        } else if (data.skin) {
            tryVerify(function() { return scene.effectiveRendererTier === "skinned2d" }, 3000)
        }
        const drawn = scene.drawnBounds, effect = scene.effectBounds
        if (data.place === "free") {
            compare(drawn.x, effect.x)
            compare(drawn.y, effect.y)
            compare(drawn.width, effect.width)
            compare(drawn.height, effect.height)
            return
        }
        if (data.place === "bar")
            verify(scene.skinSpansBar, "a bar's skin is drawn along the whole bar")
        const box = scene.contentBounds, room = scene.pedestalHeadroom
        verify(room.top + room.bottom + room.left + room.right > 0, "the stands make room")
        verify(drawn.x <= box.x - room.left + 0.5 && drawn.y <= box.y - room.top + 0.5
               && drawn.x + drawn.width >= box.x + box.width + room.right - 0.5
               && drawn.y + drawn.height >= box.y + box.height + room.bottom - 0.5,
               "drawn " + JSON.stringify([drawn.x, drawn.y, drawn.width, drawn.height])
               + " round the icons' room " + JSON.stringify([box.x - room.left, box.y - room.top,
                   box.width + room.left + room.right, box.height + room.top + room.bottom]))
    }

    function test_true3DFallbackKeepsSkinContentGeometry() {
        const theme = chassisThemeDefinition();
        theme.capabilities = {rendererTiers: ["true3d", "skinned2d", "procedural2d"],
            fallbackRendererTiers: ["skinned2d", "procedural2d"]};
        const direct = createScene({
            panelDefinition: definition({rendererTier: "skinned2d", panelThemeId: theme.id}),
            themeDefinition: theme,
            hostCapabilities: {available: true, renderer: {effectiveTier: "skinned2d"}}
        });
        tryCompare(direct, "effectiveRendererTier", "skinned2d");
        const fallback = createScene({
            panelDefinition: definition({rendererTier: "true3d", panelThemeId: theme.id}),
            themeDefinition: theme,
            hostCapabilities: {available: true, renderer: {effectiveTier: "true3d"}}
        });
        tryCompare(fallback, "effectiveRendererTier", "skinned2d");
        verify(fallback.fallbackApplied);
        compare(JSON.stringify(fallback.contentBounds), JSON.stringify(direct.contentBounds));
        compare(JSON.stringify(fallback.entryRects), JSON.stringify(direct.entryRects));
        compare(fallback.width, direct.width);
        compare(fallback.height, direct.height);
    }

    function test_chassisSkinWorksForHorizontalFreeAndRejectsVertical() {
        const rendererCapabilities = {
            available: true,
            renderer: {
                effectiveTier: "skinned2d",
                fallbackApplied: false
            }
        }
        const freeScene = createScene({
            panelDefinition: definition({
                id: "free-chassis",
                edge: "free",
                layout: "horizontal",
                rendererTier: "skinned2d",
                panelThemeId: "sci-fi-chassis-dark"
            }),
            runtimeState: {
                hovered: false,
                hoveredEntry: 1,
                rendererFallback: "",
                presentationState: "open"
            },
            hostCapabilities: rendererCapabilities,
            themeDefinition: chassisThemeDefinition(),
            geometryCompatibilityProfile: "live",
            entryDelegateContext: { hostKind: "free" }
        })
        tryCompare(freeScene, "effectiveRendererTier", "skinned2d", 3000)
        compare(freeScene.fallbackApplied, false)
        compare(freeScene.layoutPath, "horizontal")
        compare(freeScene.themeOrientation, "horizontal")
        compare(freeScene.geometryCompatibilityProfile, "live")
        verify(freeScene.visualPanel.rendererReady)

        const verticalScene = createScene({
            panelDefinition: definition({
                id: "vertical-chassis",
                edge: "left",
                layout: "vertical",
                rendererTier: "skinned2d",
                panelThemeId: "sci-fi-chassis-dark"
            }),
            runtimeState: {
                hovered: false,
                hoveredEntry: 1,
                rendererFallback: "",
                presentationState: "open"
            },
            hostCapabilities: rendererCapabilities,
            themeDefinition: chassisThemeDefinition()
        })
        tryCompare(verticalScene, "fallbackReason",
                   "theme-orientation-unavailable", 3000)
        compare(verticalScene.effectiveRendererTier, "procedural2d")
        compare(verticalScene.fallbackApplied, true)
        verify(verticalScene.visualPanel.rendererReady)
    }

    function test_publicInputsAndOutputs() {
        const scene = createScene()
        compare(scene.panelDefinition.schemaVersion, 2)
        compare(scene.runtimeState.hoveredEntry, 1)
        compare(scene.orderedEntries.length, 3)
        compare(scene.hostCapabilities.available, true)
        compare(scene.animationProfiles.reducedMotion, true)
        compare(scene.screenBounds.width, 1280)
        compare(scene.availableBounds.height, 680)

        compare(scene.entryCount, 3)
        compare(scene.width, scene.layoutGeometry.width)
        compare(scene.height, scene.layoutGeometry.height)
        compare(scene.visualBounds.width, scene.contentBounds.width)
        verify(scene.effectBounds.width > scene.contentBounds.width)
        compare(scene.inputRegion.width, scene.contentBounds.width)
        compare(scene.revealHandle.edge, "bottom")
        compare(scene.revealHandle.y,
                scene.height - scene.revealHandle.height)
        compare(scene.popupAnchors.entries.length, 3)
        compare(scene.popupAnchors.primary.index, 1)
        compare(scene.previewAnchors.entries.length, 3)
        compare(scene.effectiveRendererTier, "procedural2d")
        compare(scene.fallbackApplied, false)
        compare(scene.fallbackReason, "")
        compare(scene.runtimeCapabilityStatus.available, true)
        compare(scene.runtimeCapabilityStatus.effectiveRendererTier,
                "procedural2d")
        verify(scene.visualPanel !== null)
        compare(scene.iconDelegates.count, 3)
        verify(scene.entryItemAt(0) !== null)
    }

    function test_hostEntryDelegateReceivesSceneContext() {
        const scene = createScene({
            panelDefinition: definition({
                layout: "circular",
                pathOrientation: "tangent"
            }),
            entryDelegate: hostEntryComponent,
            entryInteractionEnabled: false,
            geometryCompatibilityProfile: "live"
        })

        compare(scene.geometryCompatibilityProfile, "live")
        const slot = scene.entryItemAt(1)
        verify(slot !== null)
        verify(slot.delegateItem !== null)
        compare(slot.sceneEntry.id, "org.example.two")
        compare(slot.sceneIndex, 1)
        compare(slot.sceneInputEnabled, false)
        compare(slot.delegateItem.objectName, "host-entry-1")
        compare(slot.delegateItem.bridgedEntry.id, "org.example.two")
        compare(slot.delegateItem.bridgedIndex, 1)
        compare(slot.delegateItem.bridgedInputEnabled, false)
        // KDE draws an icon grey and faint inside a disabled item.
        compare(slot.delegateItem.enabled, true, "an entry that takes no input is not drawn as a disabled one")
        compare(slot.width, scene.layoutGeometry.iconSize)
        compare(slot.height, scene.layoutGeometry.iconSize)
        // Studio offers the path
        // orientation on free panels, so the live scene turns a tangent icon
        // with its path instead of ignoring the choice.
        fuzzyCompare(slot.rotation, scene.entryGeometryAt(1).tangentAngle, 0.001)
        verify(Math.abs(slot.rotation) > 1)
    }

    // An entry's icon rests its holograms while the panel cannot be seen -
    // hidden, or covered by windows - whatever its own place on the track:
    // one fading off a travelling track is still drawn, and still moves.
    function test_entriesHearWhenThePanelIsNotSeen() {
        const window = createTemporaryObject(motionWindowComponent, testCase)
        verify(waitForRendering(window.contentItem))
        const scene = createScene({})
        scene.parent = window.contentItem
        const slot = scene.entryItemAt(0)
        verify(slot !== null && slot.delegateItem !== null)
        const loader = slot.delegateItem.parent
        verify(loader.scenePanelShown)
        verify(slot.delegateItem.shown)
        scene.sceneConcealed = true
        verify(!loader.scenePanelShown, "hidden or covered")
        verify(!slot.delegateItem.shown)
        scene.sceneConcealed = false
        verify(slot.delegateItem.shown, "seen again")
    }

    // Entries moved (a drag in the dock) keep their own delegates, each in
    // its new place, with its own key; two entries with one id get two keys.
    function test_movedEntriesKeepTheirDelegates() {
        const scene = createScene({ entryDelegate: hostEntryComponent })
        const items = entries()
        const byKey = ({})
        for (let i = 0; i < 3; ++i)
            byKey[scene.entryItemAt(i).entryKey] = scene.entryItemAt(i)
        for (const order of [[2, 0, 1], [1, 2, 0]]) {
            scene.orderedEntries = order.map(function(i) { return items[i] })
            const keys = scene.entryKeysOf(scene.orderedEntries)
            compare(scene.entryRowModel.count, 3)
            for (let i = 0; i < 3; ++i) {
                compare(scene.entryItemAt(i).entryKey, keys[i])
                verify(scene.entryItemAt(i) === byKey[keys[i]], "the same delegate, moved: " + keys[i])
                compare(scene.entryItemAt(i).sceneEntry.id, scene.orderedEntries[i].id)
            }
        }
        compare(scene.entryKeysOf([items[0], items[0]]),
                ["org.example.one", "org.example.one\u00012"])
    }

    function test_windowStateRefreshPreservesInteractionOwner() {
        const scene = createTemporaryObject(sceneComponent, testCase, {
            panelDefinition: definition(), orderedEntries: entries(),
            entryDelegate: hostEntryComponent
        })
        verify(scene !== null)
        const owner = scene.entryItemAt(1).delegateItem
        const changed = entries()
        changed[1].active = false
        changed[1].minimized = true
        changed[1].displayName = "Renamed"
        scene.orderedEntries = changed
        compare(scene.entryItemAt(1).delegateItem, owner,
                "window updates must not destroy an open menu's owner")
        compare(owner.bridgedEntry.displayName, "Renamed")
        compare(owner.bridgedEntry.active, false)
        compare(owner.bridgedEntry.minimized, true)
        scene.orderedEntries = [changed[0], changed[2]]
        compare(scene.entryCount, 2)
        compare(scene.entryItemAt(1).sceneEntry.id, "org.example.three")
        compare(scene.entryItemAt(2), null)
    }

    // A panel that is not on the baked tier must not pick up any of its
    // geometry. Track metrics are the marker: they exist only when the scene
    // is actually laid out on a theme's anchor path.
    function test_nonBakedScenesReportNoTrackGeometry_data() {
        return [
            { tag: "procedural-horizontal", tier: "procedural2d",
              layout: "horizontal", edge: "bottom" },
            { tag: "procedural-ring", tier: "procedural2d",
              layout: "ring", edge: "free" },
            { tag: "skinned-horizontal", tier: "skinned2d",
              layout: "horizontal", edge: "bottom" }
        ]
    }

    function test_nonBakedScenesReportNoTrackGeometry(data) {
        const scene = createTemporaryObject(sceneComponent, testCase, {
            panelDefinition: definition({
                rendererTier: data.tier,
                layout: data.layout,
                edge: data.edge
            }),
            orderedEntries: entries(),
            hostCapabilities: ({
                available: true,
                renderer: {
                    requestedTier: data.tier,
                    effectiveTier: data.tier,
                    fallbackApplied: false
                }
            }),
            entryDelegateContext: ({
                hostKind: data.edge === "free" ? "free" : "native"
            })
        })
        verify(scene !== null)
        verify(!scene.bakedTierRequested, "the baked tier is not requested")
        verify(!scene.bakedMetadataUsable, "no baked metadata is usable")
        compare(scene.activeTrackMetrics, null, "no track geometry is used")
        verify(scene.activeInputRegionKind !== "platform-mask",
               "the platform mask is not claimed")
        verify(scene.width > 0 && scene.height > 0, "the scene has a size")
    }

    // A closed frame has no light of its own: its lights' clock runs only
    // while stands wear a piece of it, on the panel or in an opened folder.
    function test_aFramesClockRunsForItsStands() {
        const worn = function(shape) {
            return definition({ layout: "ring", panelDecoration: "grey-gold-frame", pedestalShape: shape })
        }
        const scene = createScene({ panelDefinition: worn("none") })
        tryVerify(function() { return scene.decorationLevels && scene.decorationLevels.rendererReady }, 20000)
        const decoration = scene.decorationLevels
        verify(!decoration.lightsAnimated, "no stands")
        scene.panelDefinition = worn("column")
        tryVerify(function() { return decoration.lightsAnimated }, 5000, "its stands")
        scene.panelDefinition = worn("none")
        tryVerify(function() { return !decoration.lightsAnimated }, 5000, "none again")
        const folder = createTemporaryObject(standPieceComponent, testCase, { levels: decoration, kind: "column" })
        verify(!decoration.lightsAnimated, "an opened folder without them")
        folder.decoration = "grey-gold-frame"
        verify(decoration.lightsAnimated, "an opened folder's stands")
        folder.levels = null
        verify(!decoration.lightsAnimated)
        folder.levels = decoration
        verify(decoration.lightsAnimated)
        folder.destroy()
        tryVerify(function() { return !decoration.lightsAnimated }, 5000, "the folder closed")
    }
    Component {
        id: standPieceComponent
        StandPiece2D {}
    }
}
