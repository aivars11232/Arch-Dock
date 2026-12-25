// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.extras as PlasmaExtras
import ArchDock.Input 1.0
import ArchDock.Rendering 1.0

// The buttons of a bar's power widget, come out of its one button on a blade's
// hilt into the screen, as round pieces of the hilt (HiltButtons2D). They go
// back when the hilt's button is pressed again, with Escape, and as soon as
// something else is clicked.
// It is a popup of the bar's window, as a menu is, for KWin keeps any other
// window clear of the strip the bar reserves, and these start inside the bar.
Window {
    id: root

    // The hilt's button, the screen edge the bar stands on, how the hilt is
    // drawn (PanelScene.barLauncherPlace, `look`), and the buttons: {key,
    // title, text, icon, own}, `own` where that is an icon of the viewer's.
    property Item handle: null
    property int edge: PlasmaCore.Types.BottomEdge
    property var look: null
    property var buttons: []
    signal pressed(string key)
    signal iconWanted(string key, string title)
    signal iconDropped(string key)

    readonly property bool open: requested && !leaving
    property bool requested: false
    property bool leaving: false
    readonly property var way: edge === PlasmaCore.Types.TopEdge ? ({ x: 0, y: 1 })
        : edge === PlasmaCore.Types.LeftEdge ? ({ x: 1, y: 0 })
        : edge === PlasmaCore.Types.RightEdge ? ({ x: -1, y: 0 }) : ({ x: 0, y: -1 })
    readonly property bool sideways: way.x !== 0
    // Room for the shadow beside and past them.
    readonly property real margin: Math.ceil(content.drawing.halfWidth * 0.7)
    // The middle of the hilt's button on the screen.
    property point middle: Qt.point(0, 0)
    // Their names are shown beside the line they stand in, not over the next of
    // them, on the side where the screen has more room.
    readonly property bool lowHalf: middle.y > Screen.virtualY + Screen.height / 2
    readonly property bool rightHalf: middle.x > Screen.virtualX + Screen.width / 2
    readonly property int namesAt: sideways ? (lowHalf ? PlasmaCore.Types.BottomEdge : PlasmaCore.Types.TopEdge)
                                            : rightHalf ? PlasmaCore.Types.RightEdge : PlasmaCore.Types.LeftEdge

    objectName: "hilt-buttons-window"
    flags: Qt.Popup | Qt.FramelessWindowHint | Qt.NoDropShadowWindowHint
    color: "transparent"
    transientParent: handle ? handle.Window.window : null
    // Nor is the popup to be moved out of that strip (Qt gives this to the
    // compositor: no adjustment of where a popup is put).
    readonly property int _q_waylandPopupConstraintAdjustment: 0
    width: content.width
    height: content.height
    visible: requested
    onVisibleChanged: if (!visible) closeNow()

    // They take the pointer, not the shadow round them. Plasma puts their names
    // past this too.
    WindowInputShape {
        window: root
        rects: {
            const drawing = content.drawing, half = drawing.size / 2
            const from = drawing.rim, to = drawing.reach
            const x = drawing.origin.x, y = drawing.origin.y
            return [root.way.x > 0 ? Qt.rect(x + from, y - half, to - from, 2 * half)
                : root.way.x < 0 ? Qt.rect(x - to, y - half, to - from, 2 * half)
                : root.way.y > 0 ? Qt.rect(x - half, y + from, 2 * half, to - from)
                : Qt.rect(x - half, y - to, 2 * half, to - from)]
        }
    }

    function show() {
        if (open || !handle || !content.drawing.possible)
            return
        if (!requested) {
            const at = handle.mapToGlobal(handle.width / 2, handle.height / 2)
            middle = Qt.point(at.x, at.y)
            // It starts at the rim of the hilt's button.
            const rim = content.drawing.rim
            x = Math.round(at.x + (way.x > 0 ? rim : way.x < 0 ? -rim - width : -width / 2))
            y = Math.round(at.y + (way.y > 0 ? rim : way.y < 0 ? -rim - height : -height / 2))
        }
        leaving = false
        requested = true
        content.chosen = -1
        content.forceActiveFocus()
        content.move()
    }
    function close() {
        if (!open)
            return
        leaving = true
        content.move()
    }
    function closeNow() {
        if (iconMenu.status === PlasmaExtras.Menu.Open)
            iconMenu.close()
        requested = false
        leaving = false
        content.stop()
    }

    Item {
        id: content
        property alias drawing: drawing
        // The one the keyboard stands on.
        property int chosen: -1
        readonly property real far: Math.ceil(drawing.reach - drawing.rim) + root.margin
        readonly property real wide: Math.ceil(drawing.size) + 2 * root.margin
        width: root.sideways ? far : wide
        height: root.sideways ? wide : far

        function press(index) {
            const button = root.buttons[index]
            if (!root.open || !button)
                return
            root.closeNow()
            root.pressed(button.key)
        }
        // Out once they are drawn, and back in.
        function move() {
            slide.stop()
            slide.to = root.open && drawing.ready ? 1 : 0
            if (root.leaving || drawing.ready)
                slide.start()
        }
        function stop() {
            slide.stop()
            drawing.out = 0
        }
        NumberAnimation {
            id: slide
            target: drawing
            property: "out"
            duration: Kirigami.Units.longDuration * 1.2
            easing.type: root.leaving ? Easing.InCubic : Easing.OutCubic
            onFinished: if (root.leaving) root.closeNow()
        }
        HiltButtons2D {
            id: drawing
            anchors.fill: parent
            decoration: root.look ? String(root.look.decoration) : ""
            choices: root.look ? root.look.choices : ({})
            halfWidth: root.look ? Number(root.look.halfWidth) : 1
            opacity: root.look && root.look.opacity !== undefined ? Number(root.look.opacity) : 1
            icons: root.buttons.map(button => button.icon)
            way: root.way
            // Wherever the window has landed.
            origin: Qt.point(root.middle.x - root.x, root.middle.y - root.y)
            out: 0
            onReadyChanged: if (ready && root.open) content.move()
        }
        Repeater {
            model: root.buttons.length
            PlasmaCore.ToolTipArea {
                id: piece
                required property int index
                readonly property var button: root.buttons[index] || ({ key: "", title: "", text: "", own: false })
                readonly property point middle: drawing.middleOf(index)
                objectName: "hilt-button-" + button.key
                x: middle.x - width / 2
                y: middle.y - height / 2
                width: drawing.size
                height: drawing.size
                enabled: root.open && drawing.out > 0.6
                mainText: button.title
                subText: button.text
                location: root.namesAt
                Accessible.role: Accessible.Button
                Accessible.name: button.title
                Accessible.description: button.text
                Accessible.onPressAction: content.press(index)
                // Lighter under the pointer, as a round light on a panel is.
                Rectangle {
                    anchors.fill: parent
                    radius: width / 2
                    color: "white"
                    opacity: area.pressed ? 0.22 : area.containsMouse || content.chosen === piece.index ? 0.12 : 0
                    Behavior on opacity { NumberAnimation { duration: Kirigami.Units.shortDuration } }
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: mouse => {
                        if (mouse.button === Qt.LeftButton) {
                            content.press(piece.index)
                        } else {
                            iconMenu.button = piece.button
                            iconMenu.visualParent = piece
                            iconMenu.openRelative()
                        }
                    }
                }
            }
        }
        PlasmaExtras.Menu {
            id: iconMenu
            property var button: ({ key: "", title: "", own: false })
            placement: PlasmaExtras.Menu.BottomPosedLeftAlignedPopup
            PlasmaExtras.MenuItem {
                text: qsTr("Choose Icon for “%1”…").arg(iconMenu.button.title)
                icon: "preferences-desktop-icons"
                onClicked: {
                    root.closeNow()
                    root.iconWanted(iconMenu.button.key, iconMenu.button.title)
                }
            }
            PlasmaExtras.MenuItem {
                text: qsTr("Default Icon for “%1”").arg(iconMenu.button.title)
                icon: "edit-undo"
                visible: iconMenu.button.own === true
                onClicked: root.iconDropped(iconMenu.button.key)
            }
        }
        Keys.onPressed: event => {
            const further = root.way.y < 0 ? Qt.Key_Up : root.way.y > 0 ? Qt.Key_Down : root.way.x > 0 ? Qt.Key_Right : Qt.Key_Left
            const back = { [Qt.Key_Up]: Qt.Key_Down, [Qt.Key_Down]: Qt.Key_Up,
                           [Qt.Key_Right]: Qt.Key_Left, [Qt.Key_Left]: Qt.Key_Right }[further]
            if (event.key === Qt.Key_Escape)
                root.close()
            else if (event.key === further || event.key === Qt.Key_Tab)
                chosen = Math.min(root.buttons.length - 1, chosen + 1)
            else if (event.key === back || event.key === Qt.Key_Backtab)
                chosen = Math.max(0, chosen - 1)
            else if ([Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space, Qt.Key_Select].includes(event.key) && chosen >= 0)
                press(chosen)
            else
                return
            event.accepted = true
        }
    }
}
