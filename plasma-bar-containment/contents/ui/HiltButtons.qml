// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Window
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.extras as PlasmaExtras
import ArchDock.Input 1.0
import ArchDock.Rendering 1.0

// The buttons of a bar's power widget, come out of its one button on a blade's
// hilt, on any other panel decoration or in the bar's row, into the screen, as
// pieces of that (HiltButtons2D); or all the buttons a wand's light makes. They go back when
// the button on the panel is pressed again, with Escape, and as soon as
// something else is clicked.
// It is a popup of the bar's window, as a menu is, for KWin keeps any other
// window clear of the strip the bar reserves, and these start inside the bar.
Window {
    id: root

    // The hilt's button, the screen edge the bar stands on, how the hilt is
    // drawn (PanelScene.barLauncherPlace, `look`), and the buttons: {key,
    // title, text, icon, own, colour, symbolColour}, `own` where that is an icon
    // of the viewer's, the colours where the viewer chose them, `launcher` for
    // the application menu, `opens` for one that more come out of, past the last
    // (there is room for `most`). How they move and come out (HiltButtons2D,
    // `motion`).
    property Item handle: null
    property int edge: PlasmaCore.Types.BottomEdge
    property var look: null
    // Which of the buttons on the panel they come out of, and what draws them
    // (HiltButtons2D), for the bar to draw its scroll growing with them.
    property int piece: 0
    readonly property alias drawn: drawing
    property var buttons: []
    property int most: 0
    // Whether the window with their colours has them: those of the look's own.
    property bool hasSettings: true
    property var motion: null
    readonly property real pace: motion ? Number(motion.pace) : Kirigami.Units.longDuration
    signal pressed(string key)
    signal iconWanted(string key, string title)
    signal iconDropped(string key)
    signal settingsWanted()

    readonly property bool open: requested && !leaving
    property bool requested: false
    property bool leaving: false
    readonly property var way: edge === PlasmaCore.Types.TopEdge ? ({ x: 0, y: 1 })
        : edge === PlasmaCore.Types.LeftEdge ? ({ x: 1, y: 0 })
        : edge === PlasmaCore.Types.RightEdge ? ({ x: -1, y: 0 }) : ({ x: 0, y: -1 })
    readonly property bool sideways: way.x !== 0
    // Room for the shadow beside and past them, or for a crown that rises past
    // a button's rim by a third of its size, and for the halo of what draws them
    // as light, on a holographic panel.
    readonly property real shade: Math.ceil(Math.max(content.drawing.halfWidth * 0.7, content.drawing.size * 0.4))
    readonly property real margin: Math.max(shade, look && look.hologram ? Math.ceil(Number(look.halo) || 0) : 0)
    // How large the button they come out of is, and how far the screen goes on
    // from its middle (the bar's: this window has none of its own until it is
    // shown). Where so many of them would reach past that they are smaller
    // (`fit`), the first still at the rim of that one (`rimmed`).
    readonly property real ownSize: {
        const own = look && look.stand ? look.stand[piece] : null
        return own && own.size > 0 ? Number(own.size) : look && look.size !== undefined ? Number(look.size) : 0
    }
    readonly property real roomOut: {
        const bar = handle ? handle.Window.window : null
        if (!bar || !look)
            return Infinity
        // (Read, for this to be asked again when either is another.)
        void [handle.x, handle.y]
        const at = handle.mapToItem(null, handle.width / 2, handle.height / 2)
        const inBar = way.x > 0 ? at.x : way.x < 0 ? bar.width - at.x : way.y > 0 ? at.y : bar.height - at.y
        return (sideways ? handle.Screen.width : handle.Screen.height) - inBar - 8
    }
    readonly property real fit: {
        const line = Math.max(most, buttons.length) * drawing.stepOf(look ? Number(look.halfWidth) : 1, ownSize)
        return line > 0 && line + ownSize / 2 > roomOut ? Math.max(0.2, (roomOut - ownSize / 2) / line) : 1
    }
    readonly property real rimmed: Math.round(ownSize * (1 - fit) / 2)
    // The middle of the hilt's button on the screen.
    property point middle: Qt.point(0, 0)
    // Where that button stood on the bar as they came out: once the bar has
    // moved it, an application opened or closed, they go, for they would stand
    // beside it.
    property point stood: Qt.point(0, 0)
    function leaveBehind() {
        if (requested && Math.hypot(handle.x - stood.x, handle.y - stood.y) > 2)
            closeNow()
    }
    Connections {
        target: root.requested ? root.handle : null
        function onXChanged() { root.leaveBehind() }
        function onYChanged() { root.leaveBehind() }
    }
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
            stood = Qt.point(handle.x, handle.y)
            // It starts within the rim of the hilt's button.
            const from = content.drawing.least + rimmed
            x = Math.round(at.x + (way.x > 0 ? from : way.x < 0 ? -from - width : -width / 2))
            y = Math.round(at.y + (way.y > 0 ? from : way.y < 0 ? -from - height : -height / 2))
        }
        leaving = false
        requested = true
        content.chosen = -1
        clicked.stop()
        content.forceActiveFocus()
        content.move()
    }
    function close() {
        if (!open || clicked.running)
            return
        leaving = true
        content.goBack()
    }
    function closeNow() {
        if (iconMenu.status === PlasmaExtras.Menu.Open)
            iconMenu.close()
        clicked.stop()
        requested = false
        leaving = false
        content.stop()
    }

    Item {
        id: content
        property alias drawing: drawing
        // How far a wand's light had come when the last of them was made.
        property real lightWas: 0
        // The one the keyboard stands on, the one the pointer is on, and the
        // one pressed.
        property int chosen: -1
        property int pointed: -1
        property int pressed: -1
        // How many were out when the last of them was made.
        property int were: 0
        readonly property real far: Math.ceil(drawing.reach + drawing.beyond - drawing.least) + root.margin
            + Math.max(0, root.most - root.buttons.length) * drawing.step
        readonly property real wide: Math.ceil(2 * drawing.beside) + 2 * root.margin
        width: root.sideways ? far : wide
        height: root.sideways ? wide : far
        // Whether a point is on them or in their shadow, a halo round that being
        // none of them.
        function near(at: point): bool {
            const past = root.margin - root.shade
            return content.contains(at) && content.contains(Qt.point(at.x + root.way.x * past, at.y + root.way.y * past))
                && Math.abs(root.sideways ? at.y - height / 2 : at.x - width / 2) <= wide / 2 - past
        }

        function press(index) {
            const button = root.buttons[index]
            if (!root.open || !button || clicked.running)
                return
            clicked.button = button
            // What a click makes of it is seen before they are gone.
            if (button.opens !== true && root.pace > 0 && root.motion && root.motion.click !== "none")
                clicked.start()
            else
                letGo()
        }
        function letGo() {
            const button = clicked.button
            if (button.opens !== true)
                root.closeNow()
            root.pressed(button.key)
        }
        Timer {
            id: clicked
            property var button: null
            interval: Math.min(160, root.pace * 0.7)
            onTriggered: content.letGo()
        }
        // Out once they are drawn, and back in.
        function move() {
            slide.stop()
            slide.to = root.open && drawing.allDrawn ? 1 : 0
            if (root.leaving || drawing.allDrawn)
                slide.start()
        }
        // More of them: a wand's light goes on from where it was.
        function goOn() {
            if (!root.open || !(drawing.conjured || drawing.opening))
                return
            slide.stop()
            if (drawing.conjured)
                drawing.outFrom = lightWas
            else
                drawing.already = were
            drawing.out = 0
            if (drawing.allDrawn)
                move()
        }
        // All of them together.
        function goBack() {
            if (drawing.conjured && drawing.outFrom > 0) {
                const at = drawing.lightAt
                slide.stop()
                drawing.outFrom = 0
                drawing.out = 1
                drawing.out = Math.min(1, at / drawing.lightAt)
            }
            drawing.already = 0
            move()
        }
        function stop() {
            slide.stop()
            chosen = -1
            pointed = -1
            pressed = -1
            drawing.outFrom = 0
            drawing.already = 0
            drawing.out = 0
            lightWas = 0
            were = 0
        }
        NumberAnimation {
            id: slide
            target: drawing
            property: "out"
            duration: root.motion && root.motion.opening === "none" ? 0
                : root.pace * (drawing.opening ? 1.3 * drawing.turns * (root.leaving ? 0.6 : 1) : drawing.conjured && !root.leaving ? 2.4 : 1.2)
            // (Those that come one after another ease in by themselves.)
            easing.type: drawing.opening ? Easing.Linear : root.leaving ? Easing.InCubic : drawing.conjured ? Easing.InOutSine : Easing.OutCubic
            onFinished: {
                if (root.leaving) {
                    root.closeNow()
                } else {
                    content.lightWas = drawing.lightAt
                    content.were = root.buttons.length
                }
            }
        }
        // A press beside them puts them back. Qt tells an open popup of it
        // before the window under it, and then of all the pointer's moves, that
        // window of none: so they are gone at once, and a drag that begins on
        // the bar is the bar's. A click on the button they came out of is taken
        // here, or that would bring them out again.
        MouseArea {
            readonly property real far: 100000
            x: -far
            y: -far
            width: 2 * far
            height: 2 * far
            z: -1
            acceptedButtons: Qt.AllButtons
            onPressed: mouse => {
                const at = Qt.point(mouse.x - far, mouse.y - far)
                mouse.accepted = mouse.button === Qt.LeftButton && drawing.over(at)
                if (!mouse.accepted && !content.near(at))
                    root.closeNow()
            }
            onClicked: root.close()
        }
        HiltButtons2D {
            id: drawing
            anchors.fill: parent
            // Whether a point is on the button they come out of.
            function over(at: point): bool {
                return Math.max(Math.abs(at.x - origin.x + root.way.x * root.rimmed),
                                Math.abs(at.y - origin.y + root.way.y * root.rimmed)) <= (root.ownSize || size) / 2
            }
            decoration: root.look ? String(root.look.decoration || "") : ""
            glass: root.look && root.look.glass ? root.look.glass : null
            choices: root.look ? root.look.choices : ({})
            halfWidth: (root.look ? Number(root.look.halfWidth) : 1) * root.fit
            // (Like the one they come out of.)
            buttonSize: root.ownSize * root.fit
            // (The scroll over that one is as wide as that, and stays as it is
            // over smaller ones.)
            scrollOver: {
                const own = root.look && root.look.scroll && root.fit === 1 ? root.look.stand[root.piece] : null
                return own && own.at === root.look.scroll.at ? Object.assign({ s: own.s, toEnd: own.toEnd }, root.look.scroll) : null
            }
            phase: {
                const own = root.look && root.look.stand ? root.look.stand[root.piece] : null, scale = (root.handle || content).Screen.devicePixelRatio
                const past = function(value) { return value - Math.floor(value * scale) / scale }
                return own ? Qt.point(past(own.x), past(own.y)) : Qt.point(0, 0)
            }
            rimmed: root.rimmed
            barEdge: root.look && root.look.barEdge !== undefined ? Number(root.look.barEdge) - root.rimmed : 0
            opacity: root.look && root.look.opacity !== undefined ? Number(root.look.opacity) : 1
            hologram: root.look && root.look.hologram ? root.look.hologram : null
            levels: root.look && root.look.levels ? root.look.levels : null
            piece: root.piece
            icons: root.buttons.map(button => ({ icon: button.icon, button: button.launcher !== true,
                                                 colour: button.colour || "", symbolColour: button.symbolColour || "" }))
            way: root.way
            // Wherever the window has landed.
            origin: Qt.point(root.middle.x - root.x + root.way.x * root.rimmed, root.middle.y - root.y + root.way.y * root.rimmed)
            out: 0
            motion: root.motion
            pointed: content.pointed >= 0 ? content.pointed : content.chosen
            pressed: clicked.running ? root.buttons.indexOf(clicked.button) : content.pressed
            onAllDrawnChanged: if (allDrawn && root.open && out < 1) content.move()
            onIconsChanged: if (out > 0) content.goOn()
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
                // (Small ones are still easy to hit.)
                width: Math.max(drawing.size, Math.min(drawing.step, 30))
                height: width
                // (Only where it is drawn already: on their way out another one
                // is seen there.)
                enabled: root.open && drawing.arrived(index)
                mainText: button.title
                subText: button.text
                location: root.namesAt
                Accessible.role: Accessible.Button
                Accessible.name: button.title
                Accessible.description: button.text
                Accessible.onPressAction: content.press(index)
                // Lighter under the pointer, as a round light on a panel is,
                // where it does not show it by moving.
                Rectangle {
                    visible: !(root.pace > 0 && root.motion && root.motion.hover !== "none")
                    anchors.centerIn: parent
                    width: drawing.size
                    height: width
                    radius: width / 2
                    color: "white"
                    opacity: area.pressed ? 0.22 : drawing.pointed === piece.index ? 0.12 : 0
                    Behavior on opacity { NumberAnimation { duration: Kirigami.Units.shortDuration } }
                }
                MouseArea {
                    id: area
                    anchors.fill: parent
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onContainsMouseChanged: {
                        if (containsMouse)
                            point()
                        else if (content.pointed === piece.index)
                            content.pointed = -1
                    }
                    onPositionChanged: if (containsMouse) point()
                    // The pointer and the keyboard share one choice, that of
                    // whichever moved last: what is lit is what Enter starts.
                    function point() {
                        content.pointed = piece.index
                        content.chosen = -1
                    }
                    readonly property bool pressedLeft: (pressedButtons & Qt.LeftButton) !== 0
                    onPressedLeftChanged: content.pressed = pressedLeft ? piece.index : -1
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
            PlasmaExtras.MenuItem {
                text: qsTr("Colours, Order and Movement of the Buttons…")
                icon: "color-management"
                visible: root.hasSettings
                onClicked: {
                    root.closeNow()
                    root.settingsWanted()
                }
            }
        }
        // On from the one that is lit, whether by the pointer or the keyboard.
        function step(by) {
            chosen = Math.max(0, Math.min(root.buttons.length - 1, drawing.pointed + by))
            pointed = -1
        }
        Keys.onPressed: event => {
            const further = root.way.y < 0 ? Qt.Key_Up : root.way.y > 0 ? Qt.Key_Down : root.way.x > 0 ? Qt.Key_Right : Qt.Key_Left
            const back = { [Qt.Key_Up]: Qt.Key_Down, [Qt.Key_Down]: Qt.Key_Up,
                           [Qt.Key_Right]: Qt.Key_Left, [Qt.Key_Left]: Qt.Key_Right }[further]
            if (event.key === Qt.Key_Escape)
                root.close()
            else if (event.key === further || event.key === Qt.Key_Tab)
                step(1)
            else if (event.key === back || event.key === Qt.Key_Backtab)
                step(-1)
            else if ([Qt.Key_Return, Qt.Key_Enter, Qt.Key_Space, Qt.Key_Select].includes(event.key) && chosen >= 0)
                press(chosen)
            else
                return
            event.accepted = true
        }
    }
}
