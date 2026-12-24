import QtQuick
import QtQuick3D
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// A panel's decoration worn by its stands (a stand's Look "Same as the panel"
// on a panel wearing one): one short straight piece of it, worked out once
// for all the stands as the panel's own band is (DecorationBaker's relief
// maps: its colours, metal, relief and lights), as large on a stand as on the
// panel unless the stand is wider than the band, when it is drawn smaller to
// fit. Each stand wears it through `material` (decoration-stand.vert with the
// panel's decoration-surface.frag): laid on the stand from above along the
// panel's band, its relief standing out of the stand's top, its lights as
// bright as the panel decoration's are now (`panelDecoration`), so they
// pulse with them. It draws nothing itself.
Node {
    id: root

    // The panel's decoration and the viewer's colours.
    property string decoration: ""
    property var choices: ({})
    // The panel band's half width (scene pixels); the stands' scene pixels
    // per unit of their shape, their widest reach and their top's height in
    // those units, and how much deeper than wide they are drawn.
    property real halfWidth: 30
    property real standUnit: 20
    property real standReach: 1
    property real topHeight: 0.16
    property real depthRatio: 1
    // The step of the stands' top mesh across it, in their units.
    property real meshStep: 0.07
    // The panel's decoration (PanelDecoration3D), whose lights' levels the
    // stands' lights follow.
    property var panelDecoration: null
    // The way toward the key light in the scene, the camera's transform,
    // the maps' pixels per scene pixel, and how bright lights are drawn.
    property vector3d lightDirection: Qt.vector3d(0.5, 0.6, 0.6)
    property matrix4x4 cameraTransform: Qt.matrix4x4()
    property real pictureScale: 1
    property real emissionScale: 1
    // Whether it mirrors the lamps and the room round it.
    property bool reflections: true
    // The stands' own spin now, in degrees: the piece holds still while the
    // stands turn under it.
    property real turn: 0
    // Drawn as light (Pedestals > Hologram): the stands' hologram material,
    // whose colours, time and flicker the piece's light takes.
    property HologramSurface hologramLook: null

    readonly property var entry: decoration.length ? DecorationCatalogue.decoration(decoration) : null
    readonly property bool ready: baker.triangleCount > 0 && baker.error.length === 0
        && (plasma || (baker.mapSize.width > 1 && baker.bounds.width > 0))
    // A panel of plasma stands its icons on discs of it: each stand on one of
    // its own (PlasmaStand) that looks as `disc` does, its threads its own.
    readonly property bool plasma: (Number(baker.plasma.radius) || 0) > 0
    property alias disc: plasmaDisc
    readonly property Material material: surface
    readonly property Material hologramMaterial: hologram
    property alias baker: baker
    // How far the band reaches either way from its middle line, at its
    // narrower side (scene pixels).
    readonly property real bandHalf: {
        const contour = (entry || ({})).contour || ({})
        const base = function(side) {
            const value = Number((side || ({})).base)
            return isFinite(value) ? Math.max(0.2, Math.min(3, value)) : 1
        }
        return halfWidth * Math.min(base(contour.outer), base(contour.inner))
    }
    // The stand's reach on the piece: as on the panel, or smaller to stay
    // inside the band.
    readonly property real reachPixels: Math.max(1, standUnit * standReach)
    readonly property real fit: Math.min(1, 0.9 * bandHalf / reachPixels)
    // The piece's pixels per unit of the stands' shape.
    readonly property real patternUnit: standUnit * fit
    // Long enough for the widest stand turned any way, its ends running on
    // past it so no end of the band shows on a stand.
    readonly property real pieceLength: Math.max(2 * reachPixels * fit, 2 * halfWidth)
    // How far its relief rises over its plates' height on a stand at rest
    // (scene pixels): what the icon over it floats above.
    readonly property real rise: ready && !plasma ? Math.max(0, baker.reliefTop - baker.reliefBase) / Math.max(1e-6, fit) : 0

    DecorationBaker {
        id: baker
        relief: true
        directory: Qt.resolvedUrl("..")
        decoration: root.entry ? root.decoration : ""
        decorationData: DecorationScene.withoutRoundParts(root.entry)
        // Along x, its outer side toward -y as the stands lie on the panel
        // (their +y toward the band's inner side); y down as on a flat panel.
        path: root.entry ? ({ points: [{ x: -root.pieceLength / 2, y: 0 }, { x: root.pieceLength / 2, y: 0 }],
                             closed: false, outward: { x: 0, y: 1 } }) : null
        halfWidth: root.halfWidth
        iconPlaces: []
        choices: root.choices
        animated: false
        ends: 1.5
        underside: 1
        // Its own mesh is not drawn; the stands are.
        triangles: 1000
        scale: root.pictureScale
    }

    function level(group) {
        return panelDecoration && panelDecoration.level ? panelDecoration.level(group) : 1
    }
    function lightRect(group) {
        const r = baker.revision >= 0 ? baker.lightRect(group) : Qt.rect(0, 0, 0, 0)
        return Qt.vector4d(r.x, r.y, r.width, r.height)
    }
    readonly property size mapSize: baker.mapSize.width > 0 ? baker.mapSize : Qt.size(1, 1)

    // Its own colours, worn lit or as light.
    DecorationTexture {
        id: albedoTexture
        baker: baker
        map: "albedo"
    }
    DecorationSurface {
        id: surface
        reflections: root.reflections ? 1 : 0
        objectName: "stand-decoration-surface"
        vertexShader: "decoration-stand.vert"
        albedoMap: TextureInput { texture: albedoTexture }
        finishMap: TextureInput { texture: DecorationTexture { baker: baker; map: "finish" } }
        shapeMap: TextureInput { texture: DecorationTexture { baker: baker; map: "shape" } }
        lightsMap: TextureInput { texture: DecorationTexture { baker: baker; map: "lights" } }
        starsMap: TextureInput { texture: DecorationTexture { baker: baker; map: "stars" } }
        starsBMap: TextureInput { texture: DecorationTexture { baker: baker; map: "starsB" } }
        blinkAMap: TextureInput { texture: DecorationTexture { baker: baker; map: "blinkA" } }
        blinkBMap: TextureInput { texture: DecorationTexture { baker: baker; map: "blinkB" } }
        arcsMap: TextureInput { texture: DecorationTexture { baker: baker; map: "arcs" } }
        lightsRect: root.lightRect("lights")
        starsRect: root.lightRect("stars")
        starsBRect: root.lightRect("starsB")
        blinkARect: root.lightRect("blinkA")
        blinkBRect: root.lightRect("blinkB")
        arcsRect: root.lightRect("arcs")
        lightsLevel: root.level("lights")
        starsLevel: root.level("stars")
        starsBLevel: root.level("starsB")
        blinkALevel: root.level("blinkA")
        blinkBLevel: root.level("blinkB")
        arcsLevel: root.level("arcs")
        mapTexel: Qt.vector2d(1 / root.mapSize.width, 1 / root.mapSize.height)
        halfWidthPixels: Math.max(1, baker.mapHalfWidth)
        reliefTop: baker.reliefTop * baker.mapSize.width / Math.max(1, baker.bounds.width) + 0.5
        viewMatrix: root.cameraTransform.inverted()
        emissionScale: root.emissionScale
        wallLights: 0
        // Where a point of a stand lies on the maps: the piece's middle, and
        // how far across and down them one unit of the stand's shape is.
        property vector4d standWindow: {
            const b = baker.bounds
            if (!(b.width > 0 && b.height > 0)) return Qt.vector4d(0.5, 0.5, 0, 0)
            return Qt.vector4d(-b.x / b.width, -b.y / b.height, root.patternUnit / b.width, root.patternUnit / b.height)
        }
        property real standTurn: root.turn * Math.PI / 180
        // How the piece folds down over the stand's edge: the height of its
        // top, how much deeper than wide it is drawn, and how far in from the
        // edge a side may read the piece (to where it ends across the stand).
        property vector3d standFold: Qt.vector3d(root.topHeight, root.depthRatio, 1.8 * root.standReach)
        // The relief in the stand's own units: a map pixel of height as long
        // as one across, in proportion however deep the stand is drawn, round
        // the height of the piece's plates; sinking at most into the top's
        // upper part.
        property real reliefBase: baker.reliefBase * baker.mapSize.width / Math.max(1, baker.bounds.width)
        property real reliefScale: 1 / Math.max(1e-6, root.patternUnit * (baker.mapSize.width / Math.max(1, baker.bounds.width))
                                                     * Math.max(0.05, root.depthRatio))
        property real reliefLimit: root.topHeight * 0.6
        // The maps' level whose pixel is half a step of the top's mesh.
        property real reliefLevel: Math.max(0, Math.log(Math.max(1e-6, root.meshStep * root.patternUnit
            * baker.mapSize.width / Math.max(1, baker.bounds.width) / 2)) / Math.LN2)
        property vector3d lightInScene: root.lightDirection
    }
    PlasmaStand {
        id: plasmaDisc
        objectName: "stand-decoration-plasma"
        plasmaColour: baker.plasma.colour || "#2e8dff"
        plasmaCore: baker.plasma.core || "#ffffff"
        rainbow: baker.plasma.finish === "rainbow" ? 1 : 0
        time: root.plasma && root.panelDecoration ? Number(root.panelDecoration.plasmaTime) || 0 : 0
        halo: root.panelDecoration ? Number(root.panelDecoration.plasmaGlow) || 0 : 0
        level: root.plasma ? root.level("lights") : 1
        emissionScale: root.emissionScale
        standReach: root.standReach
        standTurn: root.turn * Math.PI / 180
        reflections: root.reflections ? 1 : 0
    }
    // As light: its own colours made light, as the panel's decoration is
    // when it is a hologram, laid on the stands as the lit piece is.
    HologramSurface {
        id: hologram
        objectName: "stand-decoration-hologram"
        vertexShader: "decoration-stand-hologram.vert"
        picture: TextureInput { texture: albedoTexture }
        usePicture: root.plasma ? 0 : 1
        ownColour: plasmaDisc.plasmaColour
        // Round the disc, as its threads show it.
        rainbow: root.plasma ? plasmaDisc.rainbow : 0
        rainbowSpan: 0
        keepColour: 1
        seed: 0.37
        body: 0.75
        cullMode: Material.BackFaceCulling
        outlineColour: root.hologramLook ? root.hologramLook.outlineColour : "#ffffff"
        inlineColour: root.hologramLook ? root.hologramLook.inlineColour : "#e6fdff"
        volumeColour: root.hologramLook ? root.hologramLook.volumeColour : "#5aeaff"
        own: root.hologramLook ? root.hologramLook.own : Qt.vector4d(1, 1, 1, 0)
        time: root.hologramLook ? root.hologramLook.time : 0
        flicker: root.hologramLook ? root.hologramLook.flicker : 0
        brightness: root.hologramLook ? root.hologramLook.brightness : 1
        property vector4d standWindow: surface.standWindow
        property real standTurn: surface.standTurn
        property vector3d standFold: surface.standFold
    }
}
