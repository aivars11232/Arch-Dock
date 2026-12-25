import QtQuick
import QtQuick3D

// What a hologram icon on a 3D panel is seen against: the back of its own
// solid, nearly black (a holographic stand's: its front, PanelScene3D). Its
// light, which is added to what lies behind it, so keeps its colours on a
// bright desktop, and its glow, drawn after this and behind it, shines round
// it and not through it.
CustomMaterial {
    // How much of what lies behind the hologram it hides.
    property real shade: 0.85

    shadingMode: CustomMaterial.Unshaded
    depthDrawMode: Material.AlwaysDepthDraw
    cullMode: Material.FrontFaceCulling
    sourceBlend: CustomMaterial.SrcAlpha
    destinationBlend: CustomMaterial.OneMinusSrcAlpha
    sourceAlphaBlend: CustomMaterial.One
    destinationAlphaBlend: CustomMaterial.OneMinusSrcAlpha
    vertexShader: "hologram-inside.vert"
    fragmentShader: "hologram-inside.frag"
}
