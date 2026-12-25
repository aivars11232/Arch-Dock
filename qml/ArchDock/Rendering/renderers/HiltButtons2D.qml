import QtQuick
import QtQuick.Window
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// The buttons of a bar's power widget, come out of the one that stands on a
// blade of light's hilt, or on any other panel decoration: pieces like that
// one, joined to it and to each other, in a line `way`, lit as it is
// (DecorationScene.buttonsOut). They slide out of it, the last of them first,
// and back in; a wand's light makes them where they are, one after another.
Item {
    id: root
    objectName: "hilt-buttons"

    // The decoration, with the viewer's colours, its band's half width in the
    // bar and how large its button is there (PanelScene.barLauncherPlace,
    // `look`; a blade's hilt has a size of its own for them).
    property string decoration: ""
    property var choices: ({})
    property real halfWidth: 20
    property real buttonSize: 0
    // Whether they hold to the one they come out of.
    property bool joined: true
    // Their icons, the first next to the hilt, {icon, button} each (`button`:
    // not a launcher's), and the way they come out.
    property var icons: []
    property var way: ({ x: 0, y: -1 })
    // The middle of the hilt's button in this item.
    property point origin: Qt.point(0, 0)
    // How far they are out, 0 to 1, and from where when some are already (a
    // wand's light: how far along the line it has come).
    property real out: 1
    property real outFrom: 0

    readonly property var entry: decoration.length ? DecorationCatalogue.decoration(decoration) : null
    readonly property bool blade: entry !== null && Boolean(entry.hilt && entry.hilt.launcher)
    readonly property bool conjured: entry !== null && !blade && DecorationScene.conjuresButtons(entry)
    readonly property bool possible: entry !== null && (blade || buttonSize > 0) && icons.length > 0
    // How large each is, how far apart their middles are, and how far the last
    // reaches from the hilt's.
    readonly property real size: !possible ? 0 : blade ? Number(entry.hilt.launcher.size) * halfWidth : buttonSize
    readonly property real radius: possible ? size / 2 / halfWidth : 0
    readonly property real step: possible ? DecorationScene.buttonStep(entry, radius, way.y !== 0) * halfWidth : 0
    readonly property real reach: icons.length * step + size / 2
    // Where they start to be seen: at the rim of the hilt's.
    readonly property real rim: size / 2 - 1
    readonly property bool ready: possible && decorationBaker.frames > 0 && decorationBaker.error.length === 0
    // Whether all of them are drawn, one having been added to those there are.
    readonly property bool allDrawn: ready && !decorationBaker.busy
    // How far one is from its place while they slide out or in.
    readonly property real inside: conjured ? 0 : (1 - out) * (reach - rim)
    // How far from the rim a wand's light has come.
    readonly property real past: size * 0.35
    readonly property real lightAt: outFrom + out * (reach - rim + past - outFrom)
    readonly property color lightColour: entry && entry.contour.colours ? entry.contour.colours.light || "#ffe6a8" : "#ffe6a8"
    // The middle of one of them, out.
    function middleOf(index) {
        const far = (index + 1) * step
        return Qt.point(origin.x + way.x * far, origin.y + way.y * far)
    }
    property alias baker: decorationBaker

    Item {
        // What is past the hilt's rim, whatever shadow they throw beside them.
        readonly property bool along: root.way.x !== 0
        readonly property real seen: root.conjured ? root.lightAt : Infinity
        x: !along ? 0 : root.way.x > 0 ? root.origin.x + root.rim : Math.max(0, root.origin.x - root.rim - seen)
        y: along ? 0 : root.way.y > 0 ? root.origin.y + root.rim : Math.max(0, root.origin.y - root.rim - seen)
        width: !along ? root.width : root.way.x > 0 ? Math.min(seen, root.width - x) : Math.max(0, root.origin.x - root.rim - x)
        height: along ? root.height : root.way.y > 0 ? Math.min(seen, root.height - y) : Math.max(0, root.origin.y - root.rim - y)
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
        Repeater {
            model: root.blade ? [] : decorationBaker.layers
            DecorationLayer {
                required property string modelData
                x: root.origin.x - parent.x + decorationBaker.bounds.x - root.way.x * root.inside
                y: root.origin.y - parent.y + decorationBaker.bounds.y - root.way.y * root.inside
                width: decorationBaker.bounds.width
                height: decorationBaker.bounds.height
                baker: decorationBaker
                picture: modelData
            }
        }
    }
    // The wand's light on its way, sparks round it.
    Item {
        visible: root.conjured && root.ready && root.out > 0 && root.out < 1
        opacity: Math.min(1, 6 * root.out, 4 * (1 - root.out))
        x: root.origin.x + root.way.x * (root.rim + root.lightAt)
        y: root.origin.y + root.way.y * (root.rim + root.lightAt)
        Repeater {
            model: [1.5, 0.95, 0.5]
            Rectangle {
                required property real modelData
                required property int index
                width: root.size * modelData
                height: width
                radius: width / 2
                x: -width / 2
                y: -height / 2
                color: index === 2 ? "#fffdf2" : root.lightColour
                opacity: [0.16, 0.3, 0.9][index]
            }
        }
        Repeater {
            model: 7
            Rectangle {
                required property int index
                // Each flies its own way and goes out.
                readonly property real own: (root.out * 3 + index * 0.37) % 1
                readonly property real angle: index * 2.4 + 1.3
                width: Math.max(1, root.size * 0.11 * (1 - own))
                height: width
                radius: width / 2
                x: Math.cos(angle) * root.size * (0.2 + 0.75 * own) - width / 2
                y: Math.sin(angle) * root.size * (0.2 + 0.75 * own) - height / 2
                color: "#fffdf2"
                opacity: 1 - own
            }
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
            hiltButtons: root.icons, hiltRadius: root.radius, hiltApart: !root.joined, down: root.way.y !== 0 })
        animated: false
        ends: 0
        scale: root.Window.window ? root.Window.window.devicePixelRatio : Screen.devicePixelRatio
    }
}
