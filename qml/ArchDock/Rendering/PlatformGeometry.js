.pragma library
.import "LayoutEngine.js" as LayoutEngine

// Generated 3D geometry, as plain data in the theme mesh format
// ("org.archdock.mesh": positions, normals, uv0s, indexes) so the same
// IconStyle3D draws it as it draws a theme's own mesh.
//
// Two shapes are generated here:
// - `pedestal()`: the column an icon stands on.
// - `platform(spec)`: the platform a look is drawn on when its theme ships no
//   3D mesh of its own. It follows the panel's layout path exactly, so every
//   icon stands on it: a circle, an ellipse, a regular polygon, a star, the
//   open 300-degree radial arc or a Möbius strip.
//
// Frame: x right, y up (screen up), z out of the platform's top. The layout's
// track becomes the platform's centre line at `trackRadius` (0.84, where the
// icons stand); the outer edge stays within `reach` (1.05), the extent the
// scene fits into its panel. Nothing here knows about the scene, so it can be
// tested on its own.

var format = "org.archdock.mesh"
var trackRadius = 0.84
var reach = 1.05
// How far the band's edges reach past its flat top.
var innerBevel = 0.03
var outerBevel = 0.05
// Half the flat top's width, of the outer radius: never narrower than a
// pedestal's footprint, so every icon stands on the top. The scene's Auto
// width (0) follows the flat look's line down to this floor.
var minimumBand = 0.06
var maximumBand = 0.16
// A star's notches lie where the flat layout puts them (LayoutEngine.js,
// starNotchRadius): the icons stand on the same star.
// The top face's height and the underside's, as in the shipped theme meshes.
var topHeight = 0.1
var bottomHeight = -0.08

function finite(value, fallback) {
    const number = Number(value)
    return Number.isFinite(number) ? number : fallback
}

function clamp(value, minimum, maximum) {
    return Math.max(minimum, Math.min(maximum, value))
}

// A mesh under construction. Every face is added with the normal it must
// face; its triangles are wound to match, so back-face culling keeps the
// faces the camera can see.
function MeshBuilder() {
    this.positions = []
    this.normals = []
    this.uv0s = []
    this.colors = []
    this.indexes = []
    // Where the texture's u runs on the surface, per vertex, and the
    // across direction with it: a relief map needs both to light its bumps.
    this.tangents = []
    this.binormals = []
    // How far each point of a picture's relief may rise (see platform()).
    this.uv1s = []
}

// `across`, when given, is where the texture's v grows, which a picture's
// relief lights its bumps by; otherwise the binormal is the normal crossed
// with the tangent.
MeshBuilder.prototype.vertex = function(point, normal, color, uv, tangent, uv1, across) {
    this.positions.push([point[0], point[1], point[2]])
    const n = normalized(normal)
    this.normals.push(n)
    // Given texture coordinates, or planar ones seen from above, where a
    // texture drawn as the top view lands where it is drawn.
    this.uv0s.push(uv ? [uv[0], uv[1]] : [0.5 + point[0] / 2, 0.5 + point[1] / 2])
    if (tangent) {
        const along = normalized(tangent)
        this.tangents.push(along)
        this.binormals.push(across ? normalized(across) : normalized(crossProduct(n, along)))
    }
    if (uv1)
        this.uv1s.push([uv1[0], uv1[1]])
    // One colour is shared by all the points it was given for.
    if (color)
        this.colors.push(color)
    return this.positions.length - 1
}

// One triangle, wound so that it faces `facing`.
MeshBuilder.prototype.triangle = function(a, b, c, facing) {
    const p = this.positions
    const cross = crossProduct(subtract(p[b], p[a]), subtract(p[c], p[a]))
    if (dot(cross, facing) >= 0)
        this.indexes.push(a, b, c)
    else
        this.indexes.push(a, c, b)
}

MeshBuilder.prototype.result = function(extra) {
    const mesh = {
        format: format,
        version: 1,
        positions: this.positions,
        normals: this.normals,
        uv0s: this.uv0s,
        indexes: this.indexes
    }
    if (this.colors.length === this.positions.length && this.colors.length > 0)
        mesh.colors = this.colors
    if (this.tangents.length === this.positions.length && this.tangents.length > 0) {
        mesh.tangents = this.tangents
        mesh.binormals = this.binormals
    }
    if (this.uv1s.length === this.positions.length && this.uv1s.length > 0)
        mesh.uv1s = this.uv1s
    const keys = Object.keys(extra || ({}))
    for (let index = 0; index < keys.length; ++index)
        mesh[keys[index]] = extra[keys[index]]
    return mesh
}

function subtract(a, b) { return [a[0] - b[0], a[1] - b[1], a[2] - b[2]] }
function dot(a, b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2] }
function crossProduct(a, b) {
    return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}
function normalized(v) {
    const length = Math.hypot(v[0], v[1], v[2])
    return length > 1e-12 ? [v[0] / length, v[1] / length, v[2] / length] : [0, 0, 1]
}

// The column an icon stands on: radius 1 about the z axis, from z 0 (its
// foot on the platform) to z 1 (where the icon stands). The foot is hidden
// in the platform, so it has no cap.
function pedestal(segments) {
    const count = Math.max(8, Math.round(finite(segments, 24)))
    const mesh = new MeshBuilder()
    for (let index = 0; index < count; ++index) {
        const a = index / count * Math.PI * 2
        const b = (index + 1) / count * Math.PI * 2
        const na = [Math.cos(a), Math.sin(a), 0], nb = [Math.cos(b), Math.sin(b), 0]
        const middle = [Math.cos((a + b) / 2), Math.sin((a + b) / 2), 0]
        const ua = index / count, ub = (index + 1) / count
        const ta = [-Math.sin(a), Math.cos(a), 0], tb = [-Math.sin(b), Math.cos(b), 0]
        const v0 = mesh.vertex([na[0], na[1], 0], na, null, [ua, 1], ta)
        const v1 = mesh.vertex([nb[0], nb[1], 0], nb, null, [ub, 1], tb)
        const v2 = mesh.vertex([nb[0], nb[1], 1], nb, null, [ub, 0], tb)
        const v3 = mesh.vertex([na[0], na[1], 1], na, null, [ua, 0], ta)
        mesh.triangle(v0, v1, v2, middle)
        mesh.triangle(v0, v2, v3, middle)
        const centre = mesh.vertex([0, 0, 1], [0, 0, 1], null, null, [1, 0, 0])
        const t0 = mesh.vertex([na[0], na[1], 1], [0, 0, 1], null, null, [1, 0, 0])
        const t1 = mesh.vertex([nb[0], nb[1], 1], [0, 0, 1], null, null, [1, 0, 0])
        mesh.triangle(centre, t0, t1, [0, 0, 1])
    }
    return mesh.result()
}

// A solid turned about the z axis from a profile of (radius, height)
// points, bottom to top: a plate, a disc, a saucer. The first and last
// points on the axis close the solid; a profile that starts and ends off
// the axis (`closed`) is a loop, like a ring. Every vertex carries texture
// coordinates (u once round, v along the profile) and tangents, so a
// material's relief map lights it.
function lathe(profile, segments, closed) {
    const count = Math.max(8, Math.round(finite(segments, 32)))
    const points = profile.slice()
    if (closed) points.push(points[0])
    const lengths = [0]
    for (let index = 1; index < points.length; ++index)
        lengths.push(lengths[index - 1] + Math.hypot(points[index][0] - points[index - 1][0],
                                                     points[index][1] - points[index - 1][1]))
    const total = Math.max(1e-6, lengths[lengths.length - 1])
    const reach = Math.max(1e-6, ...points.map(function(point) { return point[0] }))
    const mesh = new MeshBuilder()
    for (let step = 0; step + 1 < points.length; ++step) {
        const a = points[step], b = points[step + 1]
        const dr = b[0] - a[0], dz = b[1] - a[1]
        const length = Math.hypot(dr, dz)
        if (length < 1e-9) continue
        // The profile's outward normal in the (r, z) plane.
        const nr = dz / length, nz = -dr / length
        // A flat top or bottom (a segment reaching the axis) takes the
        // texture flat across it, like a label laid on a lid, instead of
        // wound to a point at its middle, which pinched a swirling texture
        // into a dark eye.
        const cap = a[0] <= 1e-9 || b[0] <= 1e-9
        for (let index = 0; index < count; ++index) {
            const t0 = index / count * Math.PI * 2, t1 = (index + 1) / count * Math.PI * 2
            const ring = []
            for (const [turn, u] of [[t0, index / count], [t1, (index + 1) / count]]) {
                const c = Math.cos(turn), s = Math.sin(turn)
                const normal = [nr * c, nr * s, nz]
                const tangent = cap ? [1, 0, 0] : [-s, c, 0]
                const uvA = cap ? [0.5 + a[0] * c / (2 * reach), 0.5 + a[0] * s / (2 * reach)]
                    : [u, 1 - lengths[step] / total]
                const uvB = cap ? [0.5 + b[0] * c / (2 * reach), 0.5 + b[0] * s / (2 * reach)]
                    : [u, 1 - lengths[step + 1] / total]
                ring.push(mesh.vertex([a[0] * c, a[0] * s, a[1]], normal, null, uvA, tangent))
                ring.push(mesh.vertex([b[0] * c, b[0] * s, b[1]], normal, null, uvB, tangent))
            }
            const middle = (t0 + t1) / 2
            const facing = [nr * Math.cos(middle), nr * Math.sin(middle), nz]
            // ring: [a0, b0, a1, b1]; degenerate points on the axis still
            // wind consistently, as a triangle with two equal corners is
            // simply dropped by the renderer.
            if (a[0] > 1e-9) mesh.triangle(ring[0], ring[2], ring[3], facing)
            if (b[0] > 1e-9) mesh.triangle(ring[0], ring[3], ring[1], facing)
        }
    }
    return mesh.result()
}

// A faceted solid turned about the z axis: `sides` flat faces round, each
// profile step a flat band, so a cube, a hexagonal plate, a pyramid or a
// crystal keeps sharp edges. The profile runs bottom to top like `lathe`'s;
// `start` turns the first corner (radians). Every face carries its own
// vertices with the face's normal, texture coordinates and a tangent.
function facetedLathe(profile, sides, start) {
    const count = Math.max(3, Math.round(finite(sides, 6)))
    const first = finite(start, 0)
    const points = profile.slice()
    const lengths = [0]
    for (let index = 1; index < points.length; ++index)
        lengths.push(lengths[index - 1] + Math.hypot(points[index][0] - points[index - 1][0],
                                                     points[index][1] - points[index - 1][1]))
    const total = Math.max(1e-6, lengths[lengths.length - 1])
    const reachRadius = Math.max(1e-6, ...points.map(function(point) { return point[0] }))
    const mesh = new MeshBuilder()
    for (let step = 0; step + 1 < points.length; ++step) {
        const a = points[step], b = points[step + 1]
        if (Math.hypot(b[0] - a[0], b[1] - a[1]) < 1e-9) continue
        const cap = a[0] <= 1e-9 || b[0] <= 1e-9
        for (let index = 0; index < count; ++index) {
            const t0 = first + index / count * Math.PI * 2
            const t1 = first + (index + 1) / count * Math.PI * 2
            const corner = function(point, turn) {
                return [point[0] * Math.cos(turn), point[0] * Math.sin(turn), point[1]]
            }
            const a0 = corner(a, t0), a1 = corner(a, t1), b0 = corner(b, t0), b1 = corner(b, t1)
            const middle = (t0 + t1) / 2
            const dr = b[0] - a[0], dz = b[1] - a[1]
            const length = Math.hypot(dr, dz)
            const outward = [dz / length * Math.cos(middle), dz / length * Math.sin(middle), -dr / length]
            // The face's own normal: across its horizontal edge and up its
            // profile edge, turned outward.
            const across = subtract(a[0] > 1e-9 ? a1 : b1, a[0] > 1e-9 ? a0 : b0)
            const up = subtract(a[0] > 1e-9 ? b0 : b1, a[0] > 1e-9 ? a0 : a1)
            let normal = normalized(crossProduct(across, up))
            if (dot(normal, outward) < 0) normal = normal.map(function(v) { return -v })
            const tangent = cap ? [1, 0, 0] : normalized(across)
            const uv = function(point, turn, along) {
                return cap ? [0.5 + point[0] * Math.cos(turn) / (2 * reachRadius),
                              0.5 + point[0] * Math.sin(turn) / (2 * reachRadius)]
                    : [index / count + (turn === t1 ? 1 / count : 0), 1 - along / total]
            }
            const va0 = mesh.vertex(a0, normal, null, uv(a, t0, lengths[step]), tangent)
            const va1 = mesh.vertex(a1, normal, null, uv(a, t1, lengths[step]), tangent)
            const vb0 = mesh.vertex(b0, normal, null, uv(b, t0, lengths[step + 1]), tangent)
            const vb1 = mesh.vertex(b1, normal, null, uv(b, t1, lengths[step + 1]), tangent)
            if (a[0] > 1e-9) mesh.triangle(va0, va1, vb1, normal)
            if (b[0] > 1e-9) mesh.triangle(va0, vb1, vb0, normal)
        }
    }
    return mesh.result()
}

