import QtQuick
import QtQuick3D

// A platform or a stand in a look that a PrincipledMaterial draws
// (IconStyle3D's), drawn as light with the look's texture, relief, vertex
// colours and glowing parts (LookMaterial).
LookMaterial {
    // What IconStyle3D is given: the look's values, its texture and its relief
    // map, taken from items as they are drawn.
    property var values: ({})
    property Texture surface: null
    property Texture surfaceNormal: null
    property bool vertexColoured: false
    property real emissionScale: 1

    property TextureInput surfaceMap: TextureInput { texture: surface; enabled: surface !== null }
    property TextureInput reliefMap: TextureInput { texture: surfaceNormal; enabled: surfaceNormal !== null }
    property real textured: surface !== null ? 1 : 0
    property real reliefStrength: surfaceNormal === null ? 0
        : Math.max(0, Math.min(1, Number(values.normalStrength === undefined ? 1 : values.normalStrength)))
    property real repeatU: surface ? surface.scaleU : 1
    property real shiftU: surface ? surface.positionU : 0
    property real coloured: vertexColoured && values.vertexColours !== false ? 1 : 0
    property color baseColour: coloured > 0 ? "#ffffff" : values.baseColor || "#ffffff"
    property color emission: values.emissiveColor || "#000000"
    property real emissionStrength: Math.max(0, Math.min(2, Number(values.emissiveStrength || 0) * emissionScale))
    property real emissionTextured: values.emissiveThroughTexture === true ? textured : 0
    property real metal: Math.max(0, Math.min(1, Number(values.metalness || 0)))
    property real rough: Math.max(0, Math.min(1, Number(values.roughness || 0)))
    property real clearness: Math.max(0, Math.min(1, Number(values.opacity === undefined ? 1 : values.opacity)))
    property real mirrored: Math.max(0, Math.min(1, Number(values.specular === undefined ? 1 : values.specular)))

    vertexShader: "hologram-look.vert"
    fragmentShader: "hologram-look.frag"
}
