import QtQuick
import QtQuick3D

// A 3D panel's glass bubble or 3D icon, lit as it is seen straight on
// (straight-on-surface.frag). PanelScene3D slides every icon across its line
// of sight so that one seen away from the view's middle is drawn as in the
// middle (straightOnSlide, in the scene's frame); this material lights it
// with the normals it has before that slide, and otherwise draws what a
// built-in material with these values draws.
CustomMaterial {
    // The glass: one colour, as see-through as surfaceOpacity says.
    property color surfaceColour: "#ffffff"
    property real surfaceOpacity: 1
    // A 3D icon: its picture's colours, its see-through parts cut away
    // below alphaCut, `own` of its colours shown besides the light. The
    // picture is taken from an item, as every icon's is.
    property real usePicture: 0
    property TextureInput picture: TextureInput {}
    property real alphaCut: 0.25
    property real own: 0
    property real roughness: 0.5
    // A built-in material's own (PrincipledMaterial.specularAmount).
    property real specularAmount: 1
    property vector3d straightOnSlide: Qt.vector3d(0, 0, 0)

    shadingMode: CustomMaterial.Shaded
    cullMode: Material.BackFaceCulling
    fragmentShader: "straight-on-surface.frag"
}