// A solid turned about the z axis on a rounded square instead of a
// circle: each profile point's radius is the square's half width there, its
// corners rounded by `corner` of that half width. A projector's plate: the
// profile's steps become its flat top, bevel and sides. Normals follow the
// swept surface: along a side the outline's own outward direction, tipped
// up a bevel by the profile's slope.
function roundedLathe(profile, corner, segments) {
    const rc = clamp(finite(corner, 0.3), 0.02, 1)
    // Steps round each corner; the straight sides need none between.
    const steps = Math.max(4, Math.round(finite(segments, 32) / 4))
    // The outline (half width 1) as points with outward normals, counter-
    // clockwise from the right side's lower end: each side straight, then
    // a quarter circle round the next corner, the last one ending where the
    // first side began; `t` how far round it lies.
    const ring = [{ point: [1, -(1 - rc)], normal: [1, 0] }]
    for (let side = 0; side < 4; ++side) {
        const turn = side * Math.PI / 2
        const c = Math.cos(turn), n = Math.sin(turn)
        const centre = [(1 - rc) * (c - n), (1 - rc) * (n + c)]
        for (let step = 0; step <= steps; ++step) {
            const angle = turn + step / steps * Math.PI / 2
            ring.push({ point: [centre[0] + rc * Math.cos(angle), centre[1] + rc * Math.sin(angle)],
                        normal: [Math.cos(angle), Math.sin(angle)] })
        }
    }
    let travelled = 0
    ring[0].t = 0
    for (let index = 1; index < ring.length; ++index) {
        travelled += Math.hypot(ring[index].point[0] - ring[index - 1].point[0],
                                ring[index].point[1] - ring[index - 1].point[1])
        ring[index].t = travelled
    }
    for (const sample of ring) sample.t /= Math.max(1e-6, travelled)
    const count = ring.length - 1
    const points = profile.slice()
    const lengths = [0]
    for (let index = 1; index < points.length; ++index)
        lengths.push(lengths[index - 1] + Math.hypot(points[index][0] - points[index - 1][0],
                                                     points[index][1] - points[index - 1][1]))
    const total = Math.max(1e-6, lengths[lengths.length - 1])
    const reachRadius = Math.max(1e-6, ...points.map(function(point) { return point[0] }))
    const mesh = new MeshBuilder()
    for (let step = 0; step + 1 < points.length; ++step) {
        const a = points[step], b = points[step + 1]
        const dr = b[0] - a[0], dz = b[1] - a[1]
        const length = Math.hypot(dr, dz)
        if (length < 1e-9) continue
        const cap = a[0] <= 1e-9 || b[0] <= 1e-9
        for (let index = 0; index < count; ++index) {
            const corners = []
            for (const [sample, point, along] of [[ring[index], a, lengths[step]], [ring[index + 1], a, lengths[step]],
                                                   [ring[index + 1], b, lengths[step + 1]], [ring[index], b, lengths[step + 1]]]) {
                const p = sample.point, o = sample.normal
                // How far out of the middle the outline lies along its own
                // normal there (1 along a side, less round a corner).
                const out = p[0] * o[0] + p[1] * o[1]
                const normal = cap ? [0, 0, dr < 0 ? 1 : -1]
                    : normalized([dz * o[0], dz * o[1], -dr * out])
                const uv = cap ? [0.5 + point[0] * p[0] / (2 * reachRadius), 0.5 + point[0] * p[1] / (2 * reachRadius)]
                    : [sample.t, 1 - along / total]
                const tangent = cap ? [1, 0, 0] : [-o[1], o[0], 0]
                corners.push(mesh.vertex([point[0] * p[0], point[0] * p[1], point[1]], normal, null, uv, tangent))
            }
            const middle = ring[index].normal
            const facing = cap ? [0, 0, dr < 0 ? 1 : -1] : [dz * middle[0], dz * middle[1], -dr]
            if (a[0] > 1e-9) mesh.triangle(corners[0], corners[1], corners[2], facing)
            if (b[0] > 1e-9) mesh.triangle(corners[0], corners[2], corners[3], facing)
        }
    }
    return mesh.result()
}

// A star-shaped plate: `points` tips at `outer`, notches at `inner`, from
// z 0 to `height`, with flat top and bottom and a flat face per edge.
function starPrism(outer, inner, points, height) {
    const tips = Math.max(3, Math.round(finite(points, 5)))
    const outline = []
    for (let index = 0; index < tips * 2; ++index) {
        const turn = -Math.PI / 2 + index * Math.PI / tips
        const radius = index % 2 === 0 ? outer : inner
        outline.push([radius * Math.cos(turn), radius * Math.sin(turn)])
    }
    const mesh = new MeshBuilder()
    const flatUv = function(x, y) { return [0.5 + x / (2 * outer), 0.5 + y / (2 * outer)] }
    for (const level of [0, height]) {
        const facing = level > 0 ? [0, 0, 1] : [0, 0, -1]
        for (let index = 0; index < outline.length; ++index) {
            const p = outline[index], q = outline[(index + 1) % outline.length]
            const c = mesh.vertex([0, 0, level], facing, null, flatUv(0, 0), [1, 0, 0])
            const v0 = mesh.vertex([p[0], p[1], level], facing, null, flatUv(p[0], p[1]), [1, 0, 0])
            const v1 = mesh.vertex([q[0], q[1], level], facing, null, flatUv(q[0], q[1]), [1, 0, 0])
            mesh.triangle(c, v0, v1, facing)
        }
    }
    let travelled = 0
    let perimeter = 0
    for (let index = 0; index < outline.length; ++index) {
        const p = outline[index], q = outline[(index + 1) % outline.length]
        perimeter += Math.hypot(q[0] - p[0], q[1] - p[1])
    }
    for (let index = 0; index < outline.length; ++index) {
        const p = outline[index], q = outline[(index + 1) % outline.length]
        const edge = [q[0] - p[0], q[1] - p[1], 0]
        const edgeLength = Math.hypot(edge[0], edge[1])
        // The outline runs counter-clockwise, so the outside is to the right.
        const normal = normalized([edge[1], -edge[0], 0])
        const u0 = travelled / perimeter, u1 = (travelled + edgeLength) / perimeter
        travelled += edgeLength
        const a = mesh.vertex([p[0], p[1], 0], normal, null, [u0, 1], edge)
        const b = mesh.vertex([q[0], q[1], 0], normal, null, [u1, 1], edge)
        const c = mesh.vertex([q[0], q[1], height], normal, null, [u1, 0], edge)
        const d = mesh.vertex([p[0], p[1], height], normal, null, [u0, 0], edge)
        mesh.triangle(a, b, c, normal)
        mesh.triangle(a, c, d, normal)
    }
    return mesh.result()
}

// The stands under an icon (the Pedestals page), one table for the 3D scene
// and the flat painter alike. Each is a solid about its own axis, z up from
// its foot at 0, in units where its widest reach is `reach`:
// - `profile`: (radius, height) points, bottom to top, for a turned solid;
//   `loop` when the profile is a closed loop off the axis (a ring, a halo);
// - `sides`: a faceted solid with that many flat faces round (0: smooth);
// - `star`: a star plate instead of a profile;
// - `scale`: how many icon sizes one unit is at Size 1, so each shape's
//   width under an icon looks right.
// A column is the 3D page's own pedestal: radius 1, height 1, stretched to
// the height it is given.
var pedestalSpecs = (function() {
    const dome = [[0, 0], [1, 0]]
    for (let step = 1; step <= 8; ++step) {
        const turn = step / 8 * Math.PI / 2
        dome.push([Math.cos(turn), 0.62 * Math.sin(turn)])
    }
    dome[dome.length - 1] = [0, 0.62]
    const orb = [[0, 0]]
    for (let step = 1; step < 12; ++step) {
        const turn = step / 12 * Math.PI
        orb.push([Math.sin(turn), 1 - Math.cos(turn)])
    }
    orb.push([0, 2])
    const halo = []
    for (let step = 0; step < 12; ++step) {
        const turn = -Math.PI / 2 + step / 12 * Math.PI * 2
        halo.push([1 + 0.08 * Math.cos(turn), 0.08 + 0.08 * Math.sin(turn)])
    }
    return {
        column: { profile: [[0, 0], [1, 0], [1, 1], [0, 1]], scale: 0.18 },
        plate: { profile: [[0, 0], [1, 0], [1, 0.22], [0.92, 0.26], [0, 0.26]], scale: 0.46 },
        disc: { profile: [[0, 0], [1.25, 0], [1.25, 0.08], [1.08, 0.16], [0, 0.16]], scale: 0.42 },
        ring: { profile: [[0.72, 0], [1.3, 0], [1.3, 0.2], [0.72, 0.2]], loop: true, scale: 0.42 },
        saucer: { profile: [[0, 0], [0.55, 0], [1.4, 0.2], [0.6, 0.44], [0.3, 0.62], [0, 0.68]], scale: 0.4 },
        cube: { profile: [[0, 0], [1, 0], [1, 0.75], [0, 0.75]], sides: 4, scale: 0.44 },
        hexagon: { profile: [[0, 0], [1, 0], [1, 0.28], [0, 0.28]], sides: 6, scale: 0.48 },
        octagon: { profile: [[0, 0], [1, 0], [1, 0.24], [0.9, 0.3], [0, 0.3]], sides: 8, scale: 0.48 },
        star: { star: { outer: 1.2, inner: 0.58, points: 5 }, height: 0.22, scale: 0.42 },
        cone: { profile: [[0, 0], [1.1, 0], [0.42, 0.62], [0, 0.62]], scale: 0.42 },
        pyramid: { profile: [[0, 0], [1.2, 0], [0.45, 0.6], [0, 0.6]], sides: 4, scale: 0.42 },
        dome: { profile: dome, scale: 0.46 },
        orb: { profile: orb, scale: 0.26 },
        bowl: { profile: [[0, 0], [0.42, 0], [0.85, 0.1], [1.12, 0.28], [1.2, 0.38], [0, 0.38]], scale: 0.42 },
        pillar: { profile: [[0, 0], [1, 0], [1, 0.1], [0.72, 0.16], [0.55, 0.2], [0.5, 0.82], [0.62, 0.88],
                            [0.95, 0.94], [1, 1.02], [0, 1.02]], scale: 0.36 },
        tiered: { profile: [[0, 0], [1.2, 0], [1.2, 0.12], [0.92, 0.12], [0.92, 0.24], [0.64, 0.24],
                            [0.64, 0.36], [0, 0.36]], scale: 0.42 },
        goblet: { profile: [[0, 0], [0.72, 0], [0.72, 0.05], [0.24, 0.1], [0.14, 0.3], [0.14, 0.42],
                            [0.45, 0.52], [0.92, 0.72], [1, 0.82], [0, 0.82]], scale: 0.42 },
        hourglass: { profile: [[0, 0], [0.9, 0], [0.9, 0.08], [0.32, 0.42], [0.9, 0.76], [0.9, 0.84],
                               [0, 0.84]], scale: 0.48 },
        crystal: { profile: [[0, 0], [0.62, 0.3], [0.8, 0.5], [0.55, 0.7], [0, 0.74]], sides: 6, scale: 0.5 },
        halo: { profile: halo, loop: true, scale: 0.42 },
        // Two stands made to carry a hologram: a projector's square plate
        // with rounded corners, brushed metal, a lens in its middle; and a
        // round pad, dark and glossy, its lens a glowing pool. Each wears its
        // own finish while the stands' Look is the panel's.
        projector: { profile: [[0, 0], [1, 0], [1, 0.1], [0.95, 0.13], [0, 0.13]], rounded: 0.32, scale: 0.54,
                     opening: { radius: 0.62, height: 0.13 }, finish: { look: "metallic", colour: "" } },
        "projector-round": { profile: [[0, 0], [1, 0], [1, 0.06], [0.95, 0.09], [0, 0.09]], scale: 0.58,
                             opening: { radius: 0.52, height: 0.09 }, finish: { look: "metallic", colour: "#1d232b" } }
    }
})()
var pedestalShapes = Object.keys(pedestalSpecs)

function pedestalSpec(kind) {
    return pedestalSpecs[String(kind || "column")] || pedestalSpecs.column
}

// The stand under an icon, by shape. A faceted shape turns a flat face to
// the front (-y), the side the scene shows the viewer.
function pedestalShape(kind, segments) {
    const spec = pedestalSpec(kind)
    if (spec.star)
        return starPrism(spec.star.outer, spec.star.inner, spec.star.points, spec.height)
    if (spec.sides)
        return facetedLathe(spec.profile, spec.sides, -Math.PI / 2 - Math.PI / spec.sides)
    if (spec.rounded)
        return roundedLathe(spec.profile, spec.rounded, 32)
    return lathe(spec.profile, segments, spec.loop === true)
}

// The finish a stand made for a hologram wears of its own (a projector's
// brushed metal), while the stands' Look is the panel's; null for others.
function pedestalFinish(kind) {
    const spec = pedestalSpecs[String(kind || "")]
    return spec && spec.finish ? { look: spec.finish.look, colour: spec.finish.colour } : null
}

// Where a hologram's light leaves a stand, in its own units: the middle of
// its top, as wide as the top's flat part allows (a star's middle, a cone's
// tip), or, through a ring or a halo, the panel inside it (`hole`). A
// projector's opening is its lens.
function pedestalOpening(kind) {
    const spec = pedestalSpec(kind)
    if (spec.opening)
        return { radius: spec.opening.radius, height: spec.opening.height, hole: false }
    if (spec.star)
        return { radius: spec.star.inner * 0.72, height: spec.height, hole: false }
    const profile = spec.profile
    if (spec.loop) {
        const inner = Math.min(...profile.map(function(point) { return point[0] }))
        return { radius: inner * 0.85, height: 0, hole: true }
    }
    const top = Math.max(...profile.map(function(point) { return point[1] }))
    // The top's flat part: its widest point at the top's height.
    let flat = 0
    for (const point of profile)
        if (top - point[1] < 1e-6) flat = Math.max(flat, point[0])
    const facets = spec.sides ? Math.cos(Math.PI / spec.sides) : 1
    if (flat >= 0.2)
        return { radius: flat * facets * 0.72, height: top, hole: false }
    // A pointed or rounded top: a small light at its tip.
    return { radius: 0.25 * pedestalShapeReach(kind), height: top, hole: false }
}

// How high a pedestal shape reaches, in its own units.
function pedestalShapeHeight(kind) {
    const spec = pedestalSpec(kind)
    if (spec.star) return spec.height
    return Math.max(...spec.profile.map(function(point) { return point[1] }))
}

// How far a shape reaches from its axis, in its own units: a rounded
// square's corners reach farther than its sides.
function pedestalShapeReach(kind) {
    const spec = pedestalSpec(kind)
    if (spec.star) return spec.star.outer
    const widest = Math.max(...spec.profile.map(function(point) { return point[0] }))
    if (spec.rounded) {
        const rc = clamp(finite(spec.rounded, 0.3), 0.02, 1)
        return widest * ((1 - rc) * Math.SQRT2 + rc)
    }
    return widest
}

