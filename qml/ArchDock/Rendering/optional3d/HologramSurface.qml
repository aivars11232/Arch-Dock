import QtQuick
import QtQuick3D

// An icon's picture drawn as a hologram (hologram-surface.frag), on its thin
// card: see-through and added to the light behind it, its rim and its
// picture's edges brighter, crossed by drifting scan lines, blinking now and
// then. The colours and `own` are HologramLook's.
CustomMaterial {
    // Taken from an item, as every icon's is (hologram-surface.vert).
    property TextureInput picture: TextureInput {}
    property color outlineColour: "#ffffff"
    property color inlineColour: "#e6fdff"
    property color volumeColour: "#5aeaff"
    property vector4d own: Qt.vector4d(0, 0, 0, 0)
    property real time: 0
    property real flicker: 0
    property real seed: 0
    // The scan lines' spacing in the view's pixels, and how bright it is:
    // past 1 the view's glow spreads its light round it.
    property real lineSpacing: 2.2
    // How many of those lie where one does on a display that is not scaled.
    property real finerPixels: 1
    property real brightness: 1.3

    shadingMode: CustomMaterial.Unshaded
    depthDrawMode: Material.NeverDepthDraw
    sourceBlend: CustomMaterial.One
    destinationBlend: CustomMaterial.OneMinusSrcAlpha
    sourceAlphaBlend: CustomMaterial.One
    destinationAlphaBlend: CustomMaterial.OneMinusSrcAlpha
    vertexShader: "hologram-surface.vert"
    fragmentShader: "hologram-surface.frag"
}
