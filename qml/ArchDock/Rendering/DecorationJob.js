.pragma library
.import "DecorationScene.js" as Scene
.import "DecorationCatalogue.js" as Catalogue
.import "ContourFrames.js" as Frames
.import "DecorationReach.js" as Reach

// What the decoration baker (the ArchDock.Decorations plugin) asks for on
// its own thread, so the panel never waits while a decoration's scenes are
// worked out: how many frames a decoration's motion is drawn in, the band's
// half-width that fits it on an edge panel, and the scene of each frame.
//
// The job's input (JSON text, made by the baker from its properties):
//   decoration: a catalogue id, or a decoration's own data;
//   path: { points: [{x, y}], closed, outward, atEdge (along the screen's
//         edge, not only turned to one side), middleAt }; halfWidth; slots;
//        `middleAt` how far along an open path its middle parts (a hilt)
//        stand, undefined half way; `bar` how it is drawn along a bar
//        (DecorationScene.alongBar), undefined where that is no other;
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

// (`halfWidth`: the band's, where it is known, by which a bar's buttons are
// made to fit the room across it.)
function decorationOf(input, halfWidth) {
    const own = input.path && input.path.outward, fit = input.fit
    const choices = halfWidth > 0 && fit && own
        ? Object.assign({ down: own.x !== 0, out: own, room: { out: Number(fit.out) / halfWidth, in: Number(fit.in) / halfWidth },
                          icon: Number(input.path.icon || 0) / halfWidth }, input.choices)
        : input.choices
    if (typeof input.decoration === "string") {
        const worn = Scene.alongBar(Scene.atEdge(Catalogue.decoration(input.decoration) || null, Boolean(own && input.path.atEdge)),
                                     input.path && input.path.bar, halfWidth, input.slots)
        return Scene.hiltAsAsked(Scene.buttonsOut(worn, choices), choices)
    }
    return input.decoration && typeof input.decoration === "object" && input.decoration.contour
        ? Scene.hiltAsAsked(input.decoration, choices) : null
}

// The points by which an open path runs on past its last one by `extra` pixels:
// straight on, or, where that would run into its next turn (a spiral's inner
// end), on round in its own curve.
function runOn(points, extra, halfWidth) {
    const count = points.length, last = points[count - 1], far = [0], headings = []
    for (let k = count - 1; k > 0; --k) {
        const dx = points[k].x - points[k - 1].x, dy = points[k].y - points[k - 1].y, long = Math.hypot(dx, dy)
        far.push(far[far.length - 1] + long)
        if (!(long > 1e-6)) continue
        const angle = Math.atan2(dy, dx), before = headings.length ? headings[headings.length - 1].angle : angle
        headings.push({ at: far[far.length - 1] - long / 2, angle: angle + 2 * Math.PI * Math.round((before - angle) / (2 * Math.PI)) })
    }
    const straight = Scene.awayFrom(points[count - 2], last), tip = [{ x: last.x + straight.x * extra, y: last.y + straight.y * extra }]
    // How near to it what lies farther back along the path comes, `on` past its end.
    const nearest = function(on) {
        const x = last.x + straight.x * on, y = last.y + straight.y * on
        let near = Infinity
        for (let k = 0; k < count; ++k) {
            const gap = Math.hypot(points[count - 1 - k].x - x, points[count - 1 - k].y - y)
            if (gap < 0.5 * (far[k] + on)) near = Math.min(near, gap)
        }
        return near
    }
    let closest = Infinity
    for (let k = 1; k <= 8; ++k) closest = Math.min(closest, nearest(extra * k / 8))
    if (headings.length < 3 || closest > 2 * halfWidth || closest > nearest(0) - 1) return tip
    // How much it turns there, and how much more from place to place.
    const heading = function(at) {
        let k = 1
        while (k < headings.length - 1 && headings[k].at < at) ++k
        const a = headings[k - 1], b = headings[k]
        return a.angle + (b.angle - a.angle) * (at - a.at) / (b.at - a.at)
    }
    const span = Math.min(1.2 * halfWidth, far[far.length - 1] / 2), now = heading(0)
    const turn = (now - heading(span)) / span, before = (heading(span) - heading(2 * span)) / span, most = 1 / (1.6 * halfWidth)
    const steps = Math.max(2, Math.ceil(extra / 4)), step = extra / steps, made = []
    let angle = now, x = last.x, y = last.y
    for (let k = 0; k < steps; ++k) {
        const bend = Math.max(-most, Math.min(most, turn + (turn - before) / span * ((k + 0.5) * step + span / 2)))
        angle += bend * step / 2
        x += Math.cos(angle) * step
        y += Math.sin(angle) * step
        angle += bend * step / 2
        made.push({ x: x, y: y })
    }
    return made
}

