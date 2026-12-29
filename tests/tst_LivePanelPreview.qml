import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import ArchDock.Rendering 1.0

TestCase {
    id: testCase

    name: "LivePanelPreview"
    width: 720
    height: 420
    when: windowShown
    visible: true

    readonly property var previewEntries: [
        {
            id: "launcher",
            displayName: "Launcher",
            iconName: "start-here-kde",
            running: false
        },
        {
            id: "browser",
            displayName: "Browser",
            iconName: "applications-internet",
            running: false
        },
        {
            id: "files",
            displayName: "Files",
            iconName: "system-file-manager",
            running: false
        }
    ]

    function definition(overrides) {
        const result = {
            schemaVersion: 2,
            edge: "bottom",
            layout: "adaptive",
            layoutPadding: 12,
            iconSize: 42,
            spacing: 7,
            appearance: "glass",
            opacity: 0.92,
            rendererTier: "procedural2d"
        }
        const changes = overrides || {}
        const keys = Object.keys(changes)
        for (let index = 0; index < keys.length; ++index)
            result[keys[index]] = changes[keys[index]]
        return result
    }

    function capabilities(overrides) {
        const renderer = {
            requestedTier: "procedural2d",
            effectiveTier: "procedural2d",
            fallbackApplied: false,
            reasonCode: ""
        }
        const changes = overrides || {}
        const keys = Object.keys(changes)
        for (let index = 0; index < keys.length; ++index)
            renderer[keys[index]] = changes[keys[index]]
        return {
            available: true,
            renderer: renderer
        }
    }

    Component {
        id: previewComponent

        LivePanelPreview {
            width: 680
            height: 360
            orderedEntries: testCase.previewEntries
            panelDefinition: testCase.definition()
            hostCapabilities: testCase.capabilities()
            animationProfiles: ({ reducedMotion: true })
        }
    }

    function createPreview(properties) {
        const preview = createTemporaryObject(
            previewComponent, testCase, properties || {})
        verify(preview !== null)
        wait(0)
        return preview
    }

    function iconAt(preview, index) {
        const slot = preview.panelSceneItem.iconDelegates.itemAt(index)
        verify(slot !== null)
        verify(slot.delegateItem !== null)
        return slot.delegateItem
    }

    // A saved profile's copy has no Indicators switch: the desktop's counts.
    function test_marksFollowTheDesktopsSwitch() {
        const preview = createPreview()
        verify(iconAt(preview, 0).showIndicator)
        preview.drawnGlobals = { showIndicators: false }
        tryVerify(function() { return !iconAt(preview, 0).showIndicator })
    }

    // A free panel's running marks stand under its icons on every layout, as
    // the desktop draws them; an edge panel's stand along the screen's side.
    function test_marksStandAsOnTheDesktop() {
        const free = createPreview({ previewMode: "free", useProvidedEntries: true, panelDefinition: definition({ edge: "free", screenEdge: "free", layout: "vertical" }) })
        verify(free.panelSceneItem.freeHost && free.panelSceneItem.verticalLayout)
        verify(!iconAt(free, 0).vertical)
        const side = createPreview({ previewMode: "vertical", panelDefinition: definition({ edge: "left", screenEdge: "left", layout: "vertical" }) })
        verify(!side.panelSceneItem.freeHost && side.panelSceneItem.verticalLayout)
        verify(iconAt(side, 0).vertical)
    }

    function test_continuousRotationIsExplicitlyPlayable() {
        const preview = createPreview({visible: true,
            panelDefinition: definition({edge: "free", layout: "ring", panelRotationMode: "clockwise",
                panelRotationSpeed: 90, panelRotationTrigger: "idle", panelMotionTarget: "panel"}),
            hostCapabilities: {available: true, rotation: {available: true}},
            animationProfiles: {reducedMotion: false}})
        compare(preview.panelSceneItem.sceneRotationActive, false, "cards start frozen")
        preview.animateRotation = true
        tryVerify(function() {return preview.panelSceneItem.sceneRotationAngle > 5}, 3000)
        preview.animateRotation = false
        const held = preview.panelSceneItem.sceneRotationAngle
        wait(120)
        compare(preview.panelSceneItem.sceneRotationAngle, held, "stopping preview preserves its angle")
    }

    // Native Qt sequences are array-like, but Array.isArray() returns false.
    property list<QtObject> nativeSegments: [QtObject {
        property string source: "inherited"
        property string background: "solid"
        property string corners: "inherited"
        property string color: "#226688"
        property int padding: 20
        property int spacing: -1
        property string presentation: "open"
        property string motionProfile: ""
    }]

    function test_nativeSegmentSequenceSurvivesPreviewCopy() {
        failOnWarning(/TypeError:/)
        verify(!Array.isArray(nativeSegments))
        const draft = definition({ segments: nativeSegments })
        const preview = createPreview({ panelDefinition: draft })
        verify(Array.isArray(preview.resolvedPanelDefinition.segments))
        compare(preview.resolvedPanelDefinition.segments.length, 1)
        compare(preview.resolvedPanelDefinition.segments[0].background, "solid")
        verify(preview.panelSceneItem.segmentedScene)
        preview.resolvedPanelDefinition.segments[0].background = "none"
        compare(nativeSegments[0].background, "solid")
    }

    function test_modesUseOneResolvedPanelSceneWithoutMutatingTheDraft() {
        const draft = definition()
        const preview = createPreview({ panelDefinition: draft })

        compare(preview.previewMode, "horizontal")
        compare(preview.panelSceneItem.layoutPath, "horizontal")
        compare(preview.panelSceneItem.verticalLayout, false)
        compare(preview.resolvedPanelDefinition.edge, "bottom")

        preview.previewMode = "vertical"
        wait(0)
        compare(preview.panelSceneItem.layoutPath, "vertical")
        compare(preview.panelSceneItem.verticalLayout, true)
        compare(preview.resolvedPanelDefinition.edge, "left")

        preview.previewMode = "free"
        wait(0)
        compare(preview.panelSceneItem.layoutPath, "circular")
        compare(preview.resolvedPanelDefinition.edge, "free")
        compare(draft.layout, "adaptive")
        compare(draft.edge, "bottom")
    }

    function test_openCollapsedHoverAndExplicitIconStates() {
        const preview = createPreview()
        compare(preview.presentationState, "open")
        compare(preview.collapseProgress, 0)
        compare(preview.previewRuntimeState.hovered, false)

        // The preview no longer fades and shrinks its own card. Its collapse
        // is the scene's collapse, so a card cannot advertise a mechanism the
        // desktop would not perform. A procedural panel with no declared
        // mechanism therefore reports a collapse that draws nothing, which is
        // the truthful answer rather than a fabricated shrink.
        preview.presentationState = "collapsed"
        wait(0)
        compare(preview.collapseProgress, 1)
        compare(preview.collapseProgress,
                preview.panelSceneItem.collapseProgress)
        compare(preview.presentationTrackForm,
                preview.panelSceneItem.presentationTrackForm)
        compare(preview.presentationTrackForm, "identity")

        // Given a mechanism the resolver allows, the same preview draws the
        // real track - and it is the scene's, not one of its own.
        preview.panelDefinition = definition({
            collapseMechanism: "collapse-horizontal",
            collapseAxis: "horizontal"
        })
        wait(0)
        compare(preview.presentationTrackForm, "center-slide")
        compare(preview.presentationTrackForm,
                preview.panelSceneItem.presentationTrackForm)
        compare(preview.mechanismFallbackReason, "")
        verify(preview.panelSceneItem.motionTracks["split-center"].scaleX < 1)

        preview.presentationState = "open"
        preview.hoveredEntry = 1
        preview.transitionState = "opening"
        preview.presentationProgress = 0.4
        wait(0)
        compare(iconAt(preview, 1).visualState, "hover")
        compare(preview.previewRuntimeState.hovered, true)
        compare(preview.previewRuntimeState.transitionState, "opening")
        compare(preview.previewRuntimeState.presentationProgress, 0.4)
        compare(preview.panelSceneItem.panelHovered, true)
        compare(preview.panelSceneItem.transitionState, "opening")
        compare(preview.panelSceneItem.presentationProgress, 0.4)

        const states = [
            "pressed", "active", "running", "minimized", "urgent",
            "launching", "drop", "disabled", "edit"
        ]
        preview.hoveredEntry = -1
        for (let index = 0; index < states.length; ++index) {
            preview.iconState = states[index]
            preview.stateEntry = 2
            wait(0)
            compare(iconAt(preview, 2).visualState, states[index])
        }
    }

    function test_rendererTierAndFallbackAreThePanelSceneOutputs() {
        const preview = createPreview({
            panelDefinition: definition({ rendererTier: "skinned2d" }),
            hostCapabilities: capabilities({
                requestedTier: "skinned2d",
                effectiveTier: "procedural2d",
                fallbackApplied: true,
                reasonCode: "renderer-host-unsupported"
            })
        })

        compare(preview.activeRendererTier, "procedural2d")
        compare(preview.fallbackApplied, true)
        compare(preview.fallbackReason, "renderer-host-unsupported")
        compare(preview.rendererStatusText,
                "procedural2d · renderer-host-unsupported")
    }

    function test_safeProceduralVisualSnapshots() {
        const preview = createPreview()
        wait(20)
        const openImage = grabImage(preview.panelSceneItem)
        compare(openImage.width, preview.panelSceneItem.width)
        compare(openImage.height, preview.panelSceneItem.height)
        verify(openImage.alpha(Math.round(openImage.width / 2),
                               Math.round(openImage.height / 2)) > 0)

        preview.previewMode = "vertical"
        wait(20)
        const verticalImage = grabImage(preview.panelSceneItem)
        verify(verticalImage.width < verticalImage.height)
        verify(!openImage.equals(verticalImage))

        preview.previewMode = "free"
        wait(20)
        const freeImage = grabImage(preview.panelSceneItem)
        verify(freeImage.width > verticalImage.width)
        verify(freeImage.height > openImage.height)
        verify(!verticalImage.equals(freeImage))
    }

    // Panel Studio's preview of a panel along a screen edge: a Plasma panel
    // ("plasma") or an Arch Dock bar ("bar"), 76 thick, as the dock draws it.
    readonly property var edgeEntries: previewEntries.concat([{
        id: "terminal", displayName: "Terminal", iconName: "utilities-terminal", running: false }])

    function edgeDefinition(edge, overrides) {
        const side = edge === "left" || edge === "right"
        const result = { schemaVersion: 2, edge: edge, layout: side ? "vertical" : "horizontal",
            iconSize: 52, spacing: 8, magnificationEnabled: true, magnification: 1.65,
            appearance: "glass", opacity: 0.92, rendererTier: "procedural2d",
            width: side ? 76 : 720, height: side ? 420 : 76 }
        const changes = overrides || {}
        for (const key of Object.keys(changes))
            result[key] = changes[key]
        return result
    }

    function createEdgePreview(edge, host, overrides) {
        const side = edge === "left" || edge === "right"
        return createPreview({ width: 760, height: 150, contentMargin: 6, edgeHost: host,
            previewMode: side ? "vertical" : "horizontal", useProvidedEntries: true,
            orderedEntries: edgeEntries, panelDefinition: edgeDefinition(edge, overrides) })
    }

    // A rectangle of `item` lies inside the preview, as drawn (half a pixel).
    function insidePreview(preview, item, rect, what) {
        for (const corner of [[rect.x, rect.y], [rect.x + rect.width, rect.y],
                              [rect.x, rect.y + rect.height], [rect.x + rect.width, rect.y + rect.height]]) {
            const point = item.mapToItem(preview, corner[0], corner[1])
            verify(point.x >= -0.5 && point.x <= preview.width + 0.5
                   && point.y >= -0.5 && point.y <= preview.height + 0.5,
                   what + ": (" + point.x + ", " + point.y + ") lies outside the preview")
        }
    }

    function test_edgePanelPictureStandsOnItsOwnEdge_data() {
        const rows = []
        for (const edge of ["top", "bottom", "left", "right"])
            for (const host of ["plasma", "bar"])
                rows.push({ tag: edge + "-" + host, edge: edge, host: host })
        return rows
    }

    // Drawn on the edge it stands on, as thick as it is, by its host's
    // rules: its stands point away from that edge and its decoration faces
    // into the screen.
    function test_edgePanelPictureStandsOnItsOwnEdge(data) {
        failOnWarning(/Binding loop detected/)
        const side = data.edge === "left" || data.edge === "right"
        const preview = createEdgePreview(data.edge, data.host,
            { pedestalShape: "column", panelDecoration: "wizard-arches" })
        const scene = preview.panelSceneItem
        compare(scene.screenEdge, data.edge)
        compare(preview.resolvedPanelDefinition.edge, side ? "left" : "bottom")
        compare(preview.resolvedPanelDefinition.screenEdge, data.edge)
        const away = { top: "down", bottom: "up", left: "right", right: "left" }[data.edge]
        for (let index = 0; index < 4; ++index) {
            const icon = iconAt(preview, index)
            compare(icon.standDirection.name, away)
            compare(icon.panelThickness, 76)
        }
        if (data.host === "plasma") {
            compare(scene.setThickness, 76)
            compare(scene.surfaceSpanThickness, 0)
            verify(scene.edgePanelBand)
        } else {
            compare(scene.surfaceSpanThickness, 76)
            verify(scene.inBar && scene.surfaceSpanned)
            compare(scene.surfaceBand, 68)
            compare(scene.panelThickness, 0)
            compare(scene.barVertical, side)
        }
        const decoration = findChild(scene, "panel-decoration-renderer")
        verify(decoration !== null)
        tryVerify(function() { return decoration.item !== null })
        compare(decoration.item.edge, data.edge)
        if (data.host === "plasma") {
            compare(decoration.item.setThickness, 76)
            // The arches rise past their band: the panel is as thick as
            // they ask, as on the desktop.
            tryVerify(function() { return scene.thicknessWanted > 100 }, 30000)
            compare(preview.drawnThickness, scene.thicknessWanted)
            compare(scene.panelThickness, scene.thicknessWanted)
            const across = side ? scene.rowShift.x : scene.rowShift.y
            // The row stands off the panel's middle to the side the look
            // reaches less far; its arches rise into the screen.
            const outward = decoration.item.outward, into = side ? outward.x : outward.y
            compare(into, data.edge === "bottom" || data.edge === "right" ? -1 : 1)
            verify(across !== 0 && across * into * (decoration.item.risesIn - decoration.item.risesOut) > 0, "row " + across)
            const shown = preview.edgeShownArea, middle = (side ? scene.width : scene.height) / 2 - across
            verify((side ? shown.x : shown.y) <= middle - scene.panelThickness / 2 + 0.5
                   && (side ? shown.x + shown.width : shown.y + shown.height) >= middle + scene.panelThickness / 2 - 0.5,
                   "the whole panel in the picture")
        } else {
            const window = decoration.item.barWindow
            verify(window !== null)
            compare(Number(side ? window.width : window.height), 76)
        }
        if (data.host !== "plasma")
            return
        // Without a decoration, the band its look is drawn as.
        preview.panelDefinition = edgeDefinition(data.edge, {})
        const surface = findChild(scene, "procedural-surface-fallback")
        verify(surface !== null)
        tryVerify(function() { return surface.item !== null && surface.item.geometry !== undefined })
        verify(surface.item.geometry.bandToEnds === true)
        compare(Number(surface.item.geometry.bandWidth), 68)
    }

    function test_edgePanelPictureLaysItsRowOutAsTheDock_data() {
        const bounce = { id: "bounce", valid: true, target: "icon",
                         tracks: [{ property: "translate-y", from: 0, to: -0.22 }] }
        const pulse = { id: "pulse", valid: true, target: "icon", legacyNames: ["scale"],
                        tracks: [{ property: "scale", from: 1, to: 1.16 }] }
        const rows = []
        for (const edge of ["bottom", "right"])
            for (const magnified of [true, false])
                for (const animation of [{ name: "none", profile: null, room: 0 },
                                         { name: "bounce", profile: bounce, room: 60 * 0.22 },
                                         { name: "scale", profile: pulse, room: 60 * 0.16 / 2 }])
                    rows.push({ tag: edge + (magnified ? "-magnified-" : "-") + animation.name, edge: edge,
                                magnified: magnified, name: animation.name, profile: animation.profile,
                                room: animation.room, catalog: [bounce, pulse] })
        return rows
    }

    // Laid out as the dock widget lays an edge panel's row out: its cell,
    // and the room for Magnification and the hover animation's travel; an
    // animation is found by an older name too.
    function test_edgePanelPictureLaysItsRowOutAsTheDock(data) {
        const preview = createEdgePreview(data.edge, "plasma", { magnificationEnabled: data.magnified,
            iconAnimation: data.name, animationProfiles: data.catalog })
        const resolved = preview.resolvedPanelDefinition
        compare(Number(resolved.iconSize), 60)
        compare(Number(resolved.layoutScale), 1)
        compare(Number(resolved.layoutAngle), 0)
        const travel = data.profile ? 60 * MotionChannels.maximumDisplacement([data.profile], 1) : 0
        fuzzyCompare(Number(resolved.layoutPadding),
                     Kirigami.Units.largeSpacing + (data.magnified ? 60 * 0.65 : 0) + travel, 1e-6)
        fuzzyCompare(Number(preview.dockRow.motionRoom), data.room, 1e-6)
        // Reduced motion keeps no room for the animation.
        preview.panelDefinition = edgeDefinition(data.edge, { magnificationEnabled: data.magnified,
            iconAnimation: data.name, animationProfiles: data.catalog, reducedMotion: true })
        fuzzyCompare(Number(preview.resolvedPanelDefinition.layoutPadding),
                     Kirigami.Units.largeSpacing + (data.magnified ? 60 * 0.65 : 0), 1e-6)
    }

    // The spacing moves the icons apart and never changes their size, which
    // the panel's thickness holds; 0 is a spacing like any other, and none
    // set is 8.
    function test_edgePanelPictureTakesEverySpacing() {
        const preview = createEdgePreview("bottom", "plasma", {})
        for (const [spacing, gap] of [[0, 0], [1, 1], [4, 4], [8, 8], [48, 48], [undefined, 8]]) {
            preview.panelDefinition = edgeDefinition("bottom", { spacing: spacing })
            compare(Number(preview.dockRow.cell), 60, "the icon's cell at spacing " + spacing)
            const scene = preview.panelSceneItem
            compare(scene.iconSize, 60)
            compare(scene.iconSpacing, gap, "the gap at spacing " + spacing)
        }
    }

    function test_edgePanelPictureDrawsItsLookToItsEnds_data() {
        return [{ tag: "bottom-plasma", edge: "bottom", host: "plasma" },
                { tag: "right-plasma", edge: "right", host: "plasma" },
                { tag: "bottom-bar", edge: "bottom", host: "bar" },
                { tag: "right-bar", edge: "right", host: "bar" }]
    }

    // Its look runs to the dock's ends, as the dock draws it, not between
    // its end icons' middles. (Only the band's own pixels: the offscreen
    // renderer draws no halo.) A grab holds the white window behind the
    // preview, so drawn means another colour than that white; the points are
    // the panel's own, taken through the preview's fit.
    function test_edgePanelPictureDrawsItsLookToItsEnds(data) {
        const side = data.edge === "left" || data.edge === "right"
        const preview = createEdgePreview(data.edge, data.host, {})
        const scene = preview.panelSceneItem
        const surface = scene.visualPanel
        verify(surface !== null)
        tryCompare(surface, "materialReady", true)
        verify(waitForRendering(preview))
        const length = side ? scene.height : scene.width
        const drawnAt = function(image, along) {
            const point = side ? scene.mapToItem(preview, scene.width / 2, along)
                               : scene.mapToItem(preview, along, scene.height / 2)
            const colour = image.pixel(Math.round(point.x), Math.round(point.y))
            return Math.max(colour.r, colour.g, colour.b) < 0.95
        }
        tryVerify(function() {
            const image = grabImage(preview)
            return drawnAt(image, 4) && drawnAt(image, length - 5)
        }, 3000, "the look is drawn 4 px in from each end")
    }

    function test_edgePanelPictureHoldsWhatItShows_data() {
        const rows = []
        for (const edge of ["top", "bottom"])
            for (const height of [1, 1.5, 2])
                rows.push({ tag: edge + "-" + height, edge: edge, height: height, host: "plasma" })
        rows.push({ tag: "left-1.5", edge: "left", height: 1.5, host: "plasma" })
        rows.push({ tag: "right-1.5", edge: "right", height: 1.5, host: "plasma" })
        rows.push({ tag: "bottom-bar-1.5", edge: "bottom", height: 1.5, host: "bar" })
        return rows
    }

    // Fitted whole: holographic icons floating in their light, the glow, and
    // icons on tall stands; a top panel's holograms hang below their places.
    function test_edgePanelPictureHoldsWhatItShows(data) {
        const preview = createEdgePreview(data.edge, data.host,
            { hologramIcons: true, hologramBeamHeight: data.height })
        const scene = preview.panelSceneItem
        for (let index = 0; index < 4; ++index) {
            const icon = iconAt(preview, index)
            insidePreview(preview, icon, icon.restingIconRect, "hologram icon " + index)
            if (data.edge === "top")
                verify(icon.restingIconRect.y + icon.restingIconRect.height / 2 > icon.height / 2,
                       "a top panel's hologram hangs below its place")
            if (data.edge === "right")
                verify(icon.restingIconRect.x + icon.restingIconRect.width / 2 < icon.width / 2,
                       "a right panel's hologram floats left of its place")
        }
        preview.panelDefinition = edgeDefinition(data.edge, { hologramIcons: true,
            hologramBeamHeight: data.height, panelGlow: 1, panelGlowReach: 1 })
        tryVerify(function() { return scene.edgeGlowBounds.width > 0 && scene.edgeGlowBounds.height > 0 })
        insidePreview(preview, scene, scene.edgeGlowBounds, "the glow")
        preview.panelDefinition = edgeDefinition(data.edge, { pedestalShape: "column", pedestalLift: 2, pedestalSize: 2 })
        wait(0)
        const room = scene.pedestalHeadroom
        const cells = scene.entryRects
        for (let index = 0; index < cells.length; ++index) {
            const cell = cells[index]
            if (!(cell.width > 0 && cell.height > 0))
                continue
            insidePreview(preview, scene, Qt.rect(cell.x - room.left, cell.y - room.top,
                cell.width + room.left + room.right, cell.height + room.top + room.bottom), "stand " + index)
        }
    }

    // So is a tree's shoot that hangs past a bar, on every edge.
    function test_barPictureHoldsATreesShoots() {
        for (const edge of ["top", "bottom", "left", "right"]) {
            const preview = createEdgePreview(edge, "bar", { panelDecoration: "old-oak-trunk" }), scene = preview.panelSceneItem
            tryVerify(function() { return scene.barButtonsPast > 1 }, 30000, edge)
            const down = edge === "left" || edge === "right", away = edge === "left" || edge === "top" ? 1 : -1
            // Across, the panel and what hangs past it; along, all that is drawn.
            const box = scene.surfaceBox, shown = scene.effectBounds, thick = preview.drawnThickness, deep = thick + scene.barButtonsPast
            insidePreview(preview, scene, down ? Qt.rect(box.x + box.width / 2 - (away > 0 ? thick / 2 : deep - thick / 2), shown.y, deep, shown.height)
                                               : Qt.rect(shown.x, box.y + box.height / 2 - (away > 0 ? thick / 2 : deep - thick / 2), shown.width, deep), edge)
        }
    }

    // A bar's picture grows as the bar does: for icons that hang from its look,
    // and for its widgets; not with that switched off.
    function test_barPictureGrowsAsTheBarDoes() {
        failOnWarning(/Binding loop detected/)
        for (const edge of ["top", "bottom", "left", "right"]) {
            const preview = createEdgePreview(edge, "bar", { panelDecoration: "oak-branch" }), scene = preview.panelSceneItem
            tryVerify(function() { return preview.drawnThickness > 100 }, 10000, edge)
            compare(preview.drawnThickness, Math.min(scene.barThicknessWanted, edge === "left" || edge === "right" ? 135 : 129))
            compare(scene.surfaceSpanThickness, preview.drawnThickness)
            verify(scene.barFit.icon > 0.9 * scene.iconSize, edge + ": icons of " + scene.barFit.icon)
            preview.panelDefinition = edgeDefinition(edge, { panelDecoration: "oak-branch", barGrows: false })
            tryCompare(preview, "drawnThickness", 76)
            verify(scene.barFit.icon < 0.8 * scene.iconSize, edge)
        }
        const clock = "w3:org.kde.plasma.digitalclock", power = "w4:org.kde.plasma.lock_logout"
        const plain = createEdgePreview("bottom", "bar", { panelDecoration: "wizard-emerald", barWidgets: ["w1:org.kde.plasma.kickoff", power, "dock"] })
        verify(!plain.barHoldsWidgets)
        compare(plain.panelSceneItem.barHolds, 0)
        plain.panelDefinition = edgeDefinition("bottom", { panelDecoration: "wizard-emerald", barWidgets: ["dock", "w6:org.kde.plasma.icontasks"] })
        verify(!plain.barHoldsWidgets, "a task manager fills the room there is, as on the bar")
        plain.panelDefinition = edgeDefinition("bottom", { panelDecoration: "wizard-emerald", barWidgets: ["dock", clock] })
        verify(plain.barHoldsWidgets)
        tryVerify(function() { return plain.drawnThickness > 76 && plain.drawnThickness <= 129 }, 10000)
        plain.panelDefinition = edgeDefinition("bottom", { barWidgets: [power, "dock"] })
        verify(!plain.barHoldsWidgets, "a plain bar has its power button at its end")
        plain.panelDefinition = edgeDefinition("bottom", { barWidgets: ["dock", "w9:org.kde.latte.spacer"] })
        verify(!plain.barHoldsWidgets, "Latte's spacer is one like Plasma's")
        plain.panelDefinition = edgeDefinition("bottom", { barWidgets: [power, "dock", "w8:org.kde.plasma.lock_logout"] })
        verify(plain.barHoldsWidgets, "a second one stands in the row")
    }

    // A side panel's picture asks for its length; a top or bottom panel's, a
    // card's and a free panel's ask for nothing (they are fitted to the room).
    function test_sidePanelPictureAsksForItsHeight() {
        const side = createEdgePreview("right", "plasma", {})
        const scene = side.panelSceneItem
        compare(side.naturalHeight, Math.ceil(Math.max(scene.effectBounds.height, side.edgeShownArea.height)) + 12)
        verify(side.naturalHeight > 160)
        compare(createEdgePreview("bottom", "plasma", {}).naturalHeight, 0)
        compare(createEdgePreview("top", "plasma", { hologramIcons: true }).naturalHeight, 0)
        compare(createPreview({ previewMode: "vertical", panelDefinition: definition({ edge: "left" }) }).naturalHeight, 0)
        compare(createPreview({ previewMode: "free", useProvidedEntries: true, panelDefinition: definition({ edge: "free" }) }).naturalHeight, 0)
    }

    // Cards and free panels are drawn as before.
    function test_cardsAndFreePanelsAreDrawnAsBefore_data() {
        return [{ tag: "horizontal", mode: "horizontal", edge: "bottom" },
                { tag: "vertical", mode: "vertical", edge: "left" },
                { tag: "free", mode: "free", edge: "free" }]
    }

    function test_cardsAndFreePanelsAreDrawnAsBefore(data) {
        const preview = createPreview({ previewMode: data.mode, panelDefinition: definition({ edge: data.edge }) })
        const resolved = preview.resolvedPanelDefinition
        verify(resolved.screenEdge === undefined)
        compare(Number(resolved.iconSize), 42)
        compare(Number(resolved.layoutPadding), 12)
        compare(preview.panelSceneItem.panelThickness, 0)
        compare(preview.panelSceneItem.surfaceSpanThickness, 0)
        compare(preview.sceneLayerItem.anchors.horizontalCenterOffset, 0)
        compare(preview.sceneLayerItem.anchors.verticalCenterOffset, 0)
        const scene = preview.panelSceneItem
        const spanX = preview.sceneDrawnBounds ? preview.sceneSpanX : scene.width
        const spanY = preview.sceneDrawnBounds ? preview.sceneSpanY : scene.height
        fuzzyCompare(preview.sceneFitScale, Math.max(0, Math.min(1, (preview.width - 24) / Math.max(1, spanX),
                                                               (preview.height - 24) / Math.max(1, spanY))), 1e-9)
    }

    // A Plasma-held panel set to a length (Fit content off) is previewed at
    // that length, as the dock draws it; with Fit content on, or as a bar,
    // as long as its row.
    function test_edgePanelPictureRunsASetLength() {
        const set = createEdgePreview("bottom", "plasma", { dynamic: false, width: 720 })
        compare(set.panelSceneItem.panelLength, 720)
        tryVerify(function() { return Math.abs(set.panelSceneItem.width - 720) < 1 })
        const fit = createEdgePreview("bottom", "plasma", { dynamic: true, width: 720 })
        compare(fit.panelSceneItem.panelLength, 0)
        verify(fit.panelSceneItem.width < 700)
        const bar = createEdgePreview("bottom", "bar", { dynamic: false, width: 720 })
        compare(bar.panelSceneItem.panelLength, 0)
    }

    // A Plasma-held panel filling its edge is previewed as long as its
    // screen's side, and one set longer than that side as long as the side,
    // as Plasma shows them; where its screen is not known, at its own length.
    function test_edgePanelPictureRunsTheEdgeItFillsOrEndsAt() {
        const screen = { screenWidth: 1600, screenHeight: 900 }
        const fill = createEdgePreview("bottom", "plasma",
                                       Object.assign({ dynamic: false, lengthMode: "fill", width: 720 }, screen))
        compare(fill.panelSceneItem.panelLength, 1600)
        const held = createEdgePreview("bottom", "plasma", Object.assign({ dynamic: false, width: 2000 }, screen))
        compare(held.panelSceneItem.panelLength, 1600)
        const side = createEdgePreview("left", "plasma",
                                       Object.assign({ dynamic: false, lengthMode: "fill", height: 420 }, screen))
        compare(side.panelSceneItem.panelLength, 900)
        const unknown = createEdgePreview("bottom", "plasma", { dynamic: false, width: 2000 })
        compare(unknown.panelSceneItem.panelLength, 2000)
        // Fitting its content, as long as its row.
        const fit = createEdgePreview("bottom", "plasma",
                                      Object.assign({ dynamic: true, lengthMode: "fit", width: 720 }, screen))
        compare(fit.panelSceneItem.panelLength, 0)
    }

    // A panel set shorter than its icons need is previewed as the panel
    // stands: grown with them, up to 8 px from each end of the edge, and
    // past that its icons drawn smaller. One filling its edge does not grow.
    function test_edgePanelPictureGrowsWithItsIcons() {
        const many = function(count) {
            const items = []
            for (let k = 0; k < count; ++k)
                items.push({ id: "org.example.many-" + k, displayName: "Entry " + k, iconName: "folder" })
            return items
        }
        for (const edge of ["bottom", "left"]) {
            const side = edge === "left"
            const own = { dynamic: false, lengthMode: "fixed", screenWidth: 1600, screenHeight: 900 }
            own[side ? "height" : "width"] = 200
            const preview = createEdgePreview(edge, "plasma", own)
            const scene = preview.panelSceneItem
            preview.orderedEntries = many(10)
            const along = function() { return side ? scene.height : scene.width }
            tryVerify(function() { return scene.panelLength > 590 }, 3000, edge + " grown to " + scene.panelLength)
            compare(scene.panelLength, scene.edgeLookLength)
            tryVerify(function() { return Math.abs(along() - scene.panelLength) < 1 })
            compare(scene.edgeLengthFit, 1)
            preview.orderedEntries = many(40)
            tryCompare(scene, "panelLength", (side ? 900 : 1600) - 16)
            tryVerify(function() { return scene.edgeLengthFit < 1 })
            preview.orderedEntries = many(1)
            tryCompare(scene, "panelLength", 200)
        }
        const fill = createEdgePreview("bottom", "plasma",
            { dynamic: false, lengthMode: "fill", width: 200, screenWidth: 500, screenHeight: 900 })
        fill.orderedEntries = many(20)
        tryCompare(fill.panelSceneItem, "panelLength", 500)
        const unknown = createEdgePreview("bottom", "plasma", { dynamic: false, width: 200 })
        unknown.orderedEntries = many(20)
        tryVerify(function() { return unknown.panelSceneItem.panelLength > 1000 })
    }

    // A decorated panel set to a length keeps its decoration's ends inside
    // that length, as the dock does, and settles: no binding loop.
    function test_decoratedEdgePanelPictureRunsASetLength() {
        failOnWarning(/Binding loop detected/)
        // Without Magnification's room the decoration's ends reach past the row.
        const preview = createEdgePreview("bottom", "plasma", { dynamic: false, width: 720,
                                                                panelDecoration: "raptor-hull",
                                                                magnificationEnabled: false })
        const scene = preview.panelSceneItem
        tryVerify(function() { return scene.decorationDrawn && scene.madeDecorationAlong > 0 }, 30000)
        tryVerify(function() { return Math.abs(scene.width + scene.madeDecorationAlong - 720) < 1 }, 5000)
    }

    // A bar's icons keep off a blade's hilt in its picture as on the desktop:
    // after one at the bar's start or end, on both sides of a twin one.
    function test_barPictureKeepsItsIconsOffAHilt_data() {
        return [{ tag: "at the start", edge: "bottom", look: "plasma-blade-blue", side: "start" },
                { tag: "at the end", edge: "bottom", look: "plasma-blade-blue", side: "end" },
                { tag: "at a side bar's start", edge: "left", look: "plasma-blade-blue", side: "start" },
                { tag: "in the middle", edge: "bottom", look: "twin-plasma-blade", side: "start" },
                { tag: "leaves at both ends", edge: "bottom", look: "elven-vine", side: "start", both: true }]
    }
    function test_barPictureKeepsItsIconsOffAHilt(data) {
        failOnWarning(/Binding loop detected/)
        const preview = createEdgePreview(data.edge, "bar", { panelDecoration: data.look, magnificationEnabled: false,
                                                              panelDecorationHandleSide: data.side })
        const scene = preview.panelSceneItem, side = data.edge === "left"
        tryVerify(function() { return scene.decorationDrawn && scene.barHiltSpan !== null }, 30000)
        // The hilt's place inside the scene, and the icons' along it.
        const free = function() {
            const span = scene.barHiltSpan
            if (!span) return false
            const from = Number(span[0]) - scene.surfaceSpanBefore, to = Number(span[1]) - scene.surfaceSpanBefore
            const last = scene.barHiltEndSpan
            if ((last !== null) !== (data.both === true)) return false
            return to - from > 20 && scene.entryRects.every(function(rect) {
                const start = side ? rect.y : rect.x, end = start + (side ? rect.height : rect.width)
                return (end <= from + 1 || start >= to - 1) && (!last || end <= Number(last[0]) - scene.surfaceSpanBefore + 1)
            })
        }
        tryVerify(free, 8000, "no icon stands on the hilt")
        wait(400)
        verify(free(), "and none does once it has settled")
        const span = scene.barHiltSpan, box = scene.surfaceSpanBefore
        const hilt = side ? Qt.rect(scene.width / 2 - 4, span[0] - box, 8, span[1] - span[0])
                          : Qt.rect(span[0] - box, scene.height / 2 - 4, span[1] - span[0], 8)
        insidePreview(preview, scene, hilt, "the hilt")
    }

    // The chassis skin, as Arch Dock hands a theme to its scenes.
    function chassisTheme() {
        const whole = { x: 0, y: 0, width: 1200, height: 160 }
        const surface = Qt.resolvedUrl("../assets/themes/sci-fi-chassis-dark/assets/surface.svg")
        return { format: "org.archdock.theme", version: 2, id: "sci-fi-chassis-dark", valid: true, loadable: true,
            assets: [{ id: "surface", naturalSize: { width: 1200, height: 160 } }],
            assetPaths: { surface: String(surface) }, states: [{ id: "open", layers: [] }], layers: [],
            slices: [{ id: "open-horizontal", asset: "surface", state: "open", orientation: "horizontal",
                       sourceRect: whole, fixedStart: 152, fixedEnd: 152, centerMode: "stretch" }],
            contentRegions: [{ id: "open-content", state: "open", orientation: "horizontal", shape: "rect",
                               rect: { x: 168, y: 36, width: 864, height: 88 } }] }
    }

    // A panel wearing a skin is previewed as Plasma's panel stands: grown
    // thicker for its icons, up to half its screen, the skin whole and as
    // thick as it.
    function test_skinnedEdgePanelPictureGrowsForItsIcons() {
        failOnWarning(/Binding loop detected/)
        for (const [screenHeight, thickness] of [[900, 117], [200, 100]]) {
            const preview = createPreview({ width: 760, height: 150, contentMargin: 6, edgeHost: "plasma",
                previewMode: "horizontal", useProvidedEntries: true, orderedEntries: edgeEntries,
                hostCapabilities: capabilities({ requestedTier: "skinned2d", effectiveTier: "skinned2d" }),
                themeDefinition: chassisTheme(),
                panelDefinition: edgeDefinition("bottom", { rendererTier: "skinned2d",
                    panelThemeId: "sci-fi-chassis-dark", screenWidth: 1600, screenHeight: screenHeight }) })
            const scene = preview.panelSceneItem
            verify(scene.skinFitsEdgePanel)
            tryCompare(scene, "panelThickness", thickness)
            compare(scene.setThickness, 76)
            fuzzyCompare(scene.height, thickness, 0.001)
            const fit = Math.min(1, (88 * thickness / 160 - 4) / 60)
            fuzzyCompare(scene.rowFit, fit, 0.001)
            tryVerify(function() { return iconAt(preview, 0) !== null })
            fuzzyCompare(iconAt(preview, 0).logicalSize, 60 * fit, 0.01)
        }
    }

    // The picture's icons take no input and still show their colours: KDE
    // draws an icon grey and faint when it, or an item it is in, is disabled.
    function test_iconsKeepTheirColoursWithoutInput() {
        const preview = createPreview()
        for (let index = 0; index < previewEntries.length; ++index) {
            const slot = preview.panelSceneItem.iconDelegates.itemAt(index)
            compare(slot.sceneInputEnabled, false)
            compare(iconAt(preview, index).glyphItem.enabled, true)
            mouseClick(slot, slot.width / 2, slot.height / 2)
            verify(!slot.activeFocus && !iconAt(preview, index).activeFocus)
        }
        // An application's own disabled state still dims its icon.
        preview.stateEntry = 1
        preview.iconState = "disabled"
        tryVerify(function() { return iconAt(preview, 1).glyphItem.opacity < 1 })
        compare(iconAt(preview, 0).glyphItem.opacity, 1)
    }

    // A free panel's icons on a decoration stand bare in its picture, as on
    // the desktop; a picked tile shows.
    function test_decoratedFreePanelPictureHasBareIcons() {
        const preview = createPreview({ previewMode: "free", useProvidedEntries: true, panelDefinition: definition({ edge: "free",
            layout: "circular", panelDecoration: "starship-red-core", iconTilesEnabled: true }) })
        const scene = preview.panelSceneItem
        verify(scene.freeHost)
        tryVerify(function() { return scene.wearsDecoration })
        compare(iconAt(preview, 0).tileRenderingEnabled, false)
        preview.panelDefinition = definition({ edge: "free", layout: "circular", iconTilesEnabled: true,
                                               panelDecoration: "starship-red-core", iconTileMode: "custom" })
        tryVerify(function() { return iconAt(preview, 0).tileRenderingEnabled })
    }

    // A bare panel's places hold no icon, not even one that is not seen:
    // those of the theme cards ran their motion without end.
    function test_barePanelHasNoIconsToDraw() {
        const preview = createPreview({ previewMode: "horizontal", panelDefinition: definition({ edge: "bottom" }),
            showBarePanel: true })
        const icons = preview.panelSceneItem.iconDelegates
        tryCompare(icons, "count", 3)
        for (let index = 0; index < icons.count; ++index)
            compare(icons.itemAt(index).delegateItem, null)
        preview.showBarePanel = false
        tryVerify(function() { return icons.count > 0 && icons.itemAt(0).delegateItem !== null })
    }

    // Out of sight the picture stays drawn and its motion rests.
    function test_previewOutOfSightRests() {
        const preview = createPreview({ previewMode: "horizontal", panelDefinition: definition({ edge: "bottom" }) })
        tryVerify(function() { return preview.panelSceneItem.entriesAnimatable })
        preview.resting = true
        verify(!preview.panelSceneItem.entriesAnimatable)
        verify(preview.panelSceneItem.sceneShown)
    }

    function test_segmentedEdgePanelPreviewDrawsAsTheDesktop_data() {
        const rows = []
        for (const edge of ["bottom", "top", "left", "right"])
            rows.push({ tag: edge, edge: edge, host: "plasma" })
        rows.push({ tag: "bottom-bar", edge: "bottom", host: "bar" })
        return rows
    }

    // A segmented edge panel's or bar's picture is drawn as the desktop
    // draws it: the panel's own look along the whole panel, an Inherited
    // segment showing nothing of its own over it (in a bar not drawn at
    // all), a Solid one its own background.
    function test_segmentedEdgePanelPreviewDrawsAsTheDesktop(data) {
        const entries = edgeEntries.map(function(entry, index) {
            return Object.assign({}, entry, { segmentId: index === edgeEntries.length - 1 ? "files" : "main" })
        })
        const side = data.edge === "left" || data.edge === "right"
        const preview = createPreview({ width: 760, height: 150, contentMargin: 6, edgeHost: data.host,
            previewMode: side ? "vertical" : "horizontal", useProvidedEntries: true, orderedEntries: entries,
            panelDefinition: edgeDefinition(data.edge, { segments: [
                { id: "main", source: "inherited", order: 0, entryIds: [], background: "inherited",
                  corners: "inherited", padding: -1, spacing: -1, presentation: "open", motionProfile: "" },
                { id: "files", source: "custom", order: 1, entryIds: ["terminal"], background: "solid",
                  color: "#883322", corners: "capsule", padding: -1, spacing: -1, presentation: "open",
                  motionProfile: "" }] }) })
        const scene = preview.panelSceneItem
        verify(scene.segmentedScene)
        verify(scene.visualPanel && scene.visualPanel.visible, "the panel's own look is drawn")
        const main = scene.segmentSurfaces.itemAt(0)
        const files = scene.segmentSurfaces.itemAt(1)
        verify(files.visible)
        if (data.host === "bar") {
            verify(scene.surfaceSpanned)
            verify(!main.visible, "a bar's Inherited segment is not drawn")
            return
        }
        verify(scene.edgePanelBand)
        verify(main.visible)
        const own = findChild(main, "procedural-surface-fallback")
        verify(!own || !own.visible, "an Inherited segment draws nothing of its own over the band")
    }

    function test_deepSolidSegmentPreviewDrawnWhole_data() {
        return [{ tag: "bottom", edge: "bottom" }, { tag: "right", edge: "right" }]
    }

    // A Solid segment deeper than its Plasma-held edge panel is drawn whole
    // in the panel's picture, at its own depth: the picture has no panel
    // window to cut it (on the desktop it is fitted to the window's room).
    function test_deepSolidSegmentPreviewDrawnWhole(data) {
        const entries = edgeEntries.map(function(entry, index) {
            return Object.assign({}, entry, { segmentId: index === 0 ? "files" : "main" })
        })
        const side = data.edge === "left" || data.edge === "right"
        const preview = createPreview({ width: 760, height: 400, contentMargin: 6, edgeHost: "plasma",
            previewMode: side ? "vertical" : "horizontal", useProvidedEntries: true, orderedEntries: entries,
            panelDefinition: edgeDefinition(data.edge, { segments: [
                { id: "files", source: "custom", order: 0, entryIds: ["launcher"], background: "solid",
                  color: "#883322", corners: "capsule", padding: 26, spacing: -1, presentation: "open",
                  motionProfile: "" },
                { id: "main", source: "inherited", order: 1, entryIds: [], background: "inherited",
                  corners: "inherited", padding: -1, spacing: -1, presentation: "open", motionProfile: "" }] }) })
        const scene = preview.panelSceneItem
        verify(scene.edgePanelBand)
        const files = scene.segmentSurfaces.itemAt(0)
        const own = side ? files.width : files.height
        verify(own > scene.panelThickness + 20, "the segment is deeper than its panel")
        const background = findChild(files, "segment-own-background")
        verify(background && background.visible)
        tryCompare(background, side ? "width" : "height", own)
        insidePreview(preview, background, Qt.rect(0, 0, background.width, background.height),
                      "the deep segment's background")
    }
}
