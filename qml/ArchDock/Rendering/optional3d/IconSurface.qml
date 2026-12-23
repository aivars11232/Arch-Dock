import QtQuick
import QtQuick3D

// A 3D icon made into an object (IconModel), lit by the scene's own lamps:
// each point in the colour the object has there (icon-surface.frag).
CustomMaterial {
    // How glossy it is, and the share of its own colour that shows besides
    // the light, as Icon lighting keeps it.
    property real roughness: 0.5
    property real own: 0.25
    // Whether it mirrors the lamps (Icons > Appearance > Reflections), 1 or 0.
    property real reflections: 1
    // The slide PanelScene3D gives an icon so that it is seen straight on, in
    // the scene's frame (none elsewhere): undone here, the icon is measured,
    // outlined and lit as it is seen straight on.
    property vector3d straightOnSlide: Qt.vector3d(0, 0, 0)

    shadingMode: CustomMaterial.Shaded
    cullMode: Material.BackFaceCulling
    vertexShader: "icon-surface.vert"
    fragmentShader: "icon-surface.frag"
}
