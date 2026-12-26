import QtQuick
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// What the buttons of a power widget that have come out hold to each other by
// (HiltButtons2D has its picture), from one of them to the next. The first runs
// under the button on the panel they come out of, which the bar draws: it draws
// that as far as its window reaches, and theirs goes on from there.
Item {
    id: root

    // The buttons, out or on their way, and the middle of the one they come out
    // of in this item.
    property var buttons: null
    property point origin: Qt.point(0, 0)
    // From where to where it is drawn, from that middle on into the screen.
    property real from: 0
    property real to: 100000

    readonly property var way: buttons ? buttons.way : ({ x: 0, y: -1 })
    readonly property DecorationBaker baker: buttons ? buttons.baker : null
    readonly property real far: Math.min(to, buttons ? Math.ceil(buttons.reach) : 0)
    readonly property real beside: buttons ? Math.ceil(buttons.beside + buttons.halfWidth) : 0
    readonly property real deep: Math.max(0, far - from)

    x: way.x === 0 ? origin.x - beside : way.x > 0 ? origin.x + from : origin.x - far
    y: way.y === 0 ? origin.y - beside : way.y > 0 ? origin.y + from : origin.y - far
    width: way.x === 0 ? 2 * beside : deep
    height: way.y === 0 ? 2 * beside : deep
    clip: true
    visible: buttons !== null && buttons.ready && buttons.out > 0 && !buttons.conjured && deep > 0
    // It comes when they are there.
    opacity: !buttons || buttons.opening === "" ? 1 : Math.max(0, Math.min(1, (buttons.out - 0.8) * 5))

    Repeater {
        model: !root.baker ? [] : ["base"].concat(root.buttons.blade ? [] : root.baker.layers)
        DecorationLayer {
            required property string modelData
            x: root.origin.x - root.x - root.buttons.phase.x + root.baker.bounds.x - root.way.x * root.buttons.inside
            y: root.origin.y - root.y - root.buttons.phase.y + root.baker.bounds.y - root.way.y * root.buttons.inside
            width: root.baker.bounds.width
            height: root.baker.bounds.height
            baker: root.baker
            picture: modelData
            opacity: modelData === "base" ? 1 : root.buttons.levelOf(modelData)
        }
    }
}
