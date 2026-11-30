import QtQuick
import QtQuick.Controls as QQC2
import Qt5Compat.GraphicalEffects
import org.kde.kirigami as Kirigami

// Words standing over the desktop (an opened folder's names and notices, the
// hint under a 3D panel being turned): white letters with a soft black shadow
// under them, as the names under the desktop's own icons are drawn. This is
// Plasma's desktop label's method (ShadowedLabel in Plasma's extras: the same
// shadow, and a dark backing where the drawing has no effects), made here
// because this module stays apart from Plasma. Not a hard outline round each
// letter, which makes small letters look blotted.
//
// The label is drawn through its shadow's picture, so it should stand on
// whole pixels to keep its letters sharp.
QQC2.Label {
    id: root

    // Whether the shadow (or, without effects, the dark backing) is drawn.
    property bool renderShadow: true

    elide: Text.ElideRight
    wrapMode: Text.Wrap
    textFormat: Text.PlainText
    color: "white"

    layer.enabled: renderShadow && GraphicsInfo.api !== GraphicsInfo.Software
    layer.effect: DropShadow {
        horizontalOffset: 1
        verticalOffset: 1
        radius: 4.0
        samples: radius * 2 + 1
        spread: 0.35
        color: "black"
    }

    // Where the drawing has no effects, a dark backing in the shadow's place.
    Rectangle {
        anchors.fill: parent
        anchors.margins: -Kirigami.Units.smallSpacing
        color: "black"
        radius: Kirigami.Units.smallSpacing
        opacity: 0.45
        z: -1
        visible: root.renderShadow && GraphicsInfo.api === GraphicsInfo.Software
    }
}