// How far a shape's own outline reaches from its axis, in its own units,
// as pedestalOutline and pedestalExtents measure it: a rounded square's
// sides (its corners reach pedestalShapeReach), a faceted shape's corners,
// a star's points.
function pedestalShapeWidest(kind) {
    const spec = pedestalSpec(kind)
    if (spec.star) return spec.star.outer
    return Math.max(...spec.profile.map(function(point) { return point[0] }))
}

// How many icon sizes one unit of a shape is, at Size 1.
function pedestalShapeScale(kind) {
    return pedestalSpec(kind).scale
}

// The stand seen a little from above (`tilt` degrees, its top toward the
// viewer), `thickness` stretching its height: how far its outline reaches
// above its foot and below it, in its own units, on the screen's vertical.
// The icon floats above `top`, so no part of the stand covers it.
function pedestalOutline(kind, thickness, tilt) {
    const spec = pedestalSpec(kind)
    const stretch = Math.max(0.01, finite(thickness, 1))
    const turn = finite(tilt, 20) * Math.PI / 180
    const points = spec.star
        ? [[spec.star.outer, 0], [spec.star.outer, spec.height]]
        : spec.profile
    let top = -Infinity, bottom = Infinity
    for (const point of points) {
        const z = point[1] * stretch * Math.cos(turn)
        const across = point[0] * Math.sin(turn)
        top = Math.max(top, z + across)
        bottom = Math.min(bottom, z - across)
    }
    return { top: top, bottom: bottom, reach: pedestalShapeReach(kind) }
}

// How much a stand's own motion moves a flat stand (IconScene's stand layer):
// "lift" raises and lowers it by that share of the icon's size (Bob, Float),
// "grow" grows it about its foot by that share (Pulse), "tip" tips it about
// its foot by up to that many degrees (Sway).
function pedestalMotionAmount(animation, kind) {
    if (kind === "lift")
        return animation === "bob" ? 0.04 : animation === "float" ? 0.03 : 0;
    if (kind === "grow")
        return animation === "pulse" ? 0.06 : 0;
    if (kind === "tip")
        return animation === "sway" ? 8 : 0;
    return 0;
}

// How far that motion takes a stand of `layout` (pedestalLayout()) past its
// place, for an icon of `size`: below its foot (lowered, or its foot's
// corners tipped down) and to either side (grown, or its top tipped out).
function pedestalMotionReach(animation, layout, size) {
    const width = Math.max(0, Number(layout && layout.width) || 0);
    const height = Math.max(0, Number(layout && layout.height) || 0);
    const tip = pedestalMotionAmount(animation, "tip") * Math.PI / 180;
    return { below: pedestalMotionAmount(animation, "lift") * size + width / 2 * Math.sin(tip),
             across: width / 2 * pedestalMotionAmount(animation, "grow") + height * Math.sin(tip) };
}

// How far a stand's own turning takes its drawn outline (pedestalOutline) up
// or down past where it is at rest, in its own units: the most of it, whatever
// the beat. A wobble tips it 10 degrees to and fro; a square one that spins
// shows its corners.
function pedestalTurnRoom(animation, kind, thickness, tilt) {
    if (animation === "wobble") {
        const rest = pedestalOutline(kind, thickness, tilt)
        let room = 0
        for (let tip = -10; tip <= 10; tip += 2.5) {
            const tipped = pedestalOutline(kind, thickness, tilt + tip)
            room = Math.max(room, tipped.top - rest.top, rest.bottom - tipped.bottom)
        }
        return room
    }
    return animation !== "spin" && animation !== "float" ? 0
        : (pedestalShapeReach(kind) - pedestalShapeWidest(kind)) * Math.sin(tilt * Math.PI / 180)
}

// A flat stand's measures in pixels for an icon of `size` (the flat
// painter's and a folder opening's): the stand seen `pedestalViewAngle`
// degrees from above (default `pedestalTilt2D`), or `pedestalSeenAngle`
// degrees when a folder of a 3D panel gives it, the icon floating its Lift
// above the stand's top, never over it. `onPath` (a free panel's path): the
// stand stands on the path at the icon's place and the icon floats above
// it; otherwise (an edge panel's row, a folder's items) icon and stand are
// centred together on the icon's cell. `raise` is how far the icon rises
// above its cell's middle, `standCentre` where the stand's middle is below
// it, `above`/`below` how far the pair reaches past the cell's top and
// bottom. `values` are the panel's (or a folder's) pedestal settings; an
// icon style's own pedestal keeps Auto.
var pedestalTilt2D = 20
function pedestalLayout(values, size, onPath, fit) {
    const v = values || ({})
    const icon = Math.max(1, finite(size, 52))
    const shape = String(v.pedestalShape || "none").toLowerCase()
    const kind = shape === "auto" ? "column" : pedestalShapes.indexOf(shape) >= 0 ? shape : "none"
    const drawn = kind !== "none" && !(shape === "auto" && v.iconPedestalEnabled === true)
    const number = function(key, fallback, minimum, maximum) {
        return clamp(finite(v[key], fallback), minimum, maximum)
    }
    // `fit`, where given, draws the stand that much smaller than set.
    const scale = number("pedestalSize", 1, 0.2, 4) * finite(fit, 1)
    const thickness = number("pedestalThickness", 1, 0.2, 4)
    const lift = number("pedestalLift", 0.3, 0, 2)
    // A flat panel's stand lies level, seen View angle degrees from above:
    // near horizontal by default, straight from above at 90. (Stand facing
    // turns a 3D panel's stands; a flat panel is seen face-on, where it
    // would only show the stands from straight above.) A folder opened from
    // a true 3D panel passes the angle its panel's own stands are seen at
    // instead (`pedestalSeenAngle`, not a setting), so its items' stands
    // look like the ones on the panel.
    const seen = typeof v.pedestalSeenAngle === "number" ? finite(v.pedestalSeenAngle, NaN) : NaN
    const tilt = Number.isFinite(seen) ? clamp(seen, 0, 90)
        : number("pedestalViewAngle", pedestalTilt2D, 0, 90)
    const unit = icon * pedestalShapeScale(kind === "none" ? "column" : kind) * scale
    const depth = shape === "auto" ? icon * 0.3
        : kind === "column" ? icon * 0.4 * scale * thickness : unit * thickness
    const outline = pedestalOutline(kind === "none" ? "column" : kind, depth / Math.max(1e-6, unit), tilt)
    if (!drawn)
        return { shape: shape, kind: kind, drawn: false, unit: unit, depth: depth, outline: outline, tilt: tilt,
                 height: 0, width: 0, gap: 0, raise: 0, standCentre: 0, above: 0, below: 0 }
    const height = (outline.top - outline.bottom) * unit
    const gap = shape === "auto" ? icon * 0.02 : icon * (0.03 + lift * 0.3)
    // The icon's visible foot sits 0.07 icon sizes inside its cell's foot.
    const raise = onPath === true ? height / 2 + gap + 0.43 * icon
        : Math.max(0, (gap + height) / 2 - icon * 0.035)
    // The stand's middle, below the cell's middle.
    const standCentre = 0.43 * icon - raise + gap + height / 2
    const below = Math.max(0, standCentre + height / 2 - 0.5 * icon)
    return { shape: shape, kind: kind, drawn: true, unit: unit, depth: depth, outline: outline, tilt: tilt,
             height: height, width: 2 * outline.reach * unit, gap: gap, raise: raise,
             standCentre: standCentre, above: raise, below: below }
}

// Which way an icon lies from its stand on the screen (x right, y down):
// away from the screen edge an edge panel stands on, so the stand is at the
// edge's side and nothing reaches past the screen's edge - up on a bottom
// panel and on a free panel's path, down from a top panel's stands, which
// the icons hang under, inward from a side panel's. `turn` (degrees,
// clockwise) stands a stand that way.
function standDirection(edge, onPath) {
    if (onPath === true) return { name: "up", x: 0, y: -1, turn: 0 }
    const word = String(edge || "bottom")
    if (word === "top") return { name: "down", x: 0, y: 1, turn: 180 }
    if (word === "left") return { name: "right", x: 1, y: 0, turn: 90 }
    if (word === "right") return { name: "left", x: -1, y: 0, turn: -90 }
    return { name: "up", x: 0, y: -1, turn: 0 }
}

// How far a stand's top edge (its own up) lies from its icon cell's middle,
// in its own frame, where the icon lies toward -y: the icon's visible foot
// (0.07 icon sizes inside its cell) the Lift gap above it.
function standTopOffset(layout, size) {
    return 0.43 * Math.max(1, finite(size, 52)) - layout.raise + layout.gap
}

// The view a stand-less hologram's opening is seen at on the panel,
// degrees above its plane: a projector's lens seen a little from above.
var hologramOpeningView = 28

// A hologram icon over its projector's light (Icons > Hologram, Projector
// light on), in its stand's frame: the light rises toward -y as on a
// bottom panel and the scene turns the frame as standDirection says, the
// icon itself staying upright. On every panel the light leaves a lens in
// the middle of the icon's stand's top, or in the middle of its cell where
// it has no stand (on a free panel's path and in an edge panel's row
// alike), and rises tall, the icon floating high in its widening end: on an
// edge panel it hangs out of the panel, away from the screen's edge. Where
// the lens lies and how wide it is seen; how far the light reaches and how
// wide it ends, the icon's near part in its wide end; how far the icon
// rises from its cell's middle. Its stand stands on the panel at the icon's
// place, its middle on the cell's. `above`, `below` and `across` are how
// far the whole reaches past the cell, glow and float included.
function hologramLayout(values, size, onPath, edge, fit) {
    const v = values || ({})
    const icon = Math.max(1, finite(size, 52))
    const direction = standDirection(edge, onPath)
    if (!(v.hologramIcons === true && v.hologramBeam !== false))
        return { on: false, direction: direction }
    const height = clamp(finite(v.hologramBeamHeight, 1), 0.2, 2)
    const lift = icon * height * 0.95
    const stand = pedestalLayout(v, icon, onPath === true, fit)
    let standTop = 0, opening = 0, rx = 0, ry = 0, hole = false, nearEnd = 0
    if (stand.drawn) {
        const spot = pedestalOpening(stand.kind)
        const turn = stand.tilt * Math.PI / 180
        const stretch = stand.depth / Math.max(1e-6, stand.unit)
        // The opening's middle as seen, this far under the stand's top edge.
        const under = (stand.outline.top - spot.height * stretch * Math.cos(turn)) * stand.unit
        // The stand stands on the panel (or the path) at the icon's place.
        standTop = -stand.height / 2
        opening = standTop + under
        rx = spot.radius * stand.unit
        ry = rx * Math.sin(turn)
        hole = spot.hole
        nearEnd = standTop + stand.height
    } else {
        rx = icon * 0.4
        ry = rx * Math.sin(hologramOpeningView * Math.PI / 180)
        // In the middle of the icon's cell.
        opening = 0
        nearEnd = opening + ry
    }
    const nearEdge = opening - lift
    const raise = icon / 2 - nearEdge
    const length = lift + icon * 0.42
    const startHalf = Math.max(icon * 0.08, rx * 0.95)
    const endHalf = icon * 0.59
    // Its glow and float reach past the icon and the light.
    const glow = icon * 0.3
    const farEnd = Math.min(nearEdge - icon, opening - length) - glow - icon * 0.03
    const acrossHalf = Math.max(icon / 2 + glow, rx, endHalf, stand.drawn ? stand.width / 2 : 0)
    return { on: true, direction: direction, lift: lift, raise: raise,
             stand: stand, standTop: standTop,
             opening: { y: opening, rx: rx, ry: ry, hole: hole },
             beam: { start: opening, length: length, startHalf: startHalf, endHalf: endHalf, fade: 1.6 },
             above: Math.max(0, -farEnd - icon / 2), below: Math.max(0, nearEnd + icon * 0.05 - icon / 2),
             across: Math.max(0, acrossHalf - icon / 2) }
}

// A stand turned so its axis is `axis` (a unit vector in the viewer's
// frame: x right, y up the screen, z toward the viewer), `stretch` times
// as tall as its unit width: how far its outline reaches up and down the
// screen, where its top's middle is across it, and how far any of it
// reaches below its foot along a direction given by that frame's own z
// components (`rightZ`, `upZ`, `forwardZ`: how much each of the viewer's
// axes rises off the platform). All in units of its width per unit.
function pedestalExtents(kind, stretch, axis, rightZ, upZ, forwardZ) {
    const spec = pedestalSpec(kind)
    const height = pedestalShapeHeight(kind)
    const a = normalized([finite(axis[0], 0), finite(axis[1], 1), finite(axis[2], 0)])
    // Two directions across the axis.
    let u = crossProduct(a, [0, 0, 1])
    if (Math.hypot(u[0], u[1], u[2]) < 1e-6) u = [1, 0, 0]
    u = normalized(u)
    const w = normalized(crossProduct(a, u))
    const points = spec.star
        ? [[spec.star.outer, 0], [spec.star.outer, spec.height]]
        : spec.profile
    const stretchValue = Math.max(0.01, finite(stretch, 1))
    let top = -Infinity, bottom = Infinity, lowest = Infinity, nearest = -Infinity
    for (const point of points) {
        for (let step = 0; step < 16; ++step) {
            const turn = step / 16 * Math.PI * 2
            const across = [u[0] * Math.cos(turn) + w[0] * Math.sin(turn),
                            u[1] * Math.cos(turn) + w[1] * Math.sin(turn),
                            u[2] * Math.cos(turn) + w[2] * Math.sin(turn)]
            const p = [a[0] * point[1] * stretchValue + across[0] * point[0],
                       a[1] * point[1] * stretchValue + across[1] * point[0],
                       a[2] * point[1] * stretchValue + across[2] * point[0]]
            top = Math.max(top, p[1])
            bottom = Math.min(bottom, p[1])
            nearest = Math.max(nearest, p[2])
            lowest = Math.min(lowest, p[0] * finite(rightZ, 0) + p[1] * finite(upZ, 0) + p[2] * finite(forwardZ, 1))
        }
    }
    return { top: top, bottom: bottom, topX: a[0] * height * stretchValue,
             topY: a[1] * height * stretchValue, lowest: lowest, nearest: nearest }
}