// An open path run on past both its ends by `extra` pixels (runOn), and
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
    const first = points[0], last = points[points.length - 1]
    const head = Scene.awayFrom(points[1], first), tail = Scene.awayFrom(points[points.length - 2], last)
    const gapX = last.x - first.x, gapY = last.y - first.y
    const gap = Math.hypot(gapX, gapY)
    if (Scene.endsMeet(points, extra, halfWidth)) {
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
    const longer = runOn(points.slice().reverse(), extra, halfWidth).reverse().concat(points, runOn(points, extra, halfWidth))
    return { path: Object.assign({}, path, { points: longer },
                                 path.middleAt >= 0 ? { middleAt: path.middleAt + extra } : ({})),
             slots: (slots || []).map(function(s) { return Number(s) + extra }) }
}

// How far a scene reaches past its open path's first and last points, along
// the path (pixels): the band's own end shapes and any parts at its ends, a
// star of light with what it shines round it.
function reachAlong(scene, path, halfWidth) {
    const points = path && path.points
    if (!points || points.length < 2) return { start: 0, end: 0 }
    const first = points[0], last = points[points.length - 1]
    const head = Scene.awayFrom(points[1], first), tail = Scene.awayFrom(points[points.length - 2], last)
    let start = 0, end = 0
    const see = function(x, y, r) {
        start = Math.max(start, (x - first.x) * head.x + (y - first.y) * head.y + r)
        end = Math.max(end, (x - last.x) * tail.x + (y - last.y) * tail.y + r)
    }
    for (const e of scene.elements) {
        const shine = e.kind === "star" && e.glow ? 0.6 * halfWidth : 0
        if (e.type === "fill") { for (const ring of e.rings) for (const p of ring) see(p[0], p[1], shine) }
        else if (e.type === "stroke") { for (const p of e.points) see(p[0], p[1], e.width / 2) }
        else see(e.centre[0], e.centre[1], e.radius)
    }
    return { start: start, end: end }
}

// An open path cut back by `start` pixels at its first end and `end` at its
// last, and the icons' places on what is left. A path too short for both
// keeps a sliver in its middle rather than turning inside out (`cutBy`: what it
// was to be cut back by).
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
             slots: (slots || []).map(function(s) { return Number(s) - from }), cutBy: { start: start, end: end } }
}

// What was measured last, by what it was measured for: a decoration's every
// frame is laid out the same, and so it is in any other colours and depth.
const colourChoices = ["main", "light", "mainFinish", "lightFinish", "hue", "saturation", "brightness", "colour", "symbolColour",
                       "thickness", "relief"]
function choicesBut(choices, left) {
    return JSON.stringify(choices || ({}), function(name, value) {
        return value === null || left.indexOf(name) >= 0 ? undefined : value })
}
var measurements = []
function measured(kind, input, halfWidth, measure) {
    const key = JSON.stringify([kind, halfWidth, input.decoration, input.path, input.slots, input.ends, input.fit])
        + choicesBut(input.choices, colourChoices)
    const known = measurements.filter(function(m) { return m.key === key })[0] || { key: key, value: measure() }
    measurements = [known].concat(measurements.filter(function(m) { return m !== known })).slice(0, 12)
    return known.value
}

