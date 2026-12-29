import QtQuick
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0

// Material texture survives a common colour tint.
// Sample inside the stroke, away from its edges: antialiasing and shadows
// cannot turn a flat coloured line into a passing textured material.
TestCase {
    id: testCase
    name: "PanelMaterials"
    when: windowShown
    visible: true
    width: 1100
    height: 1100

    Window { id: captureWindow; visible: true; width: 1100; height: 1100; color: "white" }

    readonly property var looks: ["glass", "crystal", "neon", "minimal",
        "plasma", "lime", "floating-glass", "metallic", "futuristic",
        "organic", "platform", "plate", "pedestal", "river", "magma"]

    Component {
        id: sceneComponent
        PanelScene {
            animationProfiles: ({ reducedMotion: true })
            entryDelegateContext: ({hostKind: "free"})
            hostCapabilities: ({rotation: {available: true}})
        }
    }

    SignalSpy { id: paintSpy; signalName: "painted" }

    function sceneFor(look, colour, opacity) {
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, {
            panelDefinition: { layout: "circular", layoutRadius: 300,
                iconSize: 52, appearance: look, color: colour,
                opacity: opacity, rendererTier: "procedural2d" }
        })
        verify(scene)
        verify(scene.width <= captureWindow.width && scene.height <= captureWindow.height,
            "the owner's radius-300 panel must fit without cropping")
        verify(waitForRendering(scene))
        const hasMaterials = scene.visualPanel.materialReady !== undefined
        if (hasMaterials) tryCompare(scene.visualPanel, "materialReady", true)
        const canvas = findChild(scene, "procedural-surface-canvas")
        verify(canvas)
        tryCompare(canvas, "available", true)
        paintSpy.target = canvas
        paintSpy.clear()
        canvas.requestPaint()
        paintSpy.wait(20000)
        captureWindow.update()
        verify(waitForRendering(scene))
        if (hasMaterials) tryVerify(function() {
            captureWindow.update()
            return variance(ringSamples(scene, grabImage(scene.visualPanel))) > 4
        }, 8000, "the worker's textured material must reach the window")
        return scene
    }

    function ringSamples(scene, picture) {
        const surface = scene.visualPanel
        const radius = Number(surface.geometry.radius)
        const values = []
        for (let i = 0; i < 96; ++i) {
            const angle = i * 2 * Math.PI / 96
            // The vertically displaced polished edge crosses the centre of
            // the track close to its left and right extrema. Exclude those
            // crossings so edge highlights cannot masquerade as texture.
            if (Math.abs(Math.sin(angle)) < 0.35) continue
            const x = Math.round(picture.width / 2 + radius * Math.cos(angle))
            const y = Math.round(picture.height / 2 + radius * Math.sin(angle))
            values.push((picture.red(x, y) + picture.green(x, y) + picture.blue(x, y)) / 3)
        }
        return values
    }

    function variance(values) {
        const mean = values.reduce((a, b) => a + b, 0) / values.length
        return values.reduce((a, b) => a + (b - mean) * (b - mean), 0) / values.length
    }

    // A picture the user imported fills the panel's own shape once, scaled
    // to cover it: a red | blue picture shows red round the left of the ring
    // and blue round the right, instead of repeating along the track.
    function test_pictureRepeatsAcrossTheBand() {
        // Settings carry a picture as text, as Arch Dock stores it. The
        // picture (red | blue) repeats at its own proportions, twice as tall
        // as the band is wide, so along the ring's top both colours come
        // and go within a few repeats.
        const picture = String(Qt.resolvedUrl("fixtures/pictures/red-blue.png"))
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, {
            panelDefinition: { layout: "circular", layoutRadius: 300, iconSize: 52,
                appearance: "picture", panelPicture: picture, opacity: 1, rendererTier: "procedural2d" }
        })
        verify(scene)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        compare(String(surface.materialSource), picture)
        tryVerify(function() {
            captureWindow.update()
            const image = grabImage(surface)
            const radius = Number(surface.geometry.radius)
            const y = Math.round(image.height / 2 - radius)
            let reds = 0, blues = 0, changes = 0, last = ""
            for (let x = Math.round(image.width / 2 - 160); x <= Math.round(image.width / 2 + 160); x += 2) {
                const colour = image.red(x, y) > 150 && image.blue(x, y) < 110 ? "red"
                    : image.blue(x, y) > 150 && image.red(x, y) < 110 ? "blue" : ""
                if (colour === "red") ++reds
                if (colour === "blue") ++blues
                if (colour.length && last.length && colour !== last) ++changes
                if (colour.length) last = colour
            }
            return reds > 5 && blues > 5 && changes >= 2
        }, 4000, "the picture repeats along the band: red and blue take turns")
    }

    // On a flat panel the picture's relief is an embossing by its brightness:
    // with Relief depth the painted band differs from the flat picture, and
    // with the dark parts raised it differs again.
    function test_pictureReliefOnAFlatPanel() {
        const picture = String(Qt.resolvedUrl("fixtures/pictures/red-blue.png"))
        const definition = { layout: "circular", layoutRadius: 300, iconSize: 52,
            appearance: "picture", panelPicture: picture, opacity: 1, rendererTier: "procedural2d",
            panelPictureDepth: 0 }
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, { panelDefinition: definition })
        verify(scene)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        compare(surface.pictureDepth, 0)
        const flat = grabImage(surface)
        scene.panelDefinition = Object.assign({}, definition, { panelPictureDepth: 0.8 })
        tryCompare(surface, "pictureDepth", 0.8)
        let raised = null
        tryVerify(function() {
            captureWindow.update()
            raised = grabImage(surface)
            return differs(flat, raised)
        }, 4000, "Relief depth changes the flat picture")
        scene.panelDefinition = Object.assign({}, definition, { panelPictureDepth: 0.8, panelPictureRise: "dark" })
        tryCompare(surface, "pictureRaisesDark", true)
        tryVerify(function() {
            captureWindow.update()
            return differs(raised, grabImage(surface))
        }, 4000, "Raised parts changes the flat picture")
    }

    // Another picture of the same proportions is worn in its own relief at
    // once, and so is the first when it comes back, still in the engine's
    // cache.
    function test_anotherPictureOfTheSameShapeIsWornInRelief() {
        const pictures = ["red-blue", "green-yellow"].map(name =>
            String(Qt.resolvedUrl("fixtures/pictures/" + name + ".png")))
        const definition = { layout: "circular", layoutRadius: 300, iconSize: 52,
            appearance: "picture", panelPicture: pictures[0], opacity: 1, rendererTier: "procedural2d",
            panelPictureDepth: 0.8 }
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, { panelDefinition: definition })
        verify(scene)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        // The left half of the shaded repeat is red in one picture, green in
        // the other.
        const shadedColour = function() {
            const shaded = surface.shadedData
            if (!shaded || !(shaded.width > 8)) return ""
            const at = 4 * (Math.floor(shaded.height / 2) * shaded.width + Math.floor(shaded.width / 4))
            return shaded.data[at + 1] > shaded.data[at] ? "green" : "red"
        }
        tryVerify(function() { return shadedColour() === "red" }, 5000)
        const width = surface.tileWidth
        for (const [picture, colour] of [[pictures[1], "green"], [pictures[0], "red"], [pictures[1], "green"]]) {
            scene.panelDefinition = Object.assign({}, definition, { panelPicture: picture })
            tryCompare(surface, "picture", picture)
            tryVerify(function() { return shadedColour() === colour }, 5000, colour + " in relief")
            compare(surface.tileWidth, width)
        }
    }

    // A picture too narrow for a relief takes the one before it off.
    function test_aNarrowPictureTakesOffTheReliefBefore() {
        const definition = { layout: "circular", layoutRadius: 300, iconSize: 52,
            appearance: "picture", panelPicture: String(Qt.resolvedUrl("fixtures/pictures/red-blue.png")), opacity: 1,
            rendererTier: "procedural2d", panelPictureDepth: 0.8 }
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, { panelDefinition: definition })
        verify(scene)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        tryVerify(function() { return surface.shadedData !== null }, 5000)
        const strip = String(Qt.resolvedUrl("fixtures/pictures/tall-strip.svg"))
        scene.panelDefinition = Object.assign({}, definition, { panelPicture: strip })
        tryCompare(surface, "picture", strip)
        tryVerify(function() { return surface.tileWidth < 3 }, 5000)
        tryVerify(function() { return surface.shadedData === null }, 5000, "the relief before is gone")
    }

    // The halo of a glowing look fades out round the panel: it does not end in
    // a straight line along the panel's box, however strong it is set.
    function test_theLooksGlowFadesOut_data() {
        return [{ tag: "neon, twice as strong", look: "neon", glow: 2, padding: 18 },
                { tag: "plasma, no padding", look: "plasma", glow: 1, padding: 0 },
                { tag: "futuristic, twice as strong", look: "futuristic", glow: 2, padding: 18 }]
    }
    function test_theLooksGlowFadesOut(data) {
        captureWindow.color = "black"
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, { x: 90, y: 90,
            orderedEntries: [0, 1].map(k => ({ id: "e" + k, displayName: "e" + k, iconName: "folder" })),
            panelDefinition: { layout: "horizontal", edge: "free", screenEdge: "free", iconSize: 52, spacing: 60, layoutPadding: data.padding,
                appearance: data.look, opacity: 0.9, glowIntensity: data.glow, rendererTier: "procedural2d" } })
        verify(scene)
        const surface = scene.visualPanel, ground = captureWindow.contentItem
        const middle = surface.mapToItem(ground, surface.width / 2, surface.height / 2)
        // Between the two icons, from above the panel's box down into it.
        let image = null
        const light = y => image.red(middle.x, y) + image.green(middle.x, y) + image.blue(middle.x, y)
        tryVerify(function() {
            captureWindow.update()
            image = grabImage(ground)
            return light(middle.y) > 60 && light(middle.y - surface.height / 2 + 2) > 0
        }, 8000, "the look and its halo are drawn")
        captureWindow.color = "white"
        const top = Math.round(middle.y - surface.height / 2)
        let step = 0
        for (let y = top - 50; y < top + 4; ++y) step = Math.max(step, light(y + 1) - light(y))
        verify(step <= 20, "from one row to the next at most " + step + " of 765")
        // And the window has the room for it.
        verify(-scene.effectBounds.y >= surface.haloRoom, scene.effectBounds.y + " for " + surface.haloRoom)
        // As has the layer a hologram's light and the Panel glow are drawn from.
        const layer = findChild(scene, "procedural-surface-layer") || findChild(scene, "procedural-surface-fallback")
        const from = layer.mapToItem(surface, 0, 0), to = layer.mapToItem(surface, layer.width, layer.height)
        verify(-from.y >= surface.haloRoom && -from.x >= surface.haloRoom, "the layer begins at " + from)
        verify(to.y >= surface.height + surface.haloRoom && to.x >= surface.width + surface.haloRoom, "and ends at " + to)
    }

    function differs(a, b) {
        for (let y = 0; y < a.height; y += 3)
            for (let x = 0; x < a.width; x += 3)
                if (a.red(x, y) !== b.red(x, y) || a.green(x, y) !== b.green(x, y) || a.blue(x, y) !== b.blue(x, y))
                    return true
        return false
    }

    // A flowing look on a flat panel: its texture along the band, and its
    // light sliding along as the phase moves: the river's gleams, the
    // magma's hot streaks.
    function test_flowingLightSlidesAlong_data() {
        return [{ tag: "river", look: "river", flows: "water" },
                { tag: "magma", look: "magma", flows: "lava" }]
    }

    function test_flowingLightSlidesAlong(data) {
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, {
            panelDefinition: { layout: "circular", layoutRadius: 300, iconSize: 52,
                appearance: data.look, opacity: 1, rendererTier: "procedural2d" }
        })
        verify(scene)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        verify(surface.surfaceStyle[data.flows] === true, data.look + " flows")
        verify(surface.surfaceStyle.animated === true, data.look + " moves")
        const gleams = findChild(scene, "procedural-material-energy")
        verify(gleams)
        tryCompare(gleams, "visible", true)
        surface.energyPhase = 0
        gleams.requestPaint()
        verify(waitForRendering(scene))
        const first = grabImage(surface)
        surface.energyPhase = 0.5
        gleams.requestPaint()
        tryVerify(function() {
            captureWindow.update()
            return differs(first, grabImage(surface))
        }, 4000, "the light moves along the band")
    }

    // The moving light runs the whole way round a closed shape, the side from
    // its last corner back to its first with it, in stretches short enough to
    // slide along a side instead of lighting it whole; along an open panel it
    // ends where the panel does.
    function test_movingLightRunsRoundEverySide_data() {
        return ["river", "magma", "plasma", "futuristic"].map(look => ({ tag: look, look: look }))
    }

    function test_movingLightRunsRoundEverySide(data) {
        const sceneOf = function(layout) {
            const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, {
                panelDefinition: { layout: layout, layoutRadius: 300, iconSize: 52,
                    appearance: data.look, opacity: 1, rendererTier: "procedural2d" }
            })
            verify(scene)
            verify(waitForRendering(scene))
            return scene
        }
        for (const layout of ["triangle", "square", "star", "circular", "mobius"]) {
            const scene = sceneOf(layout)
            const surface = scene.visualPanel
            verify(surface.surfacePath.closed)
            const corners = surface.surfacePath.points
            const track = surface.lightTrack()
            const end = track[track.length - 1]
            verify(track.length >= 60, layout + ": in short stretches: " + track.length)
            fuzzyCompare(end.x, corners[0].x, 1e-6, layout + ": back at the first corner")
            fuzzyCompare(end.y, corners[0].y, 1e-6)
            fuzzyCompare(end.at, 1, 1e-9, layout + ": one whole round")
            scene.visible = false
        }
        const arc = sceneOf("arc")
        const open = arc.visualPanel
        verify(!open.surfacePath.closed)
        const line = open.surfacePath.points, run = open.lightTrack()
        fuzzyCompare(run[run.length - 1].x, line[line.length - 1].x, 1e-6, "an open panel's light ends with it")
        fuzzyCompare(run[run.length - 1].y, line[line.length - 1].y, 1e-6)
    }

    // The river's gleam is drawn on the side that closes a square as well.
    function test_gleamShowsOnTheClosingSide() {
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, {
            panelDefinition: { layout: "square", layoutRadius: 300, iconSize: 52,
                appearance: "river", opacity: 1, rendererTier: "procedural2d" }
        })
        verify(scene)
        // The gleams stand still, each at the place its phase gives it.
        scene.animationProfiles = {reducedMotion: true}
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        tryCompare(surface, "materialReady", true)
        tryCompare(surface, "materialAnimationActive", false)
        const gleams = findChild(scene, "procedural-material-energy")
        tryCompare(gleams, "visible", true)
        const corners = surface.surfacePath.points
        compare(corners.length, 4)
        const middle = { x: (corners[3].x + corners[0].x) / 2, y: (corners[3].y + corners[0].y) / 2 }
        const brightness = function() {
            captureWindow.update()
            const picture = grabImage(surface)
            let sum = 0
            for (let dx = -3; dx <= 3; ++dx)
                for (let dy = -3; dy <= 3; ++dy) {
                    const x = Math.round(middle.x) + dx, y = Math.round(middle.y) + dy
                    sum += picture.red(x, y) + picture.green(x, y) + picture.blue(x, y)
                }
            return sum / 147
        }
        // Half-way round no gleam is near the middle of the last side; seven
        // eighths of the way round the first stands on it.
        paintSpy.target = gleams
        const litAt = function(phase) {
            surface.energyPhase = phase
            paintSpy.clear()
            gleams.requestPaint()
            paintSpy.wait(20000)
            captureWindow.update()
            verify(waitForRendering(scene))
            return brightness()
        }
        // (The window is white until the dark water is drawn on it.)
        let plain = 255
        tryVerify(function() { plain = litAt(0.5); return plain < 200 }, 15000, "the water is drawn")
        tryVerify(function() { return litAt(0.875) > plain + 10 }, 15000, "the gleam lights the closing side")
    }

    function test_tintKeepsTexture_data() {
        return looks.map(look => ({ tag: look, look: look }))
    }

    function test_tintKeepsTexture(data) {
        const original = sceneFor(data.look, "", 1)
        const before = grabImage(original.visualPanel)
        before.save("material-" + data.look + "-default.png")
        original.visible = false
        const tinted = sceneFor(data.look, "#668899", 1)
        const picture = grabImage(tinted.visualPanel)
        picture.save("material-" + data.look + "-tinted.png")
        const textureVariance = variance(ringSamples(tinted, picture))
        console.info("MATERIAL " + JSON.stringify({look: data.look, variance: textureVariance}))
        verify(ringSamples(tinted, picture).some(value => value < 245),
            data.look + ": the capture must contain a drawn material")
        verify(textureVariance > 4, data.look + ": a tinted material needs texture inside its track; variance " + textureVariance)
        verify(!before.equals(picture), "colour tints the material")
        tinted.panelDefinition = Object.assign({}, tinted.panelDefinition, { opacity: 0.35 })
        wait(60)
        verify(!grabImage(tinted.visualPanel).equals(picture), "opacity changes what is drawn")
    }

    function test_materialsAreDistinctUnderTheSameTint() {
        const samples = []
        for (const look of looks) {
            const scene = sceneFor(look, "#668899", 1)
            const picture = grabImage(scene.visualPanel)
            picture.save("distinct-" + look + ".png")
            const values = ringSamples(scene, picture)
            verify(variance(values) > 4, look + ": material detail must be drawn before comparison")
            samples.push({look: look, values: values})
            scene.visible = false
        }
        for (let i = 0; i < samples.length; ++i) {
            for (let j = i + 1; j < samples.length; ++j) {
                const delta = samples[i].values.reduce((total, value, index) =>
                    total + Math.abs(value - samples[j].values[index]), 0) / samples[i].values.length
                verify(delta > 1, samples[i].look + " and " + samples[j].look
                    + " need different material detail, mean difference " + delta)
            }
        }
    }

    function test_animationStopsWhenHiddenAndStaticMaterialsStayIdle() {
        const scene = sceneFor("organic", "#668899", 1)
        scene.animationProfiles = {reducedMotion: false}
        const material = scene.visualPanel
        verify(!material.materialAnimationActive)
        const rested = material.energyPhase
        wait(400)
        compare(material.energyPhase, rested)
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, {appearance: "plasma"})
        tryCompare(material, "materialAnimationActive", true)
        tryVerify(function() { return material.energyPhase !== rested })
        scene.visible = false
        tryCompare(material, "materialAnimationActive", false)
        const hidden = material.energyPhase
        wait(400)
        compare(material.energyPhase, hidden)
        scene.visible = true
        tryCompare(material, "materialAnimationActive", true)
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, {opacity: 0})
        tryCompare(material, "materialAnimationActive", false)
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, {opacity: 1})
        tryCompare(material, "materialAnimationActive", true)
        scene.animationProfiles = {reducedMotion: true}
        tryCompare(material, "materialAnimationActive", false)
        const reduced = material.energyPhase
        wait(400)
        compare(material.energyPhase, reduced)
    }

    // The moving light rests while it has nothing to draw: a look whose own
    // glow is 0, its last wave cleared, and Aurora, whose light is all in its
    // curtains. Water and lava have no glow of their own and run on.
    function test_movingLightRestsWhileItDrawsNothing() {
        const scene = createTemporaryObject(sceneComponent, captureWindow.contentItem, {
            panelDefinition: { layout: "circular", layoutRadius: 300, iconSize: 52,
                appearance: "plasma", opacity: 1, rendererTier: "procedural2d" },
            animationProfiles: { reducedMotion: false }
        })
        verify(scene)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        tryCompare(surface, "materialAnimationActive", true)
        const light = findChild(scene, "procedural-material-energy")
        verify(light)
        const lookOf = function(look, glow) {
            scene.panelDefinition = Object.assign({}, scene.panelDefinition, { appearance: look, glowIntensity: glow })
            tryCompare(surface, "appearance", look)
            tryCompare(surface, "glowIntensity", glow)
            verify(surface.materialAnimationActive)
        }
        const moves = function() {
            const phase = surface.energyPhase
            wait(500)
            return surface.energyPhase !== phase
        }
        verify(moves())
        paintSpy.target = light
        paintSpy.clear()
        lookOf("plasma", 0)
        tryVerify(function() { return paintSpy.count > 0 }, 5000, "the last wave is cleared")
        verify(!moves(), "plasma without its glow rests")
        lookOf("plasma", 1)
        verify(moves())
        lookOf("aurora", 1)
        verify(!moves(), "Aurora has no moving light")
        lookOf("lightning", 0)
        surface.lightningFlash = 0
        const seed = surface.lightningSeed
        wait(700)
        compare(surface.lightningFlash, 0)
        compare(surface.lightningSeed, seed)
        for (const look of ["river", "magma"]) {
            lookOf(look, 0)
            verify(moves(), look + " runs on")
        }
    }

    function test_onlyDeclaredSparkleChangesPixels_data() {
        return [{tag: "glass", look: "glass", sparkle: false},
                {tag: "floating-glass", look: "floating-glass", sparkle: false},
                {tag: "crystal", look: "crystal", sparkle: true},
                {tag: "plasma", look: "plasma", sparkle: true}]
    }

    function test_onlyDeclaredSparkleChangesPixels(data) {
        const scene = sceneFor(data.look, "#668899", 1)
        compare(scene.visualPanel.sparkleIntensity, 0)
        compare(Boolean(scene.visualPanel.surfaceStyle.sparkle), data.sparkle)
        const before = grabImage(scene.visualPanel)
        paintSpy.target = findChild(scene, "procedural-surface-canvas")
        paintSpy.clear()
        scene.panelDefinition = Object.assign({}, scene.panelDefinition, {sparkleIntensity: 1})
        tryCompare(scene.visualPanel, "sparkleIntensity", 1)
        paintSpy.wait(20000)
        if (data.sparkle) {
            tryVerify(function() {
                captureWindow.update()
                return !before.equals(grabImage(scene.visualPanel))
            }, 20000, "declared sparkle must reach the drawn window")
        } else {
            wait(200)
            captureWindow.update()
            verify(waitForRendering(scene))
            verify(before.equals(grabImage(scene.visualPanel)))
        }
    }
}
