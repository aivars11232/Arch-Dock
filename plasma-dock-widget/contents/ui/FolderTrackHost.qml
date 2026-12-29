import QtQuick
import QtQuick.Window
import ArchDock.Rendering 1.0
import org.kde.plasma.core as PlasmaCore

// A free panel's folder contents on a path outside the dock, in a transparent
// window just large enough for them and the folder they unfold from:
// "Along the dock" on the dock's own curve, which follows
// its shape, tilt and perspective, or a fan, an arc or a ring that
// opens from the folder along the way it faces out of the dock
// (LayoutEngine.folderShape()). The contents are drawn where they belong on
// the screen, relative to wherever the window really lands. A press beside
// them, or leaving the window, closes the folder through its closing motion.
PlasmaCore.Dialog {
    id: root
    property var snapshot: ({ status: "unavailable", entries: [] })
    // The folder last opened here, by its icon.
    property string openedAppId: ""
    property string folderTitle: ""
    // "track" (Along the dock), "fan", "arc", "ring" or "mobius".
    property string folderLayout: "track"
    // The shape it opened as: Along the dock opens as a fan where the screen
    // has no room for the dock's curve.
    property string openedLayout: folderLayout
    // A Möbius band opens where a ring would.
    readonly property bool ringLike: folderLayout === "ring" || folderLayout === "mobius"
    property int folderSpeed: 260
    property string folderEasing: "outBack"
    property bool reducedMotion: false
    property bool showNames: true
    property var iconStyleDefinition: ({})
    // The stands under the children (the panel's pedestal settings).
    property var pedestalSettings: ({})
    property int iconSize: 48
    property int fanOpening: 90
    property string ringSize: "small"
    // How far round the dock it opens along the dock (Along the dock reach).
    property string trackReach: "auto"
    // The spacing that spreads the children over a chosen reach; 0 keeps
    // the dock's own.
    property real trackPitch: 0
    // A function returning the dock's centre in the icon's parent's
    // coordinates, for a ring the size of the panel; null where the dock has
    // no radius.
    property var dockCentre: null
    // The panel's look, which the fan's sector and the ring are drawn in,
    // and the children's stands in the panel's look wear.
    property string appearance: "glass"
    // The panel's decoration as it is worn (its id, the viewer's colours, and
    // what has its lights' levels: level(group)), which the children's
    // stands wear when they are in the panel's look on a free panel; none
    // when the panel wears none.
    property string panelDecoration: ""
    property var decorationChoices: ({})
    property var decorationLevels: null
    // The panel band's half width, so the piece is as large as on the panel.
    property real decorationHalfWidth: 0
    // Whether the stands, as `pedestalSettings` has them, are in the panel's
    // look (the panel's own test, PanelScene.standsWearPanelLook).
    property bool standsInPanelLook: false
    property string customColor: ""
    property real panelOpacity: 0.9
    property real scrollSensitivity: 1
    // The clicked folder's drawn icon square and the way it faces out of the
    // dock; the dock's outer curve, a function returning { x, y, scale }
    // samples in the icon's parent's coordinates, the folder facing the
    // middle one, `extra` pixels further out than the dock's own step when
    // given; and the centres of the dock's other icons there, each as large as
    // the clicked folder's square, whatever size the children have.
    property Item folderItem: null
    property var outwardNormal: ({ x: 0, y: -1 })
    property var trackSamples: null
    property var obstacles: null
    readonly property real dockIconSize: folderItem && folderItem.width > 0 ? folderItem.width : iconSize
    // A function returning where a shape opens from on a 3D panel, { start,
    // direction } in the icon's parent's coordinates: the platform's edge
    // beside the folder and the way out of the platform there; null opens
    // the shape from the folder icon.
    property var outwardRay: null
    // A function returning a 3D panel's plane round the folder
    // (PanelScene.folderPlane), for a fan, arc or ring that lies on
    // it; null, or a function returning null, builds the shape flat.
    property var folderPlane: null
    // A function returning what the contents keep clear of on a 3D panel -
    // the platform as drawn and its icons (PanelScene.folderKeepOut) - in
    // the icon's parent's coordinates; null elsewhere.
    property var keepOut: null
    // How far the contents stay from the panel as drawn.
    readonly property real keepOutMargin: 4
    property bool requested: false
    property bool interactionAllowed: true
    // Measured when the folder opens, in screen coordinates.
    property var screenSamples: []
    // The dock's middle on the screen while a 3D panel's track is open:
    // a child above it carries its name above its icon, away from the
    // ring, the others below.
    property var screenDockMiddle: null
    // Whether the track's children stand on the curve by their stands (a 3D
    // panel), and the dock's drawn half height on the screen then.
    property bool trackStandsOnPath: false
    property real screenDockHalf: 0
    property var screenOutline: null
    property var screenShape: null
    property point screenOrigin: Qt.point(0, 0)
    property size windowSize: Qt.size(1, 1)
    readonly property real margin: 12
    readonly property var outlineStyle: LayoutEngine.themeStyle(appearance, customColor, iconSize)
    // How much room one child needs at the folder's own size: what the
    // smallest opening needs beside the panel.
    readonly property real childExtent: Math.max(content.cellWidth, content.cellHeight)
    signal childSelected(string childId)
    objectName: "folderTrackHost"
    type: PlasmaCore.Dialog.AppletPopup
    flags: Qt.Tool | Qt.FramelessWindowHint
    backgroundHints: PlasmaCore.Dialog.NoBackground
    color: "transparent"
    // A press elsewhere takes the keyboard from the folder, as Plasma's own
    // popups notice it (the contents' handler below); the folder then closes
    // through its closing motion rather than vanishing at once.
    hideOnWindowDeactivate: false
    onActiveChanged: if (!active && requested) closeFolder()
    visible: requested && interactionAllowed
    // Plasma puts the window on top of the attachment, centred across it:
    // the attachment alone chooses where the window lands. It is the visual
    // parent only while the folder is open: a hidden dialog that follows an
    // item on the dock slows every change of the dock, such as a drop.
    location: PlasmaCore.Types.BottomEdge
    property Item placementItem: null
    // A Dialog's default property is its main item, so the attachment's
    // component is a property.
    readonly property Component placementComponent: Component { Item {} }
    function releaseAttachment() {
        visualParent = null
        if (placementItem) placementItem.destroy()
        placementItem = null
    }
    onFolderItemChanged: releaseAttachment()
    Component.onDestruction: releaseAttachment()

    function local(point) {
        return { x: point.x - root.x, y: point.y - root.y }
    }
    // Where `item`'s points are on the screen. Its items are only moved,
    // turned and scaled, so three points give every other one; mapping each
    // of a curve's samples on its own, for every curve a folder tried, took a
    // good part of its opening. A transform that does more is mapped point
    // by point.
    function screenMapping(item) {
        const o = item.mapToGlobal(0, 0), a = item.mapToGlobal(1000, 0), b = item.mapToGlobal(0, 1000)
        const c = item.mapToGlobal(1000, 1000)
        const affine = function(x, y) {
            return { x: o.x + ((a.x - o.x) * x + (b.x - o.x) * y) / 1000,
                     y: o.y + ((a.y - o.y) * x + (b.y - o.y) * y) / 1000 }
        }
        const check = affine(1000, 1000)
        if (Math.abs(check.x - c.x) < 0.25 && Math.abs(check.y - c.y) < 0.25) return affine
        return function(x, y) {
            const point = item.mapToGlobal(x, y)
            return { x: point.x, y: point.y }
        }
    }
    // How much room there is beside the dock from `edge`, an x on the
    // screen, going `sideways`: to the screen's edge, or to the nearest other
    // panel about level with `y`.
    function roomBeside(edge, y, sideways, area, avoid) {
        let room = sideways > 0 ? area.x + area.width - edge : edge - area.x
        const reach = 2 * Math.max(content.cellWidth, content.cellHeight)
        for (const rect of avoid || []) {
            if (rect.y > y + reach || rect.y + rect.height < y - reach) continue
            const gap = sideways > 0 ? rect.x - edge : edge - (rect.x + rect.width)
            if (gap > -reach) room = Math.min(room, Math.max(0, gap))
        }
        return room
    }
    // Of shapes opening on either side of the dock, the better: seen whole
    // and on the screen, then holding more children at once, then the one
    // that moved out least to keep clear of the panels.
    function nearerShape(a, b) {
        if (!a || a.hidden) return b && !b.hidden ? b : null
        if (!b || b.hidden) return a
        const fitsA = !(a.overflow > 0.5), fitsB = !(b.overflow > 0.5)
        if (fitsA !== fitsB) return fitsA ? a : b
        if (!fitsA) return a.overflow <= b.overflow ? a : b
        if ((a.fewer || 0) !== (b.fewer || 0)) return (a.fewer || 0) < (b.fewer || 0) ? a : b
        return (Number(a.out) || 0) <= (Number(b.out) || 0) ? a : b
    }
    // A fan, arc, grid or ring lying on a 3D panel's plane round the
    // folder (`plane`, from folderPlane), on the screen: `others` are the
    // dock's other icons there, `area` the screen and `avoid` the other free
    // panels as drawn. Null when no such shape can be seen. One that has
    // children cut off at the screen's edge says so (`cutOff`).
    function planeShape(plane, others, toScreen, area, keep, avoid) {
        const onScreen = function(map) {
            return function(point) {
                const view = map(point.x, point.y, point.height || 0)
                if (!view) return null
                const at = toScreen(view.x, view.y)
                return { x: at.x, y: at.y, scale: view.scale }
            }
        }
        const viewed = onScreen(plane.toView)
        // Drawn as the panel's middle is seen, about where the shape opens.
        const alignedFrom = function(from) {
            const aligned = plane.alignedAt(from.x, from.y)
            return aligned ? onScreen(aligned) : viewed
        }
        // The folder's own icon there: no child is drawn larger.
        const folderSeen = alignedFrom(plane.origin)(plane.origin)
        // The shape opens from the rim; it moves out only as far as keeps its
        // children clear of the panel as drawn and of the other panels.
        const build = function(from, way, project, extra) {
            const options = {
                folder: from, outward: way, fromEdge: true,
                iconSize: iconSize, cellWidth: content.cellWidth, cellHeight: content.cellHeight,
                standFoot: content.standFoot, bodyWidth: content.bodyWidth, nameHeight: content.nameHeight,
                bodyRise: iconSize / 2 + content.standLayout.above,
                gap: 6, count: content.entries.length, fanOpening: fanOpening,
                ringSize: ringSize,
                // The panel's own radius, where its shape has one.
                panelRadius: typeof dockCentre === "function" && dockCentre() ? plane.radius : 0,
                obstacles: others, planeObstacles: plane.icons || [], obstacleSize: dockIconSize,
                keepOut: keep, keepOutMargin: keepOutMargin, avoid: avoid, screen: area, screenMargin: margin,
                outlineMargin: outlineStyle.lineWidth / 2 + outlineStyle.blur, outlineWidth: outlineStyle.lineWidth,
                standsOnPath: ["fan", "arc", "ring"].includes(folderLayout),
                largestScale: folderSeen ? folderSeen.scale : 0,
                project: project }
            for (const key in extra || {}) options[key] = extra[key]
            return LayoutEngine.folderShape(folderLayout, options)
        }
        const atFolder = alignedFrom(plane.origin)
        // A ring opens beside the dock on the side of the screen with more
        // room - to the right of a dock on the left half, to the left of one
        // on the right half - from the rim there; with other panels about,
        // on whichever side keeps it nearer and fuller.
        const middle = ringLike ? viewed({ x: 0, y: 0 }) : null
        if (middle) {
            const sideStart = function(sideways) {
                let best = null
                for (let degrees = 0; degrees < 360; degrees += 5) {
                    const turn = degrees * Math.PI / 180
                    const rim = plane.rimAt(turn)
                    const point = { x: rim * Math.cos(turn), y: rim * Math.sin(turn) }
                    const at = viewed(point)
                    if (at && (!best || sideways * at.x > sideways * best.at.x))
                        best = { at: at, point: point, turn: turn }
                }
                return best
            }
            const right = sideStart(1), left = sideStart(-1)
            const preferred = right && left
                ? (roomBeside(right.at.x, right.at.y, 1, area, avoid)
                   >= roomBeside(left.at.x, left.at.y, -1, area, avoid) ? 1 : -1)
                : middle.x <= area.x + area.width / 2 ? 1 : -1
            const beside = function(sideways) {
                const start = sideStart(sideways)
                return start ? build(start.point, { x: Math.cos(start.turn), y: Math.sin(start.turn) },
                                     alignedFrom(start.point)) : null
            }
            let chosen = beside(preferred)
            // Opening at once beside the rim, it needs no other side.
            const settled = chosen && !chosen.hidden && !(chosen.overflow > 0.5) && !(chosen.fewer > 0)
                && !(Number(chosen.out) > 2 * Math.max(content.cellWidth, content.cellHeight))
            if (avoid.length && !settled)
                chosen = nearerShape(chosen, beside(-preferred))
            return chosen && !chosen.hidden ? chosen : null
        }
        const origin = plane.origin, facing = plane.outward
        // A fan hugs the panel: its children follow the rim round the folder.
        if (folderLayout === "fan") {
            const shape = build(origin, facing, atFolder,
                                { hug: { rimAt: plane.rimAt, turn: Math.atan2(origin.y, origin.x) } })
            return shape && !shape.hidden ? shape : null
        }
        const shape = build(origin, facing, atFolder)
        return shape && !shape.hidden ? shape : null
    }
    // Where the notice of a long folder stands, on the screen: beside its
    // contents at rest, on the side they open to, clear of the panels
    // (`clear`, of a rectangle) where that can be. Null when there is no room
    // beside them.
    function noticePlace(centre, area, clear) {
        const still = snapshot && snapshot.truncated === true ? content.drawnBounds(true) : null
        if (!still) return null
        const size = content.noticeSize, gap = 4
        const box = { x: still.x + root.x, y: still.y + root.y, width: still.width, height: still.height }
        const middle = { x: box.x + box.width / 2, y: box.y + box.height / 2 }
        const at = function(x, y) {
            return { x: Math.max(area.x, Math.min(x, area.x + area.width - size.width)), y: y,
                     width: size.width, height: size.height }
        }
        const above = at(middle.x - size.width / 2, box.y - gap - size.height)
        const below = at(middle.x - size.width / 2, box.y + box.height + gap)
        const right = { x: box.x + box.width + gap, y: middle.y - size.height / 2, width: size.width, height: size.height }
        const left = { x: box.x - gap - size.width, y: middle.y - size.height / 2, width: size.width, height: size.height }
        const upwards = middle.y <= centre.y
        const sideways = Math.abs(middle.x - centre.x) > Math.abs(middle.y - centre.y)
        const outward = middle.x >= centre.x ? right : left, inward = middle.x >= centre.x ? left : right
        const places = (sideways ? [upwards ? above : below, upwards ? below : above, outward, inward]
                                 : [upwards ? above : below, outward, inward, upwards ? below : above])
            .filter(function(place) {
                return place.x >= area.x && place.x + place.width <= area.x + area.width
                    && place.y >= area.y && place.y + place.height <= area.y + area.height
            })
        return places.find(clear) || places[0] || null
    }
    // Where the words of a folder with nothing to show stand, on the screen:
    // over its icon, or under it where there is no room above.
    function emptyNoticePlace(centre, area) {
        const width = Math.ceil(content.emptyNoticeSize.width), height = Math.ceil(content.emptyNoticeSize.height)
        const above = Math.floor(centre.y - iconSize - height)
        return { x: Math.floor(Math.max(area.x, Math.min(centre.x - width / 2, area.x + area.width - width))),
                 y: above >= area.y ? above : Math.ceil(centre.y + iconSize), width: width, height: height }
    }
    function openFolder() {
        if (!interactionAllowed || !folderItem) return false
        // A folder opened while the last one is shown or closing keeps the
        // window, but not how far the last one was scrolled.
        const appId = String((snapshot && snapshot.appId) || "")
        if (appId !== openedAppId) content.toStart()
        openedAppId = appId
        // mapToGlobal does not notify when the rendered dock moves: measure
        // the dock, the folder and the screen now.
        const scene = folderItem.parent
        const toScreen = screenMapping(scene)
        const unit = toScreen(0, 0), across = toScreen(1, 0)
        const dockIconSeen = dockIconSize * Math.hypot(across.x - unit.x, across.y - unit.y)
        const centre = folderItem.mapToGlobal(folderItem.width / 2, folderItem.height / 2)
        const screen = folderItem.Screen
        const area = { x: screen.virtualX, y: screen.virtualY, width: screen.width, height: screen.height }
        let samples = []
        let shape = null
        // The panel as drawn, on the screen: its outline and its icons.
        const keepOutView = typeof keepOut === "function" ? keepOut() : null
        const onScreenRect = function(rect) {
            const a = toScreen(rect.x, rect.y), b = toScreen(rect.x + rect.width, rect.y + rect.height)
            return { x: Math.min(a.x, b.x), y: Math.min(a.y, b.y),
                     width: Math.abs(b.x - a.x), height: Math.abs(b.y - a.y) }
        }
        const keep = keepOutView ? {
            hull: (keepOutView.hull || []).map(function(point) { return toScreen(point.x, point.y) }),
            rects: (keepOutView.rects || []).map(onScreenRect)
        } : null
        const rectangles = [{ x: centre.x - iconSize, y: centre.y - iconSize,
                              width: 2 * iconSize, height: 2 * iconSize }]
        // The other free panels as drawn, which no child covers or touches.
        const avoid = ((snapshot && snapshot.freePanelAreas) || []).filter(function(other) {
            return other && Number(other.width) > 0 && Number(other.height) > 0
        }).map(function(other) {
            return { x: Number(other.x) - keepOutMargin, y: Number(other.y) - keepOutMargin,
                     width: Number(other.width) + 2 * keepOutMargin, height: Number(other.height) + 2 * keepOutMargin }
        })
        const overOther = function(rect) {
            return avoid.some(function(other) {
                return rect.x < other.x + other.width && rect.x + rect.width > other.x
                    && rect.y < other.y + other.height && rect.y + rect.height > other.y
            })
        }
        let opens = folderLayout
        if (opens === "track") {
            // A child's body, its icon with its stand, keeps clear of the dock.
            // On a 3D panel the body stands on its point of the curve by its
            // stand's base and is as wide as its icon or stand; elsewhere the
            // icon's middle is on the point and the whole cell counts. The
            // name hangs free - above the icon on the far side of a tilted
            // ring, below the stand elsewhere - and keeps clear as well.
            const hugging = keep !== null
            const bodyHeight = iconSize + Number(content.standLayout.above || 0) + Number(content.standLayout.below || 0)
            const ownWidth = Math.max(iconSize, Number(content.standLayout.width) || 0)
            const bodyWidth = hugging ? ownWidth : content.cellWidth
            const anchorUp = hugging ? Number(content.standFoot) || iconSize / 2 : iconSize / 2
            const nameHeight = Number(content.nameHeight) || 0
            trackStandsOnPath = hugging
            if (typeof trackSamples !== "function") return false
            // The dock's own pitch, not the one a shape or another folder
            // opened with before.
            trackPitch = 0
            screenShape = null
            screenOutline = null
            const others = typeof obstacles === "function" ? obstacles().map(function(point) {
                return toScreen(point.x, point.y)
            }) : []
            const middle = typeof dockCentre === "function" ? dockCentre() : null
            const centreOnScreen = middle ? toScreen(middle.x, middle.y) : null
            screenDockMiddle = hugging && centreOnScreen ? centreOnScreen : null
            // The dock's drawn half height on the screen, from its outline.
            const outlineBox = hugging && keep.hull.length >= 3 ? LayoutEngine.unitedBounds(keep.hull.map(function(point) {
                return { x: point.x, y: point.y, width: 0, height: 0 }
            })) : null
            const dockHalf = outlineBox ? outlineBox.height / 2 : 0
            screenDockHalf = dockHalf
            // Where a child stands on its point of the curve. On a 3D panel a
            // child behind the dock's middle stands by its stand's base, its
            // body rising behind the ring; one before the middle carries its
            // icon on the point with its stand below, as anything standing
            // before the ring does; between, the standing point glides from
            // the one to the other with the child's height on the screen
            // across the dock, so a child scrolled round the ring never
            // jumps. Elsewhere the icon's middle is on the point.
            const iconUp = iconSize / 2 + Number(content.standLayout.above || 0)
            const standShare = function(place) {
                if (!hugging) return 0
                if (!centreOnScreen || !(dockHalf > 0)) return 1
                return Math.max(0, Math.min(1, (centreOnScreen.y - place.y) / dockHalf * 0.5 + 0.5))
            }
            const anchorOf = function(place) { return iconUp + (anchorUp - iconUp) * standShare(place) }
            // The child's body at a place on the curve, on the screen, and its
            // name: above the icon behind a 3D panel's middle, below the stand
            // elsewhere. A flat or baked panel's curve keeps only the body
            // clear of the dock; the window holds the name as well
            // (`withName`), so no name is cut off at its edge.
            function boxes(place, withName) {
                const scale = Math.max(0.35, Number(place.scale) || 1)
                const body = { x: place.x - bodyWidth * scale / 2, y: place.y - anchorOf(place) * scale,
                               width: bodyWidth * scale, height: bodyHeight * scale }
                if (!(nameHeight > 0) || (!hugging && withName !== true)) return [body]
                const above = screenDockMiddle !== null && place.y < screenDockMiddle.y
                return [body, { x: place.x - content.cellWidth / 2, width: content.cellWidth, height: nameHeight,
                                y: above ? body.y - nameHeight - 4 : body.y + body.height + 4 }]
            }
            // Whether a child at `place` stays on the screen and keeps clear
            // of the dock. On a 3D panel, behind the dock's middle the child
            // stands behind the dock as drawn, so its body and its name keep
            // off the panel's outline and off every icon with its stand; in
            // front of the middle it stands before the dock, nearer the
            // viewer, so its body may rise before the band as anything in
            // front does, but neither its body nor its name covers any icon
            // or stand. On a flat or baked panel the whole cell keeps off the
            // dock's other icons.
            const footprints = keep ? { rects: keep.rects } : null
            function onScreen(place, withName) {
                return boxes(place, withName === true).every(function(box) {
                    return box.x >= area.x && box.x + box.width <= area.x + area.width
                        && box.y >= area.y && box.y + box.height <= area.y + area.height
                })
            }
            function clear(place) { return onScreen(place) && clearOfDock(place) }
            function clearOfDock(place) {
                const parts = boxes(place)
                if (parts.some(overOther)) return false
                if (!hugging) {
                    const reach = dockIconSeen / 2 + 4
                    // One larger than the dock's icons keeps off the clicked
                    // folder's own as well.
                    if (iconSize > dockIconSize && Math.abs(place.x - centre.x) < ownWidth / 2 + reach
                            && parts[0].y < centre.y + reach && parts[0].y + parts[0].height > centre.y - reach)
                        return false
                    return parts.every(function(box) {
                        return others.every(function(icon) {
                            return box.x >= icon.x + reach || box.x + box.width <= icon.x - reach
                                || box.y >= icon.y + reach || box.y + box.height <= icon.y - reach
                        })
                    })
                }
                const before = screenDockMiddle !== null && place.y > screenDockMiddle.y
                return parts.every(function(box) {
                    return !LayoutEngine.rectTouchesKeepOut(box, before ? footprints : keep, keepOutMargin)
                })
            }
            // On a 3D panel the curve keeps as close to the dock as its
            // children allow, as drawn: each point of the dock's curve steps
            // out on the panel's plane until the child standing there clears
            // the panel and its icons on the screen. So the children hug a
            // tilted ring's drawn oval - just past the rim at the sides, above
            // the far icons' tiles, and before the near band with their icons
            // below the near icons' tiles. Every point within
            // half a pitch steps out with the farthest of its neighbours, so a
            // child's whole width stands clear, and between neighbouring
            // points the step changes by no more than their own distance
            // apart: the curve bends, it never kinks. A flat or baked panel
            // keeps one step for the whole curve, within 64 px: a near miss
            // beats a curve whose ends flare away from the dock.
            // The curve reaches as far round the dock as the children need:
            // a quarter of the way at first on a 3D panel, a third on a flat
            // or baked one, then further, up to three quarters; the rest
            // scroll in with the wheel. A curve every child keeps clear of the
            // icons on is preferred. When none does, the nearest and shortest
            // that keeps every child on the screen is used, failing that the
            // part of a curve that does, and failing that a fan.
            // A reach chosen in the Studio is the curve's own span; all the
            // way round stops short of closing, so the two ends keep apart.
            const stride = hugging ? Math.max(4, iconSize / 4) : 8
            // Past a flat dock children larger than its icons begin as much
            // further out as they reach further back.
            const larger = hugging ? 0 : Math.max(0, (iconSize - dockIconSize) / 2)
            const mostSteps = hugging ? Math.ceil(6 * iconSize / stride) : 8
            const chosenSpan = ({ quarter: Math.PI / 2, third: 2 * Math.PI / 3, half: Math.PI,
                                  "three-quarters": 3 * Math.PI / 2, full: 1.9 * Math.PI })[trackReach]
            const firstSpan = chosenSpan || (hugging ? Math.PI / 2 : 2 * Math.PI / 3)
            const lastSpan = chosenSpan || 3 * Math.PI / 2
            const project = function(sample) {
                const point = toScreen(sample.x, sample.y)
                return { x: point.x, y: point.y, scale: sample.scale }
            }
            // Side by side the children stand a name's width apart. Where the
            // curve runs up or down the screen a name may still reach the
            // next child's icon: there they part further, up to a child's
            // whole diagonal, which is enough whichever way it runs.
            const drawnChild = { bodyWidth: content.bodyWidth, bodyHeight: bodyHeight, rise: iconUp,
                                 nameWidth: content.cellWidth, nameHeight: nameHeight }
            const farthestPitch = Math.max(content.pitch, LayoutEngine.folderCurvePitch(
                iconSize, content.cellWidth, content.cellHeight, 6))
            const layAlong = function(curve, least) {
                for (let pitch = least; ; pitch = Math.min(farthestPitch, pitch + 8)) {
                    const laid = LayoutEngine.folderTrackLayout(curve, content.entries.length, pitch, 0)
                    if (pitch >= farthestPitch || LayoutEngine.allChildrenApart(laid.entries.filter(function(placed) {
                        return placed.onTrack
                    }).map(function(placed) {
                        const scale = Math.max(0.35, Number(placed.scale) || 1)
                        return { x: placed.x, y: placed.y - (anchorOf(placed) - iconUp) * scale, scale: scale,
                                 nameAbove: screenDockMiddle !== null && placed.y < screenDockMiddle.y }
                    }), drawnChild)) return { layout: laid, pitch: pitch }
                }
            }
            // The children along a curve: with a reach chosen they spread
            // from one end of it to the other; more than fit keep their
            // spacing and the rest scroll in.
            const settle = function(curve) {
                let least = content.pitch
                if (chosenSpan && content.entries.length > 1) {
                    let length = 0
                    for (let index = 1; index < curve.length; ++index)
                        length += LayoutEngine.trackRun(curve[index - 1], curve[index], false)
                    least = Math.max(content.pitch, length / (content.entries.length - 1))
                }
                const along = layAlong(curve, least), laid = along.layout, pitch = along.pitch
                const half = LayoutEngine.folderTrackLayout(curve, content.entries.length, pitch, 0.5)
                const places = laid.entries.concat(half.entries).filter(function(placed) {
                    return placed.visibility > 0
                })
                return { samples: curve, layout: laid, pitch: pitch, places: places }
            }
            // The dock's curve with each point stepped out until its child
            // clears, the steps evened out along the curve as drawn.
            const hugCurve = function(span) {
                const rows = [trackSamples(0, span).map(project)]
                if (rows[0].length < 2) return null
                // The curve at each step out; a step that loses a point
                // behind the camera ends the stepping.
                const row = function(step) {
                    while (rows.length <= step) {
                        const next = trackSamples(rows.length * stride, span).map(project)
                        if (next.length !== rows[0].length) return null
                        rows.push(next)
                    }
                    return rows[step]
                }
                const distance = function(index, step) {
                    const point = rows[step][index], start = rows[0][index]
                    return Math.hypot(point.x - start.x, point.y - start.y)
                }
                const needed = rows[0].map(function(start, index) {
                    for (let step = 0; step <= mostSteps; ++step) {
                        const points = row(step)
                        if (!points) break
                        // Further out no child comes back onto the screen.
                        if (clearOfDock(points[index])) return step
                    }
                    return Math.min(mostSteps, rows.length - 1)
                })
                const along = [0]
                for (let index = 1; index < rows[0].length; ++index)
                    along.push(along[index - 1] + Math.hypot(rows[0][index].x - rows[0][index - 1].x,
                                                             rows[0][index].y - rows[0][index - 1].y))
                const halfPitch = content.pitch / 2
                const wanted = needed.map(function(step, index) {
                    let most = step
                    for (let other = index - 1; other >= 0 && along[index] - along[other] <= halfPitch; --other)
                        most = Math.max(most, needed[other])
                    for (let other = index + 1; other < needed.length && along[other] - along[index] <= halfPitch; ++other)
                        most = Math.max(most, needed[other])
                    return distance(index, Math.min(most, rows.length - 1))
                })
                for (let index = 1; index < wanted.length; ++index)
                    wanted[index] = Math.max(wanted[index], wanted[index - 1] - (along[index] - along[index - 1]))
                for (let index = wanted.length - 2; index >= 0; --index)
                    wanted[index] = Math.max(wanted[index], wanted[index + 1] - (along[index + 1] - along[index]))
                // Each point where it is that far out, between two of the rows.
                return wanted.map(function(want, index) {
                    let below = 0
                    while (below + 1 <= mostSteps && row(below + 1) && distance(index, below + 1) < want) ++below
                    const above = below + 1 <= mostSteps && row(below + 1) ? below + 1 : below
                    const a = rows[below][index], b = rows[above][index]
                    const from = distance(index, below), to = distance(index, above)
                    const part = to > from ? Math.min(1, Math.max(0, (want - from) / (to - from))) : 0
                    return { x: a.x + (b.x - a.x) * part, y: a.y + (b.y - a.y) * part,
                             scale: a.scale + (b.scale - a.scale) * part }
                })
            }
            // The part of a curve nearest to the folder on which three or
            // more children stand clear on the screen, names and all, with
            // those children.
            const partOf = function(curve) {
                const whole = function(place) { return clear(place) && onScreen(place, true) }
                const middle = Math.floor(curve.length / 2), free = curve.map(whole)
                let best = null
                for (let start = 0; start < curve.length; ++start) {
                    if (!free[start]) continue
                    let from = start, to = start
                    while (free[to + 1]) ++to
                    start = to
                    const away = Math.max(0, from - middle, middle - to) / curve.length
                    if (best && away >= best.away) continue
                    // One that scrolls in or out passes the ends as it fades.
                    for (; to - from >= 8; from += 4, to -= 4) {
                        const part = settle(curve.slice(from, to + 1))
                        if (part.layout.capacity < Math.min(3, content.entries.length)) break
                        if (!part.places.every(whole)) continue
                        best = Object.assign(part, { away: away })
                        break
                    }
                }
                return best
            }
            // The curves tried, by how far out they run.
            const curves = []
            let chosen = null, cleared = null, nearest = null
            spans: for (let span = firstSpan; span <= lastSpan + 1e-9; span += Math.PI / 6) {
                for (let step = 0; step <= mostSteps; ++step) {
                    const curve = hugging ? hugCurve(span) : trackSamples(larger + step * stride, span).map(project)
                    if (!curve || curve.length < 2) return false
                    if (!curves[step]) curves[step] = []
                    curves[step].push(curve)
                    chosen = settle(curve)
                    // (Nor is a name cut off at the screen's edge.)
                    const whole = chosen.places.every(function(place) { return onScreen(place, true) })
                    if (!nearest && whole) nearest = chosen
                    if (whole && chosen.places.every(clear)) {
                        cleared = chosen
                        if (!chosen.layout.windowed) break spans
                        break
                    }
                    // A 3D panel's curve is already as near as it can be.
                    if (hugging) break
                }
            }
            chosen = cleared || nearest
            // Where the screen ends before the curve does, the part of a curve
            // that shows the most children, of those the nearest and within
            // 32 px if one is; others scroll in.
            const shownOn = function(part) { return Math.min(part.layout.capacity, content.entries.length) }
            for (let step = 0; !(cleared || nearest) && step < curves.length && !(chosen && step > 4); ++step) {
                for (const curve of curves[step]) {
                    const part = partOf(curve)
                    if (part && (!chosen || shownOn(part) > shownOn(chosen))) chosen = part
                }
            }
            if (!chosen) {
                // No such curve has room on the screen.
                opens = "fan"
            } else {
                samples = chosen.samples
                trackPitch = chosen.pitch || 0
                for (const placed of chosen.layout.entries.concat(chosen.layout.ends || []))
                    for (const box of boxes(placed, true)) rectangles.push(box)
            }
        }
        if (opens !== "track") {
            // What Along the dock opened with before is not this shape's.
            trackPitch = 0
            trackStandsOnPath = false
            screenDockMiddle = null
            screenDockHalf = 0
            const others = typeof obstacles === "function" ? obstacles().map(function(point) {
                return toScreen(point.x, point.y)
            }) : []
            // On a 3D panel the shape lies on the panel's own plane round the
            // folder, tilted as the panel is; one whose children the screen
            // cuts off there is built flat on the screen instead, where that
            // holds more of them.
            // A fan opens as on a flat panel, from the platform's edge beside
            // the folder, as if the folder opened a panel of that shape that
            // is not drawn; a ring and a grid lie on the 3D panel's plane.
            const flatShape = opens === "fan"
            const plane = !flatShape && typeof folderPlane === "function" ? folderPlane() : null
            const lying = plane ? planeShape(plane, others, toScreen, area, keep, avoid) : null
            if (lying && !lying.cutOff) {
                shape = lying
                samples = shape.samples
            } else {
                // The dock's radius where the folder stands on it.
                const middle = typeof dockCentre === "function" ? dockCentre() : null
                const dock = middle ? scene.mapToGlobal(middle.x, middle.y) : null
                const panelRadius = dock ? Math.hypot(centre.x - dock.x, centre.y - dock.y) : 0
                // On a 3D panel the shape opens from the platform's edge beside
                // the folder, the way out of the platform there; elsewhere from
                // the folder icon, the way it faces out of the dock.
                let origin = { x: centre.x, y: centre.y }
                let facing = outwardNormal || ({ x: 0, y: -1 })
                let fromEdge = false
                const ray = typeof outwardRay === "function" ? outwardRay() : null
                if (ray && ray.start && ray.direction) {
                    const from = scene.mapToGlobal(ray.start.x, ray.start.y)
                    const to = scene.mapToGlobal(ray.start.x + ray.direction.x, ray.start.y + ray.direction.y)
                    const length = Math.hypot(to.x - from.x, to.y - from.y)
                    if (length > 1e-6) {
                        origin = { x: from.x, y: from.y }
                        facing = { x: (to.x - from.x) / length, y: (to.y - from.y) / length }
                        fromEdge = true
                    }
                }
                // A ring opens beside the dock on the side with more of the
                // screen: to the right of a dock on the left half, to the left of
                // one on the right half, from the dock's rim there; with other
                // panels about, on whichever side keeps it nearer and fuller.
                // Where it would leave the screen above or below, it is lowered
                // or raised to fit.
                const besideDock = ringLike && dock && panelRadius > 0
                const preferred = !dock ? 1
                    : roomBeside(dock.x + panelRadius, dock.y, 1, area, avoid)
                      >= roomBeside(dock.x - panelRadius, dock.y, -1, area, avoid) ? 1 : -1
                if (besideDock) {
                    origin = { x: dock.x + preferred * panelRadius, y: dock.y }
                    facing = { x: preferred, y: 0 }
                    fromEdge = true
                }
                // Opened from the dock's side it may meet the folder itself, too.
                const icons = others.concat([{ x: centre.x, y: centre.y }])
                const build = function(from, way) {
                    return LayoutEngine.folderShape(opens, {
                        folder: from, outward: way || facing, fromEdge: fromEdge,
                        iconSize: iconSize, cellWidth: content.cellWidth, cellHeight: content.cellHeight,
                        standFoot: content.standFoot, bodyWidth: content.bodyWidth, nameHeight: content.nameHeight,
                        bodyRise: iconSize / 2 + content.standLayout.above,
                        gap: 6, count: content.entries.length, fanOpening: fanOpening,
                        ringSize: ringSize, panelRadius: panelRadius,
                        obstacles: icons, obstacleSize: dockIconSeen, avoid: avoid, screen: area, screenMargin: margin,
                        // A 3D panel's platform as drawn, and its icons with
                        // their stands, are kept clear of here too.
                        keepOut: keep, keepOutMargin: keepOutMargin,
                        outlineMargin: outlineStyle.lineWidth / 2 + outlineStyle.blur,
                        standsOnPath: ["fan", "arc", "ring"].includes(opens) })
                }
                const besideAt = function(sideways) {
                    const from = { x: dock.x + sideways * panelRadius, y: dock.y }
                    const way = { x: sideways, y: 0 }
                    const built = build(from, way)
                    const below = built.bounds.y + built.bounds.height + margin - (area.y + area.height)
                    const above = area.y + margin - built.bounds.y
                    return below > 0 || above > 0
                        ? build({ x: from.x, y: from.y + (below > 0 ? -below : above) }, way) : built
                }
                shape = besideDock ? besideAt(preferred) : build(origin)
                if (besideDock && avoid.length && (shape.fewer > 0 || shape.overflow > 0.5
                        || Number(shape.out) > 2 * Math.max(content.cellWidth, content.cellHeight)))
                    shape = nearerShape(shape, besideAt(-preferred)) || shape
                if (lying) shape = nearerShape(shape, lying)
                samples = shape === lying ? shape.samples
                    : shape.samples.map(function(point) { return { x: point.x, y: point.y, scale: 1 } })
            }
            rectangles.push(shape.bounds)
        }
        openedLayout = opens
        screenSamples = samples
        screenShape = shape
        screenOutline = shape ? shape.outline : null
        screenOrigin = Qt.point(centre.x, centre.y)
        // Everything the opening draws over its motion, as the contents lay
        // it out where it belongs on the screen: each child's icon with its
        // stand and its name, swinging past its place and grown as the
        // motion swings, and the outline growing with them. The window
        // holds all of it, so nothing is cut off at its edge.
        const drawn = content.drawnBounds()
        if (drawn)
            rectangles.push({ x: drawn.x + root.x, y: drawn.y + root.y, width: drawn.width, height: drawn.height })
        const notice = noticePlace(centre, area, function(place) {
            return !overOther(place) && !LayoutEngine.rectTouchesKeepOut(place, keep, keepOutMargin)
        })
        content.noticeCorner = notice ? { x: notice.x - centre.x, y: notice.y - centre.y } : null
        if (notice) rectangles.push(notice)
        const empty = content.entries.length === 0 ? emptyNoticePlace(centre, area) : null
        content.emptyNoticeCorner = empty ? { x: empty.x - centre.x, y: empty.y - centre.y } : null
        if (empty) rectangles.push(empty)
        const bounds = LayoutEngine.unitedBounds(rectangles)
        // The window stays on the screen, where Plasma puts it as asked: one
        // that reached past an edge would be moved, or flipped to the
        // folder's other side, away from where its contents stand.
        const left = Math.max(area.x, Math.floor(bounds.x - margin))
        const top = Math.max(area.y, Math.floor(bounds.y - margin))
        const right = Math.min(area.x + area.width, Math.ceil(bounds.x + bounds.width + margin))
        const bottom = Math.min(area.y + area.height, Math.ceil(bounds.y + bounds.height + margin))
        // Plasma places a window that is already shown again only when its size
        // or its attachment changes: one still shown for the folder clicked
        // before is attached anew, so that it opens on this one.
        if (visible) visualParent = null
        windowSize = Qt.size(Math.max(1, Math.floor(right - left)), Math.max(1, Math.floor(bottom - top)))
        // Against the top of an attachment centred under the window's bottom
        // edge: the window's top-left lands on (left, top). The attachment is
        // twice as wide as the window: Plasma moves a popup whose narrow
        // attachment leaves the middle of the screen inside it to that
        // middle (PlasmaQuick::Dialog::popupPosition).
        const corner = folderItem.mapToGlobal(0, 0)
        if (!placementItem) placementItem = placementComponent.createObject(folderItem)
        placementItem.x = left - windowSize.width / 2 - corner.x
        placementItem.y = top + windowSize.height - corner.y
        placementItem.width = 2 * windowSize.width
        placementItem.height = 1
        visualParent = placementItem
        // Opened again while it was closing: it opens again from where it is.
        if (requested && content.closing) content.reopen()
        requested = true
        requestActivate()
        content.forceActiveFocus()
        return true
    }
    // Plays the closing motion, then hides the window.
    function closeFolder() {
        if (!requested) return
        if (visible && content.opened) content.close()
        else requested = false
    }
    onVisibleChanged: if (!visible) {
        requested = false
        visualParent = null
    }
    onInteractionAllowedChanged: if (!interactionAllowed) requested = false
    mainItem: FolderTrack {
        id: content
        width: root.windowSize.width
        height: root.windowSize.height
        shape: root.openedLayout
        snapshot: root.snapshot
        folderTitle: root.folderTitle
        duration: root.folderSpeed
        easing: root.folderEasing
        reducedMotion: root.reducedMotion
        showNames: root.showNames
        iconStyleDefinition: root.iconStyleDefinition
        pedestalSettings: root.pedestalSettings
        appearance: root.appearance
        standPiece: folderStandPiece.decoration.length ? folderStandPiece : null
        iconSize: root.iconSize
        scrollSensitivity: root.scrollSensitivity
        opened: root.visible
        // The panel's decoration as the children's stands wear it, lit once
        // in this window for them all at their own Shape and size, its
        // lights following the panel's.
        StandPiece2D {
            id: folderStandPiece
            objectName: "folder-stand-piece"
            readonly property var standLayout: content.standLayout
            decoration: root.standsInPanelLook && root.decorationLevels ? root.panelDecoration : ""
            choices: root.decorationChoices
            halfWidth: root.decorationHalfWidth > 0 ? root.decorationHalfWidth : Math.max(6, root.iconSize / 1.7)
            kind: standLayout.kind === "none" ? "column" : standLayout.kind
            standUnit: standLayout.unit
            pictureScale: Screen.devicePixelRatio
            // (Only while it shows: closed, it keeps no light of the panel running.)
            levels: root.visible ? root.decorationLevels : null
        }
        // The path where the window really is: Plasma may keep the window
        // inside the screen, and the contents still stand where they belong.
        dockMiddleY: root.screenDockMiddle ? root.local(root.screenDockMiddle).y : NaN
        dockHalfHeight: root.screenDockHalf
        // The middle of a ring with two circles on a 3D panel's plane.
        ringMiddleY: root.screenShape !== null && root.screenShape.projected === true && root.screenShape.rings
            ? root.local(root.screenShape.centre).y : NaN
        samples: root.screenSamples.map(function(sample) {
            const point = root.local(sample)
            return { x: point.x, y: point.y, scale: sample.scale }
        })
        closedPath: root.screenShape !== null && root.screenShape.closed === true
        startAtFolder: root.screenShape !== null && root.screenShape.start === "start"
        pathCapacity: root.screenShape !== null ? Number(root.screenShape.capacity || 0) : 0
        pathPitch: root.screenShape !== null ? Number(root.screenShape.pitch || 0) : root.trackPitch
        measureAsDrawn: root.screenShape !== null && root.screenShape.projected === true
        standsOnPath: root.screenShape !== null ? root.screenShape.standsOnPath === true : root.trackStandsOnPath
        ringLimits: root.screenShape !== null && root.screenShape.ringCapacities ? root.screenShape.ringCapacities : []
        lobedPath: root.screenShape !== null && root.screenShape.lobes === true
        gridCells: root.screenShape !== null && root.screenShape.grid ? ({
            columns: root.screenShape.grid.columns, rows: root.screenShape.grid.rows,
            cells: root.screenShape.grid.cells.map(function(line) {
                return line.map(function(cell) {
                    if (!cell) return null
                    const point = root.local(cell)
                    return { x: point.x, y: point.y, scale: Number(cell.scale) || 1 }
                })
            }) }) : null
        outline: root.screenOutline ? ({ closed: root.screenOutline.closed === true,
            strokeFrom: Number(root.screenOutline.strokeFrom) || 0,
            points: root.screenOutline.points.map(root.local),
            loops: (root.screenOutline.loops || []).map(function(loop) { return loop.map(root.local) }),
            evenOdd: root.screenOutline.evenOdd === true,
            // A Möbius band, drawn as one solid ribbon between its sides.
            ribbon: root.screenOutline.ribbon ? {
                left: root.screenOutline.ribbon.left.map(root.local),
                right: root.screenOutline.ribbon.right.map(root.local),
                from: root.screenOutline.ribbon.from, twist: root.screenOutline.ribbon.twist } : undefined }) : null
        rings: root.screenShape !== null && root.screenShape.rings ? root.screenShape.rings.map(function(loop) {
            return loop.map(function(sample) {
                const point = root.local(sample)
                return { x: point.x, y: point.y, scale: Number(sample.scale) || 1 }
            })
        }) : []
        outlineFilled: root.openedLayout === "fan" && root.screenOutline !== null && root.screenOutline.closed === true
        outlineStyle: root.outlineStyle
        outlineOpacity: root.panelOpacity
        shapeInfo: {
            const shape = root.screenShape
            if (!shape) return null
            return { shape: shape.shape, direction: shape.direction, turn: shape.turn,
                     apex: shape.apex ? root.local(shape.apex) : null,
                     centre: shape.centre ? root.local(shape.centre) : null,
                     radius: shape.radius || 0, opening: shape.opening || 0, span: shape.span || 0,
                     pitch: shape.pitch,
                     ringSize: shape.ringSize || "", fewer: shape.fewer || 0 }
        }
        expansionOrigin: Qt.point(root.screenOrigin.x - root.x, root.screenOrigin.y - root.y)
        onChildSelected: childId => {
            root.childSelected(childId)
            root.closeFolder()
        }
        onDismissRequested: root.closeFolder()
        onCloseFinished: root.requested = false
        onActiveFocusChanged: if (!activeFocus && root.requested && root.visible) root.closeFolder()
    }
}
