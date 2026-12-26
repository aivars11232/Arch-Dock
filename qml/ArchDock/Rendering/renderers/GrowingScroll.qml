import QtQuick
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// The scroll of a panel's look over the button that others come out of, as it
// grows taller with them (HiltButtons2D has its picture, at its tallest): what
// is above where it runs straight has some way to go yet, and what of the
// straight run that would lie below that is not drawn. The bar draws it as far
// as its window reaches, the window of the buttons goes on from there.
Item {
    id: root

    // The buttons, out or on their way (HiltButtons2D), and the middle of the
    // one they come out of in this item.
    property var buttons: null
    property point origin: Qt.point(0, 0)
    // From where to where it is drawn, from that middle on into the screen.
    property real from: -100000
    property real to: 100000
    // How bright a group of its lights is, drawn twice, the one over the other,
    // as the two pictures of a moving panel's are ([1, 0]: once).
    property var levels: function(group) { return [1, 0] }

    readonly property var own: buttons && buttons.scroll && buttons.ready ? buttons.baker.buttonPictures[buttons.icons.length] || null : null
    readonly property var way: buttons ? buttons.way : ({ x: 0, y: -1 })
    readonly property DecorationBaker baker: buttons ? buttons.baker : null
    // Where its picture lies.
    readonly property rect picture: baker ? Qt.rect(origin.x - buttons.phase.x + baker.bounds.x, origin.y - buttons.phase.y + baker.bounds.y,
                                                    baker.bounds.width, baker.bounds.height) : Qt.rect(0, 0, 0, 0)
    visible: own !== null && opacity > 0

    component Cut: Item {
        id: cut
        // What is drawn of it, and how far from its place.
        property real near: 0
        property real far: 0
        property real back: 0
        readonly property real deep: Math.max(0, far - near)
        readonly property real beside: root.buttons ? root.buttons.beside + root.buttons.halfWidth : 0
        x: root.way.x === 0 ? root.origin.x - beside : root.way.x > 0 ? root.origin.x + near : root.origin.x - far
        y: root.way.y === 0 ? root.origin.y - beside : root.way.y > 0 ? root.origin.y + near : root.origin.y - far
        width: root.way.x === 0 ? 2 * beside : deep
        height: root.way.y === 0 ? 2 * beside : deep
        clip: true
        visible: deep > 0
        Repeater {
            model: !root.own ? [] : [{ group: "", turn: 0 }].concat(...root.own.lights.map(group => [{ group: group, turn: 0 }, { group: group, turn: 1 }]))
            DecorationLayer {
                required property var modelData
                readonly property string group: modelData.group
                x: root.picture.x - cut.x - root.way.x * cut.back
                y: root.picture.y - cut.y - root.way.y * cut.back
                width: root.picture.width
                height: root.picture.height
                baker: root.baker
                picture: root.own ? root.own.picture + (group.length ? ":" + group : "") : ""
                opacity: group.length ? root.levels(group)[modelData.turn] : 1
                visible: opacity > 0
            }
        }
    }
    readonly property real joint: own ? buttons.scroll.joint * buttons.halfWidth : 0
    readonly property real tallest: own ? Math.ceil(buttons.scroll.past * buttons.halfWidth + buttons.halfWidth) : 0
    Cut {
        near: Math.max(root.from, -root.tallest)
        far: Math.min(root.to, root.joint)
    }
    Cut {
        near: Math.max(root.from, root.joint)
        far: Math.min(root.to, root.tallest)
        back: root.own ? root.buttons.scrollToGo : 0
    }
}
