import QtQuick
import QtQuick3D

// One 3D model built from mesh and material data: a platform, a pedestal, an
// icon's base collar or a theme part. A theme part can open and close
// (partDefinition, openAmount); a generated platform carries its own vertex
// colours and a glowing rim.
Model {
    id: root

    // Numeric resources come from ThemePackage's bounded, path-checked parser.
    required property var meshData
    required property var materialData
    property Texture surfaceTexture: null
    // The surface's relief map, lit as bumps when the mesh carries tangents.
    property Texture surfaceNormalTexture: null
    // A material that raises the body from a picture (PictureRelief) in
    // place of the body's own; a mesh cut for it brings its tangents and
    // how far each point rises.
    property Material reliefMaterial: null
    readonly property bool reliefReady: surfaceNormalTexture !== null && shape.tangentsReady
    readonly property bool risesReady: shape.risesReady
    property Material faceMaterial: null
    // A glow shell (PanelScene3D) draws the whole mesh in this one material.
    property Material shellMaterial: null
    // A shell's own material for the rim; without one the shell draws it too.
    property Material rimShellMaterial: null
    // A glow shell wraps this model: it is drawn before the shell and writes
    // depth even where it is see-through, so the shell's light shows round
    // it and never through it (a lightning band turned white).
    property bool underGlow: false
    depthBias: underGlow ? 10 : 0
    property real emissionScale: 1
    property var partDefinition: null
    property real openAmount: 1
    readonly property real boundedOpenAmount: Math.max(0, Math.min(1, openAmount))

    function partVector(key, fallback) {
        const values = partDefinition ? partDefinition[key] : null
        return values && values.length === 3
            ? Qt.vector3d(Number(values[0]), Number(values[1]), Number(values[2])) : fallback
    }
    function partTransform(closedKey, openKey) {
        const closed = partVector(closedKey, Qt.vector3d(0, 0, 0))
        const opened = partVector(openKey, Qt.vector3d(0, 0, 0))
        return closed.times(1 - boundedOpenAmount).plus(opened.times(boundedOpenAmount))
    }
    position: partTransform("closedPosition", "openPosition")
    eulerRotation: partTransform("closedRotation", "openRotation")
    pivot: partVector("pivot", Qt.vector3d(0, 0, 0))
    scale: partVector("scale", Qt.vector3d(1, 1, 1))
    readonly property bool meshReady: meshData !== null && shape.ready
    readonly property int triangleCount: meshReady ? meshData.indexes.length / 3 : 0

    // The mesh as geometry: this model's own, or one shape the scene gives
    // to all the models wearing the same mesh.
    property MeshShape shape: ownShape
    readonly property MeshShape ownShape: MeshShape {
        meshData: root.shape === root.ownShape ? root.meshData : null
        tangentsWanted: root.surfaceNormalTexture !== null || root.reliefMaterial !== null
        risesWanted: root.reliefMaterial !== null
        parting: root.shellMaterial && !root.rimShellMaterial ? 0 : root.faceOffset > 0 ? root.faceOffset : root.rimCount > 0 ? root.rimOffset : 0
    }

    // A generated platform (PlatformGeometry) also carries a colour per vertex,
    // drawn as the look's own colours, and its rim as the index range
    // [rimOffset, rimOffset + rimCount), drawn with a glowing material of its
    // own. A theme's mesh has neither and draws with one material.
    readonly property bool vertexColoured: shape.coloured
    readonly property int rimOffset: meshReady ? Math.max(0, Number(meshData.rimOffset || 0)) : 0
    readonly property int rimCount: meshReady && rimOffset > 0
        && rimOffset + Number(meshData.rimCount || 0) === meshData.indexes.length
        ? Number(meshData.rimCount) : 0
    readonly property int faceOffset: meshReady && faceMaterial !== null
        && Number(meshData.faceOffset || 0) > 0
        && Number(meshData.faceOffset) + Number(meshData.faceCount || 0) === meshData.indexes.length
        ? Number(meshData.faceOffset) : 0
    visible: meshReady
    pickable: false // Input and accessibility stay with the 2D entry delegates.
    geometry: shape
    readonly property Material shownBodyMaterial: reliefMaterial !== null ? reliefMaterial : bodyMaterial
    materials: shellMaterial ? (rimShellMaterial && rimCount > 0 ? [shellMaterial, rimShellMaterial] : [shellMaterial])
        : faceOffset > 0 ? [shownBodyMaterial, faceMaterial]
        : rimCount > 0 ? [shownBodyMaterial, rimMaterial] : [shownBodyMaterial]
    readonly property PrincipledMaterial bodyMaterial: body
    // Stands in the scene also while a shell is drawn in its place: Qt counts
    // a texture's users, and a material outside the scene is never counted as
    // it takes one, only off as it lets go, so the texture would be freed
    // under the others wearing it.
    PrincipledMaterial {
        id: body
        readonly property var values: root.materialData || ({})
        readonly property color emission: values.emissiveColor || "#000000"
        readonly property real strength: Math.max(0, Math.min(2,
            Number(values.emissiveStrength || 0) * root.emissionScale))
        baseColor: root.vertexColoured && values.vertexColours !== false ? "#ffffff" : values.baseColor || "#ffffff"
        baseColorMap: root.surfaceTexture
        // An energy look glows through its texture: the bright filaments
        // and tubes shine, the dark ground between them does not.
        emissiveMap: values.emissiveThroughTexture === true ? root.surfaceTexture : null
        normalMap: root.reliefReady ? root.surfaceNormalTexture : null
        normalStrength: Math.max(0, Math.min(1, Number(values.normalStrength === undefined ? 1 : values.normalStrength)))
        vertexColorsEnabled: root.vertexColoured && values.vertexColours !== false
        opacity: Math.max(0, Math.min(1, Number(values.opacity === undefined ? 1 : values.opacity)))
        // A surface whose texture is partly clear (lightning) blends.
        alphaMode: opacity < 1 || values.alphaBlend === true ? PrincipledMaterial.Blend : PrincipledMaterial.Opaque
        depthDrawMode: root.faceOffset > 0 && opacity < 1 && !root.underGlow
            ? Material.OpaqueOnlyDepthDraw : Material.AlwaysDepthDraw
        metalness: Math.max(0, Math.min(1, Number(values.metalness || 0)))
        roughness: Math.max(0, Math.min(1, Number(values.roughness || 0)))
        // How much it mirrors the scene's lamps (0: nothing).
        specularAmount: Math.max(0, Math.min(1, Number(values.specular === undefined ? 1 : values.specular)))
        emissiveFactor: Qt.vector3d(emission.r * strength,
                                   emission.g * strength, emission.b * strength)
        cullMode: Material.BackFaceCulling
    }
    // The rim keeps its vertex colour and glows in the look's glow colour. A
    // lightning platform's rim shows as much as its storm does.
    readonly property var rimValues: {
        const values = materialData || ({})
        return {
            emissiveColor: values.rimEmissiveColor || values.emissiveColor,
            emissiveStrength: values.rimEmissiveStrength !== undefined ? values.rimEmissiveStrength : values.emissiveStrength,
            metalness: values.metalness, roughness: values.roughness, specular: values.specular,
            opacity: values.rimOpacity
        }
    }
    readonly property PrincipledMaterial rimMaterial: PrincipledMaterial {
        readonly property var values: root.rimValues
        readonly property color emission: values.emissiveColor || "#000000"
        readonly property real strength: Math.max(0, Math.min(2,
            Number(values.emissiveStrength || 0) * root.emissionScale))
        baseColor: "#ffffff"
        vertexColorsEnabled: root.vertexColoured
        metalness: root.bodyMaterial.metalness
        roughness: root.bodyMaterial.roughness
        specularAmount: root.bodyMaterial.specularAmount
        emissiveFactor: Qt.vector3d(emission.r * strength,
                                   emission.g * strength, emission.b * strength)
        opacity: Math.max(0, Math.min(1, Number(values.opacity === undefined ? 1 : values.opacity)))
        alphaMode: opacity < 1 ? PrincipledMaterial.Blend : PrincipledMaterial.Opaque
        depthDrawMode: root.underGlow ? Material.AlwaysDepthDraw : Material.OpaqueOnlyDepthDraw
        cullMode: Material.BackFaceCulling
    }
}
