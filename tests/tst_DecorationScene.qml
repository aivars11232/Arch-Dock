import QtQuick
import QtTest
import ArchDock.Rendering 1.0

// The decoration scene builder (DecorationScene.js) in QML's own engine:
// every decoration builds on a bar and on a ring, a moving one's loop meets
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

    function test_everyDecorationBuildsOnABarAndARing() {
        verify(DecorationCatalogue.decorations.length >= 160)
        for (const decoration of DecorationCatalogue.decorations) {
            for (const path of [bar(), ring()]) {
                const scene = DecorationScene.scene(decoration, path, 26, [60, 240, 420, 600], { step: 4 })
                verify(scene.elements.length > 0, decoration.id)
                verify(scene.bounds.width > 0 && scene.bounds.height > 0, decoration.id)
            }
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
            const elements = DecorationScene.scene(piece, bar(), 26, [], { step: 4, solids: true }).elements
            verify(!elements.some(function(e) { return e.solid === "round" }), decoration.id)
            verify(elements.length > 0, decoration.id)
            compare(piece.id, decoration.id)
        }
        verify(without.includes("plasma-blade-red") && without.includes("raptor-hull"), without.join(", "))
        compare(DecorationScene.withoutRoundParts(null), null)
    }

    function test_motionLoopsMeetThemselves() {
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("starship-red-core")), 0)
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("carina-nebula")), 12)
        compare(DecorationScene.motionFrames(DecorationCatalogue.decoration("alien-hud")), 24)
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

    function test_eachDecorationOffersTheColoursItHas() {
        const controls = function(id) { return DecorationScene.colourControls(DecorationCatalogue.decoration(id)) }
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

    function test_chosenColoursReachTheScene() {
        const decoration = DecorationCatalogue.decoration("starship-red-core")
        const plain = DecorationScene.scene(decoration, bar(), 26, [60, 240, 420, 600], { step: 4 })
        const blue = DecorationScene.scene(decoration, bar(), 26, [60, 240, 420, 600],
                                           { step: 4, choices: { light: "#2060ff", material: "polished-gold" } })
        verify(JSON.stringify(plain.elements) !== JSON.stringify(blue.elements))
        verify(blue.elements.some(function(e) { return e.role === "body" && e.albedo.texture === "gold-polished" }))
    }
}
