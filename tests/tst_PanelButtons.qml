import QtQuick
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0
import "../qml/ArchDock/Rendering/ContourFrames.js" as ContourFrames
import "../qml/ArchDock/Rendering/DecorationJob.js" as DecorationJob
import "../qml/ArchDock/Rendering/PanelButtons.js" as PanelButtons

// A bar's application launcher and power button as parts of whatever panel
// decoration it wears (PanelButtons.js).
TestCase {
    id: testCase
    name: "PanelButtons"

    readonly property var both: [{ icon: "a", kind: "symbol", button: false }, { icon: "b", kind: "symbol", button: true }]
    readonly property var looks: DecorationCatalogue.decorations.filter(function(d) { return !d.hilt }).map(function(d) { return d.id })
    // The bar's thickness and length, and the half width its icons ask for.
    property real thick: 76
    property real half: 24
    readonly property real long: shortAs > 0 ? shortAs : thick > 100 ? 800 : 400
    property real shortAs: 0
    readonly property real margin: DecorationReach.barMargin
    // (A bar whose length follows what it holds, `fitting`.)
    readonly property real fittingMargin: 5

    // A bar on an edge of the screen, as PanelDecoration2D has it:
    // what is asked of the decoration, then what is drawn.
    // (`icon`: how large the bar's icons are, unless they are not told of.)
    function asked(id, edge, choices, slots, holds, icon) {
        const down = edge === "left" || edge === "right", points = []
        const outward = { bottom: { x: 0, y: -1 }, top: { x: 0, y: 1 }, left: { x: 1, y: 0 }, right: { x: -1, y: 0 } }[edge]
        const drawn = DecorationReach.barFit(id, half * 1.7, thick, holds || 0, edge), toEdge = drawn.toEdge
        for (let k = 0; k <= 24; ++k) {
            const along = margin + k / 24 * (long - 2 * margin)
            points.push(down ? { x: thick / 2 - outward.x * toEdge, y: along } : { x: along, y: thick / 2 - outward.y * toEdge })
        }
        const input = { decoration: id, path: { points: points, closed: false, within: true, atEdge: true, outward: outward, bar: formOf(drawn, holds), icon: icon }, slots: slots || [],
                        halfWidth: drawn.hung ? drawn.halfWidth : half, ends: 0, fit: { out: thick / 2 - margin + toEdge, in: thick / 2 - margin - toEdge }, choices: choices }
        const text = JSON.stringify(input)
        return { text: text, half: JSON.parse(DecorationJob.prepare(text)).halfWidth, down: down, outward: outward }
    }
    // How a look is drawn along a bar it is fitted to (PanelScene.barForm).
    function formOf(drawn, holds) {
        return { full: holds > 0 || drawn.hung === true, icon: drawn.hung ? drawn.icon : 0, away: drawn.hung ? drawn.toEdge - drawn.iconToEdge : 0 }
    }
    // How far past the bar what hangs there is told to reach, in pixels.
    function toldPast(id, from, choices) {
        const input = JSON.parse(from.text)
        return DecorationScene.buttonsPastBar(DecorationScene.alongBar(DecorationCatalogue.decoration(id), input.path.bar, from.half), choices,
                                              from.outward, input.fit.out / from.half) * from.half
    }
    // A scene with its buttons' own parts among the others again
    // (DecorationScene.buttonsApart).
    function together(made) {
        made.elements = [].concat.apply(made.elements.filter(function(e) { return e.owner === undefined }),
                                        (made.apart || []).map(function(button) { return button.elements }))
        return made
    }
    function bar(id, edge, choices) {
        const from = asked(id, edge, choices), text = from.text, half = from.half, down = from.down, outward = from.outward
        return Object.assign(together(JSON.parse(DecorationJob.sceneText(text, -1, half))), { half: half, down: down, out: outward })
    }
    function pointsOf(element) {
        return element.type === "stroke" ? element.points : [].concat.apply([], element.rings || [])
    }
    // How far an element reaches along an axis (0: x, 1: y).
    function reach(element, axis) {
        const values = pointsOf(element).map(function(p) { return p[axis] })
        return [Math.min.apply(null, values), Math.max.apply(null, values)]
    }
    function middle(element) {
        const x = reach(element, 0), y = reach(element, 1)
        return { x: (x[0] + x[1]) / 2, y: (y[0] + y[1]) / 2 }
    }
    function icons(made) { return made.elements.filter(function(e) { return e.icon }) }

    // A house banner is held by its pole at the screen's edge, whichever that
    // is, its fringe hanging into the screen, all of it inside the bar.
    function test_aBannerIsHeldAtTheEdge_data() {
        const rows = []
        for (const id of ["crimson-gold-banner", "emerald-silver-banner", "sapphire-bronze-banner", "amber-black-banner"])
            for (const edge of ["bottom", "top", "left", "right"]) rows.push({ tag: id + " " + edge, id: id, edge: edge })
        return rows
    }
    function test_aBannerIsHeldAtTheEdge(data) {
        const from = asked(data.id, data.edge, {}), out = from.outward
        const made = JSON.parse(DecorationJob.sceneText(from.text, -1, from.half)).elements
        // How far into the screen from the bar's middle a place is.
        const into = function(p) { return (p[0] - thick / 2) * (from.down ? out.x : 0) + (p[1] - thick / 2) * (from.down ? 0 : out.y) }
        const places = function(list) { return [].concat.apply([], list.map(function(e) { return pointsOf(e).map(into) })) }
        const cloth = places(made.filter(function(e) { return e.role === "body" }))
        const threads = places(made.filter(function(e) { return e.role === "line" && e.kind === "fringe" }))
        const knobs = places(made.filter(function(e) { return e.role === "part" }))
        verify(cloth.length > 0 && threads.length > 0 && knobs.length > 0, data.tag)
        const least = function(list) { return Math.min.apply(null, list) }, most = function(list) { return Math.max.apply(null, list) }
        verify(most(knobs) < (least(cloth) + most(cloth)) / 2, "the pole is at the edge")
        verify(most(threads) > most(cloth), "the fringe hangs into the screen")
        verify(least(threads) > (least(cloth) + most(cloth)) / 2, "all of it")
        verify(least(knobs) >= -thick / 2 && most(threads) <= thick / 2, "inside the bar")
    }

    // One only turned to a side, a stand's or a picture's in Panel Studio, is as
    // it was designed and lit as a free panel is.
    function test_onlyAtTheEdgeIsALookTurnedToIt() {
        const made = function(id, atEdge) {
            const from = asked(id, "bottom", {}), input = JSON.parse(from.text)
            input.path.atEdge = atEdge
            return JSON.parse(DecorationJob.sceneText(JSON.stringify(input), -1, from.half))
        }
        const high = function(scene, kind) {
            const list = [].concat.apply([], scene.elements.filter(kind).map(function(e) { return pointsOf(e).map(function(p) { return p[1] }) }))
            return list.reduce(function(sum, y) { return sum + y }, 0) / list.length
        }
        const pole = function(e) { return e.role === "part" }, fringe = function(e) { return e.role === "line" && e.kind === "fringe" }
        const designed = made("crimson-gold-banner", false), held = made("crimson-gold-banner", true)
        verify(high(designed, pole) < high(designed, fringe), "the pole above, the fringe below")
        verify(high(held, pole) > high(held, fringe), "at the bottom edge the other way round")
        compare(made("alien-vortex", false).light, undefined)
        compare(made("alien-vortex", true).light, { x: 1, y: -1 })
    }

    // The bright streak down a tube of black gloss lies at the screen's edge:
    // it is lit from there. Every other look is lit from above on the left, as
    // a free panel is.
    function test_aStreakLiesAtTheEdge() {
        const lit = function(id, edge) {
            const from = asked(id, edge, {})
            return JSON.parse(DecorationJob.sceneText(from.text, -1, from.half)).light
        }
        for (const id of ["alien-vortex", "alien-green-gauges"]) {
            compare(lit(id, "right"), { x: -1, y: 1 })
            compare(lit(id, "bottom"), { x: 1, y: -1 })
            compare(lit(id, "left"), { x: 1, y: 1 })
            compare(lit(id, "top"), { x: 1, y: 1 })
        }
        compare(lit("polished-gold-tennis", "right"), undefined)
        compare(DecorationScene.lightAtEdge(DecorationCatalogue.decoration("alien-vortex"), null), null)
    }

    // Each is told where its icon is drawn, stands clear of the other, and
    // nothing of the look is cut off by the bar's ends or its sides.
    function checked(id, edge, choices, name) {
        const made = bar(id, edge, choices), told = made.buttons, found = icons(made), pieces = choices.hiltPieces
        verify(told, name)
        compare(told.pieces.length, pieces.length, name)
        if (DecorationScene.conjuresButtons(DecorationCatalogue.decoration(id))) {
            compare(found.length, 0, name + ": they are not on the wand")
        } else {
            compare(found.map(function(e) { return e.piece }).sort(), pieces.map(function(p, k) { return k }), name)
            for (const e of found) {
                const at = middle(e), place = told.pieces[e.piece]
                verify(Math.hypot(at.x - place.x, at.y - place.y) < 0.16 * place.size, name + ": " + JSON.stringify([at, place]))
                // (On a bar as thin as this a branch and what hangs from it are both smaller.)
                verify(place.size > (DecorationReach.hanging[id] ? 0.42 : 0.45) * thick, name + ": large enough to be seen, " + place.size)
            }
            if (told.pieces.length > 1) {
                const a = told.pieces[0], b = told.pieces[1]
                verify(Math.hypot(a.x - b.x, a.y - b.y) >= 0.98 * a.size, name + ": beside each other")
            }
        }
        // A tree's shoots go on past the bar into the screen, as far as the panel
        // is told to draw them; the corners of a leaf's picture are empty.
        const along = made.down ? 1 : 0, past = toldPast(id, asked(id, edge, choices), choices)
        const into = made.down ? made.out.x : made.out.y, low = into < 0 ? past : 0, high = into > 0 ? past : 0
        for (const e of made.elements.filter(function(e) { return (e.role === "part" || e.kind === "spiral") && pointsOf(e).length })) {
            const lengthwise = reach(e, along), across = reach(e, 1 - along)
            const spare = e.albedo && String(e.albedo.texture || "").indexOf("leaf") >= 0 ? 3 : 1.5
            verify(lengthwise[0] > -spare && lengthwise[1] < long + spare, name + ": cut off at an end " + e.kind + JSON.stringify(lengthwise))
            verify(across[0] > -low - spare && across[1] < thick + high + spare,
                   name + ": cut off at a side " + e.kind + JSON.stringify(across) + " of " + JSON.stringify([-low, thick + high]))
        }
        made.past = past
        return made
    }
    // On a thick bar at a side a button is drawn whole: a claw's tip or a crumb of
    // concrete lay past the edge there and was cut off.
    function test_nothingIsCutOffOnAThickBar() {
        thick = 140
        half = 96 / 1.7
        const cut = []
        for (const id of looks) {
            const made = bar(id, "left", { hiltPieces: both })
            const past = toldPast(id, asked(id, "left", { hiltPieces: both }), { hiltPieces: both }) > 0
            for (const button of made.apart || [])
                for (const e of button.elements.filter(function(e) { return e.type === "fill" && pointsOf(e).length })) {
                    const at = reach(e, 0)
                    if (at[0] < 0 || at[1] > thick && !past)
                        cut.push(id + " " + at.map(function(v) { return v.toFixed(1) }))
                }
        }
        thick = 76
        half = 24
        compare(cut, [])
    }
    // Only a tree's reach past the bar, and by no more than they are large.
    function test_onlyATreesReachPastTheBar() {
        const trees = ["enchanted-moss", "twisted-vine", "grapevine", "jungle-liana", "oak-branch", "birch-branch",
                       "plane-tree-branch", "mossy-trunk", "old-oak-trunk", "moss-agate-grove"]
        for (const id of looks) {
            const past = checked(id, "bottom", { hiltPieces: both }, id).past
            verify(trees.indexOf(id) >= 0 ? past < 1.2 * thick : past < 0.01, id + ": " + past)
        }
    }
    function test_everyLookHasPlacesForThem_data() { return looks.map(function(id) { return { tag: id, id: id } }) }
    function test_everyLookHasPlacesForThem(row) {
        const made = checked(row.id, "bottom", { hiltPieces: both }, row.id)
        fuzzyCompare(made.half, asked(row.id, "bottom", ({})).half, 0.001, "the band is as wide as without them")
        const apart = made.buttons.pieces[0].at !== made.buttons.pieces[1].at
        checked(row.id, "left", { hiltPieces: both, hiltHold: apart ? "together" : "both", hiltEnd: "end" }, row.id + " upright, the other way")
    }

    // One at each end or side by side, as asked, and over to the other end.
    function test_theyStandAsAsked() {
        const at = function(id, choices) {
            return bar(id, "bottom", Object.assign({ hiltPieces: both }, choices)).buttons.pieces.map(function(p) { return p.at })
        }
        compare(at("alien-pods-green", ({})), ["start", "start"])
        compare(at("alien-pods-green", { hiltHold: "both" }), ["start", "end"])
        compare(at("alien-pods-green", { hiltHold: "both", hiltEnd: "end" }), ["end", "start"])
        compare(at("alien-pods-green", { hiltEnd: "end" }), ["end", "end"])
        compare(at("wizard-emerald", ({})), ["start", "end"])
        compare(at("wizard-emerald", { hiltHold: "together" }), ["start", "start"])
        compare(at("raptor-hull", ({})), ["start", "end"])
        compare(at("raptor-hull", { hiltEnd: "end" }), ["end", "start"])
        compare(at("raptor-hull", { hiltHold: "together" }), ["start", "start"])
        compare(at("raptor-hull", { hiltHold: "together", hiltEnd: "end" }), ["end", "end"])
        for (const edge of ["bottom", "top", "left", "right"]) for (const hold of ["together", "both"]) for (const end of ["start", "end"])
            checked("raptor-hull", edge, { hiltPieces: both, hiltHold: hold, hiltEnd: end }, "raptor-hull " + edge + " " + hold + " " + end)
        // A raptor's heads are the ends of its hull: their middles are where it
        // ends, and what it has past an end is there only without one.
        const past = function(choices) {
            const from = asked("raptor-hull", "top", Object.assign({ hiltPieces: both }, choices)), own = DecorationJob.decorationOf(JSON.parse(from.text), from.half)
            return ["start", "end"].map(function(end) {
                return own.contour.parts.some(function(part) { return part.kind === "strut" && (part.at === end || part.at === "both") }) })
        }
        compare(past({ hiltPieces: [] }), [true, true])
        compare(past(({})), [false, false])
        compare(past({ hiltHold: "together" }), [false, true])
        compare(past({ hiltHold: "together", hiltEnd: "end" }), [true, false])
        for (const piece of bar("raptor-hull", "left", { hiltPieces: both, hiltHold: "both" }).buttons.pieces)
            verify(piece.s > 0.8 && piece.s < 2.6, "in the round tip of the hull: " + piece.s)
        // On a bar hardly longer than they are its third head stands beside them,
        // on the hull, and nothing of it is cut off.
        for (const own of [[120, 345], [120, 401], [120, 457], [76, 250], [76, 300]]) {
            thick = own[0]
            shortAs = own[1]
            for (const hold of ["together", "both"]) checked("raptor-hull", "bottom", { hiltPieces: both, hiltHold: hold }, "raptor-hull " + own + " " + hold)
        }
        thick = 76
        shortAs = 0
        // The launcher is at the end they start at, whatever their order.
        const turned = bar("wizard-emerald", "bottom", { hiltPieces: [both[1], both[0]] }).buttons.pieces
        compare(turned.map(function(p) { return p.at }), ["end", "start"])
    }

    function test_onEveryEdgeAndAlone() {
        for (const id of ["alien-pods-green", "oak-branch", "wizard-emerald", "raptor-hull", "knotted-wand", "cracked-pillar"]) {
            for (const edge of ["top", "right", "left"]) checked(id, edge, { hiltPieces: both }, id + " " + edge)
            for (const only of both) checked(id, "bottom", { hiltPieces: [only] }, id + " " + only.icon)
        }
    }

    // A tree has them on the side of the screen: hanging from a branch at its
    // top, on one at its bottom, and off one at either side.
    function test_theyGrowIntoTheScreen() {
        for (const id of ["oak-branch", "mossy-trunk", "grapevine", "twisted-vine", "raptor-hull"])
            for (const edge of ["bottom", "top", "left", "right"]) {
                const made = bar(id, edge, { hiltPieces: both })
                for (const place of made.buttons.pieces) {
                    const off = (place.x - thick / 2) * made.out.x + (place.y - thick / 2) * made.out.y
                    verify((made.down ? place.x : place.y) !== thick / 2 && off > 4, id + " " + edge + ": " + off)
                }
            }
    }

    // Where a tree has no button it has a leaf; any other look has nothing there.
    function test_aLeafStaysWhereThereIsNoButton() {
        const leaves = function(id, pieces) {
            return bar(id, "bottom", { hiltPieces: pieces }).elements.filter(function(e) {
                return e.role === "part" && e.albedo && String(e.albedo.texture || "").indexOf("leaf") >= 0 }).length
        }
        compare(leaves("oak-branch", []), 3, "one shoot")
        compare(leaves("oak-branch", both), 6, "a shoot for each")
        compare(bar("oak-branch", "bottom", { hiltPieces: [] }).elements.filter(function(e) { return e.grown }).length, 1)
        const own = function(pieces) { return JSON.stringify(bar("alien-pods-green", "bottom", { hiltPieces: pieces }).elements) }
        const plain = bar("alien-pods-green", "bottom", ({}))
        compare(plain.buttons, null, "none asked for, none there")
        compare(own([]), JSON.stringify(plain.elements))
    }

    // Past the panel's end, within the scrolls that curl off it, which reach
    // round two of them as round one.
    function test_theyStandWithinTheScrolls() {
        for (const choices of [{ hiltPieces: both }, { hiltPieces: both, hiltHold: "together" }]) {
            const made = bar("wizard-emerald", "bottom", choices), hold = choices.hiltHold || ""
            const curls = made.elements.filter(function(e) { return e.type === "stroke" && e.kind === "spiral" })
            verify(curls.length >= 4, hold)
            const body = made.elements.find(function(e) { return e.role === "body" })
            const band = reach(body, 0)
            for (const place of made.buttons.pieces) {
                const near = curls.filter(function(e) { return place.at === "start" ? reach(e, 0)[0] < 120 : reach(e, 0)[1] > 280 })
                verify(place.at === "start" ? place.x + place.size / 2 < band[0] + 1 : place.x - place.size / 2 > band[1] - 1, hold)
                verify(Math.min.apply(null, near.map(function(e) { return reach(e, 1)[0] })) < place.y - place.size / 2, hold)
                verify(Math.max.apply(null, near.map(function(e) { return reach(e, 1)[1] })) > place.y + place.size / 2, hold)
                for (const curl of near) for (const p of curl.points)
                    verify(Math.hypot(p[0] - place.x, p[1] - place.y) > place.size / 2 - 0.5, hold + ": clear of the scroll")
            }
        }
    }

    // The scroll over the power button is a picture of its own, and grows with
    // the buttons that come out of that: at first it is just as it is on the
    // panel, on every edge; then what is over its straight run is that much
    // higher, and nothing else of it has moved.
    function test_theScrollGrowsWithThem_data() {
        const rows = []
        for (const id of ["wizard-emerald", "gold-leaf-scroll", "elven-vine"]) for (const edge of ["bottom", "top", "left", "right"])
            for (const choices of [{}, { hiltHold: "together" }, { hiltEnd: "end" }])
                rows.push({ tag: id + " " + edge + " " + JSON.stringify(choices), id: id, edge: edge, choices: choices })
        return rows
    }
    function test_theScrollGrowsWithThem(row) {
        const from = asked(row.id, row.edge, Object.assign({ hiltPieces: both }, row.choices))
        const made = JSON.parse(DecorationJob.sceneText(from.text, -1, from.half)), told = made.buttons, own = told.pieces[1]
        const curls = function(elements) { return elements.filter(function(e) { return e.type === "stroke" && e.kind === "spiral" }) }
        compare(made.apart.length, 3, "two buttons and the scroll")
        compare(curls(made.apart[2].elements).length, 1)
        verify(curls(made.elements).length >= 1)
        compare(told.scroll.at, own.at)
        const drawn = curls(made.apart[2].elements)[0].points, way = from.outward, sign = own.at === "end" ? 1 : -1
        const scroll = Object.assign({ s: own.s, sign: sign, side: sign * (from.down ? -way.x : way.y) }, told.scroll)
        const seen = function(taller) {
            const grown = DecorationScene.buttonScroll(DecorationCatalogue.decoration(row.id), Object.assign({ taller: taller }, scroll))
            return { grown: grown, points: grown.points.map(function(p) {
                // Along the way they come out, and to the left of that.
                return [own.x + (way.x * p[0] + way.y * p[1]) * from.half, own.y + (way.y * p[0] - way.x * p[1]) * from.half] }) }
        }
        const rest = seen(0), tall = seen(5)
        compare(rest.points.length, drawn.length)
        rest.points.forEach(function(p, k) { verify(Math.hypot(p[0] - drawn[k][0], p[1] - drawn[k][1]) < 0.25, k + ": " + p + " " + drawn[k]) })
        compare(tall.points.length, rest.points.length + 1)
        const up = function(p) { return p[0] * way.x + p[1] * way.y }, base = up([own.x, own.y])
        const raised = tall.points.filter(function(p) { return up(p) - base > (tall.grown.joint + 0.01) * from.half })
        verify(raised.length > drawn.length / 2)
        raised.forEach(function(p, k) {
            const was = rest.points[rest.points.length - raised.length + k]
            verify(Math.abs(up(p) - up(was) - 5 * from.half) < 0.01 && Math.abs(Math.hypot(p[0] - was[0], p[1] - was[1]) - 5 * from.half) < 0.01, k)
        })
    }

    // Its button at the panel's other end without one on it is no reason to
    // turn a look round.
    function test_noButtonTurnsNoLook() {
        for (const id of looks) {
            const at = function(end) { return bar(id, "bottom", { hiltPieces: [], hiltEnd: end }).elements.length
                + JSON.stringify(DecorationScene.hiltAsAsked(DecorationCatalogue.decoration(id), { hiltPieces: [], hiltEnd: end }).hilt.at) }
            compare(at("end"), at("start"), id)
        }
    }

    // A wand's light is where all of them are, at either end.
    function test_aWandHasThemInItsLight() {
        for (const id of ["knotted-wand", "magic-wand"]) for (const end of ["start", "end"]) {
            const made = bar(id, "bottom", { hiltPieces: both, hiltEnd: end }), places = made.buttons.pieces
            compare(JSON.stringify(places[0]), JSON.stringify(places[1]), id)
            compare(places[0].at, end === "end" ? "start" : "end", id)
            const star = made.elements.filter(function(e) { return e.kind === "star" && e.glow }).map(middle)
                .sort(function(a, b) { return end === "end" ? a.x - b.x : b.x - a.x })[0]
            verify(Math.abs(star.x - places[0].x) < 4, id + ": " + star.x + " " + places[0].x)
            const from = asked(id, "bottom", { hiltPieces: both, hiltEnd: end })
            const own = JSON.parse(DecorationJob.sceneText(from.text, -1, from.half)).apart
            compare(own.length, 1, "it is one picture")
            verify(own[0].elements.some(function(e) { return e.kind === "star" }))
        }
    }

    // Where a line runs round inside a level look's edge, a bar's clock and
    // tray stay inside it.
    function test_widgetsStandInsideALineInTheLook() {
        for (const id of ["alien-legend", "alien-hud"]) {
            const loop = DecorationCatalogue.decoration(id).contour.lines.find(function(line) { return line.kind === "loop" })
            const made = bar(id, "bottom", ({})), free = JSON.parse(DecorationJob.prepare(asked(id, "bottom", ({})).text))
            const lines = made.elements.filter(function(e) { return e.type === "stroke" && e.kind === "loop" })
            verify(lines.length > 0, id)
            // Between its two long sides, and not much less than that.
            const ys = [].concat.apply([], lines.map(function(e) { return e.points.map(function(p) { return p[1] }) }))
            const depth = Math.max.apply(null, ys) - Math.min.apply(null, ys) - loop.width * made.half
            verify(free.reachIn + free.reachOut < depth && free.reachIn + free.reachOut > 0.85 * depth,
                   id + ": " + [free.reachIn + free.reachOut, depth])
        }
    }

    // A broom's stand on its brush, whichever end that is at, and one at the
    // handle's end is the golden cap there, grown to hold it.
    function test_aBroomHasThemOnItsBrush() {
        const brushOf = function(made) { return made.elements.filter(function(e) { return e.kind === "polygon" && !e.owner && reach(e, 0)[1] - reach(e, 0)[0] > 3 * made.half })
            .sort(function(a, b) { return reach(b, 0)[1] - reach(b, 0)[0] - reach(a, 0)[1] + reach(a, 0)[0] })[0] }
        const on = function(place, brush) { const x = reach(brush, 0), y = reach(brush, 1)
            return place.x - place.size / 2 > x[0] && place.x + place.size / 2 < x[1] && Math.abs(place.y - (y[0] + y[1]) / 2) < 0.2 * place.size }
        const caps = function(made) { return made.elements.filter(function(e) { return e.kind === "capsule" && e.albedo && String(e.albedo.texture || "").indexOf("gold") >= 0 }) }
        const plain = bar("racing-broom", "bottom", ({})), small = caps(plain)[0]
        compare(caps(plain).length, 1)
        for (const end of ["start", "end"]) {
            const made = bar("racing-broom", "bottom", { hiltPieces: both, hiltEnd: end }), brush = brushOf(made)
            verify(brush, end)
            verify(end === "start" ? middle(brush).x > 200 : middle(brush).x < 200, "its brush is where they are")
            for (const place of made.buttons.pieces) verify(on(place, brush), end + ": " + JSON.stringify([place, reach(brush, 0), reach(brush, 1)]))
            compare(caps(made).length, 1, "its handle ends as it does without them")
            fuzzyCompare(reach(caps(made)[0], 0)[1] - reach(caps(made)[0], 0)[0], reach(small, 0)[1] - reach(small, 0)[0], 0.5)
            // Icons and widgets start past the cap, and the ring round it, at
            // whichever end that is.
            const free = JSON.parse(DecorationJob.prepare(asked("racing-broom", "bottom", { hiltPieces: both, hiltEnd: end }).text))
            const cap = reach(caps(made)[0], 0), atStart = end === "start", past = (atStart ? cap[1] : 400 - cap[0]) - margin
            const clear = free[atStart ? "clearStart" : "clearEnd"]
            verify(clear > past + 0.2 * made.half && clear < past + 1.3 * made.half, end + ": " + JSON.stringify([clear, past]))
            compare(free[atStart ? "clearEnd" : "clearStart"], 0)
        }
        for (const end of ["start", "end"]) {
            const made = bar("racing-broom", "bottom", { hiltPieces: both, hiltHold: "both", hiltEnd: end }), places = made.buttons.pieces
            const cap = caps(made), held = places.find(function(p) { return p.at === "start" }), other = places.find(function(p) { return p.at === "end" })
            compare(cap.length, 1, "no other cap beside it")
            verify(on(other, brushOf(made)), "the other one on the brush")
            const x = reach(cap[0], 0), y = reach(cap[0], 1)
            verify(held.x - 0.35 * held.size > x[0] && held.x + 0.35 * held.size < x[1] && y[0] <= held.y - 0.48 * held.size && y[1] >= held.y + 0.48 * held.size,
                   "inside it: " + JSON.stringify([held, x, y]))
            verify(x[1] - x[0] > 1.5 * (reach(small, 0)[1] - reach(small, 0)[0]), "grown")
            verify(x[0] > 0 && x[1] < 0.3 * 400, "at the handle's end")
        }
    }

    // Another colour is drawn as it was measured before, with nothing of it
    // measured anew; another size, or a button more, is measured for itself.
    function test_aColourIsNotMeasuredAnew() {
        const known = function() { return DecorationJob.measurements.map(function(m) { return m.key }).sort().join() }
        const made = bar("wizard-emerald", "bottom", { hiltPieces: both }), before = known()
        const coloured = bar("wizard-emerald", "bottom", { hiltPieces: both, main: "#ff8800", light: "#20d060" })
        compare(known(), before)
        compare(coloured.half, made.half)
        verify(JSON.stringify(coloured.elements) !== JSON.stringify(made.elements), "it is in that colour")
        bar("wizard-emerald", "bottom", { hiltPieces: [both[0]] })
        verify(known() !== before)
        for (const id of looks.slice(0, 9)) bar(id, "left", { hiltPieces: both })
        verify(DecorationJob.measurements.length <= 12)
    }

    // A bar that fits what it holds is as long as that and the room its look
    // needs at its ends, and drawn at that length the look may need another.
    // It comes to rest all the same.
    function test_aBarThatFitsComesToRest_data() {
        return [["frost-crystal", 317, true], ["dragon-scale", 317, true], ["owl-feather", 300, false], ["serpent-coil", 333, true],
                ["raptor-hull", 317, false], ["alien-vents", 333, false]].map(function(own) {
            return { tag: own[0] + (own[2] ? "" : ", no buttons"), id: own[0], content: own[1], pieces: own[2] ? both : null } })
    }
    function test_aBarThatFitsComesToRest(row) {
        const made = createTemporaryObject(fitting, testCase, { decoration: row.id, long: row.content + 80, choices: { hiltPieces: row.pieces } })
        const lengths = []
        for (let next = made.long; lengths.length < 12 && next !== lengths[lengths.length - 1];) {
            lengths.push(next)
            made.long = next
            tryCompare(made, "measured", next, 20000)
            // (A clock's width goes with the height it is given.)
            next = Math.ceil(fittingMargin + Math.max(26, made.clearStart) + row.content + 1.6 * Math.max(24, made.reachIn + made.reachOut)
                             + Math.max(26, fittingMargin + made.clearEnd))
        }
        verify(lengths.length < 12, "it goes on for ever: " + lengths.join(", "))
        // In other colours it stays as it is.
        const kept = needs(made)
        made.measured = -1
        made.choices = { hiltPieces: row.pieces, main: "#ff8800", palette: ["#20d060"] }
        tryCompare(made, "measured", made.long, 20000)
        compare(needs(made), kept)
        // Much longer it is measured as one that was never shorter.
        const long = made.long + 400
        made.long = long
        const other = createTemporaryObject(fitting, testCase, { decoration: row.id, long: long, choices: { hiltPieces: row.pieces } })
        tryCompare(made, "measured", long, 20000)
        tryCompare(other, "measured", long, 20000)
        compare(needs(made), needs(other))
    }
    function needs(from) { return JSON.stringify([from.clearStart, from.clearEnd, from.reachIn, from.reachOut, from.buttons && from.buttons.hold]) }

    // A bar of a set length gives room back once other things stand on it, or
    // in another order: it is as one that never held anything else.
    function test_aBarGivesRoomBack_data() {
        const row = function(from, count) { return [...Array(count).keys()].map(k => from + 60 * k) }
        return [{ tag: "a clock before the icons", id: "racing-broom", pieces: true, one: { iconPlaces: row(60, 5), holds: "main - -" },
                  other: { iconPlaces: row(320, 5), holds: "- main -" } },
                { tag: "the last icon gone and back", id: "alien-pods-white", pieces: false, one: { iconPlaces: [], holds: "main -" },
                  other: { iconPlaces: row(60, 3), holds: "main -" } }]
    }
    function test_aBarGivesRoomBack(row) {
        const of = Object.assign({ decoration: row.id, long: 1400, choices: { hiltPieces: row.pieces ? both : null } })
        const made = createTemporaryObject(fitting, testCase, Object.assign({}, of, row.other)), fresh = []
        for (const own of [row.one, row.other]) {
            const one = createTemporaryObject(fitting, testCase, Object.assign({}, of, own))
            tryCompare(one, "measured", 1400, 20000)
            fresh.push(needs(one))
        }
        verify(fresh[0] !== fresh[1], "the look needs another room")
        tryCompare(made, "measured", 1400, 20000)
        for (const at of [0, 1, 0, 1]) {
            made.measured = -1
            Object.assign(made, at ? row.other : row.one)
            tryCompare(made, "measured", 1400, 20000)
            compare(needs(made), fresh[at])
        }
    }
    // While it is edited everything on it has a strip beside it: what it needs
    // then is kept for itself, and with the strips gone it is as it was.
    function test_aBarGivesItsEditingRoomBack_data() {
        return [["carina-nebula", 330], ["deep-field", 330], ["driftwood", 330], ["frost-crystal", 317]].map(function(own) { return { tag: own[0], id: own[0], content: own[1] } })
    }
    function test_aBarGivesItsEditingRoomBack(row) {
        const made = createTemporaryObject(fitting, testCase, { decoration: row.id, long: row.content + 80, choices: { hiltPieces: both }, holds: "main -" })
        settle(made, row.content)
        const before = made.long
        made.holds = "main - edited"
        settle(made, row.content + 66)
        made.holds = "main -"
        settle(made, row.content)
        verify(Math.abs(made.long - before) <= 4, before + " and then " + made.long)
    }
    // Makes a bar as long as what it holds needs, and says how many lengths it
    // took.
    function settle(made, content) {
        tryCompare(made, "measured", made.long, 20000)
        for (let count = 0; ; ++count) {
            const next = Math.ceil(fittingMargin + Math.max(26, made.clearStart) + content + 1.6 * Math.max(24, made.reachIn + made.reachOut)
                                   + Math.max(26, fittingMargin + made.clearEnd))
            if (next === made.long) return count
            verify(count < 12, "it goes on for ever")
            made.long = next
            tryCompare(made, "measured", next, 20000)
        }
    }

    // A clock that shows more now and then, or an icon more in the tray, does
    // not have it look for its length all over each time.
    function test_aBarFollowsWhatGrowsOnIt() {
        const made = createTemporaryObject(fitting, testCase, { decoration: "carina-nebula", long: 380, choices: { hiltPieces: both }, holds: "main -" })
        settle(made, 285)
        settle(made, 309)
        for (const content of [285, 309]) {
            // (Long after it came to rest.)
            wait(1600)
            const count = settle(made, content)
            verify(count <= 2, content + ": " + count + " lengths")
        }
    }

    // However thick the bar is, no button is much larger than the icons on it.
    function test_theyAreAsLargeAsTheIcons_data() {
        return ["raptor-hull", "serpent-coil", "star-cruiser-hull", "carina-nebula", "starship-biomech", "laser-gate", "alien-pods-green", "gothic-cathedral", "starship-console",
                "cedar-log", "magic-wand", "knotted-wand"]
            .map(function(id) { return { tag: id } })
    }
    function test_theyAreAsLargeAsTheIcons(row) {
        for (const edge of ["bottom", "left"]) for (const icon of [20, 30, 44]) {
            const from = asked(row.tag, edge, { hiltPieces: both }, [], 0, icon), told = JSON.parse(DecorationJob.sceneText(from.text, -1, from.half)).buttons
            for (const piece of told.pieces) verify(piece.size > 0.5 * icon && piece.size <= 1.15 * icon + 0.01, edge + ", icons " + icon + ": " + piece.size)
        }
    }
    // The room for them is measured anew with the icons, and what grows past
    // the bar is told as it is drawn with those.
    function test_theirRoomGoesWithTheIcons() {
        const from = icon => asked("moss-agate-grove", "bottom", { hiltPieces: both }, [], 0, icon)
        verify(JSON.parse(DecorationJob.prepare(from(30).text)).look !== JSON.parse(DecorationJob.prepare(from(44).text)).look)
        const past = icon => DecorationScene.buttonsPastBar(DecorationCatalogue.decoration("old-oak-trunk"), { hiltPieces: both, icon: icon / half },
                                                            { x: 0, y: -1 }, 1.4) * half
        verify(past(20) < past(60), [past(20), past(60)])
        fuzzyCompare(past(0), past(400), 0.01)
    }
    // Those on a complete theme's end pieces too.
    function test_theyAreAsLargeAsTheIconsOnASkin() {
        const skin = DecorationCatalogue.skin("sci-fi-chassis-dark"), told = icon => PanelButtons.onSkin(skin, 2, 2.4, { hiltPieces: both, hiltHold: "together", icon: icon })
        const free = told(0)
        for (const icon of [0.6, 0.9, 5]) {
            const made = told(icon)
            for (const piece of made.pieces) fuzzyCompare(piece.size, Math.min(free.pieces[0].size, 1.15 * icon), 0.001)
            fuzzyCompare((made.pieces[1].s - made.pieces[0].s) / made.pieces[0].size, (free.pieces[1].s - free.pieces[0].s) / free.pieces[0].size, 0.001)
            verify(made.hold.start <= free.hold.start)
        }
    }
    // On a bar with neither decoration nor skin each has an end of its own, and
    // what stands next to one keeps clear of it.
    function test_aPlainBarHasAnEndForEach() {
        const deep = 1.8, gap = 0.2, launcher = { button: false }, power = { button: true }
        const two = PanelButtons.onBand(deep, gap, { hiltPieces: [launcher, power], hiltHold: "both" })
        compare(two.at, "both")
        compare(two.pieces.map(function(piece) { return piece.at }).join(" "), "start end")
        compare(two.pieces.map(function(piece) { return piece.s }).join(" "), "1 1")
        compare(two.pieces.map(function(piece) { return piece.size }).join(" "), "1 " + deep)
        for (const at of ["start", "end"]) verify(two.hold[at] >= 2)
        const swapped = PanelButtons.onBand(deep, gap, { hiltPieces: [launcher, power], hiltHold: "both", hiltEnd: "end" })
        compare(swapped.pieces.map(function(piece) { return piece.at }).join(" "), "end start")
        const alone = PanelButtons.onBand(deep, gap, { hiltPieces: [power], hiltHold: "both" })
        compare(alone.pieces[0].at, "end")
        compare(alone.hold.start, null)
        const together = PanelButtons.onBand(deep, gap, { hiltPieces: [launcher, power], hiltHold: "together" }), pieces = together.pieces
        compare(pieces[0].at, pieces[1].at)
        const near = pieces[0].s < pieces[1].s ? pieces : [pieces[1], pieces[0]]
        fuzzyCompare(near[1].s - near[0].s, (near[0].size + near[1].size) / 2 + gap, 0.001)
        fuzzyCompare(together.hold[pieces[0].at], near[1].s + near[1].size / 2 + gap, 0.001)
    }
    // On a hull too short for its third head beside the two at its end, the
    // place kept for that is where it is drawn.
    function test_theThirdHeadIsWhereItIsToldToBe() {
        for (const length of [900, 400, 260]) {
            shortAs = length
            const made = bar("raptor-hull", "bottom", { hiltPieces: both, hiltHold: "together" }), hull = made.buttons.hull
            shortAs = 0
            fuzzyCompare(margin + hull.from + hull.crest.at, made.launcher.x, 0.5, "a bar " + length + " long")
        }
    }

    // On a bar that runs down the screen what rises over a button, a crown or
    // a flame, points along the bar: the room kept there holds it too.
    function test_whatRisesOverThemHasRoom_data() { return looks.map(function(id) { return { tag: id, id: id } }) }
    function test_whatRisesOverThemHasRoom(row) {
        for (const end of ["start", "end"]) {
            const made = bar(row.id, "left", { hiltPieces: both, hiltHold: "both", hiltEnd: end }), buttons = made.buttons
            // (A wand's are in its light.)
            if (buttons.far || buttons.pieces.some(function(place, k) { return !made.apart[k] })) continue
            buttons.pieces.forEach(function(place, k) {
                const drawn = made.apart[k].elements.filter(function(e) {
                    return !e.grown && String(e.albedo && e.albedo.texture || "").indexOf("leaf") < 0 })
                const reaches = drawn.map(function(e) { return reach(e, 1) }), kept = margin + buttons.hold[place.at]
                const past = place.at === "start" ? Math.max.apply(null, reaches.map(function(y) { return y[1] })) - kept
                                                  : 400 - kept - Math.min.apply(null, reaches.map(function(y) { return y[0] }))
                verify(past < 4, end + " " + place.at + ": " + past.toFixed(1) + " px over the bar's own things")
            })
        }
    }
    Component {
        id: fitting
        DecorationBaker {
            property int long: 400
            // How long it was when it was drawn last.
            property int measured: -1
            readonly property var drawn: DecorationReach.barFit(decoration, 24 * 1.7, testCase.thick, 0, "bottom")
            readonly property real toEdge: drawn.toEdge
            directory: Qt.resolvedUrl("../qml/ArchDock/Rendering")
            path: ({ points: [...Array(25).keys()].map(k => ({ x: testCase.fittingMargin + k / 24 * (long - 2 * testCase.fittingMargin), y: testCase.thick / 2 + toEdge })),
                     closed: false, within: true, atEdge: true, outward: { x: 0, y: -1 }, bar: testCase.formOf(drawn, 0) })
            halfWidth: drawn.hung ? drawn.halfWidth : 26
            fit: ({ out: testCase.thick / 2 - testCase.fittingMargin + toEdge, in: testCase.thick / 2 - testCase.fittingMargin - toEdge })
            scale: 0.2
            animated: false
            onBaked: measured = long
        }
    }

    // On a look whose lights go through all colours a button keeps its own, as
    // those that come out of it do.
    function test_aButtonsLightKeepsItsColour() {
        const from = asked("alien-chassis-dark", "bottom", { hiltPieces: [both[0], Object.assign({ symbolColour: "#ff0000" }, both[1])] })
        const colours = function(phase) {
            const lights = { buttons: [], look: [] }
            for (const e of together(JSON.parse(DecorationJob.sceneText(from.text, phase, from.half))).elements)
                if (e.glow || e.emissive > 0) lights[e.owner === undefined ? "look" : "buttons"].push([e.glow, e.albedo && e.albedo.colour])
            return lights
        }
        const first = colours(0), later = colours(0.3)
        verify(first.buttons.length > 0 && first.look.length > 0)
        compare(JSON.stringify(later.buttons), JSON.stringify(first.buttons))
        verify(JSON.stringify(later.look) !== JSON.stringify(first.look), "the look's own go on")
    }

    // The power widget's others come out of its button in a line, as pieces of
    // the look, joined under their symbols where they hold to each other.
    function test_theOthersComeOutOfIt_data() { return looks.map(function(id) { return { tag: id, id: id } }) }
    function test_theOthersComeOutOfIt(row) {
        const look = DecorationCatalogue.decoration(row.id), radius = 0.9, half = 24
        for (const down of [true, false]) {
            const step = DecorationScene.buttonStep(look, radius, down) * half
            const reached = 3 * step + radius * half
            const out = together(JSON.parse(DecorationJob.sceneText(JSON.stringify({ decoration: row.id, slots: [], halfWidth: half, ends: 0,
                path: { points: [{ x: 0, y: 0 }, down ? { x: 0, y: -reached } : { x: reached, y: 0 }], closed: false },
                choices: { hiltButtons: both.concat(both[1]), hiltRadius: radius, down: down } }), -1, half)))
            compare(out.elements.filter(function(e) { return e.role !== "part" }).length, 0, "nothing of the panel")
            const found = icons(out)
            compare(found.map(function(e) { return e.piece }), [0, 1, 2])
            // (A crown touches the one over it.)
            const axis = down ? 1 : 0, spans = [0, 1, 2].map(function(k) {
                const own = out.elements.filter(function(e) { return e.piece === k && pointsOf(e).length }).map(function(e) { return reach(e, axis) })
                return [Math.min.apply(null, own.map(function(r) { return r[0] })), Math.max.apply(null, own.map(function(r) { return r[1] }))] })
            for (let k = 0; k < 2; ++k)
                verify(down ? spans[k + 1][1] <= spans[k][0] + 1.5 : spans[k][1] <= spans[k + 1][0] + 1.5, "clear of each other: " + JSON.stringify(spans))
            found.forEach(function(e, k) {
                const at = middle(e), far = (k + 1) * step
                verify(Math.hypot(at.x - (down ? 0 : far), at.y - (down ? -far : 0)) < 0.16 * 2 * radius * half, row.id)
            })
            const joins = out.elements.map(function(e, k) { return e.kind === "box" && e.piece === undefined ? k : -1 })
            const firstIcon = out.elements.indexOf(found[0])
            verify(joins.filter(function(k) { return k > firstIcon && reach(out.elements[k], down ? 1 : 0)[1]
                                                     - reach(out.elements[k], down ? 1 : 0)[0] > step * 0.97 }).length === 0, "joined under them")
        }
    }

    // Crowns stand on each other and a candle floats: nothing joins those. No
    // planet's ring runs over what is on it.
    function test_someHoldToNothing() {
        const comes = function(id, down) {
            const step = DecorationScene.buttonStep(DecorationCatalogue.decoration(id), 0.9, down) * 24, far = 3 * step
            return together(JSON.parse(DecorationJob.sceneText(JSON.stringify({ decoration: id, slots: [], halfWidth: 24, ends: 0,
                path: { points: [{ x: 0, y: 0 }, down ? { x: 0, y: -far } : { x: far, y: 0 }], closed: false },
                choices: { hiltButtons: both.concat(both[1]), hiltRadius: 0.9, down: down } }), -1, 24))) }
        const bars = function(id, down) { return comes(id, down).elements.filter(function(e) { return e.kind === "box" && e.piece === undefined && e.owner === undefined }).length }
        const of = function(nature) { return looks.filter(function(id) { return PanelButtons.lookOf(DecorationCatalogue.decoration(id)).nature === nature }) }
        const crowns = of("crowned"), candles = of("candle"), planets = of("planet")
        verify(crowns.length && candles.length && planets.length, [crowns.length, candles.length, planets.length])
        for (const id of candles) compare([bars(id, true), bars(id, false)], [0, 0], id)
        for (const id of crowns) compare([bars(id, true), bars(id, false)], [0, 3], id)
        for (const id of planets) {
            const made = bar(id, "bottom", { hiltPieces: both })
            for (const icon of icons(made)) {
                const at = middle(icon), half = reach(icon, 0)[1] - at.x, low = reach(icon, 1)[1]
                const front = made.elements.filter(function(e) { return e.kind === "polygon" && e.owner === icon.piece })
                compare(front.length, 1, id)
                for (const p of pointsOf(front[0])) if (Math.abs(p[0] - at.x) < half) verify(p[1] > low, id + ": " + [p, at.x, low])
            }
        }
    }

    // One button in a colour of the viewer's own, and what is on another in
    // one: only those change, on every look and every blade's hilt.
    function test_theyTakeColoursOfOnesOwn_data() {
        return DecorationCatalogue.decorations.map(function(d) { return { tag: d.id, id: d.id } })
    }
    function test_theyTakeColoursOfOnesOwn(row) {
        const look = DecorationCatalogue.decoration(row.id), radius = 0.9, half = 24
        const line = { points: [{ x: 0, y: 0 }, { x: 0, y: -400 }], closed: false }
        const drawn = function(first, second, both) {
            const pieces = [Object.assign({}, testCase.both[0], first), Object.assign({}, testCase.both[1], second)]
            const conjured = DecorationScene.conjuresButtons(look) || both
            const choices = conjured ? { hiltButtons: pieces, hiltRadius: radius, down: true } : { hiltPieces: pieces }
            return conjured ? together(JSON.parse(DecorationJob.sceneText(JSON.stringify({ decoration: row.id, slots: [], halfWidth: half, ends: 0,
                                                                                  path: line, choices: choices }), -1, half))).elements
                : bar(row.id, "bottom", choices).elements
        }
        // On the panel, and come out of the power button.
        for (const out of [false, true]) {
            const plain = drawn({}, {}, out), changed = drawn({ colour: "#c02040" }, { symbolColour: "#20d060" }, out)
            compare(changed.length, plain.length)
            const different = plain.map(function(e, k) { return k })
                .filter(function(k) { return JSON.stringify(plain[k]) !== JSON.stringify(changed[k]) })
            const owners = different.map(function(k) { return changed[k].owner })
            verify(owners.includes(0), row.id + ": the first button's own colour")
            verify(owners.includes(1), row.id + ": the second one's symbol")
            compare(owners.filter(function(owner) { return owner !== 0 && owner !== 1 }).length, 0, row.id + ": nothing else")
            verify(different.some(function(k) { return changed[k].owner === 0 && changed[k].recolour }))
            // (But where that could not be told from it.)
            for (const k of different) if (changed[k].owner === 0 && changed[k].kind === "icon") {
                const seen = function(e) { return DecorationScene.brightness(DecorationScene.seenColour(e)) }
                const under = seen(changed.filter(function(e) { return e.owner === 0 && e.recolour }).pop())
                verify(DecorationScene.contrast(seen(plain[k]), under) < 3.05, "its symbol is as it was")
                verify(DecorationScene.contrast(seen(changed[k]), under) > 4, "or seen better")
            }
            const symbol = changed.find(function(e) { return e.kind === "icon" && e.owner === 1 })
            verify(symbol && symbol.albedo.colour === "#20d060", row.id)
        }
        // Whatever the icon is, a photo or a drawing that is the button itself:
        // on every hilt, and on some of the others.
        if (!look.hilt && looks.indexOf(row.id) % 12 !== 0) return
        for (const kind of ["whole", "shape", "round", "light", "dark"]) {
            const plain = drawn({ kind: kind }, {}, false), as = drawn({ kind: kind, colour: "#c02040" }, {}, false)
            verify(as.some(function(e) { return e.owner === 0 && e.kind !== "icon" && e.recolour }), row.id + " " + kind)
            // A picture keeps its own, and only what gives light round it changes.
            const signed = drawn({ kind: kind, symbolColour: "#20d060" }, {}, false)
            const own = function(all) { return JSON.stringify(all.filter(function(e) { return e.owner === 0 && e.kind === "icon" })) }
            compare(own(plain) !== own(signed), kind === "shape", row.id + " " + kind)
        }
    }

    // On a tree the slice of wood is the button and lies level; a leaf beside
    // it, however broad, is not what its symbol lies on.
    function test_aTreesButtonIsItsWood_data() {
        return ["oak-branch", "plane-tree-branch", "mossy-trunk", "elven-vine", "twisted-vine", "grapevine", "jungle-liana"]
            .map(function(id) { return { tag: id, id: id } })
    }
    function test_aTreesButtonIsItsWood(row) {
        const elements = bar(row.id, "bottom", { hiltPieces: both }).elements
        for (const k of [0, 1]) {
            const level = elements.filter(function(e) { return e.owner === k && e.lift === 0.3 })
            compare(level.length, 1)
            verify(String(level[0].albedo.texture).indexOf("log-end") === 0, JSON.stringify(level[0].albedo))
        }
        // What it hangs by is no part of it: it stays as it is in any colour.
        const leaves = elements.filter(function(e) { return String((e.albedo || {}).texture).indexOf("leaf") >= 0 })
        verify(leaves.length >= 2)
        verify(leaves.every(function(e) { return e.owner === undefined }))
        const coloured = [{ colour: "#c02040" }, { colour: "#20d060" }].map(function(own, k) { return Object.assign({}, both[k], own) })
        for (const e of bar(row.id, "bottom", { hiltPieces: coloured }).elements)
            verify(e.owner !== undefined || !e.recolour, "only the wood it lies on")
    }

    // What of a button is a piece of the panel takes the colour, the finish and
    // the material chosen for that: what broke off it, a raptor's head, the shoot
    // a tree's hangs from, a console's key in one of its colours. On the panel
    // and come out of the power button.
    function test_theyFollowThePanelsOwn_data() {
        return ["cracked-pillar", "broken-concrete-beam", "garnet-shard", "raptor-hull", "oak-branch", "starship-console"]
            .map(function(id) { return { tag: id, id: id } })
    }
    function test_theyFollowThePanelsOwn(row) {
        const shoot = row.id === "oak-branch"
        const mine = function(choices, out) {
            const line = { points: [{ x: 0, y: 0 }, { x: 0, y: -400 }], closed: false }
            const all = out ? together(JSON.parse(DecorationJob.sceneText(JSON.stringify({ decoration: row.id, slots: [], halfWidth: 24, ends: 0, path: line,
                    choices: Object.assign({ hiltButtons: both, hiltRadius: 0.9, down: true }, choices) }), -1, 24))).elements
                : bar(row.id, "bottom", Object.assign({ hiltPieces: both, hiltHold: "together" }, choices)).elements
            return all.filter(function(e) { return e.bodyMaterial && (shoot ? out || e.grown : e.owner !== undefined) })
        }
        for (const out of [false, true]) {
            const own = mine({}, out)
            // (A raptor's heads are its hull itself.)
            verify(own.length >= (!out && row.id === "raptor-hull" ? 0 : out && shoot ? 1 : 2), row.id + ": " + own.length)
            verify(own.every(function(e) { return !e.recolour && !e.finish }))
            for (const e of mine({ main: "#d02020", mainFinish: "iridescent" }, out)) {
                compare(e.recolour.hue, 0)
                compare(e.finish, "iridescent")
            }
            for (const e of mine({ material: "red-jasper" }, out)) compare(e.albedo.texture, "red-jasper")
            if (row.id !== "starship-console") continue
            for (const e of own) compare(e.albedo.tint, "#cc99cc")
            for (const e of mine({ palette: ["#111111", "#22aa44", "#333333"] }, out)) compare(e.albedo.tint, "#22aa44")
        }
        // One with a colour of its own keeps that. (A head's metal round it is the hull's.)
        const coloured = both.map(function(piece) { return Object.assign({ colour: "#2040c0" }, piece) })
        for (const e of bar(row.id, "bottom", { hiltPieces: coloured, main: "#d02020" }).elements)
            if (e.owner !== undefined && e.recolour && !(e.metal > 0.5)) verify(Math.abs(e.recolour.hue - 228) < 8, e.recolour.hue)
    }
    // A colour chosen for one, or for its symbol, is that colour also under a
    // finish of the panel's and on a picture turned to another hue.
    function test_itsOwnColourIsNoOnesElse_data() {
        return ["runestone", "starship-console", "wizard-scarlet", "cracked-pillar", "garnet-shard", "sapphire-crown"]
            .map(function(id) { return { tag: id, id: id } })
    }
    function test_itsOwnColourIsNoOnesElse(row) {
        const own = both.map(function(piece) { return Object.assign({ colour: "#ff0000", symbolColour: "#2060ff" }, piece) })
        for (const choices of [{ mainFinish: "rainbow", lightFinish: "rainbow" }, { material: "deep-field", hue: 120, saturation: 1.4 }]) {
            const made = bar(row.id, "bottom", Object.assign({ hiltPieces: own, hiltHold: "together" }, choices)).elements
                .filter(function(e) { return e.owner !== undefined })
            verify(made.some(function(e) { return e.recolour }))
            for (const e of made) {
                verify(!e.recolour || (!e.finish && !e.adjust), row.id + ": " + JSON.stringify([e.recolour, e.finish, e.adjust]))
                verify(e.kind !== "icon" || (!e.lightFinish && e.albedo.colour === "#2060ff"), row.id + ": its symbol")
            }
        }
    }

    // The bar is told of all the room they need though it is too short for
    // them yet: told of what there is, it would stay so.
    function test_aShortBarIsToldOfTheirRoom() {
        for (const id of ["spellbook", "gold-leaf-scroll"]) for (const pieces of [both, [both[1]]]) {
            const hold = [120, 170, 900].map(function(length) {
                const input = JSON.stringify({ decoration: id, slots: [], halfWidth: 14, ends: 0, choices: { hiltPieces: pieces, hiltHold: "together" },
                    path: { points: [{ x: 4, y: 80 }, { x: length - 4, y: 80 }], closed: false, within: true, atEdge: true, outward: { x: 0, y: -1 } }, fit: { out: 76, in: 76 } })
                return JSON.parse(DecorationJob.sceneText(input, -1, 60)).buttons.hold
            })
            for (const short of hold.slice(0, 2)) for (const end of ["start", "end"])
                fuzzyCompare(short[end], hold[2][end], 0.5, id + ", " + pieces.length + " at the " + end)
        }
    }

    // The metal of a coin's rim is no part of a golden panel's body: it has its
    // own choice, which what is laid in it follows.
    function test_aMetalIsChosenForItself() {
        const gold = bar("golden-throne", "bottom", { hiltPieces: both, main: "#d02020" }).elements
        verify(gold.filter(function(e) { return e.owner === 0 }).every(function(e) { return !e.recolour }))
        const symbol = function(choices) { return icons(bar("steampunk-brass", "bottom", Object.assign({ hiltPieces: both }, choices)))[0].albedo.colour }
        verify(symbol({}) !== symbol({ metal: "silver" }))
        compare(symbol({ metal: "silver" }), "#f3f6fa")
    }

    // A colour chosen for a button is that of what its symbol lies on, whatever
    // is drawn after that (claws) and though it was seen through (a bubble).
    function test_theColourIsUnderTheSymbol_data() {
        return ["alien-legend", "alien-talon", "dragon-scale", "honey-onyx-talon", "ocean-tide", "aquamarine-wave", "bamboo-grove", "circuit-trace"]
            .map(function(id) { return { tag: id, id: id } })
    }
    function test_theColourIsUnderTheSymbol(row) {
        const white = both.map(function(piece) { return Object.assign({ colour: "#f0f0f0" }, piece) })
        const made = bar(row.id, "bottom", { hiltPieces: white })
        for (const icon of icons(made)) {
            const at = middle(icon)
            const face = made.elements.filter(function(e) { return e.owner === icon.owner && e.recolour && within(e.rings, at.x, at.y) }).pop()
            verify(face, "it has the colour there")
            fuzzyCompare(face.recolour.value, 240 / 255, 0.01)
            verify(!(face.opacity < 0.9), "and shows it: " + face.opacity)
        }
    }

    // A symbol of the look's own is to be told from what it lies on in any
    // colour and material: a light one on dark, a dark one on light.
    function test_symbolsAreSeenOnAnyColour() {
        const bright = function(hex) { return DecorationScene.lightness(hex) }
        const symbol = function(id, choices, own) {
            const pieces = both.map(function(piece) { return Object.assign({}, piece, own) })
            return icons(bar(id, "bottom", Object.assign({ hiltPieces: pieces }, choices)))[0] }
        for (const id of ["broken-concrete-beam", "cracked-pillar", "starship-console"]) {
            verify(bright(symbol(id, {}).albedo.colour) < 0.2, id + ": dark as designed")
            verify(bright(symbol(id, { main: "#e8d070" }).albedo.colour) < 0.2, id + ": and on a light one")
            for (const dark of [{ main: "#202020" }, { material: "obsidian" }])
                verify(bright(symbol(id, dark).albedo.colour) > 0.8, id + ": light on " + JSON.stringify(dark))
            verify(bright(symbol(id, {}, { colour: "#101010" }).albedo.colour) > 0.8, id + ": and on a button made dark")
            compare(symbol(id, { main: "#202020" }, { symbolColour: "#301010" }).albedo.colour, "#301010", "one that was chosen stays")
        }
        // Under a finish it is told from the colour that has where it stands.
        const seen = function(e, along) { return DecorationScene.brightness(DecorationScene.seenColour(e, along)) }
        compare(DecorationScene.seenColour({ albedo: { colour: "#ffffff" }, finish: "metallic-rainbow" }, 0).map(function(v) { return Math.round(v * 100) }), [100, 15, 15])
        compare(DecorationScene.seenColour({ albedo: { colour: "#000000" }, finish: "rainbow" }, 0.4), [0, 0, 0])
        for (const id of ["starship-console", "runestone"]) for (const finish of ["rainbow", "metallic-rainbow"]) {
            const own = bar(id, "bottom", { hiltPieces: both, main: "#f0f0f0", mainFinish: finish }).elements.filter(function(e) { return e.owner === 0 })
            const icon = own.find(function(e) { return e.kind === "icon" }), along = (middle(icon).x - margin) / (long - 2 * margin)
            const face = own.filter(function(e) { return e.finish }).pop()
            verify(DecorationScene.contrast(seen(icon, along), seen(face, along)) > 2, id + " " + finish)
        }
        const rune = symbol("runestone", { material: "concrete" })
        verify(bright(rune.albedo.colour) < 0.2 && !rune.glow, "a light is not seen on white stone")
        verify(!!symbol("runestone", { main: "#202020" }).glow, "it is on black stone")
    }
    // What the materials look like from afar is as their pictures are.
    function test_materialsAreTheColoursTheyAreTakenFor() {
        for (const texture in DecorationCatalogue.textureColours) {
            const seen = Qt.color(fits.colourOf({ albedo: { texture: texture } })), told = Qt.color(DecorationCatalogue.textureColours[texture])
            verify(Math.abs(seen.r - told.r) + Math.abs(seen.g - told.g) + Math.abs(seen.b - told.b) < 0.04, texture + ": " + seen + " not " + told)
        }
        for (const material of DecorationCatalogue.materials) verify(DecorationCatalogue.textureColours[material.texture], material.id)
    }
    DecorationBaker {
        id: fits
        directory: Qt.resolvedUrl("../qml/ArchDock/Rendering")
    }
    // A candle's flame takes the hue of a colour chosen for the symbol, and
    // burns as bright under a dark one.
    function test_aFlameTakesTheSymbolsHue() {
        const flame = function(own) {
            const pieces = both.map(function(piece) { return Object.assign({}, piece, own) })
            return bar("floating-candles", "bottom", { hiltPieces: pieces }).elements.find(function(e) { return e.flame && e.owner === 0 }) }
        compare(flame({}).flameHue, undefined)
        fuzzyCompare(flame({ symbolColour: "#1a5fa8" }).flameHue, 211, 2)
        verify(DecorationScene.lightness(flame({ symbolColour: "#1b1408" }).glow) > 0.4)
        compare(flame({ symbolColour: "#ffffff" }).flameHue, undefined)
    }

    // A tree's shoot has its root in the wood, on every edge, leaves the button
    // it holds free, and the bar tells how far past it all of that reaches.
    function test_aShootGrowsOutOfTheWood_data() {
        return ["oak-branch", "old-oak-trunk", "birch-branch", "plane-tree-branch", "mossy-trunk", "enchanted-moss", "grapevine"]
            .map(function(id) { return { tag: id, id: id } })
    }
    function within(rings, x, y) {
        let inside = false
        for (const ring of rings) for (let i = 0, j = ring.length - 1; i < ring.length; j = i++)
            if ((ring[i][1] > y) !== (ring[j][1] > y)
                    && x < (ring[j][0] - ring[i][0]) * (y - ring[i][1]) / (ring[j][1] - ring[i][1]) + ring[i][0]) inside = !inside
        return inside
    }
    function test_aShootGrowsOutOfTheWood(row) {
        for (const edge of ["bottom", "top", "left", "right"]) {
            const made = bar(row.id, edge, { hiltPieces: both }), name = row.id + " " + edge
            const body = made.elements.filter(function(e) { return e.role === "body" }), shoots = made.elements.filter(function(e) { return e.grown })
            compare(shoots.length, 2, name)
            for (const shoot of shoots) {
                verify(shoot.grown.reach > 4, name)
                verify(body.some(function(e) { return within(e.rings, shoot.grown.at[0], shoot.grown.at[1]) }), name + ": its root is in the wood")
                verify(!shoot.evenodd, name + ": whole where its twigs leave it")
            }
            const past = toldPast(row.id, asked(row.id, edge, { hiltPieces: both }), { hiltPieces: both })
            for (const e of made.elements) for (const p of pointsOf(e))
                verify((p[0] - thick / 2) * made.out.x + (p[1] - thick / 2) * made.out.y <= thick / 2 + past + 1 || made.down === (p[0] < 0),
                       name + ": " + p + " past " + past)
        }
    }

    // Along a bar the icons of a branch or a vine hang beside it, each from a
    // shoot of its own that is rooted in the wood, no two of them alike: clear
    // of the wood and of the buttons, inside the bar, nothing of them cut off,
    // in a bar that holds widgets too, whose glass is wholly in the wood.
    function test_anIconHangsFromItsOwnShoot_data() {
        const rows = []
        for (const id of ["oak-branch", "birch-branch", "plane-tree-branch", "twisted-vine", "jungle-liana", "grapevine", "mossy-trunk", "old-oak-trunk", "enchanted-moss"])
            for (const edge of ["bottom", "top", "left", "right"]) rows.push({ tag: id + " " + edge, id: id, edge: edge })
        return rows
    }
    function test_anIconHangsFromItsOwnShoot(row) {
        const side = row.edge === "left" || row.edge === "right", choices = { hiltPieces: both }
        for (const holds of [0, side ? 49 : 37]) {
            half = 48 / 1.7
            thick = Math.min(side ? 135 : 120, DecorationReach.barDepth(row.id, holds, 48, row.edge))
            const drawn = DecorationReach.barFit(row.id, 48, thick, holds, row.edge), away = drawn.toEdge - drawn.iconToEdge
            const icon = drawn.icon, name = row.tag + " " + thick, slots = [0, 1, 2, 3].map(function(k) { return 180 + k * (icon + 10) })
            verify(drawn.hung, name)
            verify(icon >= 0.84 * 48 && icon <= 48, name + ": as large as there is room for, " + icon)
            const from = asked(row.id, row.edge, choices, slots, holds), told = JSON.parse(DecorationJob.prepare(from.text))
            const made = together(JSON.parse(DecorationJob.sceneText(from.text, -1, from.half))), past = toldPast(row.id, from, choices)
            fuzzyCompare(from.half, drawn.halfWidth, 0.05 * drawn.halfWidth, name + ": as wide as was reckoned")
            if (holds) verify(told.reachOut + told.reachIn > 0.84 * holds, name + ": the glass is in the wood")
            const into = side ? from.outward.x : from.outward.y, axis = side ? 0 : 1, line = made.path.points[0][axis]
            const inside = function(p) { return (p[axis] - line) * into }
            // The wood ends where the icons begin.
            const wood = made.elements.filter(function(e) { return e.role === "body" || e.kind === "plait" })
            const beside = function(p) { return p[1 - axis] > 150 && p[1 - axis] < 180 + 4 * icon }
            const deep = Math.max.apply(null, wood.map(function(e) {
                return Math.max.apply(null, pointsOf(e).filter(beside).map(inside).concat(0)) + (e.type === "stroke" ? e.width / 2 : 0) }))
            verify(deep <= away - icon / 2, name + ": clear of the wood, " + [deep, away - icon / 2])
            verify(line * into + away + icon / 2 <= (into > 0 ? thick : 0) + 0.5, name + ": inside the bar")
            const shoots = made.elements.filter(function(e) { return e.grown })
            compare(shoots.length, 4 + 2, name)
            for (const piece of made.buttons.pieces) verify(piece.size > 0.7 * icon && piece.size <= 1.15 * icon + 0.01, name + ": a button of " + piece.size)
            // (Whichever end of the bar the icons are counted from.)
            const turned = asked(row.id, row.edge, choices, slots.slice().reverse(), holds)
            const theirs = together(JSON.parse(DecorationJob.sceneText(turned.text, -1, turned.half))).elements.filter(function(e) { return e.grown })
            compare(JSON.stringify(theirs.map(function(e) { return e.rings[0] })), JSON.stringify(shoots.map(function(e) { return e.rings[0] })), name)
            const own = shoots.slice(0, 4), first = own.map(function(e) { return JSON.stringify(e.rings[0].map(function(p) { return p.map(Math.round) })) })
            own.forEach(function(shoot, k) {
                const at = shoot.grown.at, middle = made.path.points[0][1 - axis] + slots[k] - margin
                // (Rooted by the icon's side, its stalk's end behind the icon.)
                verify(wood.some(function(e) {
                    return e.type === "fill" ? within(e.rings, at[0], at[1])
                        : e.points.some(function(p) { return Math.hypot(p[0] - at[0], p[1] - at[1]) < e.width / 2 + 3 }) }), name + ": rooted in the wood")
                const stalk = shoot.spines[shoot.spines.length - 1], end = stalk[stalk.length - 1]
                verify(Math.abs(inside(end) - away) < 0.6 * icon && end[1] < line + into * (side ? 0 : away) + (side ? 1e4 : 0), name + ": it holds the icon")
                verify(k === 0 || first[k] !== first[k - 1], name + ": like the one before it")
            })
            // The last button's own drawing ends before the first icon's shoot.
            const reaches = function(e) { return pointsOf(e).map(function(p) { return p[1 - axis] }) }
            const ends = margin + made.buttons.hold.start, starts = Math.min.apply(null, reaches(own[0]))
            verify(starts - (180 - icon / 2) > -0.45 * icon, name + ": near its icon, " + starts)
            verify(ends > 0, name)
            for (const e of made.elements.filter(function(e) { return e.role === "part" && pointsOf(e).length })) {
                const at = reach(e, axis), spare = String(e.albedo && e.albedo.texture || "").indexOf("leaf") >= 0 ? 3 : 1.5
                verify(at[0] > (into < 0 ? -past : 0) - spare && at[1] < thick + (into > 0 ? past : 0) + spare, name + ": cut off, " + at + " past " + past)
            }
        }
        thick = 76
        half = 24
    }

    // In wood made twice as wide an icon hangs from the same shoot, out of its
    // bark as far beside the icon as in the usual one, its leaves no thicker.
    function test_aShootIsTheSameInWiderWood_data() { return test_aShootGrowsOutOfTheWood_data() }
    function test_aShootIsTheSameInWiderWood(row) {
        for (const edge of ["bottom", "top", "left", "right"]) {
            const side = edge === "left" || edge === "right", most = side ? 135 : 120
            const usual = DecorationReach.usualFit(row.id, 48, 70, 0, edge, most), slots = [180, 260, 340]
            // Its tips and forks, from the icon's middle; how thick the leaves are.
            const leaves = []
            const hangs = function(wider) {
                half = wider * usual.halfWidth
                thick = DecorationReach.depthFor(row.id, half, 0, usual.icon, edge)
                const drawn = DecorationReach.barFit(row.id, usual.icon, thick, 0, edge, half), points = [], toEdge = drawn.toEdge
                const outward = { bottom: { x: 0, y: -1 }, top: { x: 0, y: 1 }, left: { x: 1, y: 0 }, right: { x: -1, y: 0 } }[edge]
                const line = thick / 2 - (side ? outward.x : outward.y) * toEdge, away = toEdge - drawn.iconToEdge
                for (let k = 0; k <= 24; ++k) points.push(side ? { x: line, y: margin + k * 25 } : { x: margin + k * 25, y: line })
                const text = JSON.stringify({ decoration: row.id, path: { points: points, closed: false, within: true, atEdge: true, outward: outward,
                                                  bar: Object.assign(formOf(drawn, 0), wider > 1 ? { wider: wider, rise: 2 * (usual.toEdge - usual.iconToEdge) / usual.icon } : {}) }, slots: slots, halfWidth: drawn.halfWidth, ends: 0,
                                              fit: { out: thick / 2 - margin + toEdge, in: thick / 2 - margin - toEdge }, choices: { hiltPieces: [] } })
                const made = together(JSON.parse(DecorationJob.sceneText(text, -1, drawn.halfWidth)))
                leaves.push(made.elements.filter(function(e) { return String(e.albedo && e.albedo.texture).indexOf("leaf") >= 0 })
                                .map(function(e) { return [e.height * drawn.halfWidth, e.bevel * drawn.halfWidth] }))
                // (Of each twig the end, and how far its wood reaches back where
                // it leaves the shoot.)
                return made.elements.filter(function(e) { return e.grown }).map(function(e, k) {
                    const at = margin + slots[k], out = line + (side ? outward.x : outward.y) * away
                    return e.spines.map(function(spine) { return spine[spine.length - 1] }).concat(e.rings.slice(1).map(function(ring) { return ring[0] }))
                        .map(function(p) { return side ? [p[0] - out, p[1] - at] : [p[0] - at, p[1] - out] }) })
            }
            const was = hangs(1), now = hangs(2), name = row.id + " " + edge
            compare(now.length, was.length, name)
            verify(was.length >= 3 && leaves[0].length > 0, name)
            leaves[0].forEach(function(had, k) { for (const n of [0, 1]) fuzzyCompare(leaves[1][k][n], had[n], 0.3, name + ": a leaf as thick") })
            was.slice(0, slots.length).forEach(function(limbs, k) { limbs.forEach(function(p, n) {
                verify(Math.hypot(p[0] - now[k][n][0], p[1] - now[k][n][1]) < 0.12 * usual.icon, name + " " + [k, n] + ": " + p + " is " + now[k][n]) }) })
        }
        thick = 76
        half = 24
    }

    // Moss's edge goes up and down and its shoots bend: small icons close
    // together have their shoots' feet in it all the same.
    function test_aBentShootsFootIsInTheMoss() {
        for (const row of [[40, 4], [32, 6], [32, 4]]) {
            half = row[0] / 1.7
            thick = Math.min(120, DecorationReach.barDepth("enchanted-moss", 37, row[0], "bottom"))
            const drawn = DecorationReach.barFit("enchanted-moss", row[0], thick, 37, "bottom"), slots = []
            for (let at = 180; at < long - 180; at += drawn.icon + row[1]) slots.push(at)
            const from = asked("enchanted-moss", "bottom", { hiltPieces: both }, slots, 37)
            const made = together(JSON.parse(DecorationJob.sceneText(from.text, -1, from.half)))
            const moss = made.elements.filter(function(e) { return e.role === "body" }), shoots = made.elements.filter(function(e) { return e.grown })
            compare(shoots.length, slots.length + 2)
            for (const shoot of shoots)
                verify(moss.some(function(e) { return within(e.rings, shoot.grown.at[0], shoot.grown.at[1]) }), row + ": rooted at " + shoot.grown.at)
        }
        thick = 76
        half = 24
    }

    // ---- How they move ----------------------------------------------------
    Component {
        id: comingOut
        HiltButtons2D {
            width: 200
            height: 400
            origin: Qt.point(100, 380)
            icons: ["system-lock-screen", "system-reboot", "system-shutdown"].map(function(name) { return ({ icon: name, button: true }) })
            halfWidth: 24
            buttonSize: 40
        }
    }
    function named(item, name) {
        for (const child of item.children) {
            const found = child.objectName === name ? child : named(child, name)
            if (found) return found
        }
        return null
    }
    // The light that runs along a wand's buttons, and the ring round one that is
    // clicked, are of the colour chosen for the look's lights.
    function test_theRunningLightIsOfTheChosenColour() {
        const light = function(choices) {
            return createTemporaryObject(comingOut, testCase, { decoration: "knotted-wand", choices: choices }).lightColour }
        verify(Qt.colorEqual(light({}), "#ffe6a8"), light({}))
        const red = light({ light: "#ff0000" })
        verify(red.r > 0.9 && Math.abs(red.g - red.b) < 0.02 && red.g < 0.9, red)
    }
    // Those come out of one on this look, drawn, the pointer nowhere.
    function out(decoration, motion, more) {
        const drawing = createTemporaryObject(comingOut, testCase, Object.assign({ decoration: decoration, motion: motion || null }, more))
        tryVerify(function() { return drawing.allDrawn }, 30000)
        return drawing
    }
    function still(button) {
        return button.grown === 1 && button.turned === 0 && button.risen === 0 && button.lit === 0
            && button.squeezed === 1 && button.spun === 0 && button.flashed === 0 && button.swung === 0
    }

    // Those on a bubble of glass grow a little under the pointer, at once where
    // Arch Dock's movements are switched off.
    function test_glassButtonsKeepToTheSwitch_data() {
        return [{ tag: "no movement", motion: null, atOnce: true },
                { tag: "switched off", motion: { hover: "grow", click: "press", pace: 0 }, atOnce: true },
                { tag: "moving", motion: { hover: "grow", click: "press", pace: 200 }, atOnce: false }]
    }
    function test_glassButtonsKeepToTheSwitch(row) {
        const drawing = createTemporaryObject(comingOut, shown(), { decoration: "", glass: {}, motion: row.motion })
        tryVerify(function() { return named(drawing, "glass-button-0") !== null })
        const button = named(drawing, "glass-button-0")
        compare(button.scale, 1)
        drawing.pointed = 0
        if (row.atOnce) compare(button.scale, 1.06)
        else {
            verify(button.scale < 1.06)
            tryCompare(button, "scale", 1.06)
        }
        drawing.pressed = 0
        tryCompare(button, "scale", 0.94, row.atOnce ? 1 : 2000)
    }

    // Nothing that gives light itself lies right under a button's sign: the two
    // would burn into one.
    function test_noLightLiesUnderASign() {
        const holds = function(ring, x, y) {
            let inside = false
            for (let k = 0, j = ring.length - 1; k < ring.length; j = k++)
                if ((ring[k][1] > y) !== (ring[j][1] > y) && x < (ring[j][0] - ring[k][0]) * (y - ring[k][1]) / (ring[j][1] - ring[k][1]) + ring[k][0]) inside = !inside
            return inside
        }
        for (const id of looks) {
            const made = bar(id, "bottom", { hiltPieces: [{ kind: "symbol", button: false }, { kind: "symbol", button: true }] })
            for (const sign of icons(made)) {
                const at = middle(sign), wide = reach(sign, 0), half = (wide[1] - wide[0]) / 4, own = made.elements.filter(function(e) { return e.owner === sign.owner })
                for (const p of [[0, 0], [half, 0], [-half, 0], [0, half], [0, -half]]) {
                    let lit = ""
                    for (const e of own.slice(0, own.indexOf(sign)))
                        if (e.type === "fill" && e.rings && e.rings.filter(function(ring) { return holds(ring, at.x + p[0], at.y + p[1]) }).length % 2)
                            lit = e.glow || e.emissive > 0.5 ? e.kind || e.role : e.opacity < 0.8 ? lit : ""
                    compare(lit, "", id + " gives light right under its sign")
                }
            }
        }
    }

    // A picture of one's own keeps its colours on every look, the see-through
    // ones too, and whatever the look's lights are like.
    function test_picturesStaySolid() {
        const blades = DecorationCatalogue.decorations.filter(function(d) { return d.hilt }).map(function(d) { return d.id })
        for (const id of looks.concat(blades)) for (const choices of [{}, { light: "#ff2020", lightFinish: "rainbow", mainFinish: "rainbow" }]) {
            const pieces = [{ kind: "whole", button: false }, { kind: "round", button: true }]
            const pictures = icons(bar(id, "bottom", Object.assign({ hiltPieces: pieces }, choices)))
            verify(pictures.every(function(e) { return !e.lightFinish && !e.finish && !e.recolour }), id + " keeps its colours")
            compare(pictures.length, DecorationScene.conjuresButtons(DecorationCatalogue.decoration(id)) ? 0 : 2, id)
            for (const e of pictures) { compare(e.icon, "picture", id); compare(e.opacity, 1, id); compare(e.albedo.alpha, 1, id) }
        }
    }

    // One on a blade's hilt is hardly smaller on a colour chosen for its button,
    // which is seen round it, and one cut round stays so.
    function test_picturesStayLargeOnAColour() {
        const wide = function(e) {
            const xs = e.rings[0].map(function(p) { return p[0] })
            return Math.max(...xs) - Math.min(...xs)
        }
        for (const d of DecorationCatalogue.decorations.filter(function(d) { return d.hilt })) for (const kind of ["whole", "round"]) {
            const made = [undefined, "#c02040"].map(function(colour) {
                return bar(d.id, "bottom", { hiltPieces: [{ kind: kind, button: true, colour: colour }] }) })
            const plain = icons(made[0])[0], as = icons(made[1])[0]
            verify(wide(as) > 0.75 * wide(plain), d.id + " " + kind + ": " + [wide(as), wide(plain)])
            const plate = made[1].elements.filter(function(e) { return e.recolour }).map(wide)
            verify(Math.max(...plate) > wide(as) + 3, d.id + ": its colour round it, " + [wide(as), plate])
            compare(as.fills === true, kind === "round", d.id)
            compare(as.rings[0].length > 8, kind === "round", d.id)
        }
    }

    // Each is a picture of its own, and lies where it is pressed.
    function test_eachIsAPictureOfItsOwn_data() {
        return ["wizard-emerald", "potion-glass", "force-field", "oak-branch", "plasma-blade-blue"].map(function(id) { return { tag: id, id: id } })
    }
    function test_eachIsAPictureOfItsOwn(row) {
        const drawing = out(row.id), made = drawing.baker.buttonPictures
        compare(made.map(function(own) { return own.picture }), ["button-0", "button-1", "button-2"])
        made.forEach(function(own, k) {
            const at = drawing.middleOf(k)
            verify(Math.hypot(own.x + drawing.origin.x - at.x, own.y + drawing.origin.y - at.y) < 0.16 * drawing.size, row.id)
            verify(own.box.width >= 0.6 * drawing.size && own.box.height >= 0.6 * drawing.size, JSON.stringify(own.box))
            verify(!own.moving, "it stands still")
            verify(drawing.baker.layers.every(function(name) { return name.indexOf("button") < 0 }))
        })
        // One on a decoration that moves is lit once for all of its frames.
        const loop = createTemporaryObject(moving, testCase, { })
        tryVerify(function() { return loop.frames > 1 && loop.frames === loop.frameCount }, 60000)
        compare(loop.buttonPictures.length, 2)
        verify(!loop.buttonPictures[0].moving)
    }
    Component {
        id: moving
        DecorationBaker {
            directory: Qt.resolvedUrl("../qml/ArchDock/Rendering")
            decoration: "ocean-tide"
            path: ({ points: [{ x: 0, y: 40 }, { x: 160, y: 40 }], closed: false, within: true, atEdge: true, outward: { x: 0, y: -1 } })
            halfWidth: 14
            choices: ({ hiltPieces: testCase.both })
            animated: true
        }
    }

    // Out, nothing of them lies over the button they come out of: not what they
    // are joined by either, whichever way they go.
    function test_theOneTheyComeOutOfStaysFree_data() {
        const rows = []
        for (const id of ["wizard-emerald", "oak-branch", "elven-vine", "plasma-blade-blue", "force-field"])
            for (const way of [{ x: 0, y: -1 }, { x: 0, y: 1 }, { x: 1, y: 0 }, { x: -1, y: 0 }])
                rows.push({ tag: id + " " + way.x + " " + way.y, id: id, way: way })
        return rows
    }
    function test_theOneTheyComeOutOfStaysFree(row) {
        const drawing = createTemporaryObject(comingOut, shown(), { decoration: row.id, way: row.way, width: 400, height: 400,
                                                                    origin: Qt.point(200 - 170 * row.way.x, 200 - 170 * row.way.y) })
        tryVerify(function() { return drawing.allDrawn }, 30000)
        for (const opening of ["", "each", "fade"]) for (const out of [0.4, 1]) {
            drawing.motion = { hover: "none", click: "none", opening: opening, pace: 100 }
            drawing.out = out
            const image = grabImage(drawing), radius = Math.floor(drawing.rim) - 2
            // (The light round the next one may fall on it.)
            const drawnAt = function(x, y) { return Math.abs(image.red(x, y) - 16) + Math.abs(image.green(x, y) - 24) + Math.abs(image.blue(x, y) - 32) > 75 }
            let drawnOver = 0, drawnBeside = 0
            for (let a = 0; a < 24; ++a) for (const share of [0, 0.4, 0.75]) {
                const x = Math.round(drawing.origin.x + share * radius * Math.cos(a / 12 * Math.PI)), y = Math.round(drawing.origin.y + share * radius * Math.sin(a / 12 * Math.PI))
                if (drawnAt(x, y)) ++drawnOver
            }
            const next = drawing.middleOf(0)
            if (drawnAt(Math.round(next.x), Math.round(next.y)) || drawnAt(Math.round(next.x + 6), Math.round(next.y + 5))) ++drawnBeside
            compare(drawnOver, 0, row.tag + " " + opening + " " + out)
            if (out === 1) compare(drawnBeside, 1)
            // What joins them starts right at its edge, on a shield nearer than
            // the circle round it.
            if (out === 1 && opening === "" && ["wizard-emerald", "oak-branch", "elven-vine"].indexOf(row.id) >= 0) {
                const own = drawing.baker.buttonPictures[0]
                verify(own.rims.left > drawing.least && own.rims.up > drawing.least && own.rims.right > drawing.least && own.rims.down > drawing.least)
                verify(drawing.edge <= drawing.rim && drawing.edge >= drawing.least)
                if (row.id === "wizard-emerald" && row.way.x !== 0) verify(drawing.edge < drawing.rim - 0.4, "a shield's side: " + drawing.edge + " " + drawing.rim)
                // (No shadow has any green on this ground.)
                drawing.Window.window.color = "#ff00ff"
                wait(50)
                const seen = grabImage(drawing)
                for (let far = Math.ceil(drawing.edge) + 1; far < drawing.step; ++far) {
                    const green = seen.green(Math.round(drawing.origin.x + row.way.x * far), Math.round(drawing.origin.y + row.way.y * far))
                    verify(green > 12, row.tag + ": a gap at " + far + " of " + drawing.edge + ": " + green)
                }
                drawing.Window.window.color = "#101820"
                wait(50)
            }
        }
    }

    // The scroll the bar draws and the one the buttons' window draws are one:
    // closed it is as on the panel, and grown there is no gap in it.
    Component {
        id: aBar
        Item { }
    }
    Component {
        id: barScene
        PanelScene {
            property string look: "wizard-emerald"
            property bool moving: false
            property string edge: "bottom"
            property string hold: ""
            panelDefinition: ({ schemaVersion: 2, id: "free-test", edge: edge, layout: barVertical ? "vertical" : "horizontal", layoutScale: 1, layoutAngle: 0,
                                layoutRadius: 100, layoutRows: 2, layoutPadding: 12, pathSides: 6, pathOrientation: "upright", rendererTier: "procedural2d",
                                panelThemeId: "", appearance: "glass", color: "#33566d", opacity: 1, iconSize: 40, spacing: 6, iconShape: "rounded",
                                revealZone: 8, revealHandle: "edge-strip", panelDecorationAnimation: moving, panelDecoration: look,
                                panelDecorationButtons: hold })
            runtimeState: ({ hovered: false, hoveredEntry: -1, rendererFallback: "" })
            orderedEntries: [{ id: "a", displayName: "A" }]
            hostCapabilities: ({ available: true, renderer: { effectiveTier: "procedural2d", fallbackApplied: false } })
            hiltPieces: JSON.stringify(testCase.both)
            surfaceSpanBefore: 100
            surfaceSpanAfter: 190
            surfaceSpanThickness: 76
        }
    }
    // The bar is told how large each is, as it is drawn: a broom's in its
    // handle's end is not as large as the one on its brush.
    function test_eachIsAsLargeAsItIsDrawn() {
        const scene = createTemporaryObject(barScene, shown(), { x: 120, y: 330, look: "racing-broom", hold: "both" })
        tryVerify(function() { return scene.buttonsDrawn && scene.barLauncherPlace && scene.barLauncherPlace.look.stand.length === 2 }, 30000)
        const place = scene.barLauncherPlace, drawn = scene.buttonsDrawn.pieces
        verify(place.both)
        compare(place.look.stand.map(function(own) { return own.size }), drawn.map(function(own) { return Number(own.size) }))
        compare(place.look.stand[0].size, place.size)
        verify(Math.abs(drawn[0].size - drawn[1].size) > 1, "they differ: " + [drawn[0].size, drawn[1].size])
        // As far as each picture's movements go.
        for (const k of [0, 1]) compare(named(scene, "button-picture-" + k).size, place.look.stand[k].size)
    }

    // A bar being edited holds the same in the same order, farther apart.
    function test_aBarBeingEditedIsNamedSo() {
        const scene = createTemporaryObject(barScene, shown(), { barWidgetSpans: [[10, 60]] }), order = scene.barOrder
        verify(order.length > 0)
        scene.barEdited = true
        verify(scene.barOrder !== order)
        scene.barEdited = false
        compare(scene.barOrder, order)
    }

    // A panel that is seen through is seen through as one: the panel does not
    // show through its buttons, nor what they are joined by through those that
    // come out.
    function test_seenThroughAsOne_data() {
        return ["wizard-emerald", "elven-vine", "oak-branch"].map(function(id) { return { tag: id, id: id } })
    }
    function test_seenThroughAsOne(row) {
        const ground = shown()
        const scene = createTemporaryObject(barScene, ground, { x: 120, y: 330, look: row.id })
        tryVerify(function() { return scene.buttonsDrawn && scene.barLauncherPlace }, 30000)
        const drawing = createTemporaryObject(comingOut, ground, { x: 60, y: 40, width: 380, height: 120, decoration: row.id,
                                                                   origin: Qt.point(30, 60), way: ({ x: 1, y: 0 }) })
        tryVerify(function() { return drawing.allDrawn }, 30000)
        const definition = scene.panelDefinition
        wait(50)
        const whole = grabImage(ground)
        scene.panelDefinition = Object.assign({}, definition, { opacity: 0.5 })
        drawing.opacity = 0.5
        wait(50)
        const half = grabImage(ground), back = [0x10, 0x18, 0x20]
        // Smoothed: a side panel's is turned, and may lie between two pixels
        // (which the software drawing here does not show).
        const pictures = findChild(scene, "panel-decoration-pictures")
        verify(pictures.layer.enabled && pictures.layer.smooth && drawing.layer.enabled && drawing.layer.smooth)
        const off = function(x, y) {
            return Math.max(Math.abs(half.red(x, y) - (whole.red(x, y) + back[0]) / 2), Math.abs(half.green(x, y) - (whole.green(x, y) + back[1]) / 2),
                            Math.abs(half.blue(x, y) - (whole.blue(x, y) + back[2]) / 2))
        }
        const at = drawing.origin.x + drawing.x, step = drawing.step
        for (const box of [[at + drawing.size, drawing.y + 20, 3 * step, 80], [scene.x - 100 + scene.barLauncherPlace.places[1] - 45, 330, 90, 76]]) {
            let most = 0, drawn = 0
            for (let x = Math.round(box[0]); x < box[0] + box[2]; ++x) for (let y = Math.round(box[1]); y < box[1] + box[3]; ++y) {
                most = Math.max(most, off(x, y))
                drawn += whole.green(x, y) > 60 ? 1 : 0
            }
            verify(drawn > 400, "something is drawn there: " + drawn)
            verify(most <= 3, "as one: " + most)
        }
    }

    // What joins them to the one on the panel is drawn by the bar's window no
    // farther than to the first of them, which may be seen through.
    function test_theFirstHidesNoBar_data() {
        const rows = []
        for (const id of ["wizard-emerald", "elven-vine", "potion-glass", "force-field", "silver-moon", "alien-talon"])
            for (const way of [[0, -1], [0, 1], [1, 0], [-1, 0]]) rows.push({ tag: id + " " + way, id: id, way: way })
        return rows
    }
    function test_theFirstHidesNoBar(row) {
        const drawing = createTemporaryObject(comingOut, testCase, { decoration: row.id, barEdge: 43.5, way: ({ x: row.way[0], y: row.way[1] }) })
        tryVerify(function() { return drawing.allDrawn }, 30000)
        verify(drawing.necksUnder)
        const rims = drawing.baker.buttonPictures[0].rims, back = row.way[0] > 0 ? rims.left : row.way[0] < 0 ? rims.right : row.way[1] > 0 ? rims.up : rims.down
        verify(back > 0)
        verify(drawing.necksFrom <= Math.max(drawing.edge, drawing.step - back - 1), [drawing.necksFrom, drawing.step, back])
        const short = drawing.barEdge - drawing.necksFrom
        verify(short >= 0 && (drawing.necksFrom === drawing.edge || Math.abs(short - Math.round(short)) < 1e-6), "whole pixels short: " + short)
    }

    function test_theGrownScrollIsWhole() {
        failOnWarning(/Binding loop detected/)
        failOnWarning(/(GrowingScroll|HiltButtons2D).*TypeError/)
        const ground = shown()
        const scene = createTemporaryObject(barScene, ground, { x: 120, y: 330 })
        tryVerify(function() { return scene.buttonsDrawn && scene.barLauncherPlace && scene.barLauncherPlace.look.scroll }, 30000)
        const look = scene.barLauncherPlace.look, place = scene.barLauncherPlace.places[1]
        verify(look.barEdge > look.size / 2)
        const middle = Qt.point(scene.x - 100 + place, scene.y + scene.barSide + scene.surfaceSpanThickness / 2 + scene.barLauncherPlace.across)
        wait(100)
        const closed = grabImage(ground)
        const drawing = createTemporaryObject(comingOut, ground, { width: ground.width, height: ground.height, origin: middle, decoration: look.decoration,
            choices: look.choices, halfWidth: look.halfWidth, buttonSize: look.size, barEdge: look.barEdge, levels: look.levels,
            phase: Qt.point(look.stand[1].x - Math.floor(look.stand[1].x), look.stand[1].y - Math.floor(look.stand[1].y)),
            scrollOver: Object.assign({ s: look.stand[1].s, toEnd: look.stand[1].toEnd }, look.scroll) })
        verify(drawing.scroll)
        tryVerify(function() { return drawing.allDrawn }, 30000)
        scene.buttonsOut = drawing
        scene.buttonOpened = 1
        drawing.out = 1e-6
        wait(50)
        const starting = grabImage(ground), x = Math.round(middle.x - drawing.way.y * -drawing.scroll.straight * drawing.halfWidth)
        const bright = function(image, px, y) { return image.red(px, y) + image.green(px, y) + image.blue(px, y) }
        // Its line, looked for a pixel either side.
        const line = function(image, y) { return Math.max(bright(image, x - 1, y), bright(image, x, y), bright(image, x + 1, y)) }
        let apart = 0
        for (let y = Math.round(middle.y - look.barEdge) + 6; y < middle.y; y += 3) for (let px = x - 8; px < x + 60; px += 3)
            apart = Math.max(apart, Math.abs(bright(closed, px, y) - bright(starting, px, y)))
        verify(apart < 60, "it starts as it is on the panel: " + apart)
        drawing.out = 1
        wait(50)
        const grown = grabImage(ground), joint = drawing.scroll.joint * drawing.halfWidth
        for (let y = Math.round(middle.y - joint) - 2; y > middle.y - joint - drawing.scroll.taller * drawing.halfWidth; --y)
            verify(line(grown, y) > 600, "no gap at " + y + ": " + line(grown, y))
        verify(line(closed, Math.round(middle.y - look.barEdge - 30)) < 200)
        // As bright on either side of where the bar's own window ends, and it
        // dims with the panel's light.
        const panel = named(scene, "panel-decoration"), seam = Math.round(middle.y - look.barEdge)
        verify(panel && look.levels)
        const either = function(image) {
            const over = [], under = []
            for (let k = 4; k < 14; ++k) {
                over.push(line(image, seam - k))
                under.push(line(image, seam + k))
            }
            const mean = function(list) { return list.reduce(function(sum, value) { return sum + value }, 0) / list.length }
            return { over: mean(over), under: mean(under) }
        }
        const lit = either(grown)
        verify(Math.abs(lit.over - lit.under) < 12, "lit: " + JSON.stringify(lit))
        fuzzyCompare(drawing.levelOf("lights"), 1, 0.001)
        panel.animated = true
        for (let time = 0; time < 6 && panel.drawnLevel("lights") > 0.75; time += 0.2)
            panel.clock = time
        const dim = panel.drawnLevel("lights")
        verify(dim < 0.8, "its light pulses: " + dim)
        fuzzyCompare(drawing.levelOf("lights"), dim, 0.05)
        wait(50)
        const dimmed = either(grabImage(ground))
        verify(Math.abs(dimmed.over - dimmed.under) < 12, "dimmed: " + JSON.stringify(dimmed))
        // Put away before they are, as the window is that they stand in.
        scene.buttonsOut = null
        wait(50)
    }
    // The bar's window ends at the bar's side, and what comes out of it goes on
    // from there: neither leaves a line of pixels out, nor do both draw one,
    // however thick the bar is and whatever reaches past it.
    function test_theWindowsMeetOnAPixel_data() {
        const rows = []
        for (const edge of ["bottom", "top", "left", "right"]) for (const deep of [76, 75, 71]) for (const past of [59, 50])
            rows.push({ tag: edge + " " + deep + "+" + past, edge: edge, deep: deep, past: past })
        return rows
    }
    function test_theWindowsMeetOnAPixel(row) {
        failOnWarning(/Binding loop detected/)
        const side = row.edge === "left" || row.edge === "right", way = ({ bottom: [0, -1], top: [0, 1], left: [1, 0], right: [-1, 0] })[row.edge]
        const bar = createTemporaryObject(aBar, shown(), { x: 30, y: 30, width: side ? row.deep : 390, height: side ? 390 : row.deep })
        const scene = createTemporaryObject(barScene, bar, { barVertical: side, surfaceSpanThickness: row.deep, edge: row.edge })
        scene[side ? "width" : "height"] = row.deep + row.past
        // As the widget places it (main.qml).
        scene.anchors.centerIn = bar
        scene.anchors.horizontalCenterOffset = Qt.binding(function() { return side ? scene.rowShift.x : 0 })
        scene.anchors.verticalCenterOffset = Qt.binding(function() { return side ? 0 : scene.rowShift.y })
        tryVerify(function() { return scene.buttonsDrawn && scene.barLauncherPlace && scene.barLauncherPlace.look.scroll }, 30000)
        const look = scene.barLauncherPlace.look, middle = row.deep / 2 + scene.barLauncherPlace.across
        // The bar's own side, where the other window starts.
        fuzzyCompare(middle + (way[0] + way[1]) * look.barEdge, way[0] + way[1] > 0 ? row.deep : 0, 1e-6)
        // The button is where the panel draws it, and its picture on whole pixels.
        const drawn = scene.mapToItem(bar, scene.surfaceBox.x + look.stand[1].x, scene.surfaceBox.y + look.stand[1].y)
        fuzzyCompare(side ? drawn.x : drawn.y, middle, 1e-6)
        const picture = scene.mapToItem(bar, scene.surfaceBox.x, scene.surfaceBox.y), at = side ? picture.x : picture.y
        fuzzyCompare(at, Math.round(at), 1e-6)
    }
    // Where the panel's light chases along it, the scroll's two halves stay as
    // bright as each other, the one on the panel and the one that has grown.
    function test_theGrownScrollGoesWithTheLight_data() {
        return looks.filter(function(id) {
            const own = DecorationCatalogue.decoration(id)
            return (own.contour.lines || []).some(function(line) { return line.kind === "spiral" }) && (own.animation || []).length
        }).map(function(id) { return { tag: id, id: id } })
    }
    function test_theGrownScrollGoesWithTheLight(row) {
        failOnWarning(/Binding loop detected/)
        const ground = shown(), scene = createTemporaryObject(barScene, ground, { x: 120, y: 330, look: row.id, moving: true })
        tryVerify(function() { return scene.buttonsDrawn && scene.barLauncherPlace && scene.barLauncherPlace.look.scroll }, 30000)
        const panel = named(scene, "panel-decoration"), look = scene.barLauncherPlace.look
        const flows = DecorationCatalogue.decoration(row.id).animation.some(function(a) { return a.kind === "flow" })
        tryVerify(function() { return !panel.baker.busy && panel.looping === flows }, 60000)
        const middle = Qt.point(scene.x - 100 + scene.barLauncherPlace.places[1], scene.y + scene.barSide + scene.surfaceSpanThickness / 2 + scene.barLauncherPlace.across)
        const drawing = createTemporaryObject(comingOut, ground, { width: ground.width, height: ground.height, origin: middle, decoration: look.decoration,
            choices: look.choices, halfWidth: look.halfWidth, buttonSize: look.size, barEdge: look.barEdge, levels: look.levels, piece: 1,
            scrollOver: Object.assign({ s: look.stand[1].s, toEnd: look.stand[1].toEnd }, look.scroll) })
        tryVerify(function() { return drawing.allDrawn }, 30000)
        scene.buttonsOut = drawing
        scene.buttonOpened = 1
        drawing.out = 1
        // All the light there is in a line across each half's far run.
        const across = function(image, from, to) {
            let sum = 0
            for (let x = Math.round(middle.x) - 4; x <= middle.x + 4; x += 2) for (let y = Math.round(from); y < to; ++y)
                sum += Math.max(0, image.red(x, y) - 16) + Math.max(0, image.green(x, y) - 24) + Math.max(0, image.blue(x, y) - 32)
            return sum
        }
        const far = drawing.scroll.past * drawing.halfWidth, ups = [], downs = []
        tryVerify(function() { return !panel.baker.busy && !panel.baker.refining && !drawing.baker.busy && !drawing.baker.refining }, 60000)
        panel.animated = true
        for (let k = 0; k < 6; ++k) {
            panel.clock = k / 6 * (flows ? panel.baker.loop : 3.2)
            wait(40)
            const image = grabImage(ground)
            ups.push(across(image, middle.y - far - 6, middle.y - drawing.reach - 2))
            downs.push(across(image, middle.y + look.size / 2 + 3, middle.y + 50))
        }
        // Each between its own darkest and brightest: there is more beside the
        // one than beside the other that is no light of theirs.
        const least = function(all) { return Math.min.apply(null, all) }, most = function(all) { return Math.max.apply(null, all) }
        const share = function(all, k) { return (all[k] - least(all)) / (most(all) - least(all)) }
        verify(most(downs) > 1.1 * least(downs), "its light moves: " + downs)
        fuzzyCompare(least(ups) / most(ups), least(downs) / most(downs), 0.1, "as far: " + ups + " / " + downs)
        for (let k = 0; k < ups.length; ++k)
            fuzzyCompare(share(ups, k), share(downs, k), 0.1, k + ": " + ups + " / " + downs)
        scene.buttonsOut = null
        wait(50)
    }
    // (A TestCase itself is not shown.)
    Component {
        id: shownWindow
        Window { width: 460; height: 440; visible: true; color: "#101820" }
    }
    function shown() {
        const window = createTemporaryObject(shownWindow, null)
        tryVerify(function() { return window.contentItem.visible && window.width === 460 }, 5000)
        return window.contentItem
    }

    // Under the pointer and pressed it does what is chosen, no larger than there
    // is room, and stands as it did after that; with nothing chosen, or Arch
    // Dock's movements switched off, it stands still.
    function test_oneMovesUnderThePointer_data() {
        const rows = []
        for (const kind of ["grow", "rise", "light", "swing", "wobble", "breathe", "turn"]) rows.push({ tag: "hover " + kind, hover: kind, click: "none" })
        for (const kind of ["press", "bounce", "turn", "flash"]) rows.push({ tag: "click " + kind, hover: "none", click: kind })
        return rows
    }
    function test_oneMovesUnderThePointer(row) {
        const pointing = row.hover !== "none", act = function(drawing, on) { drawing[pointing ? "pointed" : "pressed"] = on ? 1 : -1 }
        const drawing = out("wizard-emerald", { hover: row.hover, click: row.click, pace: 60 })
        const button = named(drawing, "button-picture-1"), other = named(drawing, "button-picture-0")
        verify(button && other)
        verify(still(button))
        let largest = 1
        button.grownChanged.connect(function() { largest = Math.max(largest, button.grown) })
        act(drawing, true)
        tryVerify(function() { return !still(button) }, 2000)
        verify(still(other), "only that one")
        wait(300)
        act(drawing, false)
        tryVerify(function() { return still(button) }, 3000, "as it was")
        verify(largest <= button.most)
        // Pressed and let go at once it is seen to move all the same.
        if (!pointing) {
            act(drawing, true)
            act(drawing, false)
            tryVerify(function() { return !still(button) }, 2000)
            tryVerify(function() { return still(button) }, 3000, "as it was")
        }
        // No room to grow.
        if (row.hover === "grow") {
            compare(Math.round(largest * 100), 116)
            drawing.width = button.own.box.width + 2
            drawing.origin.x = drawing.width / 2
            largest = 1
            act(drawing, true)
            wait(200)
            verify(largest > 1 && largest < 1.08, largest)
            act(drawing, false)
        }
        for (const motion of [null, { hover: "none", click: "none", pace: 60 }, { hover: row.hover, click: row.click, pace: 0 }]) {
            drawing.motion = motion
            tryVerify(function() { return still(button) }, 2000)
            act(drawing, true)
            wait(60)
            verify(still(button))
            act(drawing, false)
        }
    }

    // With nothing chosen for them one that hangs swings by its top, and any
    // other grows; so does one that comes out of another, which is held there.
    function test_oneMovesAsItsLookHasIt_data() {
        return [{ tag: "a tree's", id: "oak-branch", joined: false, swings: true }, { tag: "a vine's", id: "elven-vine", joined: false, swings: true },
                { tag: "out of a tree's", id: "oak-branch", joined: true, swings: false }, { tag: "a hat's", id: "wizard-emerald", joined: false, swings: false }]
    }
    function test_oneMovesAsItsLookHasIt(row) {
        const drawing = out(row.id, { hover: "", click: "press", pace: 60 }, { joined: row.joined }), button = named(drawing, "button-picture-1")
        let swung = 0, grown = 1
        button.swungChanged.connect(function() { swung = Math.max(swung, Math.abs(button.swung)) })
        button.grownChanged.connect(function() { grown = Math.max(grown, button.grown) })
        drawing.pointed = 1
        tryVerify(function() { return !still(button) }, 2000)
        wait(200)
        compare(swung > 6 && swung < 16, row.swings, "as far as " + swung)
        compare(grown > 1.1, !row.swings, "as large as " + grown)
        // Pressed it hangs still soon.
        drawing.pressed = 1
        wait(150)
        compare(button.swung, 0)
        drawing.pressed = -1
        drawing.pointed = -1
        tryVerify(function() { return still(button) }, 3000)
    }
    // Those on the panel too, and none but the one pointed at.
    function test_aTreesButtonSwingsOnThePanel() {
        const scene = createTemporaryObject(barScene, shown(), { x: 120, y: 330, look: "oak-branch", buttonMotion: { hover: "", click: "press", pace: 60 } })
        tryVerify(function() { return scene.buttonsDrawn && named(scene, "button-picture-1") }, 30000)
        const first = named(scene, "button-picture-0"), second = named(scene, "button-picture-1")
        verify(still(first) && still(second))
        scene.buttonPointed = 1
        tryVerify(function() { return Math.abs(second.swung) > 5 }, 2000)
        compare(first.swung, 0)
        tryCompare(second, "swung", 0, 5000)
        verify(second.grown > 1, "still seen to be pointed at")
        scene.buttonPointed = -1
        // With others come out of it, which are joined to it, it hangs still.
        const pictures = named(scene, "panel-decoration-buttons")
        pictures.opened = 1
        scene.buttonPointed = 1
        wait(60)
        compare(second.swung, 0)
        scene.buttonPointed = -1
        tryVerify(function() { return still(second) }, 2000)
    }

    // However they come out, none is seen before that and each ends in its place.
    function test_theyComeOutAsChosen_data() {
        return ["", "each", "pop", "roll", "fade", "none"].map(function(kind) { return { tag: kind || "as the look has it", kind: kind } })
    }
    function test_theyComeOutAsChosen(row) {
        for (const id of ["wizard-emerald", "knotted-wand"]) {
            const drawing = out(id, { hover: "none", click: "none", opening: row.kind, pace: 100 }), all = [0, 1, 2]
            // A wand makes them by its light where nothing else is chosen.
            compare(drawing.conjured, id === "knotted-wand" && ["", "none"].includes(row.kind))
            const rests = function(k) {
                const at = drawing.standing(k)
                return Math.abs(at.x) + Math.abs(at.y) + Math.abs(at.turn) < 1e-6 && Math.abs(at.scale - 1) < 1e-6 && at.opacity === 1
            }
            drawing.out = 1
            compare(all.filter(rests), all)
            // One takes a click where it is drawn, not before it is there.
            compare(all.filter(drawing.arrived), all)
            drawing.out = 0.05
            compare(all.filter(drawing.arrived), [])
            if (!drawing.opening) continue
            drawing.out = 0
            for (const k of all) {
                const at = drawing.standing(k)
                verify(at.scale < 1e-6 || at.opacity < 1e-6 || Math.abs(at.y) >= (k + 1) * drawing.step - 1e-6, row.kind + " " + k)
            }
            // One after another.
            drawing.out = 0.5
            const gone = all.map(function(k) { const at = drawing.standing(k); return at.scale * at.opacity - Math.abs(at.y) / ((k + 1) * drawing.step) })
            verify(gone[0] !== gone[1] && gone[1] !== gone[2])
            // Those already out stay while others follow.
            drawing.already = 2
            compare(all.filter(rests), [0, 1])
        }
    }
}
