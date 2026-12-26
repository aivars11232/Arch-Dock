import QtQuick
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// A bar's buttons as pictures of their own (DecorationBaker.buttonPictures)
// over the decoration they were made with, each moving about its middle as the
// viewer has chosen: while the pointer is on it, as it is pressed, and on its
// way out of the button it comes from. One that hangs from the panel swings. At rest nothing here runs. It covers
// the baker's bounds, as the decoration's other pictures do.
Item {
    id: root

    property DecorationBaker baker: null
    // Which of its pictures are buttons: how many, from the `first` on.
    property int first: 0
    property int count: baker ? Math.max(0, baker.buttonPictures.length - first) : 0
    // { hover, click, pace }: which movements (ButtonSettings.movements; hover
    // "": the look's own), and how long a short one takes, in milliseconds (0:
    // none move).
    property var motion: null
    // Whether they hang by their tops, as a tree's do from its twigs.
    property bool hangs: false
    // The one under the pointer, and the one pressed (-1 for none).
    property int pointed: -1
    property int pressed: -1
    // The one others have come out of, which they are joined to: it hangs still.
    property int opened: -1
    // How large each is (`sizes`: each its own, where they differ), and where
    // what is drawn is cut off, in the path's pixels: none grows past it.
    property real size: 0
    property var sizes: []
    property rect room: Qt.rect(-100000, -100000, 200000, 200000)
    property var way: ({ x: 0, y: -1 })
    property color lightColour: "#ffffff"
    // How bright a group of lights is now.
    property var level: function(group) { return 1 }
    // Which frames of a moving decoration show, as PanelDecoration2D has them:
    // { even, odd, evenFirst, evenShare }; null while it stands still.
    property var frames: null
    // Where one is on its way, out or along the panel: { x, y, scale, turn,
    // opacity } of its own, and how much it is drawn out, `wide` and `high`.
    property var standing: null

    readonly property real pace: motion ? Math.max(0, Number(motion.pace) || 0) : 0
    readonly property string hover: pace > 0 ? String(motion.hover || (hangs ? "swing" : "grow")) : ""
    readonly property string click: pace > 0 ? String(motion.click || "") : ""

    // One picture, or the two of a moving one, blended.
    component Picture: Item {
        id: shown
        property string picture: ""
        property bool moving: false
        // A light adds up; the body's next frame comes in over the last one.
        property bool light: false
        readonly property var frames: moving ? root.frames : null
        DecorationLayer {
            anchors.fill: parent
            baker: root.baker
            picture: shown.picture
            frame: shown.frames ? shown.frames.even : 0
            opacity: !shown.frames || (!shown.light && shown.frames.evenFirst) ? 1 : shown.frames.evenShare
            z: shown.frames && !shown.frames.evenFirst ? 1 : 0
        }
        Loader {
            anchors.fill: parent
            active: shown.frames !== null
            sourceComponent: DecorationLayer {
                baker: root.baker
                picture: shown.picture
                frame: shown.frames.odd
                opacity: !shown.light && !shown.frames.evenFirst ? 1 : 1 - shown.frames.evenShare
            }
        }
    }

    Repeater {
        model: root.baker ? Math.max(0, Math.min(root.count, root.baker.buttonPictures.length - root.first)) : 0
        Item {
            id: button
            required property int index
            readonly property var own: root.baker.buttonPictures[root.first + index] || ({ picture: "", lights: [], moving: false, box: null, x: 0, y: 0 })
            readonly property real size: Number(root.sizes[index]) > 0 ? Number(root.sizes[index]) : root.size
            readonly property bool pointed: root.pointed === index
            readonly property bool pressed: root.pressed === index
            readonly property var standing: root.standing ? root.standing(index) : ({ x: 0, y: 0, scale: 1, turn: 0, opacity: 1 })
            readonly property point middle: Qt.point(own.x - root.baker.bounds.x, own.y - root.baker.bounds.y)
            // How much larger it may be drawn.
            readonly property real most: {
                const box = own.box, room = root.room
                if (!box) return 1
                const share = function(free, reach) { return reach > 0 ? Math.max(1, free / reach) : 4 }
                return Math.min(share(own.x - room.left, own.x - box.x), share(room.right - own.x, box.x + box.width - own.x),
                                share(own.y - room.top, own.y - box.y), share(room.bottom - own.y, box.y + box.height - own.y))
            }
            // What the pointer makes of it: how large, how far turned, how far
            // out, how much light on it.
            property real grown: 1
            property real turned: 0
            property real risen: 0
            property real lit: 0
            property real squeezed: 1
            property real spun: 0
            property real flashed: 0
            readonly property real swung: swinging.item ? swinging.item.angle : 0
            property int pushed: -1

            objectName: "button-picture-" + index
            anchors.fill: parent
            opacity: standing.opacity
            transform: [
                Scale {
                    origin.x: button.middle.x
                    origin.y: button.middle.y
                    readonly property real all: button.standing.scale * Math.min(button.most, button.squeezed * button.grown)
                    xScale: all * (button.standing.wide || 1)
                    yScale: all * (button.standing.high || 1)
                },
                Rotation {
                    origin.x: button.middle.x
                    origin.y: button.middle.y
                    angle: button.standing.turn + button.turned + button.spun
                },
                Rotation {
                    origin.x: button.middle.x
                    origin.y: button.middle.y - button.size / 2
                    angle: button.swung
                },
                Translate {
                    x: button.standing.x + root.way.x * button.risen
                    y: button.standing.y + root.way.y * button.risen
                }
            ]

            Picture {
                anchors.fill: parent
                picture: button.own.picture
                moving: button.own.moving
            }
            Repeater {
                model: button.own.lights
                Picture {
                    required property string modelData
                    anchors.fill: parent
                    picture: button.own.picture + ":" + modelData
                    moving: button.own.moving
                    light: true
                    opacity: root.level(modelData)
                }
            }
            DecorationLayer {
                anchors.fill: parent
                baker: root.baker
                picture: button.own.picture + ":shine"
                opacity: Math.min(1, button.lit + button.flashed)
                visible: opacity > 0
            }

            Loader {
                id: swinging
                active: root.hover === "swing"
                // (A larger one swings slower.)
                sourceComponent: HangingSwing { period: 0.8 * root.pace / 200 * Math.sqrt(Math.max(16, button.size) / 48) * (1 + 0.05 * (button.index % 3)) }
            }

            // ---- Under the pointer -------------------------------------
            // As far as it may grow, and a little less where that is much.
            readonly property real large: Math.min(1.16, most)
            onPointedChanged: {
                enter.stop()
                leave.stop()
                breathing.stop()
                if (!pointed) {
                    leave.start()
                    return
                }
                if (["grow", "rise", "light", "swing"].includes(root.hover))
                    enter.restart()
                if (swinging.item && root.opened !== index) {
                    pushed = -pushed
                    swinging.item.push(pushed, 13)
                }
                if (root.hover === "wobble")
                    wobbling.restart()
                else if (root.hover === "breathe")
                    breathing.restart()
                else if (root.hover === "turn")
                    turning.restart()
            }
            ParallelAnimation {
                id: enter
                NumberAnimation {
                    target: button; property: "grown"
                    to: root.hover === "grow" ? button.large : root.hover === "rise" || root.hover === "swing" ? Math.min(1.05, button.most) : 1
                    duration: root.pace; easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    target: button; property: "risen"
                    to: root.hover === "rise" ? button.size / 2 * Math.min(0.24, Math.max(0, button.most - Math.min(1.05, button.most))) : 0
                    duration: root.pace; easing.type: Easing.OutCubic
                }
                NumberAnimation {
                    target: button; property: "lit"; to: root.hover === "light" ? 1 : 0
                    duration: root.pace; easing.type: Easing.OutCubic
                }
            }
            ParallelAnimation {
                id: leave
                NumberAnimation { target: button; property: "grown"; to: 1; duration: root.pace; easing.type: Easing.InOutSine }
                NumberAnimation { target: button; property: "risen"; to: 0; duration: root.pace; easing.type: Easing.InOutSine }
                NumberAnimation { target: button; property: "lit"; to: 0; duration: root.pace; easing.type: Easing.InOutSine }
            }
            SequentialAnimation {
                id: wobbling
                NumberAnimation { target: button; property: "turned"; to: -11; duration: root.pace * 0.4; easing.type: Easing.OutSine }
                NumberAnimation { target: button; property: "turned"; to: 9; duration: root.pace * 0.6; easing.type: Easing.InOutSine }
                NumberAnimation { target: button; property: "turned"; to: -6; duration: root.pace * 0.55; easing.type: Easing.InOutSine }
                NumberAnimation { target: button; property: "turned"; to: 3; duration: root.pace * 0.5; easing.type: Easing.InOutSine }
                NumberAnimation { target: button; property: "turned"; to: 0; duration: root.pace * 0.4; easing.type: Easing.InOutSine }
            }
            SequentialAnimation {
                id: breathing
                loops: Animation.Infinite
                NumberAnimation {
                    target: button; property: "grown"; to: Math.min(1.12, button.most)
                    duration: root.pace * 2.6; easing.type: Easing.InOutSine
                }
                NumberAnimation { target: button; property: "grown"; to: 1; duration: root.pace * 2.6; easing.type: Easing.InOutSine }
            }
            NumberAnimation {
                id: turning
                target: button; property: "turned"; from: 0; to: 360
                duration: root.pace * 3; easing.type: Easing.InOutCubic
                onFinished: button.turned = 0
            }

            // ---- Pressed -----------------------------------------------
            onPressedChanged: {
                if (pressed) {
                    if (swinging.item) swinging.item.held = true
                    if (root.click === "press")
                        sinking.restart()
                    else if (root.click === "bounce")
                        bouncing.restart()
                    else if (root.click === "turn")
                        spinning.restart()
                    else if (root.click === "flash")
                        flashing.restart()
                    else if (root.click === "ring")
                        ringing.restart()
                } else if (squeezed !== 1 && !sinking.running && !bouncing.running) {
                    rising.restart()
                }
            }
            NumberAnimation {
                id: sinking
                target: button; property: "squeezed"; to: 0.84
                duration: root.pace * 0.4; easing.type: Easing.OutCubic
                // (Let go of sooner, it sinks in all the same, and comes back.)
                onFinished: if (!button.pressed) rising.restart()
            }
            NumberAnimation {
                id: rising
                target: button; property: "squeezed"; to: 1
                duration: root.pace * 1.2; easing.type: Easing.OutBack
            }
            SequentialAnimation {
                id: bouncing
                NumberAnimation { target: button; property: "squeezed"; to: 0.8; duration: root.pace * 0.35; easing.type: Easing.OutCubic }
                NumberAnimation {
                    target: button; property: "squeezed"; to: Math.min(1.14, button.most)
                    duration: root.pace * 0.6; easing.type: Easing.InOutSine
                }
                NumberAnimation { target: button; property: "squeezed"; to: 0.94; duration: root.pace * 0.5; easing.type: Easing.InOutSine }
                NumberAnimation { target: button; property: "squeezed"; to: 1; duration: root.pace * 0.5; easing.type: Easing.InOutSine }
            }
            NumberAnimation {
                id: spinning
                target: button; property: "spun"; from: 0; to: 360
                duration: root.pace * 2.4; easing.type: Easing.OutCubic
                onFinished: button.spun = 0
            }
            SequentialAnimation {
                id: flashing
                NumberAnimation { target: button; property: "flashed"; to: 1; duration: root.pace * 0.25; easing.type: Easing.OutCubic }
                NumberAnimation { target: button; property: "flashed"; to: 0; duration: root.pace * 1.6; easing.type: Easing.OutCubic }
            }
            // A ring of light running out over it.
            Rectangle {
                id: ring
                property real gone: 1
                readonly property real far: button.size * (0.35 + (Math.min(1.5, button.most) - 0.35) * gone)
                visible: gone < 1
                x: button.middle.x - width / 2
                y: button.middle.y - height / 2
                width: far
                height: far
                radius: far / 2
                color: "transparent"
                border.width: Math.max(1, button.size * 0.09 * (1 - gone * 0.6))
                border.color: Qt.lighter(root.lightColour, 1.3)
                opacity: 1 - gone * gone
                NumberAnimation {
                    id: ringing
                    target: ring; property: "gone"; from: 0; to: 1
                    duration: root.pace * 2.2; easing.type: Easing.OutCubic
                }
            }
        }
    }
}
