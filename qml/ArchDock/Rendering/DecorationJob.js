.pragma library
.import "DecorationScene.js" as Scene
.import "DecorationCatalogue.js" as Catalogue

// What the decoration baker (the ArchDock.Decorations plugin) asks for on
// its own thread, so the panel never waits while a decoration's scenes are
// worked out: how many frames a decoration's motion is drawn in, the band's
// half-width that fits it on an edge panel, and the scene of each frame.
//
// The job's input (JSON text, made by the baker from its properties):
//   decoration: a catalogue id, or a decoration's own data;
//   path: { points: [{x, y}], closed, outward, middleAt }; halfWidth; slots;
//        `middleAt` how far along an open path its middle parts (a hilt)
//        stand, undefined half way;
//   choices: the viewer's colours; animated: draw the motion's frames;
//   fit: { out, in } the room (pixels) the band has across, toward the
//        outward side and the other, or null to draw it as large as asked;
//   ends: how far (half-widths) an open band runs on past its first and
//         last icons, as the decorations were designed; a path marked
//         `within` (a bar's, from one end of the bar to the other) keeps the
//         band's own ends at its ends instead;
//   clip: { x, y, width, height, fade } the window the panel is seen
//         through, or null;
//   relief: made a solid for a 3D scene (its icons' points are given).

function inputOf(text) {
    try {
        const input = JSON.parse(String(text || "{}"))
        return input && typeof input === "object" ? input : ({})
    } catch (error) {
        return ({})
    }
}

function decorationOf(input) {
    if (typeof input.decoration === "string")
        return Scene.turned(Catalogue.decoration(input.decoration) || null, input.choices)
    return input.decoration && typeof input.decoration === "object" && input.decoration.contour
        ? Scene.turned(input.decoration, input.choices) : null
}

// An open path run on straight past both its ends by `extra` pixels, and
// the icons' places on it. When the two ends would meet that way (an arc
// nearly round), the band is joined instead: the gap is bridged by a curve
// leaving the last point the way the path runs there and arriving at the
// first the way it runs on from there (a cubic Hermite curve), and the band
// goes round as one, its ends' own shapes left out. A closed band's middle
// parts stand where it starts, so the joined one starts at the open path's
// middle.
function extended(path, slots, extra, halfWidth) {
    const points = path.points
    if (path.closed || !(extra > 0) || points.length < 2) return { path: path, slots: slots }
    const along = function(a, b) {
        const length = Math.hypot(b.x - a.x, b.y - a.y) || 1
        return { x: (b.x - a.x) / length, y: (b.y - a.y) / length }
    }
    const first = points[0], last = points[points.length - 1]
    const head = along(points[1], first), tail = along(points[points.length - 2], last)
    const gapX = last.x - first.x, gapY = last.y - first.y
    const gap = Math.hypot(gapX, gapY)
    const facing = head.x * gapX + head.y * gapY > 0 && tail.x * -gapX + tail.y * -gapY > 0
    if (points.length > 2 && facing && gap < 2 * extra + Math.max(0, Number(halfWidth) || 0)) {
        const bridge = []
        const steps = Math.max(2, Math.ceil(gap / 6))
        for (let k = 1; k < steps; ++k) {
            const t = k / steps, t2 = t * t, t3 = t2 * t
            const h00 = 2 * t3 - 3 * t2 + 1, h10 = t3 - 2 * t2 + t, h01 = -2 * t3 + 3 * t2, h11 = t3 - t2
            bridge.push({ x: h00 * last.x + h10 * tail.x * gap + h01 * first.x - h11 * head.x * gap,
                          y: h00 * last.y + h10 * tail.y * gap + h01 * first.y - h11 * head.y * gap })
        }
        const lengths = [0]
        for (let k = 1; k < points.length; ++k)
            lengths.push(lengths[k - 1] + Math.hypot(points[k].x - points[k - 1].x, points[k].y - points[k - 1].y))
        const total = lengths[lengths.length - 1]
        const middle = path.middleAt >= 0 ? Math.min(total, path.middleAt) : total / 2
        const start = pointAlong(path, middle)
        const joined = [{ x: start[0], y: start[1] }].concat(
            points.filter(function(p, k) { return lengths[k] > middle + 1e-6 }), bridge,
            points.filter(function(p, k) { return lengths[k] < middle - 1e-6 }))
        let round = 0
        joined.forEach(function(p, k) {
            const next = joined[(k + 1) % joined.length]
            round += Math.hypot(next.x - p.x, next.y - p.y)
        })
        return { path: Object.assign({}, path, { points: joined, closed: true }),
                 slots: (slots || []).map(function(s) { return ((Number(s) - middle) % round + round) % round }) }
    }
    const longer = [{ x: first.x + head.x * extra, y: first.y + head.y * extra }].concat(points,
        [{ x: last.x + tail.x * extra, y: last.y + tail.y * extra }])
    return { path: Object.assign({}, path, { points: longer },
                                 path.middleAt >= 0 ? { middleAt: path.middleAt + extra } : ({})),
             slots: (slots || []).map(function(s) { return Number(s) + extra }) }
}

