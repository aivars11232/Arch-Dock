import QtQuick
import QtTest
import ArchDock.Rendering 1.0
import "../qml/ArchDock/Rendering/DecorationJob.js" as DecorationJob

// A bar's application launcher and power button as parts of whatever panel
// decoration it wears (PanelButtons.js).
TestCase {
    name: "PanelButtons"

    readonly property var both: [{ icon: "a", kind: "symbol", button: false }, { icon: "b", kind: "symbol", button: true }]
    readonly property var looks: DecorationCatalogue.decorations.filter(function(d) { return !d.hilt }).map(function(d) { return d.id })
    readonly property real thick: 76
    readonly property real margin: 5

    // A bar 400 long on an edge of the screen, as PanelDecoration2D has it:
    // what is asked of the decoration, then what is drawn.
    function asked(id, edge, choices) {
        const down = edge === "left" || edge === "right", points = []
        const outward = { bottom: { x: 0, y: -1 }, top: { x: 0, y: 1 }, left: { x: 1, y: 0 }, right: { x: -1, y: 0 } }[edge]
        const toEdge = DecorationReach.barFit(id, 24 * 1.7, thick).toEdge
        for (let k = 0; k <= 24; ++k) {
            const along = margin + k / 24 * (400 - 2 * margin)
            points.push(down ? { x: thick / 2 - outward.x * toEdge, y: along } : { x: along, y: thick / 2 - outward.y * toEdge })
        }
        const input = { decoration: id, path: { points: points, closed: false, within: true, outward: outward }, slots: [],
                        halfWidth: 24, ends: 0, fit: { out: thick / 2 - margin + toEdge, in: thick / 2 - margin - toEdge }, choices: choices }
        const text = JSON.stringify(input)
        return { text: text, half: JSON.parse(DecorationJob.prepare(text)).halfWidth, down: down, outward: outward }
    }
    function bar(id, edge, choices) {
        const from = asked(id, edge, choices), text = from.text, half = from.half, down = from.down, outward = from.outward
        return Object.assign(JSON.parse(DecorationJob.sceneText(text, -1, half)), { half: half, down: down, out: outward })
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
                verify(place.size > 0.45 * thick, name + ": large enough to be seen, " + place.size)
            }
            if (told.pieces.length > 1) {
                const a = told.pieces[0], b = told.pieces[1]
                verify(Math.hypot(a.x - b.x, a.y - b.y) >= 0.98 * a.size, name + ": beside each other")
            }
        }
        const along = made.down ? 1 : 0
        for (const e of made.elements.filter(function(e) { return (e.role === "part" || e.kind === "spiral") && pointsOf(e).length })) {
            const lengthwise = reach(e, along), across = reach(e, 1 - along)
            verify(lengthwise[0] > -1.5 && lengthwise[1] < 401.5, name + ": cut off at an end " + e.kind + JSON.stringify(lengthwise))
            verify(across[0] > -1.5 && across[1] < thick + 1.5, name + ": cut off at a side " + e.kind + JSON.stringify(across))
        }
        return made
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
        compare(at("raptor-hull", ({})), ["middle", "middle"])
        compare(at("raptor-hull", { hiltHold: "both" }), ["start", "end"])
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
        compare(leaves("oak-branch", []), 1)
        compare(leaves("oak-branch", both), 4)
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

    // A wand's light is where all of them are, at either end.
    function test_aWandHasThemInItsLight() {
        for (const id of ["knotted-wand", "magic-wand"]) for (const end of ["start", "end"]) {
            const made = bar(id, "bottom", { hiltPieces: both, hiltEnd: end }), places = made.buttons.pieces
            compare(JSON.stringify(places[0]), JSON.stringify(places[1]), id)
            compare(places[0].at, end === "end" ? "start" : "end", id)
            const star = made.elements.filter(function(e) { return e.kind === "star" && e.glow }).map(middle)
                .sort(function(a, b) { return end === "end" ? a.x - b.x : b.x - a.x })[0]
            verify(Math.abs(star.x - places[0].x) < 4, id + ": " + star.x + " " + places[0].x)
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

    // The power widget's others come out of its button in a line, as pieces of
    // the look, joined under their symbols where they hold to each other.
    function test_theOthersComeOutOfIt_data() { return looks.map(function(id) { return { tag: id, id: id } }) }
    function test_theOthersComeOutOfIt(row) {
        const look = DecorationCatalogue.decoration(row.id), radius = 0.9, half = 24
        for (const down of [true, false]) {
            const step = DecorationScene.buttonStep(look, radius, down) * half
            verify(step >= 2 * radius * half, "clear of each other")
            const reached = 3 * step + radius * half
            const out = JSON.parse(DecorationJob.sceneText(JSON.stringify({ decoration: row.id, slots: [], halfWidth: half, ends: 0,
                path: { points: [{ x: 0, y: 0 }, down ? { x: 0, y: -reached } : { x: reached, y: 0 }], closed: false },
                choices: { hiltButtons: both.concat(both[1]), hiltRadius: radius, down: down } }), -1, half))
            compare(out.elements.filter(function(e) { return e.role !== "part" }).length, 0, "nothing of the panel")
            const found = icons(out)
            compare(found.map(function(e) { return e.piece }), [0, 1, 2])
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
}
