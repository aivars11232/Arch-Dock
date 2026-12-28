import QtQuick
import QtTest
import ArchDock.Rendering 1.0
import "../qml/ArchDock/Rendering/DecorationJob.js" as DecorationJob
import "../qml/ArchDock/Rendering/ContourFrames.js" as ContourFrames
import "../qml/ArchDock/Rendering/DecorationScene.js" as DecorationScene
import "../qml/ArchDock/Rendering/LayoutEngine.js" as LayoutEngine

// How much of a bar each decoration takes, as DecorationReach.js has it,
// against what is drawn.
TestCase {
    name: "DecorationReach"

    function drawn(id, thick, halfWidth, length) {
        const points = [], middle = thick / 2
        for (let k = 0; k <= 40; ++k) points.push({ x: 4 + k / 40 * (length || 992), y: middle })
        return JSON.stringify({ decoration: id, path: { points: points, closed: false, within: true, atEdge: true, outward: { x: 0, y: -1 } },
                                slots: [200, 268, 336, 404, 472], halfWidth: halfWidth, ends: 0,
                                fit: { out: middle - 4, in: middle - 4 }, choices: ({}) })
    }
    // Half the largest icon inside the outline round it, its middle `up` from
    // the line (half-widths): a square with its corners cut by a quarter, for
    // the pictures of icons seldom reach their corners.
    function largest(outline, up) {
        let half = 0
        for (let a = 0.1; a < 2.5; a += 0.02) {
            const holds = outline.every(function(at) {
                if (at.off > a) return true
                const tall = at.off <= 0.65 * a ? a : a * (1 - (at.off / a - 0.65) / 0.35 * 0.5)
                return at.outer >= up + tall && at.inner >= tall - up })
            if (!holds) break
            half = a
        }
        return half
    }
    function measured(id) {
        // On a long bar a hull deep in its middle has longer thin ends.
        const told = JSON.parse(DecorationJob.prepare(drawn(id, 76, 30))), along = JSON.parse(DecorationJob.prepare(drawn(id, 76, 30, 2400)))
        const deep = Math.min.apply(null, [told, along].map(function(one) { return (one.reachOut + one.reachIn) / one.halfWidth }))
        const contour = DecorationCatalogue.decoration(id).contour, outline = []
        for (let u = -2.4; u <= 2.4; u += 0.06) {
            const edges = ContourFrames.edgesAt(contour, 1500 + u * 30, null, 3000, false, [1500], 30, true)
            outline.push({ off: Math.abs(u), outer: edges.outer, inner: edges.inner })
        }
        // An icon stands in the middle of the arch or step drawn for it, from
        // its foot to its top; under a point only as near to it as leaves the
        // icon nearly as large as it can be there. On a plain band it stands
        // where it can be largest.
        let bay = 0
        for (const side of [contour.outer, contour.inner])
            for (const feature of (side && side.features) || [])
                if (feature.anchor === "icons" && feature.depth > 0.12) bay = Math.max(bay, feature.length / 2)
        const at = outline.reduce(function(best, one) { return one.off < best.off ? one : best })
        const middle = (at.outer - at.inner) / 2, places = [middle]
        for (let step = -30; step <= 30; ++step) places.push(step * 0.04)
        const sizes = places.map(function(up) { return largest(outline, up) }), most = Math.max.apply(null, sizes)
        let best = -1
        for (let k = 0; k < places.length; ++k)
            if (sizes[k] >= (bay > 0 ? 0.92 : 0.99) * most && (best < 0 || Math.abs(places[k] - middle) < Math.abs(places[best] - middle))) best = k
        return [told.designedOut, told.designedIn, sizes[best], places[best], bay, deep].map(function(value) { return Math.round(value * 100) / 100 })
    }

    function test_reaches_data() {
        const ids = DecorationCatalogue.decorations.map(function(own) { return own.id }), rows = []
        for (let from = 0; from < ids.length; from += 10) rows.push({ tag: String(from), ids: ids.slice(from, from + 10) })
        return rows
    }
    function test_reaches(data) {
        const wrong = []
        for (const id of data.ids) {
            const now = measured(id), had = DecorationReach.reaches[id]
            if (!had || now.some(function(value, k) { return !(Math.abs(value - had[k]) <= 0.021) }))
                wrong.push("    \"" + id + "\": [" + now.join(", ") + "],")
        }
        compare(wrong.join("\n"), "")
    }

    // What spins or sways stays in the room it was given at rest all the way
    // round: past that a bar's window cuts it off. (Vines and branches have
    // their own, the icons hanging there.)
    function test_whatMovesStaysInItsRoom() {
        const wrong = []
        for (const own of DecorationCatalogue.decorations) {
            if (DecorationReach.hanging[own.id] || !(own.animation || []).some(one => one.kind === "spin" || one.kind === "sway")) continue
            for (const full of DecorationReach.fuller[own.id] ? [false, true] : [false]) {
                const input = JSON.parse(drawn(own.id, 76, 30))
                input.path.bar = { full: full }
                input.animated = true
                const text = JSON.stringify(input), told = JSON.parse(DecorationJob.prepare(text)), had = full ? DecorationReach.fuller[own.id] : DecorationReach.reaches[own.id]
                verify(told.frames > 0, own.id)
                for (let frame = 0; frame < told.frames; ++frame) {
                    const reach = DecorationJob.reachAcross(JSON.parse(DecorationJob.sceneText(text, frame / told.frames, told.halfWidth)), input.path)
                    if (reach.out > had[0] * told.halfWidth + 1 || reach.in > had[1] * told.halfWidth + 1)
                        wrong.push(own.id + (full ? " with widgets" : "") + ", " + frame + ": " + [reach.out, reach.in].map(value => (value / told.halfWidth).toFixed(2)))
                }
            }
        }
        compare(wrong.join("\n"), "")
    }

    // How far in from either end of a bar's look its band is wide enough for an
    // icon to stand on it.
    function wideFrom(id) {
        const long = 1100, middle = 200, half = 22, points = [], slots = []
        for (let k = 0; k <= 40; ++k) points.push({ x: 4 + k / 40 * (long - 8), y: middle })
        for (let at = 120; at < long - 120; at += 68) slots.push(at)
        const text = JSON.stringify({ decoration: id, path: { points: points, closed: false, within: true, atEdge: true, outward: { x: 0, y: -1 } },
                                      slots: slots, halfWidth: half, ends: 0, fit: { out: 196, in: 196 }, choices: ({}) })
        const outer = [], inner = []
        for (let x = 0; x < long; ++x) { outer.push(-1e9); inner.push(-1e9) }
        for (const e of JSON.parse(DecorationJob.sceneText(text, -1, half)).elements) {
            if (e.role !== "body") continue
            for (const ring of e.rings) for (let k = 0; k < ring.length; ++k) {
                const a = ring[k], b = ring[(k + 1) % ring.length]
                for (let x = Math.max(0, Math.ceil(Math.min(a[0], b[0]))); x <= Math.min(long - 1, Math.max(a[0], b[0])); ++x) {
                    const y = a[0] === b[0] ? a[1] : a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0])
                    outer[x] = Math.max(outer[x], middle - y)
                    inner[x] = Math.max(inner[x], y - middle)
                }
            }
        }
        const usual = function(side) {
            const own = side.slice(long / 4, 3 * long / 4).sort(function(a, b) { return a - b })
            return 0.6 * own[own.length >> 1]
        }
        const out = usual(outer), down = usual(inner), wide = function(x) { return outer[x] >= out && inner[x] >= down }
        const ends = [0, 0]
        while (ends[0] < long / 2 && !wide(ends[0])) ++ends[0]
        while (ends[1] < long / 2 && !wide(long - 1 - ends[1])) ++ends[1]
        return ends.map(function(x) { return Math.round(Math.max(0, x - 4) / half * 100) / 100 })
    }
    // Looks with an arch for each icon have those stand clear of the ends
    // anyway, those the icons hang beside or are thinner than them have none
    // stand on them, a scroll's and a wreath's have no band, and a broken end
    // or a broom's is where the buttons are. A wand grows thinner all along it,
    // and a raptor's hull thicker up to its middle: it ends 3.15 in.
    function test_tips(data) {
        const wrong = []
        for (const id of data.ids) {
            const own = DecorationReach.reaches[id], had = DecorationReach.tips[id]
            if (own[4] > 0 || DecorationReach.hanging[id] || DecorationReach.thinner(own)
                || ["cracked-pillar", "broken-concrete-beam"].includes(id)) { if (had) wrong.push(id + " has none"); continue }
            const now = wideFrom(id), most = Math.max(now[0], now[1])
            if (id === "raptor-hull") { if (!had || had.some(function(value) { return Math.abs(value - 3.15) > 0.1 })) wrong.push(id); continue }
            if (!had ? most > 1.35 && most < 5 : now.some(function(value, k) { return Math.abs(value - had[k]) > 0.06 }))
                wrong.push("    \"" + id + "\": [" + now.join(", ") + "],")
        }
        compare(wrong.join("\n"), "")
    }
    function test_tips_data() { return test_reaches_data() }

    // The same for a look drawn otherwise along a bar (DecorationScene.alongBar).
    function drawnInABar(id) {
        const points = [], middle = 200
        for (let k = 0; k <= 80; ++k) points.push({ x: 4 + k / 80 * 2992, y: middle })
        const text = JSON.stringify({ decoration: id, path: { points: points, closed: false, within: true, atEdge: true, outward: { x: 0, y: -1 },
                                                              bar: { full: true, icon: 48, away: 60 } },
                                      slots: [600, 668, 736, 804, 872], halfWidth: 30, ends: 0, fit: { out: 196, in: 196 }, choices: ({}) })
        const told = JSON.parse(DecorationJob.prepare(text))
        // How far its wood reaches where the icons hang.
        let wood = 0
        for (const e of JSON.parse(DecorationJob.sceneText(text, -1, 30)).elements) {
            if (e.role !== "body" && e.kind !== "plait") continue
            for (const p of e.type === "stroke" ? e.points : [].concat.apply([], e.rings))
                if (p[0] > 300 && p[0] < 2700) wood = Math.max(wood, middle - p[1] + (e.type === "stroke" ? e.width / 2 : 0))
        }
        return [told.designedOut, told.designedIn, wood / 30, (told.reachOut + told.reachIn) / 30].map(function(value) { return Math.round(value * 100) / 100 })
    }
    function test_reachesInABar() {
        const differ = function(now, had) { return !had || now.some(function(value, k) { return !(Math.abs(value - had[k]) <= 0.021) }) }
        const wrong = []
        for (const id of Object.keys(DecorationReach.hanging)) {
            const now = drawnInABar(id)
            if (differ(now, DecorationReach.hanging[id])) wrong.push("    \"" + id + "\": [" + now.join(", ") + "],")
        }
        for (const id of Object.keys(DecorationReach.fuller)) {
            const now = drawnInABar(id), had = DecorationReach.fuller[id]
            if (differ([now[0], now[1], now[3]], had)) wrong.push("    \"" + id + "\": [" + [now[0], now[1], now[3]].join(", ") + "],")
        }
        compare(wrong.join("\n"), "")
    }

    // A bar that holds a clock or a tray is made deep enough for each of these to
    // have its glass inside it, and no deeper than a bar set to 70 pixels gets,
    // with its icons as large as was set or nearly so. In one that holds none a
    // branch is still thick enough to carry its icons, whether the bar is made
    // deeper for it or not.
    function test_theGlassStandsInsideIt_data() {
        const rows = []
        for (const id of ["oak-branch", "birch-branch", "plane-tree-branch", "twisted-vine", "jungle-liana", "grapevine", "mossy-trunk", "old-oak-trunk", "enchanted-moss",
                          "racing-broom", "knotted-wand"])
            for (const edge of ["bottom", "top", "left"]) rows.push({ tag: id + " " + edge, id: id, edge: edge })
        return rows
    }
    function test_theGlassStandsInsideIt(row) {
        const down = row.edge === "left", holds = down ? 49 : 37, wanted = DecorationReach.barDepth(row.id, holds, 48, row.edge)
        const most = down ? 135 : 120, hangs = row.id !== "racing-broom" && row.id !== "knotted-wand"
        verify(wanted > 70, "the bar is made deeper: " + wanted)
        verify(wanted <= 1.16 * most, "as deep as it may be, or nearly: " + wanted)
        const fit = DecorationReach.barFit(row.id, 48, Math.min(most, wanted), holds, row.edge)
        const own = hangs ? DecorationReach.hanging[row.id][3] : DecorationReach.fuller[row.id][2]
        verify(own * fit.halfWidth >= 0.84 * holds, "room for " + own * fit.halfWidth + " of " + holds)
        verify(fit.icon >= 0.84 * 48, "icons " + fit.icon)
        const deep = DecorationReach.barDepth(row.id, 0, 48, row.edge)
        compare(deep > 0, hangs)
        for (const thick of hangs ? [70, deep] : [70]) {
            const plain = DecorationReach.barFit(row.id, 48, thick, 0, row.edge), hung = DecorationReach.hanging[row.id]
            compare(plain.hung === true, hangs)
            if (!hangs) continue
            verify((hung[1] + hung[2]) * plain.halfWidth > 0.78 * plain.icon, "wood " + (hung[1] + hung[2]) * plain.halfWidth + " for icons of " + plain.icon)
            if (thick === deep) verify(plain.icon >= 47, "icons " + plain.icon)
        }
    }

    // Made twice as wide as usual a band has a bar as deep as it asks: it is
    // twice as wide there and the icons on it, or beside it, are as large as
    // before; in a bar less deep both keep inside it.
    function test_aBandMadeWider_data() {
        const rows = []
        for (const edge of ["bottom", "left"]) for (const holds of [0, 1]) rows.push({ tag: edge + (holds ? " with widgets" : ""), edge: edge, holds: holds * (edge === "left" ? 49 : 37) })
        return rows
    }
    function test_aBandMadeWider(row) {
        const most = row.edge === "left" ? 135 : 120
        for (const id of Object.keys(DecorationReach.reaches)) {
            const usual = DecorationReach.usualFit(id, 48, 70, row.holds, row.edge, most), half = 2 * usual.halfWidth
            const deep = DecorationReach.depthFor(id, half, row.holds, usual.icon, row.edge)
            const fit = DecorationReach.barFit(id, usual.icon, deep, row.holds, row.edge, half)
            verify(Math.abs(fit.halfWidth - half) < 0.02 * half + 0.6, id + ": " + fit.halfWidth + " of " + half)
            verify(fit.icon >= usual.icon - 1 && fit.icon <= usual.icon, id + ": icons of " + fit.icon + ", were " + usual.icon)
            const held = DecorationReach.barFit(id, usual.icon, 90, row.holds, row.edge, half), own = DecorationReach.hanging[id] || row.holds > 0 && DecorationReach.fuller[id] || DecorationReach.reaches[id]
            verify((own[0] + own[1]) * held.halfWidth <= 90 - 2 * DecorationReach.barMargin + 1.5, id + ": in the bar, " + held.halfWidth)
        }
        compare(DecorationReach.depthFor("nowhere", 30, row.holds, 48, row.edge), 0)
    }

    // An arch or a step the band rises in stands round an icon, never between
    // two of them.
    function test_noArchStandsBetweenIcons() {
        const wrong = []
        for (const own of DecorationCatalogue.decorations)
            for (const side of [own.contour.outer, own.contour.inner])
                for (const feature of (side && side.features) || [])
                    if (feature.anchor === "between" && feature.depth > 0 && ["arch", "step", "round"].includes(feature.kind)) wrong.push(own.id)
        compare(wrong.join(", "), "")
    }

    function test_eachIconHasItsOwnArch_data() {
        return DecorationCatalogue.decorations.filter(function(own) { return DecorationReach.reaches[own.id][4] > 0 })
            .map(function(own) { return { tag: own.id } })
    }
    // On a row and on a ring: one for each icon, as many as there are, each
    // whole (the first and the last too) and highest over its own icon, which
    // stands in its middle.
    function test_eachIconHasItsOwnArch(data) {
        const half = 24, own = DecorationReach.reaches[data.tag], contour = DecorationCatalogue.decoration(data.tag).contour
        const row = [], ring = []
        for (let k = 0; k <= 60; ++k) row.push({ x: 100 + k * 8, y: 200 })
        for (let k = 0; k < 90; ++k) ring.push({ x: 300 + 240 * Math.cos(k / 45 * Math.PI), y: 300 + 240 * Math.sin(k / 45 * Math.PI) })
        for (const count of [1, 5, 6]) for (const round of [false, true]) {
            const slots = []
            for (let k = 0; k < count; ++k) slots.push(round ? k * 240 : k * 80)
            const laid = DecorationJob.laidOut({ decoration: data.tag, path: { points: round ? ring : row, closed: round }, slots: slots,
                                                 ends: 2.5, choices: ({}) }, half)
            const line = ContourFrames.ribbon(laid.path)
            compare(laid.slots.length, count)
            for (let k = 0; k < count; ++k) {
                const foot = line.point(laid.slots[k], own[3] * half)
                fuzzyCompare(foot.x, laid.seats[k][0], 0.6)
                fuzzyCompare(foot.y, laid.seats[k][1], 0.6)
                const over = ContourFrames.edgesAt(contour, laid.slots[k], null, line.length, round, laid.slots, half, true)
                verify(Math.abs((over.outer - over.inner) / 2 - own[3]) < 0.21, "in the middle")
                const next = laid.slots[k] + 40 * (k + 1 < count || round ? 1 : -1)
                const beside = ContourFrames.edgesAt(contour, next, null, line.length, round, laid.slots, half, true)
                verify(over.outer + over.inner > beside.outer + beside.inner + 0.1, k + ": " + (over.outer + over.inner))
            }
            if (round) continue
            const ends = ContourFrames.normalizedContour(contour).ends
            verify(laid.slots[0] >= (own[4] + ends.start.size) * half - 0.01, "the first one whole")
            verify(line.length - laid.slots[count - 1] >= (own[4] + ends.end.size) * half - 0.01, "the last one whole")
        }
    }

    // A grid's frame round one row, one column or one icon is hardly wider than
    // the band: it stays where it is.
    function test_aNarrowFrameStaysWhole() {
        const area = function(points) {
            return points.reduce(function(sum, p, k) { const q = points[(k + 1) % points.length]; return sum + p.x * q.y - q.x * p.y }, 0) / 2 }
        for (const id of ["wizard-arches", "emerald-arches"]) for (const size of [[1, 1], [5, 1], [1, 4]]) {
            // (As LayoutEngine.surface has it: 0.34 of an icon round the icons' middles.)
            const half = 52 / 1.7, by = 0.34 * 52, x = 100 + 64 * (size[0] - 1), y = 100 + 64 * (size[1] - 1)
            const path = { closed: true, points: [{ x: 100 - by, y: 100 - by }, { x: x + by, y: 100 - by }, { x: x + by, y: y + by }, { x: 100 - by, y: y + by }] }
            const laid = DecorationJob.laidOut({ decoration: id, path: path, slots: [0], ends: 0, choices: ({}) }, half)
            fuzzyCompare(area(laid.path.points), area(path.points), 0.01, id + " " + size)
        }
        // Two rows of three have room.
        const path = { closed: true, points: [{ x: 82, y: 82 }, { x: 246, y: 82 }, { x: 246, y: 182 }, { x: 82, y: 182 }] }
        verify(DecorationJob.laidOut({ decoration: "wizard-arches", path: path, slots: [20], ends: 0, choices: ({}) }, 52 / 1.7).seats)
    }

    // Round a grid's rows every icon stands in the middle of its own arch, those
    // in the frame's corners too.
    function test_anIconOfAGridStandsInItsArch_data() {
        return [{ tag: "two by two", columns: 2, rows: 2 }, { tag: "four by two", columns: 4, rows: 2 }, { tag: "three by three", columns: 3, rows: 3 }]
    }
    function test_anIconOfAGridStandsInItsArch(row) {
        const icon = 52, half = icon / 1.7, step = 64, by = 0.34 * icon, far = Qt.point(100 + step * (row.columns - 1), 100 + step * (row.rows - 1))
        const path = { closed: true, points: [{ x: 100 - by, y: 100 - by }, { x: far.x + by, y: 100 - by }, { x: far.x + by, y: far.y + by }, { x: 100 - by, y: far.y + by }] }
        const centres = []
        for (let k = 0; k < row.columns * row.rows; ++k)
            centres.push({ x: 100 + step * (k % row.columns), y: 100 + step * Math.floor(k / row.columns) })
        for (const id of ["wizard-arches", "emerald-arches"]) {
            const laid = DecorationJob.laidOut({ decoration: id, path: path, slots: DecorationScene.slotsOnPath(path, centres), ends: 0, choices: ({}) }, half)
            const line = ContourFrames.ribbon(laid.path), own = DecorationReach.reaches[id][3] * half
            verify(laid.seats)
            centres.forEach(function(centre, k) {
                // (One in the middle of nine has no side of its own.)
                if (centre.x > 100 && centre.x < far.x && centre.y > 100 && centre.y < far.y) return
                // On the line its arch rises along, which is slanted at a corner.
                const at = line.point(laid.slots[k], 0), middle = line.point(laid.slots[k], own)
                const beside = ((middle.x - at.x) * (centre.y - at.y) - (middle.y - at.y) * (centre.x - at.x)) / Math.hypot(middle.x - at.x, middle.y - at.y)
                verify(Math.abs(beside) < 1.5, id + " " + k + ": " + beside.toFixed(1) + " px beside it")
                verify(Math.hypot(centre.x - middle.x, centre.y - middle.y) < by + 1.5, id + " " + k)
            })
        }
    }

    // A line that bends more tightly than it would be moved stays where it is: a
    // small spiral's outer end, where its band is closed to a ring.
    function test_noSideOfALineRunsBackwards() {
        for (const layout of ["spiral", "ribbon", "circular", "ellipse", "mobius"]) for (const count of [2, 3, 5, 10]) {
            const icon = 52, half = icon / 1.7, metrics = LayoutEngine.metrics(layout, count, icon, 8, 1, 150, 2, 18, false, 0, 6)
            const path = LayoutEngine.surface(layout, metrics, 0, 6), centres = []
            for (let k = 0; k < count; ++k) {
                const at = LayoutEngine.entryGeometry(layout, k, count, metrics, 0, 6, "upright", "canonical")
                centres.push({ x: at.x + icon / 2, y: at.y + icon / 2 })
            }
            const input = { path: path, slots: DecorationScene.slotsOnPath(path, centres), ends: 2.5, choices: ({}) }
            const at = DecorationJob.laidOut(Object.assign({ decoration: "wizard-arches" }, input), half)
            const list = at.path.closed ? at.path.points.concat([at.path.points[0]]) : at.path.points
            // Its corners turn less than right back.
            let sharpest = 1
            for (let k = 2; k < list.length; ++k) {
                const a = { x: list[k - 1].x - list[k - 2].x, y: list[k - 1].y - list[k - 2].y }, b = { x: list[k].x - list[k - 1].x, y: list[k].y - list[k - 1].y }
                const long = Math.hypot(a.x, a.y) * Math.hypot(b.x, b.y)
                if (long > 1e-6) sharpest = Math.min(sharpest, (a.x * b.x + a.y * b.y) / long)
            }
            verify(sharpest > -0.9, layout + " " + count + ": " + sharpest.toFixed(2))
        }
    }

    // On the tips of a star or a triangle an icon goes in no more than a third
    // farther than its arch's middle is, and those on the sides less far.
    function test_anIconOnATipStaysInItsArch() {
        const half = 24, by = DecorationReach.reaches["wizard-arches"][3] * half, points = [], slots = []
        const corner = function(k) { const a = (k * 120 - 90) * Math.PI / 180; return { x: 300 + 120 * Math.cos(a), y: 300 + 120 * Math.sin(a) } }
        const side = 120 * Math.sqrt(3)
        // Its sides are straight from tip to tip, as the layout makes them; their
        // middles are only there to be measured.
        for (let k = 0; k < 3; ++k) for (let n = 0; n < 2; ++n) {
            const a = corner(k), b = corner(k + 1)
            points.push({ x: a.x + (b.x - a.x) * n / 2, y: a.y + (b.y - a.y) * n / 2 })
        }
        for (let k = 0; k < 6; ++k) slots.push(k * side / 2)
        const laid = DecorationJob.laidOut({ decoration: "wizard-arches", path: { points: points, closed: true }, slots: slots, ends: 0, choices: ({}) }, half)
        const moved = laid.path.points
        for (let k = 0; k < 3; ++k) {
            const tip = corner(k), mid = { x: (tip.x + corner(k + 1).x) / 2, y: (tip.y + corner(k + 1).y) / 2 }
            fuzzyCompare(Math.hypot(moved[2 * k].x - tip.x, moved[2 * k].y - tip.y), 4 / 3 * by, 0.1)
            fuzzyCompare(Math.hypot(moved[2 * k + 1].x - mid.x, moved[2 * k + 1].y - mid.y), 2 / 3 * by, 0.1)
        }
    }

    // On a square, a triangle or a grid's frame every side is moved by as much,
    // at any size and angle, so that each icon stands in its arch's middle there
    // too.
    function test_everySideIsMovedByAsMuch() {
        const id = DecorationCatalogue.decorations.map(function(own) { return own.id }).find(function(own) { return DecorationReach.reaches[own][4] > 0
            && Math.abs(DecorationReach.reaches[own][3]) > 0.1 })
        const by = DecorationReach.reaches[id][3] * 24
        for (const corners of [3, 4, 6]) for (const radius of [90, 101.3, 140, 177.7, 220]) for (let angle = 0; angle < 90; angle += 7.5) {
            const points = []
            const corner = function(k) { const a = (k / corners * 360 + angle) * Math.PI / 180; return { x: 300 + radius * Math.cos(a), y: 300 + radius * Math.sin(a) } }
            for (let k = 0; k < corners; ++k) for (let n = 0; n < 12; ++n) {
                const a = corner(k), b = corner(k + 1)
                points.push({ x: a.x + (b.x - a.x) * n / 12, y: a.y + (b.y - a.y) * n / 12 })
            }
            const side = Math.hypot(corner(0).x - corner(1).x, corner(0).y - corner(1).y), slots = []
            for (let k = 0; k < corners; ++k) slots.push((k + 0.5) * side)
            const laid = DecorationJob.laidOut({ decoration: id, path: { points: points, closed: true }, slots: slots, ends: 0, choices: ({}) }, 24)
            const name = corners + " " + radius + " " + angle
            verify(laid.seats, name)
            compare(laid.path.points.length, points.length, name)
            const inner = radius * Math.cos(Math.PI / corners) - by
            laid.path.points.forEach(function(p, k) {
                const n = Math.floor(k / 12), a = ((n + 0.5) / corners * 360 + angle) * Math.PI / 180
                fuzzyCompare((p.x - 300) * Math.cos(a) + (p.y - 300) * Math.sin(a), inner, 0.01, name + " " + k)
            })
        }
    }
}
