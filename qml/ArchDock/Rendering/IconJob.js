.pragma library
.import "IconSolid.js" as IconSolid

// What the icon cutter (IconCutter, the ArchDock.Decorations plugin) asks
// for on its own thread: the solid of an icon's picture (IconSolid.js),
// packed as the graphics card takes it.
//
// `pixels` is the picture's RGBA bytes, `relief` "auto", "rounded" or
// "block", and only with `globe` a round picture rises as a ball. Each of
// `points` is its place (3), its normal (3), where on the picture it lies
// (2) and white (4); `corners` are three indexes for each triangle.
function cut(pixels, width, height, relief, globe) {
    const mesh = IconSolid.iconMesh(new Uint8Array(pixels), width, height, relief, { globe: globe })
    const stride = 12
    const points = new Float32Array(mesh.positions.length * stride).fill(1)
    for (let index = 0; index < mesh.positions.length; ++index) {
        const at = index * stride
        const place = mesh.positions[index], normal = mesh.normals[index], uv = mesh.uv0s[index]
        points[at] = place[0]; points[at + 1] = place[1]; points[at + 2] = place[2]
        points[at + 3] = normal[0]; points[at + 4] = normal[1]; points[at + 5] = normal[2]
        points[at + 6] = uv[0]; points[at + 7] = uv[1]
    }
    return { points: points.buffer, corners: Uint32Array.from(mesh.indexes).buffer, kind: mesh.kind,
             depth: mesh.depth, reach: Number(mesh.reach || mesh.depth || 0), colour: mesh.colour }
}
