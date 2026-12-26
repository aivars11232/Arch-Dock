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
}
