import QtQuick
import ArchDock.Decorations3D 1.0

// A mesh (a theme's own, or one PlatformGeometry built) as Qt Quick 3D
// geometry. Any number of models may wear one shape - the stand under every
// icon, the bubble round each: its points are then handed over once and
// kept once, not again for every icon.
MeshGeometry {
    id: shape

    property var meshData: null
    // What the surface asks for besides points, normals and its texture's
    // place: tangents to light a relief map by, and how far each point
    // rises (PictureRelief).
    property bool tangentsWanted: false
    property bool risesWanted: false
    // Where the mesh parts in two, each drawn in a material of its own: the
    // second part's first index, and 0 for a mesh drawn whole.
    property int parting: 0

    // What of the mesh is drawn, worked out at once from what it is given,
    // so that a new mesh is handed over once and never in halves.
    readonly property var drawing: describe(meshData, tangentsWanted, risesWanted, parting)
    function drawable(mesh) {
        return !!mesh && mesh.format === "org.archdock.mesh" && !!mesh.positions && mesh.positions.length >= 4
            && !!mesh.indexes && mesh.indexes.length >= 3
    }
    function describe(mesh, tangentsWanted, risesWanted, parting) {
        if (!drawable(mesh))
            return { mesh: null, rises: false, tangents: false, colours: false, parting: 0 }
        const each = function(list) { return Array.isArray(list) && list.length === mesh.positions.length }
        return { mesh: mesh, rises: risesWanted && each(mesh.uv1s), tangents: tangentsWanted && each(mesh.tangents),
                 colours: mesh.colors !== undefined && mesh.colors.length === mesh.positions.length, parting: parting }
    }
    // From the mesh alone, not from `drawing`: where a mesh parts in two is
    // worked out once this says that there is one (IconStyle3D).
    readonly property bool ready: drawable(meshData)
    readonly property bool tangentsReady: ready && Array.isArray(meshData.tangents)
        && meshData.tangents.length === meshData.positions.length
    readonly property bool risesReady: drawing.rises
    // A generated platform also carries a colour per vertex.
    readonly property bool coloured: drawing.colours

    // Each point's numbers in one row, in the order MeshGeometry.draw takes
    // them. Qt's own ProceduralMesh (6.12), which the looks were made with,
    // hands tangent and binormal over the other way round; so do these, and
    // the reliefs are lit as they were.
    function packed(mesh, rises, tangents, colours) {
        const lists = [[mesh.positions, 3], [mesh.normals, 3], [mesh.uv0s, 2]]
        if (rises) lists.push([mesh.uv1s, 2])
        if (tangents) lists.push([mesh.binormals, 3], [mesh.tangents, 3])
        if (colours) lists.push([mesh.colors, 4])
        const stride = lists.reduce(function(sum, list) { return sum + list[1] }, 0)
        const points = new Float32Array(mesh.positions.length * stride)
        let first = 0
        for (const list of lists) {
            const values = list[0] || [], size = list[1]
            for (let index = 0, at = first; index < values.length; ++index, at += stride) {
                const value = values[index]
                points[at] = value[0]
                points[at + 1] = value[1]
                if (size > 2) points[at + 2] = value[2]
                if (size > 3) points[at + 3] = value.length > 3 ? value[3] : 1
            }
            first += size
        }
        return points.buffer
    }
    property var drawn: null
    onDrawingChanged: follow()
    function follow() {
        const next = drawing
        if (drawn && Object.keys(next).every(function(key) { return next[key] === drawn[key] })) return
        drawn = next
        if (next.mesh)
            draw(packed(next.mesh, next.rises, next.tangents, next.colours), new Uint32Array(next.mesh.indexes).buffer,
                 next.rises, next.tangents, next.colours, next.parting)
        else
            draw(new ArrayBuffer(0), new ArrayBuffer(0), false, false, false, 0)
    }
}