// An icon seen away from the view's middle, drawn as it is seen straight
// on. Its line of sight runs `slopeX` to the right and `slopeY` up per unit
// of depth (the camera's own axes, z toward the viewer). Slid across that
// line, every point keeping its depth, by its depth before a plane through
// the icon times the slope (x' = x - z * slopeX, y' = y - z * slopeY), it is
// drawn exactly as it would be on the view's middle, and the points in that
// plane stay where they are: what a shift lens does for something off the
// middle of a picture. Qt's nodes only turn and stretch along their own
// axes, so the slide comes as a turned stretch (`outer`, `scale`) over a
// turn (`inner`), turns as quaternions [w, x, y, z]; a slope of nothing
// leaves all three still.
function straightOnTurns(slopeX, slopeY) {
    const x = finite(slopeX, 0), y = finite(slopeY, 0)
    const slope = Math.hypot(x, y)
    if (!(slope > 1e-6))
        return { outer: [1, 0, 0, 0], scale: [1, 1, 1], inner: [1, 0, 0, 0] }
    // In the plane through the line of sight and the slope the slide
    // stretches by half + slope / 2 one way and shrinks as much the other
    // (half - slope / 2 = 1 / (half + slope / 2)), the two ways turned about
    // that plane's normal; the way across the plane stays.
    const half = Math.sqrt(1 + slope * slope / 4)
    const lean = Math.atan(slope / 2)
    const way = Math.atan2(y, x) / 2
    const before = (lean / 2 - Math.PI / 4) / 2, after = (lean / 2 + Math.PI / 4) / 2
    const cw = Math.cos(way), sw = Math.sin(way)
    const cb = Math.cos(before), sb = Math.sin(before)
    const ca = Math.cos(after), sa = Math.sin(after)
    return {
        outer: [cw * cb, sw * sb, -cw * sb, sw * cb],
        scale: [half + slope / 2, 1, half - slope / 2],
        inner: [ca * cw, sa * sw, -cw * sa, -ca * sw]
    }
}

// pedestalExtents for a stand on an edge panel, whose icon lies away from
// the screen's edge: the same outline measured with `way` (a unit
// direction in the viewer's frame, x right, y up the screen) as its up.
// `top` is how far it reaches that way, `bottom` how far back, `topX`
// where its top's middle lies across that way (to the way's right),
// `lowest` as there. With way (0, 1) it is pedestalExtents itself.
function pedestalExtentsToward(kind, stretch, axis, way, rightZ, upZ, forwardZ) {
    const wx = finite(way[0], 0), wy = finite(way[1], 1)
    const turned = function(x, y) { return [x * wy - y * wx, x * wx + y * wy] }
    const a = turned(finite(axis[0], 0), finite(axis[1], 1))
    const n = turned(finite(rightZ, 0), finite(upZ, 0))
    return pedestalExtents(kind, stretch, [a[0], a[1], finite(axis[2], 0)], n[0], n[1], forwardZ)
}

// How far a stand's outline is seen to reach along `way` (a direction on
// the screen) through a near camera, in the icon's frame: x right, y up the
// screen, z toward the viewer, the entry's place at 0. The stand is `kind`'s
// shape turned so its axis is `axis`, `scale` per unit of its radius across
// and `depth` per unit of its height up, its foot at `foot`. Each of its
// points is slid along the row by `slope` times its depth, as an edge
// panel's slant slides it (`row` the row's direction), and taken where its
// line of sight from `camera` crosses the icon's depth (0). The outline
// pedestalExtents gives is the stand's as seen from far away: under an edge
// panel's near camera a tall stand's near part is seen larger and further
// out than that. A stand reaching within a tenth of the camera's distance
// (where the scene stops following its sight lines, edgeAhead) is seen too
// large to tell: NaN.
function pedestalReachSeen(kind, axis, scale, depth, foot, row, slope, camera, way) {
    const spec = pedestalSpec(kind)
    const a = normalized([finite(axis[0], 0), finite(axis[1], 1), finite(axis[2], 0)])
    let u = crossProduct(a, [0, 0, 1])
    if (Math.hypot(u[0], u[1], u[2]) < 1e-6) u = [1, 0, 0]
    u = normalized(u)
    const w = normalized(crossProduct(a, u))
    const points = spec.star
        ? [[spec.star.outer, 0], [spec.star.outer, spec.height]]
        : spec.profile
    const across = Math.max(0, finite(scale, 1)), tall = Math.max(0, finite(depth, 1))
    const fx = finite(foot[0], 0), fy = finite(foot[1], 0), fz = finite(foot[2], 0)
    const rx = finite(row[0], 1), ry = finite(row[1], 0), lean = finite(slope, 0)
    const cx = finite(camera[0], 0), cy = finite(camera[1], 0), cz = Math.max(1e-6, finite(camera[2], 1))
    const wx = finite(way[0], 0), wy = finite(way[1], 1)
    let reach = -Infinity
    for (const point of points) {
        for (let step = 0; step < 16; ++step) {
            const turn = step / 16 * Math.PI * 2
            const c = Math.cos(turn), s = Math.sin(turn)
            const z = fz + a[2] * point[1] * tall + (u[2] * c + w[2] * s) * point[0] * across
            const x = fx + a[0] * point[1] * tall + (u[0] * c + w[0] * s) * point[0] * across - rx * lean * z
            const y = fy + a[1] * point[1] * tall + (u[1] * c + w[1] * s) * point[0] * across - ry * lean * z
            if (cz - z < 0.1 * cz)
                return NaN
            const seen = cz / (cz - z)
            reach = Math.max(reach, (cx + (x - cx) * seen) * wx + (cy + (y - cy) * seen) * wy)
        }
    }
    return reach
}

// A slant along a row, x' = x - slope * z (x along the row, z toward the
// viewer), as a node can draw it: turn(after) * stretch * turn(before),
// where turn(a) turns x toward z by a degrees in their plane and the
// stretch is `stretch` along x and `squeeze` along z (their product is 1).
// It is the slant's singular value decomposition, in closed form.
function slantParts(slope) {
    const half = finite(slope, 0) / 2
    const middle = Math.sqrt(1 + half * half), spread = Math.abs(half)
    const across = Math.atan2(-half, 0), round = Math.atan2(half, 1)
    return { before: (round - across) * 90 / Math.PI, after: (round + across) * 90 / Math.PI,
             stretch: middle + spread, squeeze: middle - spread }
}

// The Euler angles, in degrees, a Node takes for the turn (w, x, y, z),
// as [about x, about y, about z]: it turns about z, then x, then y, as
// QQuaternion::fromEulerAngles builds a turn. Turned straight up or down
// about x, the turns about y and z are one, and y takes it.
function eulerDegrees(w, x, y, z) {
    const length = Math.hypot(w, x, y, z) || 1
    const qw = w / length, qx = x / length, qy = y / length, qz = z / length
    const sine = -2 * (qy * qz - qw * qx)
    const ahead = 2 * (qx * qz + qw * qy), back = 1 - 2 * (qx * qx + qy * qy)
    const level = Math.hypot(ahead, back)
    const degrees = 180 / Math.PI
    if (level > 1e-9)
        return [Math.atan2(sine, level) * degrees, Math.atan2(ahead, back) * degrees,
                Math.atan2(2 * (qx * qy + qw * qz), 1 - 2 * (qx * qx + qz * qz)) * degrees]
    return [Math.atan2(sine, level) * degrees,
            Math.atan2((sine > 0 ? 2 : -2) * (qx * qy - qw * qz), 1 - 2 * (qy * qy + qz * qz)) * degrees, 0]
}

// The platform's shape for a layout, or null when the layout has no exact 3D
// platform. `aspect` is the layout's vertical squeeze, `sweep`/`start` an open
// path in the layout's screen degrees (y down), `sides` a polygon's count.
// Arcs, semicircles and fans are drawn about a centre below their panel's
// middle, which a centred 3D platform cannot follow, so they have none.
// One bounded solid behind an upright icon. Its front is
// z=0 and its real depth extends backwards; UVs share the IconScene texture's
// full-cell frame. Reuse MeshBuilder and the existing native mesh renderer.
// The outline of a tile shape, counter-clockwise in the tile's frame
// (a unit square, the shape at its full width).
function tileOutline(shape) {
    let outline = []
    if (shape === "diamond") outline = [[1,0], [0,1], [-1,0], [0,-1]]
    else if (shape === "hexagon") outline = [[1,0], [0.5,1], [-0.5,1], [-1,0], [-0.5,-1], [0.5,-1]]
    else {
        const radius = shape === "circle" ? 1 : shape === "square" ? 0 : shape === "squircle" ? 0.64 : 0.44
        const corners = [[1-radius,1-radius], [-1+radius,1-radius],
            [-1+radius,-1+radius], [1-radius,-1+radius]]
        for (let corner = 0; corner < 4; ++corner) {
            for (let step = 0; step <= 8; ++step) {
                const angle = (corner + step / 8) * Math.PI / 2
                const p = [corners[corner][0] + radius * Math.cos(angle),
                    corners[corner][1] + radius * Math.sin(angle)]
                const previous = outline[outline.length-1]
                if (!previous || Math.hypot(p[0]-previous[0], p[1]-previous[1]) > 1e-9) outline.push(p)
            }
        }
        if (outline.length > 1 && Math.hypot(outline[0][0]-outline[outline.length-1][0],
                outline[0][1]-outline[outline.length-1][1]) < 1e-9) outline.pop()
    }
    return outline
}

// How far a tile outline reaches from its centre in a direction: where
// the ray meets the outline polygon (the shape at its full width).
function outlineReach(outline, angle) {
    const dx = Math.cos(angle), dy = Math.sin(angle)
    let reach = 0
    for (let i = 0; i < outline.length; ++i) {
        const a = outline[i], b = outline[(i + 1) % outline.length]
        const ex = b[0] - a[0], ey = b[1] - a[1]
        const denominator = dx * ey - dy * ex
        if (Math.abs(denominator) < 1e-12) continue
        const t = (a[0] * ey - a[1] * ex) / denominator
        const u = (a[0] * dy - a[1] * dx) / denominator
        if (t > 0 && u >= -1e-9 && u <= 1 + 1e-9) reach = Math.max(reach, t)
    }
    return reach
}

// The smallest width of a tile shape, in the tile's frame (1 = half the
// cell), that holds a square whole: the icon's picture, `halfSide` either
// way from a centre moved by `offsetX` and `offsetY`. The shape's corners
// decide: a circle must be wider than the square's diagonal, a diamond
// wider still, a rounded square hardly at all.
function containingScale(shape, halfSide, offsetX, offsetY) {
    const outline = tileOutline(String(shape || "rounded"))
    const h = Math.max(0, finite(halfSide, 0.72)), ox = finite(offsetX, 0), oy = finite(offsetY, 0)
    let scale = 0
    for (const corner of [[ox - h, oy - h], [ox + h, oy - h], [ox + h, oy + h], [ox - h, oy + h]]) {
        const distance = Math.hypot(corner[0], corner[1])
        if (distance < 1e-9) continue
        const reach = outlineReach(outline, Math.atan2(corner[1], corner[0]))
        if (reach > 1e-9) scale = Math.max(scale, distance / reach)
    }
    return scale
}

// A bubble round an icon: the tile's outline risen as a dome toward the
// viewer and the same dome away, a closed shell a quarter round in
// cross-section each way, its widest at the icon's own plane, its top and
// its bottom one point each. Height is each half's, in the tile's frame
// (1 = half the cell). Normals follow the surface, texture coordinates
// its shadow.
function bubble(spec) {
    const values = spec || ({})
    const height = clamp(finite(values.height, 0.9), 0.05, 2)
    // Wider than the cell when it has to hold the icon whole.
    const diameter = clamp(finite(values.diameter, 0.92), 0.1, 2)
    const outline = tileOutline(String(values.shape || "rounded"))
    const rings = Math.max(3, Math.round(finite(values.rings, 10)))
    const mesh = new MeshBuilder()
    const count = outline.length
    const half = function(side) {
        const point = function(i, ring) {
            const angle = ring / rings * Math.PI / 2
            const across = Math.cos(angle) * diameter
            return [outline[i][0] * across, outline[i][1] * across, side * height * Math.sin(angle)]
        }
        const grid = []
        for (let ring = 0; ring < rings; ++ring) {
            const row = []
            for (let i = 0; i < count; ++i) {
                const p = point(i, ring)
                // The surface's slopes along the outline and up the dome.
                const along = subtract(point((i + 1) % count, ring), point((i + count - 1) % count, ring))
                const up = subtract(point(i, Math.min(ring + 1, rings)), point(i, Math.max(ring - 1, 0)))
                let normal = normalized(crossProduct(along, up))
                if (dot(normal, [p[0], p[1], p[2] + side * height * 0.25]) < 0) normal = normal.map(function(v) { return -v })
                row.push(mesh.vertex(p, normal, undefined, [0.5 + p[0] / 2, 0.5 + p[1] / 2]))
            }
            grid.push(row)
        }
        const apex = mesh.vertex([0, 0, side * height], [0, 0, side], undefined, [0.5, 0.5])
        for (let ring = 0; ring < rings - 1; ++ring)
            for (let i = 0; i < count; ++i) {
                const next = (i + 1) % count
                const a = grid[ring][i], b = grid[ring][next], c = grid[ring + 1][next], d = grid[ring + 1][i]
                const facing = mesh.normals[a]
                mesh.triangle(a, b, c, facing)
                mesh.triangle(a, c, d, facing)
            }
        for (let i = 0; i < count; ++i)
            mesh.triangle(grid[rings - 1][i], grid[rings - 1][(i + 1) % count], apex, [0, 0, side])
    }
    half(1)
    half(-1)
    return mesh.result({})
}

