import QtQuick
import QtQuick3D

// An edge panel's glass bubble or 3D icon, lit as it is seen straight on
// (edge-icon-surface.frag). PanelScene3D slides such an icon across its line
// of sight so that one seen far from the view's middle is drawn as on the
// middle (straightOnSlide, in the scene's frame); this material lights it
// with the normals it has before that slide. Elsewhere the built-in
// materials draw the same things - a bubble's glass is IconStyle3D's body
// material with the bubble's values, a 3D icon cut from its picture
// PanelScene3D's litMaterial - and this one draws what they draw.
CustomMaterial {
    // The glass: one colour, as see-through as surfaceOpacity says.
    property color surfaceColour: "#ffffff"
    property real surfaceOpacity: 1
    // A 3D icon: its picture's colours, its see-through parts cut away
    // below alphaCut, `own` of its colours shown besides the light.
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
    fragmentShader: "edge-icon-surface.frag"
}
