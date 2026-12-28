import QtQuick
import QtQuick.Window
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// The buttons of a bar's power widget, come out of the one that stands on a
// blade of light's hilt, or on any other panel decoration: pieces like that
// one, joined to it and to each other, in a line `way`, lit as it is
// (DecorationScene.buttonsOut). They slide out of it, the last of them first,
// and back in, a wand's light making them where they are, one after another;
// or as the viewer has chosen (`motion.opening`).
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
    // Glass like a bar's bubbles, for those of a look with no such pieces
    // (PanelScene.barRowLook, `glass`; null for none).
    property var glass: null
    // Whether they hold to the one they come out of.
    property bool joined: true
    // The scroll of the look that runs over that one (DecorationScene.buttonPlaces,
    // `scroll`, and `s`, how far in from the panel's end that one is, and
    // `toEnd`, how far it is from that one to the bar's; null for none), which
    // grows taller with them (GrowingScroll); and how far from that one's
    // middle the bar's window reaches, which draws it that far, and what joins
    // them to that one.
    property var scrollOver: null
    property real barEdge: 0
    readonly property var scrollChoice: {
        if (!scrollOver || !joined || !possible) return null
        const sign = scrollOver.at === "end" ? 1 : -1
        // (By whole pixels, for it to start just as it is on the panel.)
        return Object.assign({ sign: sign, side: sign * (way.y !== 0 ? way.y : -way.x),
                               taller: Math.round(icons.length * step * pixels) / pixels / halfWidth }, scrollOver)
    }
    readonly property var scroll: scrollChoice ? DecorationScene.buttonScroll(entry, scrollChoice) : null
    // How far its upper end still is from where it is with all of them out.
    readonly property real scrollToGo: {
        if (!scroll) return 0
        const share = opening === "each" || opening === "roll" ? Math.min(1, out * turns) : out
        return scroll.taller * halfWidth * (opening === "" ? 1 - out : Math.pow(1 - share, 3))
    }
    // Their icons, the first next to the hilt, {icon, button} each (`button`:
    // not a launcher's), and the way they come out.
    property var icons: []
    property var way: ({ x: 0, y: -1 })
    // Which way one the pointer is on rises: theirs, or out of the bar where
    // they stand on it (PanelScene's on a skin).
    property var rises: way
    // The middle of the hilt's button in this item.
    property point origin: Qt.point(0, 0)
    // How far on from there it is in the bar, where they are smaller than that
    // one and start at its rim all the same.
    property real rimmed: 0
    // The part of a pixel by which that is off a whole one: they are drawn that
    // far off too, and so lie on the screen's pixels as the panel's own do.
    property point phase: Qt.point(0, 0)
    readonly property point corner: Qt.point(origin.x - phase.x, origin.y - phase.y)
    // How many of the screen's pixels one of theirs is.
    readonly property real pixels: Window.window ? Window.window.devicePixelRatio : Screen.devicePixelRatio
    // How far they are out, 0 to 1, and from where when some are already (a
    // wand's light: how far along the line it has come).
    property real out: 1
    property real outFrom: 0
    // How they move: { hover, click, pace } as ButtonPictures has them, and
    // `opening`, the way they come out: "" as the look does it, or one of
    // "each", "pop", "roll" and "fade"; which one the pointer is on, and which
    // is pressed (-1: none); how many stay out while others follow them.
    property var motion: null
    property int pointed: -1
    property int pressed: -1
    property int already: 0
    // What draws them as light, on a holographic panel (null on any other).
    property Component hologram: null
    // How bright a group of lights is on the panel now (PanelDecoration2D,
    // `ownLevels`), for theirs to go with those of the one they come out of,
    // `piece`, and their scroll with what is left of it there; null where they
    // do not.
    property var levels: null
    property int piece: 0
    function levelOf(group) {
        const own = !blade && levels ? levels(piece, group) : [blade ? 0 : 1, 0]
        return own[0] + own[1]
    }
    function scrollLevels(group) { return levels ? levels(-1, group) : [1, 0] }
    // Seen through as one, not one part of it through another. (Drawn in
    // software, without shaders, they keep their own colours.)
    layer.enabled: (hologram !== null || opacity < 1) && out > 0
    layer.smooth: true
    layer.effect: GraphicsInfo.api !== GraphicsInfo.Software ? hologram : null

    readonly property var entry: decoration.length ? DecorationCatalogue.decoration(decoration) : null
    readonly property bool blade: entry !== null && Boolean(entry.hilt && entry.hilt.launcher)
    // (Those that come out of another are held together, and do not swing.)
    readonly property bool hangs: !joined && entry !== null && ButtonSlides.natureOf(entry) === "hung"
    readonly property string opening: motion && ["each", "pop", "roll", "fade"].includes(String(motion.opening)) ? String(motion.opening) : ""
    readonly property bool conjured: opening === "" && entry !== null && !blade && DecorationScene.conjuresButtons(entry)
    readonly property bool possible: (entry !== null || glass !== null) && (blade || buttonSize > 0) && icons.length > 0
    // How large each is, how far apart their middles are, and how far the last
    // reaches from the hilt's.
    readonly property real size: !possible ? 0 : blade ? Number(entry.hilt.launcher.size) * halfWidth : buttonSize
    readonly property real radius: possible ? size / 2 / halfWidth : 0
    readonly property real step: glass && possible ? size + glassGap : possible ? DecorationScene.buttonStep(entry, radius, way.y !== 0) * halfWidth : 0
    readonly property real reach: icons.length * step + size / 2
    // How far from one to the next where the hilt's is so large.
    readonly property real glassGap: 4
    function stepOf(halfWidth, buttonSize) {
        if (glass)
            return buttonSize + glassGap
        const own = blade ? Number(entry.hilt.launcher.size) * halfWidth : buttonSize
        return entry && own > 0 && halfWidth > 0 ? DecorationScene.buttonStep(entry, own / 2 / halfWidth, way.y !== 0) * halfWidth : 0
    }
    // How far all that is drawn goes beside their line, and past the last.
    readonly property real beside: scroll ? Math.max(size / 2, scroll.beside * halfWidth) : size / 2
    readonly property real beyond: scroll ? Math.max(0, scroll.past * halfWidth - reach) : 0
    // Where they start to be seen: at the rim of the hilt's. What joins them to
    // it starts at its edge there, which on a shield or a leaf is nearer its
    // middle (`edge`); no nearer than `least`, where a window for them starts.
    readonly property real rim: size / 2 - 1
    readonly property real least: Math.min(rim, Math.floor(size * 0.3))
    readonly property real edge: {
        const first = ready && !blade && !glass ? decorationBaker.buttonPictures[0] : null
        if (!first || !first.rims) return rim
        const own = way.x > 0 ? first.rims.right : way.x < 0 ? first.rims.left : way.y > 0 ? first.rims.down : first.rims.up
        return own > 0 ? Math.max(least, Math.min(rim, own - 0.5)) : rim
    }
    // What joins them runs under the hilt's in the bar's window (ButtonNecks),
    // where that reaches past it, as far as that does, but not under the first
    // of them: seen through, that would show it. (Whole pixels short of that.)
    readonly property bool necksUnder: !blade && !glass && barEdge > rim
    readonly property real necksFrom: {
        if (!necksUnder) return edge
        const first = ready ? decorationBaker.buttonPictures[0] : null, own = first ? first.rims : null
        const back = !own ? 0 : way.x > 0 ? own.left : way.x < 0 ? own.right : way.y > 0 ? own.up : own.down
        const over = barEdge - (step - (back > 0 ? back : size / 2) - 2)
        return over <= 0 ? barEdge : Math.max(edge, barEdge - Math.ceil(over * pixels) / pixels)
    }
    readonly property bool ready: glass ? possible : possible && decorationBaker.frames > 0 && decorationBaker.error.length === 0
    // Whether all of them are drawn, one having been added to those there are.
    readonly property bool allDrawn: ready && !decorationBaker.busy
    // How far one is from its place while they slide out or in.
    readonly property real inside: conjured || opening !== "" ? 0 : (1 - out) * (reach - rim)
    // Where one is on its way, each a little after another: { x, y, scale,
    // turn, opacity } of its own.
    readonly property real lag: 0.25
    // How much longer all of them take than one alone.
    readonly property real turns: 1 + Math.max(0, icons.length - already - 1) * lag
    function standing(index) {
        const last = opening === "each" || opening === "roll"
        const turn = last ? icons.length - 1 - index : index - already
        const share = index < already ? 1
            : Math.max(0, Math.min(1, out * turns - turn * lag))
        const smooth = 1 - Math.pow(1 - share, 3)
        const along = opening === "each" || opening === "roll" ? -(1 - smooth) * (index + 1) * step
            : opening === "fade" ? -(1 - smooth) * 0.4 * step : -inside
        // A little too large before it is as large as it is.
        const popped = share <= 0 ? 0 : 1 + 2.4 * Math.pow(share - 1, 3) + 1.4 * Math.pow(share - 1, 2)
        return ({ x: way.x * along, y: way.y * along, scale: opening === "pop" ? popped : 1,
                  turn: opening === "roll" && size > 0 ? along / (size / 2) * 180 / Math.PI : 0,
                  opacity: opening === "fade" ? smooth : 1 })
    }
    // Whether one is drawn where it is to be, or nearly.
    function arrived(index) {
        if (index < already || out >= 1) return true
        if (conjured) return out > 0.6 || (index + 0.5) * step < lightAt
        const at = standing(index)
        return Math.abs(at.x) + Math.abs(at.y) < 0.3 * step && at.scale > 0.6 && at.opacity > 0.6
    }
    // How far from the rim a wand's light has come.
    readonly property real past: size * 0.35
    readonly property real lightAt: outFrom + out * (reach - rim + past - outFrom)
    readonly property color lightColour: DecorationScene.recolourLight(
        entry && entry.contour.colours && entry.contour.colours.light || "#ffe6a8", choices ? choices.light : "")
    // The middle of one of them, out.
    function middleOf(index) {
        const far = (index + 1) * step
        return Qt.point(origin.x + way.x * far, origin.y + way.y * far)
    }
    property alias baker: decorationBaker
    // The colours the look gives them itself, for a window to show.
    function designedColours(decoration, choices) {
        const made = DecorationScene.buttonSurfaces(decoration, choices) || ({})
        return { button: made.button ? decorationBaker.colourOf(made.button) : "#808080",
                 symbol: made.symbol ? decorationBaker.colourOf(made.symbol) : "#ffffff" }
    }

    GrowingScroll {
        anchors.fill: parent
        buttons: root
        origin: root.origin
        from: root.barEdge
        levels: root.scrollLevels
        visible: own !== null && root.out > 0
    }
    ButtonNecks {
        buttons: root.glass ? null : root
        origin: root.origin
        from: root.necksFrom
    }
    Item {
        // What is past the hilt's rim, whatever shadow they throw beside them.
        readonly property bool along: root.way.x !== 0
        readonly property real seen: root.conjured ? root.lightAt : Infinity
        x: !along ? 0 : root.way.x > 0 ? root.origin.x + root.rim : Math.max(0, root.origin.x - root.rim - seen)
        y: along ? 0 : root.way.y > 0 ? root.origin.y + root.rim : Math.max(0, root.origin.y - root.rim - seen)
        width: !along ? root.width : root.way.x > 0 ? Math.min(seen, root.width - x) : Math.max(0, root.origin.x - root.rim - x)
        height: along ? root.height : root.way.y > 0 ? Math.min(seen, root.height - y) : Math.max(0, root.origin.y - root.rim - y)
        visible: root.ready && root.out > 0
        Item {
            id: pieces
            anchors.fill: parent
            // (Out, one may grow over the hilt's.)
            clip: root.out < 1 || root.conjured
            Loader {
                active: root.glass !== null
                sourceComponent: GlassButtons { buttons: root; room: pieces.parent }
            }
            ButtonPictures {
                count: root.icons.length
                x: root.corner.x - pieces.parent.x + decorationBaker.bounds.x
                y: root.corner.y - pieces.parent.y + decorationBaker.bounds.y
                width: decorationBaker.bounds.width
                height: decorationBaker.bounds.height
                baker: decorationBaker
                motion: root.motion
                hangs: root.hangs
                pointed: root.pointed
                pressed: root.pressed
                size: root.size
                room: Qt.rect(-root.corner.x, -root.corner.y, root.width, root.height)
                way: root.rises
                lightColour: root.lightColour
                level: root.levelOf
                standing: root.standing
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
        path: root.possible ? ({ points: [{ x: root.phase.x, y: root.phase.y },
                                          { x: root.phase.x + root.way.x * root.reach, y: root.phase.y + root.way.y * root.reach }],
                                 closed: false }) : null
        halfWidth: root.halfWidth
        iconPlaces: []
        choices: Object.assign({}, root.choices, {
            hiltButtons: root.icons, hiltRadius: root.radius, hiltScroll: root.scrollChoice, hiltApart: !root.joined, down: root.way.y !== 0 })
        animated: false
        ends: 0
        // The halo of a scroll goes out where the bar ends, as on the panel.
        clip: {
            const own = root.scrollChoice, far = 100000, to = own ? Number(own.toEnd || 0) : 0
            if (!(to > 0)) return undefined
            const from = own.at === "end" ? -far : -to, fade = DecorationReach.barMargin * 0.75
            return root.way.y !== 0 ? ({ x: root.phase.x + from, y: -far, width: far + to, height: 2 * far, fade: fade })
                                    : ({ x: -far, y: root.phase.y + from, width: 2 * far, height: far + to, fade: fade })
        }
        scale: root.pixels
        finer: true
    }
}