function tile(spec) {
    const values = spec || ({})
    const depth = clamp(finite(values.thickness, 0), 0, 4)
    if (depth <= 0) return null
    // Wider than the cell under a bubble that holds the icon whole.
    const diameter = clamp(finite(values.diameter, 0.92), 0.1, 2)
    const bevel = clamp(finite(values.bevel, 0), 0, Math.min(depth / 2, diameter * 0.45))
    const shape = String(values.shape || "rounded")
    const outline = tileOutline(shape)
    const rings = bevel > 0
        ? [[diameter-bevel,0], [diameter,-bevel], [diameter,-depth+bevel], [diameter-bevel,-depth]]
        : [[diameter,0], [diameter,-depth]]
    // When the two bevels meet there is no vertical wall; do not emit a
    // zero-area middle face or let it consume the scene's geometry budget.
    if (bevel > 0 && depth - 2 * bevel < 1e-9) rings.splice(2,1)
    const mesh = new MeshBuilder()
    const point = (ring, i) => [outline[i][0] * ring[0], outline[i][1] * ring[0], ring[1]]
    for (let level = 0; level < rings.length - 1; ++level) {
        for (let i = 0; i < outline.length; ++i) {
            const next = (i + 1) % outline.length
            const a = point(rings[level], i), b = point(rings[level], next)
            const c = point(rings[level+1], next), d = point(rings[level+1], i)
            let normal = normalized(crossProduct(subtract(b,a), subtract(d,a)))
            const edge = subtract(b,a), outward = [edge[1], -edge[0], 0]
            if (dot(normal,outward) < 0) normal = normal.map(v => -v)
            const v = [a,b,c,d].map(p => mesh.vertex(p, normal))
            mesh.triangle(v[0],v[1],v[2],normal)
            mesh.triangle(v[0],v[2],v[3],normal)
        }
    }
    let faceOffset = 0
    for (const [ring,normal] of [[rings[rings.length-1],[0,0,-1]], [rings[0],[0,0,1]]]) {
        if (normal[2] > 0) faceOffset = mesh.indexes.length
        const centre = mesh.vertex([0,0,ring[1]],normal)
        for (let i = 0; i < outline.length; ++i) {
            const a = mesh.vertex(point(ring,i),normal)
            const b = mesh.vertex(point(ring,(i+1)%outline.length),normal)
            if (normal[2] > 0) {
                // The front's outline shrinks by the bevel, while its source
                // remains the same full-cell tile, including its border.
                const uv = p => [0.5 + p[0] / 2 * diameter / ring[0],
                    0.5 + p[1] / 2 * diameter / ring[0]]
                mesh.uv0s[a] = uv(mesh.positions[a])
                mesh.uv0s[b] = uv(mesh.positions[b])
            }
            mesh.triangle(centre,a,b,normal)
        }
    }
    return mesh.result({faceOffset: faceOffset, faceCount: mesh.indexes.length - faceOffset})
}

function shapeForLayout(layout, polygonSides) {
    const name = String(layout || "")
    if (name === "circular" || name === "ring")
        return { kind: "ring", aspect: 1 }
    if (name === "ellipse")
        return { kind: "ring", aspect: 0.62 }
    if (name === "radial")
        return { kind: "arc", sweep: 300, start: -150 }
    const sides = { triangle: 3, square: 4, pentagon: 5, hexagon: 6, octagon: 8 }[name]
    if (sides)
        return { kind: "polygon", sides: sides }
    if (name === "polygon")
        return { kind: "polygon", sides: clamp(Math.round(finite(polygonSides, 6)), 3, 12) }
    if (name === "star")
        return { kind: "star", points: LayoutEngine.starPoints }
    if (name === "mobius")
        return { kind: "mobius" }
    return null
}

// A Möbius strip's band follows the layout's ∞ (LayoutEngine.mobiusPoint)
// with one half twist: its cross-section turns half a turn about the band's
// way along one lap, so its two loops lean opposite ways and a lap ends
// where it began, upside down. Its two strands pass the crossing this far
// apart in height, the second over the first, so the band never runs
// through itself.
var mobiusLift = 0.2
// How far a Möbius band stands above its plane at `progress` (0 to 1) of
// the way round from the crossing; 0 for every other shape.
function standLift(kind, progress) {
    return kind === "mobius" ? -mobiusLift * Math.cos(2 * Math.PI * finite(progress, 0)) : 0
}

// The star's corners on the unit circle, tips and notches in turn, the first
// tip straight up, in the order the layout walks them. Each corner carries
// the outward normals of the edges before and after it, and its mitre `m`:
// a band edge `d` out from the centre line meets its neighbour at c + m * d.
// At a sharp tip the mitre is long, so the band ends in a point there, as the
// star's own outline does.
function starCorners(points) {
    const count = 2 * clamp(Math.round(finite(points, LayoutEngine.starPoints)), 3, 12)
    const corners = []
    for (let k = 0; k < count; ++k) {
        const screen = -Math.PI / 2 + k * Math.PI * 2 / count
        const radius = k % 2 === 0 ? 1 : LayoutEngine.starNotchRadius
        corners.push({ c: [Math.cos(screen) * radius, -Math.sin(screen) * radius] })
    }
    // An edge's outward normal: across the edge, away from the star's middle,
    // which every edge of a star faces.
    const edgeNormal = function(a, b) {
        const n = normalized([b[1] - a[1], a[0] - b[0], 0])
        return n[0] * (a[0] + b[0]) + n[1] * (a[1] + b[1]) >= 0 ? n : [-n[0], -n[1], 0]
    }
    for (let k = 0; k < count; ++k) {
        const before = corners[(k + count - 1) % count].c, here = corners[k].c
        const after = corners[(k + 1) % count].c
        const n0 = edgeNormal(before, here), n1 = edgeNormal(here, after)
        const join = 1 + n0[0] * n1[0] + n0[1] * n1[1]
        corners[k].m = [(n0[0] + n1[0]) / join, (n0[1] + n1[1]) / join]
        corners[k].after = n1
    }
    return corners
}

// The radius of a shape's centre line. A polygon's band edges are mitred, so
// its corners reach further out than its edges; a polygon with few sides
// draws its centre line closer in to keep those corners within reach.
function shapeTrackRadius(shape, half) {
    // The ∞ reaches further than its radius; its loops' far ends stay
    // within reach.
    if (shape && shape.kind === "mobius")
        return Math.min(trackRadius, (reach - half - outerBevel) / LayoutEngine.mobiusReach)
    if (shape && shape.kind === "star") {
        // The tips' mitred points reach furthest out.
        const tip = starCorners(shape.points)[0]
        return Math.min(trackRadius, reach - (half + outerBevel) * Math.hypot(tip.m[0], tip.m[1]))
    }
    if (!shape || shape.kind !== "polygon")
        return trackRadius
    const sides = clamp(Math.round(finite(shape.sides, 6)), 3, 12)
    const mitre = 1 / Math.cos(Math.PI / sides)
    return Math.min(trackRadius, reach - (half + outerBevel) * mitre)
}

// Points along the platform's centre line. Each carries the point `c`, the
// direction `m` its band edges move along (an edge at offset d is at
// c + m * d) and the horizontal outward normal `n` of the faces there.
// A run is drawn as one smooth strip; corners start a new run.
function centreLine(shape, segments, radius, overhang) {
    const runs = []
    const r = finite(radius, trackRadius)
    if (shape.kind === "ring") {
        const count = Math.max(24, Math.round(finite(segments, 96)))
        const a = r, b = r * clamp(finite(shape.aspect, 1), 0.2, 1)
        const run = []
        for (let index = 0; index <= count; ++index) {
            const t = index / count * Math.PI * 2
            // An ellipse's outward normal is its gradient, not its radius.
            const n = normalized([Math.cos(t) / a, Math.sin(t) / b, 0])
            run.push({ c: [a * Math.cos(t), b * Math.sin(t)], m: [n[0], n[1]], n: n })
        }
        runs.push({ closed: true, samples: run })
    } else if (shape.kind === "polygon") {
        const sides = clamp(Math.round(finite(shape.sides, 6)), 3, 12)
        // Vertices where the layout puts them: the first straight up.
        const vertex = function(k) {
            const screen = -Math.PI / 2 + k * Math.PI * 2 / sides
            return [Math.cos(screen), -Math.sin(screen)]
        }
        const mitre = 1 / Math.cos(Math.PI / sides)
        for (let k = 0; k < sides; ++k) {
            const v0 = vertex(k), v1 = vertex(k + 1)
            const n = normalized([v0[0] + v1[0], v0[1] + v1[1], 0])
            runs.push({ closed: false, edge: true, samples: [
                { c: [v0[0] * r, v0[1] * r], m: [v0[0] * mitre, v0[1] * mitre], n: n },
                { c: [v1[0] * r, v1[1] * r], m: [v1[0] * mitre, v1[1] * mitre], n: n }] })
        }
    } else if (shape.kind === "star") {
        // One straight run per edge, as for a polygon; neighbouring runs share
        // the corner between them, so the band stays one closed surface.
        const corners = starCorners(shape.points)
        for (let k = 0; k < corners.length; ++k) {
            const from = corners[k], to = corners[(k + 1) % corners.length]
            runs.push({ closed: false, edge: true, samples: [
                { c: [from.c[0] * r, from.c[1] * r], m: from.m, n: from.after },
                { c: [to.c[0] * r, to.c[1] * r], m: to.m, n: from.after }] })
        }
    } else if (shape.kind === "mobius") {
        // One run once round, its cross-section turning with the twist: each
        // sample carries its frame, the way across the band (`across`) and
        // the way up from its face (`up`), and its height (`z`). Where the
        // run ends it meets where it began, turned over.
        const count = Math.max(96, Math.round(finite(segments, 96) * 2))
        const run = []
        for (let index = 0; index <= count; ++index) {
            const share = index / count
            const at = LayoutEngine.mobiusPoint(share, r * LayoutEngine.mobiusReach)
            const turn = at.tangent * Math.PI / 180
            // The layout's y runs down the screen; this frame's runs up.
            const way = [Math.cos(turn), -Math.sin(turn)]
            const n = [-way[1], way[0], 0]
            const twist = Math.PI * share - Math.PI / 2
            const across = [n[0] * Math.cos(twist), n[1] * Math.cos(twist), Math.sin(twist)]
            const up = [-n[0] * Math.sin(twist), -n[1] * Math.sin(twist), Math.cos(twist)]
            run.push({ c: [at.x, -at.y], z: standLift("mobius", share), across: across, up: up,
                       n: n, m: [n[0], n[1]] })
        }
        runs.push({ closed: false, twisted: true, samples: run })
    } else if (shape.kind === "bar") {
        // An edge panel's straight platform: one open run `length` either
        // side of the middle, along x or, standing, along y, its ends closed
        // as an arc's are. The band's walls are bevelled unevenly, so its
        // line runs a little off the middle for the band itself to be
        // centred.
        const half = Math.max(0.01, finite(shape.length, 1))
        const offset = -(outerBevel - innerBevel) / 2
        const count = Math.max(8, Math.round(finite(segments, 96)))
        const run = []
        for (let index = 0; index <= count; ++index) {
            const along = -half + 2 * half * index / count
            run.push(shape.vertical
                ? { c: [offset, -along], m: [1, 0], n: [1, 0, 0] }
                : { c: [along, offset], m: [0, 1], n: [0, 1, 0] })
        }
        runs.push({ closed: false, samples: run })
    } else if (shape.kind === "arc") {
        // An open path's first and last icons stand on its ends: the platform
        // runs on past them by `overhang`, so their pedestals stand on it.
        const extra = Math.max(0, finite(overhang, 0)) / r * 180 / Math.PI
        const sweep = clamp(finite(shape.sweep, 300) + 2 * extra, 10, 359)
        const start = finite(shape.start, -150) - extra
        const count = Math.max(8, Math.round(finite(segments, 96) * sweep / 360))
        const run = []
        for (let index = 0; index <= count; ++index) {
            const screen = (start + sweep * index / count) * Math.PI / 180
            const n = [Math.cos(screen), -Math.sin(screen), 0]
            run.push({ c: [n[0] * r, n[1] * r], m: [n[0], n[1]], n: n })
        }
        runs.push({ closed: false, samples: run })
    }
    return runs
}

// The band's cross-section, from the inner wall's foot over the top to the
// outer wall's foot, as (offset, height) points. `half` is half the flat
// top's width; a bend tilts the whole section about the centre line.
function profile(half, bend) {
    const inner = innerBevel, outer = outerBevel, drop = 0.045
    const slope = clamp(finite(bend, 0), -1, 1) * 0.9
    const at = function(d, z) { return [d, z + slope * d] }
    return [
        at(-half - inner, bottomHeight),
        at(-half - inner, topHeight - drop),
        at(-half, topHeight),
        at(half, topHeight),
        at(half + outer, topHeight - drop),
        at(half + outer, bottomHeight)
    ]
}

// A Möbius band's cross-section: the same turned over (half a turn about
// its middle), so where a lap ends upside down it meets where it began.
function twistedProfile(half) {
    const bevel = (innerBevel + outerBevel) / 2, depth = (topHeight - bottomHeight) / 2, drop = 0.045
    return [[-half - bevel, -depth + drop], [-half - bevel, depth - drop], [-half, depth], [half, depth],
            [half + bevel, depth - drop], [half + bevel, -depth + drop], [half, -depth], [-half, -depth]]
}
// Its faces: one colour on both faces of the band, which are one face.
var twistedFaces = [
    { from: 0, to: 1, part: "wall" },
    { from: 1, to: 2, part: "rim" },
    { from: 2, to: 3, part: "top" },
    { from: 3, to: 4, part: "rim" },
    { from: 4, to: 5, part: "wall" },
    { from: 5, to: 6, part: "rim" },
    { from: 6, to: 7, part: "top" },
    { from: 7, to: 0, part: "rim" }
]

// The faces between consecutive profile points, and which surface each is.
var profileFaces = [
    { from: 0, to: 1, part: "wall" },
    { from: 1, to: 2, part: "rim" },
    { from: 2, to: 3, part: "top" },
    { from: 3, to: 4, part: "rim" },
    { from: 4, to: 5, part: "wall" },
    { from: 5, to: 0, part: "under" }
]

// The colour of each part of the band a palette gives, [r, g, b, a].
function partColours(palette) {
    const colours = ({})
    for (const part of ["top", "rim", "wall", "under"]) {
        const value = (palette || ({}))[part]
        colours[part] = value && value.length >= 3
            ? [value[0], value[1], value[2], value.length > 3 ? value[3] : 1] : [1, 1, 1, 1]
    }
    return colours
}

