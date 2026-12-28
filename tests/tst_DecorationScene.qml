import QtQuick
import QtTest
import ArchDock.Rendering 1.0
import "../qml/ArchDock/Rendering/DecorationJob.js" as DecorationJob

// The decoration scene builder (DecorationScene.js) in QML's own engine:
// every decoration builds on a bar, a ring and a star, a moving one's loop meets
// itself, each offers the colour settings it has, icons' places land where
// the icons are, and stones are cut.
TestCase {
    name: "DecorationScene"

    function bar() {
        const points = []
        for (let k = 0; k <= 80; ++k) points.push({ x: 40 + k * 10, y: 100 })
        return { points: points, closed: false, outward: { x: 0, y: -1 } }
    }

    function ring() {
        const points = []
        for (let k = 0; k < 72; ++k) {
            const a = k / 72 * 2 * Math.PI
            points.push({ x: 300 + 160 * Math.cos(a), y: 300 + 160 * Math.sin(a) })
        }
        return { points: points, closed: true }
    }

    // A panel with sharp corners: its path has a point at each and none between.
    function pointed(points) {
        const path = []
        for (let k = 0; k < points; ++k) {
            const a = 2 * Math.PI * k / points, far = points === 12 && k % 2 ? 95 : 165
            path.push({ x: 300 + far * Math.sin(a), y: 300 - far * Math.cos(a) })
        }
        return { points: path, closed: true }
    }

    function test_everyDecorationBuildsOnEachPath_data() {
        return [{ tag: "bar", path: bar() }, { tag: "ring", path: ring() }, { tag: "triangle", path: pointed(3) }, { tag: "star", path: pointed(12) }]
    }
    function test_everyDecorationBuildsOnEachPath(data) {
        verify(DecorationCatalogue.decorations.length >= 160)
        for (const decoration of DecorationCatalogue.decorations) {
            const scene = DecorationScene.scene(decoration, data.path, 26, [60, 240, 420, 600], { step: 4 })
            verify(scene.elements.length > 0, decoration.id)
            // (One dot without a size leaves the whole picture without one.)
            verify(scene.bounds.width > 0 && scene.bounds.height > 0, decoration.id)
        }
    }

    // One icon alone in a grid, or two of them in one column: the panel's line is
    // shorter there than the look is wide, and what waves still finds its way
    // round, in every picture of the loop.
    function test_wavesBuildOnTheSmallestGrids_data() {
        return [{ tag: "one icon", long: 33 }, { tag: "two icons", long: 107 }]
    }
    function test_wavesBuildOnTheSmallestGrids(data) {
        const path = { points: [{ x: 26, y: 26 }, { x: 59, y: 26 }, { x: 59, y: 26 + data.long }, { x: 26, y: 26 + data.long }], closed: true }
        let seen = 0
        for (const decoration of DecorationCatalogue.decorations) {
            if (!(decoration.contour.lines || []).some(function(line) { return line.kind === "wave" || line.kind === "plait" })) continue
            ++seen
            for (let phase = 0; phase < (decoration.animation ? 6 : 1); ++phase) {
                const scene = DecorationScene.scene(decoration, path, 28, [], { step: 4, phase: phase / 6 })
                verify(scene.elements.length > 0 && scene.bounds.width > 0 && scene.bounds.height > 0, decoration.id)
            }
        }
        verify(seen > 10)
    }

    // A look runs on past a panel's last icons: straight on, but at a spiral's
    // inner end, where that would run into its next turn, round with it.
    function test_aSpiralsInnerEndCurlsOn() {
        const spiral = [], half = 28, extra = 2.5 * half
        for (let k = 0; k <= 160; ++k) {
            const a = k * Math.PI / 32, far = 44 + 60 * a / (2 * Math.PI)
            spiral.push({ x: 300 + far * Math.cos(a), y: 300 + far * Math.sin(a) })
        }
        for (const turned of [false, true]) {
            const path = { points: turned ? spiral.slice().reverse() : spiral, closed: false }
            const longer = DecorationJob.extended(path, [0, 90], extra, half)
            compare(longer.slots[1], 90 + extra)
            const points = turned ? longer.path.points.slice().reverse() : longer.path.points
            const from = points.findIndex(function(p) { return Math.hypot(p.x - spiral[0].x, p.y - spiral[0].y) < 0.001 })
            verify(from > 1)
            let long = 0
            for (let k = 0; k < from; ++k) {
                long += Math.hypot(points[k + 1].x - points[k].x, points[k + 1].y - points[k].y)
                // From the turn beside it, not from where it sets off.
                for (const other of spiral.slice(24))
                    verify(Math.hypot(points[k].x - other.x, points[k].y - other.y) > 1.5 * half, "in the next turn at " + points[k].x.toFixed(0) + ", " + points[k].y.toFixed(0))
            }
            fuzzyCompare(long, extra, 0.5)
            // The outer end has room, and so has a level row.
            compare(points.length, from + spiral.length + 1)
        }
        compare(DecorationJob.extended({ points: [{ x: 0, y: 0 }, { x: 60, y: 0 }], closed: false }, [], extra, half).path.points.length, 4)
    }

    // The ends of a spiral of one or two turns face each other, but lie side by
    // side, on different turns: they are not joined, as those of an arc nearly
    // round are.
    function test_onlyAnArcsEndsAreJoined() {
        const round = function(turns, grows) {
            const points = []
            for (let k = 0; k <= 160; ++k) {
                const a = k * turns * 2 * Math.PI / 160, far = 100 + grows * a / (2 * Math.PI)
                points.push({ x: 300 + far * Math.cos(a), y: 300 + far * Math.sin(a) })
            }
            return { points: points, closed: false }
        }
        for (const back of [false, true]) {
            const made = function(path) { return { points: back ? path.points.slice().reverse() : path.points, closed: false } }
            compare(DecorationJob.extended(made(round(0.85, 0)), [], 76, 31).path.closed, true)
            compare(DecorationJob.extended(made(round(0.95, 60)), [], 76, 31).path.closed, false)
            compare(DecorationJob.extended(made(round(1.9, 40)), [], 76, 31).path.closed, false)
            // One that ends straight ahead of where it began, two turns farther out.
            compare(DecorationJob.extended(made(round(2.56, 20)), [], 110, 28).path.closed, false)
        }
    }

    // A row of two icons, turned: what lies along the panel lies along it, though
    // its line is short.
    function test_aShortLineKeepsItsDirection() {
        const turn = 29 * Math.PI / 180
        const path = { points: [{ x: 100, y: 100 }, { x: 100 + 3 * Math.cos(turn), y: 100 + 3 * Math.sin(turn) }], closed: false }
        const line = DecorationScene.scene(DecorationCatalogue.decoration("oak-branch"), path, 26, [], { step: 4 }).path.points
        fuzzyCompare(Math.atan2(line[1][1] - line[0][1], line[1][0] - line[0][0]), turn, 0.0005)
    }

    // What is round all round in a 3D scene is as thick at a sharp corner as
    // anywhere, and its middle lies on the panel's line.
    function test_roundBodiesKeepTheirWidthAtSharpCorners_data() {
        const rows = []
        for (const id of ["marble-column", "oak-branch", "plasma-blade-blue"])
            for (const points of [3, 12]) rows.push({ tag: id + ", " + points + " corners", id: id, path: pointed(points) })
        return rows
    }
    function test_roundBodiesKeepTheirWidthAtSharpCorners(data) {
        const wide = function(path) {
            const scene = DecorationScene.scene(DecorationCatalogue.decoration(data.id), path, 26, [], { step: 2, solids: true })
            const lines = scene.plasma ? scene.plasma.lines : scene.tubes.filter(function(tube) { return tube.body })
            compare(lines.length, 1)
            return lines[0].points
        }
        const usual = wide(ring()).map(function(p) { return p[2] })
        const least = Math.min.apply(null, usual), most = Math.max.apply(null, usual)
        const corners = data.path.points.concat([data.path.points[0]])
        for (const p of wide(data.path)) {
            verify(p[2] > least - 1 && p[2] < most + 1, p[2] + " is not between " + least + " and " + most)
            let away = Infinity
            for (let k = 1; k < corners.length; ++k) {
                const a = corners[k - 1], x = corners[k].x - a.x, y = corners[k].y - a.y
                const u = Math.max(0, Math.min(1, ((p[0] - a.x) * x + (p[1] - a.y) * y) / (x * x + y * y)))
                away = Math.min(away, Math.hypot(p[0] - a.x - x * u, p[1] - a.y - y * u))
            }
            verify(away < 3, away + " px from the panel's line")
        }
    }

    // In a 3D scene a round part becomes a tube along its centre line; one
    // drawn by its outline alone (a hull's arm, a column's shaft) has none
    // and stays an element, or it would be missing there.
    function test_everyRoundPartIsInTheSolidScene() {
        const outlined = []
        for (const decoration of DecorationCatalogue.decorations) {
            const flat = DecorationScene.scene(decoration, bar(), 26, [60, 240, 420, 600], { step: 4 })
            const solid = DecorationScene.scene(decoration, bar(), 26, [60, 240, 420, 600], { step: 4, solids: true })
            const drawn = solid.elements.map(function(e) { return JSON.stringify(e.rings || []) })
            const parts = flat.elements.filter(function(e) { return e.solid === "round" && e.role === "part" })
            for (const part of parts) {
                if ((part.spines || []).length) {
                    verify(solid.tubes.length > 0, decoration.id)
                    continue
                }
                verify(drawn.includes(JSON.stringify(part.rings)), decoration.id + " keeps its " + part.kind)
                if (!outlined.includes(decoration.id)) outlined.push(decoration.id)
            }
        }
        verify(outlined.includes("raptor-hull") && outlined.includes("marble-column"), outlined.join(", "))
    }

    // A stand wears a piece of the band, not what stands on it in one place:
    // a hilt there raised the icon over every stand.
    function test_aStandsPieceHasNoRoundParts() {
        const without = []
        for (const decoration of DecorationCatalogue.decorations) {
            const piece = DecorationScene.withoutRoundParts(decoration)
            const parts = decoration.contour.parts || []
            compare(piece !== null, parts.some(function(p) { return p.shade === "cylinder" }), decoration.id)
            if (!piece) continue
            without.push(decoration.id)
            const scene = DecorationScene.scene(piece, bar(), 26, [], { step: 4, solids: true })
            verify(!scene.elements.some(function(e) { return e.solid === "round" }), decoration.id)
            // A twin blade without its hilt is gas alone.
            verify(scene.elements.length > 0 || scene.plasma.lines.length > 0, decoration.id)
            compare(piece.id, decoration.id)
        }
        verify(without.includes("plasma-blade-red") && without.includes("raptor-hull"), without.join(", "))
        compare(DecorationScene.withoutRoundParts(null), null)
    }
    // It has a surface for the stand to wear: a trunk, on the panel a round
    // tube of its own, lies on the stand, bare of its caps and knot holes.
    function test_aStandsPieceHasASurface() {
        const laid = []
        for (const decoration of DecorationCatalogue.decorations) {
            const piece = DecorationScene.standPiece(decoration)
            const scene = DecorationScene.scene(piece || decoration, bar(), 26, [], { step: 4, solids: true })
            const body = scene.elements.find(function(e) { return e.role === "body" })
            verify(body || scene.plasma && scene.plasma.lines.length > 0 || decoration.contour.body && decoration.contour.body.fill === "none",
                   decoration.id)
            if (!(piece && piece.laid)) continue
            laid.push(decoration.id)
            verify(body.solid !== "round" && body.profile === "cylinder", decoration.id)
            compare(scene.tubeMarks, undefined, decoration.id)
            verify(!scene.elements.some(function(e) { return e.role === "part" }), decoration.id + ": no cap, no knot hole")
        }
        for (const id of ["oak-branch", "old-oak-trunk", "cedar-log", "driftwood", "birch-branch"]) verify(laid.includes(id), id)
        compare(DecorationScene.standPiece(null), null)
    }

    // A spiral, a grid and a floating panel cannot part their icons round a
    // hilt in the middle: it is left out there, and nothing else is.
    function test_aHiltIsLeftOutWhereIconsCannotPart() {
        const twin = DecorationCatalogue.decoration("twin-plasma-blade")
        for (const layout of ["spiral", "grid", "floating"]) {
            verify(!DecorationScene.partsRoundHilt(layout), layout)
            const worn = DecorationScene.wornOn(twin, layout)
            const elements = DecorationScene.scene(worn, bar(), 26, [], { step: 4 }).elements
            verify(elements.length > 0 && !elements.some(function(e) { return e.solid === "round" }), layout)
            for (const id of ["plasma-blade-red", "raptor-hull"])
                compare(DecorationScene.wornOn(DecorationCatalogue.decoration(id), layout), null, id + " on " + layout)
        }
        for (const layout of ["horizontal", "ring", "radial", "star", "arc"]) {
            verify(DecorationScene.partsRoundHilt(layout), layout)
            compare(DecorationScene.wornOn(twin, layout), null, layout)
        }
        compare(DecorationScene.wornOn(null, "grid"), null)
    }

    function test_motionLoopsMeetThemselves() {
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("starship-red-core")), 0)
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("carina-nebula")), 12)
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("alien-hud")), 24)
        // A line of light in waves goes no farther aside from one frame to the
        // next than it is wide; small waves need no more frames.
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("elven-vine")), 36)
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("ocean-tide")), 24)
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("volcanic-rift")), 12)
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("warp-nacelle")), 12)
        verify(DecorationScene.motionLoop(DecorationCatalogue.decoration("carina-nebula")) > 0)
        for (const id of ["carina-nebula", "quantum-wave", "oak-branch", "wizards-map", "alien-hud", "floating-candles"]) {
            const decoration = DecorationCatalogue.decoration(id)
            const at = function(phase) {
                return JSON.stringify(DecorationScene.scene(decoration, bar(), 26, [60, 240, 420, 600],
                                                            { step: 4, phase: phase }).elements)
            }
            compare(at(0), at(1), id + " meets itself")
            verify(at(0) !== at(0.25), id + " moves")
        }
    }

    // A line in waves on a panel that runs to a point ends in its tip at every
    // moment, and nowhere on the way there runs out past the panel.
    function test_aWaveEndsInTheTip_data() {
        return DecorationCatalogue.decorations.filter(function(d) {
            const ends = d.contour.ends || {}
            return ends.kind === "point" && (d.contour.lines || []).some(function(l) { return l.kind === "wave" })
        }).map(function(d) { return { tag: d.id, id: d.id } })
    }
    function test_aWaveEndsInTheTip(row) {
        const decoration = DecorationCatalogue.decoration(row.id), line = bar(), half = 26
        const y = line.points[0].y, from = line.points[0].x, to = line.points[line.points.length - 1].x
        for (let k = 0; k < 8; ++k) {
            const scene = DecorationScene.scene(decoration, line, half, [], { step: 2, phase: k / 8 })
            const waves = scene.elements.filter(function(e) { return e.kind === "wave" })
            verify(waves.length > 0)
            const body = scene.elements.find(function(e) { return e.role === "body" }), edge = body.rings[0]
            for (const wave of waves) {
                verify(wave.streams, "light over the panel")
                const first = wave.points[0], last = wave.points[wave.points.length - 1]
                verify(Math.hypot(first[0] - from, first[1] - y) < 0.6 && Math.hypot(last[0] - to, last[1] - y) < 0.6,
                       JSON.stringify([k, first, last]))
                for (const p of wave.points) {
                    const near = edge.filter(function(q) { return Math.abs(q[0] - p[0]) < 3 }).map(function(q) { return q[1] })
                    verify(near.length && p[1] > Math.min.apply(null, near) - 1 && p[1] < Math.max.apply(null, near) + 1,
                           "on the panel at " + JSON.stringify(p) + ", " + k)
                }
            }
        }
    }

    // An animation of lights shows only where it reaches a light; motion
    // shows on a flat panel, and a 3D one does not draw it.
    function test_anAnimationShowsWhereItHasSomethingToMove() {
        const shows = function(id, solid, material) {
            return DecorationScene.animationShows(DecorationCatalogue.decoration(id), { material: material || "" }, solid)
        }
        for (const solid of [false, true]) {
            for (const id of ["castle-battlement", "red-jasper-totem", "river-pebbles", "gold-leaf-byzantine", "copper-torc",
                              "marble-column"])
                verify(!shows(id, solid), id + " has no light")
            for (const id of ["starship-red-core", "carina-nebula", "candy-pop", "plasma-blade-blue"])
                verify(shows(id, solid), id + " has its lights")
        }
        // A body whose own light shines from the still picture on a flat
        // panel is a light of its own on a 3D one.
        verify(!shows("red-gold-cabochon", false))
        verify(shows("red-gold-cabochon", true))
        verify(shows("oak-branch", false))
        verify(!shows("oak-branch", true))
        // The blinking pieces of its body are gone in a nebula's picture.
        verify(!shows("candy-pop", false, "carina-nebula"))
    }

    // A frame's brackets run across the stands that wear a piece of it on a
    // ring, which has none of its own.
    function test_standsMayHaveALightTheRingHasNot() {
        for (const id of ["grey-gold-frame", "platinum-edge"]) {
            const decoration = DecorationCatalogue.decoration(id)
            const worn = DecorationScene.scene(decoration, ring(), 26, [60, 240, 420, 600], { step: 4 })
            verify(!DecorationScene.lightsReached(DecorationScene.lightAnimations(decoration),
                                                  DecorationScene.lightGroups(worn, false)), id)
            verify(DecorationScene.standsLit(decoration, {}, false), id)
            verify(DecorationScene.standsLit(decoration, {}, true), id)
        }
        verify(!DecorationScene.standsLit(DecorationCatalogue.decoration("castle-battlement"), {}, true))
        verify(!DecorationScene.standsLit(DecorationCatalogue.decoration("starship-battle"), {}, false))
    }

    function test_eachDecorationOffersTheColoursItHas() {
        const controls = function(id) { return DecorationScene.colourControls(DecorationCatalogue.decoration(id)) }
        // Which decorations are plasma, for the glow they take in 3D.
        compare(controls("plasma-blade-blue").plasma, true)
        compare(controls("twin-plasma-blade").plasma, true)
        for (const id of ["starship-red-core", "carina-nebula", "laser-gate"])
            compare(controls(id).plasma, undefined, id)
        const red = controls("starship-red-core")
        verify(red.light !== undefined && red.main !== undefined && red.palette !== undefined)
        const nebula = controls("carina-nebula")
        verify(nebula.picture !== undefined)
        verify(nebula.light === undefined && nebula.main === undefined)
        const banner = controls("crimson-gold-banner")
        verify(banner.main !== undefined && banner.metal !== undefined && banner.material !== undefined)
        // An openwork piece of jewellery has no body to colour or make of
        // anything else.
        const filigree = controls("yellow-gold-filigree")
        verify(filigree.main === undefined && filigree.material === undefined)
        // The laser gate's pane is see-through: a 3D panel has only its beams
        // and nothing its body's colour would show on. Every other look has
        // the same there.
        verify(controls("laser-gate").light !== undefined && controls("laser-gate").main !== undefined)
        const fewer = DecorationCatalogue.decorations.filter(function(one) {
            const flat = DecorationScene.colourControls(one), solid = DecorationScene.colourControls(one, true)
            return JSON.stringify(flat) !== JSON.stringify(solid)
        })
        compare(fewer.map(function(one) { return one.id }), ["laser-gate"])
        const beams = DecorationScene.colourControls(fewer[0], true)
        compare(beams.main, undefined)
        compare(beams.light.colour, "#ffffff", "as they are seen there until a colour is chosen")
    }

    // The laser gate's beams are wholly of a chosen colour in a 3D scene,
    // their stands' too; as designed, in a white and on a flat panel they are
    // as they were.
    function test_beamsTakeAChosenColourWhole() {
        const gate = DecorationCatalogue.decoration("laser-gate")
        const beams = function(decoration, choices, solid) {
            const scene = DecorationScene.scene(decoration, ring(), 26, [60, 240, 420, 600], { step: 4, choices: choices, solids: solid })
            return { kept: scene.lightsKeepColour === true, colours: scene.elements.filter(function(e) { return e.role === "line" })
                         .map(function(e) { return e.albedo.colour }) }
        }
        for (const decoration of [gate, DecorationScene.standPiece(gate)]) {
            const plain = beams(decoration, {}, true), blue = beams(decoration, { light: "#2060ff" }, true)
            verify(plain.colours.length > 0)
            verify(!plain.kept)
            verify(plain.colours.every(function(c) { return c === "#ffc0c0" }), plain.colours)
            verify(blue.kept)
            verify(blue.colours.every(function(c) { return c === "#2060ff" }), blue.colours)
            verify(beams(decoration, { lightFinish: "rainbow" }, true).kept)
            verify(!beams(decoration, { light: "#ffffff" }, true).kept)
            const flat = beams(decoration, { light: "#2060ff" }, false)
            verify(!flat.kept)
            verify(flat.colours.every(function(c) { return c === "#c0d2ff" }), flat.colours)
        }
        const others = DecorationCatalogue.decorations.filter(function(one) {
            return DecorationScene.scene(one, ring(), 26, [60, 240, 420, 600],
                                         { step: 4, choices: { light: "#2060ff" }, solids: true }).lightsKeepColour === true
        })
        compare(others.map(function(one) { return one.id }), ["laser-gate"])
    }

    function test_iconPlacesLandWhereTheIconsAre() {
        const places = DecorationScene.slotsOnPath(bar(), [{ x: 40, y: 90 }, { x: 440, y: 112 }, { x: 840, y: 100 }])
        compare(places.length, 3)
        fuzzyCompare(places[0], 0, 0.01)
        fuzzyCompare(places[1], 400, 0.01)
        fuzzyCompare(places[2], 800, 0.01)
    }

    // A decoration that rises 90 px one way and 34 the other needs a panel
    // thick enough for both, and its line then stands off the middle by what
    // the higher side needs.
    function test_anEdgePanelHoldsWhatRises() {
        compare(DecorationScene.edgeThickness(90, 34, 4, 68), 132)
        compare(DecorationScene.edgeThickness(34, 34, 4, 76), 0, "it fits as set")
        compare(DecorationScene.edgeThickness(38, 34, 4, 76), 0, "less than a tenth more is not asked")
        compare(DecorationScene.edgeRowShift(90, 34, 4, 68), 0, "in the middle until the panel has grown")
        const shift = DecorationScene.edgeRowShift(90, 34, 4, 132)
        compare(shift, 28)
        compare(132 / 2 + shift, 90 + 4)
        compare(132 / 2 - shift, 34 + 4)
        compare(DecorationScene.edgeRowShift(34, 90, 4, 132), -28)
        compare(DecorationScene.edgeRowShift(90, 34, 4, 260), 0, "room enough in the middle")
    }

    // A hilt lets its blade out along an edge panel's straight line: one
    // from a hilt at the row's start, two from one in its middle; none on a
    // ring, nor for a decoration with no hilt.
    function test_aHiltsBladesRunAlongTheEdge() {
        const one = DecorationScene.blades(DecorationCatalogue.decoration("plasma-blade-blue"), bar(), 26)
        compare(one.length, 1)
        compare(one[0].x, 40)
        compare(one[0].dx, 1)
        compare(one[0].dy, 0)
        compare(one[0].length, 800 + 0.6 * 26)
        const two = DecorationScene.blades(DecorationCatalogue.decoration("twin-plasma-blade"), bar(), 26)
        compare(two.length, 2)
        compare(two[0].x - 440, 440 - two[1].x)
        verify(two[0].x > 440 && two[0].dx === 1 && two[1].dx === -1)
        compare(two[0].length, two[1].length)
        compare(DecorationScene.blades(DecorationCatalogue.decoration("plasma-blade-blue"), ring(), 26).length, 0)
        compare(DecorationScene.blades(DecorationCatalogue.decoration("raptor-hull"), bar(), 26).length, 0)
        // Down a side edge it runs down.
        const points = []
        for (let k = 0; k <= 40; ++k) points.push({ x: 100, y: 40 + k * 10 })
        const side = DecorationScene.blades(DecorationCatalogue.decoration("plasma-blade-blue"),
                                            { points: points, closed: false, outward: { x: 1, y: 0 } }, 26)
        compare(side[0].dx, 0)
        compare(side[0].dy, 1)
        compare(side[0].y, 40)
    }

    // What keeps its place on the bar shows as the light passes it.
    function test_theLightReachesWhatStandsThere() {
        const one = DecorationScene.blades(DecorationCatalogue.decoration("plasma-blade-blue"), bar(), 26)
        // What stands on the hilt itself stays, whatever the light does.
        const reach = (blades, share, x, size) => DecorationScene.bladeRide(blades, share, x, 100, size, true)
        compare(reach(one, 0, 440, 60).share, 0)
        compare(reach(one, 0.9, 440, 60).share, 1)
        compare(reach(one, 0, 20, 30), { x: 0, y: 0, share: 1 }, "on the hilt")
        compare(reach(one, 1, 440, 60), { x: 0, y: 0, share: 1 })
        // Something long next to the hilt is as large as it is with the last of it.
        fuzzyCompare(reach(one, 0.9999, one[0].x + 60, 100).share, 1, 0.01)
        // A widget keeps its size: it is in the hilt or cut off at its mouth.
        const whole = (share, x, size) => DecorationScene.bladeRide(one, share, x, 100, size, true, true)
        for (const share of [0, 0.2, 0.5, 0.8, 0.999]) {
            const own = whole(share, 440, 130), at = 440 + own.x
            compare(own.cut, { at: one[0].x, way: 1 })
            compare(own.share, at > one[0].x - 65 ? 1 : 0)
            verify(at + 65 <= one[0].x + share * one[0].length + 0.01 || own.share === 0, "past the light's tip at " + share)
        }
        compare(whole(0, 440, 130).share, 0)
        compare(whole(1, 440, 130), { x: 0, y: 0, share: 1 })
        // What stands partly on the hilt is not cut off before it moves.
        verify(whole(0.99999, one[0].x + 20, 100).cut.at <= one[0].x - 29.9)
        const twin = DecorationScene.blades(DecorationCatalogue.decoration("twin-plasma-blade"), bar(), 26)
        compare(reach(twin, 0, 440, 60).share, 1, "on the middle hilt")
        for (const x of [100, 780]) {
            compare(reach(twin, 0.1, x, 60).share, 0)
            compare(reach(twin, 0.99, x, 60).share, 1)
        }
    }

    // A middle hilt stands where the path says its middle is: its two blades
    // then differ in length, and still end at the row's ends.
    function test_aHiltsPlaceMayBeGiven() {
        const twin = DecorationCatalogue.decoration("twin-plasma-blade")
        const two = DecorationScene.blades(twin, Object.assign(bar(), { middleAt: 200 }), 26)
        compare(two[0].x - 240, 240 - two[1].x)
        compare(two[0].x + two[0].length, 840 + 0.6 * 26)
        compare(two[1].x - two[1].length, 40 - 0.6 * 26)
        compare(JSON.stringify(DecorationScene.blades(twin, Object.assign(bar(), { middleAt: -1 }), 26)),
                JSON.stringify(DecorationScene.blades(twin, bar(), 26)))
    }

    // Drawn as a radial panel wears it, its icons where the layout puts them.
    function onRadial(id, radius, hiltRoom) {
        const count = 8, size = 52
        const box = LayoutEngine.metrics("radial", count, size, 8, 1, radius, 1, 12, false, 0, 6, undefined, hiltRoom)
        const icons = []
        for (let k = 0; k < count; ++k) {
            const entry = LayoutEngine.entryGeometry("radial", k, count, box, 0, 6, "upright", "canonical", "")
            icons.push({ x: entry.x + size / 2, y: entry.y + size / 2 })
        }
        const path = { points: LayoutEngine.surface("radial", box, 0, 6).points, closed: false }
        const input = { decoration: id, path: path, slots: DecorationScene.slotsOnPath(path, icons), ends: 2.5, relief: true }
        return { box: box, icons: icons, scene: together(JSON.parse(DecorationJob.sceneText(JSON.stringify(input), -1, size / 1.7))) }
    }

    // A radial panel's arc is nearly round: a small one's band is joined into
    // a ring, a large one's keeps its ends. A hilt and a launcher's seat stand
    // in the arc's middle on both, where the icons leave the hilt its room.
    function test_aRadialPanelsMiddleStaysTheMiddle() {
        const mouth = DecorationCatalogue.decoration("twin-plasma-blade").hilt.mouth * 52 / 1.7
        for (const radius of [100, 150, 190]) {
            const blade = onRadial("twin-plasma-blade", radius, 2 * mouth + 60)
            compare(blade.scene.path.closed, radius < 190, "radius " + radius)
            const hilt = blade.scene.elements.filter(function(e) { return e.solid === "round" })[0]
            const xs = hilt.rings[0].map(function(p) { return p[0] }), ys = hilt.rings[0].map(function(p) { return p[1] })
            const x = (Math.min(...xs) + Math.max(...xs)) / 2, y = (Math.min(...ys) + Math.max(...ys)) / 2
            for (let k = 0; k < blade.icons.length; ++k) {
                const icon = blade.icons[k], point = blade.scene.iconPoints[k]
                verify(Math.hypot(icon.x - x, icon.y - y) > mouth, "radius " + radius + ": icon " + k + " is clear of the hilt")
                verify(Math.hypot(icon.x - point[0], icon.y - point[1]) < 1, "radius " + radius + ": icon " + k + " is on the band")
            }
            const seat = onRadial("raptor-hull", radius, 0)
            fuzzyCompare(seat.scene.launcher.y, seat.box.height / 2, 0.5)
            verify(seat.scene.launcher.x > seat.box.width / 2 + radius, "radius " + radius + ": " + seat.scene.launcher.x)
        }
    }

    // The free place nearest the middle, clear of what stands there and kept
    // while it is about as good.
    function test_theFreePlaceNearestTheMiddle() {
        const room = { from: 0, to: 1000, half: 60 }
        compare(DecorationScene.freePlace([], room, -1), 500)
        compare(DecorationScene.freePlace([[0, 300], [500, 560]], room, -1), 440)
        compare(DecorationScene.freePlace([[0, 443]], room, -1), 503)
        compare(DecorationScene.freePlace([[0, 443]], room, 515), 515, "it keeps its place")
        compare(DecorationScene.freePlace([[0, 443]], room, 800), 503, "a place far off is given up")
        compare(DecorationScene.freePlace([[0, 1000]], room, 500), -1, "no room")
        compare(DecorationScene.freePlace([], { from: 0, to: 100, half: 60 }, -1), -1, "too short")
        // Or nearest the place wanted.
        const wanted = { from: 0, to: 1000, half: 60, wanted: 700 }
        compare(DecorationScene.freePlace([], wanted, -1), 700)
        compare(DecorationScene.freePlace([[600, 730]], wanted, -1), 790)
        compare(DecorationScene.freePlace([], { from: 0, to: 1000, half: 60, wanted: 990 }, -1), 940, "inside the room")
    }

    // Panel Studio names a panel's two ends by where its line starts and ends,
    // which is where the layout engine draws them.
    function test_theEndsOfALine() {
        for (const layout of ["horizontal", "vertical", "adaptive", "diagonal", "arc", "semicircle", "fan", "radial", "ribbon",
                              "horizontal-curve", "vertical-curve"])
            for (const vertical of [false, true])
                for (const angle of [0, 20, 90, 160, 180, 200, 270, 340, -30]) {
                    const drawn = LayoutEngine.surface(layout,
                        LayoutEngine.metrics(layout, 6, 48, 8, 1, 200, 1, 12, vertical, angle, 6), angle, 6).points
                    const x = drawn[drawn.length - 1].x - drawn[0].x, y = drawn[drawn.length - 1].y - drawn[0].y
                    const ends = DecorationScene.lineEnds(layout, vertical, angle), tag = layout + " " + vertical + " " + angle
                    compare(ends.down, Math.abs(y) > Math.abs(x) + 1, tag)
                    compare(ends.back, (ends.down ? y : x) < 0, tag)
                }
    }

    // A blade of light with its hilt at the panel's other end is the same one
    // the other way round.
    function test_aHiltAtThePanelsOtherEnd() {
        const blade = DecorationCatalogue.decoration("plasma-blade-blue"), before = JSON.stringify(blade)
        const turned = DecorationScene.turned(blade, { hiltEnd: "end" })
        compare(DecorationScene.turned(blade, { hiltEnd: "start" }), blade)
        compare(DecorationScene.turned(blade, null), blade)
        compare(JSON.stringify(blade), before, "the catalogue's own is not touched")
        compare(turned.hilt.at, "end")
        compare(turned.room, [blade.room[1], blade.room[0]])
        compare(turned.contour.parts.length, blade.contour.parts.length)
        for (const id of ["twin-plasma-blade", "raptor-hull"]) {
            const other = DecorationCatalogue.decoration(id)
            compare(DecorationScene.turned(other, { hiltEnd: "end" }), other, id)
        }
        const there = DecorationScene.blades(blade, bar(), 26)[0], back = DecorationScene.blades(turned, bar(), 26)[0]
        compare(back.x, 840)
        compare(back.dx, -1)
        fuzzyCompare(back.length, there.length, 1e-6)
        // Drawn, it is the mirror image of the other: the panel's middle, 440,
        // is as far from its one end as from the other's.
        const drawn = function(choices) {
            const input = { decoration: "plasma-blade-blue", path: bar(), halfWidth: 26, icons: [], choices: choices,
                            options: { step: 4 } }
            return DecorationScene.scene(DecorationJob.decorationOf(input), bar(), 26, [], { step: 4 }).bounds
        }
        const one = drawn({}), two = drawn({ hiltEnd: "end" })
        verify(one.x < 40 - 4 * 26, "its hilt lies before the start: " + one.x)
        fuzzyCompare(two.x + two.width, 880 - one.x, 3)
        fuzzyCompare(two.x, 880 - one.x - one.width, 3)
    }

    // Where a hilt lies, to be taken hold of.
    function test_whereAHiltLies() {
        const single = DecorationCatalogue.decoration("plasma-blade-blue"), twin = DecorationCatalogue.decoration("twin-plasma-blade")
        const lies = function(decoration, path) { return DecorationScene.hiltOnPath(decoration, path, 26) }
        const start = lies(single, bar())
        compare(start.to.x, 40)
        fuzzyCompare(start.from.x, 40 - single.room[0] * 26, 1e-6)
        compare(start.across, 26)
        compare(start.last.x, 840)
        const end = lies(DecorationScene.turned(single, { hiltEnd: "end" }), bar())
        compare(Math.min(end.from.x, end.to.x), 840)
        fuzzyCompare(Math.max(end.from.x, end.to.x), 840 + single.room[0] * 26, 1e-6)
        const middle = lies(twin, bar())
        fuzzyCompare(middle.from.x, 440 - 2.1 * 26, 1e-6)
        fuzzyCompare(middle.to.x, 440 + 2.1 * 26, 1e-6)
        const slid = lies(twin, Object.assign(bar(), { middleAt: 205 }))
        fuzzyCompare(slid.from.x, 245 - 2.1 * 26, 1e-6)
        fuzzyCompare(slid.to.x, 245 + 2.1 * 26, 1e-6)
        // Drawn on past the end icons, a hilt at an end lies that much further
        // out: its mouth where its light comes out as it is drawn.
        for (const side of ["start", "end"]) {
            const drawn = JSON.parse(DecorationJob.sceneText(JSON.stringify({ decoration: "plasma-blade-blue",
                path: bar(), halfWidth: 26, slots: [], ends: 2.5, choices: { hiltEnd: side } }), -1, 26))
            const hilt = DecorationScene.hiltOnPath(DecorationScene.turned(single, { hiltEnd: side }), bar(), 26, 2.5)
            const blade = drawn.blades[0]
            fuzzyCompare(hilt.to.x, side === "start" ? 40 - 2.5 * 26 : 840 + 2.5 * 26, 1e-6)
            fuzzyCompare(hilt.to.x, blade.x, 1e-6, side)
            fuzzyCompare(hilt.from.x, blade.x - blade.dx * single.room[0] * 26, 1e-6)
            compare(hilt.first.x, 40, "the row's own ends stay")
            compare(hilt.last.x, 840)
        }
        fuzzyCompare(DecorationScene.hiltOnPath(twin, bar(), 26, 2.5).from.x, middle.from.x, 1e-6)
        // An arc nearly round goes round as one, its ends left out.
        const points = []
        for (let k = 0; k <= 60; ++k)
            points.push({ x: 200 + 120 * Math.cos(k / 60 * 5.6), y: 200 + 120 * Math.sin(k / 60 * 5.6) })
        const round = { points: points, closed: false }
        verify(DecorationScene.hiltOnPath(single, round, 26) !== null)
        compare(DecorationScene.hiltOnPath(single, round, 26, 2.5), null)
        verify(DecorationScene.hiltOnPath(twin, round, 26, 2.5) !== null)
        compare(lies(twin, ring()), null)
        compare(lies(DecorationCatalogue.decoration("raptor-hull"), bar()), null)
        // Half way between the icons it is slid between.
        const centres = [100, 160, 360, 420].map(function(x) { return { x: x, y: 100 } })
        compare(DecorationScene.hiltAmongIcons(bar(), centres, 2), 220)
        compare(DecorationScene.hiltAmongIcons(bar(), centres, -1), -1)
        compare(DecorationScene.hiltAmongIcons(bar(), centres, 4), -1)
    }

    // A hilt slid by hand along a bar full of icons: it goes with the pointer
    // over free room and into the gaps between the icons, and wherever it is
    // held still it stays.
    function test_aHiltSlidAlongABar() {
        const size = 40, slot = 48, half = 90, room = 2 * 86 + 44, length = 1200
        // The groups as they stand with the hilt where `now` says: one that is
        // parted is longer, and those after it stand further on.
        const groups = function(now) {
            const out = []
            let from = 300
            for (const run of [{ id: "a", count: 6 }, { id: "b", count: 1 }, { id: "c", count: 4 }]) {
                const span = size + (run.count - 1) * slot + (now && now.group === run.id
                    ? (run.count > 1 ? room - slot : room) : 0)
                out.push({ id: run.id, from: from, to: from + span, count: run.count, slot: slot })
                from += span + 20
            }
            return out
        }
        let widgets = [], parts = true
        const settle = function(at, now) {
            const seen = []
            for (let pass = 0; pass < 8; ++pass) {
                const next = DecorationScene.hiltPlaceOnBar(at, groups(now), widgets, size, room, half, length,
                                                            parts, now)
                if (now && JSON.stringify(next) === JSON.stringify(now)) return next
                seen.push(JSON.stringify(next))
                now = next
            }
            fail("no rest at " + at + ": " + seen.slice(-3).join(" "))
            return now
        }
        const free = settle(150, null)
        compare(free.group, "")
        compare(free.at, 150)
        const among = settle(440, free)
        compare(among.group, "a")
        verify(among.before >= 1 && among.before <= 5)
        verify(Math.abs(among.at - 440) <= room / 2, among.at)
        // It stops beside a widget, or among the icons where there is no free
        // room nearer, and stands under it only with no room to part them.
        widgets = [[1040, 1200]]
        compare(settle(1100, free).at, 1040 - half)
        compare(settle(960, free).at, 1040 - half)
        widgets = [[830, 1200]]
        compare(settle(1000, free).group, "c")
        parts = false
        compare(settle(440, free).at, 300 - half, "beside the icons, not among them")
        widgets = [[0, 290], [830, 1200]]
        fuzzyCompare(settle(1000, free).at, 1000, 0.01)
        parts = true
        // All along the bar, there and back, held at every place.
        for (const some of [[], [[1000, 1200]], [[1040, 1200]], [[830, 1200]], [[0, 90], [1100, 1200]]]) {
            widgets = some
            let now = null
            for (const way of [1, -1]) {
                for (let step = 0; step <= 100; ++step) {
                    const at = half + (length - 2 * half) * (way > 0 ? step : 100 - step) / 100
                    now = settle(at, now)
                    verify(now.at >= half - 1 && now.at <= length - half + 1, at + ": " + now.at)
                    // It is clear of every icon.
                    for (const group of groups(now)) {
                        if (group.id === now.group) {
                            verify(now.at - 86 >= group.from + size - 1 && now.at <= group.to, at + ": in its gap")
                            continue
                        }
                        verify(now.at + 86 <= group.from + 1 || now.at - 86 >= group.to - 1,
                               at + ": over " + group.id + " " + JSON.stringify(now))
                    }
                }
            }
        }
        // A bar of a set length nearly full of icons, with no room for them to
        // part and none beside them: held at one place it stays in one gap.
        const rest = function(share, barOf, partsThere) {
            let now = null
            const seen = []
            for (let pass = 0; pass < 12; ++pass) {
                const there = barOf(now)
                const next = DecorationScene.hiltPlaceOnBar(share * there.length, there.groups, there.widgets, there.size,
                                                            there.room, there.half, there.length, partsThere, now)
                if (now && JSON.stringify(next) === JSON.stringify(now)) return next
                seen.push(JSON.stringify(next))
                now = next
            }
            fail("no rest at " + share + ": " + seen.slice(-3).join(" "))
            return now
        }
        for (const share of [0.2, 0.4, 0.6, 0.9]) {
            const kept = rest(share, function(now) {
                const span = 52 + 15 * 60 + (now && now.group ? 196 - 60 : 0)
                return { length: 1080, size: 52, half: 72, room: 196, widgets: [],
                         groups: [{ id: "a", from: 0, to: span, count: 16, slot: 60 }] }
            }, false)
            compare(kept.group, "a", share)
        }
        // A bar that fits what it holds grows by the whole gap at a single
        // icon, and the place wanted, a share of it, moves on as far.
        for (const share of [0.7, 0.8, 0.9, 0.97]) {
            const kept = rest(share, function(now) {
                const more = now && now.group ? room : 0
                return { length: 760 + more, size: size, half: half, room: room, widgets: [[0, 490], [560 + more, 760 + more]],
                         groups: [{ id: "a", from: 500, to: 540 + more, count: 1, slot: slot }] }
            }, true)
            compare(kept.group, "a", share)
        }
        // Where the icons fill the bar it stays in the nearest gap.
        const full = [{ id: "a", from: 0, to: size + 19 * slot, count: 20, slot: slot }]
        const last = DecorationScene.hiltPlaceOnBar(length - half, full, [], size, room, half, size + 19 * slot + 20,
                                                    true, null)
        compare(last.group, "a")
        compare(last.before, 19)
    }

    // An icon rides the blade: inside the hilt it is not seen, on the way out
    // it keeps its distance to the tip, and with the blade out it stands
    // where it always does.
    function test_iconsRideTheBladeOut() {
        const blades = DecorationScene.blades(DecorationCatalogue.decoration("plasma-blade-blue"), bar(), 26)
        const inside = DecorationScene.bladeRide(blades, 0, 440, 100, 52)
        compare(inside.share, 0)
        compare(440 + inside.x, 40)
        const half = DecorationScene.bladeRide(blades, 0.75, 440, 100, 52)
        fuzzyCompare(half.x, -blades[0].length * 0.25, 1e-6)
        compare(half.share, 1)
        const leaving = DecorationScene.bladeRide(blades, 0.55, 440, 100, 52)
        verify(leaving.share > 0 && leaving.share < 1, leaving.share)
        const out = DecorationScene.bladeRide(blades, 1, 440, 100, 52)
        compare(out.x, 0)
        compare(out.y, 0)
        compare(out.share, 1)
        // One over a hilt in the middle stays and comes with the light.
        const twin = DecorationScene.blades(DecorationCatalogue.decoration("twin-plasma-blade"), bar(), 26)
        const over = DecorationScene.bladeRide(twin, 0.1, 440, 100, 52)
        compare(over.x, 0)
        verify(over.share > 0 && over.share < 1, over.share)
        verify(DecorationScene.bladeRide(twin, 0.5, 140, 100, 52).x > 0)
    }

    function test_stonesAreCut() {
        const scene = DecorationScene.scene(DecorationCatalogue.decoration("polished-gold-tennis"), bar(), 26,
                                            [60, 240, 420, 600], { step: 4 })
        const facets = scene.elements.filter(function(e) { return e.kind === "gem" })
        verify(facets.length > 100, String(facets.length))
        verify(facets.some(function(e) { return e.group === "stars" || e.group === "starsB" }), "a glint that twinkles")
        // A diamond's facets are greys, not a colour.
        const girdle = facets[0].albedo.colour
        const channel = function(k) { return parseInt(girdle.slice(1 + 2 * k, 3 + 2 * k), 16) }
        verify(Math.max(channel(0), channel(1), channel(2)) - Math.min(channel(0), channel(1), channel(2)) < 32, girdle)
    }

    // On a 3D solid's walls the band's picture runs on down, and turns back
    // halfway where ornaments stand in the band's middle.
    function test_wallsTurnBackUnderOrnaments_data() {
        return [{ tag: "red-gold-cabochon", back: true }, { tag: "alien-hud", back: true },
                { tag: "collective-hull", back: false }, { tag: "polished-gold-tennis", back: false }]
    }
    function test_wallsTurnBackUnderOrnaments(data) {
        const solid = DecorationScene.scene(DecorationCatalogue.decoration(data.tag), bar(), 26, [60, 240, 420, 600],
                                            { step: 4, solids: true })
        compare(solid.wallsTurnBack, data.back)
    }

    // A blade of plasma is a column of gas of its own in a 3D scene, going
    // round a closed panel without an end, and lit strips on a flat one.
    function test_plasmaIsAColumnInTheSolidScene() {
        const blade = DecorationCatalogue.decoration("plasma-blade-blue")
        const flat = DecorationScene.scene(blade, ring(), 26, [], { step: 4 })
        verify(!flat.plasma && flat.elements.some(function(e) { return e.glow === "#2e8dff" }))
        const round = DecorationScene.scene(blade, ring(), 26, [], { step: 4, solids: true })
        compare(round.elements.length, 0)
        compare(round.plasma.colour, "#2e8dff")
        compare(round.plasma.core, "#f2fbff")
        compare(round.plasma.lines.length, 1)
        verify(round.plasma.lines[0].closed)
        fuzzyCompare(round.plasma.lines[0].points[0][2], 26 * 0.4, 0.2)
        const straight = DecorationScene.scene(blade, bar(), 26, [], { step: 4, solids: true })
        verify(!straight.plasma.lines[0].closed)
        verify(straight.elements.length > 0 && !straight.elements.some(function(e) { return e.plasma }), "its hilt stays")
        const red = DecorationScene.scene(blade, ring(), 26, [], { step: 4, solids: true, choices: { light: "#ff2010" } })
        verify(red.plasma.colour !== round.plasma.colour, "the light colour chosen is the gas's")
    }

    // A blade worn round has a hilt turned on a lathe, each part as high as
    // it is thick, in a 3D scene only; worn flat it is as it always was.
    function test_aRoundBladesHiltIsTurnedOnALathe() {
        for (const id of ["plasma-blade-blue", "twin-plasma-blade"]) {
            const blade = DecorationCatalogue.decoration(id)
            const parts = function(choices, solids) {
                return DecorationScene.scene(blade, bar(), 26, [], { step: 4, solids: solids, choices: choices })
                    .elements.filter(function(e) { return e.role === "part" })
            }
            const round = parts({ shape: "round" }, true).filter(function(e) { return e.profile === "lathe" })
            verify(round.length > 2, id + ": " + round.length)
            for (const part of round) {
                compare(part.axis.length, 2)
                const ys = part.rings[0].map(function(p) { return p[1] }), xs = part.rings[0].map(function(p) { return p[0] })
                fuzzyCompare(part.height * 26, (Math.max(...ys) - Math.min(...ys)) / 2, 0.3)
                fuzzyCompare(part.axis[0][1], (Math.max(...ys) + Math.min(...ys)) / 2, 0.3)
                fuzzyCompare(Math.abs(part.axis[1][0] - part.axis[0][0]), Math.max(...xs) - Math.min(...xs), 0.3)
                compare(part.lift, 0)
            }
            compare(parts({ shape: "round" }, false).filter(function(e) { return e.profile === "lathe" }).length, 0)
            compare(JSON.stringify(parts({ shape: "flat" }, true)), JSON.stringify(parts({}, true)))
            verify(!parts({}, true).some(function(e) { return e.profile === "lathe" || e.axis || e.lift === 0 }))
        }
    }

    // How far an element of a scene reaches along (0) or across (1) the band.
    function reachOf(element, axis) {
        const along = element.rings[0].map(function(p) { return p[axis] })
        return [Math.min(...along), Math.max(...along)]
    }
    function middleOf(element, axis) {
        const reach = reachOf(element, axis)
        return (reach[0] + reach[1]) / 2
    }
    function iconsOf(elements) { return elements.filter(function(e) { return e.icon }) }
    // The parts of a decoration with these pieces on its hilt, along a bar.
    function hiltParts(blade, kinds, choices) {
        const own = Object.assign({ hiltPieces: kinds.map(function(kind) { return { icon: "a", kind: kind } }) }, choices || {})
        return DecorationScene.scene(DecorationScene.hiltAsAsked(blade, own), bar(), 26, [], { step: 4, choices: own })
            .elements.filter(function(e) { return e.role === "part" })
    }
    readonly property var blades: [{ id: "plasma-blade-blue", end: "start" }, { id: "plasma-blade-blue", end: "end" },
                                   { id: "twin-plasma-blade" }]

    // A bar's application launcher, and the button of its power widget, are
    // pieces of the blade's hilt, its end piece or its middle: the icon in its
    // own colours or cut round, a symbol made of the hilt's metal, or an icon on
    // a plate. Without one the hilt has its own end piece, and they ask for no
    // more room across.
    function test_whatStandsOnAHiltIsAPartOfIt() {
        for (const row of blades) {
            const name = row.id + " " + row.end, blade = DecorationCatalogue.decoration(row.id)
            const size = blade.hilt.launcher.size * 26, turn = { hiltEnd: row.end }
            const plain = hiltParts(blade, [], turn), whole = hiltParts(blade, ["whole"], turn)
            compare(iconsOf(plain).length, 0, name)
            verify(!plain.some(function(e) { return e.opens }), name)
            compare(iconsOf(whole).length, 1, name)
            compare(iconsOf(whole)[0].icon, "picture", name)
            // It stands where the bar has its place for it, as large.
            const own = iconsOf(whole)[0]
            for (const axis of [0, 1])
                fuzzyCompare(reachOf(own, axis)[1] - reachOf(own, axis)[0], size, 0.1, name)
            const reach = whole.filter(function(e) { return !e.opens }).map(function(e) { return reachOf(e, 0) })
            const first = Math.min(...reach.map(function(r) { return r[0] })), last = Math.max(...reach.map(function(r) { return r[1] }))
            fuzzyCompare(middleOf(own, 0), blade.hilt.at === "middle" ? 440
                : row.end === "end" ? last - blade.hilt.launcher.at * 26 : first + blade.hilt.launcher.at * 26, 0.1, name)
            // A picture cut round is as large, and a symbol has no colours.
            const round = iconsOf(hiltParts(blade, ["round"], turn))[0], shape = iconsOf(hiltParts(blade, ["shape"], turn))[0]
            for (const axis of [0, 1])
                compare(reachOf(round, axis), reachOf(own, axis), name)
            compare(round.fills, true, name)
            compare(own.fills, undefined, name)
            compare(shape.icon, "shape", name)
            verify(shape.metal > 0.5, name + ": metal " + shape.metal)
            // On a plate, which lets nothing of the hilt under it through.
            for (const kind of ["symbol", "dark", "light"]) {
                const list = hiltParts(blade, [kind], turn), one = iconsOf(list)[0]
                compare(iconsOf(list).length, 1, name)
                compare(list.length, whole.length + 3, name)
                compare(one.icon, kind === "symbol" ? "shape" : "picture", name)
                verify(reachOf(one, 0)[1] - reachOf(one, 0)[0] < 0.7 * size, name)
                compare(list.filter(function(e) {
                    return !e.icon && e.albedo && e.albedo.colour === (kind === "light" ? "#dfe5ee" : "#16191f") }).length,
                    1, name + ": its plate")
                verify(list.some(function(e) { return e.opens }), name)
            }
        }
        // Another decoration has places of its own for them (tst_PanelButtons).
        const hull = DecorationCatalogue.decoration("raptor-hull")
        compare(DecorationScene.pieceStep(hull), 0)
        verify(DecorationScene.hiltAsAsked(hull, { hiltPieces: [{ icon: "a" }] }).hilt.handle)
    }

    // Two of them stand next to each other, from where the bar starts on, the
    // hilt as much longer: past its end, or both ways from its middle. The rest
    // of the hilt stays as it is, and so does the band's width.
    function test_theHiltIsLongerForAnotherPiece() {
        for (const row of blades) {
            const name = row.id + " " + row.end, blade = DecorationCatalogue.decoration(row.id), hilt = blade.hilt
            const step = DecorationScene.pieceStep(blade), middle = hilt.at === "middle", turn = { hiltEnd: row.end }
            const list = hiltParts(blade, ["whole", "symbol"], turn), found = iconsOf(list)
            compare(found.map(function(e) { return e.piece }), [0, 1], name)
            compare(found.map(function(e) { return e.icon }), ["picture", "shape"], name)
            const one = middleOf(iconsOf(hiltParts(blade, ["whole"], turn))[0], 0), way = row.end === "end" ? -1 : 1
            fuzzyCompare(middleOf(found[0], 0), one - way * step * 26 * (middle ? 0.5 : 1), 0.2, name)
            fuzzyCompare(middleOf(found[1], 0), one + way * step * 26 * (middle ? 0.5 : 0), 0.2, name)
            // They stand where the bar has their places.
            const asked = DecorationScene.hiltAsAsked(blade, { hiltEnd: row.end, hiltPieces: [{}, {}] })
            const reach = list.filter(function(e) { return !e.opens }).map(function(e) { return reachOf(e, 0) })
            const first = Math.min(...reach.map(function(r) { return r[0] })), last = Math.max(...reach.map(function(r) { return r[1] }))
            compare(asked.hilt.launcher.pieces.length, 2, name)
            asked.hilt.launcher.pieces.forEach(function(at, k) {
                fuzzyCompare(middleOf(found[k], 0), middle ? 440 + at * 26 : row.end === "end" ? last - at * 26 : first + at * 26, 0.2, name)
            })
            // The blade comes out of the hilt as before, past a longer middle.
            const start = function(decoration) { return DecorationScene.blades(decoration, bar(), 26).map(function(b) { return b.x }) }
            const before = start(DecorationScene.hiltAsAsked(blade, turn)), after = start(asked)
            if (middle) {
                fuzzyCompare(asked.hilt.mouth - hilt.mouth, step / 2, 0.001, name)
                fuzzyCompare(last - 440, 440 - first, 0.2, name)
                fuzzyCompare(Math.abs(after[0] - after[1]) - Math.abs(before[0] - before[1]), step * 26, 0.2, name)
            } else {
                fuzzyCompare(asked.room[row.end === "end" ? 1 : 0] - blade.room[0], step, 0.001, name)
                fuzzyCompare(asked.hilt.cap - hilt.cap, step, 0.001, name)
                compare(after, before, name)
            }

            const input = { decoration: row.id, path: bar(), slots: [], halfWidth: 40, ends: 5.4, fit: { out: 38, in: 38 } }
            const prepared = function(pieces) {
                return DecorationJob.prepare(JSON.stringify(Object.assign({ choices: { hiltEnd: row.end, hiltPieces: pieces } }, input)))
            }
            verify(JSON.parse(prepared([])).halfWidth > 4, name)
            compare(prepared([{ icon: "a", kind: "whole" }, { icon: "b", kind: "round" }]), prepared([]),
                    name + ": the bar's band stays as wide")
        }
    }

    // On a band wider than its icons ask for (Body width) they are as large as
    // on the usual one, inside the bar, and where the bar has their places; what
    // holds them reaches no farther than they do.
    function test_whatStandsOnAWiderHiltIsAsLarge() {
        for (const row of blades)
            for (const kinds of [["whole"], ["round", "symbol"]]) {
                let usual = 0
                for (const times of [1, 1.25, 1.5, 2]) {
                    const name = row.id + " " + row.end + " " + kinds + " " + times, blade = DecorationCatalogue.decoration(row.id)
                    const half = times * 48 / 1.7, choices = { hiltEnd: row.end, icon: 48 / half, hiltPieces: kinds.map(function(kind) { return { icon: "a", kind: kind } }) }
                    const asked = DecorationScene.hiltAsAsked(blade, choices), place = asked.hilt.launcher
                    const list = DecorationScene.scene(asked, bar(), half, [], { step: 4, choices: choices }).elements.filter(function(e) { return e.role === "part" })
                    const icon = iconsOf(list)[0], reach = reachOf(icon, 1)
                    if (times === 1) {
                        usual = reach[1] - reach[0]
                        compare(place.size, blade.hilt.launcher.size, name)
                    }
                    fuzzyCompare(reach[1] - reach[0], usual, 0.2, name)
                    fuzzyCompare(reachOf(icon, 0)[1] - reachOf(icon, 0)[0], usual, 0.2, name)
                    fuzzyCompare(place.size * half, usual, 0.2, name)
                    fuzzyCompare(DecorationScene.pieceSize(blade, choices) * half, usual, 0.2, name)
                    const parts = list.filter(function(e) { return !e.opens }).map(function(e) { return reachOf(e, 0) })
                    const first = Math.min(...parts.map(function(r) { return r[0] })), last = Math.max(...parts.map(function(r) { return r[1] }))
                    place.pieces.forEach(function(at, k) {
                        fuzzyCompare(middleOf(iconsOf(list)[k], 0), blade.hilt.at === "middle" ? 440 + at * half
                            : row.end === "end" ? last - at * half : first + at * half, 0.3, name)
                    })
                    // The outer one is what the hilt ends with.
                    if (blade.hilt.at !== "middle") {
                        const outer = reachOf(icon, 0)
                        fuzzyCompare(row.end === "end" ? outer[1] : outer[0], row.end === "end" ? last : first, 0.3, name)
                    }
                    // Those that come out of it are as large, as far apart.
                    const radius = usual / 2 / half, step = DecorationScene.buttonStep(blade, radius, true) * half
                    const out = { hiltButtons: choices.hiltPieces, hiltRadius: radius, hiltEnd: row.end }
                    const path = { points: [{ x: 0, y: 0 }, { x: 0, y: -300 }], closed: false }
                    const coming = iconsOf(DecorationScene.scene(DecorationScene.buttonsOut(blade, out), path, half, [], { step: 4, choices: out }).elements)
                    compare(coming.length, kinds.length, name)
                    fuzzyCompare(reachOf(coming[0], 1)[1] - reachOf(coming[0], 1)[0], usual, 0.2, name)
                    coming.forEach(function(e, k) { fuzzyCompare(middleOf(e, 1), -(k + 1) * step, 0.3, name) })
                    verify(step > usual && step < usual + 0.2 * half, name)
                }
            }
    }

    // A scene with its buttons' own parts among the others again
    // (DecorationScene.buttonsApart).
    function together(made) {
        made.elements = [].concat.apply(made.elements.filter(function(e) { return e.owner === undefined }),
                                        (made.apart || []).map(function(button) { return button.elements }))
        return made
    }

    // The power widget's others come out of its button in a line, each a piece
    // like it, joined by necks, and nothing of the blade with them.
    function test_buttonsComeOutOfAHilt() {
        for (const row of blades) {
            const name = row.id + " " + row.end, blade = DecorationCatalogue.decoration(row.id)
            const size = blade.hilt.launcher.size * 26, step = DecorationScene.pieceStep(blade) * 26
            // Up from the middle of the hilt's.
            const path = { points: [{ x: 0, y: 0 }, { x: 0, y: -3 * step - size / 2 }], closed: false }
            const own = { hiltButtons: ["symbol", "whole", "round"].map(function(kind) { return { icon: "a", kind: kind } }), hiltEnd: row.end }
            const out = together(JSON.parse(DecorationJob.sceneText(JSON.stringify({ decoration: row.id, path: path, slots: [], halfWidth: 26,
                                                                            ends: 0, choices: own }), -1, 26)))
            compare(out.elements.filter(function(e) { return e.role !== "part" }).length, 0, name + ": nothing of the blade")
            compare(out.blades.length, 0, name)
            const found = iconsOf(out.elements)
            compare(found.map(function(e) { return e.piece }), [0, 1, 2], name)
            compare(found.map(function(e) { return e.icon }), ["shape", "picture", "picture"], name)
            compare(found.map(function(e) { return e.fills === true }), [false, false, true], name)
            found.forEach(function(e, k) {
                fuzzyCompare(middleOf(e, 1), -(k + 1) * step, 0.2, name)
                fuzzyCompare(middleOf(e, 0), 0, 0.2, name)
            })
            // The necks reach from the hilt's own to the first, and on.
            const necks = out.elements.filter(function(e) { return e.kind === "box" })
            compare(necks.length, 3, name)
            fuzzyCompare(reachOf(necks[0], 1)[1], -size / 2 + 0.1 * 26, 0.3, name)
            fuzzyCompare(reachOf(necks[0], 1)[0], -step + size / 2 - 0.1 * 26, 0.3, name)
            // Nothing reaches out of one that stands by itself.
            const alone = DecorationScene.buttonsOut(blade, Object.assign({}, own, { hiltApart: true })).contour.parts
            compare(alone.length, DecorationScene.buttonsOut(blade, own).contour.parts.length - 3, name)
        }
        const hull = DecorationCatalogue.decoration("raptor-hull")
        compare(DecorationScene.buttonsOut(hull, { hiltButtons: [] }), hull)
    }

    // The gas of a blade with its hilt in the middle ends inside the hilt's
    // mouths, on a straight panel as two lines, on a round one as one with
    // ends, so that it never shines over the hilt.
    function test_plasmaStaysOutOfAMiddleHilt() {
        const twin = DecorationCatalogue.decoration("twin-plasma-blade")
        const hw = 26, mouth = twin.hilt.mouth * hw
        const solid = function(decoration, path) {
            return DecorationScene.scene(decoration, path, hw, [], { step: 4, solids: true })
        }
        // How near the lines come to a point, and how near their open ends.
        const nearest = function(lines, x, y) {
            return Math.min(...lines.map(function(line) {
                return Math.min(...line.points.map(function(p) { return Math.hypot(p[0] - x, p[1] - y) })) }))
        }
        for (const row of [{ path: bar(), x: 440 }, { path: Object.assign(bar(), { middleAt: 200 }), x: 240 }]) {
            const lines = solid(twin, row.path).plasma.lines
            compare(lines.length, 2)
            verify(!lines[0].closed && !lines[1].closed)
            const gap = nearest(lines, row.x, 100)
            verify(gap < mouth && gap > mouth - 0.5 * hw, "ends just inside the mouths: " + gap)
            fuzzyCompare(row.x - lines[0].points[lines[0].points.length - 1][0], lines[1].points[0][0] - row.x, 0.3)
            // Cut across in the hilt, coming to a tip at the band's ends.
            fuzzyCompare(lines[1].points[0][2], hw * 0.4, 0.2)
            verify(lines[0].points[0][2] < hw * 0.2 && lines[1].points[lines[1].points.length - 1][2] < hw * 0.2)
        }
        // A closed band's hilt stands where the band starts.
        const round = solid(twin, ring())
        compare(round.plasma.lines.length, 1)
        verify(!round.plasma.lines[0].closed)
        const gap = nearest(round.plasma.lines, 460, 300)
        verify(gap < mouth && gap > mouth - 0.6 * hw, "ends just inside the mouths: " + gap)
        verify(nearest(round.plasma.lines, 140, 300) < 4, "it goes round the far side")
        verify(round.elements.length > 0, "its hilt stays")
        // Without its hilt (a stand's piece) the gas is whole.
        const piece = solid(DecorationScene.withoutRoundParts(twin), bar()).plasma.lines
        compare(piece.length, 1)
        verify(nearest(piece, 440, 100) < 4)
    }

    // A white, a pale or a grey light colour gives colourless lights, not red
    // ones: no hue is no red.
    function test_aColourlessLightIsNotRed_data() {
        return [{ tag: "#ffffff", bright: true }, { tag: "#fffefe", bright: true }, { tag: "#f4f6ff", bright: true },
                { tag: "#808080", bright: false }, { tag: "#202020", bright: false }, { tag: "#000000", bright: false }]
    }
    function test_aColourlessLightIsNotRed(data) {
        const part = function(colour, k) { return parseInt(colour.slice(1 + 2 * k, 3 + 2 * k), 16) }
        for (const id of ["plasma-blade-blue", "plasma-blade-red"]) {
            const blade = DecorationCatalogue.decoration(id)
            const gas = DecorationScene.scene(blade, bar(), 26, [], { step: 4, solids: true,
                                                                      choices: { light: data.tag } }).plasma.colour
            compare(part(gas, 0), part(gas, 1), id + ": " + gas)
            compare(part(gas, 1), part(gas, 2), id + ": " + gas)
            // A dark choice does not put the light out.
            verify(data.bright ? part(gas, 0) > 240 : part(gas, 0) > 120 && part(gas, 0) < 200, id + ": " + gas)
        }
        // What it lets through is kept, and a colour still moves the hue.
        compare(DecorationScene.recolourLight("#2e8dff80", "#ffffff"), "#ffffff80")
        const green = DecorationScene.recolourLight("#2e8dff", "#20c040")
        verify(part(green, 1) > part(green, 0) + 60 && part(green, 1) > part(green, 2) + 60, green)
        // A flame keeps the hue it was made with.
        const candles = DecorationCatalogue.decoration("floating-candles")
        const flames = function(light) {
            return DecorationScene.scene(candles, bar(), 26, [60, 240, 420, 600], { step: 4, choices: { light: light } })
                .elements.filter(function(e) { return e.flame })
        }
        verify(flames("#2060ff").length > 0)
        verify(flames("#2060ff").every(function(e) { return e.flameHue > 200 }))
        verify(flames(data.tag).every(function(e) { return e.flameHue === undefined }))
    }

    function test_chosenColoursReachTheScene() {
        const decoration = DecorationCatalogue.decoration("starship-red-core")
        const plain = DecorationScene.scene(decoration, bar(), 26, [60, 240, 420, 600], { step: 4 })
        const blue = DecorationScene.scene(decoration, bar(), 26, [60, 240, 420, 600],
                                           { step: 4, choices: { light: "#2060ff", material: "polished-gold" } })
        verify(JSON.stringify(plain.elements) !== JSON.stringify(blue.elements))
        verify(blue.elements.some(function(e) { return e.role === "body" && e.albedo.texture === "gold-polished" }))
    }

    // Force Field's net stands on a whole pane in a 3D scene (its lines alone
    // are too thin for a solid), and it and Plasma Arc keep there the light
    // the flat picture shows; no other look is touched, and none laid flat.
    function test_aNetOfLightStandsOnItsPane() {
        const panes = [], drawn = []
        const opacity = function(scene) { return scene.elements.filter(function(e) { return e.role === "body" }).map(function(e) { return e.opacity }) }
        for (const decoration of DecorationCatalogue.decorations) {
            const flat = DecorationScene.scene(decoration, ring(), 26, [60, 240, 420, 600], { step: 4 })
            const solid = DecorationScene.scene(decoration, ring(), 26, [60, 240, 420, 600], { step: 4, solids: true })
            compare(flat.lightsAsDrawn, undefined, decoration.id)
            if (solid.lightsAsDrawn) drawn.push(decoration.id)
            // (One that is a tube there has no body to lay.)
            const had = opacity(flat), has = opacity(solid)
            if (has.every(function(one) { return had.includes(one) })) continue
            panes.push(decoration.id)
            compare(has, had.map(function() { return 1 }), decoration.id)
        }
        compare(panes, ["force-field"])
        compare(drawn, ["plasma-arc", "force-field"])
    }
}