// How far a scene reaches past its open path's first and last points, along
// the path (pixels): the band's own end shapes and any parts at its ends.
function reachAlong(scene, path) {
    const points = path && path.points
    if (!points || points.length < 2) return { start: 0, end: 0 }
    const away = function(from, to) {
        const length = Math.hypot(to.x - from.x, to.y - from.y) || 1
        return { x: (to.x - from.x) / length, y: (to.y - from.y) / length }
    }
    const first = points[0], last = points[points.length - 1]
    const head = away(points[1], first), tail = away(points[points.length - 2], last)
    let start = 0, end = 0
    const see = function(x, y, r) {
        start = Math.max(start, (x - first.x) * head.x + (y - first.y) * head.y + r)
        end = Math.max(end, (x - last.x) * tail.x + (y - last.y) * tail.y + r)
    }
    for (const e of scene.elements) {
        if (e.type === "fill") { for (const ring of e.rings) for (const p of ring) see(p[0], p[1], 0) }
        else if (e.type === "stroke") { for (const p of e.points) see(p[0], p[1], e.width / 2) }
        else see(e.centre[0], e.centre[1], e.radius)
    }
    return { start: start, end: end }
}

// An open path cut back by `start` pixels at its first end and `end` at its
// last, and the icons' places on what is left. A path too short for both
// keeps a sliver in its middle rather than turning inside out.
function cutBack(path, slots, start, end) {
    const points = path.points
    const lengths = [0]
    for (let i = 1; i < points.length; ++i)
        lengths.push(lengths[i - 1] + Math.hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y))
    const total = lengths[lengths.length - 1]
    const share = start + end > total - 2 ? Math.max(0, (total - 2) / Math.max(1e-6, start + end)) : 1
    const from = start * share, to = total - end * share
    const at = function(distance) {
        for (let i = 1; i < points.length; ++i) {
            if (distance <= lengths[i] || i === points.length - 1) {
                const span = lengths[i] - lengths[i - 1]
                const u = span > 0 ? Math.max(0, Math.min(1, (distance - lengths[i - 1]) / span)) : 0
                return { x: points[i - 1].x + (points[i].x - points[i - 1].x) * u,
                         y: points[i - 1].y + (points[i].y - points[i - 1].y) * u }
            }
        }
        return { x: points[0].x, y: points[0].y }
    }
    const kept = [at(from)]
    for (let i = 1; i + 1 < points.length; ++i)
        if (lengths[i] > from && lengths[i] < to) kept.push(points[i])
    kept.push(at(to))
    return { path: Object.assign({}, path, { points: kept },
                                 path.middleAt >= 0 ? { middleAt: Math.max(0, path.middleAt - from) } : ({})),
             slots: (slots || []).map(function(s) { return Number(s) - from }) }
}

// A decoration's every frame is laid out the same, so a path's ends are
// measured once for each path, size and decoration.
var withinMeasure = { key: "", start: 0, end: 0 }

// The path and icon places a decoration is drawn on, at a half-width. A path
// marked `within` is cut back by as far as the band's own ends reach past
// it, so those ends land on its ends.
function laidOut(input, halfWidth) {
    const path = input.path
    if (path && path.within === true && path.closed !== true && path.points && path.points.length > 1) {
        const decoration = decorationOf(input)
        const key = JSON.stringify([input.decoration, path.points, input.slots, input.choices]) + "|" + halfWidth
        if (decoration && withinMeasure.key !== key) {
            const probe = Scene.scene(decoration, path, halfWidth, input.slots || [], { choices: input.choices || ({}) })
            const reach = reachAlong(probe, path)
            withinMeasure = { key: key, start: reach.start, end: reach.end }
        }
        return withinMeasure.key === key ? cutBack(path, input.slots || [], withinMeasure.start, withinMeasure.end)
            : { path: path, slots: input.slots || [] }
    }
    return extended(path, input.slots || [], Math.max(0, Number(input.ends) || 0) * halfWidth, halfWidth)
}

// How far a scene reaches out from its path, toward the outward side and
// the other (pixels), measured from the path's first point along `outward`:
// an edge panel's path is straight, so that is the distance across it.
function reachAcross(scene, path) {
    const outward = path && path.outward
    const first = path && path.points && path.points[0]
    if (!outward || !first) return { out: 0, in: 0 }
    const length = Math.hypot(outward.x, outward.y) || 1
    const nx = outward.x / length, ny = outward.y / length
    let out = 0, inward = 0
    const see = function(x, y, r) {
        const d = (x - first.x) * nx + (y - first.y) * ny
        out = Math.max(out, d + r)
        inward = Math.max(inward, -d + r)
    }
    for (const e of scene.elements) {
        if (e.type === "fill") { for (const ring of e.rings) for (const p of ring) see(p[0], p[1], 0) }
        else if (e.type === "stroke") { for (const p of e.points) see(p[0], p[1], e.width / 2) }
        else see(e.centre[0], e.centre[1], e.radius)
    }
    return { out: out, in: inward }
}

