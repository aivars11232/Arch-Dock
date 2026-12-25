import QtQuick
import QtQuick.Window
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// The buttons of a bar's power widget, come out of the one that stands on a
// blade of light's hilt: round pieces like that one, joined to it and to each
// other, in a line `way`, lit as the hilt is (DecorationScene.buttonsOut). They
// slide out of it, the last of them first, and back in.
Item {
    id: root
    objectName: "hilt-buttons"

    // The blade, with the viewer's colours, and its band's half width in the
    // bar (PanelScene.barLauncherPlace, `look`).
    property string decoration: ""
    property var choices: ({})
    property real halfWidth: 20
    // Their icons, the first next to the hilt, and the way they come out.
    property var icons: []
    property var way: ({ x: 0, y: -1 })
    // The middle of the hilt's button in this item.
    property point origin: Qt.point(0, 0)
    // How far they are out, 0 to 1.
    property real out: 1

    readonly property var entry: decoration.length ? DecorationCatalogue.decoration(decoration) : null
    readonly property bool possible: entry !== null && Boolean(entry.hilt && entry.hilt.launcher) && icons.length > 0
    // How large each is, how far apart their middles are, and how far the last
    // reaches from the hilt's.
    readonly property real size: possible ? Number(entry.hilt.launcher.size) * halfWidth : 0
    readonly property real step: possible ? DecorationScene.pieceStep(entry) * halfWidth : 0
    readonly property real reach: icons.length * step + size / 2
    // Where they start to be seen: at the rim of the hilt's.
    readonly property real rim: size / 2 - 1
    readonly property bool ready: possible && decorationBaker.frames > 0 && decorationBaker.error.length === 0
    // How far one is from its place while they slide out or in.
    readonly property real inside: (1 - out) * (reach - rim)
    // The middle of one of them, out.
    function middleOf(index) {
        const far = (index + 1) * step
        return Qt.point(origin.x + way.x * far, origin.y + way.y * far)
    }
    property alias baker: decorationBaker

    Item {
        // What is past the hilt's rim, whatever shadow they throw beside them.
        readonly property bool along: root.way.x !== 0
        x: along ? (root.way.x > 0 ? root.origin.x + root.rim : 0) : 0
        y: along ? 0 : (root.way.y > 0 ? root.origin.y + root.rim : 0)
        width: !along ? root.width : root.way.x > 0 ? root.width - x : Math.max(0, root.origin.x - root.rim)
        height: along ? root.height : root.way.y > 0 ? root.height - y : Math.max(0, root.origin.y - root.rim)
        clip: true
        visible: root.ready && root.out > 0
        DecorationLayer {
            x: root.origin.x - parent.x + decorationBaker.bounds.x - root.way.x * root.inside
            y: root.origin.y - parent.y + decorationBaker.bounds.y - root.way.y * root.inside
            width: decorationBaker.bounds.width
            height: decorationBaker.bounds.height
            baker: decorationBaker
            picture: "base"
        }
    }
    DecorationBaker {
        id: decorationBaker
        directory: Qt.resolvedUrl("..")
        decoration: root.possible ? root.decoration : ""
        path: root.possible ? ({ points: [{ x: 0, y: 0 }, { x: root.way.x * root.reach, y: root.way.y * root.reach }],
                                 closed: false }) : null
        halfWidth: root.halfWidth
        iconPlaces: []
        choices: Object.assign({}, root.choices, {
            hiltButtons: root.icons.map(icon => ({ icon: icon, button: true })) })
        animated: false
        ends: 0
        scale: root.Window.window ? root.Window.window.devicePixelRatio : Screen.devicePixelRatio
    }
}
