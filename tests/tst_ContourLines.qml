import QtQuick
import QtTest
import ArchDock.Rendering 1.0
import "../qml/ArchDock/Rendering/ContourFrames.js" as ContourFrames
import "../qml/ArchDock/Rendering/PanelButtons.js" as PanelButtons

// What a panel decoration's lines, beads, bands and parts do where the panel
// ends: they meet, run round the end or stop at it, and none of them hangs in
// the air or misses the next one.
TestCase {
    name: "ContourLines"

    readonly property real half: 24
    readonly property real long: 700

    // A look laid along a level bar from x 0 to 700, its middle on y 0.
    function laid(id, step) {
        const path = { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false, outward: { x: 0, y: -1 } }
        return ContourFrames.flatDecoration(DecorationCatalogue.decoration(id).contour, path, half, [], { step: step || 2 })
    }
    function contourOf(id) { return ContourFrames.normalizedContour(DecorationCatalogue.decoration(id).contour) }
    // How far a point lies outside the outline (0: on it or inside).
    function outside(point, outline) {
        let within = false, nearest = Infinity
        for (let k = 0; k < outline.length; ++k) {
            const a = outline[k], b = outline[(k + 1) % outline.length]
            if ((a.y > point.y) !== (b.y > point.y) && point.x < a.x + (point.y - a.y) * (b.x - a.x) / (b.y - a.y)) within = !within
            nearest = Math.min(nearest, away(point, a, b))
        }
        return within ? 0 : nearest
    }
    function away(p, a, b) {
        const x = b.x - a.x, y = b.y - a.y, long2 = x * x + y * y
        const u = long2 > 0 ? Math.max(0, Math.min(1, ((p.x - a.x) * x + (p.y - a.y) * y) / long2)) : 0
        return Math.hypot(p.x - a.x - x * u, p.y - a.y - y * u)
    }
    function toLine(p, points, closed) {
        let nearest = Infinity
        for (let k = closed ? 0 : 1; k < points.length; ++k) nearest = Math.min(nearest, away(p, points[(k || points.length) - 1], points[k]))
        return nearest
    }

    // No line drawn on a panel's body runs past it, unless it is cut there.
    function test_linesEndWithThePanel() {
        for (const decoration of DecorationCatalogue.decorations) {
            const contour = ContourFrames.normalizedContour(decoration.contour)
            if (contour.body.fill === "none" || contour.segments.kind === "icons") continue
            const made = laid(decoration.id, 6), outline = made.shapes[0].rings[0]
            for (const line of made.lines) {
                if (["middle", "edge", "loop", "brackets", "wave"].indexOf(line.kind) < 0 || line.clip) continue
                for (const p of line.points) verify(outside(p, outline) < 0.06 * half, decoration.id + "'s " + line.kind + " at " + p.x.toFixed(0) + ", " + p.y.toFixed(1))
            }
        }
    }

    // A body cut between the icons has a piece under every one of them,
    // however wide it is and however close they stand.
    function test_everyIconStandsOnItsPiece_data() {
        const rows = []
        for (const pitch of [24, 32, 60])
            for (const wide of [14, 27.2, 54.4, 80])
                for (const closed of [false, true])
                    rows.push({ tag: [pitch, wide, closed ? "round" : "a row"].join(" "), pitch: pitch, wide: wide, closed: closed })
        return rows
    }
    function test_everyIconStandsOnItsPiece(data) {
        const slots = [], first = data.closed ? 0 : 40
        for (let k = 0; k < 10; ++k) slots.push(first + k * data.pitch)
        const length = data.closed ? 10 * data.pitch : slots[9] + first
        for (const decoration of DecorationCatalogue.decorations) {
            const contour = ContourFrames.normalizedContour(decoration.contour)
            if (contour.segments.kind !== "icons") continue
            const runs = ContourFrames.runsOf(contour, length, data.closed, slots, data.wide)
            compare(runs.length, 10, decoration.id)
            for (const slot of slots)
                verify(runs.some(run => run.from < slot && slot < run.to || run.from < slot + length && slot + length < run.to),
                       decoration.id + " has nothing under " + slot)
            // The gap is the look's own wherever that leaves the pieces room.
            const designed = contour.segments.gap * data.wide
            if (designed < 0.4 * data.pitch)
                fuzzyCompare(runs[1].from - runs[0].to, designed, 1e-6, decoration.id)
        }
    }

    // Bolts and lines keep to the piece they are on, however short that is.
    function test_nothingHangsBetweenThePieces_data() {
        const rows = []
        for (const pitch of [24, 32, 60, 90])
            for (const wide of [14, 27.2, 40, 54.4, 80])
                rows.push({ tag: pitch + " " + wide, pitch: pitch, wide: wide })
        return rows
    }
    function test_nothingHangsBetweenThePieces(data) {
        const slots = []
        for (let k = 0; k < 8; ++k) slots.push(110 + k * data.pitch)
        const path = { points: [{ x: 0, y: 0 }, { x: slots[7] + 110, y: 0 }], closed: false, outward: { x: 0, y: -1 } }
        for (const decoration of DecorationCatalogue.decorations) {
            const contour = ContourFrames.normalizedContour(decoration.contour)
            if (contour.segments.kind !== "icons") continue
            const made = ContourFrames.flatDecoration(contour, path, data.wide, slots, { step: 2 })
            const pieces = made.shapes.slice(0, slots.length).map(shape => shape.rings[0])
            for (const line of made.lines) {
                if (line.kind !== "dots" && line.kind !== "middle") continue
                for (const p of line.points)
                    verify(pieces.some(ring => outside(p, ring) < 1),
                           decoration.id + ": " + line.kind + " at " + p.x.toFixed(1) + ", " + p.y.toFixed(1))
                if (!line.dots) continue
                line.points.forEach((p, k) => line.points.slice(k + 1).forEach(q =>
                    verify(Math.hypot(p.x - q.x, p.y - q.y) > line.width, decoration.id + ": two bolts at " + p.x.toFixed(1))))
            }
        }
    }

    // The rooms drawn on a map lie on it, however long it is.
    function test_aMapsRoomsLieOnIt() {
        const contour = DecorationCatalogue.decoration("wizards-map").contour
        for (const to of [700, 1300, 1900, 2500]) {
            const path = { points: [{ x: 0, y: 0 }, { x: to, y: 0 }], closed: false, outward: { x: 0, y: -1 } }
            const rooms = ContourFrames.flatDecoration(contour, path, half, [], { step: 6 }).lines.filter(function(l) { return l.kind === "plan" && l.closed })
            verify(rooms.length > 0)
            for (const room of rooms) for (const p of room.points) verify(p.x >= 0 && p.x <= to, "at " + p.x.toFixed(0) + " of " + to)
        }
    }

    // A line beside the middle bends with the panel's shaped end: as far from
    // the edge there as along it, to the middle of the end.
    function test_aLineBendsWithTheEnd_data() {
        return [{ tag: "a point", id: "alien-talon" }, { tag: "a chamfer", id: "red-gold-ember" }]
    }
    function test_aLineBendsWithTheEnd(data) {
        const contour = contourOf(data.id), line = laid(data.id).lines.find(function(l) { return l.kind === "middle" })
        const own = contour.lines.find(function(l) { return l.kind === "middle" })
        // (The outline without what rises from it.)
        const plain = Object.assign({}, contour, { outer: { base: contour.outer.base }, inner: { base: contour.inner.base }, normalized: false })
        const made = ContourFrames.flatDecoration(plain, { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false }, half, [], { step: 2 })
        const from = (contour.inner.base - Math.abs(own.offset)) * half
        for (const p of line.points) fuzzyCompare(toLine(p, made.shapes[0].rings[0], true), from, 0.06 * half, data.id + " at " + p.x.toFixed(0) + ", " + p.y.toFixed(1))
        for (const end of [line.points[0], line.points[line.points.length - 1]]) fuzzyCompare(end.y, 0, 0.5)
    }

    // The bright corner piece goes on into the dashes at both ends: at the
    // slanted corner of the one, at the square corner of the other.
    function test_cornerLinesMeet() {
        const lines = laid("cyber-frame").lines
        const dashes = lines.find(function(l) { return l.kind === "edge" }), corners = lines.filter(function(l) { return l.kind === "brackets" })
        compare(corners.length, 2)
        for (const corner of corners) {
            const end = corner.points[corner.points.length - 1]
            const meets = [dashes.points[0], dashes.points[dashes.points.length - 1]].some(function(p) { return Math.hypot(p.x - end.x, p.y - end.y) < 0.5 })
            verify(meets, "ends at " + end.x.toFixed(1) + ", " + end.y.toFixed(1))
        }
        verify(dashes.dash)
    }

    // On a panel with sharp corners the sides' outlines and lines end where they
    // meet: none runs on over the other side, leaving a hole there, or into the
    // corner and back out. Its tips are round.
    function test_sidesMeetAtSharpCorners_data() {
        const rows = []
        for (const id of ["cyber-frame", "wizard-emerald", "marble-column", "starship-bridge", "white-gold-tiara"])
            for (const shape of ["triangle", "star"]) rows.push({ tag: id + ", " + shape, id: id, shape: shape })
        // Two corners nearer to each other than the band is wide (one row of icons).
        for (const id of ["starship-bridge", "alien-area"]) rows.push({ tag: id + ", narrow", id: id, shape: "narrow", slots: [82, 246, 410] })
        // One of the two sides wider there than the other.
        rows.push({ tag: "pods, triangle", id: "alien-pods-green", shape: "triangle", slots: [0, 110, 220, 330, 440, 550, 660, 770] })
        return rows
    }
    function pointed(shape) {
        const points = []
        if (shape === "star")
            for (let k = 0; k < 12; ++k) points.push({ x: Math.sin(k * Math.PI / 6) * (k % 2 ? 98 : 170), y: -Math.cos(k * Math.PI / 6) * (k % 2 ? 98 : 170) })
        else if (shape === "column") points.push({ x: 0, y: 0 }, { x: 28, y: 0 }, { x: 28, y: 91 }, { x: 0, y: 91 })
        else if (shape === "row") points.push({ x: 0, y: 0 }, { x: 154, y: 0 }, { x: 154, y: 91 }, { x: 0, y: 91 })
        else if (shape === "narrow") points.push({ x: 0, y: 0 }, { x: 218, y: 0 }, { x: 218, y: 28 }, { x: 0, y: 28 })
        else if (shape === "hexagon") for (let k = 0; k < 6; ++k) points.push({ x: Math.sin(k * Math.PI / 3) * 94, y: -Math.cos(k * Math.PI / 3) * 94 })
        else points.push({ x: 0, y: -170 }, { x: 147, y: 85 }, { x: -147, y: 85 })
        return { points: points, closed: true }
    }
    function test_sidesMeetAtSharpCorners(data) {
        const made = ContourFrames.flatDecoration(DecorationCatalogue.decoration(data.id).contour, pointed(data.shape), half, data.slots || [], { step: 3 })
        const rings = []
        for (const shape of made.shapes) for (const ring of shape.rings) rings.push({ points: ring, closed: true })
        for (const line of made.lines) if (["edge", "loop", "middle"].indexOf(line.kind) >= 0) rings.push(line)
        verify(rings.length > 0)
        const side = function(a, b, c) { return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x) }
        const apart = function(one, other) { return one > 0.01 && other < -0.01 || one < -0.01 && other > 0.01 }
        for (const ring of rings) {
            const round = ring.closed ? ring.points.concat([ring.points[0]]) : ring.points
            const all = round.filter(function(p, k) { return k === 0 || Math.hypot(p.x - round[k - 1].x, p.y - round[k - 1].y) > 0.05 })
            for (let k = 1; k < all.length; ++k) {
                const a = all[k - 1], b = all[k]
                for (let j = k + 2; j < all.length; ++j) {
                    const c = all[j - 1], d = all[j]
                    if (apart(side(a, b, c), side(a, b, d)) && apart(side(c, d, a), side(c, d, b)))
                        fail("crosses itself at " + a.x.toFixed(1) + ", " + a.y.toFixed(1))
                }
                const next = all[k + 1]
                if (!next) continue
                const long = Math.hypot(b.x - a.x, b.y - a.y) * Math.hypot(next.x - b.x, next.y - b.y)
                verify(((b.x - a.x) * (next.x - b.x) + (b.y - a.y) * (next.y - b.y)) / long > -0.97, "turns back at " + b.x.toFixed(1) + ", " + b.y.toFixed(1))
            }
        }
        if (data.id !== "marble-column") return
        // The corner's top, seen as a curve: no edge there is longer than 3 px.
        const tip = made.shapes[0].rings[0].filter(function(p) { return p.y < -170 - 0.6 * half })
        verify(tip.length > 8)
        for (let k = 1; k < tip.length; ++k) verify(Math.hypot(tip[k].x - tip[k - 1].x, tip[k].y - tip[k - 1].y) < 3 || Math.abs(tip[k].x - tip[k - 1].x) > half)
    }

    // An ornament that stands at such a corner is as large as elsewhere, not bent
    // round it or cut off by it, and the gems of a row do not lie on each other.
    function test_ornamentsKeepTheirShapeAtSharpCorners_data() {
        const rows = []
        for (const id of ["white-gold-tiara", "floating-candles", "starship-red-core", "oak-branch", "alien-hud"])
            for (const shape of ["triangle", "star"]) rows.push({ tag: id + ", " + shape, id: id, shape: shape })
        return rows
    }
    function test_ornamentsKeepTheirShapeAtSharpCorners(data) {
        const area = function(part) {
            let sum = 0
            for (const ring of part.rings) {
                let own = 0
                ring.forEach(function(p, k) { const q = ring[(k + 1) % ring.length]; own += p.x * q.y - q.x * p.y })
                sum += Math.abs(own) / 2
            }
            return sum
        }
        const like = function(part) { return part.kind + part.fill + Math.round(part.size.width) }
        const contour = DecorationCatalogue.decoration(data.id).contour, slots = []
        for (let k = 0; k < 12; ++k) slots.push(20 + k * 73)
        const least = ({})
        for (const part of ContourFrames.flatDecoration(contour, { points: [{ x: 0, y: 0 }, { x: 900, y: 0 }], closed: false, outward: { x: 0, y: -1 } }, half, slots, { step: 3 }).parts)
            least[like(part)] = Math.min(area(part), least[like(part)] || Infinity)
        const made = ContourFrames.flatDecoration(contour, pointed(data.shape), half, slots, { step: 3 }).parts
        verify(made.length > 0)
        let seen = 0
        for (const part of made) {
            if (!least[like(part)]) continue
            ++seen
            verify(area(part) > 0.95 * least[like(part)], like(part) + " has " + area(part) + " of " + least[like(part)])
        }
        verify(seen > 0)
        const gems = made.filter(function(part) { return part.kind === "gem" && part.size.width < 0.32 * half })
        for (let k = 0; k < gems.length; ++k)
            for (let j = 0; j < k; ++j)
                if (gems[j].size.width === gems[k].size.width)
                    verify(Math.hypot(gems[j].centre.x - gems[k].centre.x, gems[j].centre.y - gems[k].centre.y) > 0.5 * gems[k].size.width, "two gems in one place")
    }

    // Neither is a console's screen or a room on a map: it keeps its right angles.
    function test_framesAreWholeAtSharpCorners_data() {
        const rows = []
        for (const id of ["starship-light-table", "starship-console-amber", "wizards-map"])
            for (const shape of ["triangle", "star"]) rows.push({ tag: id + ", " + shape, id: id, shape: shape })
        return rows
    }
    function test_framesAreWholeAtSharpCorners(data) {
        const slots = []
        for (let k = 0; k < 6; ++k) slots.push(30 + k * 180)
        const made = ContourFrames.flatDecoration(DecorationCatalogue.decoration(data.id).contour, pointed(data.shape), half, slots, { step: 3 })
        const frames = made.lines.filter(function(line) { return line.closed && !line.fill && (line.kind === "plan" || line.kind === "widgets" && line.opacity === 0.45) })
        verify(frames.length >= 6, frames.length + " frames")
        for (const frame of frames) {
            compare(frame.points.length, 4)
            frame.points.forEach(function(p, k) {
                const q = frame.points[(k + 1) % 4], r = frame.points[(k + 2) % 4]
                const one = Math.hypot(q.x - p.x, q.y - p.y), other = Math.hypot(r.x - q.x, r.y - q.y)
                verify(one > 0.25 * half, "a side of " + one)
                verify(Math.abs((q.x - p.x) * (r.x - q.x) + (q.y - p.y) * (r.y - q.y)) < 0.01 * one * other, "a slanted side")
            })
        }
    }

    // A light that lies across such a corner goes round it with the panel's
    // edge, and does not cut it off.
    function test_lightsGoRoundSharpCorners() {
        const path = pointed("star"), all = path.points.concat([path.points[0]])
        const away = function(x, y) {
            let least = Infinity
            for (let k = 1; k < all.length; ++k) {
                const a = all[k - 1], dx = all[k].x - a.x, dy = all[k].y - a.y
                const u = Math.max(0, Math.min(1, ((x - a.x) * dx + (y - a.y) * dy) / (dx * dx + dy * dy)))
                least = Math.min(least, Math.hypot(a.x + dx * u - x, a.y + dy * u - y))
            }
            return least
        }
        const chips = ContourFrames.flatDecoration(DecorationCatalogue.decoration("starship-command-deck").contour, path, half, [], { step: 3 })
            .lines.filter(function(line) { return line.kind === "chips" })
        verify(chips.length > 12)
        for (const chip of chips) {
            const from = Math.min.apply(null, chip.points.map(function(p) { return away(p.x, p.y) }))
            chip.points.forEach(function(p, k) {
                const q = chip.points[(k + 1) % chip.points.length]
                verify(away((p.x + q.x) / 2, (p.y + q.y) / 2) > from - 1, "cuts a corner at " + p.x.toFixed(1) + ", " + p.y.toFixed(1))
            })
        }
    }

    // How far a point is from a line, closed or not.
    function fromLine(p, points, closed) {
        let least = Infinity
        for (let k = closed ? 0 : 1; k < points.length; ++k) {
            const a = points[(k + points.length - 1) % points.length], x = points[k].x - a.x, y = points[k].y - a.y, long = x * x + y * y
            const u = long > 0 ? Math.max(0, Math.min(1, ((p.x - a.x) * x + (p.y - a.y) * y) / long)) : 0
            least = Math.min(least, Math.hypot(p.x - a.x - x * u, p.y - a.y - y * u))
        }
        return least
    }

    // How far a line turns one way and back again on `reach` pixels of its way: a
    // notch in it, however small each bend is.
    function wiggle(points, reach) {
        const turns = []
        points.forEach(function(p, k) {
            const q = points[(k + 1) % points.length], long = Math.hypot(q.x - p.x, q.y - p.y)
            if (long < 0.05) return
            const angle = Math.atan2(q.y - p.y, q.x - p.x), before = turns.length ? turns[turns.length - 1].angle : angle
            turns.push({ angle: angle + 2 * Math.PI * Math.round((before - angle) / (2 * Math.PI)), long: long })
        })
        let most = 0
        for (let k = 0; k < turns.length; ++k) {
            let low = 0, high = 0
            for (let j = k + 1, far = 0; j < turns.length && far < reach; ++j) {
                far += turns[j].long
                const turn = turns[j].angle - turns[k].angle
                low = Math.min(low, turn)
                high = Math.max(high, turn)
                most = Math.max(most, Math.min(high, high - turn), Math.min(-low, turn - low))
            }
        }
        return most * 180 / Math.PI
    }

    // A vine, a weave and a wave of light go round such a corner in one line
    // without a bend in it, on the panel, and glide through it as they flow. (On
    // one row of icons a panel's short sides are hardly longer than it is wide.
    // A crack zigzags all along.)
    function test_wavesGoRoundSharpCorners_data() {
        const rows = []
        for (const id of ["elven-vine", "celtic-knot", "plasma-conduit", "green-gold-nouveau", "volcanic-rift", "alien-vortex"])
            for (const shape of ["triangle", "star", "row", "column"]) rows.push({ tag: id + ", " + shape, id: id, shape: shape })
        return rows
    }
    function test_wavesGoRoundSharpCorners(data) {
        const path = pointed(data.shape), contour = DecorationCatalogue.decoration(data.id).contour
        let before = null
        for (let phase = 0; phase < 8; ++phase) {
            const waves = ContourFrames.flatDecoration(contour, path, half, [], { step: 1.5, motion: { flow: phase * Math.PI / 18 } })
                .lines.filter(function(line) { return line.kind === "wave" })
            verify(waves.length > 0)
            waves.forEach(function(wave, line) {
                const points = wave.points, count = points.length
                if (data.id !== "volcanic-rift") verify(wiggle(points, half / 2) < 40, "a notch of " + wiggle(points, half / 2).toFixed(0) + " in phase " + phase)
                for (let k = 0; k < count; ++k) {
                    const a = points[(k + count - 1) % count], b = points[k], c = points[(k + 1) % count]
                    const at = " at " + b.x.toFixed(1) + ", " + b.y.toFixed(1) + " in phase " + phase
                    verify(fromLine(b, path.points, true) < 1.05 * half, "off the panel" + at)
                    if (!wave.closed && (k === 0 || k === count - 1)) continue
                    const x = b.x - a.x, y = b.y - a.y, u = c.x - b.x, v = c.y - b.y
                    if (Math.hypot(x, y) < 0.3 || Math.hypot(u, v) < 0.3) continue
                    const bend = Math.abs(Math.atan2(x * v - y * u, x * u + y * v)) * 180 / Math.PI
                    verify(bend < (data.id === "volcanic-rift" ? 75 : 40), "bent by " + bend.toFixed(0) + at)
                    verify(Math.hypot(x, y) < 0.8 * half, "a straight piece of " + Math.hypot(x, y).toFixed(1) + at)
                    if (before && k % 4 === 0) {
                        const moved = fromLine(b, before[line].points, wave.closed)
                        verify(moved < 0.2 * half, "jumps by " + moved.toFixed(1) + at)
                    }
                }
            })
            before = waves
        }
    }

    // Two icons in a column: the band's sides reach over each other, so there is
    // no opening between them and no line round one.
    function test_noSlitWhereTheSidesOverlap_data() {
        return [{ tag: "celtic-knot" }, { tag: "gilded-porcelain" }, { tag: "birch-branch" }]
    }
    function test_noSlitWhereTheSidesOverlap(data) {
        const contour = DecorationCatalogue.decoration(data.tag).contour
        const made = function(shape) { return ContourFrames.flatDecoration(contour, pointed(shape), half, [], { step: 1.5 }) }
        const rings = function(shape) { return made(shape).shapes[0].rings.length }
        const edges = function(shape) { return made(shape).lines.filter(function(line) { return line.kind === "edge" }).length }
        compare(rings("column"), 1)
        compare(rings("row"), 2)
        if (edges("row") > 1) verify(edges("column") < edges("row"))
    }
    // Nor is there what lies along the edge of an opening: a banner's inner
    // fringe, a book's inner gold lines.
    function test_noTrimWhereThereIsNoOpening() {
        const made = function(id, shape) { return ContourFrames.flatDecoration(DecorationCatalogue.decoration(id).contour, pointed(shape), half, [], { step: 1.5 }) }
        const fringe = function(shape) { return made("crimson-gold-banner", shape).lines.filter(function(line) { return line.kind === "fringe" }).length }
        verify(fringe("row") > 20)
        compare(fringe("column"), 0)
        compare(made("gilded-grimoire", "row").layers.length, 4)
        compare(made("gilded-grimoire", "column").layers.length, 2)
    }

    // An opening in a narrow grid's panel is there while the band sways, or never:
    // it does not come and go.
    function test_openingsStayWhileTheBandSways() {
        for (const id of ["grapevine", "carina-nebula", "oak-branch"])
            for (const shape of ["row", "column", "star", "triangle"])
                for (const wide of [0.8, 1.2]) {
                    const look = DecorationCatalogue.decoration(id), counts = []
                    for (let phase = 0; phase < 12; phase += 3)
                        counts.push(ContourFrames.flatDecoration(look.contour, pointed(shape), wide * half, [], { step: 6, motion: DecorationScene.motionAt(look, phase / 12) })
                            .shapes[0].rings.length)
                    for (const count of counts) compare(count, counts[0], id + " on a " + shape + ", " + wide + ": " + counts.join(" "))
                }
    }

    // Where a sharp corner folds a moving band over, its outline moves as evenly
    // as elsewhere: nothing comes and goes there from one picture to the next.
    function test_outlinesHoldStillInCorners_data() {
        return [{ tag: "hexagon" }, { tag: "star" }]
    }
    function test_outlinesHoldStillInCorners(data) {
        const look = DecorationCatalogue.decoration("carina-nebula"), made = []
        for (let phase = 0; phase < 12; ++phase)
            made.push(ContourFrames.flatDecoration(look.contour, pointed(data.tag), half, [], { step: 3, motion: DecorationScene.motionAt(look, phase / 12) }).shapes[0].rings)
        for (let phase = 0; phase < 12; ++phase) {
            const next = made[(phase + 1) % 12]
            compare(made[phase].length, next.length)
            made[phase].forEach(function(ring, k) {
                for (const p of ring) {
                    const moved = fromLine(p, next[k], true)
                    verify(moved < 0.28 * half, "picture " + phase + " jumps by " + moved.toFixed(1) + " at " + p.x.toFixed(0) + ", " + p.y.toFixed(0))
                }
            })
        }
    }

    // A swaying banner's fringe: each thread hangs whole, also in a corner.
    function test_fringesHangWholeInCorners_data() {
        return [{ tag: "hexagon" }, { tag: "star" }, { tag: "triangle" }]
    }
    function test_fringesHangWholeInCorners(data) {
        const look = DecorationCatalogue.decoration("crimson-gold-banner"), made = []
        for (let phase = 0; phase < 12; ++phase)
            made.push(ContourFrames.flatDecoration(look.contour, pointed(data.tag), half, [], { step: 3, motion: DecorationScene.motionAt(look, phase / 12) })
                .lines.filter(function(line) { return line.kind === "fringe" && line.points.length === 3 }))
        verify(made[0].length > 50)
        for (let phase = 0; phase < 12; ++phase) {
            const next = made[(phase + 1) % 12]
            compare(made[phase].length, next.length)
            made[phase].forEach(function(line, k) {
                line.points.forEach(function(p, n) {
                    const moved = Math.hypot(p.x - next[k].points[n].x, p.y - next[k].points[n].y)
                    verify(moved < 0.1 * half, "picture " + phase + ": a thread moves by " + moved.toFixed(1) + " at " + p.x.toFixed(0) + ", " + p.y.toFixed(0))
                })
            })
        }
    }

    // Along a curved band a line beside its middle bends with it, between the
    // band's ends as well as round them.
    function test_middleLinesBendWithTheBand() {
        const bent = { arc: [], spiral: [] }
        for (let k = 0; k <= 240; ++k) {
            bent.arc.push({ x: -300 * Math.cos(Math.PI * k / 240), y: -300 * Math.sin(Math.PI * k / 240) })
            bent.spiral.push({ x: (90 + k) * Math.cos(Math.PI * k / 60), y: (90 + k) * Math.sin(Math.PI * k / 60) })
        }
        let seen = 0
        const lined = DecorationCatalogue.decorations.filter(function(look) {
            return look.contour && (look.contour.lines || []).some(function(line) { return line.kind === "middle" })
        })
        for (const look of lined)
            for (const shape in bent) {
                const path = { points: bent[shape], closed: false, outward: { x: 0, y: -1 } }
                for (const line of ContourFrames.flatDecoration(look.contour, path, half, [200, 400, 600], { step: 4 }).lines) {
                    if (line.kind !== "middle") continue
                    ++seen
                    for (let k = 1; k < line.points.length; ++k) {
                        const a = line.points[k - 1], b = line.points[k]
                        if (Math.hypot(b.x - a.x, b.y - a.y) < half / 2) continue
                        const off = fromLine({ x: (a.x + b.x) / 2, y: (a.y + b.y) / 2 }, path.points) - Math.max(fromLine(a, path.points), fromLine(b, path.points))
                        verify(off < 0.1 * half, look.id + ", " + shape + ": a line goes " + off.toFixed(0) + " px astray")
                    }
                }
            }
        verify(seen > 40, "lines: " + seen)
    }

    // What goes once round a frame with sharp corners is there on its inner
    // side as well: the cord a fringe hangs from, a map's corridor, pipes.
    function test_linesGoRoundAFrame_data() {
        return [{ tag: "crimson-gold-banner", kind: "fringe", round: 1 }, { tag: "wizards-map", kind: "plan", round: 2 },
                { tag: "collective-hull", kind: "pipes", round: 5 }, { tag: "star-cruiser-hull", kind: "pipes", round: 2 },
                { tag: "starship-viewport", kind: "pipes", round: 4 }]
    }
    function test_linesGoRoundAFrame(data) {
        for (const shape of ["star", "triangle", "hexagon"]) {
            const made = ContourFrames.flatDecoration(DecorationCatalogue.decoration(data.tag).contour, pointed(shape), half, [], { step: 3 })
            const round = made.lines.filter(function(line) {
                let long = 0
                for (let k = 1; k < line.points.length; ++k)
                    long += Math.hypot(line.points[k].x - line.points[k - 1].x, line.points[k].y - line.points[k - 1].y)
                return line.kind === data.kind && long > made.length / 2
            })
            compare(round.length, data.round, shape)
        }
    }

    // What lies on a plait's strands stays on them while they sway.
    function test_mossSwaysWithItsStrand() {
        const look = DecorationCatalogue.decoration("jungle-liana")
        for (const shape of ["straight", "triangle"]) {
            const path = shape === "straight" ? { points: [{ x: 0, y: 0 }, { x: 900, y: 0 }], closed: false, outward: { x: 0, y: -1 } } : pointed(shape)
            for (let phase = 0; phase < 12; ++phase) {
                const made = ContourFrames.flatDecoration(look.contour, path, half, [], { step: 3, motion: DecorationScene.motionAt(look, phase / 12) })
                const strands = made.lines.filter(function(line) { return line.kind === "plait" })
                let seen = 0
                for (const layer of made.layers)
                    for (const ring of layer.rings)
                        for (const p of ring) {
                            ++seen
                            let near = 1e9
                            for (const line of strands) near = Math.min(near, fromLine(p, line.points) - line.width / 2)
                            verify(near < 0.12 * half, shape + ", " + phase + ": " + near.toFixed(1) + " beside it at " + p.x.toFixed(0) + ", " + p.y.toFixed(0))
                        }
                verify(seen > 20, shape + " " + seen)
            }
        }
    }

    // Where a band cut between the icons turns a corner, the light line round
    // the piece there goes along its edge: it is nowhere straight for longer
    // than across the band.
    function test_aPiecesLightTurnsWithIt_data() {
        return [{ tag: "triangle", icons: 7 }, { tag: "star", icons: 8 }, { tag: "row", icons: 4 }]
    }
    function test_aPiecesLightTurnsWithIt(data) {
        const path = pointed(data.tag), slots = []
        const long = path.points.reduce(function(sum, p, k) {
            const next = path.points[(k + 1) % path.points.length]
            return sum + Math.hypot(next.x - p.x, next.y - p.y)
        }, 0)
        for (let k = 0; k < data.icons; ++k) slots.push((k + 0.5) * long / data.icons)
        const loops = ContourFrames.flatDecoration(DecorationCatalogue.decoration("alien-area").contour, path, half, slots, { step: 1.5 })
            .lines.filter(function(line) { return line.kind === "loop" })
        compare(loops.length, data.icons)
        for (const loop of loops)
            loop.points.forEach(function(p, k) {
                const q = loop.points[(k + 1) % loop.points.length], straight = Math.hypot(q.x - p.x, q.y - p.y)
                verify(straight < 1.4 * half, "cuts across at " + p.x.toFixed(1) + ", " + p.y.toFixed(1) + " for " + straight.toFixed(1))
            })
    }

    // Tendrils sway on a panel with such corners, and none of them comes or goes
    // while they do.
    function test_tendrilsStayWhileTheySway_data() {
        return [{ tag: "triangle" }, { tag: "star" }, { tag: "row" }]
    }
    function test_tendrilsStayWhileTheySway(data) {
        const vine = DecorationCatalogue.decoration("grapevine"), counts = []
        for (let phase = 0; phase < 12; ++phase)
            counts.push(ContourFrames.flatDecoration(vine.contour, pointed(data.tag), half, [], { step: 3, motion: DecorationScene.motionAt(vine, phase / 12) })
                .lines.filter(function(line) { return line.kind === "tendrils" }).length)
        verify(counts[0] > 0)
        for (const count of counts) compare(count, counts[0], counts.join(" "))
    }

    // Dots there: each has its size, and none that is shown lies past the corner,
    // on the other side's.
    function test_dotsStayOnTheirSide() {
        for (const id of ["starry-night", "wizard-sapphire", "starship-light-table"]) {
            const contour = DecorationCatalogue.decoration(id).contour, path = pointed("star")
            let shown = 0, gone = 0
            for (const line of ContourFrames.flatDecoration(contour, path, half, [], { step: 3 }).lines) {
                if (!line.dots) continue
                if (line.sizes) compare(line.sizes.length, line.points.length, id)
                for (const p of line.points) if (p.gone) ++gone; else ++shown
            }
            verify(shown > 10, id)
            verify(gone > 0, id)
        }
    }

    // Streaks of light rush out past the band.
    function test_streaksAreDrawn() {
        const path = { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false, outward: { x: 0, y: -1 } }
        const made = ContourFrames.flatDecoration({ lines: [{ kind: "streaks", count: 8 }] }, path, half, [], { step: 6 })
        compare(made.lines.length, 8)
        for (const line of made.lines) compare(line.points.length, 2)
    }

    // Beads run round the ends as far apart as along the panel.
    function test_beadsRunRoundTheEnds() {
        let seen = 0
        for (const decoration of DecorationCatalogue.decorations) {
            const contour = ContourFrames.normalizedContour(decoration.contour), ends = contour.ends
            const round = function(end) { return end.outer && end.inner && (end.kind === "pill" || end.kind === "chamfer") }
            const sides = contour.lines.filter(function(l) { return l.kind === "dots" && !l.avoid }).map(function(l) { return l.side })
            if (contour.segments.kind === "icons" || !round(ends.start) || !round(ends.end)
                || !(sides.indexOf("both") >= 0 || sides.indexOf("outer") >= 0 && sides.indexOf("inner") >= 0)) continue
            const rows = laid(decoration.id).lines.filter(function(l) { return l.dots && l.kind === "dots"
                && l.points.some(function(p) { return p.y > 0.4 * half }) && l.points.some(function(p) { return p.y < -0.4 * half }) })
            compare(rows.length, 1, decoration.id)
            const beads = rows[0].points, apart = beads.map(function(p, k) { const q = beads[(k + 1) % beads.length]; return Math.hypot(p.x - q.x, p.y - q.y) })
            const usual = apart.slice().sort(function(a, b) { return a - b })[Math.floor(apart.length / 2)]
            apart.forEach(function(gap) { verify(gap > 0.75 * usual && gap < 1.15 * usual, decoration.id + ": " + gap.toFixed(1) + " where most are " + usual.toFixed(1)) })
            ++seen
        }
        verify(seen >= 7, seen + " looks")
    }

    // An engraved field ends as the panel does, as far from its edge all the
    // way round, and so does the enamel it is cut into.
    function test_anEngravedFieldRunsToTheEnds_data() {
        return [{ tag: "guilloche", id: "bright-gold-guilloche" }, { tag: "engine-turned", id: "grey-gold-engine-turned" }]
    }
    function test_anEngravedFieldRunsToTheEnds(data) {
        const contour = contourOf(data.id), made = laid(data.id), outline = made.shapes[0].rings[0]
        const cuts = [].concat.apply([], made.lines.filter(function(l) { return l.kind === "slats" }).map(function(l) { return l.points }))
        const edge = (contour.outer.base - contour.lines.find(function(l) { return l.kind === "slats" }).size) * half
        const least = Math.min.apply(null, cuts.map(function(p) { return p.x })), most = Math.max.apply(null, cuts.map(function(p) { return p.x }))
        verify(least < edge + 4 && most > long - edge - 4, least.toFixed(1) + " to " + most.toFixed(1))
        for (const p of cuts) verify(toLine(p, outline, true) > edge - 1.5, p.x.toFixed(1) + ", " + p.y.toFixed(1))
        for (const layer of made.layers)
            for (const p of layer.rings[0]) verify(toLine(p, outline, true) > edge - 2, "the field at " + p.x.toFixed(1) + ", " + p.y.toFixed(1))
    }

    // An edging along both sides goes on round the ends: the two halves meet.
    function test_edgingsRunRoundTheEnds_data() {
        return ["starship-light-table", "starship-console-amber", "alien-darkstar", "alien-invader-chrome"].map(function(id) { return { tag: id, id: id } })
    }
    function test_edgingsRunRoundTheEnds(data) {
        const own = contourOf(data.id).layers, layers = laid(data.id).layers
        const outer = layers[own.findIndex(function(l) { return l.side === "outer" })].rings[0]
        const inner = layers[own.findIndex(function(l) { return l.side === "inner" })].rings[0]
        for (const right of [false, true]) {
            const near = Math.min.apply(null, outer.map(function(p) { return Math.min.apply(null, inner.filter(function(q) { return (q.x > long / 2) === right })
                .map(function(q) { return Math.hypot(p.x - q.x, p.y - q.y) })) }))
            verify(near < 0.5, (right ? "right" : "left") + " end: " + near.toFixed(1) + " apart")
        }
    }

    // The links of a chain join its rings: none past the last one.
    function test_noLinkPastTheLastRing() {
        const parts = laid("gold-leaf-byzantine").parts
        const rings = parts.filter(function(p) { return p.kind === "ring" }), links = parts.filter(function(p) { return p.kind === "capsule" })
        verify(rings.length > 10)
        compare(links.length, rings.length - 1)
    }

    // A banner's pole, its knob and its spear stand on one line, and touch.
    function test_aBannersPoleIsWhole() {
        for (const id of ["crimson-gold-banner", "emerald-silver-banner", "sapphire-bronze-banner", "amber-black-banner"]) {
            const made = laid(id), box = function(points) {
                const x = points.map(function(p) { return p.x }), y = points.map(function(p) { return p.y })
                return { left: Math.min.apply(null, x), right: Math.max.apply(null, x), middle: (Math.min.apply(null, y) + Math.max.apply(null, y)) / 2 } }
            const pole = box(made.layers[2].rings[0]), knobs = made.parts.filter(function(p) { return p.kind === "ellipse" }).map(function(p) { return box(p.rings[0]) })
            const spears = made.parts.filter(function(p) { return p.kind === "crystal" }).map(function(p) { return box(p.rings[0]) })
            for (const piece of knobs.concat(spears)) fuzzyCompare(piece.middle, pole.middle, 0.5, id)
            verify(knobs[0].right > pole.left && knobs[1].left < pole.right && spears[0].right > knobs[0].left && spears[1].left < knobs[1].right, id)
        }
    }

    // A knot hole is cut into the wood, its lip standing round it: neither is
    // a knob lying on the bark.
    function test_aKnotHoleIsCutIn_data() {
        return ["old-oak-trunk", "oak-branch", "cedar-log", "driftwood"].map(function(id) { return { tag: id } })
    }
    function test_aKnotHoleIsCutIn(data) {
        for (const inBar of [false, true]) {
            const decoration = DecorationCatalogue.decoration(data.tag), own = !inBar || !decoration.bar ? decoration
                : Object.assign({}, decoration, { contour: Object.assign({}, decoration.contour, decoration.bar.contour) })
            const made = DecorationScene.scene(own, { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false }, half, [], { step: 2 }).elements
            const holes = made.filter(function(e) { return e.role === "part" && e.profile === "groove" })
            verify(holes.length > 0)
            const box = function(e) {
                const x = e.rings[0].map(function(p) { return p[0] }), y = e.rings[0].map(function(p) { return p[1] })
                return [Math.min.apply(null, x), Math.min.apply(null, y), Math.max.apply(null, x), Math.max.apply(null, y)]
            }
            for (const hole of holes) {
                const at = box(hole), lip = made.slice(0, made.indexOf(hole)).find(function(e) {
                    if (e.role !== "part") return false
                    const round = box(e)
                    return round[0] < at[0] && round[1] < at[1] && round[2] > at[2] && round[3] > at[3] && round[2] - round[0] < 2 * (at[2] - at[0]) })
                verify(lip, "a lip round it, drawn first")
                compare(lip.profile, "dome")
                compare(lip.rings.length, 2, "with a hole in it")
                // (Its own edge lies under the hole's.)
                const inner = lip.rings[1].map(function(p) { return p[0] })
                verify(Math.min.apply(null, inner) >= at[0] && Math.max.apply(null, inner) <= at[2])
            }
        }
    }

    // Made solid the trunk is a tube: its hole is a hollow in that, with the
    // lip it has to have, a mushroom stands out of it, and nothing that is cut
    // into flat wood is left to stick out of its sides.
    function test_aKnotHoleInARoundTrunk_data() { return test_aKnotHoleIsCutIn_data() }
    function test_aKnotHoleInARoundTrunk(data) {
        const made = DecorationScene.scene(DecorationCatalogue.decoration(data.tag), { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false }, half, [], { step: 2, solids: true })
        const holes = made.tubeMarks.filter(function(mark) { return mark.hollow }), side = function(ring) {
            return [Math.min.apply(null, ring.map(function(p) { return p[0] })), Math.max.apply(null, ring.map(function(p) { return p[0] }))] }
        verify(holes.length > 0)
        for (const hole of holes) {
            const own = side(hole.rings[0]), lip = side(hole.lip)
            verify(lip[0] < own[0] && lip[1] > own[1] && lip[1] - lip[0] < 2 * (own[1] - own[0]), "round it")
        }
        compare(made.tubeMarks.filter(function(mark) { return mark.stands }).length, data.tag === "old-oak-trunk" ? 2 : 0)
        verify(!made.elements.some(function(e) { return e.kind === "cracks" || e.kind === "ring" && e.profile === "dome" }))
    }

    // A branch divides into limbs that start in its wood, as wide together as
    // it is, and it ends between them, not in a point of its own.
    function test_aBranchDividesIntoLimbs_data() {
        return ["oak-branch", "birch-branch", "plane-tree-branch"].map(function(id) { return { tag: id, id: id } })
    }
    function test_aBranchDividesIntoLimbs(data) {
        const made = laid(data.id), wood = made.shapes[0].rings[0], limbs = made.parts.filter(function(p) { return p.ofBody })
        compare(limbs.length, 2)
        // the two edges of a ring's stretch about x, highest and lowest
        const reach = function(rings, x) {
            const y = [].concat.apply([], rings).filter(function(p) { return Math.abs(p.x - x) < 3 }).map(function(p) { return p.y })
            return y.length ? { top: Math.min.apply(null, y), bottom: Math.max.apply(null, y) } : null
        }
        for (const limb of limbs) {
            compare(outside(limb.spines[0][0], wood), 0, "its root is in the wood")
            // Each twig starts inside the limb it grows from.
            for (const twig of limb.spines.slice(1))
                verify(limb.spines.some(function(spine) { return spine !== twig && spine.some(function(p, k) {
                    return k > 0 && away(twig[0], spine[k - 1], p) < 0.6 * p.width }) }))
        }
        const from = long - 1.4 * half, trunk = reach([wood], long - 3 * half), both = reach([].concat.apply([wood], limbs.map(function(l) { return [l.rings[0]] })), from)
        verify(both.top < trunk.top + 0.2 * half && both.bottom > trunk.bottom - 0.2 * half, "as wide where they start")
        const past = wood.filter(function(p) { return p.x > long - 0.85 * half })
        verify(past.every(function(p) { return Math.abs(p.y) < 0.03 * half }), "no point of its own")

        // Drawn as one shape, all of it going the same way round.
        const flat = DecorationScene.scene(DecorationCatalogue.decoration(data.id), { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false }, half, [], { step: 2 })
        const body = flat.elements.filter(function(e) { return e.role === "body" })[0]
        verify(body.limbs && !body.evenodd)
        compare(body.rings.length, 1 + limbs.reduce(function(n, l) { return n + l.rings.length }, 0))
        const area = function(ring) { return ring.reduce(function(sum, p, k) { const q = ring[(k + 1) % ring.length]; return sum + p[0] * q[1] - q[0] * p[1] }, 0) }
        for (const ring of body.rings) verify(area(ring) >= 0)
        // Made solid each limb is a tube, and none is drawn twice.
        const solid = DecorationScene.scene(DecorationCatalogue.decoration(data.id), { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false }, half, [], { step: 2, solids: true })
        compare(solid.elements.filter(function(e) { return e.limbs }).length, 0)
        verify(solid.tubes.length >= limbs.reduce(function(n, l) { return n + l.spines.length }, 1))
    }

    // What grows from a plait of vines grows from one of its strands.
    function test_tendrilsGrowOutOfAStrand() {
        const made = laid("twisted-vine"), strands = made.lines.filter(function(l) { return l.kind === "plait" })
        const tendrils = made.lines.filter(function(l) { return l.kind === "tendrils" })
        verify(tendrils.length > 3)
        for (const tendril of tendrils)
            verify(strands.some(function(s) { return toLine(tendril.points[0], s.points, false) < s.width / 2 }), "at " + tendril.points[0].x.toFixed(0))
    }

    // The strands of a plait open out from its ends evenly: how far they swing
    // has no sudden bend where it is whole.
    function test_aPlaitOpensOutEvenly() {
        const line = { gather: 1.2 }, run = { open: true }, all = 20 * half, at = function(s) { return ContourFrames.gathered(line, run, s / all, all, half) }
        compare(at(0), 0)
        fuzzyCompare(at(1.3 * half), 1, 0.001)
        compare(ContourFrames.gathered(line, { open: false }, 0, all, half), 1, "a closed one is the same all round")
        for (let s = 1; s < 3 * half; ++s) {
            const bend = (at(s + 1) - at(s)) - (at(s) - at(s - 1))
            verify(at(s + 1) >= at(s) - 1e-9 && Math.abs(bend) < 0.005, "at " + s + ": " + bend.toFixed(4))
        }
    }

    // Rows of stones and of beads lie on the panel, whole, at its ends too.
    function test_rowsLieOnThePanel() {
        let stones = 0, beads = 0
        for (const decoration of DecorationCatalogue.decorations) {
            const contour = ContourFrames.normalizedContour(decoration.contour)
            if (contour.body.fill === "none" || contour.segments.kind === "icons") continue
            const made = laid(decoration.id), outline = made.shapes[0].rings[0]
            if (contour.parts.some(function(p) { return p.at === "period" })) {
                ++stones
                for (const part of made.parts.filter(function(p) { return p.rings }))
                    for (const p of part.rings[0]) verify(outside(p, outline) < 0.05 * half, decoration.id + "'s " + part.kind + " at " + p.x.toFixed(0) + ", " + p.y.toFixed(1))
            }
            for (const row of made.lines.filter(function(l) { return l.dots && l.kind === "dots" })) {
                ++beads
                for (const p of row.points) compare(outside(p, outline), 0, decoration.id + "'s bead at " + p.x.toFixed(0) + ", " + p.y.toFixed(1))
            }
        }
        verify(stones > 3 && beads > 7, stones + " and " + beads)
    }

    // A rod goes on under what hides its end, as thick as it is there: its
    // light does not turn at a cut nobody sees.
    function test_aRodRunsOnUnderWhatHidesItsEnd() {
        const column = laid("marble-column").shapes[0], broom = laid("racing-broom").shapes[0], branch = laid("oak-branch").shapes[0]
        compare(column.beyond.length, 2)
        compare(broom.beyond.length, 1)
        compare(branch.beyond.length, 0)
        const span = function(ring) { return { left: Math.min.apply(null, ring.map(function(p) { return p.x })), right: Math.max.apply(null, ring.map(function(p) { return p.x })),
                                               thick: Math.max.apply(null, ring.map(function(p) { return p.y })) - Math.min.apply(null, ring.map(function(p) { return p.y })) } }
        const left = span(column.beyond[0]), right = span(column.beyond[1])
        verify(left.left < -0.9 * half && left.right > 0 && left.right < 0.2 * half, "over its end by a little: " + left.right)
        verify(right.right > long + 0.9 * half && right.left < long && right.left > long - 0.2 * half)
        fuzzyCompare(left.thick, 2 * 0.9 * half, 0.1)
        fuzzyCompare(span(broom.beyond[0]).thick, 2 * 0.42 * half, 0.1, "the broom's handle, thickest there")
    }

    // The column's two scrolls are carved on its capital, all of them.
    function test_theColumnsScrollsAreOnItsCapital() {
        const made = laid("marble-column"), capital = made.parts[0].rings[0], scrolls = made.lines.filter(function(l) { return l.kind === "spiral" })
        compare(scrolls.length, 1)
        for (const p of scrolls[0].points)
            verify(outside(p, capital) === 0 && toLine(p, capital, true) > scrolls[0].width / 2, p.x.toFixed(1) + ", " + p.y.toFixed(1))
        verify(scrolls[0].points.some(function(p) { return p.y > half }) && scrolls[0].points.some(function(p) { return p.y < -half }), "one at each side")
    }

    // The light in a corner ends where the panel's side does.
    function test_aCornerLightEndsWhereTheSideTurns_data() {
        return [{ tag: "platinum", id: "platinum-edge" }, { tag: "grey gold", id: "grey-gold-frame" }]
    }
    function test_aCornerLightEndsWhereTheSideTurns(data) {
        const made = laid(data.id), light = made.lines.filter(function(l) { return l.kind === "brackets" })[1]
        const end = light.points[light.points.length - 1], corner = made.shapes[0].rings[0].filter(function(p) { return p.x > long - 0.1 })
        const turns = Math.max.apply(null, corner.map(function(p) { return p.y }))
        verify(end.x > long - 0.2 * half && end.y <= turns && end.y > turns - 0.12 * half, "ends at " + end.y.toFixed(1) + ", the side at " + turns.toFixed(1))
    }

    // No rune is half under a bar's button.
    function test_noRuneIsUnderAButton() {
        const pieces = [{ kind: "symbol", button: false }, { kind: "symbol", button: true }], runic = DecorationCatalogue.decoration("runic-stone")
        const path = { points: [{ x: 0, y: 0 }, { x: long, y: 0 }], closed: false, outward: { x: 0, y: -1 } }
        const runes = function(decoration) { return ContourFrames.flatDecoration(decoration.contour, path, half, [], { step: 2 }).lines.filter(function(l) { return l.kind === "runes" }) }
        const reach = function(lines, way) { return Math[way].apply(null, [].concat.apply([], lines.map(function(l) { return l.points.map(function(p) { return p.x }) }))) }
        const free = runes(runic)
        for (const hold of ["together", "both"]) {
            const worn = PanelButtons.put(runic, { hiltPieces: pieces, hiltHold: hold, room: { out: 1.2, in: 1.2 }, out: { x: 0, y: -1 } }), own = runes(worn)
            verify(own.length > 20 && own.length < free.length)
            verify(reach(own, "min") > worn.hilt.hold.start * half, hold)
            if (hold === "both") verify(reach(own, "max") < long - worn.hilt.hold.end * half)
            else fuzzyCompare(reach(own, "max"), reach(free, "max"), 0.4 * half, "as before at its other end")
        }
    }

    // A closed ring's path, and how far round it a point lies (0 to 1).
    function ringPath(radius) {
        const points = []
        for (let k = 0; k < 180; ++k) points.push({ x: radius * Math.sin(k * Math.PI / 90), y: -radius * Math.cos(k * Math.PI / 90) })
        return { points: points, closed: true }
    }
    function round(p) { return (Math.atan2(p.x, -p.y) / (2 * Math.PI) + 1) % 1 }

    // The arcs of one cord have it even all round a ring: in every part of
    // it as much of them, spread as wide, and no place where they end.
    function test_arcsAreEvenAllRound() {
        const radius = 300, parts = 24
        const made = ContourFrames.flatDecoration(DecorationCatalogue.decoration("plasma-arc").contour, ringPath(radius), half, [], { step: 2 })
        const arcs = made.lines.filter(function(line) { return line.kind === "lightning" })
        verify(arcs.length >= 5, arcs.length + " arcs")
        const long = [], out = [], into = []
        for (let k = 0; k < parts; ++k) { long.push(0); out.push(-Infinity); into.push(Infinity) }
        for (const arc of arcs) {
            verify(arc.closed, "an arc ends on a ring")
            for (let k = 0; k < arc.points.length; ++k) {
                const p = arc.points[k], q = arc.points[(k + 1) % arc.points.length]
                const step = Math.hypot(q.x - p.x, q.y - p.y), part = Math.floor(round(p) * parts) % parts
                verify(step < half, "an arc jumps " + step.toFixed(1) + " at " + round(p).toFixed(2))
                long[part] += step
                out[part] = Math.max(out[part], Math.hypot(p.x, p.y) - radius)
                into[part] = Math.min(into[part], Math.hypot(p.x, p.y) - radius)
            }
        }
        const usual = long.reduce(function(sum, one) { return sum + one }, 0) / parts
        for (let k = 0; k < parts; ++k) {
            const told = "part " + k + ": " + (long[k] / usual).toFixed(2) + " of the usual, " + into[k].toFixed(1) + " to " + out[k].toFixed(1)
            verify(long[k] > 0.85 * usual && long[k] < 1.15 * usual, told)
            verify(out[k] > 0.35 * half && out[k] < 0.85 * half && into[k] < -0.35 * half && into[k] > -0.85 * half, told)
        }
    }

    // On a bar they spring from one point inside each end's dome, and none
    // of them leaves the band.
    function test_arcsSpringFromTheDomes() {
        const made = laid("plasma-arc")
        const arcs = made.lines.filter(function(line) { return line.kind === "lightning" })
        verify(arcs.length >= 5, arcs.length + " arcs")
        const domes = made.parts.filter(function(part) { return part.kind === "ellipse" })
        compare(domes.length, 2)
        for (const arc of arcs) {
            verify(!arc.closed)
            const first = arc.points[0], last = arc.points[arc.points.length - 1]
            compare([first.x, first.y], [arcs[0].points[0].x, arcs[0].points[0].y])
            compare([last.x, last.y], [arcs[0].points[arcs[0].points.length - 1].x, arcs[0].points[arcs[0].points.length - 1].y])
            for (const p of arc.points) verify(Math.abs(p.y) < 0.85 * half, "an arc at " + p.x.toFixed(0) + ", " + p.y.toFixed(1))
        }
    }

    // A net of hexagons round a closed band meets itself: every side of a
    // whole cell in the band's middle has another cell on it.
    function test_aNetHasNoSeam() {
        const radius = 300
        for (const size of [radius, 287, 311]) {
            const made = ContourFrames.flatDecoration(DecorationCatalogue.decoration("force-field").contour, ringPath(size), half, [], { step: 2 })
            const middles = made.lines.filter(function(line) { return line.kind === "hexgrid" }).map(function(cell) {
                const sum = cell.points.slice(0, 6).reduce(function(s, p) { return [s[0] + p.x / 6, s[1] + p.y / 6] }, [0, 0])
                return { x: sum[0], y: sum[1] }
            }).filter(function(p) { return Math.abs(Math.hypot(p.x, p.y) - size) < 1 }).map(round).sort(function(a, b) { return a - b })
            verify(middles.length > 20, middles.length + " cells in the middle row")
            const gaps = middles.map(function(at, k) { return (middles[(k + 1) % middles.length] - at + 1) % 1 * middles.length })
            for (const gap of gaps) verify(Math.abs(gap - 1) < 0.02, size + ": cells " + gap.toFixed(2) + " of the usual apart")
        }
    }
}
