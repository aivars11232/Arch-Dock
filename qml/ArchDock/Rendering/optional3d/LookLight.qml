import QtQuick

// The light a holographic panel or stand is drawn as: HologramLook's colours,
// which of them are its look's own instead (`own`: outline, inline, volume,
// glow), its clock, flicker and brightness. Every surface of it wears the
// same (LookMaterial).
QtObject {
    property color outlineColour: "#ffffff"
    property color inlineColour: "#e6fdff"
    property color volumeColour: "#5aeaff"
    property color glowColour: "#22d9ff"
    property vector4d own: Qt.vector4d(1, 1, 1, 1)
    // The colour of its glow where that is its own, and of the light of what
    // is too dark to show a colour.
    property color ownColour: "#9fb8c8"
    // How bright its rim glows, so bright that the view spreads it round what
    // is drawn; 0 where a shell of its own glows round it.
    property real glowStrength: 0
    property real time: 0
    property real flicker: 0
    property real seed: 0
    // The scan lines' spacing in the view's pixels, and how many of those lie
    // where one does on a display that is not scaled.
    property real lineSpacing: 2.2
    property real finerPixels: 1
    property real brightness: 1
}
