import QtQuick
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0
import "../qml/runtime/SettingsEditorModel.js" as EditorModel

TestCase {
    id: testCase
    name: "IconTiles"
    when: windowShown
    visible: true
    width: 520
    height: 320
    Window { id: captureWindow; visible: true; width: 520; height: 320; color: "white" }

    Component { id: tileComponent; IconTile { width: 100; height: 100 } }
    Component { id: iconComponent; IconScene { logicalSize: 100; reducedMotion: true; iconSource: "folder" } }
    Component { id: panelComponent; PanelScene {} }
    Component {
        id: previewComponent
        LivePanelPreview {
            width: 420; height: 180
            previewMode: "horizontal"
            hostCapabilities: ({rendererTiers: ["procedural2d"], supportedLayouts: ["horizontal"]})
        }
    }

    function test_shapePixels_data() {
        return ["rounded", "square", "squircle", "circle", "hexagon"].map(function(shape) {
            return {tag: shape, shape: shape}
        })
    }

    function test_shapePixels(data) {
        const tile = createTemporaryObject(tileComponent, testCase,
            {shape: data.shape, fillColor: "#ff22cc", borderWidth: 0})
        verify(waitForRendering(tile))
        const image = grabImage(tile)
        compare(image.red(50, 50), 255)
        compare(image.green(50, 50), 34)
        compare(image.blue(50, 50), 204)
        // grabImage composites onto the opaque test window. Rounded and
        // polygon corners expose its white background; square corners fill.
        compare(image.green(2, 2), data.shape === "square" ? 34 : 255)
    }

    function changedPixels(first, second) {
        let count = 0
        for (let y = 0; y < first.height; ++y) for (let x = 0; x < first.width; ++x)
            if (Math.abs(first.red(x,y) - second.red(x,y))
                    + Math.abs(first.green(x,y) - second.green(x,y))
                    + Math.abs(first.blue(x,y) - second.blue(x,y)) > 12) ++count
        return count
    }

    function test_tileTexture_data() {
        return ["glass", "crystal", "neon", "minimal", "plasma", "lime", "floating-glass",
            "metallic", "futuristic", "organic", "platform", "plate", "pedestal"].map(function(texture) {
                return {tag: texture, texture: texture}
            })
    }

    function test_tileTexture(data) {
        // A loaded choice alone is insufficient; static textured pixels
        // must differ from the otherwise identical custom fill, on both RHI
        // and the software backend, without filling the hexagon's corners.
        const tile = createTemporaryObject(tileComponent, captureWindow.contentItem,
            {shape: "hexagon", fillColor: "#7895b0", borderWidth: 0})
        verify(waitForRendering(tile))
        const plain = grabImage(tile)
        tile.texture = data.texture
        tryCompare(tile, "textureReady", true)
        tryVerify(function() { return changedPixels(plain, grabImage(tile)) >= 50 })
        const capture = grabImage(tile)
        compare(capture.red(2,2), 255)
        capture.save("tile-texture-" + data.texture + ".png")
    }

    function test_tileThicknessDrawsABevel() {
        const tile = createTemporaryObject(tileComponent, captureWindow.contentItem,
            {shape: "circle", fillColor: "#7895b0", borderWidth: 0})
        verify(waitForRendering(tile))
        const plain = grabImage(tile)
        tile.thickness = 8
        tryVerify(function() { return changedPixels(plain, grabImage(tile)) >= 50 })
        compare(grabImage(tile).red(2,2), 255)
    }

    function test_iconPlacementPreservesTheInputRectangle() {
        const icon = createTemporaryObject(iconComponent, captureWindow.contentItem,
            {iconSource: "file:///usr/share/icons/hicolor/scalable/apps/firefox.svg",
             tileSettings: {iconTileMode: "custom", iconTilesEnabled: true, pedestalShape: "none"}})
        verify(waitForRendering(icon))
        tryVerify(function() { return icon.glyphItem.paintedWidth > 0 })
        const input = JSON.stringify(icon.logicalInputRegion)
        const before = icon.glyphItem.mapToItem(icon, 0, 0)
        const scale = icon.glyphItem.scale
        // No stand here: Auto draws a column under the icon and raises it,
        // which is the Pedestals page's business, not the tile offset's.
        icon.tileSettings = {iconTileMode: "custom", iconTilesEnabled: true, pedestalShape: "none",
            iconTileIconOffsetX: 9, iconTileIconOffsetY: -6, iconTileIconScale: 75}
        const after = icon.glyphItem.mapToItem(icon, 0, 0)
        fuzzyCompare(icon.glyphItem.scale, scale * 0.75, 0.001)
        // Scale acts about the glyph centre; its centre is the placement anchor.
        const centre = icon.glyphItem.mapToItem(icon, icon.glyphItem.width / 2, icon.glyphItem.height / 2)
        fuzzyCompare(centre.x, 59, 0.001)
        fuzzyCompare(centre.y, 44, 0.001)
        compare(JSON.stringify(icon.logicalInputRegion), input)
        compare(icon.resolvedIconSource, "file:///usr/share/icons/hicolor/scalable/apps/firefox.svg")
        verify(after.x !== before.x && after.y !== before.y)
    }

    function test_styleTileTexturesReachEveryBuiltInStyle() {
        for (const styleId of ["plain-original", "metallic-blue", "metallic-red", "neon-green", "neon-orange", "dark-orb"]) {
            const xhr = new XMLHttpRequest()
            xhr.open("GET", Qt.resolvedUrl("../assets/icon-styles/" + styleId + "/archdock-icon-style.json"), false)
            xhr.send()
            verify(xhr.status === 0 || xhr.status === 200)
            const style = JSON.parse(xhr.responseText)
            style.valid = true; style.loadable = true; style.assetPaths = ({})
            const icon = createTemporaryObject(iconComponent, captureWindow.contentItem,
                {iconStyleDefinition: style, tileSettings: {iconShape: "circle"}, showIndicator: false, showReflection: false})
            verify(waitForRendering(icon))
            const plain = grabImage(icon)
            icon.tileSettings = {iconShape: "circle", iconTileTexture: "organic"}
            tryVerify(function() { return changedPixels(plain, grabImage(icon)) >= 50 },
                5000, styleId + " texture must change its declared tile body")
            icon.destroy(); wait(0)
        }
    }

    function test_tilesAndUprightGlyphsOrbitTogether() {
        // Actual scene transforms, not just the layout's returned values.
        const scene = createTemporaryObject(panelComponent, captureWindow.contentItem, {
            orderedEntries: [0,1,2,3].map(function(index) {
                return {id: "app-" + index, iconName: "file:///usr/share/icons/hicolor/scalable/apps/firefox.svg"}
            }),
            panelDefinition: {edge: "free", type: "launcher", layout: "circular", layoutRadius: 100,
                iconSize: 52, rendererTier: "procedural2d", iconShape: "hexagon", iconTileMode: "custom",
                iconTilesEnabled: true, iconTileTexture: "organic", panelMotionTarget: "items"},
            entryDelegateContext: {hostKind: "free"}, animationProfiles: {reducedMotion: true},
            hostCapabilities: {available: true, renderer: {effectiveTier: "procedural2d", fallbackApplied: false},
                rotation: {available: true}}
        })
        verify(scene !== null); verify(waitForRendering(scene))
        const tile = findChild(scene, "icon-custom-tile"); verify(tile)
        let icon = tile.parent
        while (icon && icon.glyphItem === undefined) icon = icon.parent
        verify(icon !== null)
        const glyph = icon.glyphItem
        const tileBefore = tile.mapToItem(captureWindow.contentItem, tile.width / 2, tile.height / 2)
        const glyphBefore = glyph.mapToItem(captureWindow.contentItem, glyph.width / 2, glyph.height / 2)
        scene.wheelTravel = 1
        verify(waitForRendering(scene))
        const tileAfter = tile.mapToItem(captureWindow.contentItem, tile.width / 2, tile.height / 2)
        const glyphAfter = glyph.mapToItem(captureWindow.contentItem, glyph.width / 2, glyph.height / 2)
        verify(Math.hypot(tileAfter.x - tileBefore.x, tileAfter.y - tileBefore.y) > 50)
        fuzzyCompare(glyphAfter.x - glyphBefore.x, tileAfter.x - tileBefore.x, 0.001)
        fuzzyCompare(glyphAfter.y - glyphBefore.y, tileAfter.y - tileBefore.y, 0.001)
        fuzzyCompare(glyphAfter.x, tileAfter.x, 0.001)
        fuzzyCompare(glyphAfter.y, tileAfter.y, 0.001)
        const origin = glyph.mapToItem(captureWindow.contentItem, 0, 0)
        const right = glyph.mapToItem(captureWindow.contentItem, 10, 0)
        fuzzyCompare(right.y, origin.y, 0.001)
        verify(right.x > origin.x)
        grabImage(scene).save("tile-upright-orbit.png")
    }

    function test_togglePreservesGlyphAndExplicitOverride() {
        const icon = createTemporaryObject(iconComponent, testCase,
            {tileSettings: {iconTileMode: "custom", iconTilesEnabled: true,
                            iconTileColor: "#ff22cc", iconTileOpacity: 0.35}})
        const tile = findChild(icon, "icon-custom-tile")
        verify(tile.visible)
        compare(tile.opacity, 0.35)
        compare(icon.resolvedIconSource, "folder")
        icon.entry = {tileEnabled: true, iconOverrideResolution: {override: {}, tileEnabled: true}}
        icon.tileSettings = {iconTileMode: "custom", iconTilesEnabled: false}
        verify(!tile.visible)
        compare(icon.resolvedIconSource, "folder")
        icon.entry = {iconOverrideResolution: {override: {tileEnabled: true}}}
        verify(tile.visible)
        icon.entry = {iconOverrideResolution: {override: {tileEnabled: false}}}
        icon.tileSettings = {iconTileMode: "custom", iconTilesEnabled: true}
        verify(!tile.visible)
    }

    // A symbol in one colour stands out from the tile it is on; where the
    // panel shows through, or there is no tile, it has the panel's letters'.
    function test_aSymbolStandsOutFromItsTile() {
        const icon = createTemporaryObject(iconComponent, testCase, {iconSource: "start-here-kde-symbolic"})
        const bare = createTemporaryObject(iconComponent, testCase, {iconSource: "start-here-kde-symbolic",
                                                                     tileSettings: {iconTileMode: "custom", iconTilesEnabled: false}, entry: {tileEnabled: false}})
        const light = function(colour) { return 0.2126 * colour.r + 0.7152 * colour.g + 0.0722 * colour.b }
        verify(icon.panelTileDrawn && !bare.panelTileDrawn)
        verify(light(icon.symbolInk) > 0.9, icon.symbolInk)
        for (const own of [["#1e293b", 1, true], ["#ffd166", 0.9, false], ["#f1f5f9", 1, false], ["#8a1c1c", 0.6, true]]) {
            icon.tileSettings = {iconTileMode: "custom", iconTilesEnabled: true, iconTileColor: own[0], iconTileOpacity: own[1]}
            compare(light(icon.symbolInk) > 0.5, own[2], own[0])
        }
        icon.tileSettings = {iconTileMode: "custom", iconTilesEnabled: true, iconTileColor: "#1e293b", iconTileOpacity: 0.2}
        compare(icon.symbolInk, bare.symbolInk)
    }

    function test_draftPreviewAndCancelRestoreTheTile() {
        const values = {iconTileMode: "style", iconTilesEnabled: true, iconTileColor: "#334155",
            iconTileOpacity: 0.8, iconTileBorderWidth: 1, iconTileBorderColor: "#94a3b8", iconShape: "rounded"}
        const session = EditorModel.load({success: true, status: "loaded", panelId: "bottom", revision: 1,
            panelValues: values, globalValues: {}, panelFields: Object.keys(values).map(function(key) {
                return {key: key, scope: "panel"}
            }), globalFields: []})
        verify(session.loaded)
        const draft = EditorModel.setPanelValue(EditorModel.setPanelValue(session, "iconTileMode", "custom"),
            "iconTileColor", "#ff22cc")
        verify(EditorModel.dirty(draft))
        const preview = createTemporaryObject(previewComponent, testCase,
            {panelDefinition: EditorModel.rendererCandidate(draft)})
        verify(waitForRendering(preview))
        const tile = findChild(preview, "icon-custom-tile")
        verify(tile !== null && tile.visible)
        compare(tile.fillColor, "#ff22cc")
        const cancelled = EditorModel.cancel(draft)
        verify(!EditorModel.dirty(cancelled))
        preview.panelDefinition = EditorModel.rendererCandidate(cancelled)
        // Back to the icon style, which draws no tile of its own: the icon
        // keeps the panel's tile, in its saved colour.
        tryCompare(tile, "fillColor", "#334155")
        verify(tile.visible)
        compare(EditorModel.panelCandidate(cancelled).iconTileColor, "#334155")
    }

    // A tile holds its icon whole, whatever its shape: a circle round a
    // square picture grown to 150 % on its tile, and round one whose own
    // motion swells it past its tile.
    function test_tileHoldsTheWholeIcon() {
        const icon = createTemporaryObject(iconComponent, testCase,
            {tileSettings: {iconTileMode: "custom", iconTilesEnabled: true, iconShape: "circle",
                            iconTileIconScale: 150}})
        verify(waitForRendering(icon))
        const tile = findChild(icon, "icon-custom-tile")
        const glyph = icon.glyphItem
        verify(tile.visible)
        const inside = function() {
            const radius = tile.width / 2
            for (const corner of [[0, 0], [glyph.width, 0], [0, glyph.height], [glyph.width, glyph.height]]) {
                const at = glyph.mapToItem(tile, corner[0], corner[1])
                if (Math.hypot(at.x - tile.width / 2, at.y - tile.height / 2) > radius + 0.5)
                    return false
            }
            return true
        }
        verify(inside(), "a picture at 150 % stays inside its circle tile")
        verify(tile.width > icon.logicalSize, "the tile grew past its cell to hold it")
        icon.tileSettings = {iconTileMode: "custom", iconTilesEnabled: true, iconShape: "circle"}
        icon.tileMotion = {scale: 1.12}
        icon.glyphMotion = {scale: 1.18}
        verify(waitForRendering(icon))
        verify(inside(), "a picture swelling past its tile stays inside it")
    }

    // With tiles shown, an icon whose style draws no tile of its own stands
    // in the panel's tile, in its fill colour and opacity.
    function test_iconsWithoutAStyleTileStandInThePanelsTile() {
        const icon = createTemporaryObject(iconComponent, testCase,
            {tileSettings: {iconTileMode: "style", iconTilesEnabled: true, iconTileColor: "#22aa66",
                            iconTileOpacity: 0.5}})
        verify(waitForRendering(icon))
        const tile = findChild(icon, "icon-custom-tile")
        verify(tile.visible)
        compare(tile.fillColor, "#22aa66")
        compare(tile.opacity, 0.5)
        icon.tileSettings = {iconTileMode: "style", iconTilesEnabled: false}
        verify(!tile.visible)
    }

    // An icon style as its package declares it: the plain style's one layer,
    // which only shows a chosen tile shape, or a tile of the style's design.
    function styleWithBase(option) {
        const layer = { id: "test-base", kind: "procedural", shape: "rounded-rect", followsIconShape: true,
                        color: "#123456", opacity: 1, inset: 0.06, radius: 0.2 }
        if (option) layer.option = option
        return { format: "org.archdock.icon-style", version: 1, id: "test-style", valid: true, loadable: true,
                 glyphPolicy: { mode: "original", compatibleOnly: true },
                 safeGlyphInset: { left: 0.1, top: 0.1, right: 0.1, bottom: 0.1 },
                 layers: { rear: [], base: [layer], front: [] },
                 states: [{ id: "normal", baseOpacity: 1, glyphOpacity: 1, glyphScale: 1 }], assetPaths: ({}) }
    }

    function test_aDecorationsIconsStandBareUntilATileIsPicked_data() {
        const own = { iconOverrideResolution: { override: { tileEnabled: true }, tileEnabled: true } }
        return [
            { tag: "nothing", tile: false },
            { tag: "a-tile-shape-alone", settings: { iconShape: "circle" }, tile: false },
            { tag: "the-plain-styles-shape", settings: { iconShape: "circle" }, style: styleWithBase("shape-override"), tile: false },
            { tag: "a-custom-tile", settings: { iconTileMode: "custom" }, tile: true },
            { tag: "a-texture", settings: { iconTileTexture: "glass" }, tile: true, flatOnly: true },
            { tag: "a-thickness", settings: { iconTileThickness: 6 }, tile: true, flatOnly: true },
            { tag: "a-style-with-a-tile", style: styleWithBase(""), tile: true },
            { tag: "the-icons-own-switch", entry: own, tile: true },
            { tag: "tiles-off", settings: { iconTileMode: "custom", iconTilesEnabled: false }, tile: false, off: true }
        ]
    }

    // On a panel wearing a decoration an icon has no tile, flat or in 3D,
    // until one is picked for it; without a decoration it has one whenever
    // tiles are on.
    function test_aDecorationsIconsStandBareUntilATileIsPicked(data) {
        const icon = createTemporaryObject(iconComponent, testCase, {
            iconStyleDefinition: data.style || ({}), entry: data.entry || ({}),
            tileSettings: Object.assign({ iconTileMode: "style", iconTilesEnabled: true, pedestalShape: "none" },
                                        data.settings || ({})) })
        const panelTile = findChild(icon, "icon-custom-tile")
        verify(panelTile !== null)
        compare(icon.tileRenderingEnabled, !data.off, "as set without a decoration")
        icon.panelDecorated = true
        compare(icon.tileRenderingEnabled, data.tile)
        compare(panelTile.visible || icon.styleDrawsTile, data.tile, "drawn as told")
        if (!data.tile)
            verify(!icon.styledLayersActive, "nor the style's layers")
        icon.meshVisualActive = true
        compare(icon.tileRenderingEnabled, data.tile && !data.flatOnly, "a 3D panel's bubble by the same rule")
    }

    // Bare on a decoration, an icon is not marked by the pointer or by its
    // window's focus; a drag still shows where it would drop.
    function test_onlyADropMarksABareIcon() {
        const icon = createTemporaryObject(iconComponent, testCase,
            { panelDecorated: true, tileSettings: { iconTileMode: "style", iconTilesEnabled: true, pedestalShape: "none" } })
        const mark = findChild(icon, "icon-highlight-tile")
        verify(mark !== null)
        verify(!mark.visible)
        icon.hovered = true
        icon.active = true
        verify(!mark.visible)
        icon.dropTarget = true
        verify(mark.visible)
        icon.panelDecorated = false
        icon.dropTarget = false
        verify(mark.visible, "without a decoration the pointer marks it")
    }
}