// A point of a run between two of its samples, `t` of the way: on the
// straight line between them (a polygon's side stays flat), its directions
// turned between theirs.
function sampleBetween(a, b, t) {
    const mix = function(x, y) { return x + (y - x) * t }
    const result = { c: [mix(a.c[0], b.c[0]), mix(a.c[1], b.c[1])], m: [mix(a.m[0], b.m[0]), mix(a.m[1], b.m[1])],
                     n: normalized([mix(a.n[0], b.n[0]), mix(a.n[1], b.n[1]), mix(a.n[2] || 0, b.n[2] || 0)]) }
    if (a.z !== undefined) result.z = mix(a.z, b.z)
    if (a.across) result.across = normalized(a.across.map(function(v, i) { return mix(v, b.across[i]) }))
    if (a.up) result.up = normalized(a.up.map(function(v, i) { return mix(v, b.up[i]) }))
    return result
}

// A run with samples no further apart than `step`.
function refineRun(run, step) {
    const samples = [run.samples[0]]
    for (let index = 1; index < run.samples.length; ++index) {
        const a = run.samples[index - 1], b = run.samples[index]
        const distance = Math.hypot(b.c[0] - a.c[0], b.c[1] - a.c[1], (b.z || 0) - (a.z || 0))
        const parts = Math.max(1, Math.ceil(distance / step))
        for (let k = 1; k < parts; ++k)
            samples.push(sampleBetween(a, b, k / parts))
        samples.push(b)
    }
    return Object.assign({}, run, { samples: samples })
}

// A picture's relief is real geometry, cut finely enough for a stone or a
// peak to be a bump of its own: strips across the top and the underside,
// across the walls and across the rims; steps along the band of a section's
// length cut in this many at the finest, coarser only where a long band
// would pass this many points; and how far, in sections, an open run's end
// takes to rise to its full height. A theme's own mesh is cut into at most
// this many triangles.
var reliefAcross = 14
var reliefWall = 6
var reliefRim = 2
var reliefSteps = 72
var reliefPoints = 15000
var reliefEdge = 0.2
var reliefTriangles = 24000

// The platform made from `key`, the JSON text of a platform()'s spec. The last
// few shapes are kept: a look tried and taken back and panels of one shape
// find theirs made, and a new palette only colours it anew. One cut for a
// picture's relief is many times larger and is not kept.
var platformsMade = []
var platformsKept = 4
function platformFor(key) {
    const spec = JSON.parse(key)
    if (spec.relief === true) return platform(spec)
    const shapeKey = JSON.stringify(Object.assign({}, spec, { palette: null }))
    const at = platformsMade.findIndex(function(made) { return made.key === shapeKey })
    const made = at < 0 ? { key: shapeKey, platform: platform(spec) } : platformsMade.splice(at, 1)[0]
    if (at >= 0) made.platform = recoloured(made.platform, partColours(spec.palette))
    platformsMade.unshift(made)
    platformsMade.splice(platformsKept)
    return made.platform
}

// A made platform in other colours: the same one if they are its own.
function recoloured(made, colours) {
    if (!made || JSON.stringify(made.colours) === JSON.stringify(colours)) return made
    const parts = Object.keys(colours)
    return Object.assign({}, made, { colours: colours, colors: made.colors.map(function(old) {
        return colours[parts.find(function(part) { return made.colours[part] === old })]
    }) })
}

// A generated platform. `spec`: shape (from shapeForLayout), band (half the
// flat top's width, 0.06 to 0.16 of the outer radius), bend (-1 to 1, the
// top tilting outward up or down about the icons' line), segments, and a
// palette of [r, g, b, a] colours for top, rim, wall and under. The rim faces
// come last, as their own index range (`rimOffset`, `rimCount`), so they can
// carry a glowing material of their own. With `relief` the platform is
// built for a picture's relief instead (reliefPlatform).
function platform(spec) {
    const options = spec || ({})
    const shape = options.shape
    if (!shape || ["ring", "polygon", "star", "arc", "mobius", "bar"].indexOf(shape.kind) < 0)
        return null
    const half = clamp(finite(options.band, 0.11), minimumBand, maximumBand)
    const twisted = shape.kind === "mobius"
    const section = twisted ? twistedProfile(half) : profile(half, options.bend)
    const faces = twisted ? twistedFaces : profileFaces
    const track = shapeTrackRadius(shape, half)
    const relief = options.relief === true
    let runs = centreLine(shape, options.segments, track, half + outerBevel)
    const body = new MeshBuilder()
    const rimFaces = []
    // Texture coordinates: the texture wraps round the band the way a label
    // wraps round a tin. Across the band, v runs along the cross-section
    // from the inner wall's foot (0) over the top to the outer wall's foot
    // (1), so every face carries the texture, with its middle on the top.
    // Along the band, u runs 0..1 over each run; the mesh's `textureRepeats`
    // says how many whole repeats of the texture that is (as many as keep
    // its scale the same both ways, so a ring closes without a seam), for
    // the texture's own horizontal scale.
    const sectionLengths = [0]
    for (let index = 1; index < section.length; ++index)
        sectionLengths.push(sectionLengths[index - 1]
            + Math.hypot(section[index][0] - section[index - 1][0], section[index][1] - section[index - 1][1]))
    const sectionLength = Math.max(1e-6, sectionLengths[sectionLengths.length - 1]
        + (twisted ? Math.hypot(section[0][0] - section[section.length - 1][0],
                                section[0][1] - section[section.length - 1][1]) : 0))
    // A twisted band's v repeats on each half of its section, so the
    // texture meets itself where the band turns over.
    const across = function(pointIndex) {
        const share = pointIndex >= section.length ? 1 : sectionLengths[pointIndex] / sectionLength
        return twisted ? 1 - Math.abs(2 * ((2 * share) % 1) - 1) : share
    }
    const runLengths = function(run) {
        const lengths = [0]
        for (let index = 1; index < run.samples.length; ++index) {
            const a = run.samples[index - 1].c, b = run.samples[index].c
            lengths.push(lengths[index - 1] + Math.hypot(b[0] - a[0], b[1] - a[1]))
        }
        return lengths
    }
    const runRepeats = function(run) {
        const lengths = runLengths(run)
        return Math.max(1, Math.round(Math.max(1e-6, lengths[lengths.length - 1]) / sectionLength))
    }
    let textureRepeats = 1
    for (const run of runs)
        textureRepeats = Math.max(textureRepeats, runRepeats(run))
    if (relief)
        return reliefPlatform(options, shape, half, twisted, section, faces, track, runs, sectionLength, across)
    const topFace = faces.find(function(face) { return face.part === "top" }) || null
    const colours = partColours(options.palette)
    const addFace = function(mesh, run, face) {
        const from = section[face.from], to = section[face.to]
        // The section runs clockwise (up the inner wall, over the top, down
        // the outer wall, back underneath), so a face's outward normal in
        // the section plane is its direction turned by +90 degrees.
        const along = [to[0] - from[0], to[1] - from[1]]
        const sectionNormal = normalized([-along[1], along[0], 0])
        const color = colours[face.part]
        // The underside runs back from the outer foot to the inner one.
        let vFrom = face.part === "under" ? 1 : across(face.from)
        let vTo = face.part === "under" ? 0 : twisted && face.to === 0 ? across(section.length) : across(face.to)
        // A material (an aurora, plasma, water) is worn the same all round:
        // the walls, the rims between them and the top, and the underside
        // each show what the top shows, so every face is that material and
        // no strip of another part of the picture draws a line.
        if (options.allRound === true && !twisted && topFace && face.part !== "top") {
            vFrom = across(topFace.from)
            vTo = across(topFace.to)
        }
        const lengths = runLengths(run)
        const total = Math.max(1e-6, lengths[lengths.length - 1])
        // A shorter run (a polygon's side) uses that share of the repeats.
        const share = runRepeats(run) / textureRepeats
        const strip = []
        const count = run.samples.length
        for (let index = 0; index < count; ++index) {
            const sample = run.samples[index]
            // A twisted band's section stands in its own frame there.
            const normal = sample.across
                ? normalized([sample.across[0] * sectionNormal[0] + sample.up[0] * sectionNormal[1],
                              sample.across[1] * sectionNormal[0] + sample.up[1] * sectionNormal[1],
                              sample.across[2] * sectionNormal[0] + sample.up[2] * sectionNormal[1]])
                : [sample.n[0] * sectionNormal[0], sample.n[1] * sectionNormal[0], sectionNormal[1]]
            const point = sample.across
                ? function(p) {
                    return [sample.c[0] + sample.across[0] * p[0] + sample.up[0] * p[1],
                            sample.c[1] + sample.across[1] * p[0] + sample.up[1] * p[1],
                            sample.z + sample.across[2] * p[0] + sample.up[2] * p[1]]
                }
                : function(p) {
                    return [sample.c[0] + sample.m[0] * p[0], sample.c[1] + sample.m[1] * p[0], p[1]]
                }
            const u = lengths[index] / total * share
            // The path's direction here, where the texture's u runs.
            const before = run.samples[index > 0 ? index - 1 : (run.closed ? count - 2 : 0)]
            const after = run.samples[index + 1 < count ? index + 1 : (run.closed ? 1 : count - 1)]
            const tangent = [after.c[0] - before.c[0], after.c[1] - before.c[1], (after.z || 0) - (before.z || 0)]
            strip.push([mesh.vertex(point(from), normal, color, [u, vFrom], tangent),
                        mesh.vertex(point(to), normal, color, [u, vTo], tangent), normal])
        }
        for (let index = 0; index + 1 < strip.length; ++index) {
            const a = strip[index], b = strip[index + 1]
            const facing = normalized([a[2][0] + b[2][0], a[2][1] + b[2][1], a[2][2] + b[2][2]])
            mesh.triangle(a[0], b[0], b[1], facing)
            mesh.triangle(a[0], b[1], a[1], facing)
        }
    }
    for (const run of runs)
        for (const face of faces)
            if (face.part === "rim") rimFaces.push({ run: run, face: face })
            else addFace(body, run, face)
    // An open arc is closed at both ends by its cross-section; a twisted
    // band's ends meet each other.
    for (const run of runs) {
        if (run.closed || run.edge || run.twisted) continue
        const ends = [{ sample: run.samples[0], next: run.samples[1], sign: -1 },
                      { sample: run.samples[run.samples.length - 1],
                        next: run.samples[run.samples.length - 2], sign: -1 }]
        for (const end of ends) {
            const tangent = normalized([end.next.c[0] - end.sample.c[0], end.next.c[1] - end.sample.c[1], 0])
            const facing = [tangent[0] * end.sign, tangent[1] * end.sign, 0]
            const color = colours.wall
            const points = section.map(function(p) {
                return body.vertex([end.sample.c[0] + end.sample.m[0] * p[0],
                                    end.sample.c[1] + end.sample.m[1] * p[0], p[1]], facing, color,
                                   null, [end.sample.m[0], end.sample.m[1], 0])
            })
            for (let index = 1; index + 1 < points.length; ++index)
                body.triangle(points[0], points[index], points[index + 1], facing)
        }
    }
    const rimOffset = body.indexes.length
    for (const item of rimFaces)
        addFace(body, item.run, item.face)
    let reachX = 0, reachY = 0
    for (const point of body.positions) {
        reachX = Math.max(reachX, Math.abs(point[0]))
        reachY = Math.max(reachY, Math.abs(point[1]))
    }
    return body.result({
        reachX: reachX,
        reachY: reachY,
        rimOffset: rimOffset,
        rimCount: body.indexes.length - rimOffset,
        shape: shape.kind,
        band: half,
        track: track,
        textureRepeats: textureRepeats,
        colours: colours
    })
}

