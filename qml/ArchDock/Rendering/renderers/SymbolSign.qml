import QtQuick
import "../SymbolStyles.js" as Styles

// One symbol of a symbol style: the letter its font has for it, over a fainter
// one for what is not lit of it (the rest of a Wi-Fi's arcs, a battery's empty
// part).
Item {
    id: root

    property string symbol: ""
    property string family: ""
    // As SymbolStyles.worn answers it.
    property var look: null
    property real letters: 22

    readonly property var codes: Styles.codes(symbol)
    readonly property int around: 6
    readonly property real density: Screen.devicePixelRatio

    width: letters
    height: letters

    component Part: Text {
        anchors.centerIn: parent
        width: root.letters
        height: root.letters
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        font.family: root.family
        font.pixelSize: Math.max(1, root.letters)
        renderType: Text.QtRendering
        color: "white"
        layer.enabled: visible && root.look !== null
        layer.smooth: true
        layer.sourceRect: Qt.rect(-root.around, -root.around, width + 2 * root.around, height + 2 * root.around)
        layer.textureSize: Styles.fineness(width + 2 * root.around, height + 2 * root.around, root.density)
        layer.effect: SolidText {
            look: root.look
            letters: root.letters
            around: root.around
        }
    }
    Part {
        visible: root.codes.faint.length > 0
        text: root.codes.faint
        opacity: root.look ? root.look.faint : 0.34
    }
    Part {
        visible: root.codes.front.length > 0
        text: root.codes.front
    }
}
