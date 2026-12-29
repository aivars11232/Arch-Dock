import QtQuick
import QtTest
import org.kde.kirigami as Kirigami
import ArchDock.Rendering 1.0

TestCase {
    id: testCase

    name: "IconScene"
    when: windowShown
    width: 240
    height: 240
    visible: true

    Component {
        id: iconSceneComponent

        IconScene {}
    }

    Component {
        id: pointedItemComponent

        Item {
            property alias pointer: pointer
            HologramPointer { id: pointer }
        }
    }

    // Holograms move fifteen steps a second while the pointer is away from
    // every panel and opening, thirty while it is over one; a panel or an
    // opening that goes while the pointer is over it lets go as well.
    function test_hologramClockCalmerWhileThePointerIsAway() {
        compare(HologramClock.pointedAt, 0)
        compare(HologramClock.ticker.interval, 66, "calmer while the pointer is away")
        HologramClock.pointerEntered()
        compare(HologramClock.ticker.interval, 33, "full rate while it is over a panel")
        HologramClock.pointerLeft()
        HologramClock.pointerLeft()
        compare(HologramClock.pointedAt, 0, "never below nought")

        const item = createTemporaryObject(pointedItemComponent, testCase)
        item.pointer.tell(true)
        compare(HologramClock.pointedAt, 1)
        item.pointer.tell(true)
        compare(HologramClock.pointedAt, 1, "told once")
        item.destroy()
        tryCompare(HologramClock, "pointedAt", 0)
        compare(HologramClock.ticker.interval, 66)
    }

    // The motions that never end (an animated look's flow, the stands' turning)
    // share one clock: calmer while the pointer is away from every panel, each
    // screen frame while it is over one, and at rest while nothing moves.
    function test_endlessMotionsShareOneClock() {
        compare(MotionClock.holders, 0)
        const motion = createTemporaryObject(steadyPhase, testCase, { duration: 400 })
        wait(80)
        compare(motion.phase, 0, "still until it runs")
        motion.running = true
        compare(MotionClock.holders, 1)
        verify(MotionClock.calmer.running && !MotionClock.everyFrame.running)
        let steps = 0, last = motion.phase, turned = 0
        const count = function() { ++steps; turned += (motion.phase - last + 1) % 1; last = motion.phase }
        motion.phaseChanged.connect(count)
        const started = Date.now()
        wait(600)
        const seconds = (Date.now() - started) / 1000
        verify(Math.abs(turned - seconds / 0.4) < 0.25, "one turn each 0.4 s: " + turned + " in " + seconds)
        verify(steps < seconds * 34, "at most thirty steps a second: " + steps)
        motion.phase = 0.5
        fuzzyCompare(motion.beat, 1, 1e-9)
        HologramClock.pointerEntered()
        verify(MotionClock.everyFrame.running && !MotionClock.calmer.running)
        HologramClock.pointerLeft()
        motion.running = false
        compare(MotionClock.holders, 0)
        const rested = motion.phase
        wait(80)
        compare(motion.phase, rested, "it keeps its place while it rests")
        motion.running = true
        motion.destroy()
        tryCompare(MotionClock, "holders", 0)
    }
    Component { id: steadyPhase; SteadyPhase {} }

    // Beside such motions the holograms move on with a step of theirs, so what
    // shows both is drawn once for the two; by themselves again once those
    // rest.
    function test_hologramsStepWithTheEndlessMotions() {
        compare(MotionClock.holders, 0)
        HologramClock.hold()
        verify(HologramClock.ticker.running)
        const motion = createTemporaryObject(steadyPhase, testCase, { duration: 400, running: true })
        verify(!HologramClock.ticker.running, "carried by the motions' clock")
        const times = []
        const count = function() { times.push(HologramClock.time) }
        HologramClock.timeChanged.connect(count)
        const started = Date.now()
        wait(600)
        const seconds = (Date.now() - started) / 1000
        verify(times.length > 3, "they move on: " + times.length)
        verify(times.length < seconds * 18, "no more than fifteen steps a second: " + times.length)
        motion.running = false
        verify(HologramClock.ticker.running)
        const before = times.length
        tryVerify(function() { return times.length > before })
        HologramClock.timeChanged.disconnect(count)
        HologramClock.release()
        verify(!HologramClock.ticker.running)
    }

    // An icon in a window not shown yet, as a dock moving into its window
    // over an edge panel is, with 3D icons on a flat panel.
    Component {
        id: hiddenWindowComponent

        Window {
            property alias scene: hiddenScene
            width: 120
            height: 120
            visible: false

            IconScene {
                id: hiddenScene
                entry: ({ appId: "org.example.app", displayName: "Example",
                          iconName: "application-x-executable", windowCount: 0 })
                logicalSize: 64
                reducedMotion: true
                solidOnFlat: true
                solidDepth: 0.5
                solidRelief: "rounded"
            }
        }
    }

    Component {
        id: maskStatusObserverComponent

        Connections {
            property int errors: 0

            function onStatusChanged() {
                if (target.status === Image.Error)
                    ++errors
            }
        }
    }

    function createScene(properties) {
        const values = {
            entry: {
                appId: "org.example.app",
                displayName: "Example",
                iconName: "application-x-executable",
                windowCount: 2
            },
            logicalSize: 64,
            tileShape: "rounded",
            appearance: "glass",
            showReflection: true,
            showIndicator: true,
            indicatorStyle: ({ mode: "bar", thickness: 4 }),
            reducedMotion: true
        }
        const additions = properties || ({})
        for (const key of Object.keys(additions))
            values[key] = additions[key]
        const scene = createTemporaryObject(
            iconSceneComponent, testCase, values)
        verify(scene !== null)
        wait(0)
        return scene
    }

    // Shaders are only compiled by a real graphics backend, not the
    // software one offscreen tests draw with.
    function shadersCompile(effect) {
        if (GraphicsInfo.api === GraphicsInfo.Software || GraphicsInfo.api === GraphicsInfo.Unknown)
            return true
        return effect.status === ShaderEffect.Compiled
    }

    Component {
        id: otherWindowComponent

        Window {
            width: 160
            height: 160
            visible: true
        }
    }

    // A flat 3D icon's own 3D view never goes along into another window: it
    // goes as the icon leaves its window and is made anew in the new one,
    // wearing the solid and the picture it had (none taken again).
    function test_solidViewMadeAnewInANewWindow() {
        const scene = createScene({ solidOnFlat: true, solidDepth: 0.5, solidRelief: "rounded",
                                    reducedMotion: true })
        const view = findChild(scene, "flat-icon-solid-view")
        verify(view !== null)
        verify(view.active)
        tryVerify(() => view.status !== Loader.Loading, 3000)
        const loaded = view.status === Loader.Ready
        // The test's picture may hold nothing to cut a solid from; whatever
        // the icon has, it keeps.
        tryVerify(() => scene.solidPictureUrl.length > 0, 5000)
        wait(100)
        const picture = scene.solidPictureUrl
        const mesh = scene.solidMesh
        const other = createTemporaryObject(otherWindowComponent, testCase)
        verify(other !== null)
        scene.parent = other.contentItem
        verify(!view.active, "gone as the icon left its window")
        compare(view.item, null)
        tryVerify(() => view.active, 3000, "made anew in the new window")
        if (loaded) {
            tryVerify(() => view.status === Loader.Ready, 3000)
            verify(view.item.Window.window === other)
        }
        compare(scene.solidPictureUrl, picture)
        verify(scene.solidMesh === mesh, "the solid it had")
        // Hidden and shown again, a window keeps its view.
        const kept = view.item
        other.visible = false
        other.visible = true
        wait(50)
        verify(view.active && view.item === kept)
        scene.parent = testCase
    }

    // Some icons of a theme are drawn in the colour scheme's accent colour: in
    // another one the picture its solid wears is taken anew. An icon of a file
    // stays as it is.
    function test_solidFollowsTheAccentColour_data() {
        return [{ tag: "theme's icon", icon: "application-x-executable", follows: true },
                { tag: "file", icon: String(Qt.resolvedUrl("fixtures/pictures/red-blue.png")), follows: false }]
    }
    function test_solidFollowsTheAccentColour(data) {
        const scene = createScene({ solidOnFlat: true, solidDepth: 0.5, solidRelief: "rounded",
                                    entry: { appId: "org.example.app", displayName: "Example", iconName: data.icon } })
        compare(scene.resolvedIconSource, data.icon)
        scene.Kirigami.Theme.inherit = false
        tryVerify(() => scene.solidPictureUrl.length > 0, 5000)
        wait(400)
        const picture = scene.solidPictureUrl
        scene.Kirigami.Theme.highlightColor = "#e03010"
        if (data.follows) {
            tryVerify(() => scene.solidPictureUrl !== picture, 5000, "a picture in the new colour")
        } else {
            wait(500)
            compare(scene.solidPictureUrl, picture)
        }
    }

    // A 3D icon follows the way its picture is laid out: another size on its
    // tile, or another icon size, and its solid and its picture are taken anew.
    // Another place on its tile moves the solid it has, and a hover, which some
    // icon styles answer by scaling the picture, takes nothing anew.
    function test_solidFollowsItsPicturesLayout() {
        const style = styleWith({ states: [{ id: "normal", glyphOpacity: 1, glyphScale: 1 },
                                           { id: "hover", glyphOpacity: 1, glyphScale: 0.8 }] })
        const values = { solidOnFlat: true, solidDepth: 0.5, solidRelief: "rounded", iconStyleDefinition: style,
                         tileSettings: ({ iconTileIconScale: 100 }) }
        const scene = createScene(values)
        tryVerify(() => scene.solidPictureUrl.length > 0, 5000)
        wait(300)
        let picture = scene.solidPictureUrl
        const restingLayout = scene.solidLayout
        scene.hovered = true
        compare(scene.glyphItem.scale, 0.8, "the picture shrinks under the pointer")
        compare(scene.solidLayout, restingLayout, "which is not another layout")
        wait(300)
        compare(scene.solidPictureUrl, picture, "and takes no new picture")
        scene.hovered = false

        // A symbol of one colour turns light on a dark tile and dark on a
        // light one: its picture is taken anew, under another name.
        const onTile = colour => ({ iconTileIconScale: 100, iconTileMode: "custom",
                                    iconTileColor: colour, iconTileOpacity: 1 })
        scene.tileSettings = onTile("#101010")
        wait(400)
        picture = scene.solidPictureUrl
        scene.tileSettings = onTile("#f0f0f0")
        tryVerify(() => scene.solidPictureUrl !== picture, 5000, "a picture in the symbol's other colour")
        scene.tileSettings = { iconTileIconScale: 100 }
        wait(400)
        picture = scene.solidPictureUrl

        // As a slider is dragged: only the last step is taken.
        let taken = 0
        const count = function() { ++taken }
        scene.solidPictureUrlChanged.connect(count)
        for (const share of [90, 80, 70, 60]) {
            scene.tileSettings = ({ iconTileIconScale: share })
            wait(5)
        }
        tryVerify(() => scene.solidPictureUrl !== picture, 5000, "a smaller picture on the tile")
        wait(300)
        compare(taken, 1, "one picture for the whole drag")
        scene.solidPictureUrlChanged.disconnect(count)
        picture = scene.solidPictureUrl
        const layout = scene.solidLayout
        const across = scene.solidSquare.x
        const down = scene.solidSquare.y
        scene.tileSettings = ({ iconTileIconScale: 60, iconTileIconOffsetX: 10 })
        compare(scene.solidLayout, layout, "a picture moved on the tile is the same picture")
        verify(scene.solidSquare.x > across + 0.02, "in another place")
        fuzzyCompare(scene.solidSquare.y, down, 0.001)
        wait(400)
        compare(scene.solidPictureUrl, picture, "which is not taken anew")
        scene.logicalSize = 96
        tryVerify(() => scene.solidPictureUrl !== picture, 5000, "a larger icon")

        // Another icon of the same application, laid out differently, keeps
        // its own picture; laid out the same, it shares it.
        const other = createScene(values)
        tryVerify(() => other.solidPictureUrl.length > 0, 5000)
        wait(300)
        verify(other.solidPictureUrl !== scene.solidPictureUrl, "two layouts, two files")
        scene.tileSettings = values.tileSettings
        scene.logicalSize = 64
        tryVerify(() => scene.solidPictureUrl === other.solidPictureUrl, 5000, "one layout, one file")

        // An icon style that differs only in how large it shows the picture.
        scene.iconStyleDefinition = styleWith({ id: "smaller-style",
                                                states: [{ id: "normal", glyphOpacity: 1, glyphScale: 0.6 }] })
        tryVerify(() => scene.solidPictureUrl !== other.solidPictureUrl, 5000, "another icon style")
    }

    // No picture is taken of an icon being taken apart or not yet whole,
    // and an answer that comes after the icon went is dropped.
    function test_noPictureOfAnIconGoingAway() {
        const scene = createScene({})
        let answers = 0
        const count = function() { ++answers }
        scene.goingAway = true
        scene.grabGlyph(32, count)
        verify(!scene.glyphGrabWaiting, "not even kept for later")
        scene.goingAway = false
        scene.pictureTakingAllowed = false
        scene.grabGlyph(32, count)
        verify(scene.glyphGrabWaiting, "kept until the icon is whole")
        scene.glyphGrabWaiting = false
        scene.pictureTakingAllowed = true
        scene.grabGlyph(32, count)
        // As when the icon goes before its picture comes.
        scene.pictureTakingAllowed = false
        wait(300)
        compare(answers, 0, "an answer after the icon went is dropped")
        scene.pictureTakingAllowed = true
        scene.grabGlyph(32, count)
        tryVerify(() => answers === 1, 3000, "a whole icon in a shown window gets its picture")
    }

    // A 3D icon on a flat panel takes its picture while its window is shown:
    // one asked for in a window not shown yet is taken once it shows, or the
    // icon would keep none and stay empty.
    function test_flatSolidPictureWaitsForItsWindow() {
        const window = createTemporaryObject(hiddenWindowComponent, testCase)
        verify(window !== null)
        const scene = window.scene
        tryVerify(() => scene.glyphGrabWaiting, 3000, "a picture asked for in a hidden window waits")
        compare(scene.solidPictureUrl, "", "no picture taken while hidden")
        window.visible = true
        tryVerify(() => scene.solidPictureUrl.length > 0, 5000, "taken once the window shows")
        verify(!scene.glyphGrabWaiting)
        window.visible = false
    }

    // Drawn in software there is neither 3D nor a shader: whatever effect an
    // icon, its tile or its stand has, the thing itself stays to be seen.
    Component {
        id: darkGround

        Rectangle {
            property alias scene: standing
            width: 160
            height: testCase.height
            color: "black"
            // (A hologram floats up over its stand's place.)
            IconScene { id: standing; anchors.horizontalCenter: parent.horizontalCenter; y: 110 }
        }
    }
    function test_effectsLeaveTheirItemSeenInSoftware_data() {
        const picture = String(Qt.resolvedUrl("fixtures/pictures/red-blue.png"))
        const icon = { iconSource: picture }
        const tile = { tileShape: "rounded", appearance: "glass", iconSource: "" }
        const stand = settings => Object.assign({ pedestalShape: "disc", pedestalMaterial: "neon" }, settings)
        return [
            { tag: "3D icon", values: icon, extra: { solidOnFlat: true, solidDepth: 0.5, solidRelief: "rounded" } },
            { tag: "icon glow", values: icon, extra: { tileSettings: ({ iconGlow: 0.6 }) } },
            { tag: "hologram", values: icon, extra: { tileSettings: ({ hologramIcons: true }) } },
            { tag: "holographic 3D icon", values: icon, extra: { solidOnFlat: true, solidDepth: 0.5, solidRelief: "rounded",
                                                                 tileSettings: ({ hologramIcons: true }) } },
            { tag: "tile glow", values: tile, extra: { tileSettings: ({ iconTileGlow: 0.6 }) } },
            { tag: "stand glow", values: { tileSettings: stand({}), iconSource: "" },
              extra: { tileSettings: stand({ pedestalGlow: 0.6 }) } },
            { tag: "holographic stand", values: { tileSettings: stand({}), iconSource: "" },
              extra: { tileSettings: stand({ hologramPedestals: true }) } }
        ]
    }
    function test_effectsLeaveTheirItemSeenInSoftware(data) {
        if (GraphicsInfo.api !== GraphicsInfo.Software) skip("drawn with its effects here")
        const drawn = function(values) {
            const ground = createTemporaryObject(darkGround, testCase)
            for (const key of Object.keys(values)) ground.scene[key] = values[key]
            if (values.solidOnFlat)
                tryVerify(() => ground.scene.solidPictureUrl.length > 0 && ground.scene.solidMesh !== null, 5000)
            wait(200)
            const image = grabImage(ground), colours = []
            for (let y = 0; y < ground.height; y += 2)
                for (let x = 0; x < 160; x += 2) {
                    const colour = image.pixel(x, y)
                    colours.push([colour.r, colour.g, colour.b])
                }
            ground.destroy()
            return colours
        }
        const usual = Object.assign({ logicalSize: 64, reducedMotion: true, showIndicator: false, showReflection: false,
                                      tileShape: "none", appearance: "none" }, data.values)
        const plain = drawn(usual), withEffect = drawn(Object.assign({}, usual, data.extra))
        let seen = 0, left = 0
        if (data.values.iconSource) {
            // The picture's red and blue, wherever its hologram floats.
            const own = colour => Math.abs(colour[0] - colour[2]) > 0.7
            seen = plain.filter(own).length
            left = withEffect.filter(own).length
        } else plain.forEach(function(colour, index) {
            if (Math.max.apply(null, colour) < 0.08) return
            ++seen
            if (colour.every((part, k) => Math.abs(part - withEffect[index][k]) < 0.2)) ++left
        })
        verify(seen > 200, "something to see: " + seen)
        verify(left > seen * 0.8, left + " of " + seen + " points left")
    }

    function test_hologramIconIsDrawnAsLight() {
        // Icons > Hologram: the icon drawn as light over its projector's
        // light, floating up in it; without the light it stays in its place.
        const scene = createScene({ tileSettings: ({ hologramIcons: true }) })
        const body = findChild(scene, "icon-hologram")
        verify(body !== null && body.visible, "the hologram is drawn")
        const light = findChild(body, "hologram-light")
        verify(light !== null)
        tryVerify(function() { return shadersCompile(light) }, 3000, "its shader loads")
        const beam = findChild(scene, "icon-hologram-beam")
        const opening = findChild(scene, "icon-hologram-opening")
        verify(beam.visible && opening.visible, "with its projector's light and lens")
        tryVerify(function() { return shadersCompile(beam) && shadersCompile(opening) }, 3000)
        compare(beam.glow, 1, "the light glows as it did before its setting")
        compare(opening.glow, 1)
        compare(opening.reach, 0)
        const lensWidth = opening.width * opening.lens
        const roomAtNone = opening.width
        scene.tileSettings = ({ hologramIcons: true, hologramBeamGlow: 0.25, hologramBeamGlowReach: 0.5 })
        wait(0)
        compare(beam.glow, 0.25, "Light glow reaches the light")
        compare(opening.glow, 0.25, "and its lens")
        compare(opening.reach, 0.5, "Light glow reach the light round the lens")
        // The light round the lens gets the room it reaches into, the lens
        // itself staying its size, so the item's edge never cuts it off.
        fuzzyCompare(opening.width, roomAtNone * 1.5, 0.01, "more room as the light reaches further")
        fuzzyCompare(opening.width * opening.lens, lensWidth, 0.01, "the lens keeps its size")
        tryVerify(function() { return shadersCompile(beam) && shadersCompile(opening) }, 3000)
        scene.tileSettings = ({ hologramIcons: true })
        wait(0)
        const visual = findChild(scene, "icon-visual-layer")
        verify(visual.anchors.verticalCenterOffset < 0, "the icon floats up in its light")
        verify(!scene.hologramMoving, "still under reduced motion")
        compare(scene.hologramTime, 0)
        scene.tileSettings = ({ hologramIcons: true, hologramBeam: false })
        wait(0)
        verify(!beam.visible && !opening.visible, "no light, no lens")
        compare(visual.anchors.verticalCenterOffset, 0, "without its light it stays in its place")
        verify(body.visible, "still a hologram")
        scene.tileSettings = ({})
        wait(0)
        verify(!body.visible, "a plain icon again")
    }

    // A hologram rests while its panel cannot be seen - hidden, or covered
    // by windows, as its host tells - and lets go of the shared clock, which
    // stops once nothing holds it.
    function test_hologramRestsWhileItsPanelIsNotSeen() {
        const held = HologramClock.holders
        const scene = createScene({ tileSettings: ({ hologramIcons: true }), reducedMotion: false })
        verify(scene.hologramMoving, "moving while its panel is seen")
        compare(HologramClock.holders, held + 1)
        verify(HologramClock.ticker.running)
        scene.shown = false
        verify(!scene.hologramMoving, "resting while it is not")
        compare(scene.hologramTime, 0)
        compare(HologramClock.holders, held)
        if (held === 0)
            verify(!HologramClock.ticker.running, "the clock stops with nothing holding it")
        scene.shown = true
        verify(scene.hologramMoving, "moving again once it is seen")
        compare(HologramClock.holders, held + 1)
    }

    // So does a stand's motion, which keeps its place: the stand neither
    // jumps as its panel is covered nor as it is seen again.
    function test_standRestsWhileItsPanelIsNotSeen() {
        const held = MotionClock.holders
        const scene = createScene({ tileSettings: ({ pedestalShape: "hexagon", pedestalAnimation: "spin" }),
                                    reducedMotion: false })
        compare(MotionClock.holders, held + 1, "moving while its panel is seen")
        tryVerify(() => scene.pedestalPhase > 0, 3000)
        scene.shown = false
        compare(MotionClock.holders, held, "resting while it is not")
        const rested = scene.pedestalPhase
        verify(scene.pedestalMotionActive && rested > 0, "where it was")
        wait(150)
        compare(scene.pedestalPhase, rested)
        scene.shown = true
        compare(MotionClock.holders, held + 1, "moving again once it is seen")
        tryVerify(() => scene.pedestalPhase > rested, 3000, "from where it was")
    }

    function test_standsTurnAwayFromTheScreenEdge() {
        // An edge panel's stands stand at the screen edge's side, on the
        // panel, the icon floating away from the edge; it stays upright.
        const scene = createScene({ tileSettings: ({ pedestalShape: "plate" }), standsOnPanel: true,
                                    screenEdge: "top" })
        const frame = findChild(scene, "icon-stand-frame")
        const visual = findChild(scene, "icon-visual-layer")
        compare(frame.rotation, 180, "a top panel's stands hang above its icons")
        verify(visual.anchors.verticalCenterOffset > 0, "the icon hangs under its stand")
        compare(visual.rotation, 0, "upright")
        scene.screenEdge = "left"
        wait(0)
        compare(frame.rotation, 90)
        verify(visual.anchors.horizontalCenterOffset > 0, "a left panel's icon lies right of its stand")
        compare(visual.anchors.verticalCenterOffset, 0)
        scene.screenEdge = "right"
        wait(0)
        compare(frame.rotation, -90)
        verify(visual.anchors.horizontalCenterOffset < 0)
        scene.screenEdge = "bottom"
        wait(0)
        compare(frame.rotation, 0)
        verify(visual.anchors.verticalCenterOffset < 0)
        fuzzyCompare(scene.pedestalLayout.standCentre, 0, 0.01, "the stand stands on the panel")
        verify(scene.restingIconRect.y < 0, "the pointer finds the icon where it rests, raised")
    }

    function test_standsFitInsideThePanel() {
        // A stand fits within its edge panel's thickness: made smaller when
        // it would not, kept as made when it does, and on a free panel.
        const scene = createScene({ tileSettings: ({ pedestalShape: "pillar", pedestalSize: 4,
                                                     pedestalViewAngle: 40 }),
                                    standsOnPanel: true, panelThickness: 76 })
        verify(scene.standFit < 1, "a stand too tall for the panel is made smaller")
        verify(scene.pedestalLayout.height <= 76 * 0.86 + 0.5, "it fits inside the panel")
        scene.panelThickness = 1000
        wait(0)
        compare(scene.standFit, 1, "a thick panel keeps it as made")
        scene.panelThickness = 0
        wait(0)
        compare(scene.standFit, 1, "a free panel's stands are as made")
    }

    function test_standLooksKeepTheirColoursAndGlow() {
        // A stand's glow shows only where Panel Studio offers it: on looks
        // that take light round them, the panel's too for Same as the panel;
        // a look in its picture's own colours is not tinted.
        const scene = createScene({ tileSettings: ({ pedestalShape: "disc", pedestalMaterial: "lime",
                                                     pedestalGlow: 0.3 }) })
        const layer = findChild(scene, "icon-layer-pedestal")
        verify(layer !== null && layer.visible)
        compare(layer.glowStrength, 0, "Lime takes no light round it")
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "neon", pedestalGlow: 0.3 })
        wait(0)
        compare(layer.glowStrength, 0.3, "Neon glows")
        verify(!layer.ownColours)
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "river" })
        wait(0)
        verify(layer.ownColours, "River is worn in its own colours")
        scene.appearance = "organic"
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "panel", pedestalGlow: 0.3 })
        wait(0)
        compare(layer.glowStrength, 0, "Same as an Organic panel takes no light round it")
        scene.appearance = "glass"
        wait(0)
        compare(layer.glowStrength, 0.3, "Same as a Glass panel does")
    }

    function test_tileGlowsOnlyRoundATextureThatShines() {
        // The tile's glow shines where Panel Studio offers it, not round a
        // texture that takes no light round it.
        const scene = createScene({ tileSettings: ({ iconTileGlow: 0.5, iconTileTexture: "neon" }) })
        const frame = findChild(scene, "icon-tile-glow")
        verify(frame !== null)
        verify(scene.tileGlowActive && frame.layer.enabled, "a Neon tile glows")
        for (const look of ["organic", "Lime", "pedestal", "river"]) {
            scene.tileSettings = ({ iconTileGlow: 0.5, iconTileTexture: look })
            verify(!scene.tileGlowActive && !frame.layer.enabled, look + " takes no light round it")
        }
        scene.tileSettings = ({ iconTileGlow: 0.5 })
        verify(scene.tileGlowActive, "a plain tile glows")
    }

    // A tile that holds a large icon whole reaches out of the icon's place, and
    // further as it moves. Its glow is drawn from a picture: that holds the
    // whole tile, and leaves it where it stands without a glow.
    function test_aGlowingTileIsHeldWhole() {
        const tile = glow => ({ iconTileMode: "custom", iconTileIconScale: 150, iconTileGlow: glow, iconTileGlowReach: 0 })
        const scene = createScene({ logicalSize: 128, tileShape: "circle", tileSettings: tile(0),
                                    iconSource: String(Qt.resolvedUrl("fixtures/pictures/red-blue.png")) })
        const frame = findChild(scene, "icon-tile-glow"), drawn = findChild(scene, "icon-custom-tile")
        verify(frame !== null && drawn !== null && drawn.visible)
        for (const motion of [{}, { scale: 1.3 }, { scaleX: 1.2, x: 14, y: -9 }]) {
            scene.tileMotion = motion
            scene.tileSettings = tile(0)
            const place = drawn.mapToItem(scene, 0, 0, drawn.width, drawn.height)
            verify(place.x < 0 && place.y < 0, "out of its place: " + place)
            scene.tileSettings = tile(0.5)
            verify(frame.layer.enabled)
            const glowing = drawn.mapToItem(scene, 0, 0, drawn.width, drawn.height)
            for (const part of ["x", "y", "width", "height"]) fuzzyCompare(glowing[part], place[part], 1e-3)
            const held = drawn.mapToItem(frame, 0, 0, drawn.width, drawn.height)
            verify(held.x >= 0 && held.y >= 0 && held.x + held.width <= frame.width && held.y + held.height <= frame.height,
                   JSON.stringify(motion) + ": " + held + " in " + frame.width + " x " + frame.height)
        }
    }

    // A stand that tips or spins is painted whole: every corner of it lies in
    // its canvas, and the stand and what is under it keep their places.
    function test_aTurningStandIsPaintedWhole_data() {
        const rows = []
        for (const shape of ["disc", "ring", "saucer", "halo", "plate", "bowl", "column", "projector", "projector-round"])
            for (const [motion, angle] of [["wobble", 20], ["wobble", 60], ["spin", 20], ["float", 20]])
                rows.push({ tag: shape + " " + motion + " at " + angle, shape: shape, motion: motion, angle: angle })
        return rows
    }
    function test_aTurningStandIsPaintedWhole(data) {
        const settings = motion => ({ pedestalShape: data.shape, pedestalSize: 2, pedestalViewAngle: data.angle,
                                      pedestalAnimation: motion })
        const scene = createScene({ logicalSize: 96, tileSettings: settings("none") })
        const layer = findChild(scene, "icon-layer-pedestal")
        verify(layer !== null && scene.pedestalDrawn)
        const foot = scene.standDrawnBottom, middle = layer.mapToItem(scene, 0, layer.height / 2).y
        scene.tileSettings = settings(data.motion)
        fuzzyCompare(scene.standDrawnBottom, foot, 1e-6)
        fuzzyCompare(layer.mapToItem(scene, 0, layer.height / 2).y, middle, 1e-6)
        let least = Infinity, most = -Infinity
        for (let step = 0; step < 16; ++step) {
            const tip = data.motion === "wobble" ? -10 + step * 20 / 15 : 0
            const spin = data.motion === "wobble" ? 0 : step * Math.PI / 8
            for (const face of layer.project(data.angle + tip, spin))
                for (const corner of face.corners) { least = Math.min(least, corner[1]); most = Math.max(most, corner[1]) }
        }
        verify(least >= 0 && most <= layer.height, least + " to " + most + " in " + layer.height)
    }

    // An icon made larger or moved on its tile lies whole in the layer that a
    // 3D panel, a solid and a hologram take its picture from, in its place.
    function test_anEnlargedIconLiesWholeInItsLayer_data() {
        return [{ tag: "as usual", tile: {}, grows: false },
                { tag: "smaller", tile: { iconTileIconScale: 60 }, grows: false },
                { tag: "at 150 %", tile: { iconTileIconScale: 150 }, grows: true },
                { tag: "moved", tile: { iconTileIconOffsetX: 20, iconTileIconOffsetY: -14 }, grows: true },
                { tag: "at 150 % and moved", tile: { iconTileIconScale: 150, iconTileIconOffsetY: 24 }, grows: true }]
    }
    function test_anEnlargedIconLiesWholeInItsLayer(row) {
        const scene = createScene({ tileSettings: Object.assign({ iconTileMode: "custom", iconTilesEnabled: true }, row.tile) })
        verify(scene.tileRenderingEnabled)
        const frame = scene.solidPictureFrame, layer = scene.glyphLayerItem, glyph = scene.glyphItem
        verify(frame.x > -0.001 && frame.y > -0.001 && frame.x + frame.width < 1.001 && frame.y + frame.height < 1.001,
               "the picture in the layer: " + frame)
        compare(layer.width > scene.logicalSize + 0.01, row.grows)
        compare(layer.height, layer.width)
        fuzzyCompare(frame.width * layer.width, glyph.width * glyph.scale, 0.01)
        // The layer's middle stays the middle of the icon's place, and the
        // picture where its offsets put it.
        const middle = layer.mapToItem(scene.visualLayerItem, layer.width / 2, layer.height / 2)
        fuzzyCompare(middle.x, scene.logicalSize / 2, 0.01)
        fuzzyCompare(middle.y, scene.logicalSize / 2, 0.01)
        const picture = glyph.mapToItem(scene.visualLayerItem, glyph.width / 2, glyph.height / 2)
        fuzzyCompare(picture.x, scene.logicalSize / 2 + (row.tile.iconTileIconOffsetX || 0), 0.01)
        fuzzyCompare(picture.y, scene.logicalSize / 2 + (row.tile.iconTileIconOffsetY || 0), 0.01)
    }

    // The looks whose texture does not meet itself at its edges: a stand
    // wears the middle of it, never four corners of it round its own middle.
    function test_noJoinRunsAcrossAStand_data() {
        return ["metallic", "plate", "glass", "floating-glass"].map(look => ({ tag: look, look: look }))
    }
    function test_noJoinRunsAcrossAStand(row) {
        const look = row.look
        const scene = createScene({ tileSettings: ({ pedestalShape: "disc", pedestalMaterial: look }) })
        const canvas = findChild(scene, "icon-pedestal-canvas")
        tryVerify(() => canvas.textureLoaded, 5000)
        wait(200)
        const wide = Math.floor(canvas.width), high = Math.floor(canvas.height), middle = Math.round(wide / 2)
        const data = canvas.getContext("2d").getImageData(0, 0, wide, high).data
        // How bright the stand's far half is over four pixels from `x` on:
        // the top it shows, clear of the side below it.
        let top = high, bottom = 0
        for (let y = 0; y < high; ++y)
            if (data[(y * wide + middle) * 4 + 3] > 200) {
                top = Math.min(top, y)
                bottom = Math.max(bottom, y)
            }
        const beside = function(x) {
            let sum = 0, count = 0
            for (let y = top + 3; y < (top + bottom) / 2; ++y)
                for (let k = (y * wide + x) * 4; k < (y * wide + x + 4) * 4; k += 4) {
                    sum += data[k] + data[k + 1] + data[k + 2]
                    ++count
                }
            return sum / Math.max(1, count) / 3
        }
        const steps = []
        for (let x = middle - 20; x <= middle + 20; x += 4)
            steps.push(Math.abs(beside(x) - beside(x - 4)))
        const across = steps.splice(5, 1)[0]
        const usual = Math.max(...steps)
        verify(bottom > top && usual < 60, "the stand is seen")
        verify(across <= Math.max(6, usual * 1.5), "across the middle " + across + ", elsewhere at most " + usual)
    }

    function test_chosenColourTintsAStandInItsOwnColours() {
        // River is worn in its own colours until a colour is chosen, which
        // tints it, as a 3D stand is tinted.
        const scene = createScene({ tileSettings: ({ pedestalShape: "disc", pedestalMaterial: "river" }) })
        const canvas = findChild(scene, "icon-pedestal-canvas")
        verify(canvas !== null && canvas.visible)
        // How blue the stand is as painted: its pixels' blue against their
        // red, read from the canvas itself.
        const blueness = function() {
            const data = canvas.getContext("2d").getImageData(0, 0, canvas.width, canvas.height).data
            let red = 0, blue = 0
            for (let k = 0; k < data.length; k += 4) {
                if (data[k + 3] < 128) continue
                red += data[k]
                blue += data[k + 2]
            }
            return blue / Math.max(1, red)
        }
        tryVerify(function() { return canvas.textureLoaded && canvas.available }, 5000, "River's picture loads")
        wait(200)
        const own = blueness()
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "river", pedestalColor: "#ff3020" })
        tryVerify(function() { return canvas.textureLoaded }, 5000)
        wait(200)
        const tinted = blueness()
        verify(tinted < own * 0.5, "a chosen red tints River: blue against red " + own + " -> " + tinted)
    }

    // A stand in the panel's look on a panel wearing a decoration wears the
    // decoration's body on its sides, whatever its Shape, before and without
    // a piece on its top (a dome has no flat top for one); a colour or
    // opacity saved for it does not apply.
    function test_standWearsTheDecorationsBody() {
        const holder = Qt.createQmlObject('import QtQuick; QtObject { property var finish; property bool ready; '
                                          + 'property string kind; property real patternUnit; property var baker; '
                                          + 'function level(group) { return 1 } }', testCase)
        holder.finish = { texture: "deco-black-gold-vein.jpg", tint: "#ffffff", light: "#45ff6a" }
        holder.ready = false
        holder.kind = "dome"
        holder.patternUnit = 20
        const scene = createScene({ tileSettings: ({ pedestalShape: "dome", pedestalMaterial: "panel",
                                                     pedestalColor: "#ff0000", pedestalOpacity: 0.4 }),
                                    standPiece: holder })
        const layer = findChild(scene, "icon-layer-pedestal")
        verify(layer.wearsBody, "its sides wear the body")
        verify(!layer.wearsPiece, "no piece on a top that is not flat")
        compare(layer.textureLook, "picture")
        verify(String(layer.textureSource).indexOf("deco-black-gold-vein.jpg") >= 0)
        compare(layer.tint, "#ffffff", "the body's own tint, not the saved red")
        compare(layer.opacity, 1, "no saved opacity")
        compare(layer.glowTint, "#45ff6a", "a glow in the decoration's light")
        verify(!findChild(scene, "icon-pedestal-decoration-top").visible)
        holder.destroy()
    }

    function test_holographicStand() {
        // Pedestals > Hologram: the stand drawn through the hologram as its
        // layer's effect; with no stand there is nothing to draw so.
        const scene = createScene({ tileSettings: ({ pedestalShape: "hexagon", hologramPedestals: true }) })
        const canvas = findChild(scene, "icon-pedestal-canvas")
        verify(scene.standHologramDrawn)
        verify(canvas.layer.enabled, "the stand is drawn through its hologram")
        scene.tileSettings = ({ hologramPedestals: true })
        wait(0)
        verify(!scene.standHologramDrawn)
    }

    function test_pedestalLayerFollowsThePedestalSettings() {
        // The Pedestals page on a flat panel: no stand by default; Auto is a
        // column, as in 3D, unless the icon style draws its own pedestal;
        // every shape draws a horizontal stand under the icon, centred, and
        // the icon floats above the stand's top, so no part of the stand is
        // behind or over the icon; the icon's input
        // bounds never move.
        const scene = createScene({ tileSettings: ({}) })
        const layer = findChild(scene, "icon-layer-pedestal")
        verify(layer !== null, "the stand has its own layer")
        const visual = findChild(scene, "icon-visual-layer")
        verify(!layer.visible, "a new panel's icons have no stand")
        compare(visual.anchors.verticalCenterOffset, 0)
        scene.tileSettings = ({ pedestalShape: "auto" })
        verify(layer.visible, "Auto draws a column on a flat panel")
        compare(scene.pedestalKind, "column")
        verify(visual.anchors.verticalCenterOffset < 0, "Auto raises the icon above its column")
        scene.tileSettings = ({ pedestalShape: "auto", iconPedestalEnabled: true })
        verify(!layer.visible, "an icon style with its own pedestal keeps it under Auto")
        scene.tileSettings = ({ pedestalShape: "none" })
        verify(!layer.visible)
        compare(visual.anchors.verticalCenterOffset, 0)
        const shapes = ["column", "plate", "disc", "ring", "saucer", "cube", "hexagon", "octagon", "star",
                        "cone", "pyramid", "dome", "orb", "bowl", "pillar", "tiered", "goblet", "hourglass",
                        "crystal", "halo", "projector", "projector-round"]
        for (const shape of shapes) {
            for (const lift of [0, 0.5, 2]) {
                scene.tileSettings = ({ pedestalShape: shape, pedestalLift: lift, pedestalSize: 1.2,
                                        pedestalThickness: 1.5, pedestalMaterial: "organic",
                                        pedestalColor: "#44aa66" })
                wait(0)
                verify(layer.visible, shape + " is drawn")
                verify(layer.width > 0 && layer.height > 0, shape + " has a size")
                verify(visual.anchors.verticalCenterOffset < 0, shape + " raises the icon")
                compare(layer.x + layer.width / 2, scene.width / 2, shape + " is centred under the icon")
                // The stand's top (inside its glow margin) is below the
                // icon's visible foot by the Lift gap.
                const standTop = layer.y + (layer.height - scene.pedestalLayout.height) / 2
                const foot = visual.y + visual.height - scene.logicalSize * 0.07
                verify(standTop > foot, shape + " lift " + lift + " floats the icon above its stand")
                fuzzyCompare(standTop - foot, scene.pedestalLayout.gap, 0.5, shape + " keeps its Lift gap")
            }
        }
        // On a free panel's path the stand stands on the path (the cell's
        // middle) and the icon floats above it.
        scene.pedestalOnPath = true
        scene.tileSettings = ({ pedestalShape: "plate", pedestalLift: 0.3 })
        wait(0)
        const pathStandMiddle = layer.y + layer.height / 2
        fuzzyCompare(pathStandMiddle, scene.height / 2, 1, "the stand's middle is on the path")
        verify(visual.y + visual.height < pathStandMiddle, "the icon is above its stand")
        scene.pedestalOnPath = false
        // A thicker level stand is taller; a bigger one is wider. (A flat
        // panel's stands lie level at their View angle; at 90 they are seen
        // straight from above.)
        scene.tileSettings = ({ pedestalShape: "plate", pedestalFacing: "viewer", pedestalThickness: 1 })
        const thin = scene.pedestalLayout.height
        scene.tileSettings = ({ pedestalShape: "plate", pedestalFacing: "viewer", pedestalThickness: 4 })
        verify(scene.pedestalLayout.height > thin * 1.5, "Thickness makes the stand taller")
        scene.tileSettings = ({ pedestalShape: "plate", pedestalViewAngle: 90 })
        fuzzyCompare(scene.pedestalLayout.height, scene.pedestalLayout.width, 1e-6,
                     "a stand seen straight from above is as tall as it is wide")
        scene.tileSettings = ({ pedestalShape: "plate", pedestalSize: 1 })
        const narrow = scene.pedestalLayout.width
        scene.tileSettings = ({ pedestalShape: "plate", pedestalSize: 3 })
        verify(scene.pedestalLayout.width > narrow * 2.5, "Size makes the stand wider")
        scene.tileSettings = ({ pedestalShape: "plate", pedestalOpacity: 0.4 })
        compare(layer.opacity, 0.4, "the stand takes its opacity")
        compare(scene.logicalInputRegion.width, 64, "the input bounds never follow the stand")
        scene.tileSettings = ({ pedestalShape: "plate", pedestalAnimation: "bob", pedestalAnimationSpeed: 2 })
        verify(!scene.pedestalMotionActive, "reduced motion keeps the stand still")
        scene.reducedMotion = false
        verify(scene.pedestalMotionActive, "a chosen animation moves the stand")
        for (const motion of ["spin", "pulse", "sway", "wobble", "glow", "float"]) {
            scene.tileSettings = ({ pedestalShape: "hexagon", pedestalAnimation: motion })
            verify(scene.pedestalMotionActive, motion + " moves the stand")
        }
        scene.tileSettings = ({ pedestalShape: "plate", pedestalAnimation: "none" })
        verify(!scene.pedestalMotionActive)
    }

    function test_standPictureLook() {
        // A stand whose Look is Picture wears its own picture; without one it
        // is in the panel's look; in the panel's look on a panel that wears
        // a picture, it wears the panel's picture.
        const scene = createScene({ appearance: "neon", tileSettings: ({
            pedestalShape: "disc", pedestalMaterial: "picture", pedestalPicture: "file:///stand.png" }) })
        const layer = findChild(scene, "icon-layer-pedestal")
        verify(layer !== null)
        compare(layer.textureLook, "picture")
        compare(layer.picture, "file:///stand.png")
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "picture" })
        compare(layer.look, "neon")
        compare(layer.textureLook, "neon")
        scene.appearance = "picture"
        scene.tileSettings = ({ pedestalShape: "disc", panelPicture: "file:///panel.png" })
        compare(layer.textureLook, "picture")
        compare(layer.picture, "file:///panel.png")
    }

    function test_standInThePanelsLookWearsItsPalette() {
        // Same as the panel is the panel's look as it is worn, its palette
        // and its background too; one chosen for the stand itself wins, and a
        // stand with a look or a texture of its own takes none of the panel's.
        const scene = createScene({ appearance: "magma", tileSettings: ({
            pedestalShape: "disc", panelLookColour: "ember" }) })
        const layer = findChild(scene, "icon-layer-pedestal")
        verify(layer !== null)
        const wears = function(name) { return String(layer.textureSource).endsWith("/materials/" + name + ".png") }
        verify(wears("magma-ember"), String(layer.textureSource))
        scene.tileSettings = ({ pedestalShape: "disc", panelLookColour: "ember", pedestalLookColour: "original" })
        verify(wears("magma-ember"), String(layer.textureSource))
        scene.tileSettings = ({ pedestalShape: "disc", panelLookColour: "ember", pedestalLookColour: "molten" })
        verify(wears("magma-molten"), String(layer.textureSource))
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "picture", panelLookColour: "ember" })
        verify(wears("magma-ember"), "Picture without a picture is the panel's look")
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "magma", panelLookColour: "ember" })
        verify(wears("magma"), String(layer.textureSource))
        scene.tileSettings = ({ pedestalShape: "disc", pedestalTexture: "magma", panelLookColour: "ember" })
        verify(wears("magma"), String(layer.textureSource))
        scene.tileSettings = ({ pedestalShape: "disc", panelLookColour: "original" })
        verify(wears("magma"), String(layer.textureSource))
        scene.tileSettings = ({ pedestalShape: "projector", panelLookColour: "chameleon" })
        verify(wears("metallic"), "a projector keeps its own finish")

        scene.appearance = "lightning"
        scene.tileSettings = ({ pedestalShape: "disc", panelLookBackground: 0.9 })
        compare(layer.lightningBackground, 0.9)
        scene.tileSettings = ({ pedestalShape: "disc", panelLookBackground: 0.9, pedestalLookBackground: 0.2 })
        compare(layer.lightningBackground, 0.2)
        scene.tileSettings = ({ pedestalShape: "disc", pedestalMaterial: "lightning", panelLookBackground: 0.9 })
        compare(layer.lightningBackground, 0.5)
    }

    function test_namedLayersAndSlots() {
        const scene = createScene({
            running: true,
            badgeText: "3",
            progress: 0.5
        })

        compare(scene.rearLayerItem.objectName, "icon-layer-rear")
        compare(scene.baseLayerItem.objectName, "icon-layer-base")
        compare(scene.glyphLayerItem.objectName, "icon-layer-glyph")
        compare(scene.frontLayerItem.objectName, "icon-layer-front")
        compare(scene.indicatorItem.objectName, "running-indicator")
        compare(scene.statusLayerItem.objectName, "icon-layer-status")
        compare(scene.indicatorItem.mode, "bar")
        compare(scene.indicatorItem.resolvedThickness, 4)
        compare(scene.badgeText, "3")
        compare(scene.progress, 0.5)
        compare(scene.badgeSlotActive, true)
        compare(scene.progressSlotActive, true)
        verify(scene.badgeItem !== null)
        verify(scene.progressItem !== null)
    }

    // The icon's picture layer, which its solid and its hologram are made
    // from, holds the picture once: a flat icon is mirrored nowhere, whatever
    // Reflections says.
    function test_flatIconHoldsItsPictureOnce() {
        for (const reflection of [true, false]) {
            const scene = createScene({ showReflection: reflection })
            const layers = scene.glyphLayerItem.children
            let pictures = 0
            for (let index = 0; index < layers.length; ++index) {
                if (layers[index].source !== undefined)
                    ++pictures
            }
            compare(pictures, 1, "the icon's picture alone, Reflections " + reflection)
        }
    }

    function test_explicitVisualStates() {
        const scene = createScene()
        compare(scene.visualState, "normal")

        scene.running = true
        compare(scene.visualState, "running")
        scene.minimized = true
        compare(scene.visualState, "minimized")
        scene.launching = true
        compare(scene.visualState, "launching")
        scene.launching = false
        scene.active = true
        compare(scene.visualState, "active")
        scene.hovered = true
        compare(scene.visualState, "hover")
        scene.pressed = true
        compare(scene.visualState, "pressed")
        scene.urgent = true
        compare(scene.visualState, "urgent")
        scene.dropTarget = true
        compare(scene.visualState, "drop")
        scene.editMode = true
        compare(scene.visualState, "edit")
        scene.editMode = false
        scene.disabled = true
        compare(scene.visualState, "disabled")
    }

    function test_invalidStyleFallsBackWithoutReplacingTheGlyph() {
        const scene = createScene({
            iconStyleDefinition: ({
                format: "org.archdock.icon-style",
                version: 1,
                id: "invalid-style",
                valid: false,
                loadable: false,
                states: []
            })
        })

        compare(scene.resolvedIconStyle.valid, false)
        compare(scene.resolvedIconStyle.styleId, "plain-original")
        compare(scene.resolvedIconStyle.fallbackApplied, true)
        compare(scene.resolvedIconStyle.replacementApplied, false)
        compare(scene.resolvedIconSource, "application-x-executable")
        compare(scene.styledLayersActive, false)
    }

    function test_visualScaleDoesNotChangeLogicalBounds() {
        const scene = createScene()
        const logicalBounds = JSON.stringify(scene.logicalInputRegion)
        compare(scene.width, 64)
        compare(scene.height, 64)

        scene.visualScale = 1.75
        scene.hovered = true
        scene.pressed = true
        wait(0)

        compare(scene.width, 64)
        compare(scene.height, 64)
        compare(JSON.stringify(scene.logicalInputRegion), logicalBounds)
        compare(scene.visualLayerItem.scale, 1.75)
    }

    function styleWith(overrides) {
        const definition = {
            format: "org.archdock.icon-style",
            version: 1,
            id: "treatment-style",
            valid: true,
            loadable: true,
            glyphPolicy: { mode: "original", compatibleOnly: true },
            layers: { rear: [], base: [], front: [] },
            assetPaths: ({}),
            states: [{ id: "normal", glyphOpacity: 1, glyphScale: 1 }]
        }
        const additions = overrides || ({})
        for (const key of Object.keys(additions))
            definition[key] = additions[key]
        return definition
    }

    function test_plainFallbackAppliesPerStateGlyphStyling() {
        // Without a style the glyph still has to read as disabled/minimized.
        const disabledScene = createScene({ disabled: true })
        compare(disabledScene.styleGlyphTreatmentActive, false)
        compare(disabledScene.visualState, "disabled")
        compare(disabledScene.glyphItem.opacity, 0.4)

        const minimizedScene = createScene({ minimized: true })
        compare(minimizedScene.visualState, "minimized")
        compare(minimizedScene.glyphItem.opacity, 0.68)

        const normalScene = createScene()
        compare(normalScene.glyphItem.opacity, 1)
    }

    function test_tintIsNotAppliedToIncompatibleGlyph() {
        // A colorful application icon must never be silently recolored.
        const scene = createScene({
            iconStyleDefinition: styleWith({
                glyphPolicy: {
                    mode: "tinted", tint: "#ff0000", compatibleOnly: true
                }
            })
        })

        compare(scene.resolvedIconStyle.glyphPolicy, "tinted")
        compare(scene.glyphTreatment, "original")
        compare(scene.resolvedIconStyle.glyphTreatmentReason,
                "glyph-not-compatible")
        compare(scene.glyphIsMask, false)
        compare(scene.glyphItem.layer.enabled, false)
        compare(scene.resolvedIconSource, "application-x-executable")
    }

    function test_tintAppliesOnlyToACompatibleGlyph() {
        const scene = createScene({
            entry: {
                appId: "org.example.app",
                iconName: "example-symbolic"
            },
            iconStyleDefinition: styleWith({
                glyphPolicy: {
                    mode: "tinted", tint: "#ff0000", compatibleOnly: true
                }
            })
        })

        compare(scene.resolvedIconStyle.glyphCompatible, true)
        compare(scene.glyphTreatment, "tinted")
        compare(scene.glyphTint, "#ff0000")
        compare(scene.glyphItem.layer.enabled, true)
    }

    function test_monochromeUsesTheNativeMaskPath() {
        const scene = createScene({
            entry: {
                appId: "org.example.app",
                iconName: "application-x-executable",
                glyphCompatible: true
            },
            iconStyleDefinition: styleWith({
                glyphPolicy: {
                    mode: "monochrome", tint: "#00ff00", compatibleOnly: true
                }
            })
        })

        compare(scene.glyphTreatment, "monochrome")
        compare(scene.glyphIsMask, true)
        compare(scene.glyphItem.isMask, true)
        compare(scene.glyphItem.color.toString(), "#00ff00")
        // Monochrome uses Kirigami's own mask path, not a MultiEffect.
        compare(scene.glyphItem.layer.enabled, false)
    }

    function test_mappedReplacementRequiresAnApplicationMapping() {
        const scene = createScene({
            iconStyleDefinition: styleWith({
                glyphPolicy: { mode: "mapped-replacement" },
                mappedReplacements: ({ "org.other.app": "other.svg" }),
                assetPaths: ({ "other.svg": "file:///tmp/other.svg" })
            })
        })

        compare(scene.glyphTreatment, "original")
        compare(scene.resolvedIconStyle.replacementApplied, false)
        compare(scene.resolvedIconStyle.glyphTreatmentReason,
                "no-application-mapping")
        compare(scene.resolvedIconSource, "application-x-executable")
    }

    function test_failedStyleAssetCollapsesToTheSafeOriginalGlyph() {
        const scene = createScene({
            iconStyleDefinition: styleWith({
                glyphPolicy: {
                    mode: "monochrome", tint: "#00ff00", compatibleOnly: false
                },
                layers: {
                    rear: [],
                    base: [{
                        id: "broken-base",
                        kind: "asset",
                        asset: "missing.png",
                        opacity: 1
                    }],
                    front: []
                },
                assetPaths: ({
                    "missing.png":
                        "file:///nonexistent/archdock-missing-asset.png"
                })
            })
        })

        tryVerify(function() { return scene.styleAssetsFailed }, 3000)
        // The whole treatment collapses, not just the failed layer.
        compare(scene.styledLayersActive, false)
        compare(scene.styleGlyphTreatmentActive, false)
        compare(scene.glyphTreatment, "original")
        compare(scene.glyphIsMask, false)
        compare(scene.glyphItem.isMask, false)
        compare(scene.resolvedIconSource, "application-x-executable")
    }

    function maskedStyle(source) {
        return styleWith({
            layers: {
                base: [{
                    id: "mask-test-base", kind: "procedural",
                    shape: "rounded-rect", color: "#334155"
                }],
                mask: { id: "mask-test", kind: "asset", asset: "mask.svg" }
            },
            assetPaths: ({ "mask.svg": source })
        })
    }

    function verifyMaskFallback(scene) {
        compare(scene.styleAssetsFailed, true)
        compare(scene.styledLayersActive, false)
        compare(scene.styleGlyphTreatmentActive, false)
        compare(scene.glyphTreatment, "original")
        compare(scene.glyphIsMask, false)
        compare(scene.glyphItem.isMask, false)
        compare(scene.resolvedIconSource, "application-x-executable")
        compare(scene.glyphItem.source.toString(), "application-x-executable")
        verify(scene.glyphItem.visible)
        compare(scene.baseLayerItem.layer.enabled, false)
    }

    function test_maskFailureFollowsCurrentSource_data() {
        return [
            { tag: "missing-mask", source: Qt.resolvedUrl(
                "fixtures/icon-style-v1/assets/missing-mask.svg").toString() },
            { tag: "invalid-mask", source: Qt.resolvedUrl(
                "fixtures/icon-style-v1/assets/corrupt.svg").toString() }
        ]
    }

    function test_maskFailureFollowsCurrentSource(data) {
        // Keep this exact scene and Image alive through every style change.
        const scene = createScene()
        const mask = findChild(scene, "icon-style-mask-source")
        verify(mask !== null)
        const observer = createTemporaryObject(maskStatusObserverComponent,
                                               testCase, { target: mask })
        verify(observer !== null)
        const broken = maskedStyle(data.source)
        const validSource = Qt.resolvedUrl(
            "fixtures/icon-style-v1/assets/base.svg").toString()

        scene.iconStyleDefinition = broken
        tryCompare(observer, "errors", 1)
        tryCompare(mask, "status", Image.Error)
        tryCompare(scene, "styleAssetsFailed", true)
        verifyMaskFallback(scene)

        scene.iconStyleDefinition = maskedStyle(validSource)
        tryCompare(mask, "status", Image.Ready)
        compare(mask.source.toString(), validSource)
        compare(scene.styleAssetsFailed, false)
        compare(scene.styledLayersActive, true)
        compare(scene.baseLayerItem.layer.enabled, true)
        compare(scene.resolvedIconSource, "application-x-executable")
        compare(scene.glyphItem.source.toString(), "application-x-executable")

        scene.iconStyleDefinition = broken
        tryCompare(observer, "errors", 2)
        tryCompare(mask, "status", Image.Error)
        verifyMaskFallback(scene)

        scene.iconStyleDefinition = styleWith({ id: "plain-original" })
        tryCompare(mask, "status", Image.Null)
        compare(mask.source.toString(), "")
        compare(scene.styleAssetsFailed, false)
        compare(scene.styledLayersActive, false)
        compare(scene.glyphTreatment, "original")
        compare(scene.glyphItem.source.toString(), "application-x-executable")
        verify(scene.glyphItem.visible)
        compare(scene.baseLayerItem.layer.enabled, false)

        scene.iconStyleDefinition = maskedStyle(validSource)
        tryCompare(mask, "status", Image.Ready)
        compare(scene.styleAssetsFailed, false)
        compare(scene.styledLayersActive, true)
        compare(scene.baseLayerItem.layer.enabled, true)
    }

    // The running mark sits at the screen edge, as Plasma's task manager has
    // it: under the icon on a bottom panel, over it on a top one, at its left
    // or right on a side one.
    // The same icon moved to the other edge (a panel moved there while the
    // application runs) keeps its mark's size: it moves, never stretches.
    function test_runningMarkSitsAtTheScreenEdge() {
        for (const pair of [["bottom", "top"], ["left", "right"]]) {
            const vertical = pair[0] === "left"
            const scene = createScene({ running: true, vertical: vertical, screenEdge: pair[0] })
            tryVerify(function() { return scene.indicatorItem && scene.indicatorItem.visible })
            const mark = scene.indicatorItem
            const size = { width: mark.width, height: mark.height }
            const at = {}
            for (const edge of [pair[0], pair[1], pair[0], pair[1]]) {
                scene.screenEdge = edge
                wait(0)
                const place = mark.mapToItem(scene, 0, 0)
                at[edge] = { x: place.x, y: place.y }
                compare(mark.width, size.width, edge + ": the mark keeps its width")
                compare(mark.height, size.height, edge + ": the mark keeps its height")
            }
            if (vertical)
                verify(at.right.x > at.left.x, "at the icon's right on a right panel: " + JSON.stringify(at))
            else
                verify(at.top.y < at.bottom.y, "over the icon on a top panel: " + JSON.stringify(at))
        }
    }

    function test_indicatorStyleAndStateAreSharedInputs() {
        const scene = createScene({
            vertical: true,
            active: true,
            running: true,
            urgent: true,
            windowCount: 4,
            indicatorStyle: ({
                mode: "dot",
                activeColor: "#112233",
                urgentColor: "#ff3344",
                thickness: 5,
                length: 14,
                pulse: false
            })
        })

        compare(scene.indicatorItem.vertical, true)
        compare(scene.indicatorItem.active, true)
        compare(scene.indicatorItem.urgent, true)
        compare(scene.indicatorItem.windowCount, 4)
        compare(scene.indicatorItem.mode, "dot")
        compare(scene.indicatorItem.resolvedThickness, 5)
        compare(scene.indicatorItem.resolvedLength, 14)
        compare(scene.indicatorItem.pulseEnabled, false)
        compare(scene.indicatorItem.indicatorColor.toString(), "#ff3344")
    }

    // The pulse of an application asking for attention rests where nobody
    // sees it: on a covered or hidden panel, and with the marks switched off.
    function test_attentionPulseRestsWhileItIsNotSeen() {
        const scene = createScene({ running: true, urgent: true, reducedMotion: false })
        const mark = scene.indicatorItem
        verify(mark.visible && mark.pulseEnabled)
        const rests = function(what) {
            const from = mark.opacity
            for (let look = 0; look < 6; ++look) {
                wait(50)
                compare(mark.opacity, from, what)
            }
        }
        const pulses = function(what) {
            const from = mark.opacity
            tryVerify(() => mark.opacity !== from, 2000, what)
        }
        pulses("it pulses while its panel is seen")
        scene.shown = false
        rests("at rest while the panel is not seen")
        scene.shown = true
        pulses("again once it is")
        scene.showIndicator = false
        rests("at rest with the marks switched off")
        scene.showIndicator = true
        pulses("again once they are on")
        // All animations turned off while it is half faded: whole at once.
        tryVerify(() => mark.opacity < 0.7, 2000)
        scene.reducedMotion = true
        compare(mark.opacity, 1)
        rests("and it stays so")
    }

    // The mark grows with its application's windows, no longer than the icon's
    // picture is wide.
    function test_runningMarkStaysUnderItsIcon() {
        for (const vertical of [false, true]) {
            const scene = createScene({ running: true, vertical: vertical, windowCount: 3 })
            const mark = scene.indicatorItem
            const length = function() { return vertical ? mark.height : mark.width }
            compare(length(), 12, "three windows")
            scene.windowCount = 5
            compare(length(), 20, "five windows, a longer mark")
            scene.windowCount = 40
            fuzzyCompare(length(), scene.logicalSize * 0.72, 1e-6, "forty windows, inside the icon")
        }
    }

    // How far an icon reaches from its middle at rest, as an edge panel that
    // holds its icons whole grows them by: its tile with the tile's own
    // options, none of its motion.
    function test_restReachIsTheTileAtRest() {
        const rounded = createScene({ logicalSize: 62 })
        fuzzyCompare(rounded.restReach, 31, 0.001)
        const circle = createScene({ logicalSize: 62, tileShape: "circle" })
        verify(circle.restReach > 32 && circle.restReach < 31 * 1.5,
               "a round tile holds its picture whole: " + circle.restReach)
        const larger = createScene({ logicalSize: 62, tileShape: "circle",
                                     tileSettings: ({ iconTileIconScale: 150 }) })
        verify(larger.restReach > circle.restReach,
               "a larger picture on its tile: " + larger.restReach + " against " + circle.restReach)
        // A turning picture grows the tile as drawn, not the tile at rest.
        const turning = createScene({ logicalSize: 62, tileShape: "circle" })
        const still = turning.restReach, resting = turning.restingReach
        turning.glyphMotion = ({ rotateZ: 45 })
        wait(0)
        fuzzyCompare(turning.restReach, still, 0.001)
        verify(turning.restingReach > resting, "turned, the picture needs more of its tile")
    }
}
