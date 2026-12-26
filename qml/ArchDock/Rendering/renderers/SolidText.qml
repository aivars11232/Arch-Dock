import QtQuick

// What a layer of letters is drawn with to look solid (symbol.frag): `look` is
// as SymbolStyles.worn answers it, the item's middle line `middle` down it,
// and `letters` how large they are.
Item {
    id: root

    property var source: null
    // (For the SymbolDresser, which leaves it alone.)
    readonly property bool symbolMade: true
    property var look: null
    property real letters: 16
    property real middle: height / 2
    // How far past the item its shadow and its light may reach.
    property real around: 6
    readonly property real density: Screen.devicePixelRatio

    ShaderEffect {
        anchors.fill: parent
        anchors.margins: -root.around
        visible: root.look !== null
        readonly property var source: root.source
        readonly property var look: root.look || ({})
        function four(colour, strength) {
            const own = Qt.color(colour || "#ffffff")
            return Qt.vector4d(own.r, own.g, own.b, strength)
        }
        readonly property vector4d upper: four(look.upper, 1)
        readonly property vector4d lower: four(look.lower, 1)
        readonly property vector4d shadow: four(look.shadowColour, Number(look.shadow || 0))
        readonly property vector4d glow: four(look.glowColour, Number(look.glow || 0))
        readonly property vector2d size: Qt.vector2d(width, height)
        readonly property vector2d one: Qt.vector2d(1 / Math.max(1, width), 1 / Math.max(1, height))
        readonly property real top2: root.around + root.middle - 0.38 * root.letters
        readonly property real foot2: root.around + root.middle + 0.38 * root.letters
        readonly property real unit: root.letters / 24
        readonly property real fine: 1 / root.density
        readonly property real bevel: Number(look.bevel || 0)
        readonly property real rim: Number(look.rim || 0)
        readonly property real shade: Number(look.shade || 0)
        readonly property real back: Number(look.back || 0)
        readonly property real shine: Number(look.shine || 0)
        readonly property real sharp: Number(look.sharp || 26)
        readonly property real drop: Number(look.drop || 1)
        readonly property real clear: Number(look.clear || 0)
        readonly property real metal: Number(look.metal || 0)
        readonly property real film: Number(look.film || 0)
        fragmentShader: Qt.resolvedUrl("../shaders/symbol.frag.qsb")
    }
}
