import QtQuick
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// The decoration renderer on a flat panel: a decoration is worked out and
// lit off the panel's thread, shows its lights in their own layers, plays
// its motion as a loop of frames, fits an edge panel's thickness, asks a
// Plasma panel for the thickness that holds it whole, and reaches out of a
// free panel's box as far as it is drawn.
TestCase {
    id: testCase
    name: "PanelDecoration2D"
    when: windowShown
    width: 1000
    height: 400

    Component {
        id: rendererComponent
        PanelDecoration2D {}
    }

    Component {
        id: sceneComponent
        PanelScene {}
    }

    Component {
        id: pieceComponent
        StandPiece2D {}
    }

    // A stand's piece shown as it is lit and cut, over magenta, its path's
    // middle at the view's (-bounds.x, -bounds.y).
    Component {
        id: pieceViewComponent
        Rectangle {
            property var piece: null
            x: 20
            y: 20
            color: "#ff00ff"
            width: piece ? piece.baker.bounds.width : 0
            height: piece ? piece.baker.bounds.height : 0
            DecorationLayer {
                anchors.fill: parent
                baker: parent.piece ? parent.piece.baker : null
                picture: "base"
            }
        }
    }

    // A window it is seen in (a TestCase itself is not shown).
    Component {
        id: windowComponent
        Window { width: 1000; height: 400; visible: true; color: "#1b2333" }
    }

    // Pictures lit finer than they are shown.
    Component {
        id: finerComponent
        DecorationBaker {
            id: finerBaker
            property real long: 900
            // What was there each time there was something new to show.
            property var seen: []
            directory: Qt.resolvedUrl("../qml/ArchDock/Rendering")
            path: ({ points: [{ x: 40, y: 40 }, { x: 40 + long, y: 40 }], closed: false })
            halfWidth: 30
            iconPlaces: []
            ends: 2
            animated: false
            finer: true
            onBaked: seen = seen.concat([{ refining: refining, frames: frames, count: frameCount, bounds: [bounds.x, bounds.y, bounds.width, bounds.height], decoration: decoration }])
        }
    }

    // A decoration made as a 3D panel's solid.
    Component {
        id: solidComponent
        DecorationBaker {
            relief: true
            ends: 2.5
            triangles: 40000
        }
    }

    function rowGeometry(count) {
        return LayoutEngine.metrics("horizontal", count, 52, 8, 1, 150, 2, 18, false, 0, 6)
    }

    // The icons' centres spread along a row's path, end to end.
    function centresOn(geometry, count) {
        const path = LayoutEngine.surface("horizontal", geometry, 0, 6).points
        const first = path[0], last = path[path.length - 1]
        const centres = []
        for (let k = 0; k < count; ++k)
            centres.push({ x: first.x + (last.x - first.x) * k / Math.max(1, count - 1), y: first.y })
        return centres
    }

    function made(properties) {
        const window = createTemporaryObject(windowComponent, testCase)
        verify(window !== null)
        const renderer = createTemporaryObject(rendererComponent, window.contentItem,
                                               Object.assign({ x: 60, y: 120 }, properties))
        verify(renderer !== null)
        return renderer
    }

    function test_stillDecorationIsLitWithItsLights() {
        const geometry = rowGeometry(7)
        const renderer = made({ decoration: "starship-red-core", geometry: geometry,
                                iconCentres: centresOn(geometry, 7), animated: false })
        tryVerify(function() { return renderer.rendererReady }, 30000, "the decoration is lit")
        compare(renderer.errorReason, "")
        compare(renderer.baker.frameCount, 1)
        verify(renderer.baker.layers.indexOf("lights") >= 0, JSON.stringify(renderer.baker.layers))
        // Its end pods stand past the panel's box; the box grows by that.
        verify(renderer.reach.left > 0 && renderer.reach.right > 0, JSON.stringify(renderer.reach))
        compare(renderer.baker.drawnHalfWidth, renderer.halfWidth)
    }

    function test_movingDecorationPlaysItsLoop() {
        const geometry = rowGeometry(5)
        const renderer = made({ decoration: "carina-nebula", geometry: geometry,
                                iconCentres: centresOn(geometry, 5) })
        tryVerify(function() { return renderer.rendererReady }, 30000)
        // The first frame shows at once; the loop follows.
        tryVerify(function() { return renderer.baker.frames === renderer.baker.frameCount }, 120000,
                  "every frame of the loop is lit")
        compare(renderer.baker.frameCount, 12)
        verify(renderer.baker.loop > 0)
        verify(renderer.looping)
        verify(renderer.playing)
        // Its stars twinkle in two groups out of step.
        verify(renderer.baker.layers.indexOf("stars") >= 0 && renderer.baker.layers.indexOf("starsB") >= 0,
               JSON.stringify(renderer.baker.layers))
        const before = renderer.clock
        tryVerify(function() { return renderer.clock > before + 0.2 }, 5000, "the clock runs while it plays")
        verify(renderer.lightLevel("stars", 0.3) !== renderer.lightLevel("starsB", 0.3))
        // One layer shows the loop's even frames, the other its odd ones, the
        // two of a moment with their own shares.
        const count = renderer.baker.frameCount, seconds = renderer.baker.loop
        renderer.sceneConcealed = true
        for (const [at, even, odd, share] of [[3.25, 4, 3, 0.25], [4.25, 4, 5, 0.75], [count - 0.75, 0, count - 1, 0.25]]) {
            renderer.clock = seconds * at / count
            compare(renderer.evenFrame, even, at)
            compare(renderer.oddFrame, odd, at)
            fuzzyCompare(renderer.evenShare, share, 1e-6)
            fuzzyCompare(renderer.oddShare, 1 - share, 1e-6)
            // The body is whole at every moment: this frame's, and the next
            // one's over it as it comes in.
            const evenBody = findChild(renderer, "panel-decoration-base"), oddBody = findChild(renderer, "panel-decoration-base-odd")
            const now = renderer.frameA === even ? evenBody : oddBody, next = now === evenBody ? oddBody : evenBody
            compare(now.opacity, 1, at)
            fuzzyCompare(next.opacity, renderer.blend, 1e-6)
            verify(next.z > now.z)
        }
    }

    // A line of light in waves moves in many small steps, one picture after
    // another with never two of them over each other, unless it goes so slowly
    // that a step of it would be seen.
    function test_aWaveIsSeenOnce() {
        const geometry = rowGeometry(5)
        const renderer = made({ decoration: "elven-vine", geometry: geometry, iconCentres: centresOn(geometry, 5) })
        tryVerify(function() { return renderer.looping }, 120000)
        const count = renderer.baker.frameCount, seconds = renderer.baker.loop
        compare(count, 36)
        renderer.sceneConcealed = true
        const even = findChild(renderer, "panel-decoration-lights")
        verify(renderer.stepped && even)
        for (const at of [3.25, 4.6, count - 0.5]) {
            renderer.clock = seconds * at / count
            compare(renderer.frameA, Math.floor(at))
            compare(renderer.evenShare, Math.floor(at) % 2 ? 0 : 1)
            compare(renderer.oddShare, 1 - renderer.evenShare)
            compare(even.opacity, renderer.evenShare)
        }
        renderer.motionSpeed = 0.3
        verify(!renderer.stepped)
        renderer.clock = seconds * 3.25 / count
        fuzzyCompare(renderer.oddShare, 0.75, 1e-6)
    }

    // On a panel Plasma holds, the hilt is taken hold of where it is drawn,
    // also with icons as large as the panel holds.
    function test_theHiltsPlaceIsAsWideAsItsBand() {
        const geometry = rowGeometry(5)
        const renderer = made({ decoration: "plasma-blade-blue", geometry: geometry, edge: "bottom", panelThickness: 60,
                                iconCentres: centresOn(geometry, 5), animated: false })
        tryVerify(function() { return renderer.rendererReady && renderer.hilt !== null }, 30000)
        verify(renderer.inPlasmaPanel && renderer.setBand < renderer.halfWidth)
        compare(renderer.baker.drawnHalfWidth, renderer.halfWidth)
        compare(renderer.hilt.across, renderer.halfWidth)
    }

    // A blade drawn back into its hilt shows no light that could play.
    function test_aClosedBladeRests() {
        const geometry = rowGeometry(5)
        const renderer = made({ decoration: "plasma-blade-blue", geometry: geometry, edge: "bottom",
                                iconCentres: centresOn(geometry, 5) })
        tryVerify(function() { return renderer.rendererReady && renderer.playing }, 30000)
        renderer.bladesOut = 0
        verify(!renderer.playing)
        compare(renderer.holdingClock, false)
        renderer.bladesOut = 0.1
        verify(renderer.playing)
    }

    // Each button on a blade's hilt is drawn once: by what moves it.
    function test_aBladesButtonsAreDrawnOnce_data() { return [{ tag: "plasma-blade-blue" }, { tag: "twin-plasma-blade" }] }
    function test_aBladesButtonsAreDrawnOnce(data) {
        const geometry = rowGeometry(5)
        const renderer = made({ decoration: data.tag, geometry: geometry, edge: "bottom", iconCentres: centresOn(geometry, 5), animated: false,
                                choices: { hiltPieces: [{ icon: "start-here-kde", kind: "symbol", button: false },
                                                        { icon: "system-shutdown", kind: "symbol", button: true }] } })
        tryVerify(function() { return renderer.rendererReady && renderer.baker.buttonPictures.length === 2 }, 30000)
        const drawn = function(item) {
            let count = String(item.objectName).startsWith("button-picture-") ? 1 : 0
            for (const child of item.children) count += drawn(child)
            return count
        }
        tryVerify(function() { return drawn(renderer) > 0 })
        compare(drawn(renderer), 2)
    }

    // On a free panel, whose picture is not slid, a held hilt is drawn at each
    // gap it comes to; on an edge panel its picture goes with the pointer.
    function test_aHeldHiltIsDrawnWhereItIs() {
        const geometry = rowGeometry(6)
        for (const edge of ["", "bottom"]) {
            const at = Object.assign({}, geometry, { hiltBefore: 3 }), to = Object.assign({}, geometry, { hiltBefore: 1 })
            const renderer = made({ decoration: "twin-plasma-blade", geometry: at, edge: edge,
                                    iconCentres: centresOn(geometry, 6), animated: false })
            tryVerify(function() { return renderer.rendererReady && !renderer.baker.busy }, 30000)
            const lit = renderer.baker.revision
            renderer.hiltHeld = true
            renderer.geometry = to
            const wanted = renderer.hiltAlong
            if (edge.length) {
                compare(renderer.baker.path.middleAt, hiltAmongIcons(renderer, 3))
                verify(renderer.hiltSlide !== 0)
            } else {
                compare(renderer.hiltSlide, 0)
                fuzzyCompare(renderer.baker.path.middleAt, wanted, 1e-6)
                tryVerify(function() { return renderer.baker.revision > lit }, 30000, "made anew there")
            }
        }
    }
    function hiltAmongIcons(renderer, before) {
        const path = LayoutEngine.surface("horizontal", renderer.geometry, 0, 6).points
        const start = path[0].x
        return (renderer.iconCentres[before - 1].x + renderer.iconCentres[before].x) / 2 - start
    }

    // Where a turning panel's hilt is taken hold of turns with its picture.
    function test_aHiltTurnsWithItsPanel() {
        const geometry = Object.assign(LayoutEngine.metrics("arc", 5, 52, 8, 1, 150, 2, 18, false, 0, 6),
                                       { rotationEnvelope: true })
        const renderer = made({ decoration: "plasma-blade-blue", layout: "arc", geometry: geometry, animated: false })
        tryVerify(function() { return renderer.rendererReady && renderer.hilt !== null }, 30000)
        const still = renderer.hilt
        renderer.restingAngle = 0
        renderer.layoutAngle = 90
        compare(renderer.drawingTurn, 90)
        const turned = renderer.hilt, x = renderer.width / 2, y = renderer.height / 2
        for (const key of ["from", "to", "first", "last"]) {
            fuzzyCompare(turned[key].x - x, -(still[key].y - y), 1e-6, key)
            fuzzyCompare(turned[key].y - y, still[key].x - x, 1e-6, key)
        }
        compare(turned.across, still.across)
    }

    // A pulse with no light to dim keeps no clock running; one with a light
    // plays.
    function test_aDecorationWithNoLightRests() {
        const geometry = rowGeometry(5)
        for (const [id, plays] of [["castle-battlement", false], ["starship-red-core", true]]) {
            const renderer = made({ decoration: id, geometry: geometry, iconCentres: centresOn(geometry, 5) })
            verify(renderer.lightAnimations.length > 0)
            tryVerify(function() { return renderer.rendererReady }, 30000)
            compare(renderer.playing, plays, id)
            compare(renderer.holdingClock, plays, id)
        }
    }

    function test_edgePanelFitsItsThickness() {
        // A row as thin as a panel 64 pixels thick: the raptor's tall hull
        // is drawn smaller to fit, facing into the screen.
        const geometry = Object.assign({}, rowGeometry(5), { height: 64 })
        const renderer = made({ decoration: "raptor-hull", geometry: geometry, edge: "bottom",
                                iconCentres: centresOn(geometry, 5), animated: false })
        tryVerify(function() { return renderer.rendererReady }, 30000)
        verify(renderer.baker.drawnHalfWidth < renderer.halfWidth,
               renderer.baker.drawnHalfWidth + " < " + renderer.halfWidth)
        compare(renderer.outward.y, -1)
    }

    // Buttons in the middle of a look, slid along a bar: they go with the
    // pointer, and the look is made anew on the way, though one takes longer
    // than the pointer takes to its next place.
    function test_buttonsInTheMiddleGoWithThePointer() {
        const geometry = Object.assign({}, rowGeometry(12), { height: 128 }), bar = { x: 30, y: 32, width: 800, height: 64 }
        const centres = function(by) { return centresOn(geometry, 12).map(function(at) { return ({ x: at.x + by, y: at.y }) }) }
        const renderer = made({ decoration: "raptor-hull", geometry: geometry, edge: "bottom", barWindow: bar, barHiltAt: 500,
                                iconCentres: centres(0), animated: false,
                                choices: { hiltPieces: [{ icon: "start-here-kde", kind: "symbol", button: false },
                                                        { icon: "system-shutdown", kind: "symbol", button: true }] } })
        tryVerify(function() { return renderer.rendererReady && !renderer.baker.busy && renderer.baker.buttonPictures.length === 2 }, 30000)
        const picture = findChild(renderer, "panel-decoration-buttons"), middle = function() {
            const pieces = renderer.baker.buttons.pieces
            return (pieces[0].x + pieces[1].x) / 2 - bar.x
        }
        fuzzyCompare(middle(), 500, 0.6)
        compare(picture.x, 0)
        const first = renderer.baker.revision
        renderer.hiltHeld = true
        for (let at = 500; at > 260; at -= 3) {
            renderer.barHiltAt = at
            renderer.iconCentres = centres((at - 500) / 40)
            wait(40)
            fuzzyCompare(middle() + picture.x, at, 0.8, "with the pointer")
        }
        verify(renderer.baker.revision > first, "made anew on the way")
        renderer.hiltHeld = false
        tryVerify(function() { return Math.abs(middle() - renderer.barHiltAt) < 0.6 && !renderer.baker.busy }, 30000)
        tryCompare(picture, "x", 0)
    }

    function test_aBarKeepsItsDecorationInsideIt() {
        // An Arch Dock bar 64 pixels deep inside a scene twice as deep that
        // reaches 30 pixels past each end of the bar: the decoration is laid
        // along the bar and fitted to it, nothing of it past the bar on any
        // side, and it runs from one end of the bar to the other. The hull's
        // ends are square; the raptor's come to a point with struts past it.
        const geometry = Object.assign({}, rowGeometry(5), { height: 128 })
        const bar = { x: 30, y: 32, width: geometry.width - 60, height: 64 }
        for (const decoration of ["collective-hull", "raptor-hull"]) {
            const renderer = made({ decoration: decoration, geometry: geometry, edge: "bottom", barWindow: bar,
                                    iconCentres: centresOn(geometry, 5), animated: false })
            tryVerify(function() { return renderer.rendererReady }, 30000, decoration)
            verify(renderer.inBar)
            verify(renderer.baker.drawnHalfWidth < renderer.halfWidth, decoration + " is fitted to the bar's depth")
            // The scene's bounds hold its elements and their halo and shadow.
            const halo = renderer.baker.drawnHalfWidth * 1.4
            const box = renderer.baker.bounds
            const left = box.x + halo, right = box.x + box.width - halo
            const top = box.y + halo, bottom = box.y + box.height - halo
            const said = decoration + " " + JSON.stringify(box) + " halo " + halo
            verify(left >= bar.x - 2 && right <= bar.x + bar.width + 2, "along the bar: " + said)
            verify(top >= bar.y - 2 && bottom <= bar.y + bar.height + 2, "across the bar: " + said)
            verify(left <= bar.x + renderer.barMargin + 3 && right >= bar.x + bar.width - renderer.barMargin - 3,
                   "from end to end: " + said)
        }
    }

    function test_aPlasmaSidePanelKeepsItsDecorationInsideIt() {
        // A Plasma-held panel 64 pixels thick inside a scene twice as deep:
        // the raptor's dome, which reaches far into the screen, is drawn
        // smaller so all of it stays inside the panel's thickness.
        const geometry = Object.assign({}, rowGeometry(5), { height: 128 })
        const renderer = made({ decoration: "raptor-hull", geometry: geometry, edge: "bottom", panelThickness: 64,
                                iconCentres: centresOn(geometry, 5), animated: false })
        tryVerify(function() { return renderer.rendererReady }, 30000)
        compare(renderer.windowNear, 32)
        compare(renderer.windowFar, 96)
        const halo = renderer.baker.drawnHalfWidth * 1.4
        const box = renderer.baker.bounds
        verify(box.y + halo >= 32 - 2 && box.y + box.height - halo <= 96 + 2,
               JSON.stringify(box) + " halo " + halo)
    }

    function test_aTallDecorationAsksForAThickerPanel_data() {
        return [{ tag: "bottom", edge: "bottom", toEdge: 1 }, { tag: "top", edge: "top", toEdge: -1 }]
    }

    // The raptor's dome rises far past its hull. In a panel as thick as set
    // it is drawn small; it asks for the thickness that holds it whole with
    // its hull as wide as that thickness holds it, and in a panel that thick
    // it is drawn so, all of it inside, the row standing nearer the screen's
    // edge to give the dome its room. What it asks for does not follow the
    // thickness it is given.
    function test_aTallDecorationAsksForAThickerPanel(data) {
        const geometry = Object.assign({}, rowGeometry(5), { height: 128 })
        const renderer = made({ decoration: "raptor-hull", geometry: geometry, edge: data.edge, setThickness: 68,
                                panelThickness: 68, iconCentres: centresOn(geometry, 5), animated: false })
        compare(renderer.thicknessWanted, -1, "not known before it is made")
        tryVerify(function() { return renderer.rendererReady }, 30000)
        const wanted = renderer.thicknessWanted, band = renderer.setBand
        compare(band, 30)
        verify(wanted > 130 && wanted < 150, "asks for " + wanted)
        compare(renderer.rowShift, 0, "the row stays in the middle until the panel has grown")
        verify(renderer.baker.drawnHalfWidth < band / 2, "drawn small: " + renderer.baker.drawnHalfWidth)

        renderer.panelThickness = wanted
        tryVerify(function() { return Math.abs(renderer.baker.drawnHalfWidth - band) < 0.5 }, 30000,
                  "drawn at its own width")
        compare(renderer.thicknessWanted, wanted)
        verify(renderer.rowShift > 25 && renderer.rowShift < 40, "row " + renderer.rowShift)
        compare(renderer.rowShiftAcross, data.toEdge * renderer.rowShift)
        compare(renderer.windowFar - renderer.windowNear, wanted)
        const line = renderer.decorationPath.points[0].y
        const edgeward = data.toEdge > 0 ? renderer.windowFar - line : line - renderer.windowNear
        const inward = data.toEdge > 0 ? line - renderer.windowNear : renderer.windowFar - line
        const drawn = renderer.baker.drawnHalfWidth
        const reachIn = drawn * renderer.baker.designedIn, reachOut = drawn * renderer.baker.designedOut
        verify(edgeward >= reachIn + renderer.barMargin - 1 && inward >= reachOut + renderer.barMargin - 1,
               [edgeward, reachIn, inward, reachOut].join(" "))
        verify(edgeward >= renderer.iconSize / 2, "its icons inside the panel too")

        // In a panel set thick enough it asks for nothing, the hull as wide
        // as it was designed.
        renderer.setThickness = 200
        renderer.panelThickness = 200
        tryVerify(function() { return Math.abs(renderer.baker.drawnHalfWidth - renderer.halfWidth) < 0.5 }, 30000)
        compare(renderer.thicknessWanted, 0)
    }

    // Another decoration chosen as the last one's pictures are on their way:
    // those are never taken for the new one's, so the panel is not asked to
    // be as thick as the old decoration needs.
    function test_theLastDecorationsPicturesAreNotTheNewOnes() {
        const geometry = Object.assign({}, rowGeometry(5), { height: 128 })
        const renderer = made({ decoration: "raptor-hull", geometry: geometry, edge: "bottom", setThickness: 68,
                                panelThickness: 68, iconCentres: centresOn(geometry, 5), animated: false })
        const asked = []
        renderer.thicknessWantedChanged.connect(function() { asked.push(renderer.thicknessWanted) })
        tryVerify(function() { return renderer.baker.busy || renderer.baker.frames > 0 }, 5000)
        // This thread held while the worker makes the pictures: they wait to
        // be taken when the decoration changes.
        const held = Date.now()
        while (Date.now() - held < 3000) {}
        asked.length = 0
        renderer.decoration = "starship-hull"
        tryVerify(function() { return renderer.madeDecoration === "starship-hull" && !renderer.baker.busy }, 30000)
        compare(renderer.thicknessWanted, 0)
        verify(asked.every(function(thickness) { return thickness <= 0 }), "asked for " + asked.join(", "))
        // A 3D panel's solid the same.
        const points = []
        for (let k = 0; k < 72; ++k)
            points.push({ x: (k / 71 - 0.5) * 300, y: 0 })
        const solid = createTemporaryObject(solidComponent, testCase, {
            decoration: "raptor-hull", halfWidth: 35, directory: renderer.baker.directory,
            iconPlaces: [20, 85, 150, 215, 280], path: { points: points, closed: false, outward: { x: 0, y: -1 } } })
        const heights = []
        solid.baked.connect(function() { heights.push(solid.solidBox[4]) })
        tryVerify(function() { return solid.busy || solid.triangleCount > 0 }, 5000)
        const heldAgain = Date.now()
        while (Date.now() - heldAgain < 5000) {}
        heights.length = 0
        solid.decoration = "starship-hull"
        tryVerify(function() { return heights.length > 0 && !solid.busy }, 60000)
        compare(heights.length, 1, "only the new decoration's solid: " + heights.join(", "))
    }

    // A 3D panel's solid tells the box it fills: about its line's middle, y
    // up, past both ends of the line, and its dome on the side into the
    // screen, whichever edge the panel stands on.
    function test_aSolidTellsTheBoxItFills_data() {
        return [{ tag: "bottom", outward: { x: 0, y: -1 }, out: 4, inward: 1, along: 0, sign: 1 },
                { tag: "top", outward: { x: 0, y: 1 }, out: 1, inward: 4, along: 0, sign: -1 },
                { tag: "left", outward: { x: 1, y: 0 }, out: 3, inward: 0, along: 1, sign: 1 },
                { tag: "right", outward: { x: -1, y: 0 }, out: 0, inward: 3, along: 1, sign: -1 }]
    }

    function test_aSolidTellsTheBoxItFills(data) {
        // Where the module's own pictures are.
        const directory = made({ decoration: "", geometry: rowGeometry(3) }).baker.directory
        const half = 35, length = 300, points = []
        for (let k = 0; k < 72; ++k) {
            const at = (k / 71 - 0.5) * length
            points.push(data.along ? { x: 0, y: at } : { x: at, y: 0 })
        }
        const solid = createTemporaryObject(solidComponent, testCase, {
            decoration: "raptor-hull", halfWidth: half, directory: directory,
            iconPlaces: [20, 85, 150, 215, 280], path: { points: points, closed: false, outward: data.outward } })
        compare(solid.solidBox.length, 0, "none before it is made")
        tryVerify(function() { return solid.triangleCount > 0 }, 60000)
        const box = solid.solidBox
        compare(box.length, 6)
        const said = JSON.stringify(box)
        const out = data.sign * box[data.out], inward = -data.sign * box[data.inward]
        verify(out > 1.5 * half && out < 4.5 * half, "its dome rises into the screen: " + said)
        verify(inward > 0.5 * half && inward < 1.5 * half, "its hull ends near its band: " + said)
        verify(box[data.along] < -length / 2 && box[data.along + 3] > length / 2, "past both ends: " + said)
        verify(box[5] > box[2] && box[5] > 0, said)
    }

    function test_whatAsksForNoThickerPanel_data() {
        return [
            { tag: "a hull as wide as its band", decoration: "starship-hull", properties: { edge: "bottom", panelThickness: 68 } },
            { tag: "a free panel", decoration: "raptor-hull", properties: {} },
            { tag: "a bar", decoration: "raptor-hull",
              properties: { edge: "bottom", barWindow: { x: 0, y: 30, width: 400, height: 68 } } }
        ]
    }

    function test_whatAsksForNoThickerPanel(data) {
        const geometry = Object.assign({}, rowGeometry(5), { height: 128 })
        const renderer = made(Object.assign({ decoration: data.decoration, geometry: geometry, animated: false,
                                              iconCentres: centresOn(geometry, 5) }, data.properties))
        tryVerify(function() { return renderer.rendererReady }, 30000)
        compare(renderer.thicknessWanted, 0)
        compare(renderer.rowShift, 0)
    }

    // The scene tells its host what the decoration asks for and how far to
    // place the scene from the panel's middle.
    function test_theSceneStandsWhereItsTallDecorationHasRoom_data() {
        return [{ tag: "bottom", edge: "bottom", x: 0, y: 1 }, { tag: "top", edge: "top", x: 0, y: -1 },
                { tag: "left", edge: "left", x: -1, y: 0 }, { tag: "right", edge: "right", x: 1, y: 0 }]
    }

    function test_theSceneStandsWhereItsTallDecorationHasRoom(data) {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 200, y: 20, panelThickness: 60, setThickness: 60, orderedEntries: sceneEntries(),
            entryDelegateContext: { hostKind: "native", vertical: data.x !== 0 },
            panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull", edge: data.edge,
                                               layout: data.x !== 0 ? "vertical" : "horizontal" }) })
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.rendererReady }, 30000)
        tryVerify(function() { return scene.thicknessWanted > 60 })
        compare(scene.rowShift.x, 0)
        compare(scene.rowShift.y, 0)
        scene.panelThickness = scene.thicknessWanted
        tryVerify(function() { return Math.abs(scene.rowShift.x) + Math.abs(scene.rowShift.y) > 10 }, 30000)
        compare(Math.sign(scene.rowShift.x), data.x)
        compare(Math.sign(scene.rowShift.y), data.y)
        // Plain again, the scene stands in the middle and asks for nothing.
        scene.panelDefinition = sceneDefinition({ edge: data.edge, layout: data.x !== 0 ? "vertical" : "horizontal" })
        tryVerify(function() { return scene.thicknessWanted === 0 })
        compare(scene.rowShift.x, 0)
        compare(scene.rowShift.y, 0)
    }

    function sceneDefinition(overrides) {
        return Object.assign({
            schemaVersion: 2, id: "free-test", edge: "bottom", layout: "horizontal", layoutScale: 1,
            layoutAngle: 0, layoutRadius: 100, layoutRows: 2, layoutPadding: 12, pathSides: 6,
            pathOrientation: "upright", rendererTier: "procedural2d", panelThemeId: "",
            appearance: "glass", color: "#33566d", opacity: 0.9, iconSize: 36, spacing: 6,
            iconShape: "rounded", revealZone: 8, revealHandle: "edge-strip"
        }, overrides || ({}))
    }

    function sceneEntries() {
        const list = []
        for (let k = 0; k < 6; ++k) list.push({ id: "org.example." + k, displayName: "Entry " + k, active: false })
        return list
    }

    function test_panelSceneDrawsTheChosenDecoration() {
        const window = createTemporaryObject(windowComponent, testCase)
        const plain = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 140, panelDefinition: sceneDefinition(), orderedEntries: sceneEntries(),
            entryDelegateContext: { hostKind: "free" } })
        const decorated = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 260, panelDefinition: sceneDefinition({ panelDecoration: "starship-red-core" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "free" } })
        verify(plain && decorated)
        tryVerify(function() {
            return decorated.visualPanel && decorated.visualPanel.objectName === "panel-decoration"
                && decorated.visualPanel.rendererReady
        }, 30000, "the decoration takes the flat surface's place")
        compare(decorated.effectiveRendererTier, "procedural2d")
        // A free panel's decoration faces its own way, and the scene's box
        // grows to hold its end pods.
        compare(decorated.visualPanel.edge, "")
        compare(decorated.visualPanel.iconCentres.length, 6)
        verify(decorated.effectBounds.width > plain.effectBounds.width,
               decorated.effectBounds.width + " > " + plain.effectBounds.width)
        compare(decorated.width, plain.width)
        // Its lights pulse by default; with its animation off they hold still.
        verify(decorated.visualPanel.playing)
        decorated.panelDefinition = sceneDefinition({ panelDecoration: "starship-red-core", panelDecorationAnimation: false })
        tryVerify(function() { return !decorated.visualPanel.playing })
    }

    // A blade of light on an edge panel comes out of its hilt: with none of
    // it out only the hilt is drawn, half out it ends half way, and all out it
    // is drawn as ever.
    function test_aBladeComesOutOfItsHilt_data() {
        return [{ tag: "one", decoration: "plasma-blade-blue" }, { tag: "twin", decoration: "twin-plasma-blade" }]
    }
    function test_aBladeComesOutOfItsHilt(data) {
        const geometry = rowGeometry(7)
        const renderer = made({ decoration: data.decoration, geometry: geometry, edge: "bottom",
                                iconCentres: centresOn(geometry, 7), animated: false })
        tryVerify(function() { return renderer.rendererReady }, 30000, "the decoration is lit")
        const blades = renderer.blades
        compare(blades.length, data.tag === "twin" ? 2 : 1)
        const window = renderer.Window.window
        // Whether the blade is seen `share` of its length from its mouth.
        const lit = function(blade, share) {
            const picture = grabImage(window.contentItem)
            const place = renderer.mapToItem(null, blade.x + blade.dx * blade.length * share, blade.y)
            const colour = picture.pixel(Math.round(place.x), Math.round(place.y))
            return colour.r + colour.g + colour.b > 1.2
        }
        for (const blade of blades) {
            verify(lit(blade, 0.2) && lit(blade, 0.8), "whole")
        }
        renderer.bladesOut = 0
        for (const blade of blades) {
            tryVerify(function() { return !lit(blade, 0.2) && !lit(blade, 0.8) }, 3000, "in its hilt")
        }
        renderer.bladesOut = 0.5
        for (const blade of blades) {
            tryVerify(function() { return lit(blade, 0.2) && !lit(blade, 0.8) }, 3000, "half out")
        }
        renderer.bladesOut = 1
        for (const blade of blades) {
            tryVerify(function() { return lit(blade, 0.2) && lit(blade, 0.8) }, 3000, "out")
        }
    }

    // A hidden edge panel's blade waits in its hilt, comes out when the panel
    // shows itself, and stays out where nothing opens it: with its animation
    // off, with reduced motion, on a free panel, on a look with no hilt.
    function test_aHiddenPanelsBladeOpensAsItShows() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 140, panelDefinition: sceneDefinition({ panelDecoration: "plasma-blade-blue" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "plasma" } })
        verify(scene && scene.bladeOpens)
        compare(scene.bladesOut, 1)
        scene.hiddenAway = true
        compare(scene.bladesOut, 0)
        scene.hiddenAway = false
        compare(scene.bladesOut, 0)
        tryVerify(function() { return scene.bladesOut > 0 && scene.bladesOut < 1 }, 2000, "on its way")
        tryCompare(scene, "bladesOut", 1, 3000)
        // Turned off while the blade is in, it is out at once.
        scene.hiddenAway = true
        compare(scene.bladesOut, 0)
        scene.panelDefinition = sceneDefinition({ panelDecoration: "plasma-blade-blue", panelDecorationAnimation: false })
        compare(scene.bladesOut, 1)
        scene.panelDefinition = sceneDefinition({ panelDecoration: "raptor-hull" })
        verify(!scene.bladeOpens)
        compare(scene.bladesOut, 1)
        const free = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 260, panelDefinition: sceneDefinition({ panelDecoration: "plasma-blade-blue" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "free" }, hiddenAway: true })
        compare(free.bladesOut, 1)
    }

    // An edge panel that rests collapsed in a blade of light rests as its
    // whole hilt, where it stands on the open panel, with no light and no
    // icon out of it; it opens as the light comes out with the icons on it,
    // and closes the way it opened. Nothing is squeezed or cut on the way.
    function test_aRestingBladePanelIsItsWholeHilt_data() {
        return [
            { tag: "edge", look: "plasma-blade-blue", host: "plasma", mechanism: "collapse-horizontal" },
            { tag: "twin", look: "twin-plasma-blade", host: "plasma", mechanism: "collapse-horizontal" },
            { tag: "thickness", look: "plasma-blade-blue", host: "plasma", mechanism: "collapse-vertical" }
        ]
    }

    // A panel that is at rest before its decoration is first made was never
    // open: its light does not run back into the hilt.
    function test_aPanelMadeAtRestShowsNoLight() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 240, y: 140, panelDefinition: sceneDefinition({ panelDecoration: "plasma-blade-blue",
                collapseMechanism: "collapse-horizontal", presentationMode: "collapsed" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "plasma" },
            runtimeState: { presentationState: "collapsed", transitionState: "idle" } })
        verify(scene)
        let least = -1
        scene.bladeCollapsesChanged.connect(function() { Qt.callLater(function() { least = scene.bladesOut }) })
        tryVerify(function() { return scene.bladeCollapses && least >= 0 }, 10000)
        compare(least, 0)
        compare(scene.bladesOut, 0)
    }

    function test_aRestingBladePanelIsItsWholeHilt(data) {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 240, y: 140, panelDefinition: sceneDefinition({ panelDecoration: data.look,
                collapseMechanism: data.mechanism, presentationMode: "collapsed" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: data.host },
            runtimeState: { presentationState: "open", transitionState: "idle" } })
        verify(scene)
        let surface = null
        tryVerify(function() {
            surface = scene.visualPanel
            return surface && surface.objectName === "panel-decoration" && surface.rendererReady
                && surface.blades.length > 0
        }, 10000, "drawn, with a hilt")
        const blades = surface.blades
        compare(blades.length, data.tag === "twin" ? 2 : 1)
        const lit = function(blade, share) {
            const picture = grabImage(window.contentItem)
            const place = surface.mapToItem(null, blade.x + blade.dx * blade.length * share, blade.y)
            const colour = picture.pixel(Math.round(place.x), Math.round(place.y))
            return colour.r + colour.g + colour.b > 1.2
        }
        // The hilt's own pixels, well behind the light's mouth.
        const hiltAt = function() {
            const picture = grabImage(window.contentItem)
            const back = blades.length === 2 ? Math.abs(blades[0].x - blades[1].x) / 2 : 40
            const place = surface.mapToItem(null, blades[0].x - blades[0].dx * back, blades[0].y)
            const seen = []
            for (let across = -12; across <= 12; across += 4)
                seen.push(picture.pixel(Math.round(place.x), Math.round(place.y + across)))
            return seen
        }
        const alike = function(some, others, by) {
            return some.every(function(colour, index) {
                const other = others[index]
                return Math.abs(colour.r - other.r) + Math.abs(colour.g - other.g) + Math.abs(colour.b - other.b) < by
            })
        }
        tryVerify(function() { return lit(blades[0], 0.2) && lit(blades[0], 0.8) }, 5000, "open")
        const hiltOpen = hiltAt()
        const nothing = Qt.color("#1b2333")
        verify(!alike(hiltOpen, hiltOpen.map(function() { return nothing }), 0.1), "the hilt is drawn there")
        const icon = findChild(scene, "panel-entry-2")
        verify(icon && !scene.entryClipActive)

        scene.runtimeState = { presentationState: "collapsed", transitionState: "idle" }
        tryCompare(scene, "bladesOut", 0, 3000)
        for (const blade of blades)
            tryVerify(function() { return !lit(blade, 0.2) && !lit(blade, 0.8) }, 3000, "no light at rest")
        tryVerify(function() { return alike(hiltAt(), hiltOpen, 0.15) }, 3000,
                  "the whole hilt, where it stands on the open panel")
        // Its shadow, cut from the open panel's picture at the light's mouth,
        // ends softly there: just past the mouth it is about as dark as
        // just before it, and it is gone a little further on.
        for (const blade of blades) {
            const darkness = function(picture, along, across) {
                const place = surface.mapToItem(null, blade.x + blade.dx * along, blade.y + across)
                const colour = picture.pixel(Math.round(place.x), Math.round(place.y))
                return nothing.r + nothing.g + nothing.b - colour.r - colour.g - colour.b
            }
            const picture = grabImage(window.contentItem)
            let deepest = 0, across = 0
            for (let down = 10; down <= 40; ++down) {
                if (darkness(picture, -5, down) > deepest && darkness(picture, -5, down) < 0.4) {
                    deepest = darkness(picture, -5, down)
                    across = down
                }
            }
            verify(deepest > 0.05, "the hilt casts a shadow")
            verify(Math.abs(darkness(picture, 1, across) - deepest) < 0.3 * deepest + 0.02,
                   "past the mouth " + darkness(picture, 1, across) + ", before it " + deepest)
            verify(darkness(picture, 40, across) < 0.02, "gone further on")
        }
        const track = scene.motionTracks.surface
        compare([track.scaleX, track.scaleY, track.offsetX, track.offsetY, track.opacity], [1, 1, 0, 0, 1])
        verify(!scene.entryClipActive, "nothing is cut")
        for (let index = 0; index < sceneEntries().length; ++index)
            compare(findChild(scene, "panel-entry-" + index).bladeRide.share, 0, "no icon out of the hilt")

        scene.runtimeState = { presentationState: "open", transitionState: "opening", presentationProgress: 0.1 }
        tryVerify(function() { return scene.bladesOut > 0 && scene.bladesOut < 1 }, 2000, "the light on its way")
        verify(!scene.entryClipActive)
        tryCompare(scene, "bladesOut", 1, 3000)
        compare(icon.bladeRide.share, 1)
        // With reduced motion it is out and in at once.
        scene.runtimeState = { presentationState: "collapsed", transitionState: "idle" }
        tryCompare(scene, "bladesOut", 0, 3000)
        const still = sceneDefinition({ panelDecoration: data.look, collapseMechanism: data.mechanism,
                                        presentationMode: "collapsed", reducedMotion: true })
        scene.panelDefinition = still
        tryVerify(function() { return scene.bladeCollapses }, 5000)
        scene.runtimeState = { presentationState: "open", transitionState: "idle" }
        compare(scene.bladesOut, 1)
        scene.runtimeState = { presentationState: "collapsed", transitionState: "idle" }
        compare(scene.bladesOut, 0)
    }

    // Any other look closes as before: onto what is kept of its own shape.
    function test_aLookWithNoHiltClosesOnItsHandle() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 140, panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull",
                collapseMechanism: "collapse-horizontal", presentationMode: "collapsed" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "plasma" },
            runtimeState: { presentationState: "collapsed", transitionState: "idle" } })
        verify(scene && !scene.bladeCollapses)
        compare(scene.bladesOut, 1)
        verify(scene.entryClipActive)
        verify(scene.motionTracks.surface.scaleX < 0.5)
    }

    // A piece of a decoration for stands drawn flat: lit once, cut to the
    // stand's top - the band past it gone - its lights as bright as the
    // panel's.
    function test_standPieceIsCutToTheStandsTop() {
        const window = createTemporaryObject(windowComponent, testCase)
        const levels = { level: function(group) { return group === "lights" ? 0.4 : 1 } }
        const piece = createTemporaryObject(pieceComponent, window.contentItem, {
            decoration: "collective-hull", kind: "disc", standUnit: 30, halfWidth: 30, levels: levels })
        verify(piece !== null)
        tryVerify(function() { return piece.ready }, 30000, "the piece is lit")
        compare(piece.topOutline.length, 1, "a disc's top is one ring")
        compare(piece.baker.outline.length, 1, "the piece is cut to it")
        compare(piece.level("lights"), 0.4, "its lights follow the panel's")
        verify(piece.baker.layers.indexOf("lights") >= 0, "the hull's lights are on it")
        const view = createTemporaryObject(pieceViewComponent, window.contentItem, { piece: piece })
        verify(view !== null)
        wait(200)
        const image = grabImage(view)
        const magenta = function(c) { return c.r > 0.9 && c.g < 0.1 && c.b > 0.9 }
        const middle = { x: Math.round(-piece.baker.bounds.x), y: Math.round(-piece.baker.bounds.y) }
        verify(!magenta(image.pixel(middle.x, middle.y)), "the top is covered")
        const past = middle.x + Math.round(1.6 * piece.standReach * piece.patternUnit)
        verify(past < image.width)
        verify(magenta(image.pixel(past, middle.y)), "the band past the top is cut away")
        // A shape with no flat top takes no piece.
        piece.kind = "orb"
        compare(piece.topOutline, null)
        tryVerify(function() { return !piece.ready })
    }

    // A flat free panel wearing a decoration: its stands in the panel's look
    // wear a piece of it on their tops, their lights as bright as the
    // panel's, their sides in the decoration's body.
    function test_flatStandsWearThePanelsDecoration() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 60, orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "free" },
            panelDefinition: sceneDefinition({ layout: "circular", layoutRadius: 120, panelDecoration: "collective-hull",
                                               panelDecorationMaterial: "black-and-gold-marble",
                                               pedestalShape: "disc", pedestalMaterial: "panel" }) })
        verify(scene !== null)
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.rendererReady }, 30000)
        verify(scene.pedestalOnPath, "a free panel")
        verify(scene.flatStandsWearDecoration)
        tryVerify(function() { return scene.standPiece !== null && scene.standPiece.ready }, 30000, "the stands' piece is lit")
        const top = findChild(scene, "icon-pedestal-decoration-top")
        verify(top !== null)
        tryVerify(function() { return top.visible }, 5000, "a stand wears it on its top")
        const lights = findChild(top, "icon-pedestal-decoration-lights")
        verify(lights !== null, "with the hull's lights")
        for (let sample = 0; sample < 4; ++sample) {
            wait(250)
            fuzzyCompare(lights.opacity, scene.visualPanel.level("lights"), 1e-6, "as bright as the panel's")
        }
        const layer = findChild(scene, "icon-layer-pedestal")
        verify(layer.wearsPiece)
        compare(layer.textureLook, "picture")
        verify(String(layer.textureSource).indexOf("deco-black-gold-vein") >= 0, String(layer.textureSource))
        // A stand in a look of its own keeps it.
        scene.panelDefinition = sceneDefinition({ layout: "circular", layoutRadius: 120, panelDecoration: "collective-hull",
                                                  pedestalShape: "disc", pedestalMaterial: "neon" })
        tryVerify(function() { return !scene.flatStandsWearDecoration })
        tryVerify(function() { return !findChild(scene, "icon-pedestal-decoration-top").visible })
    }

    function test_flatEdgeStandsWearThePanelsDecoration_data() {
        return [
            { tag: "bottom", edge: "bottom" },
            { tag: "top", edge: "top" },
            { tag: "left", edge: "left" },
            { tag: "bar", edge: "bottom", bar: true }
        ]
    }

    // An edge panel's and a bar's stands in the panel's look wear a piece of
    // its decoration too, as a free panel's do: at the size it was designed
    // at, their lights as bright as the panel's.
    function test_flatEdgeStandsWearThePanelsDecoration(data) {
        const window = createTemporaryObject(windowComponent, testCase)
        const properties = {
            x: 40, y: 60, orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "native" },
            panelDefinition: sceneDefinition({ edge: data.edge, screenEdge: data.edge,
                                               layout: data.edge === "left" ? "vertical" : "horizontal",
                                               panelDecoration: "collective-hull", pedestalShape: "disc",
                                               pedestalMaterial: "panel" }) }
        if (data.bar)
            Object.assign(properties, { surfaceSpanBefore: 40, surfaceSpanAfter: 40, surfaceSpanThickness: 40 })
        else
            properties.panelThickness = 40
        const scene = createTemporaryObject(sceneComponent, window.contentItem, properties)
        verify(scene !== null)
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.rendererReady }, 30000)
        verify(!scene.freeHost)
        compare(scene.inBar, data.bar === true)
        verify(scene.flatStandsWearDecoration)
        tryVerify(function() { return scene.standPiece !== null && scene.standPiece.ready }, 30000, "the stands' piece is lit")
        const top = findChild(scene, "icon-pedestal-decoration-top")
        verify(top !== null)
        tryVerify(function() { return top.visible }, 5000, "a stand wears it on its top")
        verify(findChild(scene, "icon-layer-pedestal").wearsPiece)
        const lights = findChild(top, "icon-pedestal-decoration-lights")
        verify(lights !== null, "with the hull's lights")
        for (let sample = 0; sample < 3; ++sample) {
            wait(250)
            fuzzyCompare(lights.opacity, scene.visualPanel.level("lights"), 1e-6, "as bright as the panel's")
        }
    }

    // The scene tells each entry whether the panel wears a decoration, for
    // the dock's own icons to stand bare.
    function test_entriesAreToldThePanelWearsADecoration() {
        const window = createTemporaryObject(windowComponent, testCase)
        const plain = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 20, panelDefinition: sceneDefinition(), orderedEntries: sceneEntries(),
            entryDelegateContext: { hostKind: "native" }, panelThickness: 60 })
        const decorated = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 200, panelDefinition: sceneDefinition({ panelDecoration: "starship-red-core" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "native" }, panelThickness: 60 })
        tryVerify(function() { return decorated.visualPanel && decorated.visualPanel.rendererReady }, 30000)
        // What the scene gives its entries' delegates: their loader's facts.
        const facts = function(scene) {
            const entry = scene.entryItemAt(0)
            return entry && entry.delegateItem ? entry.delegateItem.parent : null
        }
        tryVerify(function() { return facts(plain) !== null && facts(decorated) !== null })
        compare(facts(plain).scenePanelDecorated, false)
        tryCompare(facts(decorated), "scenePanelDecorated", true)
    }

    function test_iconsStandBareOnADecoration() {
        // The first entry's app is active: on plain glass its icon has a
        // highlight tile; on a decoration it stands bare.
        const window = createTemporaryObject(windowComponent, testCase)
        const entries = sceneEntries()
        entries[0].active = true
        const plain = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 20, panelDefinition: sceneDefinition(), orderedEntries: entries })
        tryVerify(function() { return findChild(plain, "icon-highlight-tile") !== null })
        tryVerify(function() { return findChild(plain, "icon-highlight-tile").visible })
        const decorated = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 200, panelDefinition: sceneDefinition({ panelDecoration: "starship-red-core" }),
            orderedEntries: entries })
        tryVerify(function() { return decorated.visualPanel && decorated.visualPanel.rendererReady }, 30000)
        const tile = findChild(decorated, "icon-highlight-tile")
        verify(tile !== null)
        verify(!tile.visible, "no tile under an icon on a decoration")
        // Nor the tile every icon has where tiles are on, till one is picked.
        verify(findChild(plain, "icon-custom-tile").visible)
        const own = findChild(decorated, "icon-custom-tile")
        verify(own !== null)
        verify(!own.visible, "no tile of its own either")
        decorated.panelDefinition = sceneDefinition({ panelDecoration: "starship-red-core", iconTileMode: "custom" })
        tryVerify(function() {
            const picked = findChild(decorated, "icon-custom-tile")
            return picked !== null && picked.visible
        }, 5000, "a picked tile shows")
    }

    function test_edgePanelDecorationFacesIntoTheScreen() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 140, panelDefinition: sceneDefinition({ panelDecoration: "wizard-arches", edge: "top" }),
            orderedEntries: sceneEntries() })
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.rendererReady }, 30000)
        compare(scene.visualPanel.edge, "top")
        compare(scene.visualPanel.outward.y, 1)
        // The dock widget lays a top panel's row out as a bottom one and
        // says where it really stands.
        scene.panelDefinition = sceneDefinition({ panelDecoration: "wizard-arches", edge: "bottom", screenEdge: "top" })
        tryCompare(scene.visualPanel, "edge", "top")
        compare(scene.visualPanel.outward.y, 1)
    }

    function test_aSegmentedEdgePanelWearsItsDecorationFromItsFirstIconToItsLast_data() {
        return [{ tag: "bottom", edge: "bottom" },
                { tag: "left", edge: "left" },
                { tag: "bottom-empty-last-segment", edge: "bottom", added: true },
                { tag: "bottom-empty-inherited-last-segment", edge: "bottom", added: true, addedInherited: true }]
    }

    // A Plasma-held edge panel split into segments wears its decoration as
    // it does unsegmented, from its first icon's middle to its last's, though
    // its end segments have a padding of their own or hold nothing (as a
    // segment Add segment makes).
    function test_aSegmentedEdgePanelWearsItsDecorationFromItsFirstIconToItsLast(data) {
        const side = data.edge === "left"
        const segments = [
            { id: "main", source: "inherited", order: 0, entryIds: [], background: "inherited",
              corners: "inherited", padding: 4, spacing: -1, presentation: "open", motionProfile: "" },
            { id: "files", source: "custom", order: 1, entryIds: ["org.example.4", "org.example.5"],
              background: "inherited", corners: "inherited", padding: 20, spacing: -1, presentation: "open",
              motionProfile: "" }]
        if (data.added)
            segments.push({ id: "added", source: "custom", order: 2, entryIds: [],
                            background: data.addedInherited ? "inherited" : "solid", color: "#202b36",
                            corners: data.addedInherited ? "inherited" : "rounded", padding: -1, spacing: -1,
                            presentation: "open", motionProfile: "" })
        const items = sceneEntries()
        items[4].segmentId = "files"
        items[5].segmentId = "files"
        const placement = side ? { edge: "left", layout: "vertical", screenEdge: "left" } : {}
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 20, panelThickness: 44, orderedEntries: items,
            panelDefinition: sceneDefinition(Object.assign({ panelDecoration: "raptor-hull", segments: segments },
                                                           placement)) })
        verify(scene)
        verify(scene.segmentedScene)
        tryVerify(function() {
            return scene.visualPanel && scene.visualPanel.objectName === "panel-decoration"
                && scene.visualPanel.rendererReady
        }, 30000, "the decoration is lit")
        verify(scene.visualPanel.visible, "the panel's decoration is drawn")
        // Main: padding 4, four 36 px icons 6 apart; a gap of 6; files:
        // padding 20, two icons. The first icon's middle is 4 + 18 in, the
        // last's 176 + 20 + 18 + 42 (the panel's own padding of 12 gave 30
        // and 264).
        const along = side ? "y" : "x"
        const points = scene.visualPanel.surfacePath.points
        fuzzyCompare(points[0][along], 22, 0.5)
        // An empty segment drawing nothing of its own takes the line to its
        // middle, so no stretch is left bare; an empty Solid one draws its own.
        const runs = scene.segmentLayout.segments
        const end = data.addedInherited ? runs[2][along] + runs[2][side ? "height" : "width"] / 2 : 256
        verify(end >= 256)
        fuzzyCompare(points[points.length - 1][along], end, 0.5)
        compare(scene.visualPanel.iconCentres.length, 6)
        // Unsegmented, it runs from the panel's own padding.
        const plain = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 220, panelThickness: 44, orderedEntries: sceneEntries(),
            panelDefinition: sceneDefinition(Object.assign({ panelDecoration: "raptor-hull" }, placement)) })
        tryVerify(function() {
            return plain.visualPanel && plain.visualPanel.objectName === "panel-decoration"
        }, 30000)
        fuzzyCompare(plain.visualPanel.surfacePath.points[0][along], 30, 0.5)
    }

    function test_aRowOfOneIconWearsItsDecoration_data() {
        return [{ tag: "horizontal", layout: "horizontal", angle: 0, way: 0 },
                { tag: "vertical", layout: "vertical", angle: 0, way: 90 },
                { tag: "diagonal", layout: "diagonal", angle: 0, way: Math.atan2(0.34, 0.78) * 180 / Math.PI },
                { tag: "turned", layout: "horizontal", angle: 30, way: 30 }]
    }

    // One icon alone gives a straight row no length: the decoration is drawn
    // round it all the same, running the way the row does with more icons.
    function test_aRowOfOneIconWearsItsDecoration(data) {
        const geometry = LayoutEngine.metrics(data.layout, 1, 52, 8, 1, 150, 2, 18, false, data.angle, 6)
        const middle = { x: geometry.width / 2, y: geometry.height / 2 }
        const renderer = made({ decoration: "starship-red-core", layout: data.layout, geometry: geometry,
                                layoutAngle: data.angle, iconCentres: [middle], animated: false })
        const points = renderer.surfacePath.points
        const first = points[0], last = points[points.length - 1]
        fuzzyCompare(Math.hypot(last.x - first.x, last.y - first.y), 1, 1e-6)
        fuzzyCompare(Math.atan2(last.y - first.y, last.x - first.x) * 180 / Math.PI, data.way, 1e-3)
        fuzzyCompare((first.x + last.x) / 2, middle.x, 1)
        fuzzyCompare((first.y + last.y) / 2, middle.y, 1)
        tryVerify(function() { return renderer.rendererReady }, 30000, "the decoration is lit: " + renderer.errorReason)
        verify(renderer.baker.bounds.width > 52 && renderer.baker.bounds.height > 52, String(renderer.baker.bounds))
        // More icons keep the way, and a row that has a length keeps its own.
        const longer = LayoutEngine.metrics(data.layout, 4, 52, 8, 1, 150, 2, 18, false, data.angle, 6)
        renderer.geometry = longer
        const row = LayoutEngine.surface(data.layout, longer, data.angle, 6).points
        compare(JSON.stringify(renderer.surfacePath.points), JSON.stringify(row))
        const end = row[row.length - 1]
        fuzzyCompare(Math.atan2(end.y - row[0].y, end.x - row[0].x) * 180 / Math.PI, data.way, 0.5)
    }

    // The same where a segmented edge panel says where the line runs.
    function test_aSegmentedEdgePanelOfOneIconWearsItsDecoration() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 20, panelThickness: 44, orderedEntries: sceneEntries().slice(0, 1),
            panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull", segments: [
                { id: "main", source: "inherited", order: 0, entryIds: [], background: "inherited",
                  corners: "inherited", padding: 4, spacing: -1, presentation: "open", motionProfile: "" }] }) })
        verify(scene && scene.segmentedScene)
        // The first icon's middle: 4 of padding and half of its 36 pixels in.
        fuzzyCompare(scene.segmentedDecorationLine.from.x, 21.5, 0.5)
        fuzzyCompare(scene.segmentedDecorationLine.to.x - scene.segmentedDecorationLine.from.x, 1, 1e-6)
        tryVerify(function() {
            return scene.visualPanel && scene.visualPanel.objectName === "panel-decoration"
                && scene.visualPanel.rendererReady
        }, 30000, "the decoration is lit")
    }

    // A hilt in the middle of the blade stands clear of a segment's only icon,
    // the line running on over it as on the panel unsegmented.
    function test_aHiltStandsClearOfASegmentsOnlyIcon_data() {
        return [{ tag: "one icon", icons: 1 }, { tag: "alone in the last segment", icons: 2 }]
    }

    function test_aHiltStandsClearOfASegmentsOnlyIcon(data) {
        const segment = { source: "inherited", entryIds: [], background: "inherited", corners: "inherited",
                          padding: 4, spacing: -1, presentation: "open", motionProfile: "" }
        const segments = [Object.assign({ id: "main", order: 0 }, segment)]
        const items = sceneEntries().slice(0, data.icons)
        if (data.icons === 2) {
            segments.push(Object.assign({}, segment, { id: "files", source: "custom", order: 1, padding: 20,
                                                       entryIds: ["org.example.1"] }))
            items[1].segmentId = "files"
        }
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 20, panelThickness: 44, orderedEntries: items,
            panelDefinition: sceneDefinition({ panelDecoration: "twin-plasma-blade", panelDecorationAnimation: false,
                                               segments: segments }) })
        verify(scene && scene.segmentedScene && scene.middleHilt)
        const line = scene.segmentedDecorationLine, room = scene.hiltRoomAt(1)
        const icon = scene.entryGeometryAt(data.icons - 1).entryBounds
        const middle = icon.x + icon.width / 2
        fuzzyCompare(line.from.x + line.hiltAt - middle, room / 2, 1)
        fuzzyCompare(line.to.x - middle, room, 1)
        verify(line.from.x + line.hiltAt - scene.hiltHalfLength(icon.width) > icon.x + icon.width, "clear of the icon")
    }

    function test_anEntrySitsInTheLauncherSeat() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 160, panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull", panelDecorationSeat: "org.example.2" }),
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "free" } })
        verify(scene)
        tryVerify(function() { return scene.decorationSeatAvailable }, 5000)
        compare(scene.seatedIndex, 2)
        compare(scene.rowEntryCount, 5)
        // Lit, the seat is known: the seated entry sits in it, at its size,
        // and the row closes up without it.
        tryVerify(function() { return scene.decorationSeat !== null }, 30000)
        const seat = scene.decorationSeat
        const seated = scene.entryGeometryAt(2)
        compare(seated.trackVisibility, 1)
        fuzzyCompare(seated.entryBounds.x + seated.entryBounds.width / 2, seat.x, 0.5)
        fuzzyCompare(seated.entryBounds.y + seated.entryBounds.height / 2, seat.y, 0.5)
        fuzzyCompare(seated.scaleFactor, seat.size / scene.layoutGeometry.iconSize, 0.001)
        const before = scene.entryGeometryAt(1).entryBounds, after = scene.entryGeometryAt(3).entryBounds
        verify(after.x > before.x, "the row runs on past the seated entry's old place")
        compare(scene.decorationIconCentres.length, 5)
        // A decoration without a seat seats nobody.
        scene.panelDefinition = sceneDefinition({ panelDecoration: "starship-red-core", panelDecorationSeat: "org.example.2" })
        tryCompare(scene, "seatedIndex", -1)
        compare(scene.rowEntryCount, 6)
    }

    function test_theSeatOnABar_data() {
        return [{ tag: "dock at the bar's start", before: 20, after: 600 },
                { tag: "dock at the bar's end", before: 600, after: 20 },
                { tag: "side bar", before: 40, after: 300, side: true }]
    }

    // Along a bar the decoration starts before the dock's scene: the seat is
    // where the hull has it, wherever the dock stands, and the dock's row is
    // as long as the icons left in it, starting at the first of them.
    function test_theSeatOnABar(data) {
        failOnWarning(/Binding loop detected/)
        const side = data.side === true, along = side ? "y" : "x"
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "native" }, barVertical: side,
            surfaceSpanBefore: data.before, surfaceSpanAfter: data.after, surfaceSpanThickness: 76,
            panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull", panelDecorationSeat: "org.example.0",
                                               layout: side ? "vertical" : "horizontal", edge: side ? "left" : "bottom",
                                               screenEdge: side ? "left" : "bottom" }) })
        verify(scene && scene.inBar && scene.surfaceSpanned)
        // The dock stands where its first icon does, as a bar places it.
        const place = data.before
        scene[along] = Qt.binding(function() { return place - scene.barGroupsStart })
        scene.surfaceSpanBefore = Qt.binding(function() { return Math.max(0, scene[along]) })
        tryVerify(function() { return scene.decorationSeat !== null }, 30000)
        compare(scene.seatedIndex, 0)
        const middle = function() {
            const seated = scene.entryGeometryAt(0).entryBounds
            return { x: seated.x + seated.width / 2, y: seated.y + seated.height / 2 }
        }
        tryVerify(function() {
            const seat = scene.visualPanel.launcherSeat
            return seat && Math.abs(middle().x - seat.x - scene.surfaceBox.x) < 0.5
                && Math.abs(middle().y - seat.y - scene.surfaceBox.y) < 0.5
        }, 5000, "the seated icon stands in the hull's seat")
        verify(scene.surfaceBox[along] < 0, "the bar starts before the scene")
        // Five icons of 36 px, 6 apart, as large as the hull holds them, though
        // the seat stands off them.
        compare(scene.barGroups.length, 1)
        verify(scene.lookIconFit > 0.7 && scene.lookIconFit < 1, scene.lookIconFit)
        fuzzyCompare(scene.barGroups[0].length, (5 * 36 + 4 * 6) * scene.lookIconFit, 0.01)
        fuzzyCompare(scene.barGroupsStart, scene.entryGeometryAt(1).entryBounds[along], 0.01)
        // Its rectangle is still the seat's, for the pointer.
        fuzzyCompare(scene.entryRects[0].x, scene.entryGeometryAt(0).entryBounds.x, 0.01)
        // Its only icon in the seat, the dock keeps one icon's room.
        scene.orderedEntries = sceneEntries().slice(0, 1)
        tryCompare(scene, "rowEntryCount", 0)
        compare(scene.barGroups[0].length, scene.iconSize)
    }

    // A panel split into segments closes up round the icon in the seat as one
    // without segments does, and the decoration runs to its row's new end.
    function test_aSegmentedPanelKeepsNoPlaceForTheSeatedIcon() {
        const segment = { source: "inherited", entryIds: [], background: "inherited", corners: "inherited",
                          padding: 4, spacing: -1, presentation: "open", motionProfile: "" }
        const items = sceneEntries()
        items[5].segmentId = "files"
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 20, panelThickness: 44, orderedEntries: items,
            panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull", panelDecorationSeat: "org.example.4",
                segments: [Object.assign({ id: "main", order: 0 }, segment),
                           Object.assign({}, segment, { id: "files", source: "custom", order: 1,
                                                        entryIds: ["org.example.5"] })] }) })
        verify(scene && scene.segmentedScene)
        tryCompare(scene, "seatedIndex", 4)
        // Main: padding 4, four 36 px icons 6 apart; a gap of 6; files: one icon.
        const runs = scene.segmentLayout.segments
        compare(runs[0].width, 4 + 4 * 36 + 3 * 6 + 4)
        compare(scene.segmentLayout.geometry.width, runs[0].width + 6 + 4 + 36 + 4)
        // The segment's only icon seated, the segment is as an empty one.
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, { panelDecorationSeat: "org.example.5" })
        tryCompare(scene, "seatedIndex", 5)
        compare(scene.segmentLayout.segments[1].indices.length, 0)
        const last = scene.segmentLayout.segments[1]
        fuzzyCompare(scene.segmentedDecorationLine.to.x, last.x + last.width / 2, 0.5)
        // Its seated icon under the pointer still holds a segment open.
        scene.runtimeState = { hoveredEntry: 5 }
        tryVerify(function() { return scene.segmentSurfaces.itemAt(1).entryHovered }, 1000)
        verify(!scene.segmentSurfaces.itemAt(0).entryHovered)
    }

    // A free row split into segments draws its segments' own strips and no
    // decoration: nobody sits in its seat, no gap is kept for its hilt and
    // the icons have their tiles. A bar in segments wears it.
    // Where a bar's launcher or power button is the head, no icon sits on it:
    // the one put there stands in the row. Elsewhere the head has its seat.
    function test_theSeatIsForAnIconOrAButton_data() {
        return [{ tag: "no buttons", pieces: [], seat: true },
                { tag: "buttons on the head", pieces: [{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }], seat: false },
                { tag: "buttons at the ends", pieces: [{ icon: "start-here-kde", button: false }, { icon: "system-shutdown", button: true }],
                  held: "both", seat: true }]
    }
    function test_theSeatIsForAnIconOrAButton(data) {
        const window = createTemporaryObject(windowComponent, testCase)
        const bar = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 160, orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "native" },
            surfaceSpanBefore: 120, surfaceSpanAfter: 120, surfaceSpanThickness: 60, hiltPieces: JSON.stringify(data.pieces),
            panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull", panelDecorationSeat: "org.example.2",
                                               panelDecorationButtons: data.held || "" }) })
        verify(bar)
        tryVerify(function() { return bar.surfaceItem ? bar.surfaceItem.decorationReady : true }, 30000)
        tryCompare(bar, "decorationSeatAvailable", data.seat, 30000)
        compare(bar.seatedIndex, data.seat ? 2 : -1)
        compare(bar.rowEntryCount, data.seat ? 5 : 6)
        if (data.seat)
            tryVerify(function() { return bar.decorationSeat !== null }, 30000)
        else
            compare(bar.decorationSeat, null)
        tryVerify(function() { return Number(bar.entryGeometryAt(2).trackVisibility) > 0 }, 5000, "it is seen")
    }

    function test_aFreeRowInSegmentsWearsNoDecoration() {
        const segments = [{ id: "main", order: 0, background: "inherited", corners: "inherited", padding: -1,
                            spacing: -1, presentation: "open", motionProfile: "" }]
        const split = segments.concat([Object.assign({}, segments[0], { id: "files", order: 1 })])
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 160, orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "free" },
            panelDefinition: sceneDefinition({ panelDecoration: "raptor-hull", panelDecorationSeat: "org.example.2",
                                               segments: segments }) })
        verify(scene && !scene.segmentedScene)
        tryCompare(scene, "seatedIndex", 2)
        verify(scene.wearsDecoration)
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, { segments: split })
        verify(scene.segmentedScene)
        tryCompare(scene, "seatedIndex", -1)
        verify(!scene.decorationSeatAvailable)
        compare(scene.decorationSeat, null)
        verify(!scene.wearsDecoration, "its icons have their tiles")
        const pitch = scene.entryGeometryAt(3).entryBounds.x - scene.entryGeometryAt(2).entryBounds.x
        fuzzyCompare(pitch, 42, 0.01)
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, { panelDecoration: "twin-plasma-blade" })
        verify(!scene.middleHilt)
        fuzzyCompare(scene.entryGeometryAt(3).entryBounds.x - scene.entryGeometryAt(2).entryBounds.x, pitch, 0.01)
        const bar = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 260, orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "native" },
            surfaceSpanBefore: 40, surfaceSpanAfter: 40, surfaceSpanThickness: 60,
            panelDefinition: sceneDefinition({ panelDecoration: "twin-plasma-blade", segments: split }) })
        verify(bar.segmentedScene && bar.middleHilt && bar.wearsDecoration)
    }

    // An entry in the seat is not in the row that travels: the row's loop is
    // one slot shorter, and what a slot is on screen is measured between two
    // entries of the row, whichever sits in the seat.
    function test_theRowTravelsWithoutTheSeatedEntry() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 40, orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "free" },
            panelDefinition: sceneDefinition({ layout: "ring", spacing: 8, panelDecoration: "raptor-hull",
                                               panelDecorationSeat: "org.example.0" }) })
        verify(scene)
        tryVerify(function() { return scene.decorationSeat !== null }, 30000)
        for (const seated of [0, 1, 4]) {
            scene.panelDefinition = Object.assign({}, scene.panelDefinition, { panelDecorationSeat: "org.example." + seated })
            tryCompare(scene, "seatedIndex", seated)
            const loop = scene.trackWindow.loop
            compare(loop, 5)
            for (let index = 0; index < 6; ++index) {
                const rest = scene.baseEntryGeometryAt(index, 0).entryBounds
                const round = scene.baseEntryGeometryAt(index, loop).entryBounds
                fuzzyCompare(round.x, rest.x, 0.01)
                fuzzyCompare(round.y, rest.y, 0.01)
            }
            fuzzyCompare(scene.travelPitch.degrees, 72, 0.01)
            fuzzyCompare(scene.travelPitch.pixels, 2 * 100 * Math.sin(Math.PI / 5), 0.01)
            const before = scene.wheelTravel
            scene.dragMotion(72)
            fuzzyCompare(scene.wheelTravel - before, 1, 0.001)
        }
    }

    function test_aLightBrightensUnderThePointer() {
        const geometry = rowGeometry(4)
        const renderer = made({ decoration: "starship-red-core", geometry: geometry, animated: false,
                                iconCentres: centresOn(geometry, 4) })
        tryVerify(function() { return renderer.rendererReady }, 30000)
        verify(renderer.lightSpots.length > 2, "the red lenses are known")
        const first = findChild(renderer, "panel-decoration-light-spot-0")
        const second = findChild(renderer, "panel-decoration-light-spot-1")
        verify(first && second)
        compare(first.opacity, 0)
        // Over the first lens it brightens; the others stay as they are.
        const spot = renderer.lightSpots[0]
        const window = renderer.Window.window
        const at = renderer.mapToItem(window.contentItem, Number(spot.x), Number(spot.y))
        mouseMove(window.contentItem, at.x, at.y)
        tryCompare(first, "opacity", 1, 2000)
        verify(first.scale > 1.05, "it swells a little")
        compare(second.opacity, 0)
        // Away from it, it fades back.
        mouseMove(window.contentItem, at.x, at.y + 200)
        tryCompare(first, "opacity", 0, 2000)
    }

    // The twin blade's hilt is drawn where the icons part round it, and left
    // out on a grid, whose icons would stand on it.
    function test_aGridWearsTheTwinBladeWithoutItsHilt() {
        const window = createTemporaryObject(windowComponent, testCase)
        const scene = createTemporaryObject(sceneComponent, window.contentItem, {
            x: 40, y: 40, orderedEntries: sceneEntries(), entryDelegateContext: { hostKind: "free" },
            panelDefinition: sceneDefinition({ layout: "ring", panelDecoration: "twin-plasma-blade",
                                               panelDecorationAnimation: false }) })
        verify(scene)
        tryVerify(function() { return scene.visualPanel && scene.visualPanel.rendererReady }, 30000)
        verify(!scene.visualPanel.baker.decorationData)
        // PanelIconCapacity.cpp counts with the same room.
        fuzzyCompare(scene.hiltRoomAt(1), 4.2 * Math.max(6, scene.iconSize / 1.7) + scene.iconSize
                     + Math.max(4, scene.iconSpacing), 0.01)
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, { layout: "grid" })
        compare(scene.hiltRoomAt(1), 0)
        compare(scene.visualPanel.baker.decorationData.contour.parts.length, 0)
        tryVerify(function() { return scene.visualPanel.rendererReady }, 30000)
        compare(scene.visualPanel.errorReason, "")
    }

    // A large picture is shown plain first and finer once that is made, in its
    // place; a small one is finer at once, and so is one on a fine screen, where
    // no more is made. A loop's frames are all of them plain or all finer, and
    // another look asked for meanwhile has none of the last one's.
    function test_plainFirstThenFiner_data() {
        return [
            { tag: "large", values: { decoration: "wizard-emerald" }, refining: [true, false] },
            { tag: "small", values: { decoration: "wizard-emerald", long: 60, halfWidth: 14 }, refining: [false] },
            { tag: "fine screen", values: { decoration: "wizard-emerald", scale: 2 }, refining: [false] },
            { tag: "loop", values: { decoration: "elven-vine", long: 300, halfWidth: 14, animated: true }, refining: [true, true, false] },
            { tag: "changed", values: { decoration: "wizard-emerald" }, then: "racing-broom", refining: [true, true, false] }
        ]
    }
    function test_plainFirstThenFiner(row) {
        const baker = createTemporaryObject(finerComponent, testCase, row.values)
        if (row.then) {
            tryVerify(function() { return baker.seen.length === 1 }, 30000)
            baker.decoration = row.then
        }
        tryVerify(function() { return baker.seen.length >= row.refining.length && !baker.busy && !baker.refining }, 60000)
        wait(100)
        compare(baker.error, "")
        compare(JSON.stringify(baker.seen.map(function(one) { return one.refining })), JSON.stringify(row.refining))
        const last = baker.seen[baker.seen.length - 1]
        compare(last.frames, last.count)
        verify(row.tag !== "loop" || last.count > 1)
        for (const one of baker.seen) if (one.decoration === last.decoration) compare(one.bounds, last.bounds)
        compare(last.decoration, row.then || row.values.decoration)
    }

    function test_unknownDecorationDrawsNothing() {
        const geometry = rowGeometry(3)
        const renderer = made({ decoration: "no-such-decoration", geometry: geometry,
                                iconCentres: centresOn(geometry, 3) })
        wait(200)
        verify(!renderer.rendererReady)
        compare(renderer.baker.frames, 0)
    }
}
