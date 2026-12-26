import QtQuick
import "../WidgetGlass.js" as Glass

// The bubbles of glass under a bar's clock, tray and other widgets. They lie
// over the panel's look and show it through them, bent at their rim and
// blurred as their kind has it. One picture of the look under all of them is
// kept, drawn anew only when the look itself moves.
Item {
    id: root

    // What lies under the glass, drawn at this item's own place and size, and
    // null while no picture may be taken of it.
    property Item look: null
    // Where each bubble lies on this item ({ x, y, width, height }).
    property var places: []
    // What the glass is like (WidgetGlass.js: `made`), its corners (`outline`
    // there: "round", "rounded", "square", "cut", or "panel" for those of the
    // look `worn`), and how bright its edge shines (0 to 1).
    property var glass: Glass.made(({}), null)
    property string shape: "round"
    property var worn: null
    property real shine: 0.6
    // Where a bubble with this place is now: { shift, tuck, seen }, how far
    // it is moved along the bar (`lengthwise`: down it), how much of its start
    // (below zero: of its end) is cut off, and how much it shows (0 to 1).
    property var ride: null
    property bool lengthwise: false
    readonly property var rides: places.map(place => ride ? ride(place) : { shift: 0, tuck: 0, seen: 1 })

    readonly property bool effects: GraphicsInfo.api !== GraphicsInfo.Software
    readonly property bool shown: visible && places.length > 0
    readonly property real density: Screen.devicePixelRatio
    // Room round each bubble: for its shadow, and for the picture its blur
    // looks at.
    readonly property int around: 6
    readonly property rect under: {
        if (!shown) return Qt.rect(0, 0, 0, 0)
        // (On their way they may be anywhere along it.)
        if (rides.some(own => own.shift !== 0)) return Qt.rect(0, 0, width, height)
        let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity
        for (const place of places) {
            left = Math.min(left, place.x)
            top = Math.min(top, place.y)
            right = Math.max(right, place.x + place.width)
            bottom = Math.max(bottom, place.y + place.height)
        }
        left = Math.floor(left - around)
        top = Math.floor(top - around)
        return Qt.rect(left, top, Math.ceil(right + around) - left, Math.ceil(bottom + around) - top)
    }

    ShaderEffectSource {
        id: picture
        visible: false
        width: root.under.width
        height: root.under.height
        sourceItem: root.effects && root.shown ? root.look : null
        sourceRect: root.under
        textureSize: Qt.size(Math.max(1, Math.ceil(width * root.density)), Math.max(1, Math.ceil(height * root.density)))
        mipmap: root.glass.blur > 1
        smooth: true
    }

    Repeater {
        model: root.shown ? root.places.length : 0
        Item {
            id: bubble
            required property int index
            readonly property var place: root.places[index] || ({ x: 0, y: 0, width: 0, height: 0 })
            readonly property real deep: Math.min(width, height)
            readonly property color tint: Qt.rgba(root.glass.veil.r, root.glass.veil.g, root.glass.veil.b, 1)
            readonly property var outline: Glass.outline(root.shape, deep, root.worn)
            objectName: "widget-glass-" + index
            readonly property var ride: root.rides[index] || ({ shift: 0, tuck: 0, seen: 1 })
            x: place.x + (root.lengthwise ? 0 : ride.shift)
            y: place.y + (root.lengthwise ? ride.shift : 0)
            width: place.width
            height: place.height
            opacity: ride.seen
            Item {
                id: shownPart
                readonly property real round: root.effects ? root.around : 0
                readonly property real before: bubble.ride.tuck > 0 ? bubble.ride.tuck : -round
                readonly property real cut: bubble.ride.tuck === 0 ? 0 : Math.abs(bubble.ride.tuck) + round
                x: root.lengthwise ? -round : before
                y: root.lengthwise ? before : -round
                width: Math.max(0, bubble.width + 2 * round - (root.lengthwise ? 0 : cut))
                height: Math.max(0, bubble.height + 2 * round - (root.lengthwise ? cut : 0))
                clip: cut > 0
                Loader {
                    x: -shownPart.x - shownPart.round
                    y: -shownPart.y - shownPart.round
                    width: bubble.width + 2 * shownPart.round
                    height: bubble.height + 2 * shownPart.round
                    sourceComponent: root.effects ? lens : plain
                }
            }
            Component {
                id: lens
                ShaderEffect {
                    readonly property var look: picture
                    readonly property vector4d veil: Qt.vector4d(root.glass.veil.r, root.glass.veil.g, root.glass.veil.b, root.glass.veil.a)
                    readonly property vector2d size: Qt.vector2d(width, height)
                    readonly property vector2d halfBox: Qt.vector2d(bubble.width / 2, bubble.height / 2)
                    readonly property vector2d one: Qt.vector2d(1 / Math.max(1, root.under.width), 1 / Math.max(1, root.under.height))
                    readonly property vector2d origin: Qt.vector2d((bubble.x - root.around - root.under.x) * one.x,
                                                                   (bubble.y - root.around - root.under.y) * one.y)
                    readonly property real corner: bubble.outline.corner
                    readonly property real form: bubble.outline.form
                    readonly property real blurs: root.glass.blur * Math.max(0.6, Math.min(2.5, bubble.deep / 40))
                    readonly property real bend: root.glass.bend
                    readonly property real shine: root.shine
                    readonly property real fine: 1 / root.density
                    readonly property real shade: 0.3
                    readonly property vector4d lamp: Qt.vector4d(root.glass.rim.r, root.glass.rim.g, root.glass.rim.b, root.glass.rim.a)
                    readonly property real glow: root.glass.glow * root.shine
                    readonly property real mark: root.glass.mark
                    readonly property vector4d trim: Qt.vector4d(root.glass.trim.r, root.glass.trim.g, root.glass.trim.b, 1)
                    fragmentShader: Qt.resolvedUrl("../shaders/glass.frag.qsb")
                }
            }
            // Without effects: the veil and the edge alone.
            Component {
                id: plain
                Rectangle {
                    radius: bubble.outline.form === 0 ? bubble.outline.corner : 3
                    color: Qt.alpha(bubble.tint, Math.max(0.35, root.glass.veil.a))
                    border.width: 1
                    border.color: Qt.rgba(root.glass.rim.r, root.glass.rim.g, root.glass.rim.b, 0.6 * root.shine)
                }
            }
        }
    }
}
