import QtQuick
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0

// A screen shown larger (Plasma's display scale; run with QT_SCALE_FACTOR=1.5):
// a canvas there has more pixels than its size says, and what is read back
// from one is its whole picture all the same.
TestCase {
    id: testCase
    name: "ScaledScreen"
    when: windowShown

    Window { id: testWindow; visible: true; width: 700; height: 700; color: "white" }

    Component { id: maskComponent; AlphaHitMask {} }
    Component {
        id: panelComponent
        PanelScene {
            animationProfiles: ({ reducedMotion: true })
            entryDelegateContext: ({ hostKind: "free" })
            hostCapabilities: ({ rotation: { available: true } })
        }
    }
    Component { id: iconComponent; IconScene { logicalSize: 96; width: 200; height: 200 } }

    readonly property string pictures: String(Qt.resolvedUrl("fixtures/pictures/"))
    readonly property real ratio: testWindow.devicePixelRatio

    function initTestCase() {
        verify(ratio > 1, "run with QT_SCALE_FACTOR=1.5")
    }

    // A click counts where the picture is solid, right to its far corner.
    function test_aMaskCoversItsWholePicture_data() {
        return [{ tag: "stretched", mode: "stretch", start: 0, end: 0 },
                { tag: "in three parts", mode: "stretch", start: 20, end: 20 },
                { tag: "tiled", mode: "tile", start: 20, end: 20 }]
    }

    function test_aMaskCoversItsWholePicture(data) {
        const mask = createTemporaryObject(maskComponent, testWindow.contentItem, {
            width: 200, height: 100, sourceSize: Qt.size(200, 100), centerMode: data.mode,
            fixedStart: data.start, fixedEnd: data.end, source: pictures + "right-half.svg" })
        verify(mask)
        tryVerify(function() { testWindow.update(); return mask.ready }, 5000, "the mask is read: " + mask.errorReason)
        for (const x of [2, 40, 80, 96])
            for (const y of [2, 50, 98])
                verify(!mask.contains(Qt.point(x, y)), x + "," + y + " is empty")
        for (const x of [104, 120, 160, 198])
            for (const y of [2, 50, 98])
                verify(mask.contains(Qt.point(x, y)), x + "," + y + " is solid")
    }

    function surfaceWearing(picture) {
        const scene = createTemporaryObject(panelComponent, testWindow.contentItem, { panelDefinition: {
            layout: "circular", layoutRadius: 150, iconSize: 40, appearance: "picture",
            panelPicture: pictures + picture, opacity: 1, rendererTier: "procedural2d", panelPictureDepth: 0.8 } })
        verify(scene)
        verify(waitForRendering(scene))
        tryVerify(function() { return scene.visualPanel.shadedData !== null }, 8000, "the picture is shaded")
        return scene.visualPanel
    }

    // The colour of a shaded picture at a share of its width and height.
    function colourAt(shaded, across, down) {
        const at = 4 * (Math.floor(shaded.height * down) * shaded.width + Math.floor(shaded.width * across))
        return shaded.data[at + 3] < 128 ? "none" : shaded.data[at] > shaded.data[at + 2] ? "red" : "blue"
    }

    // A picture in relief is shaded whole: red to its middle, blue beyond.
    function test_aPictureInReliefIsWhole() {
        const surface = surfaceWearing("red-blue.png"), shaded = surface.shadedData
        for (const down of [0.05, 0.5, 0.95]) {
            for (const across of [0.03, 0.25, 0.47])
                compare(colourAt(shaded, across, down), "red", across + "," + down)
            for (const across of [0.53, 0.7, 0.97])
                compare(colourAt(shaded, across, down), "blue", across + "," + down)
        }
        // In the screen's own pixels, as sharp as the picture beside it.
        compare(shaded.width, Math.round(surface.tileWidth * ratio))
        compare(shaded.height, Math.round(surface.tileHeight * ratio))
    }

    // The repeats of a picture lie edge to edge: no line of the panel's own
    // colour between two of them.
    function test_noLineShowsBetweenTwoRepeats_data() {
        const rows = []
        for (const size of [40, 47, 52, 61])
            for (const depth of [0, 0.8])
                rows.push({ tag: size + " px, relief " + depth, size: size, depth: depth })
        return rows
    }

    function test_noLineShowsBetweenTwoRepeats(data) {
        const scene = createTemporaryObject(panelComponent, testWindow.contentItem, { panelDefinition: {
            layout: "circular", layoutRadius: 150, iconSize: data.size, appearance: "picture", color: "#ff0000",
            panelPicture: pictures + "plain-blue.svg", opacity: 1, rendererTier: "procedural2d", panelPictureDepth: data.depth } })
        verify(scene)
        verify(waitForRendering(scene))
        const surface = scene.visualPanel
        if (data.depth > 0)
            tryVerify(function() { return surface.shadedData !== null }, 8000, "the picture is shaded")
        let middle = null, picture = null
        tryVerify(function() {
            testWindow.update()
            wait(50)
            middle = scene.mapToItem(testWindow.contentItem, scene.width / 2, scene.height / 2)
            picture = grabImage(testWindow.contentItem)
            const x = (middle.x + 150) * ratio, y = middle.y * ratio
            return picture.blue(x, y) > 150 && picture.red(x, y) < 60
        }, 5000, "the panel wears the picture")
        let most = 0, read = 0
        for (let turn = 0; turn < 2 * Math.PI; turn += 0.5 / (150 * ratio)) {
            const x = (middle.x + 150 * Math.cos(turn)) * ratio, y = (middle.y + 150 * Math.sin(turn)) * ratio
            most = Math.max(most, picture.red(x, y))
            ++read
        }
        verify(read > 2000)
        verify(most < 60, "the panel's red shows between the blue: " + most)
    }

    // A long thin strip repeats seldom: shaded pixel by pixel at its full
    // length it held the panel up for seconds.
    function test_aThinStripIsShadedAtABoundedSize() {
        const surface = surfaceWearing("wide-strip.svg"), shaded = surface.shadedData
        verify(surface.tileWidth > 8000, "one repeat is long: " + surface.tileWidth)
        verify(shaded.width <= 4097 && shaded.width > 1000, "shaded " + shaded.width + " px wide")
        verify(shaded.height >= 3)
        compare(colourAt(shaded, 0.45, 0.5), "red")
        compare(colourAt(shaded, 0.55, 0.5), "blue")
    }

    // The same slope is as bright at any scale: the relief is worked out for
    // the picture's size on the panel, not for its pixels.
    function test_reliefLooksTheSameAtEveryScale_data() {
        return [{ tag: "sharp", smoothing: 0 }, { tag: "smooth", smoothing: 1 }]
    }

    function test_reliefLooksTheSameAtEveryScale(data) {
        const surface = surfaceWearing("red-blue.png")
        surface.pictureSmoothing = data.smoothing
        const width = 96, height = 24
        const shadedAt = function(scale) {
            const w = width * scale, h = height * scale, pixels = new Uint8ClampedArray(w * h * 4)
            for (let y = 0; y < h; ++y)
                for (let x = 0; x < w; ++x) {
                    const at = 4 * (y * w + x)
                    pixels[at] = pixels[at + 1] = pixels[at + 2]
                        = 110 + 60 * Math.sin((x + 0.5) / scale / width * 4 * Math.PI)
                    pixels[at + 3] = 255
                }
            const shaded = surface.shadeHeights({ getImageData: function() { return { data: pixels, width: w, height: h } } },
                                                w, h, scale)
            return function(x) { return shaded.data[4 * (Math.floor(h / 2) * w + Math.floor((x + 0.5) * scale))] }
        }
        const plain = shadedAt(1), doubled = shadedAt(2)
        let least = 255, most = 0
        for (let x = 8; x < width - 8; ++x) {
            least = Math.min(least, plain(x))
            most = Math.max(most, plain(x))
            verify(Math.abs(plain(x) - doubled(x)) <= 14, "at " + x + ": " + plain(x) + " and " + doubled(x))
        }
        verify(most - least > 60, "there is a relief to compare: " + least + " to " + most)
    }

    // A moving stand's step is painted once and copied from then on: the copy
    // is the stand as it was painted.
    function test_aCopiedStandIsTheStandPainted() {
        const icon = createTemporaryObject(iconComponent, testWindow.contentItem, {
            tileSettings: { pedestalShape: "disc", pedestalColor: "#3a8f5c", pedestalMaterial: "metallic",
                            pedestalAnimation: "sway" } })
        verify(icon)
        verify(icon.pedestalMotionActive)
        const canvas = findChild(icon, "icon-pedestal-canvas")
        tryVerify(function() { return canvas.available && canvas.textureLoaded }, 5000)
        const picture = function() {
            return canvas.getContext("2d").getImageData(0, 0, Math.round(canvas.width * ratio),
                                                        Math.round(canvas.height * ratio)).data
        }
        const solid = function(data) {
            let count = 0
            for (let k = 3; k < data.length; k += 4)
                count += data[k] > 128
            return count
        }
        // A look of its own, so its first picture is painted here.
        paintSpy.target = canvas
        paintSpy.clear()
        icon.tileSettings = { pedestalShape: "disc", pedestalColor: "#3a8f5d", pedestalMaterial: "metallic",
                              pedestalAnimation: "sway" }
        paintSpy.wait(5000)
        const painted = picture()
        verify(solid(painted) > 200, "a stand is drawn")
        paintSpy.clear()
        canvas.requestPaint()
        paintSpy.wait(5000)
        const copied = picture()
        compare(copied.length, painted.length)
        let differing = 0
        for (let k = 0; k < painted.length; ++k)
            differing += Math.abs(painted[k] - copied[k]) > 3
        compare(differing, 0, "pixels that changed when the stand was copied")
    }

    SignalSpy { id: paintSpy; signalName: "painted" }
}
