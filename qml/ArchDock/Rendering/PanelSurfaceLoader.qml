import QtQuick
import ArchDock.Rendering 1.0
import "ThemeStateSelection.js" as ThemeStates
import "HologramLook.js" as HologramLook
import "DecorationScene.js" as DecorationScene

// Chooses and loads the renderer for a panel's surface: the theme's skin
// (skinned 2D), its baked 2.5D platform or its 3D scene when they are
// requested and can be drawn, and the procedural 2D surface otherwise - or,
// on a flat panel with a panel decoration chosen, the decoration in its
// place - and reports which one is in use and why.
Item {
    id: root

    property string requestedRendererTier: "procedural2d"
    property string themeId: ""
    property string themeSource: ""
    property var themeDefinition: ({})
    property string layout: "horizontal"
    property string presentationState: "open"
    property string transitionState: "idle"
    property real presentationProgress: -1
    property bool hovered: false
    property color tintColor: "#78e9f4"
    property real glowIntensity: 1
    // The panel's own glow, light round its shape (Panels > Appearance >
    // Glow): a flat panel's renderer draws it as its layer effect, a 3D
    // scene as light the view spreads (PanelScene3D).
    property real panelGlow: 0
    property real panelGlowReach: 0.75
    property string panelGlowColour: "#a8dcff"
    property real lightningBackground: 0
    property real lookMotionSpeed: 1
    property string lookPalette: ""
    // A panel wearing a picture does not glow, as stone does not.
    readonly property bool flatGlowActive: panelGlow > 0 && !true3DReady
        && !(appearance === "picture" && picture.length > 0)
    // A holographic panel (Panels > Hologram): a flat panel's surface drawn
    // as light in its renderer's layer effect, on the holograms' shared
    // clock; a 3D scene draws its own.
    readonly property var panelHologram: HologramLook.settings(sceneParameters, "Panel")
    readonly property var panelHologramColours: HologramLook.colours(sceneParameters, "Panel")
    readonly property bool panelHologramDrawn: panelHologram.on && !true3DReady
    // What draws it so, for what else is on the panel.
    readonly property Component panelHologramLayer: panelHologramEffect
    // The effect the flat looks and the decoration are drawn through. Drawn in
    // software there are no shaders, and an item with such an effect would not
    // be seen at all: it is drawn without.
    readonly property bool shaded: GraphicsInfo.api !== GraphicsInfo.Software
    readonly property Component panelLayerEffect: !shaded ? null : panelHologramDrawn ? panelHologramEffect : panelGlowEffect
    // It rests on a closed panel that has faded out (its Split collapse).
    readonly property bool panelFadedOut: motionTracks && motionTracks.surface
        ? Number(motionTracks.surface.opacity) <= 0 : false
    readonly property bool panelHologramMoving: panelHologramDrawn && visible && !reducedMotion && !sceneConcealed
        && !sceneResting && !panelFadedOut
    property bool holdingHologramClock: false
    // The halo the panel's glow draws round its look, in pixels, as the
    // effects draw it (GlowEffect: a blur of 8 to 64 px; HologramEffect: 16
    // to 64 px), and how much a glow scales the look: what an edge panel's
    // glow reaches past the panel.
    // Whichever flat look is drawn carries the glow as its layer effect (the
    // looks' own conditions, so that it holds while the panel is not shown).
    readonly property bool flatLookDrawn: skinnedReady || bakedReady
        || (!true3DReady && !decorationActive)
    readonly property bool glowLayerShown: ((flatGlowActive || panelHologramDrawn) && flatLookDrawn)
        || (panelHologramDrawn && decorationActive)
    readonly property real glowHalo: !glowLayerShown ? 0
        : panelHologramDrawn ? (panelHologram.glow > 0 ? Math.round(16 + 48 * panelHologram.glowReach) : 0)
        : Math.round(8 + 56 * Math.max(0, Math.min(1, panelGlowReach)))
    readonly property real glowScale: glowLayerShown && !panelHologramDrawn
        ? 1 + 0.03 * Math.max(0, Math.min(1, panelGlowReach)) : 1
    // Where an edge panel's glow fades out before the edge of a window it
    // cannot reach past (PanelScene.edgeGlowFade), or none: then the flat
    // look is drawn as it always was.
    property var glowFade: null
    readonly property bool glowFades: glowFade !== null && glowFade !== undefined
    function holdHologramClock(wanted) {
        if (wanted === holdingHologramClock)
            return
        holdingHologramClock = wanted
        if (wanted)
            HologramClock.hold()
        else
            HologramClock.release()
    }
    onPanelHologramMovingChanged: holdHologramClock(panelHologramMoving)
    Component.onDestruction: holdHologramClock(false)
    Component {
        id: panelGlowEffect

        GlowEffect {
            glowColor: root.panelGlowColour
            intensity: root.panelGlow
            reach: root.panelGlowReach
        }
    }
    Component {
        id: panelHologramEffect

        HologramEffect {
            colours: root.panelHologramColours
            time: root.panelHologramMoving ? HologramClock.time * root.panelHologram.speed : 0
            flicker: root.panelHologramMoving ? root.panelHologram.flicker : 0
            glow: root.panelHologram.glow
            glowReach: root.panelHologram.glowReach
            lineSpacing: 2.2
            seed: 0.37
            keep: 1
        }
    }
    // Fades the flat look out before a window's edge (glowFade).
    Component {
        id: panelFadeEffect

        ShaderEffect {
            readonly property real holderStart: !root.glowFades ? 0
                : root.glowFade.acrossX ? glowFadeHolder.x : glowFadeHolder.y
            readonly property real holderSize: Math.max(1, !root.glowFades ? 1
                : root.glowFade.acrossX ? glowFadeHolder.width : glowFadeHolder.height)
            property real gone: !root.glowFades ? 0 : (root.glowFade.gone - holderStart) / holderSize
            property real whole: !root.glowFades ? 1 : (root.glowFade.whole - holderStart) / holderSize
            property real acrossX: root.glowFades && root.glowFade.acrossX ? 1 : 0
            fragmentShader: Qt.resolvedUrl("shaders/window-fade.frag.qsb")
        }
    }
    property bool reducedMotion: false
    property var geometry: ({})
    property real layoutAngle: 0
    // The configured angle, without a free panel's turn (wheel, drag or
    // continuous motion) that layoutAngle includes.
    property real restingAngle: layoutAngle
    property int polygonSides: 6
    property string appearance: "glass"
    property string picture: ""
    // The picture's relief on a flat panel: how far, and whether its light
    // or its dark parts stand out.
    property real pictureDepth: 0.8
    // How far a flat look stands out along a bar (PanelProcedural2D).
    property real paperRelief: 0
    property real paperThickness: 0
    property bool pictureRaisesDark: false
    property real pictureLevel: 0.38
    property real pictureContrast: 0.35
    property real pictureSmoothing: 0
    property string customColor: ""
    property real panelOpacity: 0.9
    property real sparkleIntensity: 0
    property var motionTracks: null
    // Scene geometry for the active baked track, from LayoutEngine.
    property var trackMetrics: ({})
    property bool sceneConcealed: false
    // The panel cannot be seen but stays drawn (PanelScene.sceneResting):
    // motion only rests.
    property bool sceneResting: false
    property var true3DCapability: ({ rendererAvailable: false, reasonCode: "renderer-unavailable" })
    property var entryGeometry: []
    property var sceneParameters: ({})
    property var entryVisuals: []
    // The entries' rows (PanelScene.entryRowModel): the 3D scene makes its
    // icons from the same rows as the flat delegates.
    property QtObject entryRowModel: null
    property real collapseProgress: 0
    property string mechanism: "open"
    property string sceneQuality: "medium"
    property real cameraPitch: NaN
    // Desktop 3D editing: handles on the mesh scene, and the edits it reports.
    property bool sceneEditMode: false
    signal sceneTransformEdited(var values)
    // A panel decoration (DecorationCatalogue.js) remaking the flat panel's
    // outline: its id, the viewer's colours, whether it animates and how
    // fast, the screen edge an edge panel stands on (empty for a free one)
    // and the icons' centres at rest.
    property string decoration: ""
    property var decorationChoices: ({})
    property bool decorationAnimated: true
    // The icons' animation can light their glow (PanelScene.iconMotionMayGlow).
    property bool iconMotionMayGlow: false
    property real decorationSpeed: 1
    // How much of its blades of light is out of their hilt (PanelScene.bladesOut).
    property real bladesOut: 1
    // How a bar's buttons on it move (PanelScene.buttonMotion).
    property var buttonMotion: null
    property int buttonPointed: -1
    property int buttonPressed: -1
    property var buttonsOut: null
    property int buttonOpened: -1
    property string decorationEdge: ""
    property var iconCentres: []
    // In an Arch Dock bar, the bar's own window in this item's pixels, which
    // the decoration keeps inside (PanelScene.barDecorationWindow); null
    // elsewhere.
    property var decorationWindow: null
    // Where along that bar a hilt stands (-1: in the middle), and whether the
    // viewer is sliding it now (PanelScene.holdHilt).
    property real decorationHiltAt: -1
    property bool decorationHiltHeld: false
    property real decorationHiltNudge: 0
    // Where one at the panel's end is on its way to the other, and in which way
    // it goes (PanelScene.hiltShare, hiltWay).
    property real decorationHiltShare: -1
    property string decorationSlide: "first"
    // On a Plasma-held edge panel, how thick the panel is across its edge,
    // which the decoration fits inside; 0 elsewhere.
    property real decorationPanelThickness: 0
    // How thick that panel was set to be (PanelDecoration2D.setThickness).
    property real decorationSetThickness: 0
    // How thick an edge panel is across its edge - a Plasma panel's or a
    // bar's own depth - which its 3D platform fills; 0 for a free panel.
    // This scene is deeper (room for magnification) and centred across it.
    property real edgePanelThickness: 0
    // Where a segmented edge panel's decoration runs
    // (PanelScene.segmentedDecorationLine), null on any other.
    property var segmentedDecorationLine: null
    // The line a 3D panel Plasma holds wears its decoration along, { from, to }
    // in the scene's pixels: the flat one's own, so that it is as long. A
    // single icon's row has no length: null, the whole platform's.
    readonly property var edgeDecorationLine: {
        if (!true3DRequested || !decoration.length || !(decorationPanelThickness > 0)) return null
        if (segmentedDecorationLine) return segmentedDecorationLine
        const points = LayoutEngine.surface(layout, geometry, 0, polygonSides).points
        const from = points[0], to = points[points.length - 1]
        return points.length > 1 && Math.hypot(to.x - from.x, to.y - from.y) > 1
            ? ({ from: from, to: to, hiltAt: DecorationScene.hiltAmongIcons({ points: points },
                                                                            iconCentres, Number(geometry.hiltBefore)) }) : null
    }
    // The icons' places at rest, in the scene's pixels, for a 3D panel's
    // decoration (PanelScene.restEntryCentres).
    property var restEntryCentres: []

    readonly property string normalizedRequestedTier:
        String(requestedRendererTier || "procedural2d").toLowerCase()
    readonly property bool themeRequested:
        themeId.length > 0 || themeSource.length > 0
    readonly property bool themeUsable: isThemeUsable(themeDefinition)
    readonly property bool true3DRequested: normalizedRequestedTier === "true3d"
    readonly property bool sceneResourcesUsable: themeUsable
        && ThemeStates.isThemeProjection(themeDefinition)
        && Boolean(themeDefinition.scene3D) && Boolean(themeDefinition.scene3DResources)
    readonly property bool true3DEnabled: true3DRequested && sceneResourcesUsable
        && Boolean(true3DCapability.rendererAvailable)
    // The 3D scene never goes along into another window: Qt Quick 3D keeps
    // its nodes numbered for the window they were drawn in, and a scene
    // carried into a new window (Plasma makes new ones when a screen comes
    // back, and an edge panel's dock moves into its window over the panel)
    // read past the end of a list there, and Plasma stopped. Qt tells each
    // item as it leaves its window, before the new window takes it: the
    // scene goes then, and is made anew in the new window a moment later.
    // Hidden and shown again, a window keeps its scene.
    property bool windowHeld: false
    Timer {
        id: windowSettle
        interval: 0
        onTriggered: root.windowHeld = !root.Window.window
    }
    Window.onWindowChanged: {
        windowHeld = true
        windowSettle.restart()
    }
    readonly property bool true3DWanted: true3DEnabled && !windowHeld
    // Whether the scene is made (its Loader on). Switched off in place, it
    // goes in two steps: first every texture it draws from a live item lets
    // go (its `releasing`) and the flat look shows; the scene itself goes
    // two drawn frames later, so Qt Quick 3D never refreshes a layer that
    // is being freed in the same frame. Leaving its window, it goes at once.
    property bool true3DLoaded: false
    property bool lettingGo: false
    property int framesLetGo: 0
    function letGoNow() {
        letGoFallback.stop()
        lettingGo = false
        true3DLoaded = true3DWanted
    }
    onTrue3DWantedChanged: {
        const item = true3DRenderer.item
        if (true3DWanted) {
            letGoFallback.stop()
            lettingGo = false
            if (item)
                item.releasing = false
            synchronizeScene()
            true3DLoaded = true
            return
        }
        const window = Window.window
        if (!item || windowHeld || !window || !window.visible) {
            letGoNow()
            return
        }
        item.releasing = true
        lettingGo = true
        framesLetGo = 0
        letGoFallback.restart()
        window.update()
    }
    onWindowHeldChanged: {
        if (!windowHeld) return
        seen = false
        if (lettingGo) letGoNow()
    }
    // A panel already seen builds its scene between its frames, its flat look
    // staying until the scene is whole, so that nothing stands still
    // meanwhile. One just put up, or still in the built-in look it wears
    // until Arch Dock has answered, builds it at once: it would show a flat
    // look nobody chose for a moment.
    property bool builtInLook: false
    onBuiltInLookChanged: seen = false
    property bool seen: false
    Timer {
        interval: 1000
        running: !root.seen && !root.windowHeld && !root.builtInLook
        onTriggered: root.seen = true
    }
    Connections {
        target: root.lettingGo ? root.Window.window : null
        function onFrameSwapped() { letGoFrame.restart() }
    }
    // Counted outside the drawing's own call.
    Timer {
        id: letGoFrame
        interval: 0
        onTriggered: {
            const window = root.Window.window
            if (!root.lettingGo)
                return
            if (++root.framesLetGo >= 2 || !window)
                root.letGoNow()
            else
                window.update()
        }
    }
    // A window that draws nothing more lets the scene go anyway.
    Timer {
        id: letGoFallback
        interval: 250
        onTriggered: if (root.lettingGo) root.letGoNow()
    }
    readonly property var true3DItem: true3DRenderer.item
    readonly property bool true3DReady: true3DWanted && true3DItem
        && Boolean(true3DItem.rendererReady)
    readonly property var themeTiers: {
        const source = themeDefinition && themeDefinition.capabilities
            ? themeDefinition.capabilities.rendererTiers || [] : []
        const result = []
        for (let index = 0; index < Number(source.length || 0); ++index)
            result.push(String(source[index]))
        return result
    }
    readonly property var fallbackTiers: {
        const source = themeDefinition && themeDefinition.capabilities
            ? themeDefinition.capabilities.fallbackRendererTiers || [] : []
        const result = []
        for (let index = 0; index < Number(source.length || 0); ++index) {
            const tier = String(source[index])
            if (tier === "procedural2d")
                break
            if (["baked2.5d", "skinned2d"].includes(tier)
                    && themeTiers.includes(tier) && !result.includes(tier))
                result.push(tier)
        }
        return result
    }
    readonly property int bakedFallbackIndex: fallbackTiers.indexOf("baked2.5d")
    readonly property int skinnedFallbackIndex: fallbackTiers.indexOf("skinned2d")
    readonly property bool skinnedRequested:
        normalizedRequestedTier === "skinned2d"
        || (true3DRequested && !true3DReady && skinnedFallbackIndex >= 0
            && (bakedFallbackIndex < 0 || skinnedFallbackIndex < bakedFallbackIndex || !bakedReady))
    readonly property bool bakedRequested:
        normalizedRequestedTier === "baked2.5d"
        || (true3DRequested && !true3DReady && bakedFallbackIndex >= 0
            && (skinnedFallbackIndex < 0 || bakedFallbackIndex < skinnedFallbackIndex || !skinnedReady))
    readonly property bool rendererSupported:
        ["procedural2d", "skinned2d", "baked2.5d", "true3d"]
            .includes(normalizedRequestedTier)
    readonly property var skinnedItem: skinnedRenderer.item
    readonly property bool skinnedReady:
        skinnedRequested && themeUsable && skinnedItem
        && Boolean(skinnedItem.rendererReady)
    readonly property var bakedItem: bakedRenderer.item
    readonly property bool bakedReady:
        bakedRequested && themeUsable && bakedItem
        && Boolean(bakedItem.rendererReady)
    readonly property bool fallbackApplied:
        !rendererSupported || (themeRequested && !themeUsable)
        || (skinnedRequested && !skinnedReady)
        || (bakedRequested && !bakedReady)
        || (true3DRequested && !true3DReady)
    readonly property string fallbackReason: {
        if (themeRequested && !themeUsable)
            return "theme-unavailable"
        if (!rendererSupported)
            return "renderer-unavailable"
        if (true3DRequested && !true3DReady) {
            if (!true3DCapability.rendererAvailable)
                return String(true3DCapability.reasonCode || "renderer-unavailable")
            if (!sceneResourcesUsable)
                return "scene3d-resources-unavailable"
            if (true3DRenderer.status === Loader.Error)
                return "scene3d-load-failed"
            return true3DItem ? String(true3DItem.errorReason || "renderer-loading") : "renderer-loading"
        }
        if (skinnedRequested && !skinnedReady) {
            if (skinnedItem && skinnedItem.errorReason.length > 0)
                return skinnedItem.errorReason
            return "renderer-loading"
        }
        if (bakedRequested && !bakedReady) {
            if (bakedItem && bakedItem.errorReason.length > 0)
                return bakedItem.errorReason
            return "renderer-loading"
        }
        return ""
    }
    readonly property string effectiveRendererTier:
        true3DReady ? "true3d" : bakedReady ? "baked2.5d" : skinnedReady ? "skinned2d" : "procedural2d"
    // A decoration takes the flat surface's place; a skin, a baked platform
    // or a 3D scene keeps its own.
    readonly property bool decorationActive: decoration.length > 0 && !true3DReady && !bakedReady
        && !skinnedReady && Boolean(DecorationCatalogue.decoration(decoration))
    readonly property var decorationItem: decorationRenderer.item
    readonly property bool decorationReady: decorationActive && decorationItem
        && Boolean(decorationItem.rendererReady)
    // How far the decoration reaches out of the panel's box, and where its
    // launcher seat is.
    readonly property var decorationReach: decorationActive && decorationItem
        ? decorationItem.reach : ({ left: 0, top: 0, right: 0, bottom: 0 })
    readonly property var decorationLauncher: decorationActive && decorationItem
        ? decorationItem.launcherSeat : null
    // Its blades of light, in this item's pixels (DecorationBaker.blades).
    readonly property var decorationBlades: true3DReady && true3DItem ? true3DItem.decorationBlades || []
        : decorationActive && decorationItem ? decorationItem.blades : []
    // Where a bar's launcher and power button are drawn on it, in this item's
    // pixels (DecorationScene.buttonPlaces); null for none.
    readonly property var decorationButtons: decorationActive && decorationItem ? decorationItem.buttons || null : null
    // Where its hilt lies, in this item's pixels (DecorationScene.hiltOnPath);
    // null for none.
    readonly property var decorationHilt: true3DReady && true3DItem ? true3DItem.decorationHilt || null
        : decorationActive && decorationItem ? decorationItem.hilt : null
    readonly property var surfaceItem:
        true3DReady ? true3DItem : bakedReady ? bakedItem
        : skinnedReady ? skinnedItem
        : decorationActive && decorationItem ? decorationItem : proceduralRenderer.item
    readonly property var inputMaskItem:
        bakedReady ? bakedItem.inputMaskItem
        : skinnedReady ? skinnedItem.inputMaskItem : null
    // Where the baked mask sits inside the scene. A skin's mask covers the
    // whole scene, so it needs no offset.
    readonly property real inputMaskOriginX:
        bakedReady ? bakedItem.inputMaskOriginX : 0
    readonly property real inputMaskOriginY:
        bakedReady ? bakedItem.inputMaskOriginY : 0
    // The occlusion layers PanelScene interleaves with its entries, and the
    // depth at which they cut across them.
    readonly property var foregroundComponent:
        bakedReady && bakedItem.hasForeground
        ? bakedItem.foregroundComponent : null
    readonly property real occlusionDepth:
        bakedReady ? bakedItem.occlusionDepth : 0.5
    readonly property var contentRegionDefinition:
        skinnedReady ? skinnedItem.contentRegionDefinition : null
    readonly property var sliceDefinition:
        skinnedReady ? skinnedItem.sliceDefinition : null
    readonly property var effectMargins:
        skinnedReady && themeDefinition.effectMargins
        ? themeDefinition.effectMargins : ({ left: 0, top: 0, right: 0, bottom: 0 })

    function isThemeUsable(candidate) {
        if (!themeRequested)
            return true
        if (!candidate || typeof candidate !== "object"
                || Object.keys(candidate).length === 0)
            return false
        const candidateId = String(candidate.id || candidate.themeId || "")
        if (themeId.length > 0 && candidateId.length > 0
                && candidateId !== themeId)
            return false
        const candidateSource = String(
            candidate.source || candidate.themeAsset || "")
        if (themeSource.length > 0 && candidateSource.length > 0
                && candidateSource !== themeSource)
            return false
        if (candidate.valid === false || candidate.loadable === false)
            return false
        const status = String(
            candidate.status || candidate.themeStatus || "").toLowerCase()
        return !["invalid", "missing", "failed", "error", "unavailable"]
            .includes(status)
    }

    width: Number(geometry.width || 0)
    height: Number(geometry.height || 0)

    // The scene's source and its live settings are given once; the Loader
    // keeps them while it is off and makes the scene from them again when
    // it is on (its `active`, true3DLoaded).
    function synchronizeScene() {
        if (!true3DEnabled || String(true3DRenderer.source).length > 0)
            return
        true3DRenderer.setSource(Qt.resolvedUrl("optional3d/PanelScene3D.qml"), {
            sceneDefinition: Qt.binding(function() {
                const scene = root.themeDefinition && root.themeDefinition.scene3D || ({})
                const parameters = root.sceneParameters || ({})
                const merged = Object.assign({}, scene)
                // A generated platform follows the panel's own layout path.
                if (scene.generated)
                    merged.generated = Object.assign({}, scene.generated,
                        { layout: root.layout, polygonSides: root.polygonSides })
                for (const key of ["cameraYaw", "thickness", "iconElevation", "iconDepth", "iconTurn", "iconLighting", "roll", "positionX",
                        "positionY", "positionZ", "scale", "scaleX", "scaleY", "fieldOfView", "keyLightBrightness",
                        "fillLightBrightness", "band", "bend", "fold",
                        "pedestalSize", "pedestalLift", "pedestalAnimationSpeed", "pedestalThickness",
                        "pedestalOpacity", "pedestalGlow", "pedestalGlowReach", "pedestalViewAngle",
                        "panelGlow", "panelGlowReach", "iconGlow", "iconGlowReach", "iconTileGlow",
                        "iconTileGlowReach", "panelLookBackground", "pedestalLookBackground",
                        "lookMotionSpeed", "panelPictureDepth", "panelPictureLevel", "panelPictureContrast",
                        "panelPictureSmoothing", "pedestalPictureDepth", "pedestalPictureLevel",
                        "pedestalPictureContrast", "pedestalPictureSmoothing",
                        "hologramIconGlow", "hologramIconGlowReach", "hologramIconFlicker", "hologramIconSpeed",
                        "hologramBeamStrength", "hologramBeamGlow", "hologramBeamGlowReach", "hologramBeamHeight", "hologramPanelGlow", "hologramPanelGlowReach",
                        "hologramPanelFlicker", "hologramPanelSpeed", "hologramPedestalGlow",
                        "hologramPedestalGlowReach", "hologramPedestalFlicker", "hologramPedestalSpeed"])
                    if (parameters[key] !== undefined && parameters[key] !== null
                            && Number.isFinite(Number(parameters[key])))
                        merged[key] = Number(parameters[key])
                for (const key of ["transitions", "float", "reflections", "iconSolid", "hologramIcons", "hologramIconFloat", "hologramBeam",
                                   "hologramPanel", "hologramPedestals"])
                    if (typeof parameters[key] === "boolean") merged[key] = parameters[key]
                for (const [key, target] of [["color", "materialColor"], ["material", "materialLook"],
                                            ["texture", "materialTexture"], ["iconRelief", "iconRelief"],
                                            ["pedestalShape", "pedestalShape"],
                                            ["pedestalMaterial", "pedestalMaterial"],
                                            ["pedestalColor", "pedestalColor"],
                                            ["pedestalTexture", "pedestalTexture"],
                                            ["pedestalPicture", "pedestalPicture"],
                                            ["panelPictureRise", "panelPictureRise"],
                                            ["panelPictureDirection", "panelPictureDirection"],
                                            ["pedestalPictureRise", "pedestalPictureRise"],
                                            ["pedestalPictureDirection", "pedestalPictureDirection"],
                                            ["panelDecorationShape", "decorationShape"],
                                            ["pedestalFacing", "pedestalFacing"],
                                            ["pedestalAnimation", "pedestalAnimation"],
                                            ["pedestalGlowColor", "pedestalGlowColor"],
                                            ["panelGlowColor", "panelGlowColor"],
                                            ["iconGlowColor", "iconGlowColor"],
                                            ["iconTileGlowColor", "iconTileGlowColor"],
                                            ["iconTileBorderColor", "iconTileBorderColor"],
                                            ["panelLookColour", "panelLookColour"],
                                            ["pedestalLookColour", "pedestalLookColour"],
                                            ["hologramIconColours", "hologramIconColours"],
                                            ["hologramIconOutlineColor", "hologramIconOutlineColor"],
                                            ["hologramIconInlineColor", "hologramIconInlineColor"],
                                            ["hologramIconVolumeColor", "hologramIconVolumeColor"],
                                            ["hologramIconGlowColor", "hologramIconGlowColor"],
                                            ["hologramIconTurning", "hologramIconTurning"],
                                            ["hologramLightColor", "hologramLightColor"],
                                            ["hologramOpeningColor", "hologramOpeningColor"],
                                            ["hologramBeamMotion", "hologramBeamMotion"],
                                            ["hologramPanelColours", "hologramPanelColours"],
                                            ["hologramPanelOutlineColor", "hologramPanelOutlineColor"],
                                            ["hologramPanelInlineColor", "hologramPanelInlineColor"],
                                            ["hologramPanelVolumeColor", "hologramPanelVolumeColor"],
                                            ["hologramPanelGlowColor", "hologramPanelGlowColor"],
                                            ["hologramPedestalColours", "hologramPedestalColours"],
                                            ["hologramPedestalOutlineColor", "hologramPedestalOutlineColor"],
                                            ["hologramPedestalInlineColor", "hologramPedestalInlineColor"],
                                            ["hologramPedestalVolumeColor", "hologramPedestalVolumeColor"],
                                            ["hologramPedestalGlowColor", "hologramPedestalGlowColor"]])
                    if (typeof parameters[key] === "string") merged[target] = parameters[key]
                merged.panelPicture = root.picture
                // All the way round.
                if (isFinite(root.cameraPitch)) merged.cameraPitch = Math.max(-180, Math.min(180, root.cameraPitch))
                return merged
            }),
            sceneResources: Qt.binding(function() {
                return root.themeDefinition && root.themeDefinition.scene3DResources || null
            }),
            textureSource: Qt.binding(function() {
                const definition = root.themeDefinition || ({})
                return ThemeStates.assetUrl(definition, (definition.scene3D || ({})).texture)
            }),
            entryGeometry: Qt.binding(function() { return root.entryGeometry }),
            restEntryCentres: Qt.binding(function() { return root.restEntryCentres }),
            // A decoration is worn in a generated platform's place.
            decoration: Qt.binding(function() { return root.decoration }),
            decorationChoices: Qt.binding(function() { return root.decorationChoices }),
            decorationAnimated: Qt.binding(function() { return root.decorationAnimated }),
            decorationSpeed: Qt.binding(function() { return root.decorationSpeed }),
            bladesOut: Qt.binding(function() { return root.bladesOut }),
            iconMotionMayGlow: Qt.binding(function() { return root.iconMotionMayGlow }),
            layoutTrackRadius: Qt.binding(function() { return Number(root.geometry.radius || 0) }),
            iconCellSize: Qt.binding(function() { return Number(root.geometry.iconSize || 52) }),
            // An edge panel's screen edge, which its straight platform tilts
            // away from, and its thickness; empty and 0 for a free panel.
            screenEdge: Qt.binding(function() { return root.decorationEdge }),
            panelThickness: Qt.binding(function() { return root.edgePanelThickness }),
            // As set, for a panel its decoration may make thicker.
            setThickness: Qt.binding(function() {
                return root.decorationPanelThickness <= 0 ? 0
                    : root.decorationSetThickness > 0 ? root.decorationSetThickness : root.decorationPanelThickness
            }),
            decorationLine: Qt.binding(function() { return root.edgeDecorationLine }),
            hiltBefore: Qt.binding(function() { return Number(root.geometry.hiltBefore || -1) }),
            appearance: Qt.binding(function() { return root.appearance }),
            customColor: Qt.binding(function() { return root.customColor }),
            entryVisuals: Qt.binding(function() { return root.entryVisuals }),
            entryRowModel: Qt.binding(function() { return root.entryRowModel }),
            layoutAngle: Qt.binding(function() { return root.layoutAngle }),
            collapseProgress: Qt.binding(function() { return root.collapseProgress }),
            mechanism: Qt.binding(function() { return root.mechanism }),
            hovered: Qt.binding(function() { return root.hovered }),
            reducedMotion: Qt.binding(function() { return root.reducedMotion }),
            glowIntensity: Qt.binding(function() { return root.glowIntensity }),
            quality: Qt.binding(function() { return root.sceneQuality }),
            panelOpacity: Qt.binding(function() { return root.panelOpacity }),
            sceneConcealed: Qt.binding(function() { return root.sceneConcealed }),
            sceneResting: Qt.binding(function() { return root.sceneResting }),
            editMode: Qt.binding(function() { return root.sceneEditMode })
        })
    }
    Component.onCompleted: {
        windowHeld = !Window.window
        if (true3DWanted) {
            synchronizeScene()
            true3DLoaded = true
        }
        holdHologramClock(panelHologramMoving)
    }

    // The flat look and its decoration, in a holder that fades them out
    // over the last pixels before a window's edge they cannot pass; while
    // nothing fades it is this loader's own box with no layer.
    Item {
        id: glowFadeHolder
        objectName: "panel-glow-fade"

        x: root.glowFades ? root.glowFade.rect.x : 0
        y: root.glowFades ? root.glowFade.rect.y : 0
        width: root.glowFades ? root.glowFade.rect.width : root.width
        height: root.glowFades ? root.glowFade.rect.height : root.height
        layer.enabled: root.glowFades
        layer.effect: root.shaded ? panelFadeEffect : null

        // A layer leaves out whatever lies outside its item, so both looks'
        // layers are as large as what they draw, which reaches past the
        // panel's box: a flat look's own halo, and a decoration.
        Item {
            objectName: "procedural-surface-layer"
            readonly property real room: proceduralRenderer.item ? proceduralRenderer.item.haloRoom : 0

            x: -room - glowFadeHolder.x
            y: -room - glowFadeHolder.y
            width: root.width + 2 * room
            height: root.height + 2 * room
            visible: !root.skinnedReady && !root.bakedReady && !root.true3DReady && !root.decorationActive
            layer.enabled: (root.flatGlowActive || root.panelHologramDrawn) && visible
            layer.effect: root.panelLayerEffect

            Loader {
                id: proceduralRenderer
                objectName: "procedural-surface-fallback"

                x: parent.room
                y: parent.room
                width: root.width
                height: root.height
                sourceComponent: proceduralComponent
            }
        }

        // A decoration lights itself; a holographic panel's is drawn as
        // light through this layer.
        Item {
            objectName: "panel-decoration-layer"
            x: -root.decorationReach.left - glowFadeHolder.x
            y: -root.decorationReach.top - glowFadeHolder.y
            width: root.width + root.decorationReach.left + root.decorationReach.right
            height: root.height + root.decorationReach.top + root.decorationReach.bottom
            layer.enabled: root.panelHologramDrawn && decorationRenderer.visible && root.decorationActive
            layer.effect: root.panelLayerEffect

            Loader {
                id: decorationRenderer
                objectName: "panel-decoration-renderer"

                x: root.decorationReach.left
                y: root.decorationReach.top
                width: root.width
                height: root.height
                active: root.decorationActive
                sourceComponent: decorationComponent
            }
        }
    }

    Loader {
        id: skinnedRenderer

        anchors.fill: parent
        active: root.skinnedRequested && root.themeUsable
        sourceComponent: skinnedComponent
        visible: root.skinnedReady
        layer.enabled: (root.flatGlowActive || root.panelHologramDrawn) && visible
        layer.effect: root.panelLayerEffect
    }

    Loader {
        id: true3DRenderer
        anchors.fill: parent
        active: root.true3DLoaded
        asynchronous: root.seen
        visible: root.true3DReady
        onLoaded: item.transformEdited.connect(root.sceneTransformEdited)
    }

    Loader {
        id: bakedRenderer

        anchors.fill: parent
        active: root.bakedRequested && root.themeUsable
        sourceComponent: bakedComponent
        visible: root.bakedReady
        layer.enabled: (root.flatGlowActive || root.panelHologramDrawn) && visible
        layer.effect: root.panelLayerEffect
    }

    Component {
        id: proceduralComponent

        PanelProcedural2D {
            layout: root.layout
            geometry: root.geometry
            layoutAngle: root.layoutAngle
            restingAngle: root.restingAngle
            polygonSides: root.polygonSides
            appearance: root.appearance
            picture: root.picture
            pictureDepth: root.pictureDepth
            paperRelief: root.paperRelief
            paperThickness: root.paperThickness
            pictureRaisesDark: root.pictureRaisesDark
            pictureLevel: root.pictureLevel
            pictureContrast: root.pictureContrast
            pictureSmoothing: root.pictureSmoothing
            customColor: root.customColor
            lightningBackground: root.lightningBackground
            glowIntensity: root.glowIntensity
            lookMotionSpeed: root.lookMotionSpeed
            lookPalette: root.lookPalette
            panelOpacity: root.panelOpacity
            motionTracks: root.motionTracks
            sparkleIntensity: root.sparkleIntensity
            reducedMotion: root.reducedMotion
            sceneConcealed: root.sceneConcealed || root.sceneResting
        }
    }

    Component {
        id: decorationComponent

        PanelDecoration2D {
            decoration: root.decoration
            choices: root.decorationChoices
            animated: root.decorationAnimated
            motionSpeed: root.decorationSpeed
            bladesOut: root.bladesOut
            buttonMotion: root.buttonMotion
            buttonPointed: root.buttonPointed
            buttonPressed: root.buttonPressed
            buttonsOut: root.buttonsOut
            buttonOpened: root.buttonOpened
            edge: root.decorationEdge
            barWindow: root.decorationWindow
            barHiltAt: root.decorationHiltAt
            hiltHeld: root.decorationHiltHeld
            hiltNudge: root.decorationHiltNudge
            hiltShare: root.decorationHiltShare
            slideWay: root.decorationSlide
            panelThickness: root.decorationPanelThickness
            setThickness: root.decorationSetThickness
            iconCentres: root.iconCentres
            layout: root.layout
            geometry: root.geometry
            layoutAngle: root.layoutAngle
            restingAngle: root.restingAngle
            polygonSides: root.polygonSides
            panelOpacity: root.panelOpacity
            motionTracks: root.motionTracks
            reducedMotion: root.reducedMotion
            sceneConcealed: root.sceneConcealed || root.sceneResting
        }
    }

    Component {
        id: bakedComponent

        PanelBaked25D {
            themeDefinition: root.themeDefinition
            trackMetrics: root.trackMetrics
            presentationState: root.presentationState
            transitionState: root.transitionState
            presentationProgress: root.presentationProgress
            hovered: root.hovered
            tintColor: root.tintColor
            glowIntensity: root.glowIntensity
            reducedMotion: root.reducedMotion
            sceneConcealed: root.sceneConcealed || root.sceneResting
            panelOpacity: root.panelOpacity
        }
    }

    Component {
        id: skinnedComponent

        PanelSkin2D {
            themeDefinition: root.themeDefinition
            orientation: root.layout === "vertical"
                ? "vertical" : root.layout === "horizontal"
                    ? "horizontal" : "free"
            presentationState: root.presentationState
            transitionState: root.transitionState
            presentationProgress: root.presentationProgress
            hovered: root.hovered
            tintColor: root.tintColor
            glowIntensity: root.glowIntensity
            reducedMotion: root.reducedMotion
            sceneConcealed: root.sceneConcealed || root.sceneResting
            panelOpacity: root.panelOpacity
            motionTracks: root.motionTracks
        }
    }
}