// The path and icon places a decoration is drawn on, at a half-width. A path
// marked `within` is cut back by as far as the band's own ends reach past
// it, so those ends land on its ends.
function laidOut(input, halfWidth) {
    const path = input.path
    if (path && path.within === true && path.closed !== true && path.points && path.points.length > 1) {
        const decoration = decorationOf(input, halfWidth)
        if (!decoration) return { path: path, slots: input.slots || [] }
        const past = measured("ends", input, halfWidth, function() {
            return reachAlong(Scene.scene(decoration, path, halfWidth, input.slots || [], { choices: input.choices || ({}) }), path, halfWidth) })
        return cutBack(path, input.slots || [], past.start, past.end)
    }
    const slots = input.slots || [], named = input.decoration, measures = Reach.reaches[named && named.id || named]
    const bay = slots.length && measures ? measures[4] : 0
    if (!(bay > 0)) return extended(path, slots, Math.max(0, Number(input.ends) || 0) * halfWidth, halfWidth)
    // Its ends are run on far enough for the first and the last icon's arch or
    // step to be whole.
    const ends = Frames.normalizedContour((decorationOf(input) || ({})).contour).ends
    const past = Math.max(Number(input.ends) || 0, bay + Math.max(ends.start.size, ends.end.size))
    return leaning(extended(path, slots, past * halfWidth, halfWidth), measures[3] * halfWidth, halfWidth)
}

