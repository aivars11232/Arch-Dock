import QtQuick
import QtQuick.Window
import ArchDock.Rendering 1.0
import org.kde.plasma.core as PlasmaCore

// A folder's contents as a popup beside the clicked folder icon (fan, grid,
// stack, arc or ring), opening away from the dock: a native panel's folder
// opens away from its screen edge, a free panel's the way the folder faces
// out of the dock. The contents themselves are the shared FolderExpansion;
// this places the popup and closes it when focus leaves.
PlasmaCore.Dialog {
    id: root
    property var snapshot: ({ status: "unavailable", entries: [] })
    // The folder last opened here, by its icon.
    property string openedAppId: ""
    property string folderTitle: ""
    property string folderLayout: "fan"
    property int folderSpeed: 260
    property string folderEasing: "outBack"
    property bool reducedMotion: false
    property bool showNames: true
    // The children's icon size, as the folder icon's menu set it.
    property int childIconSize: 48
    property var iconStyleDefinition: ({})
    property real scrollSensitivity: 1
    property string panelEdge: "bottom"
    // An edge panel or an Arch Dock bar; a free panel passes "free".
    readonly property bool edgeHeld: ["top", "bottom", "left", "right"].indexOf(panelEdge) >= 0
    property var outwardNormal: ({ x: 0, y: -1 })
    // An edge panel's or a bar's Fan opens Fan opening wide, as a free panel's
    // Fan does; a free panel's popup keeps its half circle.
    property int fanOpening: 90
    // How far the dock's icons are drawn past their cells on each side (on
    // stands or in a hologram's light): the Fan's ends keep clear of them.
    property var dockReaches: ({})
    readonly property real dockReach: Math.max(0, Number((dockReaches || ({}))[expansionSide]) || 0)
    // An edge panel's or a bar's Folder item stands, drawn under the children
    // as a free panel's opening draws them, and the panel's look that stands
    // in the panel's look wear.
    property var pedestalSettings: ({})
    property string standAppearance: "glass"
    // The clicked folder's drawn icon square, in its panel's scene.
    property Item folderItem: null
    property bool requested: false
    property bool interactionAllowed: true
    // Measured when the folder opens: the side of the icon the contents open
    // on, how far the folder's outward direction leans along that side, and
    // the room there. A native panel opens away from its screen edge. A free
    // panel opens the way the folder faces out of the dock and turns to the
    // other side only when the screen leaves no room for it.
    property string expansionSide: "top"
    property real expansionLean: 0
    property real expansionRoom: 420
    property size expansionScreen: Qt.size(Screen.width, Screen.height)
    readonly property bool expansionVertical: expansionSide === "top" || expansionSide === "bottom"
    readonly property real folderGap: 4
    // Where the popup is attached, relative to the folder icon. Plasma puts
    // the popup against this rectangle's edge and centres it across the
    // rectangle, so the contents' anchor lands on the folder. It is set when
    // the folder opens, from the popup's size then: an edge panel's popup is
    // laid out first (openFolder()), so that is its final size. A live
    // binding would move the attachment while Plasma sizes and places the
    // popup.
    property rect placement: Qt.rect(0, 0, 1, 1)
    signal childSelected(string childId)
    objectName: "folderExpansionHost"
    type: PlasmaCore.Dialog.AppletPopup
    flags: Qt.Tool | Qt.FramelessWindowHint
    backgroundHints: PlasmaCore.Dialog.NoBackground
    color: "transparent"
    // A press elsewhere takes the keyboard from the folder, as Plasma's own
    // popups notice it (the contents' handler below); the folder then closes
    // through its closing motion rather than vanishing at once.
    hideOnWindowDeactivate: false
    onActiveChanged: if (!active && requested) closeFolder()
    // openFolder() refuses to request a popup without its attachment.
    visible: requested && interactionAllowed
    visualParent: placementItem
    location: expansionSide === "top" ? PlasmaCore.Types.BottomEdge
        : expansionSide === "bottom" ? PlasmaCore.Types.TopEdge
        : expansionSide === "left" ? PlasmaCore.Types.RightEdge : PlasmaCore.Types.LeftEdge
    property Item placementItem: null
    // A Dialog's default property is its main item, so the attachment's
    // component is a property.
    readonly property Component placementComponent: Component { Item {} }
    onFolderItemChanged: {
        if (placementItem) placementItem.destroy()
        placementItem = folderItem ? placementComponent.createObject(folderItem) : null
    }
    Component.onDestruction: if (placementItem) placementItem.destroy()

    function chooseSide() {
        // mapToGlobal does not notify when the rendered icon moves: measure
        // the icon and its screen now, before the popup is sized and placed.
        const screen = folderItem.Screen
        const corner = folderItem.mapToGlobal(0, 0)
        const left = corner.x - screen.virtualX
        const top = corner.y - screen.virtualY
        const room = { left: left, top: top,
            right: screen.width - left - folderItem.width,
            bottom: screen.height - top - folderItem.height }
        let side = { bottom: "top", top: "bottom", left: "right", right: "left" }[panelEdge]
        let lean = 0
        if (!side) {
            const normal = outwardNormal || ({ x: 0, y: -1 })
            const x = Number(normal.x) || 0, y = Number(normal.y) || 0
            side = Math.abs(y) >= Math.abs(x) ? (y > 0 ? "bottom" : "top") : (x > 0 ? "right" : "left")
            lean = side === "top" || side === "bottom" ? x : y
            const opposite = { top: "bottom", bottom: "top", left: "right", right: "left" }[side]
            if (room[side] < 180 && room[opposite] > room[side]) side = opposite
        }
        expansionScreen = Qt.size(screen.width, screen.height)
        expansionRoom = room[side]
        expansionLean = Math.max(-1, Math.min(1, lean))
        expansionSide = side
    }
    // The room the popup keeps beside its contents, at rest where they were
    // without it, for the opening's motion to swing into: as much as the swing
    // takes, and as the screen has left there. Another panel may stand at the
    // screen's far edges. The contents swing less where that is not enough
    // (FolderExpansion.swingShare).
    function roomForTheSwing() {
        content.swingRoom = { left: 0, right: 0, top: 0, bottom: 0 }
        if (!edgeHeld || !(content.swing > 0)) return
        const screen = folderItem.Screen, corner = folderItem.mapToGlobal(0, 0), pad = content.padding, spare = 100
        const middle = expansionVertical ? corner.x - screen.virtualX + folderItem.width / 2
                                         : corner.y - screen.virtualY + folderItem.height / 2
        const long = expansionVertical ? content.implicitWidth : content.implicitHeight
        const deep = expansionVertical ? content.implicitHeight : content.implicitWidth
        const across = expansionVertical ? screen.width : screen.height
        const start = Math.max(0, Math.min(middle - content.anchorAcross, across - long))
        const share = function(reach, room) {
            return Math.ceil(Math.max(0, Math.min(content.swing * (reach - pad) - pad, room - spare)))
        }
        const before = share(middle - start, start), after = share(start + long - middle, across - start - long)
        const out = share(deep + folderGap + folderItem.width / 2, expansionRoom - folderGap - deep)
        content.swingRoom = expansionVertical
            ? { left: before, right: after, top: expansionSide === "top" ? out : 0, bottom: expansionSide === "top" ? 0 : out }
            : { left: expansionSide === "left" ? out : 0, right: expansionSide === "left" ? 0 : out, top: before, bottom: after }
    }
    function attach() {
        const icon = folderItem.width
        const across = expansionVertical ? content.width / 2 - content.anchorAcross
                                         : content.height / 2 - content.anchorAcross
        // Plasma moves an applet popup to the middle of the screen when that
        // middle falls inside it and its attachment is narrow
        // (PlasmaQuick::Dialog::popupPosition). An attachment longer than the
        // popup, centred where the popup belongs, keeps it on the folder.
        const span = Math.max(1, 2 * (expansionVertical ? content.width : content.height))
        placement = expansionVertical
            ? Qt.rect(icon / 2 + across - span / 2, -folderGap, span, icon + 2 * folderGap)
            : Qt.rect(-folderGap, icon / 2 + across - span / 2, icon + 2 * folderGap, span)
        placementItem.x = placement.x
        placementItem.y = placement.y
        placementItem.width = placement.width
        placementItem.height = placement.height
    }
    function openFolder() {
        if (!interactionAllowed || !folderItem || !placementItem) return false
        // A folder opened while the last one is shown or closing keeps the
        // window, but not how far the last one was scrolled.
        const appId = String((snapshot && snapshot.appId) || "")
        if (appId !== openedAppId) content.toStart()
        openedAppId = appId
        chooseSide()
        // A hidden popup draws no frame, so its contents are not laid out and
        // it still has the last folder's height: an edge panel's popup is
        // laid out first and measured at its own size.
        if (edgeHeld)
            content.layOut()
        roomForTheSwing()
        attach()
        // Plasma places a popup that is already shown again only when its
        // size or its attachment item changes, not when that item moves: a
        // popup still shown for the folder clicked before is placed on this one.
        if (visible) {
            visualParent = null
            visualParent = Qt.binding(function() { return root.placementItem })
        }
        // Opened again while it was closing: it opens again from where it is.
        if (requested && content.closing) content.reopen()
        requested = true
        requestActivate()
        content.forceActiveFocus()
        return true
    }
    // Plays the closing motion, then hides the popup.
    function closeFolder() {
        if (!requested) return
        if (visible && content.opened) content.close()
        else requested = false
    }
    onVisibleChanged: if (!visible) requested = false
    onInteractionAllowedChanged: if (!interactionAllowed) requested = false
    mainItem: FolderExpansion {
        id: content
        width: implicitWidth
        height: implicitHeight
        snapshot: root.snapshot
        folderTitle: root.folderTitle
        layout: root.folderLayout
        duration: root.folderSpeed
        easing: root.folderEasing
        reducedMotion: root.reducedMotion
        showNames: root.showNames
        childIconSize: root.childIconSize
        iconStyleDefinition: root.iconStyleDefinition
        scrollSensitivity: root.scrollSensitivity
        opened: root.visible
        swingHeld: true
        expansionSide: root.expansionSide
        expansionLean: root.expansionLean
        fanOpening: root.panelEdge === "free" ? 0 : root.fanOpening
        // The popup stands the gap and its padding past the folder; the Fan's
        // ends keep 4 pixels clear of the dock's icons beyond that, as a free
        // panel's Fan keeps clear of its dock's.
        fanClearance: root.panelEdge === "free" ? 0
            : Math.max(0, root.dockReach + 4 - root.folderGap - content.padding)
        // A free panel's popup (Grid on a flat panel, or a folder whose path
        // cannot be traced) stays as it was, without stands.
        pedestalSettings: root.panelEdge === "free" ? ({}) : root.pedestalSettings
        standAppearance: root.standAppearance
        expansionOrigin: {
            const anchor = root.folderItem
                ? root.folderItem.mapToGlobal(root.folderItem.width / 2,
                                              root.folderItem.height / 2)
                : Qt.point(root.x + content.width / 2, root.y + content.height)
            // Window coordinates avoid feeding the animated item's inverse
            // scale back into the origin while it unfolds.
            return Qt.point(anchor.x - root.x - content.x,
                            anchor.y - root.y - content.y)
        }
        // Size before native placement: Wayland can retain the anchor-side
        // position after a resize, even when a later move is requested.
        maximumWidth: root.expansionVertical
            ? Math.min(640, Math.max(160, root.expansionScreen.width - 40))
            : Math.min(640, Math.max(160, root.expansionRoom - root.folderGap - 20))
        maximumHeight: root.expansionVertical
            ? Math.min(420, Math.max(56, root.expansionRoom - root.folderGap - 20))
            : Math.min(420, Math.max(160, root.expansionScreen.height - 40))
        onChildSelected: childId => {
            root.childSelected(childId)
            root.closeFolder()
        }
        onDismissRequested: root.closeFolder()
        onCloseFinished: root.requested = false
        onActiveFocusChanged: if (!activeFocus && root.requested && root.visible) root.closeFolder()
    }
}
