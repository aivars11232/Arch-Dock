import QtQuick
import QtQuick.Effects
import QtQuick.Window

// One layer of a skinned panel: its asset cut into fixed ends and a
// stretched or tiled middle, tinted when the asset is a mask, and rasterised
// at the size it is drawn so large artwork does not pile up in memory.
Item {
    id: root

    property var layerDefinition: ({})
    property var assetDefinition: ({})
    property var sliceDefinition: ({})
    property string source: ""
    property real fixedStartPixels: 0
    property real fixedEndPixels: 0
    property real layerOpacity: 1
    property bool tintEnabled: false
    property color tintColor: "#ffffff"
    property real motionOffset: 0
    property real motionOverflow: 0

    // Raster budget, in the screen's pixels per axis. Zero keeps Qt's own behaviour: the
    // asset is decoded at its natural size and every size it has been drawn at
    // stays in the shared pixmap cache. A positive budget rasterises the layer
    // at the size it is actually drawn, capped, and drops it from that cache
    // when the layer goes away - which is what lets a panel switch between
    // large perspective platforms without accumulating textures.
    property int rasterBudget: 0
    property bool cacheImage: true

    // A drawing is read at any size, on each axis its own, and Qt reads it
    // larger by the scale of the screen; a picture of pixels is only ever made
    // smaller, both axes alike.
    readonly property bool drawing: /\.svgz?$/i.test(source)
    // Without a window Qt takes the scale of the largest screen.
    readonly property real screenScale: Window.window ? Window.window.devicePixelRatio
        : Array.from(Qt.application.screens).reduce(function(most, screen) {
            return Math.max(most, screen.devicePixelRatio)
        }, 1)

    readonly property int rasterWidth: rasterBudget > 0
        ? Math.max(1, Math.min(rasterBudget, Math.ceil(outputWidth() * screenScale))) : 0
    readonly property int rasterHeight: rasterBudget > 0
        ? Math.max(1, Math.min(rasterBudget, Math.ceil(height * screenScale))) : 0

    // The size the asset is asked for (0: its own), and the layer's piece of
    // it. Qt applies sourceClipRect to the picture as it was read, not to the
    // asset's own pixels, so the declared rectangle is scaled as the picture
    // is. Left in the asset's pixels it cuts a piece out of a smaller or a
    // larger picture: the artwork is drawn shrunk into the top left corner of
    // its layer, or only a part of it, enlarged.
    readonly property var rasterSource: {
        const rect = sourceRectangle()
        const natural = assetDefinition && assetDefinition.naturalSize
            ? assetDefinition.naturalSize : ({})
        const wide = Math.max(numeric(natural.width, 0), rect.x + rect.width)
        const high = Math.max(numeric(natural.height, 0), rect.y + rect.height)
        const sized = rasterBudget > 0 && rect.width > 0 && rect.height > 0
        const own = drawing ? screenScale : 1
        let scaleX = sized ? rasterWidth / rect.width : own
        let scaleY = sized ? rasterHeight / rect.height : own
        if (sized && !drawing)
            scaleX = scaleY = Math.min(1, Math.max(scaleX, scaleY), rasterBudget / Math.max(rect.width, rect.height))
        const left = Math.round(rect.x * scaleX), top = Math.round(rect.y * scaleY)
        const asked = sized && (drawing || scaleX < 1)
        return {
            width: asked ? Math.max(1, Math.ceil(wide * scaleX / own - 0.001)) : 0,
            height: asked ? Math.max(1, Math.ceil(high * scaleY / own - 0.001)) : 0,
            clip: Qt.rect(left, top, Math.round((rect.x + rect.width) * scaleX) - left,
                          Math.round((rect.y + rect.height) * scaleY) - top)
        }
    }

    // Presentation track for this layer's role, supplied by PanelSkin2D from
    // PanelMotionController. It moves and scales the whole drawn part; the
    // slice geometry inside it is untouched, so a declared cap keeps its
    // proportions however far the track carries it.
    property real motionTranslateX: 0
    property real motionTranslateY: 0
    property real motionScaleX: 1
    property real motionScaleY: 1

    readonly property bool motionActive:
        motionTranslateX !== 0 || motionTranslateY !== 0
        || motionScaleX !== 1 || motionScaleY !== 1

    readonly property string layerId: String(
        layerDefinition ? layerDefinition.id || "" : "")
    readonly property string role: String(
        layerDefinition ? layerDefinition.role || "" : "")
    readonly property bool splitStart: role === "split-start"
    readonly property bool splitCenter: role === "split-center"
    readonly property bool splitEnd: role === "split-end"
    readonly property bool splitLayer: splitStart || splitCenter || splitEnd
    // A rear platform is the baked 2.5D equivalent of a surface: without it
    // there is nothing for icons to stand on, so it fails rather than being
    // skipped like a decorative layer.
    readonly property bool requiredLayer:
        role === "surface" || role === "rear" || splitLayer
    readonly property bool assetAvailable:
        source.length > 0 && assetDefinition
        && typeof assetDefinition === "object"
        && String(assetDefinition.id || "").length > 0
    readonly property bool tintActive:
        tintEnabled && assetAvailable
        && String(assetDefinition.kind || "") === "mask"
    readonly property bool settled:
        !assetAvailable ? !requiredLayer
        : rawImage.status === Image.Ready || rawImage.status === Image.Error
    readonly property bool ready:
        requiredLayer ? assetAvailable && rawImage.status === Image.Ready
                      : settled
    readonly property bool failed:
        requiredLayer && (!assetAvailable || rawImage.status === Image.Error)
    readonly property bool skipped:
        !requiredLayer && (!assetAvailable || rawImage.status === Image.Error)
    readonly property alias imageItem: rawImage

    function numeric(value, fallback) {
        const candidate = Number(value)
        return isFinite(candidate) ? candidate : fallback
    }

    function sourceRectangle() {
        const sourceRect = layerDefinition && layerDefinition.sourceRect
            ? layerDefinition.sourceRect : null
        if (sourceRect) {
            return Qt.rect(numeric(sourceRect.x, 0),
                           numeric(sourceRect.y, 0),
                           Math.max(0, numeric(sourceRect.width, 0)),
                           Math.max(0, numeric(sourceRect.height, 0)))
        }
        const size = assetDefinition && assetDefinition.naturalSize
            ? assetDefinition.naturalSize : ({})
        return Qt.rect(0, 0,
                       Math.max(0, numeric(size.width, 0)),
                       Math.max(0, numeric(size.height, 0)))
    }

    function outputX() {
        if (splitStart)
            return 0
        if (splitCenter)
            return fixedStartPixels
        if (splitEnd)
            return width - fixedEndPixels
        return -Math.max(0, motionOverflow) + motionOffset
    }

    function outputWidth() {
        if (splitStart)
            return Math.max(0, fixedStartPixels)
        if (splitCenter)
            return Math.max(0, width - fixedStartPixels - fixedEndPixels)
        if (splitEnd)
            return Math.max(0, fixedEndPixels)
        return width + Math.max(0, motionOverflow) * 2
    }

    opacity: Math.max(0, Math.min(1, layerOpacity))
    visible: assetAvailable && rawImage.status === Image.Ready

    // The scale is taken about the part's own drawn centre, not the panel's,
    // so an asymmetric pair of end caps still converges on the middle of the
    // part that is actually shrinking.
    transform: [
        Scale {
            origin.x: root.outputX() + root.outputWidth() / 2
            origin.y: root.height / 2
            xScale: Math.max(0, root.motionScaleX)
            yScale: Math.max(0, root.motionScaleY)
        },
        Translate {
            x: root.motionTranslateX
            y: root.motionTranslateY
        }
    ]

    Image {
        id: rawImage

        x: root.outputX()
        y: 0
        width: root.outputWidth()
        height: root.height
        source: root.source
        sourceClipRect: root.rasterSource.clip
        fillMode: root.splitCenter && root.sliceDefinition
                && String(root.sliceDefinition.centerMode || "stretch") === "tile"
            ? Image.TileHorizontally : Image.Stretch
        sourceSize.width: root.rasterSource.width
        sourceSize.height: root.rasterSource.height
        smooth: true
        asynchronous: false
        cache: root.cacheImage
        layer.enabled: root.tintActive
        // (Drawn in software, without shaders, it keeps its own colours.)
        layer.effect: GraphicsInfo.api !== GraphicsInfo.Software ? tintEffect : null
        Component {
            id: tintEffect

            MultiEffect {
                colorization: 1
                colorizationColor: root.tintColor
                blurEnabled: false
                shadowEnabled: false
            }
        }
    }
}
