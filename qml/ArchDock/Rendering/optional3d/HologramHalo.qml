import QtQuick
import QtQuick3D

// A 3D hologram's glow. Where no view spreads light round it (a flat panel's
// icon, in its own small view): its solid a little larger, seen only from
// inside, its light added, strongest straight behind the solid and fading out
// toward its own edge (hologram-halo.frag), so the glow lies round the
// solid's shape from every side. In a 3D panel, whose view spreads what is
// brighter than white, a `light` past white, laid evenly (`gathering` 0) on a
// holographic platform's rim and on the shell round a holographic stand.
CustomMaterial {
    property color glowColour: "#22d9ff"
    property real strength: 1
    property vector3d light: Qt.vector3d(1, 1, 1)
    property real gathering: 2.5
    // How far behind its place it is drawn, as a share of its way to the eye.
    property real behind: 0

    shadingMode: CustomMaterial.Unshaded
    depthDrawMode: Material.NeverDepthDraw
    cullMode: Material.FrontFaceCulling
    sourceBlend: CustomMaterial.One
    destinationBlend: CustomMaterial.One
    vertexShader: "hologram-halo.vert"
    fragmentShader: "hologram-halo.frag"
}
