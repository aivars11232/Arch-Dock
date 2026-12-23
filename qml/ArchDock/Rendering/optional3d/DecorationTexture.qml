import QtQuick
import QtQuick3D
import ArchDock.Decorations3D 1.0

// One of a solid decoration's maps (DecorationMap) as a texture, with its
// smaller, blurrier copies for the steep sides.
Texture {
    id: texture

    // The DecorationBaker and which of its maps.
    property alias baker: picture.baker
    property alias map: picture.map
    // Laid again and again, as bark is; else read clamped at its edges.
    property bool repeats: false

    tilingModeHorizontal: repeats ? Texture.Repeat : Texture.ClampToEdge
    tilingModeVertical: repeats ? Texture.Repeat : Texture.ClampToEdge
    generateMipmaps: true
    mipFilter: Texture.Linear
    textureData: DecorationMap {
        id: picture
        // Qt Quick 3D (6.12) makes a texture's smaller copies only when it
        // creates the texture. A picture of the same size goes into the old
        // texture, whose copies would keep the last decoration's colours; let
        // go and taken again, it gets a new one.
        onReplaced: {
            texture.textureData = null
            texture.textureData = picture
        }
    }
}
