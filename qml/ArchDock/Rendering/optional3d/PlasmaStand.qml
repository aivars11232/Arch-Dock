import QtQuick
import QtQuick3D

// A stand of a panel whose decoration is plasma (plasma-stand.frag): a disc of
// dark glass, as a plasma lamp's, the same threads of current running from its
// middle to its rim.
CustomMaterial {
    property color plasmaColour: "#2e8dff"
    property color plasmaCore: "#f2fbff"
    property real time: 0
    // How far ahead of that clock this disc is, so that its threads are not
    // the next one's.
    property real threadSeed: 0
    property real level: 1
    property real emissionScale: 1
    // The panel's own glow, and every colour in turn, as on its column
    // (PlasmaColumn).
    property real halo: 0
    property real rainbow: 0
    // How far the stand reaches from its middle, in its own units, and its
    // spin now (radians), under which the threads hold still.
    property real standReach: 1
    property real standTurn: 0
    // Whether it mirrors the lamps (Icons > Appearance > Reflections), 1 or 0.
    property real reflections: 1

    // The random numbers its threads wander by (plasma-column.frag).
    property TextureInput noiseMap: TextureInput {
        texture: Texture {
            source: "plasma-noise.png"
            generateMipmaps: false
            mipFilter: Texture.None
        }
    }

    shadingMode: CustomMaterial.Shaded
    cullMode: Material.BackFaceCulling
    vertexShader: "plasma-stand.vert"
    fragmentShader: "plasma-stand.frag"
}