// A platform wearing a picture in relief (platform() with `relief`). The
// band's whole cross-section is one strip of points shared from face to
// face, its corners rounded, so the picture's bumps rise over the band's
// edges as well, as on a terrace of stones, and no edge of it is drawn on
// its own (there is no rim range). Its faces are cut in strips across (the
// top and the underside finely, the walls and the rims less) and its runs
// in steps along. The texture runs on round a polygon's or a star's
// corners, where both sides take the way out between them, so the band
// rises there as one. Each point carries in uv1's x how far it may rise:
// all the way, but toward an open end (an arc's, or where a Möbius strip
// meets itself turned over) nothing; its binormal is where the texture's v
// grows. The result also says the texture's length along (`alongLength`)
// and across (`sectionLength`).
function reliefPlatform(options, shape, half, twisted, section, faces, track, runs, sectionLength, across) {
    const ease = function(s) {
        const x = clamp(s, 0, 1)
        return x * x * (3 - 2 * x)
    }
    const partsOf = function(face) {
        return face.part === "top" || face.part === "under" ? reliefAcross
            : face.part === "wall" ? reliefWall : reliefRim
    }
    // The way out of each face, in the section's plane: its direction from
    // its first corner to its last turned by +90 degrees (the section runs
    // clockwise).
    const faceNormals = faces.map(function(face) {
        const from = section[face.from], to = section[face.to]
        return normalized([-(to[1] - from[1]), to[0] - from[0], 0])
    })
    // The loop of points round the section, each with v as the faces have
    // it and its way out, a corner's between its two faces'.
    const loop = []
    for (let f = 0; f < faces.length; ++f) {
        const face = faces[f], parts = partsOf(face)
        const from = section[face.from], to = section[face.to]
        const vFrom = face.part === "under" ? 1 : across(face.from)
        const vTo = face.part === "under" ? 0 : twisted && face.to === 0 ? across(section.length) : across(face.to)
        const before = faceNormals[(f + faces.length - 1) % faces.length]
        for (let k = 0; k < parts; ++k) {
            const t = k / parts
            loop.push({
                p: k === 0 ? from : [from[0] + (to[0] - from[0]) * t, from[1] + (to[1] - from[1]) * t],
                v: vFrom + (vTo - vFrom) * t,
                n: k === 0 ? normalized([before[0] + faceNormals[f][0], before[1] + faceNormals[f][1], 0])
                           : faceNormals[f]
            })
        }
    }
    // Steps along the band: a 72nd of a section at the finest, coarser on a
    // band so long that the finest would pass reliefPoints points. Each of
    // the band's own segments is cut into whole steps, which can add one
    // more each.
    let plainLength = 0, segments = 0
    for (const run of runs)
        for (let index = 1; index < run.samples.length; ++index) {
            const a = run.samples[index - 1], b = run.samples[index]
            plainLength += Math.hypot(b.c[0] - a.c[0], b.c[1] - a.c[1], (b.z || 0) - (a.z || 0))
            ++segments
        }
    const samples = Math.max(segments + 1, reliefPoints / loop.length - segments)
    const step = Math.max(sectionLength / reliefSteps, plainLength / samples)
    runs = runs.map(function(run) { return refineRun(run, step) })
    // Where v grows at each point of the loop, in the section's plane.
    for (let i = 0; i < loop.length; ++i) {
        const prev = loop[(i + loop.length - 1) % loop.length], next = loop[(i + 1) % loop.length]
        const grows = next.v >= prev.v ? 1 : -1
        loop[i].a = [(next.p[0] - prev.p[0]) * grows, (next.p[1] - prev.p[1]) * grows]
    }
    const runLengths = function(run) {
        const lengths = [0]
        for (let index = 1; index < run.samples.length; ++index) {
            const a = run.samples[index - 1], b = run.samples[index]
            lengths.push(lengths[index - 1] + Math.hypot(b.c[0] - a.c[0], b.c[1] - a.c[1]))
        }
        return lengths
    }
    const totals = runs.map(function(run) { const lengths = runLengths(run); return lengths[lengths.length - 1] })
    const alongLength = Math.max(1e-6, totals.reduce(function(sum, total) { return sum + total }, 0))
    // A polygon's or a star's sides close on each other.
    const sides = runs.length > 1 && runs.every(function(run) { return run.edge === true })
    const textureRepeats = Math.max(1, Math.round(alongLength / sectionLength))
    const body = new MeshBuilder()
    let start = 0
    for (let r = 0; r < runs.length; ++r) {
        const run = runs[r], lengths = runLengths(run), total = Math.max(1e-6, totals[r])
        const count = run.samples.length
        const columns = []
        for (let index = 0; index < count; ++index) {
            const sample = run.samples[index]
            // A side's ends take the way out between it and its neighbour.
            const outward = sides && (index === 0 || index === count - 1)
                ? normalized([sample.m[0], sample.m[1], 0]) : sample.n
            const place = sample.across
                ? function(p) {
                    return [sample.c[0] + sample.across[0] * p[0] + sample.up[0] * p[1],
                            sample.c[1] + sample.across[1] * p[0] + sample.up[1] * p[1],
                            sample.z + sample.across[2] * p[0] + sample.up[2] * p[1]]
                }
                : function(p) {
                    return [sample.c[0] + sample.m[0] * p[0], sample.c[1] + sample.m[1] * p[0], p[1]]
                }
            const facing = function(n) {
                return sample.across
                    ? normalized([sample.across[0] * n[0] + sample.up[0] * n[1],
                                  sample.across[1] * n[0] + sample.up[1] * n[1],
                                  sample.across[2] * n[0] + sample.up[2] * n[1]])
                    : normalized([outward[0] * n[0], outward[1] * n[0], n[1]])
            }
            const u = (start + lengths[index]) / alongLength
            const before = run.samples[index > 0 ? index - 1 : (run.closed ? count - 2 : 0)]
            const after = run.samples[index + 1 < count ? index + 1 : (run.closed ? 1 : count - 1)]
            const tangent = [after.c[0] - before.c[0], after.c[1] - before.c[1], (after.z || 0) - (before.z || 0)]
            const rise = run.closed || sides ? 1
                : ease(Math.min(lengths[index], total - lengths[index]) / (sectionLength * reliefEdge))
            const column = loop.map(function(point) {
                const at = place(point.p)
                const toward = place([point.p[0] + point.a[0], point.p[1] + point.a[1]])
                return body.vertex(at, facing(point.n), null, [u, point.v], tangent, [rise, 0], subtract(toward, at))
            })
            columns.push({ ids: column, normals: loop.map(function(point) { return facing(point.n) }) })
        }
        for (let index = 0; index + 1 < columns.length; ++index) {
            const a = columns[index], b = columns[index + 1]
            for (let k = 0; k < loop.length; ++k) {
                const next = (k + 1) % loop.length
                const n = normalized([a.normals[k][0] + a.normals[next][0] + b.normals[k][0] + b.normals[next][0],
                                      a.normals[k][1] + a.normals[next][1] + b.normals[k][1] + b.normals[next][1],
                                      a.normals[k][2] + a.normals[next][2] + b.normals[k][2] + b.normals[next][2]])
                body.triangle(a.ids[k], b.ids[k], b.ids[next], n)
                body.triangle(a.ids[k], b.ids[next], a.ids[next], n)
            }
        }
        start += total
        // An open arc is closed at both ends by its cross-section, fanned
        // from its middle; nothing rises there.
        if (run.closed || run.edge || run.twisted)
            continue
        for (const end of [{ sample: run.samples[0], next: run.samples[1] },
                           { sample: run.samples[count - 1], next: run.samples[count - 2] }]) {
            const along = normalized([end.next.c[0] - end.sample.c[0], end.next.c[1] - end.sample.c[1], 0])
            const out = [-along[0], -along[1], 0]
            const capVertex = function(p) {
                return body.vertex([end.sample.c[0] + end.sample.m[0] * p[0],
                                    end.sample.c[1] + end.sample.m[1] * p[0], p[1]], out, null,
                                   null, [end.sample.m[0], end.sample.m[1], 0], [0, 0])
            }
            const middle = capVertex([loop.reduce(function(sum, point) { return sum + point.p[0] }, 0) / loop.length,
                                      loop.reduce(function(sum, point) { return sum + point.p[1] }, 0) / loop.length])
            const points = loop.map(function(point) { return capVertex(point.p) })
            for (let index = 0; index < points.length; ++index)
                body.triangle(middle, points[index], points[(index + 1) % points.length], out)
        }
    }
    let reachX = 0, reachY = 0
    for (const point of body.positions) {
        reachX = Math.max(reachX, Math.abs(point[0]))
        reachY = Math.max(reachY, Math.abs(point[1]))
    }
    return body.result({
        reachX: reachX,
        reachY: reachY,
        rimOffset: body.indexes.length,
        rimCount: 0,
        shape: shape.kind,
        band: half,
        track: track,
        textureRepeats: textureRepeats,
        sectionLength: sectionLength,
        alongLength: alongLength,
        meshStep: step
    })
}

// A theme's own mesh cut for a picture's relief (PictureRelief): every
// triangle cut alike, so that neighbours share every point on the edge
// between them, their sides at most `step` long where that stays within
// reliefTriangles. A point two faces share (an edge where they meet at an
// angle) moves the one way between theirs, so the faces stay joined however
// far it moves, and the surface's edges move with the relief like the rest,
// rounded, as a generated band's do. Every point may move all the way
// (uv1's x is 1), and uv1's y says which of the mesh's planes a picture
// is laid on each face from (boxFace). Its texture coordinates are the
// theme's own.
// `limit`, when given, caps the cut mesh's triangles below reliefTriangles
// (a stand is drawn once per icon).
// Which of a mesh's three planes a picture is laid on a face from: the one
// the face mostly faces (0 across z, 1 across x, 2 across y).
function boxFace(normal) {
    const x = Math.abs(normal[0]), y = Math.abs(normal[1]), z = Math.abs(normal[2])
    return z >= x && z >= y ? 0 : x >= y ? 1 : 2
}

// Whether a stand's shape is round about its axis (a plain lathe), so it
// looks the same however far it turns.
function pedestalIsRound(kind) {
    const spec = pedestalSpec(kind)
    return !spec.star && !spec.sides && !spec.rounded
}

// The outline of a stand's flat top, as its mesh of `segments` steps round
// draws it: the rings of points ([x, y], the shape's units) round the faces
// at its greatest height that face up, each ring once round; a ring's hole
// (a Ring stand's) is a ring of its own. Null for a shape whose top is not
// flat (a dome, an orb).
function pedestalTopOutline(kind, segments) {
    const mesh = pedestalShape(kind, segments || 16)
    if (!mesh || !mesh.positions || !mesh.indexes) return null
    const P = mesh.positions, I = mesh.indexes
    let top = -Infinity
    for (const point of P) top = Math.max(top, point[2])
    const pointKey = function(p) { return Math.round(p[0] * 1e5) + "," + Math.round(p[1] * 1e5) }
    const points = {}
    const sides = {}
    for (let t = 0; t + 2 < I.length; t += 3) {
        const a = P[I[t]], b = P[I[t + 1]], c = P[I[t + 2]]
        const n = normalized(crossProduct(subtract(b, a), subtract(c, a)))
        if (!(n[2] > 0.98 && a[2] > top - 1e-4 && b[2] > top - 1e-4 && c[2] > top - 1e-4)) continue
        for (const [p, q] of [[a, b], [b, c], [c, a]]) {
            const kp = pointKey(p), kq = pointKey(q)
            if (kp === kq) continue
            points[kp] = [p[0], p[1]]
            points[kq] = [q[0], q[1]]
            const key = kp < kq ? kp + "|" + kq : kq + "|" + kp
            sides[key] = sides[key] ? { count: sides[key].count + 1, from: kp, to: kq } : { count: 1, from: kp, to: kq }
        }
    }
    // The outline: the sides no other top face shares, joined end to end.
    const next = {}
    for (const key of Object.keys(sides))
        if (sides[key].count === 1) {
            const side = sides[key]
            ;(next[side.from] = next[side.from] || []).push(side.to)
            ;(next[side.to] = next[side.to] || []).push(side.from)
        }
    const rings = []
    const used = {}
    for (const start of Object.keys(next)) {
        if (used[start]) continue
        const ring = []
        let at = start, before = null
        while (at !== undefined && !used[at]) {
            used[at] = true
            ring.push(points[at])
            const onward = (next[at] || []).filter(function(k) { return k !== before && !used[k] })
            before = at
            at = onward[0]
        }
        if (ring.length >= 3) rings.push(ring)
    }
    return rings.length ? rings : null
}

// A stand's mesh with only its top cut finely, for a decoration's relief to
// stand out of it (StandDecoration3D): each triangle at the mesh's greatest
// height and facing up cut into as many rows along each side as about
// `limit` triangles for the whole top allow (at most sixteen), the rest kept
// as it is, every point keeping its normal, texture coordinates and
// directions, so its edges stay sharp. uv1's x says how far each point may
// rise or sink with the relief: fully inside the top, not at all on its
// outline (where the uncut sides meet it, which so stay closed) nor off it,
// nor anywhere when the top is cut into fewer than three rows (a lone
// point would rise as a cone).
function topReliefMesh(mesh, limit) {
    if (!mesh || !mesh.positions || !mesh.indexes || mesh.indexes.length < 3)
        return mesh
    const P = mesh.positions, N = mesh.normals || [], U = mesh.uv0s || []
    const T = mesh.tangents || [], B = mesh.binormals || [], I = mesh.indexes
    let top = -Infinity
    for (const point of P)
        top = Math.max(top, point[2])
    const faceOf = function(t) {
        const a = P[I[t]], b = P[I[t + 1]], c = P[I[t + 2]]
        return crossProduct(subtract(b, a), subtract(c, a))
    }
    const onTop = function(t) {
        const n = normalized(faceOf(t))
        return n[2] > 0.98 && P[I[t]][2] > top - 1e-4 && P[I[t + 1]][2] > top - 1e-4 && P[I[t + 2]][2] > top - 1e-4
    }
    let topTriangles = 0
    for (let t = 0; t + 2 < I.length; t += 3)
        if (onTop(t)) ++topTriangles
    if (topTriangles === 0)
        return mesh
    const cuts = Math.max(1, Math.min(16, Math.floor(Math.sqrt(Math.max(0, finite(limit, 6000)) / topTriangles))))
    const rises = cuts >= 3
    const mix = function(list, ia, ib, ic, q, s, r) {
        const a = list[ia], b = list[ib], c = list[ic]
        return a.length > 2 ? [a[0] * q + b[0] * s + c[0] * r, a[1] * q + b[1] * s + c[1] * r, a[2] * q + b[2] * s + c[2] * r]
                            : [a[0] * q + b[0] * s + c[0] * r, a[1] * q + b[1] * s + c[1] * r]
    }
    const textured = U.length === P.length, turned = T.length === P.length && B.length === P.length
    // The top's outline: the sides of its triangles no other top triangle
    // shares.
    const pointKey = function(p) {
        return Math.round(p[0] * 1e5) + "," + Math.round(p[1] * 1e5) + "," + Math.round(p[2] * 1e5)
    }
    const sideKey = function(a, b) {
        const ka = pointKey(P[a]), kb = pointKey(P[b])
        return ka < kb ? ka + "|" + kb : kb + "|" + ka
    }
    const topSides = {}
    for (let t = 0; t + 2 < I.length; t += 3)
        if (onTop(t))
            for (const [a, b] of [[I[t], I[t + 1]], [I[t + 1], I[t + 2]], [I[t + 2], I[t]]])
                topSides[sideKey(a, b)] = (topSides[sideKey(a, b)] || 0) + 1
    const outline = function(a, b) { return topSides[sideKey(a, b)] === 1 }
    const out = new MeshBuilder()
    for (let t = 0; t + 2 < I.length; t += 3) {
        const ia = I[t], ib = I[t + 1], ic = I[t + 2]
        const facing = faceOf(t)
        const top = onTop(t)
        const rows = top ? cuts : 1
        // Which of its sides lie on the top's outline: opposite C (r = 0),
        // opposite B (s = 0), opposite A (q = 0).
        const edgeAB = top && outline(ia, ib), edgeAC = top && outline(ia, ic), edgeBC = top && outline(ib, ic)
        const ids = []
        for (let j = 0; j <= rows; ++j) {
            const row = []
            for (let i = 0; i + j <= rows; ++i) {
                const s = i / rows, r = j / rows, q = 1 - s - r
                const onOutline = (edgeAB && j === 0) || (edgeAC && i === 0) || (edgeBC && i + j === rows)
                row.push(out.vertex(mix(P, ia, ib, ic, q, s, r),
                                    N.length === P.length ? mix(N, ia, ib, ic, q, s, r) : facing, null,
                                    textured ? mix(U, ia, ib, ic, q, s, r) : null,
                                    turned ? mix(T, ia, ib, ic, q, s, r) : null,
                                    [rises && top && !onOutline ? 1 : 0, 0],
                                    turned ? mix(B, ia, ib, ic, q, s, r) : null))
            }
            ids.push(row)
        }
        for (let j = 0; j < rows; ++j)
            for (let i = 0; i + j < rows; ++i) {
                out.triangle(ids[j][i], ids[j][i + 1], ids[j + 1][i], facing)
                if (i + j + 1 < rows)
                    out.triangle(ids[j][i + 1], ids[j + 1][i + 1], ids[j + 1][i], facing)
            }
    }
    const extra = { topCuts: cuts }
    for (const key of Object.keys(mesh))
        if (["positions", "normals", "uv0s", "indexes", "colors", "tangents", "binormals", "uv1s"].indexOf(key) < 0)
            extra[key] = mesh[key]
    return out.result(extra)
}

