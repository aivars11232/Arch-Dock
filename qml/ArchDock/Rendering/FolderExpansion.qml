import QtQuick
import QtQuick.Controls as QQC2
import "MotionChannels.js" as MotionChannels
import "PlatformGeometry.js" as PlatformGeometry

// Shared presentation only; the panel backend revalidates every selected ID.
QQC2.Pane {
    id: root
    property var snapshot: ({ status: "unavailable", entries: [] })
    property string folderTitle: ""
    property string layout: "fan"
    property int duration: 260
    property string easing: "outBack"
    property bool reducedMotion: false
    property bool opened: true
    property bool showNames: true
    // The children's icon size, as the folder icon's menu set it.
    property int childIconSize: 48
    property point expansionOrigin: Qt.point(width / 2, height)
    // An opening runs this phase from 0 to 1 over the folder animation, a
    // closing from 1 to 0; `openingProgress` is the chosen motion at that
    // time, so a closing plays the opening backwards.
    property real openingPhase: opened ? 1 : 0
    readonly property real openingProgress: MotionChannels.folderEasing(easing, openingPhase)
    readonly property bool openingInProgress: openingAnimation.running
    property bool closing: false
    // How much larger than its place the motion swings the contents, 0.1 for
    // a tenth.
    readonly property real swing: {
        let farthest = 1
        for (let step = 1; !reducedMotion && step < 60; ++step)
            farthest = Math.max(farthest, MotionChannels.folderEasing(easing, step / 60))
        return farthest - 1
    }
    // The room a popup keeps for the swing beside its contents; none elsewhere.
    property var swingRoom: ({ left: 0, right: 0, top: 0, bottom: 0 })
    // Whether nothing is drawn past this item, as in a popup its size: the
    // contents then swing no further than their room.
    property bool swingHeld: false
    readonly property real swingShare: {
        if (!swingHeld || !(swing > 0)) return 1
        let most = swing
        for (const [reach, room] of [[expansionOrigin.x, leftPadding], [width - expansionOrigin.x, rightPadding],
                                     [expansionOrigin.y, topPadding], [height - expansionOrigin.y, bottomPadding]])
            if (reach > room) most = Math.min(most, room / (reach - room))
        return most / swing
    }
    readonly property real openingScale: openingProgress > 1 ? 1 + (openingProgress - 1) * swingShare : openingProgress
    // Wheel notches, or rows of touchpad travel, per row or child.
    property real scrollSensitivity: 1
    property var iconStyleDefinition: ({})
    property int maximumWidth: 640
    property int maximumHeight: 420
    property string selectedChildId: ""
    property bool keyboardSelection: false
    property point lastPointerPosition: Qt.point(-1, -1)
    // The side of the clicked folder the contents open on, and how far the
    // folder's outward direction leans along that side. Empty keeps the
    // original frame, opening to the right.
    property string expansionSide: ""
    property real expansionLean: 0
    // An edge panel's or a bar's Fan opens this many degrees wide, as a free
    // panel's Fan does, its ends at least `fanClearance` out of the near edge;
    // 0 keeps the half circle.
    property real fanOpening: 0
    property real fanClearance: 0
    // The stands under the children (an edge panel's or a bar's Folder item
    // stands), and the panel's look that stands in the panel's look wear;
    // none by default.
    property var pedestalSettings: ({})
    property string standAppearance: "glass"
    // Measured at the size the children are drawn (16 to 128), not from
    // `geometry`, which these measures feed.
    readonly property var standLayout: PlatformGeometry.pedestalLayout(pedestalSettings,
        Math.max(16, Math.min(128, childIconSize)))
    // How far the stands' own motion takes them past their place: the view
    // keeps that room, as a free panel's opening keeps a margin round its items.
    readonly property var standMotion: standLayout.drawn
        ? PlatformGeometry.pedestalMotionReach(String(pedestalSettings.pedestalAnimation || "none"),
                                               standLayout, Math.max(16, Math.min(128, childIconSize)))
        : ({ below: 0, across: 0 })
    readonly property var entries: (snapshot.entries || []).slice(0, 48)
    // The children drawn, by their ids and order: contents asked for again
    // keep them where only their pictures are new, so a press or a hover on
    // one goes on.
    readonly property string childKey: JSON.stringify(entries.map(function(entry) { return String(entry.id) }))
    readonly property var childIds: JSON.parse(childKey || "[]")
    // The height the view may take: the popup's, less the line naming the
    // selected child (names off) and the notice of a long folder. Measured by
    // the font rather than by those lines, whose wrapping follows the view.
    readonly property real roomHeight: Math.max(56, maximumHeight - padding * 2
        - (entries.length > 0 && !showNames ? Math.ceil(nameMetrics.height) + column.spacing : 0)
        - (snapshot.truncated === true ? Math.ceil(nameMetrics.height) + column.spacing : 0))
    readonly property var geometry: LayoutEngine.expansionGeometry(
        layout, entries.length, childIconSize, 6, 140, Math.ceil(Math.sqrt(entries.length)), {
            maximumWidth: Math.max(56, maximumWidth - padding * 2),
            maximumHeight: Math.max(56, maximumHeight - padding * 2),
            roomHeight: roomHeight,
            labelWidth: showNames ? 108 : 0,
            labelHeight: showNames ? nameLineHeight * 2 + 4 : 0,
            compactPath: true,
            side: expansionSide,
            lean: expansionLean,
            fanOpening: fanOpening,
            fanClearance: fanClearance,
            // A stand's picture keeps 2 pixels below it (IconScene's stand
            // layer); the name starts under it and keeps its two lines inside
            // the cell.
            standAbove: standLayout.above,
            standBelow: standLayout.drawn ? standLayout.below + 2 + standMotion.below : 0,
            standWidth: standLayout.drawn ? standLayout.width + 2 * standMotion.across : 0
        })
    readonly property bool expansionVertical: geometry.side === "top" || geometry.side === "bottom"
    // Where the folder stands along the popup edge nearest it, in this
    // item's coordinates: the host attaches the popup there.
    readonly property real anchorAcross: expansionVertical
        ? leftPadding + viewport.x + Math.max(0, Math.min(geometry.anchor.x, viewport.width))
        : topPadding + viewport.y + Math.max(0, Math.min(geometry.anchor.y, viewport.height))
    // A compact Fan or Arc holds as many children as stand on its half circle
    // and moves the rest along it; a ring holds as many as its circles do and
    // brings the rest round them: one wheel notch is one child.
    readonly property real pathScrollStep: 20 * Math.max(1, Qt.styleHints.wheelScrollLines)
    // How far one wheel notch scrolls: one child along a path or round a
    // ring, one row of a grid, one column sideways.
    readonly property real notchHeight: travels ? pathScrollStep : geometry.cellHeight + 6
    readonly property real notchWidth: geometry.cellWidth + 6
    readonly property var path: LayoutEngine.expansionPath(geometry, viewport.height)
    // A ring's circles (LayoutEngine.expansionRing()), fitted to the view.
    readonly property var ring: geometry.ring || null
    // Children that travel rather than scroll: along a path or round a ring,
    // from the first child to the last.
    readonly property bool travels: geometry.followsPath || ring !== null
    readonly property int travelCapacity: ring ? ring.slots : path.capacity
    readonly property int travelMaximum: ring ? ring.maximumOffset : path.maximumOffset
    readonly property real travelPitch: ring ? ring.pitch : geometry.pathPitch
    readonly property int pathTarget: travels
        ? Math.max(0, Math.min(travelMaximum,
            Math.round(viewport.contentY / pathScrollStep))) : 0
    // The path rests on whole children, so both ends of the curve stay filled
    // wherever a drag happens to let go.
    property real pathOffset: pathTarget
    Behavior on pathOffset {
        enabled: root.opened && !root.openingInProgress && !root.reducedMotion
            && !root.keyboardSelection
        NumberAnimation { duration: 120; easing.type: Easing.OutCubic }
    }
    // Where each child of a ring stands once it has travelled `pathOffset`
    // children round it: the next ones come in at the circles' end as the
    // first ones leave beside the folder.
    readonly property var ringTrack: ring ? LayoutEngine.folderTrackLayout(ring.samples,
        entries.length, ring.pitch, -pathOffset, { closed: true, capacity: ring.capacity,
            rings: ring.rings, ringLimits: ring.limits }) : null
    // Whether a child's icon, stand or name is shown at (x, y) of the view's
    // contents.
    function childHeldAt(x, y) {
        for (let index = 0; index < childRepeater.count; ++index) {
            const child = childRepeater.itemAt(index)
            if (child && child.onPath && child.holds(x - child.x, y - child.y)) return true
        }
        return false
    }
    function ringPlace(index) {
        const placed = ringTrack ? ringTrack.entries[index] : null
        return placed ? { x: placed.x, y: placed.y, onPath: placed.onTrack === true,
                          visibility: placed.visibility }
                      : { x: 0, y: 0, onPath: false, visibility: 0 }
    }
    readonly property var openingProfiles: [{
        id: "folder-open", target: "icon", trigger: "panel-reveal",
        reducedMotion: { mode: "none" },
        // Each icon also rises into its place; the chosen motion is the
        // contents' own (openingProgress), so a spring rises softly.
        tracks: [{ id: "rise", property: "translate-y", from: 0.35, to: 0,
            duration: Math.max(80, Math.min(1200, duration)),
            easing: easing === "outElastic" ? "out-elastic"
                : easing === "outBack" ? "out-back" : "out-cubic" }]
    }]
    signal childSelected(string childId)
    signal dismissRequested()
    // The closing has played out: the host may hide its window.
    signal closeFinished()
    objectName: "folderExpansion"
    padding: 10
    leftPadding: padding + swingRoom.left
    rightPadding: padding + swingRoom.right
    topPadding: padding + swingRoom.top
    bottomPadding: padding + swingRoom.bottom
    background: null
    focus: true
    activeFocusOnTab: true
    Accessible.name: folderTitle
    implicitWidth: Math.min(Math.max(160, geometry.width + 2 * padding), Math.max(160, maximumWidth))
        + swingRoom.left + swingRoom.right
    implicitHeight: column.implicitHeight + topPadding + bottomPadding

    FontMetrics { id: nameMetrics; font: root.font }
    // A line of the names. Letters the font lacks come from another one,
    // whose lines may be taller (Chinese, Japanese, Thai): all the names set
    // in one line tell how tall.
    readonly property real nameLineHeight: Math.max(nameMetrics.height, nameLine.implicitHeight)
    Text {
        id: nameLine
        visible: false
        font: root.font
        textFormat: Text.PlainText
        text: root.showNames ? root.entries.map(function(entry) {
            return String(entry.displayName || entry.name || "").replace(/\s+/g, " ")
        }).join(" ") : ""
    }
    // Its holograms move at their full rate while the pointer is over it.
    HologramPointer {}
    HoverHandler {
        id: positionObserver
        target: null
        onPointChanged: {
            const position = point.position
            if (Math.abs(position.x - root.lastPointerPosition.x) > 0.5
                    || Math.abs(position.y - root.lastPointerPosition.y) > 0.5)
                root.keyboardSelection = false
            root.lastPointerPosition = position
        }
    }
    // A press in the room kept for the swing is one beside the contents.
    TapHandler {
        enabled: root.swingRoom.left + root.swingRoom.right + root.swingRoom.top + root.swingRoom.bottom > 0
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        onPressedChanged: {
            const at = point.pressPosition
            if (pressed && (at.x < root.swingRoom.left || at.x > root.width - root.swingRoom.right
                            || at.y < root.swingRoom.top || at.y > root.height - root.swingRoom.bottom))
                root.dismissRequested()
        }
    }
    opacity: openingProgress
    transform: Scale {
        origin.x: root.expansionOrigin.x
        origin.y: root.expansionOrigin.y
        xScale: root.openingScale
        yScale: root.openingScale
    }
    NumberAnimation {
        id: openingAnimation
        target: root
        property: "openingPhase"
        easing.type: Easing.Linear
        onFinished: if (root.closing) root.finishClosing()
    }
    function runPhase(to) {
        openingAnimation.stop()
        openingAnimation.from = openingPhase
        openingAnimation.to = to
        openingAnimation.duration = Math.max(1, Math.round(
            Math.max(80, Math.min(1200, duration)) * Math.abs(to - openingPhase)))
        openingAnimation.start()
    }
    function finishClosing() {
        closing = false
        closeFinished()
    }
    // Fold the contents back into the folder, then report it.
    function close() {
        if (closing) return
        closing = true
        if (reducedMotion || !opened || openingPhase <= 0) {
            openingAnimation.stop()
            openingPhase = 0
            finishClosing()
            return
        }
        runPhase(0)
    }
    // Lays the contents out now. A Column places its children, and learns its
    // own height, only when its window draws a frame; a hidden popup draws
    // none, so measured before this it still has the last folder's height.
    function layOut() {
        column.forceLayout()
    }
    // Opened again while it was closing: it opens from where it has got to.
    function reopen() {
        if (!closing) return
        closing = false
        if (reducedMotion) {
            openingAnimation.stop()
            openingPhase = 1
        } else {
            runPhase(1)
        }
    }
    onReducedMotionChanged: if (reducedMotion) {
        openingAnimation.stop()
        openingPhase = opened && !closing ? 1 : 0
        if (closing) finishClosing()
    }
    onOpenedChanged: {
        openingAnimation.stop()
        closing = false
        openingPhase = opened && reducedMotion ? 1 : 0
        if (opened) {
            if (!reducedMotion) runPhase(1)
            toStart()
        }
    }
    // Every opening starts at its first children: a ring's first one stands
    // beside the folder. Another folder opened while the last one is still
    // shown starts there too (FolderExpansionHost.openFolder).
    function toStart() {
        viewport.cancelFlick()
        // At once: the contents glide only while the keys choose no child.
        selectedChildId = ""
        keyboardSelection = true
        viewport.contentX = 0
        viewport.contentY = 0
        keyboardSelection = false
        selectedChildId = entries.length ? String(entries[0].id) : ""
    }

    function indexForId(id) {
        for (let i = 0; i < entries.length; ++i)
            if (String(entries[i].id) === id) return i
        return -1
    }
    function selectChild(id) {
        const index = indexForId(id)
        if (!opened || openingInProgress || index < 0 || entries[index].selectable !== true) return false
        selectedChildId = id
        childSelected(id)
        return true
    }
    // The child an arrow key pointing at (dx, dy) goes to.
    function moveSelection(dx, dy) {
        if (!entries.length) return
        keyboardSelection = true
        lastPointerPosition = positionObserver.point.position
        const places = entries.map(function(entry, at) {
            const child = childRepeater.itemAt(at)
            return child && child.onPath ? child.point : null
        })
        const index = LayoutEngine.folderKeyTarget(places, Math.max(0, indexForId(selectedChildId)),
                                                   geometry.columns, ring !== null, dx, dy)
        selectedChildId = String(entries[index].id)
        viewport.cancelFlick()
        if (travels) {
            // Bring the selected child onto the path or the ring with the
            // least travel.
            const offset = Math.max(index - (travelCapacity - 1), Math.min(index, pathTarget))
            viewport.contentY = Math.max(0, Math.min(travelMaximum, offset)) * pathScrollStep
            return
        }
        const point = geometry.entries[index]
        const x = point.x < viewport.contentX ? point.x
            : Math.max(viewport.contentX, point.x + geometry.cellWidth - viewport.width)
        const y = point.y < viewport.contentY ? point.y
            : Math.max(viewport.contentY, point.y + geometry.cellHeight - viewport.height)
        viewport.contentX = Math.max(0, Math.min(x, viewport.contentWidth - viewport.width))
        viewport.contentY = Math.max(0, Math.min(y, viewport.contentHeight - viewport.height))
    }
    onEntriesChanged: if (indexForId(selectedChildId) < 0)
        selectedChildId = entries.length ? String(entries[0].id) : ""
    Keys.onEscapePressed: event => { dismissRequested(); event.accepted = true }
    Keys.onLeftPressed: event => { moveSelection(-1, 0); event.accepted = true }
    Keys.onUpPressed: event => { moveSelection(0, -1); event.accepted = true }
    Keys.onRightPressed: event => { moveSelection(1, 0); event.accepted = true }
    Keys.onDownPressed: event => { moveSelection(0, 1); event.accepted = true }
    Keys.onReturnPressed: event => { selectChild(selectedChildId); event.accepted = true }
    Keys.onEnterPressed: event => { selectChild(selectedChildId); event.accepted = true }

    contentItem: Column {
        id: column
        spacing: 8
        DesktopLabel {
            id: heading
            width: parent.width
            text: root.folderTitle
            textFormat: Text.PlainText
            font.bold: true
            elide: Text.ElideRight
            wrapMode: Text.NoWrap
            visible: root.entries.length === 0
        }
        DesktopLabel {
            id: emptyNotice
            width: parent.width
            visible: root.entries.length === 0
            text: root.snapshot.status === "empty" ? qsTr("This folder is empty.")
                : qsTr("This folder is unavailable.")
            wrapMode: Text.Wrap
        }
        Flickable {
            id: viewport
            objectName: "folderViewport"
            // Contents opening to the left keep against the folder's edge.
            x: root.geometry.side === "left" ? parent.width - width : 0
            width: root.geometry.side === "left"
                ? Math.min(parent.width, root.geometry.width) : parent.width
            height: root.entries.length ? Math.min(root.geometry.height,
                Math.max(56, root.maximumHeight - 20
                    - [heading, emptyNotice, currentName, pageNotice]
                        .reduce(function(total, label) {
                            return total + (label.visible ? label.implicitHeight + column.spacing : 0)
                        }, 0))) : 0
            contentWidth: root.geometry.width
            // A path or a ring does not scroll as a list: the view only
            // supplies how far the folder has moved along it.
            contentHeight: root.travels
                ? height + root.travelMaximum * root.pathScrollStep
                : root.geometry.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.AutoFlickIfNeeded
            // A touchpad's travel is followed at once.
            property bool followed: false
            Behavior on contentY {
                id: glide
                enabled: root.opened && !root.openingInProgress && !root.reducedMotion
                    && !root.keyboardSelection && !viewport.dragging && !viewport.flicking && !viewport.followed
                NumberAnimation { id: gliding; duration: 120; easing.type: Easing.OutCubic }
            }
            ScrollInput {
                parent: viewport
                flickables: [viewport]
                verticalFrom: view => gliding.running && !viewport.followed ? Number(glide.targetValue) : view.contentY
                wheelConsumer: function(event, pixels) {
                    viewport.followed = pixels.y !== 0
                    scroll(event, pixels)
                    viewport.followed = false
                }
                verticalNotch: root.notchHeight
                horizontalNotch: root.notchWidth
                // A touchpad moves a path or a ring one child per pitch of travel.
                verticalPixelScale: root.travels
                    ? root.pathScrollStep / Math.max(1, root.travelPitch) : 1
                sensitivity: root.scrollSensitivity
            }
            Repeater {
                id: childRepeater
                model: root.childIds
                delegate: Item {
                    id: child
                    required property int index
                    readonly property var modelData: root.entries[index] || ({})
                    readonly property var point: root.geometry.followsPath
                        ? LayoutEngine.expansionPathPoint(root.geometry, root.path,
                                                          index, root.pathOffset)
                        : root.ring ? root.ringPlace(index)
                        : root.geometry.entries[index] || ({ x: 0, y: 0 })
                    readonly property bool onPath:
                        !root.travels || point.onPath === true
                    objectName: "folder-child-" + index
                    function holds(x, y) {
                        const wide = Math.max(root.geometry.iconSize, Number(root.standLayout.width) || 0)
                        return LayoutEngine.onFolderChild(x, y,
                            { x: (width - wide) / 2, y: 0, width: wide,
                              height: root.geometry.iconSize + root.standLayout.above + root.standLayout.below },
                            root.showNames ? nameLabel : null)
                    }
                    // The curve stays where it is while the view moves under
                    // it: wheel, held dragging and keys all walk the same path.
                    x: point.x
                    y: root.travels ? viewport.contentY + point.y : point.y
                    width: root.geometry.cellWidth
                    height: root.geometry.cellHeight
                    // A child beyond either end stays in the scene for
                    // assistive tools but is neither drawn nor pressed. A
                    // child on a path or a ring carries how much of it is
                    // shown; a laid-out child is shown whole. Read from the
                    // point alone, so a change of layout never pairs the new
                    // layout with the old point.
                    opacity: point.visibility !== undefined ? point.visibility : 1
                    Accessible.role: Accessible.Button
                    Accessible.name: String(modelData.displayName || modelData.name || "")
                    Accessible.onPressAction: root.selectChild(String(modelData.id))
                    IconMotionController {
                        id: motion
                        objectName: "folder-motion-" + child.index
                        // An item on a stand does not rise into its place: it
                        // would pass over its stand. A free panel's opening
                        // does not raise its items either.
                        profiles: root.standLayout.drawn ? [] : root.openingProfiles
                        reducedMotion: root.reducedMotion
                        revealed: root.opened
                        sceneVisible: root.visible && root.opened
                        entryIndex: child.index
                    }
                    IconScene {
                        id: iconView
                        x: (parent.width - width) / 2
                        // Risen over its stand, as on a free panel's opening.
                        y: root.standLayout.above
                        width: root.geometry.iconSize
                        height: width
                        entry: child.modelData
                        logicalSize: root.geometry.iconSize
                        iconStyleDefinition: root.iconStyleDefinition
                        tileSettings: root.pedestalSettings
                        standAppearance: root.standAppearance
                        showIndicator: false
                        disabled: child.modelData.selectable !== true
                        // One is lit: the one Enter opens.
                        hovered: root.keyboardSelection ? root.selectedChildId === String(child.modelData.id)
                                                        : pointer.containsMouse
                        reducedMotion: root.reducedMotion
                        glyphMotion: MotionChannels.motionFor(motion.channels, "icon", { size: root.geometry.iconSize })
                    }
                    DesktopLabel {
                        id: nameLabel
                        objectName: "folder-name-" + child.index
                        // On whole pixels of the view, so its letters stay
                        // sharp: the desktop label is drawn through its
                        // shadow's picture.
                        x: Math.round(child.x - viewport.contentX) - (child.x - viewport.contentX)
                        // Under the icon and under its stand as drawn.
                        y: Math.round(child.y - viewport.contentY
                                      + Math.max(root.geometry.iconSize + root.standLayout.above
                                                     + root.standLayout.below,
                                                 iconView.y + iconView.standDrawnBottom) + 4)
                            - (child.y - viewport.contentY)
                        width: parent.width
                        // (A part of a pixel lost to that would take its last
                        // line.)
                        height: Math.max(0, Math.ceil(root.geometry.cellHeight - y))
                        visible: root.showNames
                        text: String(child.modelData.displayName || child.modelData.name || "")
                        textFormat: Text.PlainText
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.Wrap
                        maximumLineCount: 2
                        elide: Text.ElideRight
                    }
                    MouseArea {
                        id: pointer
                        anchors.fill: parent
                        // The empty room beside the icon answers too, but not
                        // where a neighbour's icon or name is.
                        containmentMask: QtObject {
                            function contains(point: point): bool {
                                return child.holds(point.x, point.y)
                                    || point.x >= 0 && point.x <= child.width && point.y >= 0
                                        && point.y <= child.height
                                        && !root.childHeldAt(child.x + point.x, child.y + point.y)
                            }
                        }
                        enabled: root.opened && !root.openingInProgress && child.onPath
                        preventStealing: false
                        hoverEnabled: true
                        onEntered: if (!root.keyboardSelection)
                            root.selectedChildId = String(child.modelData.id)
                        onPositionChanged: if (!root.keyboardSelection)
                            root.selectedChildId = String(child.modelData.id)
                        onClicked: {
                            root.keyboardSelection = false
                            root.selectChild(String(child.modelData.id))
                        }
                    }
                    QQC2.ToolTip.visible: pointer.containsMouse && !root.showNames
                    // Plain text: "<" followed by a zero-width space is never a tag.
                    QQC2.ToolTip.text: String(modelData.displayName || modelData.name || "")
                        .replace(/</g, "<\u200B")
                }
            }
        }
        DesktopLabel {
            id: currentName
            width: parent.width
            text: {
                const index = root.indexForId(root.selectedChildId)
                return index >= 0 ? String(root.entries[index].displayName || root.entries[index].name || "") : ""
            }
            textFormat: Text.PlainText
            elide: Text.ElideMiddle
            wrapMode: Text.NoWrap
            visible: root.entries.length > 0 && !root.showNames
        }
        DesktopLabel {
            id: pageNotice
            width: parent.width
            visible: root.snapshot.truncated === true
            text: qsTr("Showing the first 48 items.")
            wrapMode: Text.Wrap
        }
    }
}
