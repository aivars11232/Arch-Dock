import QtQuick
import QtQuick.Window
import QtTest
import org.kde.plasma.core as PlasmaCore
import "../plasma-dock-widget/contents/ui" as DockUi

TestCase {
    id: testCase

    name: "DockEntry"
    when: windowShown
    width: 260
    height: 220

    property int lastHoveredIndex: -2
    property var propertiesRequests: []

    Component {
        id: dockEntryComponent

        DockUi.DockEntry {}
    }

    Component {
        id: placeComponent

        Item {}
    }

    // Another panel's decoration seat on the same desktop window.
    Component {
        id: seatComponent

        DropArea {
            property int drops: 0
            keys: ["application/x-archdock-app", "text/uri-list"]
            onDropped: ++drops
        }
    }

    // Real pointer delivery needs a shown window, matching the existing
    // IconPropertiesInteractionHarness pattern.
    Component {
        id: hostWindowComponent

        Window {
            width: 220
            height: 220
            visible: true
            color: "#202833"
        }
    }

    function entry(overrides) {
        const result = {
            appId: "org.example.app",
            stableIdentity: "application.org.example.app",
            displayName: "Example",
            iconName: "application-x-executable",
            pinned: true,
            iconPropertiesSupported: true,
            running: false,
            active: false,
            minimized: false,
            attention: false,
            windowCount: 1
        }
        const additions = overrides || ({})
        for (const key of Object.keys(additions))
            result[key] = additions[key]
        return result
    }

    function createEntry(properties, host) {
        lastHoveredIndex = -2
        propertiesRequests = []
        const values = {
            entry: entry(),
            entryIndex: 1,
            vertical: false,
            baseSize: 60,
            magnification: 1.7,
            magnificationEnabled: true,
            hoveredIndex: -1,
            tileShape: "rounded",
            appearance: "glass",
            showReflection: false,
            showIndicator: true,
            showTooltip: false,
            motion: "scale",
            motionTrigger: "hover",
            motionIntensity: 1,
            motionDuration: 0,
            reducedMotion: true,
            inputEnabled: true,
            editMode: false,
            acceptDrops: true,
            invoke: function() {},
            reorder: function() {},
            pinUrls: function() {},
            setHoveredIndex: function(value) {
                testCase.lastHoveredIndex = value
            },
            openPanelStudio: function() {},
            openIconProperties: function(value) {
                testCase.propertiesRequests.push(value)
            }
        }
        const additions = properties || ({})
        for (const key of Object.keys(additions))
            values[key] = additions[key]
        const item = createTemporaryObject(
            dockEntryComponent, host || testCase, values)
        verify(item !== null)
        wait(0)
        return item
    }

    function createHostedEntry(properties) {
        const window = createTemporaryObject(hostWindowComponent, testCase)
        verify(window !== null)
        verify(waitForRendering(window.contentItem))
        const item = createEntry(properties, window.contentItem)
        item.anchors.centerIn = window.contentItem
        wait(0)
        return item
    }

    // An icon on an edge panel or bar wearing a decoration stands bare: no
    // tile under it while its application's window is focused (nor when it
    // is hovered, the same rule); without a decoration the tile shows.
    function test_iconOnADecorationStandsBare() {
        for (const decorated of [false, true]) {
            const item = createHostedEntry({ entry: entry({ running: true, active: true }),
                                             panelDecorated: decorated })
            const tile = findChild(item, "icon-highlight-tile")
            verify(tile !== null)
            tryCompare(tile, "visible", !decorated, 3000, decorated ? "bare on a decoration" : "a tile without one")
        }
    }

    function test_nameStandsBesideAnEdgePanel_data() {
        return [
            { tag: "bottom", edge: "bottom", location: PlasmaCore.Types.BottomEdge },
            { tag: "top", edge: "top", location: PlasmaCore.Types.TopEdge },
            { tag: "left", edge: "left", location: PlasmaCore.Types.LeftEdge },
            { tag: "right", edge: "right", location: PlasmaCore.Types.RightEdge },
            { tag: "free", edge: "free", free: true }
        ]
    }

    // On an edge panel or a bar the icon's name stands beside the panel, on
    // the desktop's side, in a window of its own, after the tooltip delay and
    // only while the icon is hovered; the tip inside the panel stays off. A
    // free panel keeps its tip.
    function test_nameStandsBesideAnEdgePanel(data) {
        const item = createHostedEntry({ showTooltip: true, nameBesidePanel: !data.free, screenEdge: data.edge })
        const loader = findChild(item, "dockEntryNameTip")
        const tip = findChild(item, "dockEntryToolTip")
        verify(loader !== null && tip !== null)
        mouseMove(item, item.width / 2, item.height / 2)
        if (data.free) {
            tryVerify(function() { return tip.visible }, 3000, "a free panel keeps its tip")
            wait(1200)
            verify(!loader.active, "and opens no window of its own")
            return
        }
        tryVerify(function() { return loader.active && loader.item !== null }, 5000, "the name opens beside the panel")
        tryVerify(function() { return loader.item.visible }, 3000, "the name window shows")
        compare(loader.item.objectName, "nameTipHost")
        compare(loader.item.location, data.location)
        compare(loader.item.text, item.toolTipText)
        verify(!tip.visible, "no tip inside the panel")
        // A press puts it away until the pointer leaves the icon.
        mousePress(item, item.width / 2, item.height / 2)
        tryVerify(function() { return !loader.active }, 3000, "gone on a press")
        mouseRelease(item, item.width / 2, item.height / 2)
        wait(1200)
        verify(!loader.active, "not back while the pointer stays")
        mouseMove(item, -40, -40)
        tryVerify(function() { return !loader.active }, 3000, "gone when the pointer leaves")
        mouseMove(item, item.width / 2, item.height / 2)
        tryVerify(function() { return loader.active }, 5000, "back on the next hover")
        mouseMove(item, -40, -40)
        tryVerify(function() { return !loader.active }, 3000, "and gone again")
    }

    // A click on an application puts the list of its windows away, before it
    // opens or after, until the pointer leaves the icon; so it does for a
    // pinned application whose first window opens under the pointer.
    function test_aClickPutsTheWindowListAway() {
        const windows = [{ windowId: "one", title: "Document", canActivate: true }]
        let opened = 0, closed = 0, launches = 0
        const item = createHostedEntry({
            showTooltip: true, entry: entry({ running: true, windowPreviews: windows }),
            openWindowPreview: function() { ++opened; return true },
            closeWindowPreview: function() { ++closed },
            invoke: function() { ++launches }
        })
        const middle = item.width / 2
        mouseMove(item, middle, middle)
        tryVerify(function() { return opened === 1 }, 3000, "it opens under the pointer")
        mouseClick(item, middle, middle)
        compare(launches, 1)
        compare(closed, 1, "a click puts it away")
        wait(1200)
        compare(opened, 1, "and it stays away while the pointer rests there")
        mouseMove(item, -40, -40)
        mouseMove(item, middle, middle)
        mouseClick(item, middle, middle)
        wait(1200)
        compare(opened, 1, "clicked before it opened")
        item.entry = entry({ running: false, windowPreviews: [] })
        item.entry = entry({ running: true, windowPreviews: windows })
        wait(1200)
        compare(opened, 1, "nor with the application's first window")
        mouseMove(item, -40, -40)
        mouseMove(item, middle, middle)
        tryVerify(function() { return opened === 2 }, 3000, "back on the next hover")
    }

    function test_toolTipOverAnExposedEntryDoesNotTakeItsPress() {
        // A platform may leave only the top of an icon exposed. Qt's
        // unscaled popup can overlap that part when the icon is scaled down.
        let launches = 0
        const item = createHostedEntry({
            showTooltip: true, invoke: function() { ++launches },
            inputContainsPoint: function(point) { return point.y < 20 }
        })
        const tip = findChild(item, "dockEntryToolTip")
        verify(tip !== null)
        tip.parent = item
        tip.x = 0
        tip.y = 0
        tip.delay = 0
        tip.visible = true
        tryVerify(function() { return tip.opened })
        mouseClick(item, 10, 10)
        compare(launches, 1, "an informational tooltip must not take the exposed entry's press")
        tip.close()
    }

    function test_platformInputMaskKeepsTheEntryRectangle() {
        // Visibility narrows the entry's own target; it must never
        // replace that rectangle with an unbounded visible plane.
        const item = createHostedEntry({
            inputContainsPoint: function(point) { return true }
        })
        const target = findChild(item, "dockEntryPointerTarget")
        verify(target !== null)
        compare(target.contains(Qt.point(30, 30)), true)
        for (const point of [Qt.point(-1, 30), Qt.point(61, 30),
                             Qt.point(30, -1), Qt.point(30, 61)])
            compare(target.contains(point), false, "outside the entry stays outside")
    }

    function test_statusEntryCannotLaunchOrOpenApplicationMenu() {
        let launches = 0;
        const item = createHostedEntry({entry: entry({appId: "status:cpu", isStatus: true,
            statusAvailable: true, statusText: "42%"}), invoke: function() { ++launches; }});
        mouseClick(item, 30, 30);
        mouseClick(item, 30, 30, Qt.RightButton);
        compare(launches, 0);
        verify(!item.contextMenuVisible);
        verify(!item.contextInteractionAllowed);
    }

    function test_platformMaskRejectsTheCoveredPartOfTheRealPointerTarget() {
        let launches = 0
        const item = createHostedEntry({invoke: function() { ++launches },
            inputContainsPoint: function(point) { return point.x >= 30 }})
        mouseMove(item, 15, 30)
        mouseClick(item, 15, 30)
        compare(launches, 0, "a rim-covered point cannot launch")
        compare(lastHoveredIndex, -2, "a covered point cannot hover")
        mouseClick(item, 45, 30)
        compare(launches, 1, "the visible part of the same entry stays clickable")
        item.inputContainsPoint = function(point) { return false }
        mouseClick(item, 45, 30, Qt.RightButton)
        verify(!item.contextMenuVisible, "an entirely covered entry has no pointer menu")
    }

    function test_folderExpansionNeverFallsThroughToLaunch() {
        let expansions = 0
        let launches = 0
        let closures = 0
        const item = createHostedEntry({
            entry: entry({ isFolder: true }),
            openFolderExpansion: function(value) { ++expansions; return false },
            closeFolderExpansion: function() { ++closures },
            invoke: function() { ++launches }
        })
        mouseClick(item, 30, 30)
        compare(expansions, 1)
        compare(launches, 0, "a failed expansion cannot launch the folder root")
        verify(!item.requestFolderExpansion())
        compare(expansions, 2)
        item.folderExpandOnClick = false
        mouseClick(item, 30, 30)
        compare(launches, 1, "explicit expand-on-click off preserves normal activation")
        item.editMode = true
        verify(closures > 0)
        verify(!item.requestFolderExpansion())
        compare(expansions, 2)
    }

    function iconStyleDefinition() {
        return {
            format: "org.archdock.icon-style",
            version: 1,
            id: "test-style",
            valid: true,
            loadable: true,
            glyphPolicy: { mode: "original", compatibleOnly: true },
            safeGlyphInset: { left: 0.1, top: 0.1, right: 0.1, bottom: 0.1 },
            layers: {
                rear: [],
                base: [{
                    id: "test-base",
                    kind: "procedural",
                    shape: "rounded-rect",
                    color: "#123456",
                    opacity: 1,
                    inset: 0.05,
                    radius: 0.2,
                    borderColor: "#abcdef",
                    borderWidth: 0.02
                }],
                front: []
            },
            states: [{
                id: "normal",
                rearOpacity: 1,
                baseOpacity: 1,
                frontOpacity: 1,
                glyphOpacity: 1,
                glyphScale: 1,
                borderColor: "#abcdef",
                glowColor: "transparent",
                glowOpacity: 0,
                reflectionOpacity: 0,
                indicatorColor: "#abcdef",
                indicatorOpacity: 0
            }],
            assetPaths: ({})
        }
    }

    function test_magnificationKeepsLogicalBoundsStable() {
        const item = createEntry()
        compare(item.width, 60)
        compare(item.height, 60)
        compare(item.visualScale, 1)
        compare(item.logicalInputRegion.width, 60)
        compare(item.logicalInputRegion.height, 60)

        item.hoveredIndex = 1
        wait(0)

        compare(item.width, 60)
        compare(item.height, 60)
        compare(item.visualScale, 1.7)
        compare(item.logicalInputRegion.width, 60)
        compare(item.logicalInputRegion.height, 60)
    }

    // On an edge panel that holds its icons whole, a hovered icon grows only
    // as far as its tile at rest still fits within the room; with no room
    // given it grows as set.
    function test_growthKeptInsideItsRoom() {
        const rounded = createEntry({ baseSize: 62, magnification: 2.4, hoveredIndex: 1, growthRoom: 38 })
        fuzzyCompare(rounded.visualScale, 38 / 31, 0.01)
        const circle = createEntry({ baseSize: 62, magnification: 2.4, hoveredIndex: 1, growthRoom: 38,
                                     tileShape: "circle" })
        verify(circle.restReach > 31, "a round tile reaches past its cell: " + circle.restReach)
        fuzzyCompare(circle.visualScale, 38 / circle.restReach, 0.01)
        verify(circle.visualScale < rounded.visualScale)
        verify(circle.visualScale * circle.restReach <= 38.5)
        const swollen = createEntry({ baseSize: 62, magnification: 2.4, hoveredIndex: 1, growthRoom: 38,
                                      growthSwell: 1.16 })
        fuzzyCompare(swollen.visualScale, 38 / (31 * 1.16), 0.01)
        const free = createEntry({ baseSize: 62, magnification: 2.4, hoveredIndex: 1, growthRoom: 0 })
        fuzzyCompare(free.visualScale, 2.4, 0.001)
        // A neighbour grows less than the held peak.
        const neighbour = createEntry({ baseSize: 62, magnification: 2.4, hoveredIndex: 2, growthRoom: 38,
                                        magnificationRadius: 2 })
        verify(neighbour.visualScale > 1 && neighbour.visualScale < rounded.visualScale,
               "the neighbour " + neighbour.visualScale + " against the peak " + rounded.visualScale)
    }

    // Held whole by its panel, an icon hops across it only as far as its
    // grown tile still fits; along the panel, and with no hold, its room is
    // the scene's.
    function test_heldIconsHopOnlyAsFarAsTheirTileFits() {
        const geometry = { outwardNormal: { x: 0, y: -1 }, tangentAngle: 0,
                           effectAllowance: { left: 50, right: 50, top: 8, bottom: 8 } }
        const circle = createEntry({ baseSize: 60, magnification: 1.65, growthRoom: 38, tileShape: "circle",
                                     entryGeometry: geometry })
        verify(circle.restReach > 30)
        const room = Math.max(0, 38 / circle.shownMagnification - circle.restReach)
        fuzzyCompare(circle.motionContext.allowance.top, Math.min(8, room), 0.001)
        fuzzyCompare(circle.motionContext.allowance.bottom, Math.min(8, room), 0.001)
        compare(circle.motionContext.allowance.left, 50)
        verify(circle.motionContext.allowance.top < 8, "a round tile hops less than its cell would")
        const free = createEntry({ baseSize: 60, magnification: 1.65, growthRoom: 0, tileShape: "circle",
                                   entryGeometry: geometry })
        compare(free.motionContext.allowance.top, 8)
    }

    // An entry's name can come from another application's window caption
    // (a running app with no desktop file). The tooltip shows it as typed:
    // markup in a name must not become rich text, which can format the
    // tooltip and load images from the network.
    function test_tooltipShowsNamesAsPlainText() {
        const item = createEntry({
            entry: entry({ displayName: "<img src=\"http://example.invalid/x.png\"> <b>Title</b>" })
        })
        verify(item.toolTipText.indexOf("<img") < 0)
        verify(item.toolTipText.indexOf("<\u200Bimg") === 0)
        compare(item.toolTipText.replace(/\u200B/g, ""),
                "<img src=\"http://example.invalid/x.png\"> <b>Title</b>")
        item.entry = entry({ displayName: "Plain name" })
        compare(item.toolTipText, "Plain name")
    }

    function test_entryStateIsForwardedToSharedScene() {
        const item = createEntry({
            entry: entry({ running: true })
        })
        compare(item.iconVisualState, "running")

        item.entry = entry({ active: true, running: true })
        compare(item.iconVisualState, "active")
        item.entry = entry({ minimized: true })
        compare(item.iconVisualState, "minimized")
        item.clickPulse = true
        compare(item.iconVisualState, "pressed")
        item.clickPulse = false
        item.dragging = true
        compare(item.iconVisualState, "drop")
        item.editMode = true
        compare(item.iconVisualState, "edit")
    }

    // An application's mark stays under its icon while the pointer is on it
    // and while it is pressed; an icon whose application is closed has none.
    function test_runningMarkStaysUnderThePointer() {
        const item = createHostedEntry({ entry: entry({ running: true }) })
        const mark = item.meshVisualItem.indicatorItem
        tryVerify(() => mark.visible)
        mouseMove(item, 30, 30)
        tryCompare(item, "iconVisualState", "hover")
        verify(mark.visible, "under the pointer")
        compare(mark.opacity, 1)
        mousePress(item, 30, 30)
        tryCompare(item, "iconVisualState", "pressed")
        verify(mark.visible, "while it is pressed")
        compare(mark.opacity, 1)
        mouseRelease(item, 30, 30)
        item.entry = entry()
        verify(!mark.visible, "nothing runs")
    }

    // A magnified icon may reach past the screen's edge; the mark under it
    // stops at its panel's outer side, on every edge, and stands where it
    // always did while the icon is at rest or the panel is a free one.
    function test_runningMarkStaysOnThePanelWhenItsIconGrows() {
        // How far the mark's outer side lies from the icon's middle.
        const reach = function(item, edge) {
            const mark = item.meshVisualItem.indicatorItem
            const box = mark.mapToItem(item, 0, 0, mark.width, mark.height)
            return edge === "bottom" ? box.y + box.height - 30 : edge === "top" ? 30 - box.y
                : edge === "right" ? box.x + box.width - 30 : 30 - box.x
        }
        for (const edge of ["bottom", "top", "left", "right"]) {
            const item = createHostedEntry({ entry: entry({ running: true }), magnification: 1.65,
                                             vertical: edge === "left" || edge === "right", screenEdge: edge })
            compare(item.baseSize, 60)
            fuzzyCompare(reach(item, edge), 30, 0.01, edge + ": at the cell's edge at rest")
            item.hoveredIndex = 1
            fuzzyCompare(item.visualScale, 1.65, 0.001)
            fuzzyCompare(reach(item, edge), 49.5, 0.01, edge + ": it grows with its icon")
            item.markRoom = 38
            fuzzyCompare(item.visualScale, 1.65, 0.001, "the icon grows as before")
            fuzzyCompare(reach(item, edge), 38, 0.01, edge + ": not past the panel")
            // A cell as large as its panel is thick.
            item.markRoom = 26
            fuzzyCompare(reach(item, edge), 30, 0.01, edge + ": no nearer than at rest")
            item.hoveredIndex = -1
            fuzzyCompare(reach(item, edge), 30, 0.01, edge + ": at rest again")
        }
    }

    // The panel's being seen reaches the icon, whose holograms rest while
    // it is not; the entry's own motion follows sceneVisible as before.
    function test_panelShownIsForwardedToTheIcon() {
        const item = createEntry({})
        verify(item.meshVisualItem.shown)
        item.panelShown = false
        verify(!item.meshVisualItem.shown, "hidden or covered")
        verify(item.sceneVisible, "the entry's own motion is told apart")
        item.panelShown = true
        verify(item.meshVisualItem.shown)
    }

    function test_iconStyleProjectionIsForwardedToSharedScene() {
        const item = createEntry({
            iconStyleDefinition: iconStyleDefinition()
        })
        compare(item.resolvedIconStyleId, "test-style")
    }

    function test_entryOverrideResolutionAffectsOnlyTheSharedVisual() {
        const overrideStyle = iconStyleDefinition()
        overrideStyle.id = "override-style"
        const item = createEntry({
            iconStyleDefinition: iconStyleDefinition(),
            entry: entry({
                resolvedGlyph: "utilities-terminal",
                tileEnabled: false
            }),
            iconOverrideResolution: ({
                overrideApplied: true,
                resolvedGlyph: "utilities-terminal",
                tileEnabled: false,
                iconStyleDefinition: overrideStyle
            })
        })
        compare(item.resolvedIconStyleId, "override-style")
        compare(item.resolvedIconSource, "utilities-terminal")
        compare(item.tileRenderingEnabled, false)
    }

    function test_iconPropertiesUsesStableEntryAndDismissesThePopup() {
        const item = createEntry()
        verify(item.iconPropertiesActionVisible)
        verify(item.openEntryContextMenu())
        tryCompare(item, "contextMenuVisible", true)

        verify(item.requestIconProperties())
        tryCompare(item, "contextMenuVisible", false)
        compare(propertiesRequests.length, 1)
        compare(propertiesRequests[0].stableIdentity,
                "application.org.example.app")
    }

    function motionProfile(overrides) {
        const result = {
            id: "test-motion",
            name: "Test Motion",
            valid: true,
            target: "icon",
            trigger: "hover-hold",
            timing: { baseDuration: 200, speedScale: 1, startDelay: 0 },
            tracks: [{
                id: "travel",
                property: "translate-y",
                from: 0,
                to: -24,
                easing: "linear",
                duration: 80,
                delay: 0,
                phase: 0,
                direction: "normal",
                repeat: 1,
                intensityScale: 1,
                blend: "replace",
                priority: 0
            }],
            rendererRequirements: ["procedural2d"],
            reducedMotion: { mode: "none" },
            totalDuration: 80,
            continuous: false
        }
        const additions = overrides || ({})
        for (const key of Object.keys(additions))
            result[key] = additions[key]
        return result
    }

    // A visual transform must never move the logical pointer target. This is
    // the boundary that keeps profile motion from stealing clicks.
    function test_profileMotionNeverMovesTheLogicalInputRegion() {
        const item = createEntry({ reducedMotion: false })
        // The hit-area guarantee belongs to the controller, so bind it there
        // directly rather than through the effect-selection gate.
        item.motionController.profiles = [motionProfile()]
        wait(0)
        compare(item.logicalInputRegion.x, 0)
        compare(item.logicalInputRegion.y, 0)
        compare(item.logicalInputRegion.width, 60)
        compare(item.logicalInputRegion.height, 60)

        item.motionController.hovered = true
        wait(0)
        compare(item.motionController.activeTracks.length, 1)

        // Let the track travel, then confirm the entry itself never moved.
        tryVerify(function() {
            return item.motionController.channelValue("icon", "translate-y")
                < -2
        }, 2000)

        compare(item.width, 60)
        compare(item.height, 60)
        compare(item.x, 0)
        compare(item.y, 0)
        compare(item.logicalInputRegion.x, 0)
        compare(item.logicalInputRegion.y, 0)
        compare(item.logicalInputRegion.width, 60)
        compare(item.logicalInputRegion.height, 60)
    }

    // Composed scale is a visual transform too, and must not resize the entry.
    function test_profileScaleDoesNotResizeTheEntry() {
        const item = createEntry({ reducedMotion: false })
        item.motionController.profiles = [motionProfile({
                id: "grow",
                tracks: [{
                    id: "swell",
                    property: "scale",
                    from: 1,
                    to: 2,
                    easing: "linear",
                    duration: 80,
                    delay: 0,
                    phase: 0,
                    direction: "normal",
                    repeat: 1,
                    intensityScale: 1,
                    blend: "replace",
                    priority: 0
                }]
        })]
        wait(0)
        item.motionController.hovered = true
        wait(0)
        tryVerify(function() {
            return item.motionController.channelValue("icon", "scale") > 1.2
        }, 2000)

        compare(item.width, 60)
        compare(item.height, 60)
        compare(item.logicalInputRegion.width, 60)
        compare(item.logicalInputRegion.height, 60)
    }

    function test_pointerHandlersDispatchTruthfulMotionEvents() {
        const item = createHostedEntry({ reducedMotion: false })
        const seen = []
        item.motionController.eventDispatched.connect(function(name) {
            seen.push(name)
        })

        mouseMove(item, 30, 30)
        mouseClick(item, 30, 30)
        wait(0)

        verify(seen.indexOf("click") >= 0)
        // A click asks for a launch; it never reports one as succeeded.
        verify(seen.indexOf("launch-requested") >= 0)
        verify(seen.indexOf("launch-succeeded") < 0)
        verify(seen.indexOf("launch-failed") < 0)
    }

    function test_runningTransitionsAreReportedTruthfully() {
        const item = createEntry({ reducedMotion: false })
        const seen = []
        item.motionController.eventDispatched.connect(function(name) {
            seen.push(name)
        })

        // Running is continuous: the controller carries it as state, which is
        // what a `running-started` trigger reads.
        item.entry = entry({ running: true })
        wait(0)
        compare(item.motionController.running, true)
        verify(seen.indexOf("running-stopped") < 0)

        // Stopping is a discrete transition and is dispatched as an event.
        item.entry = entry({ running: false })
        wait(0)
        compare(item.motionController.running, false)
        verify(seen.indexOf("running-stopped") >= 0)
    }

    // Choosing the application is in the menu of every icon with a file behind
    // it, an application's, a folder's or a document's.
    function test_theMenuOffersToChooseTheApplication() {
        const requests = [];
        const item = createHostedEntry({
            entry: entry({ canNewInstance: true, canOpenWith: true }),
            invoke: function(method, appId) { requests.push({ method: method, appId: appId }); }
        });
        verify(item.openEntryContextMenu());
        tryCompare(item, "contextMenuVisible", true);
        const choose = findChild(item, "openWithAction");
        verify(choose !== null && choose.visible);
        verify(waitForRendering(choose));
        mouseClick(choose, choose.width / 2, choose.height / 2);
        tryCompare(item, "contextMenuVisible", false);
        compare(requests, [{ method: "openDockEntryWith", appId: item.entry.appId }]);
        item.entry = entry({ canOpenWith: false });
        verify(!item.requestOpenWith());
    }

    function test_desktopActionsUseTheNamedBackendRouteAndReleaseTheMenu() {
        let requests = []
        let menuGuard = false
        const item = createHostedEntry({
            entry: entry({ canNewInstance: true, canPin: true,
                desktopActions: [{ id: "Write", text: "Write note", iconName: "document-new" }] }),
            invoke: function(method, appId, action) {
                requests.push({ method: method, appId: appId, action: action })
            },
            setEntryGuard: function(index, name, active) {
                if (name === "menu") menuGuard = active
            }
        })
        verify(item.openEntryContextMenu())
        tryCompare(item, "contextMenuVisible", true)
        verify(menuGuard)
        const newInstance = findChild(item, "newInstanceAction")
        verify(newInstance !== null && newInstance.visible)
        verify(waitForRendering(newInstance))
        mouseClick(newInstance, newInstance.width / 2, newInstance.height / 2)
        tryCompare(item, "contextMenuVisible", false)
        verify(!menuGuard)
        compare(requests.length, 1)
        compare(requests[0].method, "launchDockEntry")
        compare(requests[0].appId, item.entry.appId)
        compare(requests[0].action, "")
        verify(item.openEntryContextMenu())
        tryCompare(item, "contextMenuVisible", true)
        const named = findChild(item, "desktopAction-Write")
        verify(named !== null && named.visible)
        verify(waitForRendering(named))
        mouseClick(named, named.width / 2, named.height / 2)
        tryCompare(item, "contextMenuVisible", false)
        verify(!menuGuard)
        compare(requests.length, 2)
        compare(requests[1].method, "launchDockEntry")
        compare(requests[1].appId, item.entry.appId)
        compare(requests[1].action, "Write")
        // An action name is shown as typed, never as markup.
        item.entry = entry({ canNewInstance: true,
            desktopActions: [{ id: "Tag", text: "<img src=\"http://example.invalid/x.png\"> Tag" }] })
        verify(item.openEntryContextMenu())
        tryCompare(item, "contextMenuVisible", true)
        const tagged = findChild(item, "desktopAction-Tag")
        verify(tagged !== null)
        compare(tagged.text, "<\u200Bimg src=\"http://example.invalid/x.png\"> Tag")
        // The menu stays open here; inputEnabled = false below closes it.
        compare(findChild(item, "openWithAction").visible, false, "nothing behind the icon to open")
        item.entry = entry({ canNewInstance: true, desktopActions: [] })
        verify(!item.requestDesktopAction("Write"))
        verify(item.openEntryContextMenu())
        item.inputEnabled = false
        tryCompare(item, "contextMenuVisible", false)
        verify(!menuGuard)
        verify(!item.requestDesktopAction(""))
        compare(requests.length, 2)
    }

    function test_transientMenusHideInvalidActionsAndUseIndividualWindowRoute() {
        const item = createHostedEntry({ entry: entry({
            pinned: false, running: true, iconPropertiesSupported: false,
            canPin: false, canNewInstance: false, windowCount: 2,
            windowPreviews: [
                { windowId: "one", canActivate: true, canMinimize: true, canClose: true },
                { windowId: "two", canActivate: true, canMinimize: true, canClose: true }
            ]
        }) })
        verify(item.openEntryContextMenu())
        tryCompare(item, "contextMenuVisible", true)
        verify(!findChild(item, "newInstanceAction").visible)
        verify(!findChild(item, "pinEntryAction").visible)
        verify(!findChild(item, "iconPropertiesAction").visible)
        verify(!findChild(item, "minimizeEntryAction").visible)
        verify(findChild(item, "closeEntryAction").visible)
        verify(findChild(item, "showWindowPreviewAction").visible)
        verify(!item.requestDesktopAction(""))
        const changed = Object.assign({}, item.entry)
        changed.windowPreviews = [{ windowId: "one", canActivate: true,
            canMinimize: false, canClose: false }]
        changed.windowCount = 1
        item.entry = changed
        verify(!findChild(item, "closeEntryAction").visible)
        verify(!findChild(item, "minimizeEntryAction").visible)
    }

    function test_windowPreviewUsesItsOwnRouteAndHonorsInteractionGuards() {
        let requests = []
        let launches = 0
        let menuGuardAtPreviewClose = []
        const item = createHostedEntry({
            entry: entry({ running: true, windowPreviews: [
                { windowId: "one", title: "Document", canActivate: true }
            ] }),
            openWindowPreview: function(candidate, keyboard) {
                requests.push({ appId: candidate.appId, keyboard: keyboard })
                return true
            },
            invoke: function() { ++launches },
            closeWindowPreview: function() {
                menuGuardAtPreviewClose.push(item.contextMenuVisible)
            }
        })
        verify(item.windowPreviewAvailable)
        verify(item.openEntryContextMenu())
        tryCompare(item, "contextMenuVisible", true)
        compare(menuGuardAtPreviewClose.length, 1)
        compare(menuGuardAtPreviewClose[0], true)
        const action = findChild(item, "showWindowPreviewAction")
        verify(action !== null)
        verify(action.visible)
        verify(item.requestWindowPreview(true))
        tryCompare(item, "contextMenuVisible", false)
        compare(requests.length, 1)
        compare(requests[0].appId, item.entry.appId)
        compare(requests[0].keyboard, true)
        compare(launches, 0)
        item.editMode = true
        verify(!item.requestWindowPreview(false))
        item.editMode = false
        item.entry = entry({ windowPreviews: [] })
        verify(!item.windowPreviewAvailable)
        verify(!item.requestWindowPreview(true))
        compare(requests.length, 1)
    }

    function test_runningOnlyEditAndDragStatesCannotOpenProperties() {
        const runningOnly = createEntry({
            entry: entry({
                pinned: false,
                running: true,
                iconPropertiesSupported: false
            })
        })
        verify(!runningOnly.iconPropertiesActionVisible)
        verify(!runningOnly.requestIconProperties())
        compare(propertiesRequests.length, 0)

        const supported = createEntry()
        supported.editMode = true
        verify(!supported.openEntryContextMenu())
        verify(!supported.requestIconProperties())
        supported.editMode = false
        supported.dragging = true
        verify(!supported.openEntryContextMenu())
        verify(!supported.requestIconProperties())
        compare(propertiesRequests.length, 0)
    }
    function test_pointerReorder_data() {
        return [
            { tag: "commit", allowed: true, edit: false, accept: true },
            { tag: "backend-refusal", allowed: false, edit: false, accept: true },
            { tag: "edit-mode", allowed: true, edit: true, accept: true },
            { tag: "drops-disabled", allowed: true, edit: false, accept: false }
        ]
    }

    function test_pointerReorder(data) {
        const host = createTemporaryObject(hostWindowComponent, testCase, { width: 400 })
        verify(host !== null)
        verify(waitForRendering(host.contentItem))
        const calls = []
        const source = createEntry({ x: 20, y: 40,
            entry: entry({ appId: "source" }), magnificationEnabled: false }, host.contentItem)
        const target = createEntry({ x: 150, y: 40,
            entry: entry({ appId: "target" }), magnificationEnabled: false,
            editMode: data.edit, acceptDrops: data.accept,
            reorder: function(from, before) {
                calls.push([from, before]); return data.allowed
            }
        }, host.contentItem)
        wait(50)
        mousePress(source, 20, 20)
        mouseMove(source, 50, 20, 20)
        mouseMove(source, 180, 20, 20)
        wait(30)
        compare(calls.length, 0, "hover alone must not persist a reorder")
        mouseRelease(source, 180, 20)
        wait(30)
        compare(calls.length, data.edit || !data.accept ? 0 : 1)
        if (calls.length) compare(JSON.stringify(calls[0]), '["source",""]', "past the last icon")
        compare(source.dragging, false, "release clears the drag guard")
        mouseMove(host.contentItem, 350, 180)
        wait(20)
        compare(target.iconVisualState, data.edit ? "edit" : "normal", "target highlight clears")
    }

    function test_iconLetGoBetweenIcons_data() {
        return [
            { tag: "in-the-gap", x: 206, seat: false, calls: ["first", "third"] },
            { tag: "in-the-gap-nearer-the-icon-before", x: 190, seat: false, calls: ["first", "third"] },
            { tag: "last-icon-in-the-first-gap", moved: 2, x: 70, seat: false, calls: ["third", "second"] },
            { tag: "past-the-last-icon", x: 300, seat: false, calls: ["first", ""] },
            { tag: "before-the-first-icon", moved: 2, x: 20, seat: false, calls: ["third", "first"] },
            { tag: "beside-its-neighbour", moved: 2, x: 170, seat: false, calls: [] },
            { tag: "above-an-icon", x: 250, y: -15, seat: false, calls: ["first", "third"] },
            { tag: "at-its-own-place", x: 50, seat: false, calls: [] },
            { tag: "just-beside-its-own-place", x: 90, seat: false, calls: [] },
            { tag: "on-the-seat", x: 206, seat: true, calls: ["seat", "first"] },
            { tag: "out-of-the-seat", x: 206, seated: true, seat: false, calls: ["seat", "", "first", "third"] }
        ]
    }

    // As a panel holds them, each icon in a place of its own: let go beside
    // the others, an icon moves to that side of the nearest; at its own place
    // it stays, and the decoration's seat comes first. One taken out of the seat
    // leaves it.
    function test_iconLetGoBetweenIcons(data) {
        const host = createTemporaryObject(hostWindowComponent, testCase, { width: 400 })
        verify(host !== null)
        verify(waitForRendering(host.contentItem))
        const calls = []
        const items = []
        const names = ["first", "second", "third"]
        for (let index = 0; index < names.length; ++index) {
            const place = createTemporaryObject(placeComponent, host.contentItem,
                                                { x: 20 + index * 100, y: 40, width: 60, height: 60 })
            verify(place !== null)
            items.push(createEntry({ entry: entry({ appId: names[index] }), entryIndex: index,
                magnificationEnabled: false,
                seated: data.seated === true && index === 0,
                panelEntries: function() { return items },
                overSeat: function(point) { return data.seat && Math.abs(point.x - data.x) < 1 },
                setSeat: function(appId) { calls.push("seat", appId) },
                reorder: function(from, before) { calls.push(from, before); return true } }, place))
        }
        wait(50)
        const source = items[data.moved || 0]
        const x = data.x - 20 - 100 * (data.moved || 0)
        const y = data.y === undefined ? 30 : data.y
        mousePress(source, 20, 20)
        mouseMove(source, 100, 20, 20)
        mouseMove(source, x, y, 20)
        wait(30)
        compare(calls.length, 0, "nothing moves before the icon is let go")
        mouseRelease(source, x, y)
        wait(30)
        compare(JSON.stringify(calls), JSON.stringify(data.calls))
        compare(source.dragging, false)
    }

    // Let go far from its own panel's icons, over another panel's icon or
    // seat on the same desktop, an icon stays where it is and the other panel
    // is told nothing.
    function test_iconLetGoOnAnotherPanelChangesNothing() {
        const host = createTemporaryObject(hostWindowComponent, testCase, { width: 600 })
        verify(host !== null)
        verify(waitForRendering(host.contentItem))
        const calls = []
        const own = []
        const reorder = function(from, before) { calls.push(from, before); return true }
        const source = createEntry({ x: 20, y: 40, entry: entry({ appId: "source" }),
            magnificationEnabled: false, reorder: reorder,
            panelEntries: function() { return own } }, host.contentItem)
        own.push(source)
        createEntry({ x: 300, y: 40, entry: entry({ appId: "other" }),
            magnificationEnabled: false, reorder: reorder }, host.contentItem)
        const seat = createTemporaryObject(seatComponent, host.contentItem,
                                           { x: 450, y: 40, width: 80, height: 80 })
        verify(seat !== null)
        wait(50)
        for (const x of [310, 470]) {
            mousePress(source, 20, 20)
            mouseMove(source, 100, 20, 20)
            mouseMove(source, x, 20, 20)
            wait(30)
            mouseRelease(source, x, 20)
            wait(30)
            compare(calls.length, 0)
            compare(seat.drops, 0)
            compare(source.dragging, false)
        }
    }

    // Two icons in places of their own, as a panel holds them, and the one
    // hovered number the panel keeps for them.
    property int panelHovered: -1
    function hoverPair() {
        const host = createTemporaryObject(hostWindowComponent, testCase, { width: 400 })
        verify(host !== null)
        verify(waitForRendering(host.contentItem))
        panelHovered = -1
        const items = []
        for (let index = 0; index < 2; ++index) {
            const place = createTemporaryObject(placeComponent, host.contentItem,
                                                { x: 40 + index * 160, y: 80, width: 60, height: 60 })
            verify(place !== null)
            items.push(createEntry({ entry: entry({ appId: "icon-" + index }), entryIndex: index,
                magnificationEnabled: false,
                hoveredIndex: Qt.binding(function() { return testCase.panelHovered }),
                setHoveredIndex: function(value) { testCase.panelHovered = value } }, place))
        }
        wait(50)
        return items
    }

    // An icon before the hovered one comes or goes: the hover stays with the
    // icon under the resting pointer.
    function test_hoverFollowsItsIconToANewPlace() {
        const icon = hoverPair()[0]
        mouseMove(icon, 30, 30)
        tryCompare(testCase, "panelHovered", 0)
        icon.entryIndex = 4
        compare(panelHovered, 4)
        mouseMove(icon, 30, -60)
        tryCompare(testCase, "panelHovered", -1)
        icon.entryIndex = 5
        compare(panelHovered, -1, "an icon the pointer is not on takes no hover")
    }

    // An icon that takes no input is not hovered, whichever icons come or go
    // before it while the pointer rests there.
    function test_iconWithoutInputTakesNoHover() {
        const icon = hoverPair()[0]
        mouseMove(icon, 30, 30)
        tryCompare(testCase, "panelHovered", 0)
        icon.inputEnabled = false
        compare(panelHovered, -1)
        icon.entryIndex = 3
        compare(panelHovered, -1)
    }

    // The right button is for the icon's menu, also when the pointer slides a
    // little while it is held: the icon is not taken along.
    function test_rightPressThatSlidesOpensTheMenu() {
        const calls = []
        const item = createHostedEntry({ magnificationEnabled: false,
                                         reorder: function(from, before) { calls.push(before); return true } })
        // (A drag begins past half a grid unit.)
        const slide = function(icon, button) {
            mousePress(icon, 10, 30, button)
            for (const x of [18, 28, 38, 48])
                mouseMove(icon, x, 30, 20, button)
        }
        slide(item, Qt.RightButton)
        verify(!item.dragging)
        mouseRelease(item, 48, 30, Qt.RightButton)
        tryCompare(item, "contextMenuVisible", true)
        compare(calls.length, 0)

        // The left button takes it.
        const taken = createHostedEntry({ magnificationEnabled: false })
        slide(taken, Qt.LeftButton)
        verify(taken.dragging)
        mouseRelease(taken, 48, 30)
    }

    // The right button, pressed on an icon that is dragged, gives the drag up:
    // the icon goes nowhere, and neither its menu nor its application opens.
    // The next drag is as ever.
    function test_rightButtonGivesUpADrag() {
        const calls = []
        let launches = 0
        const item = createHostedEntry({ magnificationEnabled: false, invoke: function() { ++launches },
                                         reorder: function(from, before) { calls.push(before); return true } })
        const drag = function() {
            mousePress(item, 10, 30)
            for (const x of [18, 28, 38, 48])
                mouseMove(item, x, 30, 20, Qt.LeftButton)
            verify(item.dragging)
        }
        drag()
        mousePress(item, 48, 30, Qt.RightButton)
        verify(!item.dragging, "given up")
        mouseMove(item, 20, 30, 20, Qt.LeftButton | Qt.RightButton)
        verify(!item.dragging, "and not taken up again under the held buttons")
        mouseRelease(item, 20, 30, Qt.RightButton)
        mouseMove(item, 48, 30, 20, Qt.LeftButton)
        verify(!item.dragging)
        mouseRelease(item, 48, 30)
        wait(50)
        compare(calls.length, 0)
        compare(launches, 0)
        verify(!item.contextMenuVisible)

        drag()
        mouseRelease(item, 48, 30)
        verify(!item.dragging)
        mouseClick(item, 30, 30)
        compare(launches, 1)
    }

    // An icon that takes no input does nothing when pressed and takes no
    // focus, and is drawn in its colours: KDE draws an icon grey and faint
    // when it, or an item it is in, is disabled.
    function test_iconWithoutInputDoesNothingAndKeepsItsColours() {
        let launches = 0
        const item = createHostedEntry({ inputEnabled: false, invoke: function() { ++launches } })
        compare(item.meshVisualItem.glyphItem.enabled, true)
        mouseClick(item, 30, 30)
        mouseClick(item, 30, 30, Qt.RightButton)
        compare(launches, 0)
        verify(!item.contextMenuVisible)
        verify(!item.activeFocus && !item.activeFocusOnTab)
        compare(item.activateEntry(), false, "nor from the keyboard or a screen reader")

        // Switched off under a held button, the press is over.
        item.inputEnabled = true
        mousePress(item, 30, 30)
        verify(findChild(item, "dockEntryPointerTarget").pressed)
        item.inputEnabled = false
        verify(!findChild(item, "dockEntryPointerTarget").pressed)
        mouseRelease(item, 30, 30)
        compare(launches, 0)
        verify(!item.activeFocus)
        compare(item.meshVisualItem.glyphItem.enabled, true)
    }

    // The hovered icon goes away: nothing is hovered, unless another icon is.
    function test_hoverEndsWithItsIcon() {
        const items = hoverPair()
        mouseMove(items[0], 30, 30)
        tryCompare(testCase, "panelHovered", 0)
        items[0].destroy()
        tryCompare(testCase, "panelHovered", -1)

        const others = hoverPair()
        mouseMove(others[1], 30, 30)
        tryCompare(testCase, "panelHovered", 1)
        others[0].entryIndex = 1
        others[0].destroy()
        wait(50)
        compare(panelHovered, 1, "an icon the pointer is not on ends no hover")
    }

    // The leave of one icon may come after the enter of the next.
    function test_lateLeaveKeepsTheNextIconsHover() {
        const icon = hoverPair()[0]
        mouseMove(icon, 30, 30)
        tryCompare(testCase, "panelHovered", 0)
        panelHovered = 1
        mouseMove(icon, 30, -60)
        tryCompare(findChild(icon, "dockEntryPointerTarget"), "containsMouse", false)
        compare(panelHovered, 1)
    }

    // Dragged a little and let go at its own place, the icon is hovered still.
    function test_iconLetGoAtItsOwnPlaceStaysHovered() {
        const icon = hoverPair()[0]
        mousePress(icon, 20, 20)
        mouseMove(icon, 50, 20, 20)
        mouseMove(icon, 90, 20, 20)
        verify(icon.dragging)
        mouseMove(icon, 30, 20, 20)
        mouseRelease(icon, 30, 20)
        verify(!icon.dragging)
        compare(panelHovered, 0)
    }

    // The Sort By or Icon Size in use picked once more stays ticked: the
    // panel's answer is the same then, and nothing sets the tick again.
    function test_folderViewPickedAgainKeepsItsTick_data() {
        return [
            { tag: "sort", used: "folder-sort-type", other: "folder-sort-date",
              view: { sort: "type" }, next: { sort: "date" } },
            { tag: "size", used: "folder-size-very-small", other: "folder-size-small",
              view: { iconSize: "very-small" }, next: { iconSize: "small" } }
        ]
    }
    function test_folderViewPickedAgainKeepsItsTick(data) {
        const picked = []
        const item = createHostedEntry({ entry: entry({ isFolder: true, folderView: data.view }),
            setFolderView: function(appId, values) { picked.push(values) } })
        // The rows are clicked without their menu open: a submenu's window
        // counts on the window of the menu above it.
        const used = findChild(item, data.used)
        const other = findChild(item, data.other)
        verify(used !== null && used.checked)
        verify(other !== null && !other.checked)
        used.animateClick()
        tryCompare(picked, "length", 1)
        compare(JSON.stringify(picked), JSON.stringify([data.view]))
        verify(used.checked, "still ticked")
        item.entry = entry({ isFolder: true, folderView: data.next })
        verify(other.checked && !used.checked, "another choice moves the tick")
    }

    // A choice Arch Dock refuses leaves the folder's view as it was: the menu
    // opened again ticks what is in use, not what was picked.
    function test_refusedFolderViewIsNotTicked_data() {
        return [
            { tag: "sort", pick: "folder-sort-date", used: "folder-sort-name" },
            { tag: "size", pick: "folder-size-tiny", used: "folder-size-small-medium" },
            { tag: "descending", pick: "folder-descending", used: "folder-sort-name" },
            { tag: "folders first", pick: "folder-folders-first", used: "folder-sort-name" },
            { tag: "previews", pick: "folder-previews", used: "folder-sort-name" }
        ]
    }
    function test_refusedFolderViewIsNotTicked(data) {
        let picked = 0
        const item = createHostedEntry({ entry: entry({ isFolder: true, folderView: {} }),
            setFolderView: function() { ++picked } })
        // The rows are clicked without their menu open, as above.
        const icons = findChild(item, "folderIconsMenu")
        const choice = findChild(item, data.pick)
        const used = findChild(item, data.used)
        verify(icons !== null && choice !== null && used !== null && used.checked)
        const before = choice.checked
        choice.animateClick()
        tryVerify(function() { return picked === 1 })
        compare(choice.checked, !before, "the click moves the tick")
        icons.parent = item
        icons.open()
        tryCompare(icons, "opened", true)
        compare(choice.checked, before, "the choice refused")
        verify(used.checked, "the one in use")
        icons.close()
        tryCompare(icons, "visible", false)
    }
}
