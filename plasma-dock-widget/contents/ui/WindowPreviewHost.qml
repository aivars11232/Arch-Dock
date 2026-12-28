import QtQuick
import QtQuick.Window
import ArchDock.Rendering 1.0
import org.kde.plasma.core as PlasmaCore

// The popup listing an application's windows when its icon is hovered or
// opened from the keyboard: their live pictures where the system provides
// them, otherwise their titles. Choosing one raises that window. It opens on
// the side of the icon that faces out of the dock.
PlasmaCore.Dialog {
    id: root

    property var windowEntries: []
    property string applicationTitle: ""
    property string panelEdge: "bottom"
    property var outwardNormal: ({ x: 0, y: -1 })
    property bool requested: false
    property bool anchorHovered: false
    property bool keyboardOpened: false
    property bool interactionAllowed: true
    property bool thumbnailsEnabled: true
    property Component thumbnailComponent: null
    property string thumbnailUnavailableReason: "not-probed"
    signal windowSelected(string windowId)
    signal windowActionRequested(string windowId, string action)
    // The hovered icon's point on its outward side, in its panel's scene, or
    // on a free panel the icon's square: the list opens against it.
    property Item anchorItem: null
    // Plasma moves an applet popup to the middle of the screen when that
    // middle lies within half the popup's length, less a third of its
    // attachment's length, of the popup's own middle
    // (PlasmaQuick::Dialog::popupPosition). Along an edge panel or a bar the
    // list is attached to a line through its point that reaches a screen's
    // length past it on both sides along the edge, so it stays on its icon;
    // across the edge the line is the point itself, so the list stands where
    // it did. A free panel's list keeps to its icon.
    readonly property bool alongEdge: ["top", "bottom", "left", "right"].includes(panelEdge)
    readonly property bool alongWidth: location === PlasmaCore.Types.TopEdge
        || location === PlasmaCore.Types.BottomEdge
    property Item placementItem: null
    // A Dialog's default property is its main item, so the line's component
    // is a property.
    readonly property Component placementComponent: Component {
        EdgeAttachLine { alongWidth: root.alongWidth }
    }
    onAnchorItemChanged: {
        if (placementItem) placementItem.destroy()
        placementItem = anchorItem ? placementComponent.createObject(anchorItem) : null
    }
    Component.onDestruction: if (placementItem) placementItem.destroy()
    visualParent: alongEdge ? placementItem : anchorItem

    objectName: "windowPreviewHost"
    // Both types supply a Wayland role of Plasma's above the owning dock
    // (PopupMenu only assigns an X11 type and leaves a Tool below native
    // panels). Opened by the pointer it is a tooltip, as the list of Plasma's
    // own task manager is, which leaves the keyboard with the active window;
    // opened from the keyboard it takes the keys.
    type: keyboardOpened ? PlasmaCore.Dialog.AppletPopup : PlasmaCore.Dialog.Tooltip
    flags: Qt.Tool | Qt.FramelessWindowHint
    hideOnWindowDeactivate: true
    visible: requested && interactionAllowed && visualParent !== null
        && windowEntries !== null && windowEntries.length > 0
    location: {
        if (panelEdge === "top") return PlasmaCore.Types.TopEdge
        if (panelEdge === "bottom") return PlasmaCore.Types.BottomEdge
        if (panelEdge === "left") return PlasmaCore.Types.LeftEdge
        if (panelEdge === "right") return PlasmaCore.Types.RightEdge
        if (facesSideways)
            return outwardNormal.x > 0 !== turnedRound ? PlasmaCore.Types.LeftEdge : PlasmaCore.Types.RightEdge
        return outwardNormal.y > 0 !== turnedRound ? PlasmaCore.Types.TopEdge : PlasmaCore.Types.BottomEdge
    }
    // A free panel's list opens the way its icon faces, and on the icon's
    // other side where the screen ends too soon for it and has more room
    // there: Plasma turns a popup round at some of the screen's edges only,
    // and pushes it over the icon at the others. Measured as it opens, as
    // mapToGlobal does not tell when an icon moves.
    readonly property bool facesSideways: Math.abs(outwardNormal.x) > Math.abs(outwardNormal.y)
    property bool turnedRound: false
    function roomOnlyBehind() {
        const screen = anchorItem.Screen, corner = anchorItem.mapToGlobal(0, 0)
        const before = facesSideways ? corner.x - screen.virtualX : corner.y - screen.virtualY
        const after = facesSideways ? screen.width - before - anchorItem.width
                                    : screen.height - before - anchorItem.height
        const [ahead, behind] = (facesSideways ? outwardNormal.x : outwardNormal.y) > 0 ? [after, before] : [before, after]
        const needed = facesSideways ? preview.implicitWidth + margins.left + margins.right
                                     : preview.implicitHeight + margins.top + margins.bottom
        return ahead < needed && behind > ahead
    }

    function openPreview(keyboard) {
        if (!interactionAllowed || !visualParent || !windowEntries || windowEntries.length === 0)
            return false
        turnedRound = !alongEdge && anchorItem !== null && roomOnlyBehind()
        // Plasma places a shown popup again only when its size or the item it
        // is attached to changes, not when that item moves: a list still
        // open for another icon is attached anew. It keeps an attachment
        // throughout, as it would hide without one.
        if (visible && anchorItem) {
            visualParent = alongEdge ? anchorItem : placementItem
            visualParent = Qt.binding(() => root.alongEdge ? root.placementItem : root.anchorItem)
        }
        keyboardOpened = Boolean(keyboard)
        requested = true
        if (keyboardOpened) {
            requestActivate()
            preview.takeKeys()
        }
        return true
    }

    function closePreview() { requested = false }

    onVisibleChanged: {
        // Native deactivation may hide the dialog. Clear the request too so
        // the next model update cannot reopen a dismissed preview.
        if (!visible)
            requested = false
    }
    onInteractionAllowedChanged: if (!interactionAllowed) closePreview()
    onWindowEntriesChanged: if (!windowEntries || windowEntries.length === 0) closePreview()

    Component.onCompleted: {
        const candidate = Qt.createComponent(Qt.resolvedUrl("KdeWindowThumbnail.qml"),
                                             Component.PreferSynchronous, root)
        if (candidate.status === Component.Ready) {
            thumbnailComponent = candidate
            thumbnailUnavailableReason = ""
        } else {
            thumbnailUnavailableReason = candidate.errorString()
        }
    }

    mainItem: WindowPreviewPopup {
        id: preview
        width: implicitWidth
        height: implicitHeight
        applicationTitle: root.applicationTitle
        windows: root.windowEntries
        pictures: root.thumbnailsEnabled && root.thumbnailComponent !== null
        thumbnailDelegate: root.visible && pictures ? root.thumbnailComponent : null
        // Beside a side edge the windows stand one below another.
        sideBySide: root.alongWidth
        selectionShown: root.keyboardOpened
        screenSize: root.visualParent
            ? Qt.size(root.visualParent.Screen.width, root.visualParent.Screen.height)
            : Qt.size(Screen.width, Screen.height)
        onActivateRequested: windowId => {
            root.windowSelected(windowId)
            root.closePreview()
        }
        onActionRequested: (windowId, action) => root.windowActionRequested(windowId, action)
        onDismissRequested: root.closePreview()

        HoverHandler { id: popupHover }
        Timer {
            interval: 250
            running: root.visible && !root.anchorHovered && !popupHover.hovered && !root.keyboardOpened
            onTriggered: root.closePreview()
        }
    }
}
