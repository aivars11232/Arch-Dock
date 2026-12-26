import QtQuick
import QtQuick3D

// The surface of a panel, its decoration or its stands, which can also be
// drawn as light: a hologram keeps its look's colours, pattern, relief and
// motion. Its shader works the surface out as it always does and gives what
// comes out to `asLight` (as-light.glsl): see-through, its rim and its
// pattern's edges brighter, crossed by drifting scan lines, blinking now and
// then, as hologram-surface.frag draws an icon.
CustomMaterial {
    // The light it is drawn as: a hologram's colours, time and glow. Without
    // one the surface is solid.
    property LookLight light: null
    property real hologram: light ? 1 : 0
    property color lightOutline: light ? light.outlineColour : "#ffffff"
    property color lightInline: light ? light.inlineColour : "#ffffff"
    property color lightVolume: light ? light.volumeColour : "#ffffff"
    property color lightGlow: light ? light.glowColour : "#ffffff"
    property color lightOwnColour: light ? light.ownColour : "#ffffff"
    property vector4d lightOwn: light ? light.own : Qt.vector4d(1, 1, 1, 1)
    property real lightGlowStrength: light ? light.glowStrength : 0
    property real lightTime: light ? light.time : 0
    property real lightFlicker: light ? light.flicker : 0
    property real lightSeed: light ? light.seed : 0
    property real lightSpacing: light ? light.lineSpacing : 2.2
    property real lightFinerPixels: light ? light.finerPixels : 1
    property real lightBrightness: light ? light.brightness : 1
    // How much of what lies behind it the light hides: its colours stay as
    // strong as the look's on any desktop.
    property real lightCover: 0.84
    // Whether what stands behind it still shows through its light, nearer
    // parts of itself too (a platform's); otherwise it hides that much more.
    property bool lightShowsBehind: false

    shadingMode: CustomMaterial.Shaded
    cullMode: Material.BackFaceCulling
    depthDrawMode: !light ? Material.OpaqueOnlyDepthDraw
        : lightShowsBehind ? Material.NeverDepthDraw : Material.AlwaysDepthDraw
    sourceBlend: light ? CustomMaterial.One : CustomMaterial.NoBlend
    destinationBlend: light ? CustomMaterial.OneMinusSrcAlpha : CustomMaterial.NoBlend
    sourceAlphaBlend: light ? CustomMaterial.One : CustomMaterial.NoBlend
    destinationAlphaBlend: light ? CustomMaterial.OneMinusSrcAlpha : CustomMaterial.NoBlend
}