function reliefMesh(mesh, step, limit) {
    if (!mesh || !mesh.positions || !mesh.normals || !mesh.indexes
            || mesh.normals.length !== mesh.positions.length)
        return null
    const P = mesh.positions, U = mesh.uv0s || []
    const I = mesh.indexes
    const triangles = Math.floor(I.length / 3)
    if (triangles < 1)
        return null
    const pointKey = function(p) {
        return Math.round(p[0] * 1e5) + "," + Math.round(p[1] * 1e5) + "," + Math.round(p[2] * 1e5)
    }
    let longest = 0
    const faceNormals = []
    for (let t = 0; t < triangles; ++t) {
        const a = P[I[3 * t]], b = P[I[3 * t + 1]], c = P[I[3 * t + 2]]
        faceNormals.push(normalized(crossProduct(subtract(b, a), subtract(c, a))))
        for (const [p, q] of [[a, b], [b, c], [c, a]])
            longest = Math.max(longest, Math.hypot(q[0] - p[0], q[1] - p[1], q[2] - p[2]))
    }
    const cuts = Math.max(1, Math.min(Math.ceil(longest / Math.max(1e-6, finite(step, 0.015))),
                                      Math.floor(Math.sqrt(finite(limit, reliefTriangles) / triangles))))
    const grid = function(t, visit) {
        const A = P[I[3 * t]], B = P[I[3 * t + 1]], C = P[I[3 * t + 2]]
        for (let j = 0; j <= cuts; ++j)
            for (let i = 0; i + j <= cuts; ++i) {
                const s = i / cuts, r = j / cuts, q = 1 - s - r
                visit(i, j, s, r, q, [A[0] * q + B[0] * s + C[0] * r, A[1] * q + B[1] * s + C[1] * r,
                                      A[2] * q + B[2] * s + C[2] * r])
            }
    }
    // The way each point moves: its face's, or for a point faces share, the
    // way between theirs.
    const ways = {}
    for (let t = 0; t < triangles; ++t) {
        const n = faceNormals[t]
        grid(t, function(i, j, s, r, q, p) {
            const key = pointKey(p)
            const way = ways[key] || (ways[key] = { sum: [0, 0, 0], faces: [] })
            if (way.faces.indexOf(t) < 0) {
                way.faces.push(t)
                way.sum = [way.sum[0] + n[0], way.sum[1] + n[1], way.sum[2] + n[2]]
            }
        })
    }
    const out = new MeshBuilder()
    for (let t = 0; t < triangles; ++t) {
        const ia = I[3 * t], ib = I[3 * t + 1], ic = I[3 * t + 2]
        const UA = U[ia] || [0, 0], UB = U[ib] || [0, 0], UC = U[ic] || [0, 0]
        const textured = U.length === P.length
        const ids = []
        for (let j = 0; j <= cuts; ++j)
            ids.push([])
        const facing = faceNormals[t]
        // The plane the picture is laid on this face from, the same for all
        // its points, so no face is torn between two sides.
        const box = boxFace(facing)
        grid(t, function(i, j, s, r, q, p) {
            const way = ways[pointKey(p)]
            ids[j].push(out.vertex(p, normalized(way.sum), null,
                                   textured ? [UA[0] * q + UB[0] * s + UC[0] * r, UA[1] * q + UB[1] * s + UC[1] * r]
                                            : null, null, [1, box]))
        })
        for (let j = 0; j < cuts; ++j)
            for (let i = 0; i + j < cuts; ++i) {
                out.triangle(ids[j][i], ids[j][i + 1], ids[j + 1][i], facing)
                if (i + j + 1 < cuts)
                    out.triangle(ids[j][i + 1], ids[j + 1][i + 1], ids[j + 1][i], facing)
            }
    }
    const extra = { meshStep: longest / cuts }
    for (const key of Object.keys(mesh))
        if (["positions", "normals", "uv0s", "indexes", "colors", "tangents", "binormals", "uv1s"].indexOf(key) < 0)
            extra[key] = mesh[key]
    return out.result(extra)
}

// Where an icon stands on a generated platform: the layout's own position,
// relative to the track's centre and radius, carried onto the centre line
// (`track`, the platform's own). Every generated shape is its layout's path
// scaled to that radius, so the scaled position lies exactly on it.
function standPoint(offsetX, offsetY, layoutRadius, track) {
    const radius = Math.max(1e-6, finite(layoutRadius, 1))
    const centre = finite(track, trackRadius)
    return [offsetX / radius * centre, offsetY / radius * centre]
}

// An edge panel's platform tilted about the panel's edge (PanelScene3D's
// edgeFrame), as a node's parts, y up: its top in the panel's own plane,
// turned by `tilt` degrees about the edge that stays in that plane - the
// screen's edge when its far side goes in toward the screen's middle, the
// panel's inner edge when it leans the other way (below 0). Its near wall
// (`wall` deep) then shows past that edge, so it moves in by as much; where
// its far side would still reach out of the panel, `across` thick, the whole
// is drawn a little smaller. The icons' line is the frame's own middle: it
// stands `rowShift` from the panel's toward the screen's edge. `distance`:
// the camera's from the panel's plane; `top`: the platform's top.
function edgeFrame(edge, across, rowShift, tilt, distance, wall, top) {
    const inward = ({ bottom: [0, 1], top: [0, -1], left: [1, 0], right: [-1, 0] })[edge]
    if (!inward) return null
    const theta = Math.abs(tilt) * Math.PI / 180, sine = Math.sin(theta), cosine = Math.cos(theta)
    const side = tilt < 0 ? -1 : 1
    // From the icons' line to the edge it turns about.
    const hinge = across / 2 - side * rowShift
    const reach = (across * cosine + wall * sine) * distance - (across - hinge) * across * sine
    const scale = reach > across * distance ? across * distance / reach : 1
    const at = side * (scale * wall * sine - hinge)
    return {
        position: [inward[0] * at, inward[1] * at, 0],
        pivot: [-side * inward[0] * hinge, -side * inward[1] * hinge, top],
        turn: [-inward[1] * tilt, inward[0] * tilt, 0],
        scale: scale
    }
}

// The box all of a tilted edge panel's `box` ([least x, y, z, greatest x, y,
// z] in the platform's frame, y up) is seen in: pixels from the view's
// middle, y down. What comes near the camera is taken as a tenth of its
// distance away.
function edgeSeenBox(frame, distance, box) {
    const ax = frame.turn[0] * Math.PI / 180, ay = frame.turn[1] * Math.PI / 180
    const seen = { left: Infinity, top: Infinity, right: -Infinity, bottom: -Infinity }
    for (let corner = 0; corner < 8; ++corner) {
        const x = (box[corner & 1 ? 3 : 0] - frame.pivot[0]) * frame.scale
        const y = (box[corner & 2 ? 4 : 1] - frame.pivot[1]) * frame.scale
        const z = (box[corner & 4 ? 5 : 2] - frame.pivot[2]) * frame.scale
        // It turns about one axis only, x or y.
        const up = y * Math.cos(ax) - z * Math.sin(ax), near = y * Math.sin(ax) + z * Math.cos(ax)
        const across = x * Math.cos(ay) + near * Math.sin(ay), toward = near * Math.cos(ay) - x * Math.sin(ay)
        const factor = distance / Math.max(distance / 10, distance - toward - frame.position[2])
        const px = (across + frame.position[0]) * factor, py = -(up + frame.position[1]) * factor
        seen.left = Math.min(seen.left, px)
        seen.right = Math.max(seen.right, px)
        seen.top = Math.min(seen.top, py)
        seen.bottom = Math.max(seen.bottom, py)
    }
    return seen
}

// Fold the rear half about its top's horizontal diameter.
// Positive is up, negative down, bounded to a right angle. Mesh vertices and
// icon feet use this same transform, so the icons stay on the platform.
function foldPoint(point, fold, hingeHeight) {
    const turn = clamp(finite(fold, 0), -1, 1) * Math.PI / 2
    if (point[1] <= 0 || Math.abs(turn) < 1e-9) return point.slice()
    const hinge = finite(hingeHeight, topHeight), z = point[2] - hinge
    return [point[0], point[1] * Math.cos(turn) - z * Math.sin(turn),
            hinge + point[1] * Math.sin(turn) + z * Math.cos(turn)]
}

function foldVector(vector, atPoint, fold) {
    const turn = clamp(finite(fold, 0), -1, 1) * Math.PI / 2
    if (atPoint[1] <= 0 || Math.abs(turn) < 1e-9) return vector.slice()
    return [vector[0], vector[1] * Math.cos(turn) - vector[2] * Math.sin(turn),
            vector[1] * Math.sin(turn) + vector[2] * Math.cos(turn)]
}

function foldMesh(mesh, fold, hingeHeight) {
    if (!mesh || !mesh.positions || !mesh.indexes) return null
    if (Math.abs(clamp(finite(fold, 0), -1, 1)) < 1e-9) return mesh
    if (mesh.indexes.length > 262144) return null
    const result = Object.assign({}, mesh, {positions: [], normals: [], uv0s: [], indexes: []})
    if (mesh.colors) result.colors = []
    if (mesh.tangents) { result.tangents = []; result.binormals = [] }
    // A folded relief keeps its light but does not rise: each triangle has
    // points of its own here, which would part if they rose along their
    // own faces' normals.
    if (mesh.uv1s) result.uv1s = []
    // Each face keeps its winding and gets its actual deformed normal. This
    // also gives the crease a hard edge instead of an interpolated false one.
    for (let i = 0; i < mesh.indexes.length; i += 3) {
        const ids = mesh.indexes.slice(i, i + 3)
        const points = ids.map(index => foldPoint(mesh.positions[index], fold, hingeHeight))
        const normal = normalized(crossProduct(subtract(points[1], points[0]), subtract(points[2], points[0])))
        for (let j = 0; j < 3; ++j) {
            result.positions.push(points[j])
            result.normals.push(normal.slice())
            result.uv0s.push((mesh.uv0s[ids[j]] || [0, 0]).slice())
            if (mesh.colors) result.colors.push(mesh.colors[ids[j]].slice())
            if (mesh.tangents) {
                const tangent = normalized(foldVector(mesh.tangents[ids[j]], mesh.positions[ids[j]], fold))
                result.tangents.push(tangent)
                result.binormals.push(mesh.uv1s
                    ? normalized(foldVector(mesh.binormals[ids[j]], mesh.positions[ids[j]], fold))
                    : normalized(crossProduct(normal, tangent)))
            }
            if (mesh.uv1s) result.uv1s.push([0, 0])
            result.indexes.push(result.indexes.length)
        }
    }
    return result
}

// A CSS colour as [r, g, b, a] in 0..1: "#rgb", "#rrggbb", "#aarrggbb"
// (Qt's order), "rgb(...)" and "rgba(...)", the forms the look tables use.
// Anything else is null.
function parseColour(text) {
    const value = String(text || "").trim().toLowerCase()
    let match = /^#([0-9a-f]{3})$/.exec(value)
    if (match)
        return [0, 1, 2].map(function(i) { return parseInt(match[1][i] + match[1][i], 16) / 255 }).concat([1])
    match = /^#([0-9a-f]{6})$/.exec(value)
    if (match)
        return [0, 2, 4].map(function(i) { return parseInt(match[1].substr(i, 2), 16) / 255 }).concat([1])
    match = /^#([0-9a-f]{2})([0-9a-f]{6})$/.exec(value)
    if (match)
        return [0, 2, 4].map(function(i) { return parseInt(match[2].substr(i, 2), 16) / 255 })
            .concat([parseInt(match[1], 16) / 255])
    match = /^rgba?\(\s*([\d.]+)\s*,\s*([\d.]+)\s*,\s*([\d.]+)\s*(?:,\s*([\d.]+)\s*)?\)$/.exec(value)
    if (match)
        return [match[1], match[2], match[3]].map(function(v) { return clamp(Number(v) / 255, 0, 1) })
            .concat([match[4] === undefined ? 1 : clamp(Number(match[4]), 0, 1)])
    return null
}

function scaled(colour, factor) {
    return [clamp(colour[0] * factor, 0, 1), clamp(colour[1] * factor, 0, 1),
            clamp(colour[2] * factor, 0, 1), 1]
}

function mixed(colour, other, share) {
    return [0, 1, 2].map(function(i) { return colour[i] + (other[i] - colour[i]) * share }).concat([1])
}

// The colours of a procedurally drawn look, from the same style its 2D
// surface is drawn with (LayoutEngine.themeStyle): the band takes the
// stroke's colour, its rim a lighter edge of it, and the rim glows in the
// shadow's colour when the 2D look glows (a coloured, blurred shadow).
// Returns { top, rim, wall, under, glow, glowStrength }.
function paletteFromStyle(style) {
    const stroke = parseColour(style && style.stroke) || [0.25, 0.36, 0.46, 1]
    const shadow = parseColour(style && style.shadow)
    const luminous = shadow !== null && shadow[3] > 0.05
        && Math.max(shadow[0], shadow[1], shadow[2]) > 0.2
    const top = [stroke[0], stroke[1], stroke[2], 1]
    return {
        top: top,
        rim: mixed(top, luminous ? shadow : [1, 1, 1], 0.45),
        wall: scaled(top, 0.62),
        under: scaled(top, 0.35),
        glow: luminous ? [shadow[0], shadow[1], shadow[2], 1] : null,
        glowStrength: luminous ? clamp(finite(style.blur, 0) / 25, 0, 1.2) : 0
    }
}