// Laid `by` pixels to the inner side of the line the icons stand on, so that
// each stands in the middle of its own arch or step (DecorationReach), with
// where on the new line they are and, as `seats`, where they stand. A line
// that crosses itself has no one inner side, and is left as it is, and so is a
// frame round a single row or a single icon, hardly wider than the band: its
// sides would meet, or pass each other. So is one that bends more tightly
// somewhere (a small spiral's outer end): the moved line would run back there.
function leaning(laid, by, halfWidth) {
    const path = laid.path, points = path.points, line = Frames.ribbon(path), closed = path.closed === true
    const round = closed ? points.concat([points[0]]) : points, along = [0], normals = []
    let side = 0, twiceArea = 0
    for (let k = 1; k < round.length; ++k) {
        const dx = round[k].x - round[k - 1].x, dy = round[k].y - round[k - 1].y, long = Math.hypot(dx, dy)
        along.push(along[k - 1] + long)
        twiceArea += (round[k].x - round[0].x) * dy - (round[k].y - round[0].y) * dx
        if (!(long > 1e-9)) { normals.push(null); continue }
        const at = line.frame((along[k] + along[k - 1]) / 2), left = at.nx * at.dy - at.ny * at.dx > 0 ? 1 : -1
        if (side && left !== side) return laid
        side = left
        normals.push({ x: side * dy / long, y: -side * dx / long })
    }
    const whole = along[along.length - 1]
    if (closed && Math.abs(twiceArea) < 1.2 * halfWidth * whole) return laid
    // Each side is moved by as much, corners to where the moved sides meet.
    const reach = function(k, way) {
        for (let n = 0; n < normals.length; ++n) {
            const at = closed ? (k + way * n + 2 * normals.length) % normals.length : k + way * n
            if (normals[at]) return normals[at]
        }
        return null
    }
    const corners = round.map(function(point, k) {
        const before = reach(k - 1, -1), after = reach(k, 1), a = before || after, b = after || before
        if (!a) return { x: 0, y: 0, far: 0 }
        const x = a.x + b.x, y = a.y + b.y, over = Math.min(2, 2 / Math.max(1e-6, x * x + y * y))
        return { x: x * over, y: y * over, far: over }
    })
    // An icon on a sharp corner goes in twice as far as those on the sides: for
    // one all go in less, it a little too far and they a little too short.
    let sharpest = 1
    corners.forEach(function(corner, k) {
        if (corner.far > 1.5 && laid.slots.some(function(s) { const off = Math.abs(s - along[k]); return off < 1 || closed && whole - off < 1 }))
            sharpest = Math.max(sharpest, corner.far)
    })
    const share = by * 2 / (1 + sharpest)
    const moved = round.map(function(point, k) { return { x: point.x - corners[k].x * share, y: point.y - corners[k].y * share } })
    if (moved.some(function(p, k) { return k > 0 && normals[k - 1]
            && (p.x - moved[k - 1].x) * (round[k].x - round[k - 1].x) + (p.y - moved[k - 1].y) * (round[k].y - round[k - 1].y) < 0 })) return laid
    const lengths = [0]
    for (let k = 1; k < moved.length; ++k)
        lengths.push(lengths[k - 1] + Math.hypot(moved[k].x - moved[k - 1].x, moved[k].y - moved[k - 1].y))
    const sideOf = function(s) {
        let k = 1
        while (k < along.length - 1 && along[k] < s) ++k
        return k
    }
    const carried = function(s) {
        const k = sideOf(s)
        return lengths[k - 1] + (s - along[k - 1]) / Math.max(1e-9, along[k] - along[k - 1]) * (lengths[k] - lengths[k - 1])
    }
    // An icon's own arch or step is opposite the icon, though a moved side is
    // shorter. (From a sharp corner on, where those beside it would crowd, they
    // share the side as before.)
    const seats = laid.slots.map(function(s) { return pointAlong(path, s) })
    const opposite = function(s, n) {
        const k = sideOf(s), from = moved[k - 1], to = moved[k], long = lengths[k] - lengths[k - 1]
        if (corners[k - 1].far > 1.5 || corners[k].far > 1.5 || !(long > 1e-9)) return carried(s)
        const on = ((seats[n][0] - from.x) * (to.x - from.x) + (seats[n][1] - from.y) * (to.y - from.y)) / long
        return lengths[k - 1] + Math.max(0, Math.min(long, on))
    }
    return { path: Object.assign({}, path, { points: path.closed === true ? moved.slice(0, -1) : moved },
                                 path.middleAt >= 0 ? { middleAt: carried(path.middleAt) } : ({})),
             slots: laid.slots.map(opposite), seats: seats }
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

// How far the band itself reaches out from its path where neither an icon nor
// one of its ends widens it, each way (pixels): where a bar's widgets stand,
// which are no higher than that. Of a band that is wider in some places than
// in others, a narrow place. And how far in from the line's first point
// (`start`) and its last (`end`) the band is as wide as that, past ends that
// come to a point. Null for a look with no band of its own. (Across, clear of
// the rim most of them have, and inside a line that runs round `inside`
// half-widths in from the edge: a clock would lie across it.)
function bandAcross(scene, laid, path, halfWidth, inside) {
    const outward = path && path.outward, points = laid.path && laid.path.points
    if (!outward || !points || points.length < 2) return null
    const first = points[0], last = points[points.length - 1]
    const long = Math.hypot(last.x - first.x, last.y - first.y), off = Math.hypot(outward.x, outward.y) || 1
    if (!(long > 0)) return null
    const tx = (last.x - first.x) / long, ty = (last.y - first.y) / long, nx = outward.x / off, ny = outward.y / off
    const step = 3, count = Math.floor(long / step) + 1
    const out = new Array(count).fill(-Infinity), inward = new Array(count).fill(-Infinity)
    for (const e of scene.elements) {
        if (e.role !== "body") continue
        for (const ring of e.rings) for (let i = 0; i < ring.length; ++i) {
            const a = ring[i], b = ring[(i + 1) % ring.length]
            const sa = (a[0] - first.x) * tx + (a[1] - first.y) * ty, sb = (b[0] - first.x) * tx + (b[1] - first.y) * ty
            const da = (a[0] - first.x) * nx + (a[1] - first.y) * ny, db = (b[0] - first.x) * nx + (b[1] - first.y) * ny
            const to = Math.min(count - 1, Math.floor(Math.max(sa, sb) / step))
            for (let k = Math.max(0, Math.ceil(Math.min(sa, sb) / step)); k <= to; ++k) {
                const d = sb === sa ? da : da + (db - da) * (k * step - sa) / (sb - sa)
                out[k] = Math.max(out[k], d)
                inward[k] = Math.max(inward[k], -d)
            }
        }
    }
    const measured = function(clear) {
        const kept = []
        for (let k = 0; k < count; ++k) {
            const s = k * step
            if (!isFinite(out[k]) || Math.min(s, long - s) < 2.5 * halfWidth) continue
            if (clear && laid.slots.some(function(slot) { return Math.abs(s - slot) < 1.7 * halfWidth })) continue
            kept.push(k)
        }
        return kept
    }
    let kept = measured(true)
    if (kept.length < 4) kept = measured(false)
    if (kept.length < 4) return null
    const ranked = function(list) { return kept.map(function(k) { return list[k] }).sort(function(a, b) { return a - b }) }
    const narrow = function(list) { return Math.max(0, ranked(list)[Math.floor(kept.length / 10)]) }
    // As narrow as it is along the narrowest stretch a clock and a tray may
    // stand on: a hull deep in its middle runs thin towards its ends.
    const narrowest = function(list) {
        const wide = Math.min(kept.length, Math.max(4, Math.round(12 * halfWidth / step)))
        let least = narrow(list)
        for (let from = 0; from < kept.length; from += Math.ceil(wide / 3)) {
            const start = Math.min(from, kept.length - wide)
            const part = kept.slice(start, start + wide).map(function(k) { return list[k] }).sort(function(a, b) { return a - b })
            least = Math.min(least, part[Math.floor(wide / 10)])
        }
        return Math.max(0, least)
    }
    // (A band of pods has such a line round each: only a level one's runs
    // along what stands on it.)
    const free = function(list) {
        const level = narrow(list) > 0.9 * ranked(list)[Math.floor(kept.length / 2)]
        return Math.max(0, narrowest(list) - Math.max(0.1, level ? inside : 0) * halfWidth)
    }
    const across = { out: narrow(out), in: narrow(inward) }
    const pointed = function(way) {
        const most = Math.min(count, Math.ceil(2.5 * halfWidth / step))
        for (let k = 0; k < most; ++k) {
            const at = way > 0 ? k : count - 1 - k
            if (out[at] >= 0.95 * across.out && inward[at] >= 0.95 * across.in) return k * step
        }
        return most * step
    }
    return { out: free(out), in: free(inward), start: pointed(1), end: pointed(-1) }
}

// How far in from its edges a decoration's line runs round inside it, with the
// line's own width and a little air (half-widths; 0 for one without).
function lineInside(decoration) {
    const lines = ((decoration || ({})).contour || ({})).lines || []
    return lines.reduce(function(most, line) {
        return line.kind === "loop" ? Math.max(most, Number(line.inset ?? 0.3) + Number(line.width ?? 0.08) / 2 + 0.05) : most
    }, 0)
}

// How far to either side of its line a plait always reaches, less a little air
// (half-widths): where one of its strands crosses over to the other side. 0 for
// a look that is more than that.
function insidePlait(decoration) {
    const plait = decoration ? Frames.onlyPlait(Frames.normalizedContour(decoration.contour)) : null
    return plait ? Math.max(0, Number(plait.amp ?? 0.6) * Math.cos(Math.PI / Number(plait.strands || 2)) + Number(plait.width || 0) / 2 - 0.04) : 0
}

// How a band is drawn where there is only so much room across it (`fit`), as
// on an edge panel or a bar: the half-width it gets, smaller than asked where
// the panel is too thin; how far it reaches from its line each way where a
// bar's widgets stand (bandAcross) and how far in from the bar's ends that is
// so (`clearStart`, `clearEnd`); and how far the whole decoration reaches as
// designed, in half-widths of its band: a Plasma panel is made as thick as that.
function fitted(input, halfWidth) {
    // As with no launcher on it, nor any other button: they are made to fit
    // the band, never the band to fit them.
    const plain = Object.assign({}, input, { choices: Object.assign({}, input.choices, { hiltPieces: null }) })
    const layout = laidOut(plain, halfWidth)
    const probe = Scene.scene(decorationOf(plain), layout.path, halfWidth, layout.slots, { choices: plain.choices })
    // A decoration may lean to one side of its line. What spins leans to the
    // other half a turn later, and is as large whether it moves or not.
    const reach = reachAcross(probe, input.path)
    if ((decorationOf(plain).animation || []).some(function(own) { return own.kind === "spin" })) {
        const round = reachAcross(Scene.scene(decorationOf(plain), layout.path, halfWidth, layout.slots, { choices: plain.choices, phase: 0.5 }), input.path)
        reach.out = Math.max(reach.out, round.out)
        reach.in = Math.max(reach.in, round.in)
    }
    const room = { out: Math.max(1, Number(input.fit.out) || 0), in: Math.max(1, Number(input.fit.in) || 0) }
    const share = Math.min(1, reach.out > room.out ? room.out / reach.out : 1, reach.in > room.in ? room.in / reach.in : 1)
    const drawn = Math.max(4, halfWidth * share)
    const plait = insidePlait(decorationOf(plain, halfWidth)) * halfWidth
    const band = plait > 0 ? { out: plait, in: plait, start: 1.5 * halfWidth, end: 1.5 * halfWidth }
        : bandAcross(probe, layout, input.path, halfWidth, lineInside(decorationOf(plain))) || { out: halfWidth, in: halfWidth, start: 0, end: 0 }
    const points = input.path.points, plainly = layout.path.points
    const laid = input.path.within === true ? laidOut(input, drawn).path.points : null
    // (Its buttons may have turned the look round: `other`, the end of it that
    // is there as it was designed.)
    const hilt = (decorationOf(input, drawn) || ({})).hilt || ({})
    const cut = function(list, end) {
        const from = end ? points[points.length - 1] : points[0], at = end ? list[list.length - 1] : list[0]
        return Math.hypot(from.x - at.x, from.y - at.y)
    }
    const clear = function(end) {
        if (!laid) return 0
        const taken = cut(laid, end), other = hilt.turned === true ? !end : end, whole = cut(plainly, other)
        // They may stand on a part as large as a broom's bristles, but not on
        // the cap of its handle, at whichever end that is. A blade's hilt ends
        // where its light starts, which is what was taken.
        if (whole > 4 * halfWidth && taken < whole + 1) return 0
        const capped = (hilt.at === "end" ? end : !other) && hilt.cap > 0 && hilt.mouth === undefined
        return taken + Math.max((other ? band.end : band.start) / halfWidth, capped ? hilt.cap + 0.12 : 0) * drawn
    }
    return { halfWidth: drawn,
             reachOut: Math.min(reach.out, band.out) / halfWidth * drawn, reachIn: Math.min(reach.in, band.in) / halfWidth * drawn,
             clearStart: clear(false), clearEnd: clear(true),
             designedOut: reach.out / halfWidth, designedIn: reach.in / halfWidth }
}

// What a look along a bar was measured for (its icons' size too, by which its
// buttons are made) but the bar's length and the look's colours, and that length: the baker keeps by it the room the look once
// needed (DecorationBaker.keepRoom).
function alongABar(input, halfWidth) {
    const path = input.path, points = path.points
    if (path.within !== true || path.closed === true) return ({})
    let length = 0
    for (let i = 1; i < points.length; ++i) length += Math.hypot(points[i].x - points[i - 1].x, points[i].y - points[i - 1].y)
    return { look: JSON.stringify([halfWidth, input.decoration, path.outward, path.bar ? path.bar.full === true : false,
                                   path.icon || 0, path.bar ? path.bar.icon || 0 : 0, input.fit, (input.slots || []).length])
                 + choicesBut(input.choices, colourChoices.concat(["palette", "metal", "material"])), length: length }
}

// What the baker needs before the frames: how many there are (0 for a still
// decoration), the loop's length in seconds, and how it is drawn there.
function prepare(text) {
    const input = inputOf(text)
    const decoration = decorationOf(input)
    if (!decoration) return JSON.stringify({ error: "unknown-decoration" })
    if (!input.path || !input.path.points || input.path.points.length < 2) return JSON.stringify({ error: "no-path" })
    const halfWidth = Math.max(1, Number(input.halfWidth) || 24)
    const frames = input.animated ? Scene.motionFrames(decoration) : 0
    return JSON.stringify(Object.assign({ frames: frames, loop: frames ? Scene.motionLoop(decoration) : 0 },
        input.fit ? Object.assign(alongABar(input, halfWidth),
                                  measured("fit", input, halfWidth, function() { return fitted(input, halfWidth) }))
            : { halfWidth: halfWidth, reachOut: 0, reachIn: 0, clearStart: 0, clearEnd: 0, designedOut: 0, designedIn: 0 }))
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
    const decoration = decorationOf(input, Number(halfWidth))
    if (!decoration) return ""
    const options = { choices: input.choices || ({}), solids: !!input.relief }
    if (Number(phase) >= 0) options.phase = Number(phase)
    const layout = laidOut(input, Number(halfWidth))
    const scene = Scene.scene(decoration, layout.path, Number(halfWidth), layout.slots, options)
    if (input.clip) scene.clip = input.clip
    const light = input.relief ? null : Scene.lightAtEdge(decoration, input.path && input.path.atEdge ? input.path.outward : null)
    if (light) scene.light = light
    if (input.relief) scene.iconPoints = layout.seats || (layout.slots || []).map(function(s) { return pointAlong(layout.path, s) })
    // Its blades of light, and how far each starts from the end of the path
    // asked for that lies behind it (`behind`): how long a hilt at that end is.
    const ends = input.path.closed === true ? [] : [input.path.points[0], input.path.points[input.path.points.length - 1]]
    scene.blades = Scene.blades(decoration, layout.path, Number(halfWidth)).map(function(blade) {
        const behind = ends.map(function(end) { return (blade.x - end.x) * blade.dx + (blade.y - end.y) * blade.dy })
        return Object.assign(blade, { behind: ends.length ? Math.max(behind[0], behind[1]) : 0 })
    })
    // Where a bar's launcher and power button are drawn on it.
    scene.buttons = Scene.buttonPlaces(decoration, layout.path, input.path, Number(halfWidth), layout.cutBy)
    // (`turned`: with the viewer's side the panel's end; `hull`, one grown into
    // its heads: both for the way there, ButtonSlide.)
    if (scene.buttons) {
        scene.buttons.turned = options.choices.hiltEnd === "end"
        scene.buttons.hull = Scene.hullOf(decoration, layout.path, input.path, Number(halfWidth))
    }
    // Where its round lights (lenses) are, which brighten under the pointer.
    scene.lightSpots = scene.elements.filter(function(e) { return e.lens }).map(function(e) {
        return { x: e.lens.centre[0], y: e.lens.centre[1], radius: e.lens.radius, colour: e.lens.colour,
                 group: e.group || "lights" }
    })
    if (!input.relief && (options.choices.hiltPieces || options.choices.hiltButtons)) Object.assign(scene, Scene.buttonsApart(scene))
    return JSON.stringify(scene)
}
