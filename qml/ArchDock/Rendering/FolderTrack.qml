import QtQuick
import QtQuick.Controls as QQC2
import QtQuick.Effects
import "MotionChannels.js" as MotionChannels
import "PlatformGeometry.js" as PlatformGeometry

// A free panel's folder contents on a path: "Along the dock",
// where the dock's own track continues outside it, or the fan, arc and
// ring of LayoutEngine.folderShape(). The host traces the path, and the small
// panel drawn under it, in this item's coordinates; this item stands the
// children on it, unfolds them from the folder icon and folds them back, and
// takes the pointer, wheel and keyboard. Shared presentation only; the panel
// backend revalidates every selected ID.
Item {
    id: root
    // Its holograms move at their full rate while the pointer is over it.
    HologramPointer {}
    property var snapshot: ({ status: "unavailable", entries: [] })
    property string folderTitle: ""
    // "track" (Along the dock), "fan", "arc", "ring" or "mobius".
    property string shape: "track"
    property int duration: 260
    property string easing: "outBack"
    property bool reducedMotion: false
    property bool opened: false
    property bool showNames: true
    property var iconStyleDefinition: ({})
    // The stands under the children: the panel's pedestal settings, with the
    // Pedestals page's "Folder item stands" choice as their shape; the
    // panel's look, which stands in the panel's look wear, and a piece of
    // the panel's decoration for them to wear (StandPiece2D), or null.
    property var pedestalSettings: ({})
    property string appearance: "glass"
    property QtObject standPiece: null
    property int iconSize: 48
    // The path as { x, y, scale } samples - an open path's children stand
    // centred on its middle sample, which the folder faces, or from its first
    // when they start at the folder - and the folder icon's centre: the
    // children unfold from there.
    property var samples: []
    // A ring folder's second circle round the first, as samples like
    // `samples`: the children the ring cannot hold go on round it.
    property var rings: []
    property bool closedPath: false
    property bool startAtFolder: false
    // At most this many children on the path at once; 0
    // is as many as fit.
    property int pathCapacity: 0
    // The distance between neighbours on the path; 0 keeps the dock's pitch.
    property real pathPitch: 0
    // A shape on a 3D panel's plane: its children are drawn at their
    // samples' scale, and neighbours stand a pitch apart at that size.
    property bool measureAsDrawn: false
    // At most this many at once on each of a ring's circles; 0 is as many
    // as fit.
    property var ringLimits: []
    // A Möbius band's path: each of its loops holds half the children,
    // none where they cross (LayoutEngine.lobedTrackLayout()).
    property bool lobedPath: false
    // A grid's cells in this item's coordinates ({ columns, rows, cells },
    // LayoutEngine.gridTrackLayout()); null for a path. The wheel moves a
    // grid a row at a time.
    property var gridCells: null
    // The small panel under the children, { points, closed } in this item's
    // coordinates, drawn in the panel's look (LayoutEngine.themeStyle()).
    property var outline: null
    // On a drawn band each child's stand has its base on the band and the
    // icon stands above it; elsewhere the icon's middle is on the path.
    property bool standsOnPath: false
    // On a tilted 3D panel, the dock's middle in these coordinates and its
    // drawn half height: a child standing above the middle (the far side)
    // carries its name above its icon, away from the ring, and stands on
    // the path by its stand's base; one below it carries its name below and
    // its icon on the path, its stand below; between, the standing point
    // glides from the one to the other across the dock's height.
    property real dockMiddleY: NaN
    // The middle, up the screen, of a ring with two circles lying on a 3D
    // panel's plane; none on a flat one.
    property real ringMiddleY: NaN
    property real dockHalfHeight: 0
    property bool outlineFilled: false
    property var outlineStyle: null
    property real outlineOpacity: 0.9
    // The notice of a folder that holds more than its opening shows: its
    // size as it is written, and where the host puts its corner, from the
    // folder icon's middle; null where it has no place.
    readonly property size noticeSize: Qt.size(pageNotice.implicitWidth, pageNotice.implicitHeight)
    property var noticeCorner: null
    // The same of the words of a folder that shows nothing; without a place
    // from the host they stand over the folder icon.
    readonly property size emptyNoticeSize: Qt.size(emptyNotice.implicitWidth, emptyNotice.implicitHeight)
    property var emptyNoticeCorner: null
    // Where the shape stands - apex, centre, radius - for diagnostics.
    property var shapeInfo: null
    // Steps per wheel notch, or per pitch of touchpad travel.
    property real scrollSensitivity: 1
    property point expansionOrigin: Qt.point(width / 2, height / 2)
    // An opening runs this phase from 0 to 1 over the folder animation, a
    // closing from 1 to 0; `openingProgress` is the chosen motion at that
    // time, so a closing plays the opening backwards.
    property real openingPhase: opened ? 1 : 0
    readonly property real openingProgress: MotionChannels.folderEasing(easing, openingPhase)
    readonly property bool openingInProgress: phaseAnimation.running
    property bool closing: false
    property string selectedChildId: ""
    property bool keyboardSelection: false
    // Where the pointer last moved over a child, in the window.
    property point pointerAt: Qt.point(-1, -1)
    readonly property var entries: (snapshot.entries || []).slice(0, 48)
    // The children drawn, by their ids and order: contents asked for again
    // keep them where only their pictures are new, so a press or a hover on
    // one goes on.
    readonly property string childKey: JSON.stringify(entries.map(function(entry) { return String(entry.id) }))
    readonly property var childIds: JSON.parse(childKey || "[]")
    // The stands under the children reach above and below an icon's cell:
    // the icon floats over its stand (the Pedestals page), and its name
    // stays clear under the stand.
    readonly property var standLayout: PlatformGeometry.pedestalLayout(pedestalSettings, iconSize)
    readonly property real cellWidth: Math.max(showNames ? 108 : iconSize, standLayout.width)
    readonly property real cellHeight: iconSize + standLayout.above + standLayout.below + nameHeight
    // The icon with its stand, without its name.
    readonly property real bodyWidth: Math.max(iconSize, standLayout.width)
    // Two lines of a name and its gap from the body; nothing without names.
    readonly property real nameHeight: showNames ? nameMetrics.height * 2 + 4 : 0
    // The stand's base below the cell's top: on a free panel's path the
    // icon is raised inside its cell and the stand sits about the cell's
    // middle, so the base is not the cell's bottom. Without a stand it is
    // the icon's middle.
    readonly property real standFoot: (iconSize + standLayout.above + standLayout.below) / 2
        + standLayout.standCentre + standLayout.height / 2
    // Neighbours along the dock's curve: a name's width apart, or an icon
    // and a gap.
    readonly property real pitch: pathPitch > 0 ? pathPitch
        : showNames ? cellWidth + 6 : Math.max(iconSize, standLayout.width) + 14
            + standLayout.above + standLayout.below
    // How far the wheel or keys have moved the children along the path, in
    // slots, and where a wheel step is taking them; never saved.
    property real trackOffset: 0
    property real travelTarget: 0
    // Wheel input not yet worth a whole step.
    property real wheelRemainder: 0
    readonly property var track: trackAt(trackOffset)
    // The children's places on the path, the wheel having moved them
    // `offset` places along it.
    function trackAt(offset) {
        return gridCells ? LayoutEngine.gridTrackLayout(gridCells, entries.length, offset)
            : LayoutEngine.folderTrackLayout(
            samples, entries.length, pitch, offset,
            { closed: closedPath, start: startAtFolder ? "start" : "centre", capacity: pathCapacity, rings: rings,
              unscaled: measureAsDrawn, ringLimits: ringLimits, lobes: lobedPath })
    }
    // How a child is drawn at a point of the opening's motion, `progress`
    // (the eased phase, beyond 1 where the motion swings past the place):
    // the children are drawn by these, and drawnBounds() finds by them
    // everything they draw over the whole motion.
    // The opening's growth: a motion that swings past its place swings the
    // size with it.
    function grownScaleAt(progress) {
        return 0.3 + 0.7 * Math.max(0, Math.min(1.3, progress))
    }
    // The icon's centre, travelling from the folder icon to its place.
    function centreAt(placed, progress) {
        return Qt.point(expansionOrigin.x + (placed.x - expansionOrigin.x) * progress,
                        expansionOrigin.y + (placed.y - expansionOrigin.y) * progress)
    }
    // How much of the way from the icon's middle to the stand's base the
    // standing point is: all of it behind a tilted dock's middle or on any
    // drawn band, none of it before the middle or off a band.
    function standShareAt(centreY) {
        if (!standsOnPath) return 0
        return isFinite(dockMiddleY) && dockHalfHeight > 0
            ? Math.max(0, Math.min(1, (dockMiddleY - centreY) / dockHalfHeight * 0.5 + 0.5)) : 1
    }
    // A child on the far side of a tilted ring carries its name above its
    // icon, away from the ring; so does one behind the middle on the second
    // circle of a tilted ring.
    function nameAboveAt(centreY, placed) {
        if (isFinite(ringMiddleY) && placed && placed.circle !== undefined)
            return LayoutEngine.ringNameAbove(placed.circle, placed.y, ringMiddleY)
        return isFinite(dockMiddleY) && centreY < dockMiddleY
    }
    // The top of a child's cell, hung from its standing point: the icon's
    // middle on the place, or the stand's base, or between.
    function cellTopAt(centreY, drawnScale) {
        return centreY - (iconSize / 2 + standLayout.above
                          + (standFoot - iconSize / 2 - standLayout.above) * standShareAt(centreY)) * drawnScale
    }
    // Everything the opening draws over its whole motion, opening and
    // closing, in this item's pixels: each child's icon with its stand and
    // its name, from the folder icon to as far past its place as the motion
    // swings, grown with it; the children where the wheel has moved them
    // half a place; and the outline, which grows from the folder with them.
    // Null when nothing is drawn. The host makes its window this large, so
    // nothing is cut off at the window's edge. `resting` leaves the motion
    // out: the children at their places.
    function drawnBounds(resting) {
        const progresses = [1]
        if (!reducedMotion && resting !== true)
            for (let step = 1; step <= 40; ++step)
                progresses.push(MotionChannels.folderEasing(easing, step / 40))
        const farthest = Math.max.apply(null, progresses)
        const boxes = []
        const add = function(x, y, width, height) {
            if (isFinite(x) && isFinite(y) && width > 0 && height > 0)
                boxes.push({ x: x, y: y, width: width, height: height })
        }
        // The wheel brings every child to every place, so each place holds
        // the tallest name.
        let tallestName = 0
        for (let index = 0; index < entries.length; ++index) {
            const child = childRepeater.itemAt(index)
            tallestName = Math.max(tallestName, child ? child.nameDrawnHeight : nameHeight)
        }
        const childAt = function(child, placed, progress) {
            const grown = grownScaleAt(progress)
            const scale = Math.max(0.35, Number(placed.scale) || 1) * grown
            const centre = centreAt(placed, progress)
            const top = cellTopAt(centre.y, scale)
            // The icon with its stand, from the cell's top: an icon that
            // floats over its stand rises into the room above it.
            const standBottom = Math.max(1, child ? child.standBottomShare : 1) * iconSize * scale
            const wide = Math.max(iconSize, Number(standLayout.width) || 0) * scale
            add(centre.x - wide / 2, top, wide, standLayout.above * scale + standBottom)
            if (!showNames) return
            // The name keeps a cell's width and grows with the child, from
            // its top, or from its bottom above the icon.
            const height = tallestName
            const above = nameAboveAt(centre.y, placed)
            // Above its icon it keeps clear of the icon as drawn, whose tile
            // may reach past its square.
            const iconTop = top + (standLayout.above + iconSize / 2 + (child ? child.iconRise : -iconSize / 2)) * scale
            const nameTop = above ? Math.min(top - height - 4, iconTop - height - 4)
                : top + Math.max((iconSize + standLayout.above + standLayout.below) * scale,
                                 standLayout.above * scale + standBottom) + 4
            add(centre.x - cellWidth * grown / 2 - 1, (above ? nameTop + height * (1 - grown) : nameTop) - 1,
                cellWidth * grown + 2, height * grown + 2)
        }
        const start = trackAt(0), between = trackAt(0.5)
        for (let index = 0; index < entries.length; ++index) {
            const child = childRepeater.itemAt(index)
            const placed = start.entries[index]
            if (placed && placed.visibility > 0)
                for (const progress of progresses) childAt(child, placed, progress)
            const passing = between.entries[index]
            if (passing && passing.visibility > 0) childAt(child, passing, 1)
        }
        // The outline, its line and glow, grows from the folder as well.
        const reach = Math.max(1, outlineStyle ? (Number(outlineStyle.lineWidth) || 0) / 2
                                                 + (Number(outlineStyle.blur) || 0) : 0)
        const ribbon = outline && outline.ribbon ? outline.ribbon.left.concat(outline.ribbon.right) : []
        const points = outline ? (outline.points || []).concat(...(outline.loops || []), ribbon) : []
        for (const point of points)
            for (const progress of [1, farthest]) {
                const x = expansionOrigin.x + (point.x - expansionOrigin.x) * progress
                const y = expansionOrigin.y + (point.y - expansionOrigin.y) * progress
                add(x - reach, y - reach, 2 * reach, 2 * reach)
            }
        return boxes.length ? LayoutEngine.unitedBounds(boxes) : null
    }
    // What the popup reports about its layout, for the same consumers.
    readonly property var geometry: ({ layout: shape, side: "track" })
    signal childSelected(string childId)
    signal dismissRequested()
    // The closing has played out: the host may hide its window.
    signal closeFinished()
    // A wheel event the folder took, as Qt delivered it, and the whole steps
    // it made.
    signal wheelTaken(real angleDelta, real pixelDelta, int steps)
    objectName: "folderTrack"
    focus: true
    activeFocusOnTab: true
    Accessible.name: folderTitle

    NumberAnimation {
        id: phaseAnimation
        target: root
        property: "openingPhase"
        easing.type: Easing.Linear
        onFinished: if (root.closing) root.finishClosing()
    }
    // One wheel step eases the children to their next places, as on the dock;
    // a step that arrives meanwhile retargets it.
    NumberAnimation {
        id: travelAnimation
        target: root
        property: "trackOffset"
        duration: 100
        easing.type: Easing.OutCubic
    }
    function runPhase(to) {
        phaseAnimation.stop()
        phaseAnimation.from = openingPhase
        phaseAnimation.to = to
        phaseAnimation.duration = Math.max(1, Math.round(
            Math.max(80, Math.min(1200, duration)) * Math.abs(to - openingPhase)))
        phaseAnimation.start()
    }
    function finishClosing() {
        closing = false
        closeFinished()
    }
    // Fold the children back into the folder, then report it.
    function close() {
        if (closing) return
        closing = true
        if (reducedMotion || !opened || openingPhase <= 0) {
            phaseAnimation.stop()
            openingPhase = 0
            finishClosing()
            return
        }
        runPhase(0)
    }
    // Opened again while it was closing: it opens from where it has got to.
    function reopen() {
        if (!closing) return
        closing = false
        if (reducedMotion) {
            phaseAnimation.stop()
            openingPhase = 1
        } else {
            runPhase(1)
        }
    }
    onReducedMotionChanged: if (reducedMotion) {
        phaseAnimation.stop()
        openingPhase = opened && !closing ? 1 : 0
        if (closing) finishClosing()
    }
    onOpenedChanged: {
        phaseAnimation.stop()
        travelAnimation.stop()
        closing = false
        openingPhase = opened && reducedMotion ? 1 : 0
        if (opened) {
            if (!reducedMotion) runPhase(1)
            toStart()
        }
    }
    // Every opening starts at its first children; another folder opened while
    // the last one is still shown too (FolderTrackHost.openFolder).
    function toStart() {
        travelAnimation.stop()
        trackOffset = 0
        travelTarget = 0
        wheelRemainder = 0
        selectedChildId = entries.length ? String(entries[0].id) : ""
        keyboardSelection = false
    }
    onEntriesChanged: if (indexForId(selectedChildId) < 0)
        selectedChildId = entries.length ? String(entries[0].id) : ""

    function indexForId(id) {
        for (let i = 0; i < entries.length; ++i)
            if (String(entries[i].id) === id) return i
        return -1
    }
    function selectChild(id) {
        const index = indexForId(id)
        if (!opened || openingInProgress || index < 0 || entries[index].selectable !== true) return false
        const placed = track.entries[index]
        if (!placed || !placed.onTrack) return false
        selectedChildId = id
        childSelected(id)
        return true
    }
    // Moves every child `steps` slots along the path, round past its ends.
    function moveAlong(steps) {
        if (!steps || !entries.length) return
        travelTarget = Math.round(travelTarget) + steps
        travelAnimation.stop()
        if (reducedMotion || !opened) {
            trackOffset = travelTarget
            return
        }
        travelAnimation.from = trackOffset
        travelAnimation.to = travelTarget
        travelAnimation.start()
    }
    // Wheel input gathers into whole steps: 120 angle units are one
    // notch, a touchpad's pixels count by the pitch between two children, and
    // the panel's Scroll sensitivity says how many steps that makes. As on the
    // dock, turning the wheel away moves the children on towards the end of
    // the path; turning it back brings the next ones in there. Returns the
    // steps taken.
    function takeWheel(angleDelta, pixelDelta) {
        const pixels = Number(pixelDelta) || 0
        const notches = pixels !== 0 ? pixels / Math.max(1, pitch) : (Number(angleDelta) || 0) / 120
        const sensitivity = Math.max(0.25, Math.min(4, Number(scrollSensitivity) || 1))
        wheelRemainder += notches * sensitivity
        const steps = wheelRemainder >= 0
            ? Math.floor(wheelRemainder + 1e-6) : Math.ceil(wheelRemainder - 1e-6)
        wheelRemainder -= steps
        moveAlong(steps)
        wheelTaken(Number(angleDelta) || 0, pixels, steps)
        return steps
    }
    function wheelEvent(wheel, normalizedPixels) {
        const delta = normalizedPixels || wheel.pixelDelta
        const pixels = delta.y !== 0 ? delta.y : delta.x
        const angle = wheel.angleDelta.y !== 0 ? wheel.angleDelta.y : wheel.angleDelta.x
        if (opened && !closing)
            takeWheel(angle, pixels)
        wheel.accepted = true
    }
    // The child an arrow key pointing at (dx, dy) goes to.
    function moveSelection(dx, dy) {
        if (!entries.length) return
        keyboardSelection = true
        const places = trackAt(travelTarget).entries.map(function(placed) { return placed.onTrack ? placed : null })
        const index = LayoutEngine.folderKeyTarget(places, Math.max(0, indexForId(selectedChildId)),
                                                   gridCells ? gridCells.columns : 0, closedPath, dx, dy)
        selectedChildId = String(entries[index].id)
        // Bring the selected child onto the path with the least travel.
        travelAnimation.stop()
        trackOffset = travelTarget
        wheelRemainder = 0
        travelTarget = LayoutEngine.folderTravelTo(track, index, trackOffset)
        trackOffset = travelTarget
    }
    // Whether a point is on the small panel drawn under the children.
    function onOutline(x, y) {
        const loops = outline && outline.closed ? outline.loops || [] : []
        const points = loops.length ? loops[loops.length - 1]
            : outline && outline.closed ? outline.points || [] : []
        let inside = false
        for (let i = 0, j = points.length - 1; i < points.length; j = i++) {
            const a = points[i], b = points[j]
            if ((a.y > y) !== (b.y > y) && x < (b.x - a.x) * (y - a.y) / (b.y - a.y) + a.x)
                inside = !inside
        }
        return inside
    }
    Keys.onEscapePressed: event => { dismissRequested(); event.accepted = true }
    Keys.onLeftPressed: event => { moveSelection(-1, 0); event.accepted = true }
    Keys.onUpPressed: event => { moveSelection(0, -1); event.accepted = true }
    Keys.onRightPressed: event => { moveSelection(1, 0); event.accepted = true }
    Keys.onDownPressed: event => { moveSelection(0, 1); event.accepted = true }
    Keys.onReturnPressed: event => { selectChild(selectedChildId); event.accepted = true }
    Keys.onEnterPressed: event => { selectChild(selectedChildId); event.accepted = true }

    // Whether a child's icon, stand or name is drawn at (x, y).
    function childHeldAt(x, y) {
        for (let index = 0; index < childRepeater.count; ++index) {
            const child = childRepeater.itemAt(index)
            if (child && child.placed.onTrack === true && child.holds(x - child.x, y - child.y)) return true
        }
        return false
    }

    // A press beside the children and their small panel closes the folder, not
    // one on a child that takes none yet while the folder opens; the wheel
    // moves the children along the path.
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        onPressed: mouse => {
            if (!root.onOutline(mouse.x, mouse.y) && !root.childHeldAt(mouse.x, mouse.y)) root.dismissRequested()
        }
    }
    ScrollInput {
        wheelConsumer: function(wheel, pixels) { root.wheelEvent(wheel, pixels) }
    }
    // The fan's sector or the second ring, in the panel's own look: its
    // track's colour, width and glow. It grows from the folder as it opens.
    // The faint fill and the line are separate canvases, so only the line
    // glows. The glow is blurred on the graphics card; a Canvas shadow blur
    // over a window-sized canvas runs on the main thread and took about half
    // a second at every opening.
    Canvas {
        id: outlineFill
        objectName: "folderOutlineFill"
        anchors.fill: parent
        visible: outlineCanvas.visible && root.outlineFilled
        opacity: outlineCanvas.opacity
        transform: Scale {
            origin.x: root.expansionOrigin.x
            origin.y: root.expansionOrigin.y
            xScale: Math.max(0, root.openingProgress)
            yScale: Math.max(0, root.openingProgress)
        }
        onPaint: {
            const context = getContext("2d")
            context.reset()
            const points = root.outline ? root.outline.points || [] : []
            const style = root.outlineStyle
            if (points.length < 3 || !style || !root.outlineFilled) return
            root.traceOutline(context, points, 0)
            if (root.outline.closed) context.closePath()
            context.globalAlpha = 0.18
            context.fillStyle = style.stroke
            // A band that goes round twice is filled between its edges only.
            context.fillRule = root.outline.evenOdd ? Qt.OddEvenFill : Qt.WindingFill
            context.fill()
        }
        onVisibleChanged: if (visible) requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: root
            function onOutlineChanged() { outlineFill.requestPaint() }
            function onOutlineStyleChanged() { outlineFill.requestPaint() }
            function onOutlineFilledChanged() { outlineFill.requestPaint() }
        }
    }
    Canvas {
        id: outlineCanvas
        objectName: "folderOutline"
        anchors.fill: parent
        visible: root.outline !== null && root.outlineStyle !== null
            && root.outlineStyle.trackVisible !== false
        opacity: Math.max(0, Math.min(1, root.outlineOpacity))
            * Math.max(0, Math.min(1, root.openingProgress * 1.5))
        transform: Scale {
            origin.x: root.expansionOrigin.x
            origin.y: root.expansionOrigin.y
            xScale: Math.max(0, root.openingProgress)
            yScale: Math.max(0, root.openingProgress)
        }
        // The panel's track glow: its colour, as far as its blur reached.
        // Round a solid band (a Möbius strip) the glow stays close, so its
        // loops stay open.
        readonly property real glowBlur: !root.outlineStyle ? 0
            : (Number(root.outlineStyle.blur) || 0) * (root.outline && root.outline.ribbon ? 0.35 : 1)
        layer.enabled: visible && glowBlur > 0
        // (Drawn in software, without shaders, it has none.)
        layer.effect: GraphicsInfo.api !== GraphicsInfo.Software ? outlineGlowEffect : null
        Component {
            id: outlineGlowEffect

            MultiEffect {
                shadowEnabled: true
                shadowColor: root.outlineStyle ? root.outlineStyle.shadow : "transparent"
                shadowOpacity: 1
                shadowBlur: 1
                blurMax: Math.max(2, Math.round(1.5 * outlineCanvas.glowBlur))
                shadowHorizontalOffset: 0
                shadowVerticalOffset: 0
                autoPaddingEnabled: true
            }
        }
        onPaint: {
            const context = getContext("2d")
            context.reset()
            const points = root.outline ? root.outline.points || [] : []
            const style = root.outlineStyle
            if (points.length < 2 || !style) return
            if (root.outline.ribbon) {
                root.paintRibbon(context, root.outline.ribbon, style)
                return
            }
            context.lineWidth = style.lineWidth
            context.strokeStyle = style.stroke
            context.lineCap = "round"
            context.lineJoin = "round"
            // A shape may stroke only part of its outline (a fan's arc):
            // the rest is the faint fill's border alone.
            const first = Math.max(0, Math.floor(Number(root.outline.strokeFrom) || 0))
            const partial = first > 0 && first < points.length - 1
            root.traceOutline(context, points, partial ? first : 0)
            if (!partial && root.outline.closed) context.closePath()
            context.stroke()
            // A ring's second circle round the first.
            for (const loop of root.outline.loops || []) {
                if (loop.length < 3) continue
                root.traceOutline(context, loop, 0)
                context.closePath()
                context.stroke()
            }
        }
        onVisibleChanged: if (visible) requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: root
            function onOutlineChanged() { outlineCanvas.requestPaint() }
            function onOutlineStyleChanged() { outlineCanvas.requestPaint() }
        }
    }
    // A Möbius band as one solid ribbon in the panel's look, one colour and
    // one fill: each step of it two triangles, all turning the same way, so
    // where they meet, where the band twists and its sides cross as seen, or
    // where it crosses itself, nothing shows between them.
    function paintRibbon(context, ribbon, style) {
        const left = ribbon.left || [], right = ribbon.right || []
        const count = Math.min(left.length, right.length)
        if (count < 3) return
        const triangle = function(a, b, c) {
            const area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y)
            const corners = area < 0 ? [a, c, b] : [a, b, c]
            context.moveTo(corners[0].x, corners[0].y)
            context.lineTo(corners[1].x, corners[1].y)
            context.lineTo(corners[2].x, corners[2].y)
            context.closePath()
        }
        context.globalAlpha = 1
        context.fillRule = Qt.WindingFill
        context.fillStyle = Qt.lighter(style.stroke, 1.1)
        context.beginPath()
        for (let index = 0; index < count; ++index) {
            const next = (index + 1) % count
            triangle(left[index], left[next], right[next])
            triangle(left[index], right[next], right[index])
        }
        context.fill()
    }
    function traceOutline(context, points, from) {
        context.beginPath()
        context.moveTo(points[from].x, points[from].y)
        for (let index = from + 1; index < points.length; ++index)
            context.lineTo(points[index].x, points[index].y)
    }
    DesktopLabel {
        id: emptyNotice
        objectName: "folderTrackNotice"
        // On whole pixels, so its letters stay sharp: the desktop label is
        // drawn through its shadow's picture.
        x: Math.round(root.expansionOrigin.x + (root.emptyNoticeCorner ? root.emptyNoticeCorner.x : -width / 2))
        y: Math.round(root.expansionOrigin.y + (root.emptyNoticeCorner ? root.emptyNoticeCorner.y
                                                                       : -root.iconSize - height))
        wrapMode: Text.NoWrap
        visible: root.entries.length === 0
        text: root.snapshot.status === "empty" ? qsTr("This folder is empty.")
            : qsTr("This folder is unavailable.")
    }
    DesktopLabel {
        id: pageNotice
        objectName: "folderTrackPageNotice"
        x: root.noticeCorner ? Math.round(root.expansionOrigin.x + root.noticeCorner.x) : 0
        y: root.noticeCorner ? Math.round(root.expansionOrigin.y + root.noticeCorner.y) : 0
        wrapMode: Text.NoWrap
        visible: root.snapshot.truncated === true && root.entries.length > 0 && root.noticeCorner !== null
        opacity: Math.max(0, Math.min(1, root.openingProgress * 1.5))
        text: qsTr("Showing the first 48 items.")
    }
    Repeater {
        id: childRepeater
        model: root.childIds
        delegate: Item {
            id: child
            required property int index
            readonly property var modelData: root.entries[index] || ({})
            readonly property var placed: root.track.entries[index] || ({ x: 0, y: 0, scale: 1,
                onTrack: false, visibility: 0 })
            readonly property real grownScale: root.grownScaleAt(root.openingProgress)
            // The icon's drawn size: its depth on a tilted or projected
            // panel, and the growth.
            readonly property real drawnScale: Math.max(0.35, Number(placed.scale) || 1) * grownScale
            readonly property bool nameAbove: root.nameAboveAt(centreY, placed)
            readonly property real standShare: root.standShareAt(centreY)
            // Its icon with its stand as drawn, from the cell's top.
            readonly property real bodyHeight: (root.iconSize + root.standLayout.above
                                                + root.standLayout.below) * drawnScale
            function holds(x, y) {
                const wide = root.bodyWidth * drawnScale
                return LayoutEngine.onFolderChild(x, y,
                    { x: (width - wide) / 2, y: 0, width: wide, height: bodyHeight },
                    root.showNames ? nameLabel : null)
            }
            objectName: "folder-child-" + index
            readonly property point centre: root.centreAt(placed, root.openingProgress)
            readonly property real centreX: centre.x
            readonly property real centreY: centre.y
            // Its name's height as laid out, and how far down its icon's
            // square its stand is drawn, for drawnBounds().
            readonly property real nameDrawnHeight: nameLabel.implicitHeight
            // How far up from its icon square's middle its icon at rest
            // reaches, its tile included, at the icon's own size.
            readonly property real iconRise: iconView.restingIconRect.y - iconView.restingReach
            readonly property real standBottomShare: iconView.height > 0
                ? iconView.standDrawnBottom / iconView.height : 1
            x: centreX - width / 2
            y: root.cellTopAt(centreY, drawnScale)
            width: root.cellWidth * drawnScale
            height: root.cellHeight * drawnScale
            opacity: placed.visibility * Math.max(0, Math.min(1, root.openingProgress * 1.5))
            Accessible.role: Accessible.Button
            Accessible.name: String(modelData.displayName || modelData.name || "")
            Accessible.onPressAction: root.selectChild(String(modelData.id))
            IconMotionController {
                id: motion
                profiles: []
                reducedMotion: root.reducedMotion
                revealed: root.opened
                sceneVisible: root.visible && root.opened
                entryIndex: child.index
            }
            IconScene {
                id: iconView
                // The icon with its tile and stand, drawn at its own size and
                // made smaller as a whole with its distance (and with the
                // opening's growth) about the middle of its square.
                readonly property real middleY: (root.standLayout.above + root.iconSize / 2) * child.drawnScale
                x: (parent.width - width) / 2
                y: middleY - height / 2
                width: root.iconSize
                height: root.iconSize
                scale: child.drawnScale
                entry: child.modelData
                logicalSize: root.iconSize
                iconStyleDefinition: root.iconStyleDefinition
                tileSettings: root.pedestalSettings
                standAppearance: root.appearance
                standPiece: root.standPiece
                showIndicator: false
                disabled: child.modelData.selectable !== true
                // One is lit: the one Enter opens.
                hovered: root.keyboardSelection ? root.selectedChildId === String(child.modelData.id)
                                                : pointer.containsMouse
                reducedMotion: root.reducedMotion
                glyphMotion: MotionChannels.motionFor(motion.channels, "icon",
                                                      { size: root.iconSize })
            }
            DesktopLabel {
                id: nameLabel
                objectName: "folder-name-" + child.index
                // The name keeps the dock's own letter size and its cell's
                // width wherever its child stands along the depth: only the
                // opening's growth scales it, with the child. It stands on
                // whole pixels of the window, so its letters stay sharp (the
                // desktop label is drawn through its shadow's picture).
                x: Math.round(child.x + (parent.width - width) / 2) - child.x
                // Below the cell and below the stand as drawn, so the name never
                // crosses the stand or the icon; above the icon for a child on
                // the far side of a tilted ring, away from the ring, clear of
                // the icon as drawn.
                y: Math.round(child.y + (child.nameAbove
                    ? Math.min(-(height + 4), iconView.middleY + child.iconRise * child.drawnScale - height - 4)
                    : Math.max((root.iconSize + root.standLayout.above + root.standLayout.below) * child.drawnScale,
                               iconView.middleY + (iconView.standDrawnBottom - iconView.height / 2) * child.drawnScale)
                        + 4)) - child.y
                width: root.cellWidth
                visible: root.showNames
                text: String(child.modelData.displayName || child.modelData.name || "")
                textFormat: Text.PlainText
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                scale: child.grownScale
                transformOrigin: child.nameAbove ? Item.Bottom : Item.Top
            }
            MouseArea {
                id: pointer
                // The child's icon, stand and name, wherever the name stands
                // and however small the icon is beside it; the empty room
                // beside the icon too, where no neighbour is.
                anchors.fill: parent
                anchors.leftMargin: root.showNames ? Math.min(0, nameLabel.x) : 0
                anchors.rightMargin: root.showNames ? Math.min(0, child.width - nameLabel.x - nameLabel.width) : 0
                anchors.topMargin: root.showNames ? Math.min(0, nameLabel.y) : 0
                anchors.bottomMargin: root.showNames ? Math.min(0, child.height - nameLabel.y - nameLabel.height) : 0
                containmentMask: QtObject {
                    function contains(point: point): bool {
                        const x = pointer.x + point.x, y = pointer.y + point.y
                        return child.holds(x, y)
                            || x >= 0 && x <= child.width && y >= 0
                                && y <= (root.showNames && child.nameAbove ? child.bodyHeight : child.height)
                                && !root.childHeldAt(child.x + x, child.y + y)
                    }
                }
                enabled: root.opened && !root.openingInProgress && child.placed.onTrack === true
                hoverEnabled: true
                onEntered: if (!root.keyboardSelection) root.selectedChildId = String(child.modelData.id)
                onPositionChanged: mouse => {
                    // A child moving under a pointer that stays still is no
                    // move of the pointer: the keys keep their selection.
                    const at = pointer.mapToItem(null, mouse.x, mouse.y)
                    const still = Math.abs(at.x - root.pointerAt.x) < 0.5 && Math.abs(at.y - root.pointerAt.y) < 0.5
                    root.pointerAt = at
                    if (still && root.keyboardSelection) return
                    root.keyboardSelection = false
                    root.selectedChildId = String(child.modelData.id)
                }
                onClicked: {
                    root.keyboardSelection = false
                    root.selectChild(String(child.modelData.id))
                }
            }
            QQC2.ToolTip.visible: pointer.containsMouse && !root.showNames
            // Plain text: "<" followed by a zero-width space is never a tag.
            QQC2.ToolTip.text: String(modelData.displayName || modelData.name || "")
                .replace(/</g, "<​")
        }
    }
    FontMetrics { id: nameMetrics; font: Qt.application.font }
}