// What the baker needs before the frames: how many there are (0 for a still
// decoration), the loop's length in seconds, and the half-width the band is
// drawn at - smaller than asked when an edge panel is too thin to hold it.
// For an edge panel also how far the decoration reaches from its line each
// way as designed, in half-widths of its band: a Plasma panel is made as
// thick as that asks.
function prepare(text) {
    const input = inputOf(text)
    const decoration = decorationOf(input)
    if (!decoration) return JSON.stringify({ error: "unknown-decoration" })
    if (!input.path || !input.path.points || input.path.points.length < 2) return JSON.stringify({ error: "no-path" })
    let halfWidth = Math.max(1, Number(input.halfWidth) || 24)
    // How far the fitted band reaches from its line, each way: a decoration
    // may lean to one side of it.
    let reachOut = 0, reachIn = 0
    let designedOut = 0, designedIn = 0
    if (input.fit) {
        const probeLayout = laidOut(input, halfWidth)
        // As without a launcher: its icon on the hilt, higher than the rest
        // but never past the band, changes no other widget's room.
        const probe = Scene.scene(decoration, probeLayout.path, halfWidth, probeLayout.slots,
                                  { choices: Object.assign({}, input.choices, { launcher: "" }) })
        const reach = reachAcross(probe, input.path)
        const room = { out: Math.max(1, Number(input.fit.out) || 0), in: Math.max(1, Number(input.fit.in) || 0) }
        const share = Math.min(1, reach.out > room.out ? room.out / reach.out : 1, reach.in > room.in ? room.in / reach.in : 1)
        const fitted = Math.max(4, halfWidth * share)
        designedOut = reach.out / halfWidth
        designedIn = reach.in / halfWidth
        reachOut = designedOut * fitted
        reachIn = designedIn * fitted
        halfWidth = fitted
    }
    const frames = input.animated ? Scene.motionFrames(decoration) : 0
    return JSON.stringify({ frames: frames, loop: frames ? Scene.motionLoop(decoration) : 0, halfWidth: halfWidth,
                            reachOut: reachOut, reachIn: reachIn,
                            designedOut: designedOut, designedIn: designedIn })
}

// The point `distance` pixels along a path from its first point.
function pointAlong(path, distance) {
    const points = path.points || []
    if (!points.length) return [0, 0]
    const list = path.closed === true ? points.concat([points[0]]) : points
    let left = Math.max(0, Number(distance) || 0)
    for (let i = 1; i < list.length; ++i) {
        const a = list[i - 1], b = list[i]
        const length = Math.hypot(b.x - a.x, b.y - a.y)
        if (left <= length && length > 0) {
            const u = left / length
            return [a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u]
        }
        left -= length
    }
    const last = list[list.length - 1]
    return [last.x, last.y]
}

// The scene of one frame (`phase` 0 to 1 through the loop; below 0 for a
// still decoration), as JSON text. A solid's (`relief`) also says where its
// icons stand, so they can stand on it.
function sceneText(text, phase, halfWidth) {
    const input = inputOf(text)
    const decoration = decorationOf(input)
    if (!decoration) return ""
    const options = { choices: input.choices || ({}), solids: !!input.relief }
    if (Number(phase) >= 0) options.phase = Number(phase)
    const layout = laidOut(input, Number(halfWidth))
    const scene = Scene.scene(decoration, layout.path, Number(halfWidth), layout.slots, options)
    if (input.clip) scene.clip = input.clip
    if (input.relief) scene.iconPoints = (layout.slots || []).map(function(s) { return pointAlong(layout.path, s) })
    // Its blades of light, and how far each starts from the end of the path
    // asked for that lies behind it (`behind`): how long a hilt at that end is.
    const ends = input.path.closed === true ? [] : [input.path.points[0], input.path.points[input.path.points.length - 1]]
    scene.blades = Scene.blades(decoration, layout.path, Number(halfWidth)).map(function(blade) {
        const behind = ends.map(function(end) { return (blade.x - end.x) * blade.dx + (blade.y - end.y) * blade.dy })
        return Object.assign(blade, { behind: ends.length ? Math.max(behind[0], behind[1]) : 0 })
    })
    // Where its round lights (lenses) are, which brighten under the pointer.
    scene.lightSpots = scene.elements.filter(function(e) { return e.lens }).map(function(e) {
        return { x: e.lens.centre[0], y: e.lens.centre[1], radius: e.lens.radius, colour: e.lens.colour,
                 group: e.group || "lights" }
    })
    return JSON.stringify(scene)
}
