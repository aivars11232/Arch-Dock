// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import ArchDock.Input 1.0

// What one Arch Dock bar's window shows: the bar's containment, filling the
// window but for the room it may reach past the bar and its ends and the gap
// it may cover at the screen's edge (below). The bar host reads how long the
// bar wants to be along its edge, and that room.
Item {
    id: root

    property Item containment
    property bool vertical: false
    property string edge: "bottom"
    // Edit mode: how far the window reaches past the bar's start and end,
    // set by the bar host. The bar's + stands there, outside the bar.
    property int editRoomBefore: 0
    property int editRoomAfter: 0
    // How far the window reaches past the bar's start and end for its glow,
    // set by the bar host. The pointer passes through there, but for a strip
    // at the screen's edge along a bar that hides (below).
    property int glowRoomBefore: 0
    property int glowRoomAfter: 0
    readonly property int roomBefore: Math.max(editRoomBefore, glowRoomBefore)
    readonly property int roomAfter: Math.max(editRoomAfter, glowRoomAfter)
    // How deep the bar is across its edge, set by the bar host. With stands,
    // holograms or grown icons its window reaches past the bar's inner side,
    // as far as the bar asks: the containment keeps the bar's depth at the
    // edge.
    property int barThickness: 0
    // Off the screen's edge, the window may also cover the gap between the
    // bar and the edge, or a part of it, set by the bar host: the containment
    // keeps its place off the edge. A bar that hides at times takes the
    // pointer there too, where KWin shows it; a glow shining into the gap
    // lets the pointer through.
    property int edgeGap: 0
    property bool edgeGapTakesPointer: true
    // How long the bar may be at most before the free room between what stands
    // on it gives way, set by the bar host (0: not known).
    property int mostLong: 0
    // And how long it can be there at all, beside the other bars on its edge.
    property int roomLong: 0
    // Whether the bar hides at times, set by the bar host.
    property bool hides: false
    readonly property int reachPast: barThickness > 0
        ? Math.max(0, (vertical ? width : height) - barThickness - edgeGap) : 0
    readonly property real heldLength: !containment ? 0 : vertical ? containment.implicitHeight : containment.implicitWidth
    readonly property int wantedLength: Math.ceil(heldLength)
    // The same with the length that what fills its free room would like: how
    // long a bar set to the length of what it holds is.
    readonly property int fittingLength: Math.ceil(heldLength
        + (containment && containment.fillsAsk !== undefined ? Number(containment.fillsAsk) : 0))
    // How deep it asks to be for what stands on it (0: as deep as it was set).
    readonly property int wantedThickness: containment && containment.wantedThickness !== undefined
        ? Math.max(0, Math.ceil(Number(containment.wantedThickness))) : 0
    readonly property real widerBy: containment && containment.widerBy !== undefined ? Number(containment.widerBy) : 1
    readonly property int wantedReach: containment && containment.wantedReach !== undefined
        ? Math.max(0, Math.ceil(Number(containment.wantedReach))) : 0
    readonly property int wantedEdgeReach: containment && containment.wantedEdgeReach !== undefined
        ? Math.max(0, Math.ceil(Number(containment.wantedEdgeReach))) : 0
    readonly property int wantedEndReach: containment && containment.wantedEndReach !== undefined
        ? Math.max(0, Math.ceil(Number(containment.wantedEndReach))) : 0
    // Whether the bar runs from its end back to its start.
    readonly property bool flipped: containment !== null && containment.flipped === true
    // A bar that opens where the pointer touches it takes the pointer at the
    // screen's edge too, off which it stands.
    readonly property bool wantsEdgePointer: containment !== null && containment.wantsEdgePointer === true
    // Whether the pointer is on the bar or anywhere its window takes it.
    // Whatever it points at in the bar, the item round it all feels it.
    readonly property bool pointerOnBar: barHover.hovered
    HoverHandler { id: barHover }
    // Whether a window the bar opened is open (a widget's popup, a menu), set
    // by the bar host.
    property bool popupOpen: false

    onContainmentChanged: {
        if (!containment)
            return
        containment.parent = root
        containment.visible = true
        containment.anchors.fill = root
        if (containment.mostLong !== undefined)
            containment.mostLong = Qt.binding(() => root.mostLong)
        if (containment.roomLong !== undefined)
            containment.roomLong = Qt.binding(() => root.roomLong)
        containment.anchors.leftMargin = Qt.binding(() => (root.vertical ? 0 : root.roomBefore)
            + (root.edge === "right" ? root.reachPast : 0) + (root.edge === "left" ? root.edgeGap : 0))
        containment.anchors.rightMargin = Qt.binding(() => (root.vertical ? 0 : root.roomAfter)
            + (root.edge === "left" ? root.reachPast : 0) + (root.edge === "right" ? root.edgeGap : 0))
        containment.anchors.topMargin = Qt.binding(() => (root.vertical ? root.roomBefore : 0)
            + (root.edge === "bottom" ? root.reachPast : 0) + (root.edge === "top" ? root.edgeGap : 0))
        containment.anchors.bottomMargin = Qt.binding(() => (root.vertical ? root.roomAfter : 0)
            + (root.edge === "top" ? root.reachPast : 0) + (root.edge === "bottom" ? root.edgeGap : 0))
    }

    // Past the bar the window takes the pointer only where the dock shows
    // something (given in the containment's coordinates); everywhere else
    // there it passes through to what lies under it. The bar's own part
    // reaches the window's outer side, the edge gap with it where that takes
    // the pointer, and past its ends the room edit mode's + stands in. A
    // bar that hides also takes it along the screen's edge past its ends, in
    // the rooms of its glow: KWin shows the bar where the pointer hits the
    // edge anywhere along its window, and the bar learns that it is shown,
    // and later that it may hide again, only from the pointer on it. The
    // outline is set even with nothing past the bar (then
    // the whole window): Plasma places the popups and tooltips of the bar's
    // widgets against its bounds, and without one it put them at the window's
    // corner, over a bar on the left edge.
    WindowInputShape {
        window: root.Window.window
        enabled: true
        rects: {
            const start = root.roomBefore - root.editRoomBefore
            const along = (root.vertical ? root.height : root.width) - start - (root.roomAfter - root.editRoomAfter)
            const gap = root.edgeGapTakesPointer ? 0 : root.edgeGap
            const across = (root.vertical ? root.width : root.height) - root.reachPast - gap
            const bar = root.edge === "top" ? Qt.rect(start, gap, along, across)
                : root.edge === "left" ? Qt.rect(gap, start, across, along)
                : root.edge === "right" ? Qt.rect(root.reachPast, start, across, along)
                : Qt.rect(start, root.reachPast, along, across)
            // KWin puts the pointer that hit the edge one pixel back from it,
            // so the strips are two deep.
            const deep = 2
            const end = (root.vertical ? root.height : root.width) - start - along
            const strips = (root.hides && root.edgeGapTakesPointer ? [[0, start], [start + along, end]] : [])
                .filter(([from, length]) => length > 0)
                .map(([from, length]) => root.edge === "top" ? Qt.rect(from, 0, length, deep)
                    : root.edge === "left" ? Qt.rect(0, from, deep, length)
                    : root.edge === "right" ? Qt.rect(root.width - deep, from, deep, length)
                    : Qt.rect(from, root.height - deep, length, deep))
            const place = root.containment ? Qt.point(root.containment.x, root.containment.y) : Qt.point(0, 0)
            const shown = root.containment ? root.containment.shownPastRects || [] : []
            return [bar].concat(shown.map(rect =>
                Qt.rect(place.x + rect.x, place.y + rect.y, rect.width, rect.height)), strips)
        }
    }
}
