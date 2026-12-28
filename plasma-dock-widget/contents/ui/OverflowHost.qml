import QtQuick
import QtQuick.Window
import org.kde.layershell 1.0 as LayerShell
import org.kde.kirigami as Kirigami
import ArchDock.Input 1.0

// An edge panel's dock drawn past its panel. Plasma cuts what a panel draws
// at the panel window's edge, so an edge panel whose stands, holograms,
// their light or its grown icons reach past it is drawn in this clear
// window instead: a strip
// along the same screen edge, as long as the screen and as deep as the dock
// reaches, kept above windows as the panel is. The panel itself stays where
// it is, at its edge, reserving its room; its widget is left as an empty
// placeholder and the dock is laid exactly over it here. The window takes
// the pointer only over the panel and over what the dock shows past it;
// everywhere else the pointer passes through to what lies under it.
Window {
    id: host

    // The screen edge the panel stands on, the placeholder the dock leaves
    // in the panel, and how far past the panel the dock reaches.
    property string edge: "bottom"
    property Item placeholder: null
    property real reach: 0
    // How far along the edge the panel's window stands from where Qt has it
    // (DockWindowPolicy.alongShift).
    property real alongShift: 0
    // Where the dock shows something past the panel, in the dock's own
    // coordinates (the placeholder's).
    property var shownRects: []
    // Whether the dock is drawn here, and whether it takes the pointer
    // (not while Plasma's own edit mode handles the panel).
    property bool wanted: false
    property bool takesPointer: true
    // Whether what the dock draws is kept within the panel's length along
    // the edge: icons grown past the panel reach past it only across it,
    // while stands and holograms are drawn wherever they stand.
    property bool clipsAlong: false

    readonly property var panelWindow: placeholder ? placeholder.Window.window : null
    readonly property bool hosting: wanted && panelWindow !== null && panelWindow.visible
    readonly property bool alongWidth: edge === "top" || edge === "bottom"
    // The panel's screen, by name ("" while it has none), and the one this
    // window was shown on.
    readonly property string screenName: placeholder ? String(placeholder.Screen.name || "") : ""
    property string shownOn: ""
    readonly property rect screenRect: screen
        ? Qt.rect(screen.virtualX, screen.virtualY, screen.width, screen.height) : Qt.rect(0, 0, 1920, 1080)
    // Where the panel's window stands on the screen.
    readonly property point panelPlace: panelWindow
        ? Qt.point(panelWindow.x + (alongWidth ? alongShift : 0), panelWindow.y + (alongWidth ? 0 : alongShift))
        : Qt.point(0, 0)
    // The placeholder's place on the screen: the panel window's, which
    // Plasma sets, and the placeholder's within it, followed through every
    // item it stands in (Plasma moves the dock's container when widgets
    // beside it grow or go, and a floating panel off the screen's edge).
    readonly property point placeholderInPanel: placeholder && panelWindow
        ? Qt.point(placeholder.Kirigami.ScenePosition.x, placeholder.Kirigami.ScenePosition.y) : Qt.point(0, 0)
    // As deep as the panel's window, which reaches the screen's edge across
    // a floating panel's gap, and the dock's reach past it: nothing the dock
    // shows past the panel is cut, and following a floating panel never
    // resizes this window.
    readonly property real depth: Math.ceil((panelWindow ? (alongWidth ? panelWindow.height : panelWindow.width)
        : placeholder ? (alongWidth ? placeholder.height : placeholder.width) : 0) + Math.max(0, reach))
    // This window's own place on the screen.
    readonly property point origin: edge === "bottom" ? Qt.point(screenRect.x, screenRect.y + screenRect.height - depth)
        : edge === "right" ? Qt.point(screenRect.x + screenRect.width - depth, screenRect.y)
        : Qt.point(screenRect.x, screenRect.y)
    // Where the dock lies in this window: over the placeholder.
    readonly property point dockPlace: panelWindow
        ? Qt.point(panelPlace.x + placeholderInPanel.x - origin.x, panelPlace.y + placeholderInPanel.y - origin.y)
        : Qt.point(0, 0)
    // The item the dock is drawn in, and where the dock lies in it.
    readonly property Item dockLayer: dockLayerItem
    readonly property point layerPlace: Qt.point(dockPlace.x - dockLayerItem.x, dockPlace.y - dockLayerItem.y)

    color: "transparent"
    flags: Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    // The panel's own screen, found by its name.
    screen: {
        const screens = Qt.application.screens
        for (let index = 0; index < screens.length; ++index)
            if (screens[index].name === screenName) return screens[index]
        return screens.length ? screens[0] : null
    }
    x: origin.x
    y: origin.y
    width: alongWidth ? screenRect.width : Math.max(1, depth)
    height: alongWidth ? Math.max(1, depth) : screenRect.height
    visible: false

    LayerShell.Window.scope: "archdock-dock"
    LayerShell.Window.layer: LayerShell.Window.LayerTop
    LayerShell.Window.anchors: edge === "top" ? (LayerShell.Window.AnchorTop | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight)
        : edge === "left" ? (LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom)
        : edge === "right" ? (LayerShell.Window.AnchorRight | LayerShell.Window.AnchorTop | LayerShell.Window.AnchorBottom)
        : (LayerShell.Window.AnchorBottom | LayerShell.Window.AnchorLeft | LayerShell.Window.AnchorRight)
    // Over the panel, not beside it: the panel's own reserved room is not
    // this window's to keep clear of.
    LayerShell.Window.exclusionZone: -1
    LayerShell.Window.keyboardInteractivity: LayerShell.Window.KeyboardInteractivityNone

    // Along the edge as long as the panel's window (the whole window
    // without one), across the whole depth; it cuts what lies past the
    // panel's ends when asked.
    Item {
        id: dockLayerItem

        clip: host.clipsAlong
        x: host.alongWidth && host.panelWindow ? host.panelPlace.x - host.origin.x : 0
        y: !host.alongWidth && host.panelWindow ? host.panelPlace.y - host.origin.y : 0
        width: host.alongWidth && host.panelWindow ? host.panelWindow.width : host.width
        height: !host.alongWidth && host.panelWindow ? host.panelWindow.height : host.height
    }

    // The pointer is taken over the panel and over what the dock shows past
    // it.
    WindowInputShape {
        window: host
        enabled: host.hosting
        rects: {
            if (!host.takesPointer)
                return []
            const place = host.dockPlace
            const own = host.placeholder
                ? [Qt.rect(place.x, place.y, host.placeholder.width, host.placeholder.height)] : []
            return own.concat((host.shownRects || []).map(function(rect) {
                return Qt.rect(place.x + rect.x, place.y + rect.y, rect.width, rect.height)
            }))
        }
    }

    // Shown at once, hidden a turn later. When Plasma removes a panel, the
    // placeholder loses its window while Plasma is still taking the panel
    // apart. A panel watches the windows that belong to it (PanelView::
    // restoreAutoHide), and one hidden in the middle of that made it give up
    // the same watch twice, which crashed plasmashell. By the next turn the
    // panel is gone, and this window mostly with it.
    onHostingChanged: {
        if (hosting)
            enter()
        else
            Qt.callLater(leave)
    }
    Component.onCompleted: if (hosting) enter()

    // Still shown (Plasma hides a panel, moves it and shows it again in one
    // go), it is on the screen it was on.
    function enter() {
        const now = placeholder ? String(placeholder.Screen.name || "") : ""
        if (visible) {
            if (now !== shownOn)
                Qt.callLater(moveOver)
            return
        }
        shownOn = now
        visible = true
    }
    function leave() {
        if (!hosting)
            visible = false
    }

    // A window along an edge belongs to the screen it was shown on: when the
    // panel goes to another one, it is shown again there, a turn later too.
    onScreenNameChanged: {
        if (screenName === "")
            shownOn = ""
        else if (screenName !== shownOn)
            Qt.callLater(moveOver)
    }
    function moveOver() {
        if (!hosting || screenName === "" || screenName === shownOn)
            return
        visible = false
        enter()
    }
    // The compositor closes it with its screen. Should the panel still be
    // there, on a screen, it is shown again.
    onVisibleChanged: if (!visible && hosting) closed.restart()
    Timer {
        id: closed
        interval: 1000
        onTriggered: if (host.hosting && !host.visible && host.screenName !== "") host.enter()
    }
}
