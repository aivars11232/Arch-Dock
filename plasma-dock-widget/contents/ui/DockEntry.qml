import QtQuick
import QtQuick.Controls as QQC2
import ArchDock.Rendering 1.0
import org.kde.kirigami as Kirigami
import "FreeEntryPolicy.js" as FreeEntryPolicy

// One entry in the dock applet: its icon (IconScene) with magnification and
// indicator, and everything a user does to it. Click launches or raises it,
// and the context menu offers its desktop actions, window previews, folder
// contents and Icon Properties. Dragging reorders it, and launch outcomes
// are reported truthfully. Menus and drags hold the panel open while they
// last.
Item {
    id: root

    required property var entry
    required property int entryIndex
    required property bool vertical
    required property real baseSize
    required property real magnification
    required property bool magnificationEnabled
    required property int hoveredIndex
    required property string tileShape
    property var tileSettings: ({})
    // A free panel's path: the stand on the path, the icon above it.
    property bool pedestalOnPath: false
    // A piece of the panel's decoration for the stand to wear (the scene's
    // StandPiece2D), or null.
    property QtObject standPiece: null
    // How far the panel lets it swing to one side just now where it hangs by
    // its top (PanelScene.iconsSwing), in degrees.
    property real swung: 0
    // The panel wears a decoration: the icon stands on it bare unless a tile
    // is picked for it (IconScene.panelDecorated).
    property bool panelDecorated: false
    // The screen edge an edge panel stands on (IconScene.screenEdge).
    property string screenEdge: "bottom"
    // On an edge panel or a bar the icon's name stands beside the panel, on
    // the desktop's side, in a small window of its own (NameTipHost): drawn in
    // the panel's window it landed over the icons. A free panel keeps the tip
    // in its own full-screen window.
    property bool nameBesidePanel: false
    // Its stand stands on the panel (IconScene.standsOnPanel).
    property bool standsOnPanel: true
    // How thick its panel is, which its stand fits within (IconScene.panelThickness).
    property real panelThickness: 0
    required property string appearance
    required property bool showReflection
    required property bool showIndicator
    required property bool showTooltip
    required property string motion
    required property string motionTrigger
    required property real motionIntensity
    required property int motionDuration
    required property bool reducedMotion
    // Validated animation profiles bound to this entry, plus the catalog used
    // to resolve reduced-motion substitutes.
    property var animationProfiles: []
    property var animationCatalog: ({})
    // False while the panel cannot be seen. Continuous motion is pointless then
    // and costs frames, so the controller withdraws every track.
    property bool sceneVisible: true
    // False while the panel cannot be seen at all (hidden, or covered by
    // windows), whatever this entry's place on its track: its holograms rest.
    property bool panelShown: true
    property bool meshVisualActive: false
    // How deep, and in what shape, the 3D scene makes the icon's solid.
    property real solidDepth: 0
    property string solidRelief: "auto"
    // 3D icons on a flat panel: the solid drawn in the icon's own 3D view.
    property bool solidOnFlat: false
    property real solidTurn: 15
    property real solidLighting: 0.5
    property string motionContextKey: ""
    readonly property var meshVisualItem: visual
    property real motionSpeed: 1
    required property bool inputEnabled
    // Whether it is there to be seen: what plays as it appears starts with that.
    property bool revealed: inputEnabled
    property var inputContainsPoint: function(point) { return true }
    required property bool editMode
    // Dragged to a new place in edit mode too (a bar's own edit mode).
    property bool reordersInEditMode: false
    required property bool acceptDrops
    required property var invoke
    required property var reorder
    // How a folder's opening shows its contents (Icons in the menu).
    property var setFolderView: function(appId, values) {}
    required property var pinUrls
    required property var setHoveredIndex
    required property var openPanelStudio
    required property var openIconProperties
    // Reports this entry's interaction guards to the panel, which is what
    // stops the panel closing underneath an open menu or an active drag.
    // Defaulted rather than required so an existing host that does not yet
    // collect guards keeps working unchanged.
    property var setEntryGuard: function(index, name, active) {}
    property var openWindowPreview: function(entry, keyboard) { return false }
    property var closeWindowPreview: function() {}
    property bool folderExpandOnClick: true
    property var openFolderExpansion: function(entry) { return false }
    property var closeFolderExpansion: function() {}
    readonly property bool windowPreviewAvailable: Boolean(
        entry && entry.windowPreviews && entry.windowPreviews.length > 0)
    property var iconStyleDefinition: ({})
    property var iconOverrideResolution:
        entry && entry.iconOverrideResolution
        ? entry.iconOverrideResolution : ({})

    activeFocusOnTab: false
    Accessible.role: Accessible.Button
    Accessible.name: String(entry.displayName || entry.label || entry.appId || "")
    Accessible.focusable: activeFocusOnTab
    Accessible.onPressAction: activateEntry()
    Keys.onReturnPressed: activateEntry()
    Keys.onEnterPressed: activateEntry()
    Keys.onSpacePressed: activateEntry()
    Keys.onMenuPressed: { if (inputEnabled && entry.isStatus !== true) openEntryContextMenu() }
    Keys.onPressed: event => {
        if (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier)
                && inputEnabled && entry.isStatus !== true) {
            openEntryContextMenu()
            event.accepted = true
        }
    }

    function activateEntry() {
        if (!inputEnabled || dragging || entry.isStatus === true) return false
        dispatchMotionEvent("click")
        if (entry.isFolder === true && folderExpandOnClick) {
            requestFolderExpansion()
            return true
        }
        closeWindowPreview()
        dispatchMotionEvent("launch-requested")
        invoke("activateDockEntry", entry.appId, reportLaunchOutcome)
        return true
    }

    function updateTabFocus() {
        const available = Boolean(inputEnabled && entry && entry.isStatus !== true)
        // Qt refuses to withdraw an item that still owns active focus.
        if (!available) focus = false
        activeFocusOnTab = available
    }
    onEntryChanged: updateTabFocus()
    Component.onCompleted: updateTabFocus()

    // How far magnification reaches and how it decays: one icon by default,
    // so a hover moves the hovered icon alone; a wider reach spreads it to
    // the neighbours.
    property real magnificationRadius: 1.0
    property string magnificationFalloff: "linear"
    readonly property int indexDistance: hoveredIndex < 0 ? 99 : Math.abs(hoveredIndex - entryIndex)
    readonly property real influence: !magnificationEnabled || hoveredIndex < 0
        ? 0 : MotionChannels.magnificationInfluence(
            indexDistance, magnificationRadius, magnificationFalloff)
    // An edge panel with no window past it (one that hides, or a bar whose
    // dock stays inside it) holds its icons whole: half its thickness from
    // its middle (0: no limit), with the swell of the chosen animation and
    // the hop it leaves room for. The icon grows only as far as its tile at
    // rest still fits there; neighbours follow the smaller peak.
    property real growthRoom: 0
    property real growthSwell: 1
    property real growthHop: 0
    // How far the icon reaches from its middle at rest, its tile included.
    readonly property real restReach: Number(visual.restReach) || 0
    readonly property real shownMagnification: growthRoom > 0
        ? MotionChannels.magnificationWithin(2 * growthRoom, baseSize, restReach,
                                             magnification, growthSwell, growthHop)
        : magnification
    readonly property real hoverScale: MotionChannels.magnificationScale(
        shownMagnification, influence)
    // How far an edge panel reaches from its icons' middle toward the
    // screen's edge (0: no limit). A magnified icon may grow past that edge;
    // the mark under it stops there, or it would be drawn off the screen.
    property real markRoom: 0
    readonly property real markGrowth: magnificationLayer.scale * iconMotion.scale
        * (vertical ? iconMotion.scaleX : iconMotion.scaleY)
    readonly property real markInset: markRoom > 0 && markGrowth > 1
        ? Math.max(0, baseSize / 2 - Math.max(baseSize / 2, markRoom) / markGrowth) : 0
    property bool clickPulse: false
    property bool dragging: false
    // The right button, pressed while an icon is dragged, gives the drag up:
    // nothing more is taken from the buttons until the next press.
    property bool dragGivenUp: false
    // The icons of this panel, this one too. The panel's scene holds each in
    // a place of its own, so it names them; elsewhere they stand side by side.
    property var panelEntries: function() { return root.parent ? root.parent.children : [] }
    // Whether their row closes on itself, as a ring's does.
    property var rowClosed: function() { return false }
    // On a bar, its groups of icons and the way they run (FreeEntryPolicy.placeBefore).
    property var barRow: function() { return null }
    // Told where an icon was let go: it, the icon it was let go beside, and the
    // one it stands before now ("" for the last place, null where its place
    // among them stays).
    property var moveAmongParts: function(movedId, targetId, beforeId) {}
    // Whether the decoration's launcher seat takes an icon let go at a point
    // of the window.
    property var overSeat: function(scenePoint) { return false }
    // The icon of this panel nearest a point on the screen, within twice its
    // size, that takes a drop in its state (as its drop area would), or none;
    // this one too, nearest its own place. Another icon in the decoration's
    // seat is not in the row.
    function nearestEntry(scenePoint) {
        let best = null;
        let bestDistance = Infinity;
        for (const other of panelEntries()) {
            if (!other || other.entry === undefined || !other.visible
                    || other.entry.isStatus === true || !other.acceptDrops || !other.inputEnabled
                    || (other.seated && other !== root)
                    || (other.editMode && !other.reordersInEditMode))
                continue;
            const centre = other.mapToItem(null, other.width / 2, other.height / 2);
            const distance = Math.hypot(centre.x - scenePoint.x, centre.y - scenePoint.y);
            if (distance < bestDistance) {
                bestDistance = distance;
                best = other;
            }
        }
        return best && bestDistance <= 2 * Math.max(best.width, best.height) ? best : null;
    }
    // The panel's icons in their order, as FreeEntryPolicy.placeBefore reads
    // them. A panel with entries of its own cannot order an application that
    // is only running, which has no id there.
    function rowPlaces() {
        const row = [];
        for (const other of panelEntries()) {
            if (!other || other.entry === undefined)
                continue;
            const centre = other.mapToItem(null, other.width / 2, other.height / 2);
            row.push({ id: String(other.entry.appId), x: centre.x, y: centre.y, shown: other.visible,
                       seated: other.seated, segment: String(other.entry.segmentId || ""),
                       movable: other.entry.isStatus !== true && other.entry.panelEntryId !== "" });
        }
        return row;
    }
    readonly property int cycleDuration: Math.max(80, motionDuration)
    readonly property real visualScale: magnificationLayer.scale
    readonly property var logicalInputRegion: ({
        x: 0,
        y: 0,
        width: baseSize,
        height: baseSize
    })
    // The effect and the event that starts it are separate user settings, so
    // the configured trigger overrides the profile's nominal one.
    readonly property var boundAnimationProfiles: {
        const context = root.motionContextKey
        const source = animationProfiles || []
        const trigger = AnimationProfileRuntime.normalizeTrigger(motionTrigger)
        const result = []
        for (let index = 0; index < source.length; ++index) {
            const profile = source[index]
            if (!profile || !profile.id)
                continue
            const bound = ({})
            for (const key of Object.keys(profile))
                bound[key] = profile[key]
            if (trigger !== "")
                bound.trigger = trigger
            result.push(bound)
        }
        return result
    }
    // This entry's place in its panel: which way is out, which way is along the
    // run, and how much room an effect may use. Supplied by PanelScene; the
    // safe default is an upright, unbounded entry so a host that supplies
    // nothing still renders.
    property var entryGeometry: ({})
    // Where the panel holds its icons whole, an icon hops across it only as
    // far as its tile, grown and swollen, still fits: a tile larger than its
    // cell (a round or hexagonal one) hops less.
    readonly property real heldHopRoom: growthRoom > 0
        ? Math.max(0, growthRoom / Math.max(1, shownMagnification) - restReach * growthSwell) : Infinity
    readonly property var heldAllowance: {
        const room = entryGeometry && entryGeometry.effectAllowance ? entryGeometry.effectAllowance : null
        if (!room || !isFinite(heldHopRoom))
            return room
        const held = Object.assign({}, room)
        for (const side of vertical ? ["left", "right"] : ["top", "bottom"])
            held[side] = Math.min(Number(room[side] || 0), heldHopRoom)
        return held
    }
    readonly property var motionContext: ({
        size: baseSize,
        normal: entryGeometry && entryGeometry.outwardNormal
            ? entryGeometry.outwardNormal : ({ x: 0, y: -1 }),
        tangentAngle: entryGeometry && entryGeometry.tangentAngle !== undefined
            ? Number(entryGeometry.tangentAngle) : 0,
        allowance: heldAllowance
    })
    readonly property var iconMotion: MotionChannels.motionFor(
        motionController.channels, "icon", motionContext)
    readonly property var glyphMotion: MotionChannels.motionFor(
        motionController.channels, "glyph", motionContext)
    readonly property var tileMotion: MotionChannels.motionFor(
        motionController.channels, "tile", motionContext)
    readonly property var indicatorMotion: MotionChannels.motionFor(
        motionController.channels, "indicator", motionContext)
    readonly property alias motionController: motionController
    readonly property var motionConflicts: motionController.conflicts
    readonly property var activeMotionProfiles: motionController.activeProfileIds
    readonly property string iconVisualState: visual.visualState
    readonly property string resolvedIconStyleId:
        visual.resolvedIconStyle.styleId || "plain-original"
    readonly property string resolvedIconSource: visual.resolvedIconSource
    readonly property bool tileRenderingEnabled: visual.tileRenderingEnabled
    readonly property bool iconPropertiesSupported: Boolean(
        entry && entry.iconPropertiesSupported === true
        && String(entry.stableIdentity || "").length > 0)
    readonly property bool contextInteractionAllowed: inputEnabled
        && !editMode && !dragging && entry.isStatus !== true
    readonly property bool contextMenuVisible: contextMenu.visible
    readonly property bool iconPropertiesActionVisible:
        iconPropertiesSupported
    readonly property var sceneEntry: {
        const result = ({})
        const source = root.entry || ({})
        const keys = Object.keys(source)
        for (let index = 0; index < keys.length; ++index)
            result[keys[index]] = source[keys[index]]
        result.iconOverrideResolution = root.iconOverrideResolution || ({})
        return result
    }

    // Delivers a discrete motion event. State-driven events (hover hold,
    // running, urgent, drop) are derived from properties instead.
    function dispatchMotionEvent(event) {
        return motionController.dispatch(event);
    }

    // What the activation actually did. A verified start is a success and a
    // proved failure is a failure; anything the platform could not confirm is
    // reported as neither, so no success animation can run without a success.
    function reportLaunchOutcome(result) {
        const outcome = String((result && result.outcome) || "requested")
        if (outcome === "succeeded")
            return dispatchMotionEvent("launch-succeeded")
        if (outcome === "failed")
            return dispatchMotionEvent("launch-failed")
        return false
    }

    function openEntryContextMenu() {
        if (!contextInteractionAllowed)
            return false
        contextMenu.open()
        closeWindowPreview()
        closeFolderExpansion()
        return true
    }

    function requestWindowPreview(keyboard) {
        if (!contextInteractionAllowed || !windowPreviewAvailable)
            return false
        const opened = openWindowPreview(entry, Boolean(keyboard))
        if (opened)
            contextMenu.close()
        return opened
    }

    function requestFolderExpansion() {
        if (!contextInteractionAllowed || entry.isFolder !== true)
            return false
        contextMenu.close()
        closeWindowPreview()
        return openFolderExpansion(entry)
    }

    function requestIconProperties() {
        if (!contextInteractionAllowed || !iconPropertiesSupported)
            return false
        contextMenu.close()
        openIconProperties(entry)
        return true
    }

    function requestDesktopAction(actionName) {
        if (!contextInteractionAllowed || entry.canNewInstance !== true)
            return false
        const name = String(actionName || "")
        if (name.length > 0 && !(entry.desktopActions || []).some(function(action) {
                return String(action.id) === name
            }))
            return false
        contextMenu.close()
        invoke("launchDockEntry", entry.appId, name)
        return true
    }

    // The user picks the application that opens the entry's file or folder.
    function requestOpenWith() {
        if (!contextInteractionAllowed || entry.canOpenWith !== true)
            return false
        contextMenu.close()
        invoke("openDockEntryWith", entry.appId)
        return true
    }

    // Running is a continuous state, so `running-started` is satisfied by the
    // controller's own `running` property. Only stopping is a discrete event.
    property bool entryRunning: Boolean(entry && entry.running)
    onEntryRunningChanged: if (!entryRunning) dispatchMotionEvent("running-stopped")

    onEditModeChanged: {
        if (editMode) {
            contextMenu.close()
            closeWindowPreview()
            closeFolderExpansion()
        }
    }
    onDraggingChanged: {
        if (dragging) {
            contextMenu.close();
            closeWindowPreview();
            closeFolderExpansion();
        }
        holdGuard("drag", dragging);
    }
    onContextMenuVisibleChanged: holdGuard("menu", contextMenuVisible)
    // The place each guard this entry holds was set at. An entry keeps its
    // delegate when entries before it come and go (a window opening): its
    // guard moves with it, and is cleared where it was set, never left
    // behind holding the panel open.
    property var guardPlaces: ({})
    function holdGuard(name, active) {
        const places = Object.assign({}, guardPlaces)
        const held = places[name]
        if (held !== undefined && (!active || held !== entryIndex)) {
            setEntryGuard(held, name, false)
            delete places[name]
        }
        if (active && places[name] === undefined) {
            setEntryGuard(entryIndex, name, true)
            places[name] = entryIndex
        }
        guardPlaces = places
    }
    // The panel knows its hovered icon by place alone. Whether this entry is
    // that icon: the pointer rests on it, or carries it, while it takes input.
    readonly property bool holdsHover: inputEnabled && (hoverArea.containsMouse || dragging)
    onEntryIndexChanged: {
        for (const name of Object.keys(guardPlaces))
            holdGuard(name, true)
        // No enter comes for a pointer that rests on the entry as entries
        // before it come and go.
        if (holdsHover)
            setHoveredIndex(entryIndex)
    }
    // Only its own hover ends: the next icon may have been entered already.
    function dropHover() {
        if (hoveredIndex === entryIndex)
            setHoveredIndex(-1)
    }
    onInputEnabledChanged: {
        updateTabFocus();
        if (!inputEnabled) {
            contextMenu.close();
            closeWindowPreview();
            closeFolderExpansion();
            dragging = false;
            clickPulse = false;
            dropHover();
        }
    }
    // An entry that goes away must not leave a guard behind holding the panel
    // open forever, nor the hover to the entry that takes its place, which
    // may have the same number by now: only one that holds it lets it go.
    Component.onDestruction: {
        if (holdsHover)
            dropHover();
        holdGuard("drag", false);
        holdGuard("menu", false);
    }

    width: baseSize
    height: width
    z: hoverArea.containsMouse || dragging ? 10 : influence

    IconMotionController {
        id: motionController

        profiles: root.boundAnimationProfiles
        catalog: root.animationCatalog
        entryIndex: root.entryIndex
        intensity: root.motionIntensity
        speed: root.motionSpeed
        reducedMotion: root.reducedMotion
        sceneVisible: root.sceneVisible
        hovered: hoverArea.containsMouse
        pressed: hoverArea.pressed || root.clickPulse
        running: Boolean(root.entry.running)
        urgent: Boolean(root.entry.attention || root.entry.urgent)
        dropActive: root.dragging || entryDropArea.containsDrag
        revealed: root.revealed
    }

    Item {
        id: magnificationLayer

        anchors.centerIn: parent
        width: root.baseSize
        height: root.baseSize
        scale: root.hoverScale

        Behavior on scale {
            enabled: !root.reducedMotion
            NumberAnimation {
                duration: root.motionDuration
                easing.type: Easing.OutCubic
            }
        }

        // Driven only by the motion controller, which composes every effect
        // from validated animation profiles. It transforms the visual only:
        // `root` keeps its logical size and input region.
        Item {
            id: profileMotionLayer

            width: parent.width
            height: parent.height
            x: root.iconMotion.x
            y: root.iconMotion.y
            rotation: root.iconMotion.rotateZ
            opacity: root.iconMotion.opacity
            transform: [
                Matrix4x4 {
                    matrix: Math.abs(root.iconMotion.rotateY) > 0.01
                        ? MotionChannels.turnMatrix(
                            root.iconMotion.rotateY, profileMotionLayer.width,
                            profileMotionLayer.height, root.baseSize * 2.4)
                        : Qt.matrix4x4()
                },
                Scale {
                    origin.x: profileMotionLayer.width / 2
                    origin.y: profileMotionLayer.height / 2
                    xScale: root.iconMotion.scale * root.iconMotion.scaleX
                    yScale: root.iconMotion.scale * root.iconMotion.scaleY
                },
                Rotation {
                    origin.x: profileMotionLayer.width / 2
                    angle: root.swung
                }
            ]

            IconScene {
                id: visual

                anchors.fill: parent
                entry: root.sceneEntry
                iconStyleDefinition: root.iconStyleDefinition
                logicalSize: root.baseSize
                tileShape: root.tileShape
                tileSettings: root.tileSettings
                pedestalOnPath: root.pedestalOnPath
                standPiece: root.standPiece
                panelDecorated: root.panelDecorated
                screenEdge: root.screenEdge
                standsOnPanel: root.standsOnPanel
                panelThickness: root.panelThickness
                appearance: root.appearance
                vertical: root.vertical
                hovered: hoverArea.containsMouse
                pressed: hoverArea.pressed || root.clickPulse
                active: Boolean(root.entry.active)
                running: Boolean(root.entry.running)
                minimized: Boolean(root.entry.minimized)
                urgent: Boolean(root.entry.attention || root.entry.urgent)
                launching: Boolean(root.entry.launching)
                disabled: Boolean(root.entry.disabled)
                dropTarget: root.dragging || entryDropArea.containsDrag
                editMode: root.editMode
                windowCount: Math.max(1, root.entry.windowCount || 1)
                showReflection: root.showReflection
                showIndicator: root.showIndicator
                markInset: root.markInset
                reducedMotion: root.reducedMotion
                shown: root.panelShown
                meshVisualActive: root.meshVisualActive
                solidDepth: root.solidDepth
                solidRelief: root.solidRelief
                solidOnFlat: root.solidOnFlat
                solidTurn: root.solidTurn
                solidLighting: root.solidLighting
                glyphMotion: root.glyphMotion
                tileMotion: root.tileMotion
                indicatorMotion: root.indicatorMotion
                glowAmount: Math.max(
                    root.iconMotion.glow,
                    Math.max(root.glyphMotion.glow, root.tileMotion.glow))
                // The profile supplies the pulse; the renderer no longer runs
                // an animation of its own for it.
                glowAnimating: false
                glowDuration: root.cycleDuration
            }
        }
    }

    // Where the pointer finds the entry: its cell, and its icon where it
    // rests raised over its stand or in its hologram's light (not where its
    // motion or magnification carries it), in this item's coordinates.
    readonly property rect restingIconRect: visual.restingIconRect
    readonly property rect pointerReach: {
        const icon = restingIconRect
        const left = Math.min(0, icon.x), top = Math.min(0, icon.y)
        return Qt.rect(left, top, Math.max(width, icon.x + icon.width) - left,
                       Math.max(height, icon.y + icon.height) - top)
    }

    QtObject {
        id: entryHitMask
        // A custom mask replaces Qt's default rectangle check. Visibility
        // may narrow that rectangle, but must not make a neighbour's point
        // part of this entry's pointer or drop target. The point is
        // the pointer area's; the raised icon takes it as the cell does.
        function contains(point: point): bool {
            if (root === null)
                return false
            const x = point.x + hoverArea.x, y = point.y + hoverArea.y
            const icon = root.restingIconRect
            if (x >= icon.x && y >= icon.y && x <= icon.x + icon.width && y <= icon.y + icon.height
                    && (icon.x !== 0 || icon.y !== 0))
                return true
            return x >= 0 && y >= 0 && x <= root.width && y <= root.height
                && root.inputContainsPoint(Qt.point(x, y))
        }
    }

    // Holds the pointer area alone, so that switching input off ends a press
    // and a hover without the icon being drawn as a disabled one.
    Item {
        id: pointerLayer

        anchors.fill: parent
        enabled: root.inputEnabled
    }

    MouseArea {
        id: hoverArea

        parent: pointerLayer
        objectName: "dockEntryPointerTarget"
        x: root.pointerReach.x
        y: root.pointerReach.y
        width: root.pointerReach.width
        height: root.pointerReach.height
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        hoverEnabled: true
        enabled: root.inputEnabled
        containmentMask: entryHitMask
        // The right button opens the icon's menu, also when the pointer slides
        // a little under it.
        drag.target: pressedButtons !== Qt.RightButton && !root.dragGivenUp && root.acceptDrops && (!root.editMode || root.reordersInEditMode) && root.entry.isStatus !== true ? dragProxy : null
        drag.threshold: Kirigami.Units.gridUnit / 2
        drag.smoothed: false

        onEntered: {
            root.setHoveredIndex(root.entryIndex);
            root.dispatchMotionEvent("hover-enter");
        }
        onExited: {
            root.tipsPressedAway = false;
            if (!root.dragging)
                root.dropHover();
            root.dispatchMotionEvent("hover-exit");
        }
        function endDrag() {
            dragProxy.Drag.cancel();
            dragProxy.x = 0;
            dragProxy.y = 0;
            root.dragging = false;
            root.clickPulse = false;
        }
        onPressed: mouse => {
            if (pressedButtons === mouse.button)
                root.dragGivenUp = false;
            if (root.dragging && mouse.button === Qt.RightButton) {
                root.dragGivenUp = true;
                endDrag();
            }
            if (root.dragGivenUp)
                return;
            root.tipsPressedAway = true;
            dragProxy.Drag.hotSpot = Qt.point(mouse.x + hoverArea.x, mouse.y + hoverArea.y);
            root.clickPulse = true;
            root.dispatchMotionEvent("press");
        }
        onCanceled: {
            endDrag();
            root.dragGivenUp = false;
            root.dropHover();
        }
        onClicked: mouse => {
            if (root.dragging || root.dragGivenUp || root.entry.isStatus === true)
                return;
            root.forceActiveFocus(Qt.MouseFocusReason);
            if (mouse.button === Qt.RightButton) {
                root.dispatchMotionEvent("click");
                root.openEntryContextMenu();
                return;
            }
            // In edit mode an icon is moved, not opened.
            if (root.editMode)
                return;
            root.activateEntry();
        }
        onPositionChanged: {
            if (drag.active && !root.dragGivenUp)
                root.dragging = true;
        }
        onReleased: mouse => {
            root.clickPulse = false;
            if (root.dragging) {
                // The seat under the pointer, else the icon nearest where it
                // is let go, as the panel draws it now, takes the move: a
                // drop area could miss once the panel turned, magnified or
                // moved its icons meanwhile. The icon lands on the side of
                // that one it is let go on. Let go at its own place, it
                // stays there.
                const point = hoverArea.mapToItem(null, mouse.x, mouse.y);
                if (root.overSeat(point)) {
                    if (!root.seated && typeof root.setSeat === "function")
                        root.setSeat(String(root.entry.appId));
                } else if (!entryHitMask.contains(Qt.point(mouse.x, mouse.y))) {
                    const target = root.nearestEntry(point);
                    if (!target) {
                        // Near none of this panel's icons and not on its
                        // seat: only another panel on the desktop could take
                        // it, and that one has no such icon.
                        dragProxy.Drag.cancel();
                    } else if (target !== root) {
                        const appId = String(root.entry.appId);
                        // Taken out of the decoration's seat, it stands in
                        // the row again.
                        if (root.seated && typeof root.setSeat === "function")
                            root.setSeat("");
                        const before = FreeEntryPolicy.placeBefore(
                            root.rowPlaces(), appId, String(target.entry.appId), point, root.rowClosed(), root.barRow());
                        // (On a bar a widget may stand between the two.)
                        if (before !== null || (root.entry.isStatus !== true && root.entry.panelEntryId !== ""))
                            root.moveAmongParts(appId, String(target.entry.appId), before);
                        if (before !== null)
                            target.reorder(appId, before);
                    }
                }
                dragProxy.x = 0;
                dragProxy.y = 0;
                root.dragging = false;
                // Let go over its own place, the pointer rests on it still.
                root.setHoveredIndex(hoverArea.containsMouse ? root.entryIndex : -1);
            }
        }
    }

    QQC2.Menu {
        id: iconsMenu
        objectName: "folderIconsMenu"
        title: qsTr("Icons")
        popupType: QQC2.Popup.Window
        readonly property var view: root.entry.folderView || ({})
        // A click moves a tick by itself, and a choice Arch Dock refuses
        // leaves the view as it was: each tick reads this, so it is set from
        // the view again whenever the menu opens.
        property int openings: 0
        onAboutToShow: openings += 1
        function choose(values) { root.setFolderView(String(root.entry.appId), values); }
        QQC2.Menu {
            id: sortMenu
            title: qsTr("Sort By")
            popupType: QQC2.Popup.Window
            Instantiator {
                model: [{ key: "name", text: qsTr("Name") }, { key: "type", text: qsTr("Type") },
                        { key: "date", text: qsTr("Date") }, { key: "size", text: qsTr("Size") }]
                delegate: QQC2.MenuItem {
                    required property var modelData
                    objectName: "folder-sort-" + modelData.key
                    text: modelData.text
                    checkable: true
                    // One of a set: picked again, it keeps its tick.
                    autoExclusive: true
                    checked: iconsMenu.openings >= 0 && String(iconsMenu.view.sort || "name") === modelData.key
                    onTriggered: iconsMenu.choose({ sort: modelData.key })
                }
                onObjectAdded: (index, object) => sortMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => sortMenu.removeItem(object)
            }
            QQC2.MenuSeparator {}
            QQC2.MenuItem {
                objectName: "folder-descending"
                text: qsTr("Descending")
                checkable: true
                checked: iconsMenu.openings >= 0 && iconsMenu.view.descending === true
                onTriggered: iconsMenu.choose({ descending: iconsMenu.view.descending !== true })
            }
            QQC2.MenuItem {
                objectName: "folder-folders-first"
                text: qsTr("Folders First")
                checkable: true
                checked: iconsMenu.openings >= 0 && iconsMenu.view.foldersFirst !== false
                onTriggered: iconsMenu.choose({ foldersFirst: iconsMenu.view.foldersFirst === false })
            }
        }
        QQC2.Menu {
            id: sizeMenu
            title: qsTr("Icon Size")
            popupType: QQC2.Popup.Window
            Instantiator {
                model: [{ key: "tiny", text: qsTr("Tiny") }, { key: "very-small", text: qsTr("Very Small") },
                        { key: "small", text: qsTr("Small") }, { key: "small-medium", text: qsTr("Small-Medium") },
                        { key: "medium", text: qsTr("Medium") }, { key: "large", text: qsTr("Large") },
                        { key: "huge", text: qsTr("Huge") }]
                delegate: QQC2.MenuItem {
                    required property var modelData
                    objectName: "folder-size-" + modelData.key
                    text: modelData.text
                    checkable: true
                    autoExclusive: true
                    checked: iconsMenu.openings >= 0
                        && String(iconsMenu.view.iconSize || "small-medium") === modelData.key
                    onTriggered: iconsMenu.choose({ iconSize: modelData.key })
                }
                onObjectAdded: (index, object) => sizeMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => sizeMenu.removeItem(object)
            }
        }
        QQC2.MenuItem {
            objectName: "folder-previews"
            text: qsTr("Show Previews")
            checkable: true
            checked: iconsMenu.openings >= 0 && iconsMenu.view.previews === true
            onTriggered: iconsMenu.choose({ previews: iconsMenu.view.previews !== true })
        }
    }

    Item {
        id: dragProxy
        width: 1
        height: 1
        Drag.active: hoverArea.drag.active
        Drag.source: root
        Drag.keys: ["application/x-archdock-app"]
        Drag.hotSpot.x: 0
        Drag.hotSpot.y: 0
        Drag.mimeData: ({ "application/x-archdock-app": root.entry.appId })
    }

    DropArea {
        id: entryDropArea

        anchors.fill: parent
        containmentMask: entryHitMask
        enabled: root.acceptDrops && root.inputEnabled && (!root.editMode || root.reordersInEditMode) && root.entry.isStatus !== true
        keys: ["application/x-archdock-app", "text/uri-list"]
        onEntered: drag => {
            root.dispatchMotionEvent("drop-entered");
        }
        onDropped: drop => {
            drop.accepted = false;
            const internal = drop.source && drop.source.entry;
            const accepted = internal
                ? drop.source.entry.appId !== root.entry.appId
                    && root.reorder(drop.source.entry.appId, root.entry.appId) === true
                : drop.hasUrls && root.pinUrls(drop.urls) === true;
            if (accepted) {
                root.dispatchMotionEvent("drop-committed");
                drop.acceptProposedAction();
            }
        }
    }

    Timer {
        interval: Kirigami.Units.toolTipDelay
        running: root.showTooltip && hoverArea.containsMouse
            && root.contextInteractionAllowed && root.windowPreviewAvailable
            && !root.contextMenuVisible && !root.tipsPressedAway
        onTriggered: root.requestWindowPreview(false)
    }

    // Shown as typed. The style's tooltip label detects markup on its own
    // (Qt's AutoText), and a name can come from another application's window
    // caption: an invisible zero-width space after each "<" keeps tags from
    // being read as rich text (formatting, network images).
    readonly property string toolTipText: String((entry.windowCount > 1
        ? qsTr("%1 (%2 windows)").arg(entry.displayName).arg(entry.windowCount)
        : entry.displayName) + (entry.temporaryStatus ? "\n" + entry.temporaryStatus : ""))
        .replace(/</g, "<\u200B")
    QtObject {
        id: transparentToolTipMask
        function contains(point: point): bool { return false }
    }

    QQC2.ToolTip {
        id: entryToolTip
        objectName: "dockEntryToolTip"
        parent: root
        // Qt draws popup contents in the window overlay without the entry's
        // perspective scale. The tip can therefore overlap the exposed part
        // of an icon. This entry-owned informational popup takes no input;
        // the visible icon keeps its pointer target.
        enabled: false
        visible: root.showTooltip && hoverArea.containsMouse && !root.dragging
            && !root.windowPreviewAvailable && !root.nameBesidePanel
        delay: Kirigami.Units.toolTipDelay
        timeout: -1
        text: root.toolTipText
        onAboutToShow: {
            // Qt's overlay also consults the popup item's contains() even
            // when the control is disabled. Narrow this tooltip's own popup
            // to an empty input region; its text and background still draw.
            const popupItem = contentItem ? contentItem.parent : null
            if (popupItem && popupItem !== parent)
                popupItem.containmentMask = transparentToolTipMask
        }
    }

    // The name beside the panel: after the tooltip delay while the icon is
    // hovered, gone as soon as the pointer leaves it.
    readonly property bool nameBesideWanted: nameBesidePanel && showTooltip && hoverArea.containsMouse
        && !dragging && !windowPreviewAvailable && toolTipText.length > 0 && !tipsPressedAway
    // A press (opening a folder, a menu, a launch) puts the name away until
    // the pointer leaves the icon, as Plasma's own tooltips go, and keeps the
    // list of windows from opening by itself.
    property bool tipsPressedAway: false
    onNameBesideWantedChanged: if (!nameBesideWanted) nameTipLoader.active = false
    Timer {
        interval: Kirigami.Units.toolTipDelay
        running: root.nameBesideWanted && !nameTipLoader.active
        onTriggered: nameTipLoader.active = true
    }
    Loader {
        id: nameTipLoader
        objectName: "dockEntryNameTip"
        active: false
        sourceComponent: NameTipHost {
            text: root.toolTipText
            panelEdge: root.screenEdge
            anchorItem: hoverArea
        }
    }

    // The panel's decoration has a launcher seat, this entry may sit in it,
    // and `setSeat(appId)` puts an entry there (an empty id frees it).
    property bool seatAvailable: false
    property bool seated: false
    property var setSeat: null

    QQC2.Menu {
        id: contextMenu
        // A native panel is much shorter than this menu. An in-scene popup
        // clips its actions to the panel; let Wayland place a popup window.
        popupType: QQC2.Popup.Window
        QQC2.MenuItem {
            objectName: "newInstanceAction"
            text: qsTr("New Instance")
            icon.name: "window-new"
            visible: root.entry.canNewInstance === true
            enabled: root.contextInteractionAllowed
            onTriggered: root.requestDesktopAction("")
        }
        Instantiator {
            model: root.entry.desktopActions || []
            delegate: QQC2.MenuItem {
                required property var modelData
                objectName: "desktopAction-" + String(modelData.id)
                // The menu style shows its text as rich text; the name comes
                // from a desktop file, so "<" is defused as in the tooltip.
                text: String(modelData.text).replace(/</g, "<\u200B")
                icon.name: String(modelData.iconName || "")
                enabled: root.contextInteractionAllowed && root.entry.canNewInstance === true
                onTriggered: root.requestDesktopAction(String(modelData.id))
            }
            onObjectAdded: (index, object) => contextMenu.insertItem(index + 1, object)
            onObjectRemoved: (index, object) => contextMenu.removeItem(object)
        }
        QQC2.MenuSeparator { visible: root.entry.canNewInstance === true }
        QQC2.MenuItem {
            objectName: "openWithAction"
            text: qsTr("Open With…")
            icon.name: "document-open"
            visible: root.entry.canOpenWith === true
            enabled: root.contextInteractionAllowed
            onTriggered: root.requestOpenWith()
        }
        QQC2.MenuItem {
            objectName: "showFolderContentsAction"
            text: qsTr("Show contents…")
            visible: root.entry.isFolder === true
            enabled: root.contextInteractionAllowed
            onTriggered: root.requestFolderExpansion()
        }
        // A folder's Icons submenu, after Show contents, as Plasma's Folder
        // View has it: how the opening sorts and sizes its contents, and
        // whether it shows previews.
        Component.onCompleted: {
            for (let index = 0; index < contextMenu.count; ++index) {
                if (contextMenu.itemAt(index).objectName !== "showFolderContentsAction")
                    continue;
                contextMenu.insertMenu(index + 1, iconsMenu);
                contextMenu.itemAt(index + 1).visible = Qt.binding(() => root.entry.isFolder === true);
                break;
            }
        }
        QQC2.MenuItem {
            objectName: "showWindowPreviewAction"
            text: qsTr("Windows…")
            visible: root.windowPreviewAvailable
            enabled: root.contextInteractionAllowed
            onTriggered: root.requestWindowPreview(true)
        }
        QQC2.MenuItem {
            text: qsTr("Open Panel Studio…")
            icon.name: "configure"
            onTriggered: root.openPanelStudio()
        }
        QQC2.MenuSeparator {}
        QQC2.MenuItem {
            id: iconPropertiesAction

            objectName: "iconPropertiesAction"
            text: qsTr("Icon Properties…")
            icon.name: "document-properties"
            visible: root.iconPropertiesSupported
            enabled: root.contextInteractionAllowed
            onTriggered: root.requestIconProperties()
        }
        QQC2.MenuSeparator {
            visible: root.iconPropertiesSupported
        }
        QQC2.MenuItem {
            objectName: "seatEntryAction"
            text: root.seated ? qsTr("Leave the decoration's seat") : qsTr("Sit in the decoration's seat")
            icon.name: root.seated ? "go-down" : "go-up"
            visible: root.seatAvailable && typeof root.setSeat === "function"
            enabled: root.contextInteractionAllowed
            onTriggered: root.setSeat(root.seated ? "" : String(root.entry.appId))
        }
        QQC2.MenuItem {
            objectName: "pinEntryAction"
            text: entry.pinned ? qsTr("Unpin") : qsTr("Pin")
            visible: entry.pinned === true || entry.canPin === true
            enabled: root.contextInteractionAllowed
            onTriggered: root.invoke("togglePinnedDockEntry", entry.appId)
        }
        QQC2.MenuItem {
            objectName: "minimizeEntryAction"
            text: entry.minimized ? qsTr("Restore") : qsTr("Minimize")
            visible: root.windowPreviewAvailable && entry.windowPreviews.length === 1
                && entry.windowPreviews[0].canMinimize === true
            enabled: root.contextInteractionAllowed
            onTriggered: root.invoke("minimizeDockEntry", entry.appId)
        }
        QQC2.MenuItem {
            objectName: "closeEntryAction"
            text: entry.windowCount > 1 ? qsTr("Close all windows") : qsTr("Close")
            visible: root.windowPreviewAvailable && entry.windowPreviews.every(function(window) {
                return window.canClose === true
            })
            enabled: root.contextInteractionAllowed
            onTriggered: root.invoke(entry.windowCount > 1 ? "closeAllDockEntry" : "closeDockEntry",
                                     entry.appId)
        }
    }
}
