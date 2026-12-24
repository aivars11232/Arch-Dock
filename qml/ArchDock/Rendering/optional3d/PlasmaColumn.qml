import QtQuick
import QtQuick3D

// A decoration's blade of plasma in a 3D scene (plasma-column.frag): a round
// column of hot gas (DecorationSolid with part "plasma"), its threads of
// current white hot, wandering and flickering, in a glow of the plasma's own
// colour, the cooler gas between them see-through.
CustomMaterial {
    // The gas's colour and that of its hottest threads.
    property color plasmaColour: "#2e8dff"
    property color plasmaCore: "#f2fbff"
    // How many of its radii long a closed column is, 0 for one with ends.
    property real columnRound: 0
    // Its motion's clock in seconds, how bright it is now (1 as lit), and how
    // bright lights are drawn.
    property real time: 0
    property real level: 1
    property real emissionScale: 1
    // The panel's own glow (Panels > Glow), 0 to 1: from threads seen one by
    // one to a light so bright that the view spreads it.
    property real halo: 0
    // Every colour in turn along it instead of its own, 1 or 0.
    property real rainbow: 0
    // The platform folded, and how much of the blades is still in their hilt,
    // as DecorationSurface has them.
    property real foldTurn: 0
    property vector4d bladeWay: Qt.vector4d(1, 0, 0, 0)
    property real bladesBack: 0

    // The random numbers its threads wander by (plasma-column.frag).
    property TextureInput noiseMap: TextureInput {
        texture: Texture {
            source: "plasma-noise.png"
            generateMipmaps: false
            mipFilter: Texture.None
        }
    }

    shadingMode: CustomMaterial.Unshaded
    depthDrawMode: Material.NeverDepthDraw
    cullMode: Material.BackFaceCulling
    sourceBlend: CustomMaterial.One
    destinationBlend: CustomMaterial.OneMinusSrcAlpha
    vertexShader: "plasma-column.vert"
    fragmentShader: "plasma-column.frag"
}
