import QtQuick
import QtQuick.Window
import QtQuick3D
import "../GizmoMath.js" as GizmoMath
import "../LayoutEngine.js" as LayoutEngine
import "../PlatformGeometry.js" as PlatformGeometry
import "../DecorationCatalogue.js" as DecorationCatalogue
import "../DecorationScene.js" as DecorationScene
import "../HologramLook.js" as HologramLook
import "../IconSolid.js" as IconSolid
import ".."
import ArchDock.Decorations3D 1.0

// The true-3D panel renderer (Qt Quick 3D), loaded only when the system can
// draw it. It draws the theme's own platform mesh, or a platform generated
// along the panel's layout in the look's colours, with every icon standing
// upright on a pedestal and facing the viewer. It projects each icon back to
// the screen for input, popup anchors and the folder curve, runs the 3D
// parts of opening and closing, and in desktop edit mode carries the
// move, rotate and scale handles and lets the body be dragged to tilt it.
Item {
    id: root

    required property var sceneDefinition
    required property var sceneResources
    property url textureSource: ""
    property var entryGeometry: []
    property var entryVisuals: []
    // The entries' rows (PanelScene.entryRowModel), one node for each: the
    // same rows as the flat delegates', so both always agree.
    property QtObject entryRowModel: null
    property string quality: "medium"
    property real panelOpacity: 1
    property bool sceneConcealed: false
    // The panel cannot be seen but stays drawn (covered, or its bar hidden):
    // every motion rests; the view stays as it is and takes input.
    property bool sceneResting: false
    // Set by its loader just before it lets the scene go (PanelSurfaceLoader,
    // when 3D is switched off in place): every texture drawn from a live
    // item lets go of it first, and the view hides, a few frames before the
    // scene itself goes, so Qt Quick 3D never refreshes a layer that is
    // being freed.
    property bool releasing: false
    property real layoutAngle: 0
    property real collapseProgress: 0
    property string mechanism: "open"
    // A radial collapse closes the platform toward its centre like an iris,
    // while the theme's declared parts make their own moves, and stops at a
    // small ring the pointer can still find to open the panel again.
    readonly property real radialCollapseKept: 0.2
    readonly property real radialCollapseScale: mechanism === "collapse-radial"
        ? 1 - (1 - radialCollapseKept) * Math.max(0, Math.min(1, collapseProgress)) : 1
    property bool hovered: false
    property bool reducedMotion: false
    property real glowIntensity: 1
    // A panel decoration (DecorationCatalogue.js) worn in a generated
    // platform's place (PanelDecoration3D), with the viewer's colours, its
    // light animations on or off and their speed.
    property string decoration: ""
    property var decorationChoices: ({})
    property bool decorationAnimated: true
    property real decorationSpeed: 1
    // How much of the decoration's blades of light is out of their hilt
    // (PanelScene.bladesOut), and where they are in this item's pixels.
    property real bladesOut: 1
    readonly property var decorationBlades: decorationWanted ? platformDecoration.blades.map(function(blade) {
        return Object.assign({}, blade, { x: blade.x + root.width / 2, y: blade.y + root.height / 2 })
    }) : []
    readonly property var decorationHilt: decorationShown ? platformDecoration.hiltSeen : null
    readonly property bool motionAllowed: rendererReady && !sceneConcealed && !sceneResting && visible
        && panelOpacity > 0
    readonly property bool inputAllowed: rendererReady && !sceneConcealed && visible && panelOpacity > 0
    readonly property real emissionScale: Math.max(0, Math.min(2, glowIntensity)) * (hovered ? 1.18 : 1)
    readonly property var panelParts: partsForScope("panel")
    readonly property var entryParts: partsForScope("entry")
    readonly property bool partsReady: {
        const definitions = (sceneDefinition || ({})).parts || []
        const data = (sceneResources || ({})).parts || []
        return definitions.length === data.length && data.every(function(part) {
            return part && part.mesh && part.mesh.format === "org.archdock.mesh"
                && part.material && part.material.format === "org.archdock.material"
        })
    }

    // Quality: low draws at three quarters of the size without smoothing;
    // medium (the default) at full size with multisampling; high at full
    // size, supersampled at four times the pixels, so edges, textures and
    // the stands are not pixelly at the cost of every redraw.
    readonly property string effectiveQuality:
        ["low", "medium", "high"].includes(quality) ? quality : "medium"
    // On a scaled display it draws the display's own pixels, not the scaled
    // ones: at 200% twice as many each way (`pixelRatio`).
    readonly property real pixelRatio: Math.max(1, Number(root.Window.window ? root.Window.window.devicePixelRatio : Screen.devicePixelRatio) || 1)
    readonly property real resolutionScale: (effectiveQuality === "low" ? 0.75 : 1) * pixelRatio
    // Medium draws as large as high does (a wide edge panel stays sharp);
    // only its smoothing is lighter.
    readonly property int textureLimit: Math.min(4096, Math.round((effectiveQuality === "low" ? 1024 : 2048) * pixelRatio))
    readonly property real boundedScale: Math.min(resolutionScale,
        textureLimit / Math.max(1, viewWidth, viewHeight))
    // How many of its pixels lie where one does on a display that is not
    // scaled: what is measured in pixels, a glow's reach or the lines across a
    // hologram, is that much more of them.
    readonly property real finerPixels: Math.max(1, boundedScale / (effectiveQuality === "low"
        ? Math.min(0.75, 1024 / Math.max(1, viewWidth, viewHeight)) : Math.min(1, 2048 / Math.max(1, viewWidth, viewHeight))))
    readonly property int targetWidth: Math.max(1, Math.ceil(viewWidth * boundedScale))
    readonly property int targetHeight: Math.max(1, Math.ceil(viewHeight * boundedScale))
    // No box. The view is drawn past the panel's own box by as far as the
    // scene reaches out of it - scaled, tilted, moved, an icon magnified, the
    // handles while editing - by the same amount on opposite sides, so the
    // camera stays on the panel's centre, and its field of view widens by as
    // much, so nothing moves on the screen. The reach is measured after each
    // frame in which something moved (updateOverflow); the margin grows in
    // steps with one to spare and gives back only when two are free, so a
    // turning or scaling scene does not make a new picture every frame. It
    // stops at the screen's size: past that nothing could be seen.
    property real overflowX: 0
    property real overflowY: 0
    readonly property real viewWidth: width + 2 * overflowX
    readonly property real viewHeight: height + 2 * overflowY
    // Where the scene is drawn, in the panel's own coordinates.
    readonly property rect drawnBounds: Qt.rect(-overflowX, -overflowY, viewWidth, viewHeight)
    // The panel's field of view, and the camera's, which shows the panel's
    // box through that field with the margins around it.
    readonly property real panelFieldOfView: edgePanel ? 40 : bounded("fieldOfView", 40, 20, 70)
    // An edge panel's field of view spans its thickness, so a left or right
    // panel is seen as a top or bottom one is.
    readonly property real viewFieldOfView: edgePanel
        ? Math.atan(viewHeight / 2 / cameraDistance) * 360 / Math.PI
        : Math.atan(Math.tan(panelFieldOfView * Math.PI / 360)
            * viewHeight / Math.max(1, height)) * 360 / Math.PI
    // A look whose theme ships no 3D mesh stands on a platform generated from
    // the panel's own layout (`sceneDefinition.generated`), in the look's own
    // colours: the palette sampled from its artwork when it is drawn from
    // artwork, or the colours its 2D surface is drawn with.
    property real layoutTrackRadius: 0
    // The icon cell's size in the same pixels as the track radius.
    property real iconCellSize: 52
    // The screen edge an edge panel stands on (Plasma's panel or an Arch
    // Dock bar), empty for a free panel. An edge panel stands on a straight
    // platform as large as the panel, tilted about the screen's edge so its
    // far side goes into the screen toward the middle; its tilt and its
    // render quality are its settings on Panel Studio's 3D page, and its
    // turn, place, size, field of view, thickness, bend and fold are set for
    // it here. A free panel's scene is not touched by any of this.
    property string screenEdge: ""
    readonly property bool edgePanel: ["top", "bottom", "left", "right"].includes(screenEdge)
    readonly property bool edgeStanding: screenEdge === "left" || screenEdge === "right"
    // How thick the edge panel itself is: this scene is deeper (room for
    // magnification) and centred across it. 0 where it is not known.
    property real panelThickness: 0
    // How thick a panel Plasma holds was set to be; its decoration may make
    // it thicker (thicknessWanted). 0 for one that does not grow.
    property real setThickness: 0
    readonly property bool edgeGrows: edgePanel && setThickness > 0 && panelThickness > 0
        && decoration.length > 0 && generatedSpec !== null
    // Its size across the edge and along it.
    readonly property real edgeAcross: Math.max(1, edgeGrows ? panelThickness
        : Math.min(edgeStanding ? width : height, panelThickness > 0 ? panelThickness : Infinity))
    // How much of it the platform and the icons' stands take: all of it, but
    // for what a decoration makes it thicker by.
    readonly property real edgeBand: edgeGrows ? Math.max(1, Math.min(edgeAcross, setThickness)) : edgeAcross
    readonly property real edgeAlong: Math.max(1, edgeStanding ? height : width)
    // How far it tilts, and which way: 0 faces the viewer; above 0 its side
    // toward the screen's middle goes into the screen, below 0 its side on
    // the screen's edge does, the panel leaning the other way. At 60 degrees
    // either way its icons still fit in the panel.
    readonly property real edgeTiltLimit: 60
    readonly property real edgeTilt: edgePanel && !decorationRound
        ? Math.max(-edgeTiltLimit, Math.min(edgeTiltLimit, bounded("cameraPitch", 25, -180, 180))) : 0
    // The platform's band across the panel, in its own units, bevels
    // included; its pixels per unit fill the band's thickness with it.
    readonly property real edgeBandReach: PlatformGeometry.maximumBand
        + (PlatformGeometry.innerBevel + PlatformGeometry.outerBevel) / 2
    readonly property real edgeUnit: edgeBand / 2 / edgeBandReach
    // It is a thin plate: tilted far, a slab's near wall comes into view as
    // large as its top and looks like the top itself, the panel then seeming
    // tilted the other way.
    readonly property real edgePlateThickness: 0.25
    // A blade of light on it may be round instead (Shape), handle and all.
    // What is round looks the same however it is turned about its own length,
    // so the panel then has no tilt.
    readonly property bool decorationRound: edgePanel && decorationWanted
        && String((sceneDefinition || ({})).decorationShape || "flat") === "round"
        && Boolean((DecorationCatalogue.decoration(decoration) || ({})).hilt)
    readonly property real decorationThickness: decorationRound ? 1 : platformThickness
    readonly property var decorationWorn: decorationRound
        ? Object.assign({}, decorationChoices, { shape: "round" }) : decorationChoices
    // The platform's frame, tilted about the panel's edge
    // (PlatformGeometry.edgeFrame): its parts, and as this scene's node takes
    // them.
    readonly property var edgeFrameParts: edgePanel ? PlatformGeometry.edgeFrame(screenEdge, edgeAcross, rowShift,
        edgeTilt, cameraDistance,
        (PlatformGeometry.topHeight - PlatformGeometry.bottomHeight) * edgeUnit * edgePlateThickness,
        PlatformGeometry.topHeight * edgeUnit * edgePlateThickness) : null
    readonly property var edgeFrame: {
        const parts = edgeFrameParts
        if (!parts) return null
        const vector = function(p) { return Qt.vector3d(p[0], p[1], p[2]) }
        return { position: vector(parts.position), pivot: vector(parts.pivot), turn: vector(parts.turn),
                 scale: parts.scale }
    }

    // ---- A decoration on an edge panel -----------------------------------
    // It keeps the size it was designed at round the icons, and the panel
    // makes room for it: thicker for what rises past its band, longer for its
    // ends.
    // The line it is worn along, { from, to } in this item's pixels (the flat
    // panel's own); null: the platform's whole length.
    property var decorationLine: null
    readonly property var decorationBaker: platformDecoration.baker
    // As wide as the decorations were designed round an icon.
    readonly property real decorationHalfWidth: Math.max(6, iconCellSize / 1.7)
    // Into the screen, y down.
    readonly property var edgeOutward: screenEdge === "bottom" ? ({ x: 0, y: -1 }) : screenEdge === "top" ? ({ x: 0, y: 1 })
        : screenEdge === "left" ? ({ x: 1, y: 0 }) : screenEdge === "right" ? ({ x: -1, y: 0 }) : null
    // The box it fills round the icons' line, once it is made.
    readonly property var edgeDecorationBox: edgePanel && decorationWanted
        && platformDecoration.madeDecoration === decoration ? platformDecoration.box : null
    // How far it reaches from that line into the screen and toward its edge:
    // no less than the band itself, on which the icons stand.
    readonly property var edgeRises: {
        const box = edgeDecorationBox, half = decorationHalfWidth
        if (!box) return null
        const down = Math.max(half, -box[1]), up = Math.max(half, box[4])
        const left = Math.max(half, -box[0]), right = Math.max(half, box[3])
        return screenEdge === "bottom" ? ({ out: up, inward: down }) : screenEdge === "top" ? ({ out: down, inward: up })
            : screenEdge === "left" ? ({ out: right, inward: left }) : ({ out: left, inward: right })
    }
    readonly property real edgeDecorationMargin: 4
    // How thick the panel has to be to hold it whole. 0: no thicker than set;
    // -1: not known yet.
    readonly property real thicknessWanted: {
        if (!edgeGrows || !decorationWanted || platformDecoration.errorReason.length > 0) return 0
        if (platformDecoration.madeDecoration !== decoration) return -1
        return edgeRises ? DecorationScene.edgeThickness(edgeRises.out, edgeRises.inward, edgeDecorationMargin,
                                                         setThickness) : 0
    }
    // How far the icons' line stands from the panel's middle, toward the
    // screen's edge, and the same along this item's axis across the panel.
    readonly property real rowShift: edgeGrows && edgeRises
        ? DecorationScene.edgeRowShift(edgeRises.out, edgeRises.inward, edgeDecorationMargin, panelThickness) : 0
    readonly property real rowShiftAcross: screenEdge === "bottom" || screenEdge === "right" ? rowShift : -rowShift
    // Where it is seen, from this item's middle (y down).
    readonly property var edgeDecorationSeen: {
        const box = edgeDecorationBox
        if (!box || !decorationShown || !edgeFrameParts) return null
        const top = edgeFrameParts.pivot[2]
        return PlatformGeometry.edgeSeenBox(edgeFrameParts, cameraDistance,
            [box[0], box[1], top, box[3], box[4], top + Math.max(0, box[5]) * decorationThickness])
    }
    onEdgeDecorationSeenChanged: hitTestsChanged()
    // How far its ends reach past this scene along the panel, measured
    // against the length it was last made for; null until it is drawn.
    property real edgeMadeAlong: 0
    Connections {
        target: platformDecoration.baker
        function onBaked() {
            root.edgeMadeAlong = root.edgeAlong
            // A free panel's view is measured again round what was made.
            root.hitTestsChanged()
        }
    }
    readonly property var edgeDecorationReach: {
        const seen = edgeDecorationSeen, half = edgeMadeAlong / 2
        if (!seen || !(half > 0)) return null
        const past = function(reach) { return Math.max(0, Math.ceil(reach - half)) }
        return edgeStanding ? ({ left: 0, right: 0, top: past(-seen.top), bottom: past(seen.bottom) })
                            : ({ left: past(-seen.left), right: past(seen.right), top: 0, bottom: 0 })
    }
    property string appearance: ""
    property string customColor: ""
    readonly property var materialNames: ["glass", "crystal", "neon", "minimal", "plasma", "lightning", "aurora", "lime",
        "floating-glass", "metallic", "futuristic", "organic", "platform", "plate", "pedestal", "river", "magma", "picture"]
    // Pictures the user imported for the "picture" look: the platform's
    // and the stands', Arch Dock's copies of them.
    readonly property string panelPicture: String((sceneDefinition || ({})).panelPicture || "")
    readonly property string pedestalPicture: String((sceneDefinition || ({})).pedestalPicture || "")
    // A look's texture: its own file, in its palette, or for "picture" the
    // imported picture.
    function lookTextureSource(look, palette, picture) {
        if (look === "picture")
            return picture
        return Qt.resolvedUrl("../materials/" + LayoutEngine.lookTexture(look, palette) + ".png")
    }
    // Picture without a picture is the theme's own look.
    readonly property string materialLook: materialNames.includes(String(sceneDefinition.materialLook))
        && (String(sceneDefinition.materialLook) !== "picture" || panelPicture.length)
        ? String(sceneDefinition.materialLook) : "theme"
    readonly property string materialColour: PlatformGeometry.parseColour(sceneDefinition.materialColor)
        ? String(sceneDefinition.materialColor) : ""
    // Theme on a generated platform is the flat look's own surface: its
    // translucency, metal, roughness, glow and texture, so that turning 3D on
    // keeps the design made flat; a look's
    // sampled palette only colours it.
    readonly property string effectiveMaterialLook: materialLook !== "theme" ? materialLook
        : generatedSpec && !textureRequired
            ? LayoutEngine.themeStyle(appearance, "", 48).material : "theme"
    // Picture without a picture is the panel's own look.
    readonly property string textureChoice: ["theme", "none"].concat(materialNames)
        .includes(String(sceneDefinition.materialTexture))
        && (String(sceneDefinition.materialTexture) !== "picture" || panelPicture.length)
        ? String(sceneDefinition.materialTexture) : "theme"
    readonly property string textureMaterial: textureChoice === "none" ? ""
        : textureChoice !== "theme" ? textureChoice
        : materialLook !== "theme" ? materialLook
        : generatedSpec && !textureRequired
            ? LayoutEngine.themeStyle(appearance, "", 48).material : ""
    readonly property url materialTextureSource: textureMaterial.length
        ? lookTextureSource(textureMaterial, lookPalette(textureMaterial, "panel"), panelPicture) : ""
    readonly property url materialNormalSource: textureMaterial.length && textureMaterial !== "picture"
        ? Qt.resolvedUrl("../materials/" + textureMaterial + "-normal.png") : ""
    // The energy looks flow round the band while the scene is animated.
    readonly property real flowOffset: flow.phase
    // How fast an animated look moves (its Flow speed or Strike rate).
    readonly property real motionPace: bounded("lookMotionSpeed", 1, 0.1, 3)
    SteadyPhase {
        id: flow
        // Without a texture there is nothing to flow.
        running: root.materialAnimationActive && root.textureMaterial.length > 0
        // Lava creeps; the other looks flow.
        duration: (root.moltenFlow ? 26000 : 9000) / root.motionPace
    }
    // A texture that is being replaced keeps the scene ready: while the new
    // file loads, the platform keeps drawing (without that texture for a
    // moment) instead of the whole panel falling back to its flat renderer,
    // with the icons on the flat ring, and coming back once the file is in.
    // Only a scene that has drawn complete once is kept this way; the first
    // readiness still waits for every resource.
    property bool shownOnce: false
    readonly property bool materialTextureReady: !textureMaterial.length
        || (clearLooks.includes(textureMaterial) ? panelLightning.ready : materialImage.status === Image.Ready)
        || (shownOnce && materialImage.status !== Image.Error)
    // A picture holds still: it does not flow or breathe like a look's own
    // texture.
    readonly property bool lookAnimated: effectiveMaterialLook !== "theme"
        && textureMaterial !== "picture"
        && LayoutEngine.themeStyle(effectiveMaterialLook, "", 48).animated
        && motionAllowed && visible && !sceneConcealed && !reducedMotion
    // Whether the panel's own look is seen: with a decoration in the
    // platform's place, only on a theme's own parts for each entry and on
    // stands of another look that take the panel's texture. Unseen it rests,
    // or the scene would be drawn again and again for nothing.
    readonly property bool panelLookSeen: !decorationShown || entryParts.length > 0
        || (pedestalOwnMaterial && standsSeen && pedestalTextureLook === "panel")
    readonly property bool materialAnimationActive: lookAnimated && panelLookSeen
    // With all animations off it rests at its least, as after a start. A
    // panel out of sight keeps the moment it was at.
    readonly property real materialPulse: reducedMotion ? 0 : breath.beat
    SteadyPhase {
        id: breath
        // The looks whose light it is (energyStrength). Stands in a glowing
        // look of their own breathe with it as well, under a decoration too.
        running: (root.materialAnimationActive && ["neon", "plasma", "aurora", "futuristic"].includes(root.effectiveMaterialLook))
            || (root.lookAnimated && root.pedestalOwnMaterial && root.standsSeen
            && ["neon", "plasma", "aurora", "futuristic", "magma"].includes(root.pedestalMaterialLook))
        duration: 4800 / root.motionPace
    }
    // An energy look's light: the energy looks breathe; lightning flickers
    // and flashes brighter than white when it strikes, which a glow spreads.
    function energyStrength(look) {
        return look === "lightning" ? 0.22 + 1.5 * lightningFlash : 0.35 + materialPulse * 0.45
    }
    // Lightning: at random moments it strikes - a flash
    // that dies away in a fifth of a second, its bolts jumping to another
    // place along the band - or flickers faintly between strikes. Off under
    // reduced motion and while the panel is hidden.
    readonly property bool lightningInScene: [panelLookSeen ? effectiveMaterialLook : "",
        panelLookSeen ? textureMaterial : "", standsSeen ? pedestalMaterialLook : "",
        standsSeen ? pedestalTextureLook : ""].includes("lightning")
    readonly property bool lightningActive: lightningInScene && motionAllowed && visible
        && !sceneConcealed && !reducedMotion
    property real lightningFlash: 0
    property real lightningShift: 0
    onLightningActiveChanged: if (!lightningActive) { flashFade.stop(); lightningFlash = 0 }
    Timer {
        id: lightningTimer
        interval: 120
        repeat: true
        running: root.lightningActive
        onTriggered: {
            interval = Math.round((60 + Math.random() * 520) / root.motionPace)
            if (Math.random() < 0.28) {
                root.lightningShift = Math.random()
                flashFade.stop()
                root.lightningFlash = 0.75 + Math.random() * 0.25
                flashFade.start()
            } else if (!flashFade.running) {
                root.lightningFlash = Math.random() * 0.3
            }
        }
    }
    NumberAnimation {
        id: flashFade
        target: root
        property: "lightningFlash"
        to: 0
        duration: 200
        easing.type: Easing.OutQuad
    }
    readonly property var generatedSpec: (sceneDefinition || ({})).generated || null
    readonly property var generatedShape: !generatedSpec ? null
        : edgePanel ? { kind: "bar", vertical: edgeStanding, length: edgeAlong / 2 / edgeUnit }
        : PlatformGeometry.shapeForLayout(generatedSpec.layout, generatedSpec.polygonSides)
    readonly property var shapedPalette: materialColour.length || materialLook !== "theme"
        ? PlatformGeometry.paletteFromStyle(LayoutEngine.themeStyle(
            materialLook === "theme" ? appearance : materialLook, materialColour, 48))
        : generatedSpec && generatedSpec.palette ? generatedSpec.palette
        : PlatformGeometry.paletteFromStyle(LayoutEngine.themeStyle(appearance, customColor, 48))
    // A platform wearing a material (an aurora, plasma, water) wears it the
    // same all round: its walls, rims and underside in the top's colour, so
    // the material shows on its sides too and no lighter rim draws a line
    // between them.
    readonly property var generatedPalette: !shapedPalette || textureChoice === "none" || !textureMaterial.length
        ? shapedPalette
        : Object.assign({}, shapedPalette, { wall: shapedPalette.top, rim: shapedPalette.top,
                                             under: shapedPalette.top })
    // The platform is rebuilt only when what it is built from changes: a
    // string compares by value, so an edit elsewhere in the scene's
    // definition leaves the mesh, and the GPU buffers made from it, alone.
    // Platform width: 0 (Auto, the default) makes the band as wide as the
    // flat look's line at the panel's own radius, and the platform as deep in
    // proportion, so the ring turned 3D is the ring that was designed flat.
    readonly property real bandSetting: bounded("band", 0, 0, PlatformGeometry.maximumBand)
    readonly property bool bandAuto: bandSetting < PlatformGeometry.minimumBand
    readonly property real flatLineBand: {
        const style = LayoutEngine.themeStyle(appearance, customColor, 48)
        const radius = layoutTrackRadius > 0 ? layoutTrackRadius : 120
        // Never narrower than a column stand's footprint, mapped onto the
        // platform the way the icons' stand points are (px -> track units).
        const footprint = 0.18 * iconCellSize * Math.min(1, pedestalSize) / radius * PlatformGeometry.trackRadius * 1.1
        // A polygon's mitred corners hold a stand only on a wider band: the
        // old default for a triangle or a square, a little less for a
        // pentagon; a ring or an ellipse is as thin as its line allows.
        const sides = generatedShape && generatedShape.kind === "polygon" ? Number(generatedShape.sides || 6) : 0
        const corners = sides > 0 && sides <= 4 ? 0.11 : sides === 5 ? 0.09 : 0
        return Math.max(PlatformGeometry.minimumBand, footprint, corners, Math.min(PlatformGeometry.maximumBand,
            (Number(style.lineWidth) || 12) / 2 / radius))
    }
    readonly property real resolvedBand: edgePanel ? PlatformGeometry.maximumBand
        : bandAuto ? flatLineBand : bandSetting
    readonly property real platformThickness: edgePanel ? edgePlateThickness : transformValue("thickness", 1, 0.05, 20)
        * (bandAuto ? Math.max(0.4, Math.min(1, resolvedBand / 0.11)) : 1)
    // A platform wearing a picture wears it as a real surface, its
    // brightness its height (PictureRelief), as deep as Relief depth: traced
    // per pixel on any platform, and a generated one's mesh is cut finely
    // enough to rise with it as well.
    readonly property bool pictureRelief: textureMaterial === "picture" && panelPicture.length > 0
    // The panel as a river or as magma: its water or lava flows along the
    // band in a loop (FlowingSurface). Lava creeps.
    readonly property bool flowingSurface: textureMaterial === "river" || moltenFlow
    readonly property bool moltenFlow: textureMaterial === "magma"
    // The water mirrors the icons: each icon's picture again, upside down,
    // at the place on the screen where the icon's mirror image in the
    // band's plane lies, on a sheet the water samples at each point's own
    // place on the screen. The sheet is a plain item (a second 3D view in
    // the scene crashes the scene's teardown), and the mirror images follow
    // the icons' every move through their bindings.
    property bool reflectionsAllowed: true
    readonly property bool waterReflections: flowingSurface && !moltenFlow && reflections && reflectionsAllowed
        && rendererReady && !sceneConcealed && !decorationShown
    // (The mapping functions tell no binding what they read: the transform is
    // read here, so the water's plane follows the panel.)
    readonly property vector3d mirrorNormal: {
        sceneContent.sceneTransform
        return sceneContent.mapDirectionToScene(Qt.vector3d(0, 0, 1)).normalized()
    }
    readonly property vector3d mirrorPoint: {
        sceneContent.sceneTransform
        return sceneContent.mapPositionToScene(Qt.vector3d(0, 0, platformTop))
    }
    function reflectedPoint(p) {
        const n = mirrorNormal
        const o = mirrorPoint
        const d = 2 * ((p.x - o.x) * n.x + (p.y - o.y) * n.y + (p.z - o.z) * n.z)
        return Qt.vector3d(p.x - d * n.x, p.y - d * n.y, p.z - d * n.z)
    }
    // Relief depth 0.8, the default, sinks the gaps 0.08 of the scene's
    // units; 1 is a little deeper, the band never worn thin.
    readonly property real pictureDepth: bounded("panelPictureDepth", 0.8, 0, 1) * 0.1
    // Which parts of the picture stand out: its light ones, or its dark ones;
    // and whether they rise out of the band or the rest sinks into it.
    readonly property bool pictureRaisesDark: String((sceneDefinition || ({})).panelPictureRise || "light") === "dark"
    readonly property bool pictureRisesOut: String((sceneDefinition || ({})).panelPictureDirection || "inward") === "outward"
    // The depth map's regulators: its midtone, the steepness through it,
    // and its blur.
    readonly property real pictureLevel: bounded("panelPictureLevel", 0.38, 0, 1)
    readonly property real pictureContrast: bounded("panelPictureContrast", 0.35, 0, 1)
    readonly property real pictureSmoothing: bounded("panelPictureSmoothing", 0, 0, 1)
    // A picture keeps its own proportions round the band: a wide one
    // repeats fewer times, so it is never squeezed into a square.
    readonly property int pictureRepeats: !generatedPlatform ? 1
        : materialImage.implicitHeight > 0
            ? Math.max(1, Math.round(Number(generatedPlatform.textureRepeats || 1)
                * materialImage.implicitHeight / Math.max(1, materialImage.implicitWidth)))
            : Number(generatedPlatform.textureRepeats || 1)
    readonly property string generatedKey: generatedShape ? JSON.stringify(Object.assign({
        shape: generatedShape, band: resolvedBand,
        bend: edgePanel ? 0 : bounded("bend", 0, -1, 1), palette: generatedPalette,
        allRound: textureChoice !== "none" && textureMaterial.length > 0 }, pictureRelief ? { relief: true } : {})) : ""
    readonly property var generatedPlatform: generatedKey.length > 0
        ? PlatformGeometry.platformFor(generatedKey) : null
    // A decoration is worn in a generated platform's place, along its
    // centre line with the icons where they stand; a Möbius strip, whose
    // band turns over, and a theme's own mesh keep their own look.
    readonly property bool decorationWanted: decoration.length > 0 && generatedPlatform !== null
        && generatedShape !== null && generatedShape.kind !== "mobius"
    readonly property bool decorationShown: decorationWanted && platformDecoration.ready
    onDecorationShownChanged: hitTestsChanged()
    // The decoration, for what follows its lights' levels (level(group)) from
    // another window: an opened folder's stands.
    readonly property var decorationLevels: platformDecoration
    readonly property var decorationRuns: decorationWanted && edgePanel && decorationLine ? [{ closed: false,
            samples: Array.from({ length: 72 }, function(unused, index) {
                const from = decorationLine.from, to = decorationLine.to, t = index / 71
                return { c: platformPlace(from.x + (to.x - from.x) * t - width / 2,
                                          height / 2 - from.y - (to.y - from.y) * t) }
            }) }]
        : decorationWanted ? hiltAtTop(PlatformGeometry.centreLine(generatedShape, 96, generatedPlatform.track,
            Math.max(PlatformGeometry.minimumBand, Math.min(PlatformGeometry.maximumBand, resolvedBand))
            + PlatformGeometry.outerBevel))
        : []
    // A ring's centre line starts at its right, the row round it, which parts
    // for a hilt in the middle of a blade, at its top. The hilt stands where
    // the line starts, so for such a blade it starts at the top too.
    function hiltAtTop(runs) {
        const hilt = (DecorationCatalogue.decoration(decoration) || ({})).hilt
        if (!hilt || hilt.at !== "middle" || generatedShape.kind !== "ring") return runs
        return runs.map(function(run) {
            const round = run.samples.slice(0, -1), quarter = Math.round(round.length / 4)
            const turned = round.slice(quarter).concat(round.slice(0, quarter))
            return Object.assign({}, run, { samples: turned.concat([turned[0]]) })
        })
    }
    // The icons' places at rest in the panel's own pixels (PanelScene's
    // restEntryCentres): the decoration is worked out round them once. The
    // icons travel over it as they turn round the dock; their drawn places
    // (entryGeometry) move every frame and would start the bake over each
    // time, so it never ended while the dock turned.
    property var restEntryCentres: []
    // How many of them stand before a hilt slid out of the middle of a
    // straight row, -1 with it in the middle.
    property int hiltBefore: -1
    readonly property var decorationIconPoints: decorationWanted && generatedPlatform ? restEntryCentres.map(function(centre) {
        return platformPlace(Number(centre.x) - width / 2, height / 2 - Number(centre.y))
    }) : []
    // Where on a generated platform an icon stands whose place in the flat
    // layout is (x, y) pixels from the panel's centre: carried onto the
    // layout's track, or on an edge panel's straight platform just where it
    // is.
    function platformPlace(x, y) {
        return edgePanel ? [x / platformScale, y / platformScale]
            : PlatformGeometry.standPoint(x, y, layoutTrackRadius, generatedPlatform.track)
    }
    // How far an icon stands raised on the decoration under it, in the
    // scene's pixels (its height there, Thickness stretching it).
    function decorationLift(index) {
        if (!decorationShown) return 0
        return Number((platformDecoration.iconHeights || [])[index] || 0) * decorationThickness
    }
    // A theme's own mesh wearing a picture is cut finely enough for its
    // relief to be real geometry.
    readonly property var themeReliefMesh: pictureRelief && !generatedSpec
        ? PlatformGeometry.reliefMesh((sceneResources || ({})).mesh || null, 0.015) : null
    readonly property var basePlatformMesh: generatedSpec ? generatedPlatform
        : themeReliefMesh || (sceneResources || ({})).mesh || null
    readonly property real baseTopHeight: generatedSpec ? PlatformGeometry.topHeight
        : Math.max(0, ...((basePlatformMesh || {}).positions || []).map(p => Number(p[2])))
    readonly property real platformFold: edgePanel ? 0 : bounded("fold", 0, -1, 1)
    readonly property var platformMesh: PlatformGeometry.foldMesh(basePlatformMesh, platformFold, baseTopHeight)
    // A generated platform's pedestals take its top's colour, and its rim
    // glows in the look's glow colour.
    readonly property var platformMaterial: {
        const material = Object.assign({}, (sceneResources || ({})).material || ({}))
        if (generatedSpec && generatedPalette && generatedPalette.top) {
            const top = generatedPalette.top
            material.baseColor = Qt.rgba(top[0], top[1], top[2], 1)
        }
        if (generatedSpec && generatedPalette && generatedPalette.glow) {
            const glow = generatedPalette.glow
            material.rimEmissiveColor = Qt.rgba(glow[0], glow[1], glow[2], 1)
            material.rimEmissiveStrength = Number(generatedPalette.glowStrength || 0)
        }
        if (materialColour.length) material.baseColor = materialColour
        if (effectiveMaterialLook !== "theme") {
            const look = effectiveMaterialLook
            material.metalness = ["metallic", "platform", "plate", "pedestal", "futuristic"].includes(look) ? 0.85 : 0
            material.roughness = ["glass", "floating-glass", "crystal"].includes(look) ? 0.12
                : look === "organic" || look === "minimal" ? 0.85 : 0.38
            material.opacity = LayoutEngine.themeStyle(look, "", 48).alpha
            if (["neon", "plasma", "lightning", "aurora", "futuristic"].includes(look)) {
                material.emissiveColor = materialColour || LayoutEngine.themeStyle(look, "", 48).stroke
                material.emissiveStrength = root.energyStrength(look)
                material.emissiveThroughTexture = true
            }
            // A clear-ground look shows its texture's own colours on a clear
            // ground: no tint, no vertex shades, its rim as strong as its sky.
            if (clearLooks.includes(look) || clearLooks.includes(textureMaterial) || panelRepainted) {
                material.alphaBlend = clearLooks.includes(look) || clearLooks.includes(textureMaterial)
                if (material.alphaBlend) material.rimOpacity = root.panelLookBackground
                material.vertexColours = false
                material.baseColor = materialColour || "#ffffff"
                material.emissiveColor = materialColour || "#ffffff"
            }
        }
        if (textureMaterial === "picture")
            wearPicture(material)
        return mirroring(material)
    }
    // Reflections (Icons > Appearance): one switch for all that mirrors
    // something here - the lamps in every surface, the studio in a
    // decoration, the sky and the icons in the water. On, they are soft and
    // never brighter than white, so no glow, which spreads what is brighter
    // than white, changes them; off, every surface is matt, a metal keeping
    // its dark colour.
    readonly property bool reflections: (sceneDefinition || ({})).reflections !== false
    // As rough as a surface has to be for a lamp's light on it to stay below
    // white, at the key light's brightness: smoother, a flat plate mirrored
    // the lamps as small white dots.
    readonly property real mirrorRoughness: 0.5 * Math.pow(Math.max(1, bounded("keyLightBrightness", 1, 0, 4)), 0.25)
    function mirroring(material) {
        const values = Object.assign({}, material || ({}))
        const metal = Number(values.metalness || 0) > 0
        if (!reflections)
            values.specular = 0
        values.roughness = !reflections && metal ? 1 : Math.max(Number(values.roughness || 0), mirrorRoughness)
        return values
    }
    // The theme's own surface texture, for everything drawn in its material:
    // its meshes map it from above, so a pedestal or a part takes the colour
    // of the platform where it stands.
    readonly property Texture themeTexture: textureChoice === "none" ? null
        : textureMaterial.length ? (materialTextureReady ? selectedMaterialTexture : null)
        : textureRequired && textureReady ? surfaceTexture : null
    // The material's relief map, for meshes that can be lit with it.
    readonly property Texture themeNormalTexture: textureChoice !== "none" && textureMaterial.length
        && materialTextureReady && materialNormalImage.status === Image.Ready ? selectedMaterialNormal : null
    // Turns an icon, from inside the entries' frame, to face the camera: the
    // frame's own rotation undone, the camera's taken.
    // Real 3D icons: how deep each icon's solid is, as a share of the icon's
    // size (0 keeps the flat picture), and how far the solid turns about
    // its upright axis, so its depth shows (the icon still faces the user,
    // turned that much).
    // Only icons set to be 3D (Icons > 3D) are solids: a 3D panel alone
    // keeps them flat pictures. A hologram icon is drawn on a solid, so it
    // shows as it turns; kept flat, its solid is as thin as a card and does
    // not turn to show a depth it has not got.
    readonly property bool iconSolid: (sceneDefinition || ({})).iconSolid === true
    readonly property real iconDepth: !iconSolid ? (iconHologram.on ? 0.02 : 0)
        : iconHologram.on ? Math.max(0.3, bounded("iconDepth", 0.3, 0, 1))
        : bounded("iconDepth", 0.3, 0, 1)
    readonly property real iconTurn: iconSolid ? bounded("iconTurn", 15, -60, 60) : 0
    // How much the light models the icons' volumes (Icon lighting): 0 keeps
    // the picture's own brightness, 1 lets the light alone shape them.
    readonly property real iconLighting: bounded("iconLighting", 0.5, 0, 1)
    readonly property string iconRelief: {
        const word = String((sceneDefinition || ({})).iconRelief || "")
        return word === "block" || word === "rounded" || word === "modelled" ? word : "auto"
    }
    readonly property quaternion iconFacing: entryFrame.sceneRotation.inverted()
        .times(camera.sceneRotation)
    // The stand under every icon (the Pedestals page). It turns with its
    // icon to face the viewer: a horizontal stand seen a little from above,
    // the icon centred over it and floating its Lift above the stand's top,
    // at every camera angle. "auto" is a column in the platform's
    // material, the 3D page's Pedestal height tall, the icon on its top;
    // "none", the default, draws none.
    readonly property var materialLooks: ["glass", "crystal", "neon", "minimal", "plasma", "lightning", "aurora", "lime",
        "floating-glass", "metallic", "futuristic", "organic", "platform", "plate", "pedestal", "river", "magma", "picture"]
    readonly property string pedestalShape: String((sceneDefinition || ({})).pedestalShape || "none").toLowerCase()
    // An Auto stand's column height, in icon sizes: Pedestal height. An edge
    // panel's near camera sees a column reaching toward it ever larger: past
    // 1.2 icon sizes it would be seen as a spike running off the screen with
    // its icon carried along, so there it stands at most that tall (Panel
    // Studio offers it up to there).
    readonly property real autoColumnHeight: bounded("iconElevation", 0.3, 0, edgePanel ? 1.2 : 2)
    readonly property string pedestalKind: pedestalShape === "auto" ? "column"
        : PlatformGeometry.pedestalShapes.includes(pedestalShape) ? pedestalShape : "none"
    readonly property bool pedestalDrawn: pedestalKind !== "none"
        && (pedestalShape !== "auto" || autoColumnHeight > 0)
    readonly property real pedestalSize: bounded("pedestalSize", 1, 0.2, 4)
    readonly property real pedestalThickness: bounded("pedestalThickness", 1, 0.2, 4)
    readonly property real pedestalLift: bounded("pedestalLift", 0.3, 0, 2)
    readonly property real pedestalOpacity: bounded("pedestalOpacity", 1, 0.1, 1)
    readonly property real pedestalGlow: bounded("pedestalGlow", 0, 0, 1)
    // A stand made for a hologram (a projector) wears its own finish in the
    // panel's look's place.
    readonly property var pedestalFinish: String((sceneDefinition || ({})).pedestalMaterial || "panel").toLowerCase()
        === "panel" ? PlatformGeometry.pedestalFinish(pedestalKind) : null
    readonly property string pedestalMaterialLook: pedestalFinish ? pedestalFinish.look
        : String((sceneDefinition || ({})).pedestalMaterial || "panel").toLowerCase()
    readonly property string pedestalTextureChoice: String((sceneDefinition || ({})).pedestalTexture || "material").toLowerCase()
    readonly property string pedestalColour: String((sceneDefinition || ({})).pedestalColor || "")
        || (pedestalFinish ? pedestalFinish.colour : "")
    // A stand wearing a picture of its own stands out in relief as the
    // panel does: its mesh is cut finely and rises by the picture's
    // brightness, in its own units. A stand is small, so its relief is a
    // quarter of its size at the full Relief depth, and its stones stand
    // out of it (Outward) unless told to sink in.
    readonly property bool pedestalPictureRelief: pedestalDrawn && pedestalTextureLook === "picture"
        && pedestalPicture.length > 0
    readonly property real pedestalPictureDepth: bounded("pedestalPictureDepth", 0.8, 0, 1) * 0.25
    readonly property bool pedestalPictureRaisesDark: String((sceneDefinition || ({})).pedestalPictureRise || "light") === "dark"
    readonly property bool pedestalPictureRisesOut: String((sceneDefinition || ({})).pedestalPictureDirection || "outward") === "outward"
    readonly property real pedestalPictureLevel: bounded("pedestalPictureLevel", 0.38, 0, 1)
    readonly property real pedestalPictureContrast: bounded("pedestalPictureContrast", 0.35, 0, 1)
    readonly property real pedestalPictureSmoothing: bounded("pedestalPictureSmoothing", 0, 0, 1)
    readonly property string pedestalAnimation: String((sceneDefinition || ({})).pedestalAnimation || "none").toLowerCase()
    readonly property real pedestalAnimationSpeed: bounded("pedestalAnimationSpeed", 1, 0.1, 5)
    // Picture without a picture is the panel's look.
    readonly property bool pedestalOwnMaterial: pedestalDrawn && pedestalMaterialLook !== "panel"
        && materialLooks.includes(pedestalMaterialLook)
        && (pedestalMaterialLook !== "picture" || pedestalPicture.length)
    // Its look from a little above, in its icon's frame: the top shows.
    readonly property real pedestalTilt: 20
    readonly property var pedestalMesh: PlatformGeometry.pedestalShape(pedestalDrawn ? pedestalKind : "column", 24)
    // Cut finely for its relief, within fewer triangles than the platform
    // (each icon has a stand of its own) and within its share of the triangle
    // limit (standTopAllowance), or a panel with many icons would be drawn flat.
    readonly property var pedestalReliefMesh: pedestalPictureRelief
        ? PlatformGeometry.reliefMesh(pedestalMesh, 0.05, Math.min(6000, standTopAllowance)) : null
    // A stand wearing the panel's decoration (standDecorationShown) has its
    // top cut finely for the decoration's relief to stand out of it, within
    // its share of the triangle limit (standTopAllowance).
    readonly property var pedestalDecorationMesh: standDecorationShown
        ? PlatformGeometry.topReliefMesh(pedestalMesh, standTopAllowance) : null
    readonly property var pedestalShownMesh: pedestalReliefMesh || pedestalDecorationMesh || pedestalMesh
    readonly property real pedestalShapeHeight: PlatformGeometry.pedestalShapeHeight(pedestalKind)
    readonly property int pedestalTriangles: pedestalShownMesh.indexes.length / 3
    // Each shape's width per unit, in icon sizes at Size 1, and its reach.
    readonly property real pedestalShapeScale: PlatformGeometry.pedestalShapeScale(pedestalKind)
    readonly property real pedestalShapeReach: PlatformGeometry.pedestalShapeReach(pedestalKind)
    // Bend tilts a generated band's top across its width (0.9 per unit of
    // bend), so a stand on the centre line would sink into the rim on the
    // high side: the band's rise under the stand's width.
    readonly property real platformBendSlope: generatedSpec && !edgePanel ? Math.abs(bounded("bend", 0, -1, 1)) * 0.9 : 0
    // Its material: the platform's or a look's, in its colour, opacity and
    // glow; its texture: the material's own, none, or a look's.
    readonly property string pedestalTextureLook: pedestalTextureChoice === "material"
        ? (pedestalOwnMaterial ? pedestalMaterialLook : "panel")
        : pedestalTextureChoice === "picture" && !pedestalPicture.length ? "panel"
        : pedestalTextureChoice === "none" || materialLooks.includes(pedestalTextureChoice)
            ? pedestalTextureChoice : "panel"
    // A stand whose look is Same as the panel wears what the panel is seen
    // wearing. On a panel wearing a decoration that is the decoration itself
    // (standsWearDecoration below), or until then and where it is not, the
    // decoration's body as worn (DecorationScene.standFinish), never the
    // platform hidden under it; on a generated platform, the platform's look
    // with its picture laid once across the stand, not the platform's own
    // texture, which is laid many times round the band and moves with it
    // (Lightning's and Aurora's moving skies stay shared).
    readonly property bool pedestalLikePanel: pedestalDrawn && !pedestalOwnMaterial
    readonly property var pedestalDecorationFinish: pedestalLikePanel && decorationShown
        ? DecorationScene.standFinish(decoration, decorationChoices) : null
    // On a free panel the stands wear the decoration itself: a piece of it
    // on each, with its plates, details and lights pulsing with the
    // panel's (StandDecoration3D), once that piece is worked out; until then,
    // and on a panel along a screen edge, the decoration's body as worn. A
    // stand wearing a picture keeps its own.
    readonly property bool standsWearDecoration: pedestalLikePanel && pedestalTextureLook === "panel"
        && decorationShown && !edgePanel && !pedestalPictureRelief
    readonly property bool standDecorationShown: standsWearDecoration && standDecoration.ready
    readonly property string pedestalPanelTexture: !pedestalLikePanel || pedestalTextureChoice !== "material"
            || standDecorationShown ? ""
        : pedestalDecorationFinish ? String(pedestalDecorationFinish.texture || "")
        : generatedSpec && textureMaterial.length && textureMaterial !== "picture" && !panelRepainted
            && !clearLooks.includes(textureMaterial)
            ? LayoutEngine.lookTexture(textureMaterial, "") + ".png" : ""
    // A stand in a decoration's body is lit as the scene lights it, not
    // with the decoration's own studio light, so it is at most half metal:
    // fully metal, a dark stone such as black marble showed nothing at all.
    readonly property var pedestalMaterialData: {
        const finish = pedestalDecorationFinish
        const base = Object.assign({}, pedestalOwnMaterial ? materialForLook(pedestalMaterialLook, pedestalColour)
            : finish ? { baseColor: finish.tint, metalness: Math.min(finish.metal, 0.5), roughness: finish.rough,
                         opacity: 1 }
            : platformMaterial || ({}))
        if (!pedestalOwnMaterial && pedestalColour.length) base.baseColor = pedestalColour
        if (pedestalTextureLook === "picture")
            wearPicture(base)
        base.opacity = Math.min(Number(base.opacity === undefined ? 1 : base.opacity), pedestalOpacity)
        // A palette of its own paints the stand's look in its own colours.
        if (LayoutEngine.lookTexture(pedestalTextureLook, pedestalPalette) !== pedestalTextureLook) {
            base.baseColor = pedestalColour.length ? pedestalColour : "#ffffff"
            base.emissiveColor = base.baseColor
        }
        // A glowing stand is only lit a little from within; its light shines
        // round it from its glow shell (standGlowMaterial), instead of the
        // stand turning one bright colour.
        // A look that is light (neon, plasma, lightning...) keeps its own
        // light through its picture, and a decoration's body stays unlit, as
        // it is on the panel; the halo round either still comes from the
        // shell.
        if (pedestalGlowAmount > 0 && base.emissiveThroughTexture !== true && !finish) {
            base.emissiveColor = Qt.rgba(pedestalGlowRgb[0], pedestalGlowRgb[1], pedestalGlowRgb[2], 1)
            base.emissiveStrength = Math.max(Number(base.emissiveStrength || 0), pedestalGlowAmount * 0.3)
            base.emissiveThroughTexture = false
        }
        return mirroring(base)
    }
    // The stands' glow: how strong, in what colour (the stand's own, or its
    // look's line colour), and the light of its shell - brighter than white
    // by as much as the glow is strong, since the view spreads what is
    // brighter than white round it. The shell stands a little out of the
    // stand on every side, centred on it, and is seen only from inside, so
    // it shows round the stand's edges and never over its faces.
    // A stand wearing a picture does not glow, as stone does not.
    readonly property bool pedestalGlowFits: {
        const fits = function(surface, texture) {
            return LayoutEngine.glowFitsLook(surface) && (texture === "none" || LayoutEngine.glowFitsLook(texture))
        }
        const material = String((sceneDefinition || ({})).materialLook || "theme")
        const panelSurface = material === "theme" ? appearance : material
        const panelTexture = String((sceneDefinition || ({})).materialTexture || "theme")
        if (!pedestalOwnMaterial && !fits(panelSurface, panelTexture === "theme" ? panelSurface : panelTexture))
            return false
        const surface = pedestalOwnMaterial ? pedestalMaterialLook : panelSurface
        return fits(surface, pedestalTextureChoice === "material" ? surface : pedestalTextureChoice)
    }
    readonly property real pedestalGlowAmount: !pedestalDrawn || pedestalTextureLook === "picture" || !pedestalGlowFits ? 0
        : pedestalAnimation === "glow" ? Math.max(0.5, pedestalGlow) : pedestalGlow
    readonly property string pedestalGlowColour: String((sceneDefinition || ({})).pedestalGlowColor || "")
    readonly property var pedestalGlowRgb: PlatformGeometry.parseColour(pedestalGlowColour.length
        ? pedestalGlowColour : pedestalColour.length ? pedestalColour
        : pedestalDecorationFinish && pedestalDecorationFinish.light ? pedestalDecorationFinish.light
        : LayoutEngine.themeStyle(pedestalOwnMaterial ? pedestalMaterialLook : appearance, "", 48).stroke)
        || [0.6, 0.85, 1, 1]
    // A glow's light: its colour brighter than white, by as much as the glow
    // is strong; only the colour's strongest part goes past white, so the
    // halo keeps the colour instead of burning white.
    function glowLight(rgb, amount) {
        const light = (1.35 + 1.3 * amount) / Math.max(0.05, rgb[0], rgb[1], rgb[2])
        return Qt.vector3d(rgb[0] * light, rgb[1] * light, rgb[2] * light)
    }
    readonly property vector3d pedestalGlowLight: glowLight(pedestalGlowRgb, pedestalGlowAmount)
    // The panel's own glow, light round its shape: in its colour or its
    // look's line colour, from a shell of the platform pushed out along its
    // surface, so a ring glows on its inner and outer edges alike. A panel
    // wearing a picture does not glow, as stone does not, nor does a platform
    // with a decoration in its place: the decoration's own lights do.
    readonly property real panelGlowAmount: decorationShown || pictureRelief
        || !LayoutEngine.glowFitsLook(textureMaterial) ? 0 : bounded("panelGlow", 0, 0, 1)
    // On a decoration of plasma the same setting lifts the gas, and the
    // stands' discs of it, from clear threads to a bright light that spreads;
    // as a hologram the panel glows by its own settings.
    readonly property real plasmaGlowAmount: decorationShown && platformDecoration.plasmaShown && !panelHologramShown
        ? bounded("panelGlow", 0, 0, 1) : 0
    readonly property var panelGlowRgb: PlatformGeometry.parseColour(
        String((sceneDefinition || ({})).panelGlowColor || "").length
            ? String(sceneDefinition.panelGlowColor) : materialColour.length ? materialColour
            : LayoutEngine.themeStyle(effectiveMaterialLook !== "theme" ? effectiveMaterialLook : appearance,
                                      customColor, 48).stroke) || [0.6, 0.85, 1, 1]
    readonly property vector3d panelGlowLight: glowLight(panelGlowRgb, panelGlowAmount)
    function extrudedMesh(mesh, distance) {
        if (!mesh || !mesh.positions || !mesh.normals || mesh.normals.length !== mesh.positions.length)
            return null
        return { format: mesh.format, indexes: mesh.indexes, normals: mesh.normals,
                 positions: mesh.positions.map(function(point, index) {
                     const normal = mesh.normals[index]
                     return [Number(point[0]) + Number(normal[0]) * distance,
                             Number(point[1]) + Number(normal[1]) * distance,
                             Number(point[2]) + Number(normal[2]) * distance]
                 }) }
    }
    readonly property var platformGlowMesh: panelGlowAmount > 0
        ? extrudedMesh(platformMesh, 0.02 + 0.04 * panelGlowReach) : null
    // At the top of its range the panel's glow lights the shape itself as
    // well, white-hot at full intensity; below that the look stays and the
    // light is round it.
    readonly property real panelGlowWash: panelGlowAmount > 0.75
        ? Math.pow((panelGlowAmount - 0.75) / 0.25, 2) : 0
    // Just past white: the shape looks white-hot without pouring more light
    // round it than its glow's reach leaves room for.
    readonly property vector3d panelWashLight: {
        const rgb = panelGlowRgb
        const light = 1.15 / Math.max(0.05, rgb[0], rgb[1], rgb[2])
        return Qt.vector3d(rgb[0] * light, rgb[1] * light, rgb[2] * light)
    }
    // Over its faces, not its rim: at full glow the shape still shows its
    // edge.
    readonly property var platformWashMesh: {
        if (panelGlowWash <= 0)
            return null
        const mesh = extrudedMesh(platformMesh, 0.004)
        const rim = Number((platformMesh || ({})).rimOffset || 0)
        if (mesh && rim > 0)
            mesh.indexes = mesh.indexes.slice(0, rim)
        return mesh
    }
    // Light round each icon's picture: its shape, a little larger, brighter
    // than white behind it.
    readonly property real iconGlowAmount: bounded("iconGlow", 0, 0, 1)
    readonly property real iconGlowReach: bounded("iconGlowReach", 0.75, 0, 1)
    readonly property var iconGlowRgb: PlatformGeometry.parseColour(String((sceneDefinition || ({})).iconGlowColor || ""))
        || [0.66, 0.86, 1, 1]
    readonly property vector3d iconGlowLight: glowLight(iconGlowRgb, iconGlowAmount)
    readonly property real iconGlowSpread: 1.04 + 0.1 * iconGlowReach
    // Whether there is any icon at all: a panel with none (new, or only bare
    // places on it) has nothing of theirs to move, and is not drawn again and
    // again for it.
    readonly property bool entriesSeen: entryVisuals.some(function(entry) {
        return Boolean(entry) && Boolean(entry.meshVisualItem)
    })
    // A panel resting as its blade's hilt: its icons and their stands are in
    // the hilt, and nothing of theirs moves.
    readonly property bool entriesInHilt: decorationBlades.length > 0 && bladesOut <= 0
    // Whether there is any stand: one under every place, a bare one too (the
    // picture of an empty panel in Panel Studio); and whether one is seen.
    readonly property bool standsDrawn: pedestalDrawn && entryVisuals.some(Boolean)
    readonly property bool standsSeen: standsDrawn && !entriesInHilt
    // Light round each tile, from a shell of the tile: none while no icon
    // shows a tile, whatever the setting kept, so that the view then takes
    // no blur passes and no room for it.
    readonly property bool tilesShown: entryVisuals.some(function(entry) {
        const visual = entry ? entry.meshVisualItem : null
        return Boolean(visual) && Boolean(visual.tileRenderingEnabled)
    })
    readonly property real tileGlowAmount: tilesShown ? bounded("iconTileGlow", 0, 0, 1) : 0
    readonly property real tileGlowReach: bounded("iconTileGlowReach", 0.75, 0, 1)
    // In its own colour, or else in the one chosen for the tile's border; with
    // neither chosen it is a light blue.
    readonly property var tileGlowRgb: {
        const chosen = sceneDefinition || ({}), border = String(chosen.iconTileBorderColor || "").toLowerCase()
        return PlatformGeometry.parseColour(String(chosen.iconTileGlowColor || ""))
            || (border !== "#94a3b8" ? PlatformGeometry.parseColour(border) : null) || [0.5, 0.83, 1, 1]
    }
    readonly property vector3d tileGlowLight: glowLight(tileGlowRgb, tileGlowAmount)
    readonly property real tileGlowSpread: 1.04 + 0.08 * tileGlowReach
    readonly property real pedestalGlowSpread: standGlowSpread(pedestalGlowReach)
    readonly property vector3d pedestalGlowShift: standShellShift(pedestalGlowSpread)
    // A stand's glow shell, this many times the stand's size at that Glow
    // reach.
    function standGlowSpread(reach) { return 1.06 + 0.08 * reach }
    // Where a stand's shell, `spread` times its size, stands round it.
    function standShellShift(spread) {
        const box = pedestalBox || [0, 0, 0, 0, 0, 0]
        const share = spread - 1
        return Qt.vector3d(-(box[0] + box[3]) / 2 * share, -(box[1] + box[4]) / 2 * share,
                           -(box[2] + box[5]) / 2 * share)
    }
    // A real glow: the view spreads the light of what is brighter
    // than white round it, over the desktop as well - a glowing stand's
    // shell, and the panel's glowing rim or energy look when Glow intensity
    // is turned past 1. Only while something glows: the glow costs a few
    // passes of every frame. Its halo reaches about this far.
    readonly property bool panelGlowing: !decorationShown && glowIntensity > 1.001
        && (Number(platformMaterial.rimEmissiveStrength || 0) > 0
            || Number(platformMaterial.emissiveStrength || 0) > 0)
    // The icons whose animation lights their glow now, and whether the
    // chosen animation can light it at all: the glow pass is kept ready
    // while it can, so it is not switched at every hover; the halo reaches
    // as far as an icon's glow only while one glows.
    property int motionGlowCount: 0
    property bool iconMotionMayGlow: false
    readonly property bool iconMotionGlows: iconMotionMayGlow || motionGlowCount > 0
    readonly property bool bloomWanted: pedestalGlowAmount > 0 || panelGlowing || panelGlowAmount > 0
        || iconGlowAmount > 0 || tileGlowAmount > 0 || (decorationShown && platformDecoration.glows)
        || hologramShown || iconMotionGlows
    // How far a glow reaches out of what glows (Glow reach, 0 to 1): the
    // stands', the panel's, the icons' and the hologram light's own. A view has one glow, so it reaches as far
    // as the farthest that is lit. Each further halving of the blur doubles
    // the reach: three halvings at none, seven at the full reach, six at the
    // default. The halo reaches about the
    // margin given here past what glows.
    readonly property real pedestalGlowReach: bounded("pedestalGlowReach", 0.75, 0, 1)
    readonly property real panelGlowReach: bounded("panelGlowReach", 0.75, 0, 1)
    // The panel's glow as lit now: a holographic panel glows by its own
    // settings (Panels > Hologram), Panels > Glow drawing nothing on it, nor
    // on a decoration without plasma.
    readonly property real litPanelReach: panelHologramShown
        ? (panelHologram.glow > 0 ? panelHologram.glowReach : 0)
        : panelGlowing || panelGlowAmount > 0 || plasmaGlowAmount > 0 ? panelGlowReach : 0
    // The stands' the same (Pedestals > Hologram, else Pedestals > Glow).
    readonly property real litStandReach: standHologramShown
        ? (standHologram.glow > 0 ? standHologram.glowReach : 0)
        : pedestalGlowAmount > 0 ? pedestalGlowReach : 0
    readonly property real bloomReach: Math.max(litStandReach, litPanelReach,
                                                iconGlowAmount > 0 || motionGlowCount > 0 ? iconGlowReach : 0,
                                                tileGlowAmount > 0 ? tileGlowReach : 0,
                                                iconHologram.beam && iconHologram.beamGlow > 0
                                                    ? iconHologram.beamGlowReach : 0)
    readonly property int bloomLevels: 3 + Math.round(4 * bloomReach)
    readonly property real glowReach: bloomWanted ? 12 * Math.pow(2, bloomLevels - 2) : 0
    // The room kept round the view for the halo: as far as the farthest
    // glow lit now, or that the icons' animation may light, so a glow lit
    // by the pointer never resizes the view.
    readonly property real glowRoomReach: Math.max(bloomReach, iconMotionMayGlow ? iconGlowReach : 0)
    readonly property real glowRoom: bloomWanted ? 12 * Math.pow(2, 1 + Math.round(4 * glowRoomReach)) : 0
    // The same for every glow but the icons' animation's (bloomWanted and
    // bloomReach without it). An edge panel's view keeps this room along
    // its length whatever the animation does (edgeAlongPadding).
    readonly property bool glowLitBesidesMotion: pedestalGlowAmount > 0 || panelGlowing || panelGlowAmount > 0
        || iconGlowAmount > 0 || tileGlowAmount > 0 || (decorationShown && platformDecoration.glows)
        || hologramShown
    readonly property real glowReachBesidesMotion: Math.max(litStandReach, litPanelReach,
                                                            iconGlowAmount > 0 ? iconGlowReach : 0,
                                                            tileGlowAmount > 0 ? tileGlowReach : 0,
                                                            iconHologram.beam && iconHologram.beamGlow > 0
                                                                ? iconHologram.beamGlowReach : 0)
    readonly property real glowRoomBesidesMotion: glowLitBesidesMotion
        ? 12 * Math.pow(2, 1 + Math.round(4 * glowReachBesidesMotion)) : 0
    readonly property bool pedestalOwnTexture: pedestalDrawn && (pedestalPanelTexture.length > 0
        || pedestalTextureLook !== "panel" && pedestalTextureLook !== "none")
    readonly property url pedestalTextureSource: pedestalPanelTexture.length
        ? Qt.resolvedUrl("../materials/" + pedestalPanelTexture)
        : pedestalOwnTexture
        ? lookTextureSource(pedestalTextureLook, lookPalette(pedestalTextureLook, "pedestal"), pedestalPicture)
        : ""
    // A decoration's picture has a height map, not a relief map: none.
    readonly property url pedestalNormalSource: pedestalDecorationFinish ? ""
        : pedestalPanelTexture.length ? Qt.resolvedUrl("../materials/" + textureMaterial + "-normal.png")
        : pedestalOwnTexture && pedestalTextureLook !== "picture"
        ? Qt.resolvedUrl("../materials/" + pedestalTextureLook + "-normal.png") : ""
    readonly property Texture pedestalTexture: pedestalTextureLook === "none" ? null
        : pedestalOwnTexture ? ((clearLooks.includes(pedestalTextureLook) ? standLightning.ready
                                 : pedestalImage.status === Image.Ready) ? selectedPedestalTexture : null)
        : pedestalDecorationFinish ? null
        : themeTexture
    readonly property Texture pedestalNormalTexture: pedestalTextureLook === "none" ? null
        : pedestalOwnTexture ? (pedestalNormalImage.status === Image.Ready ? selectedPedestalNormal : null)
        : pedestalDecorationFinish ? null
        : themeNormalTexture
    // The pedestals' motion: one phase for the scene, each entry a little
    // behind the one before it.
    readonly property bool pedestalMotionActive: standsSeen && pedestalAnimation !== "none"
        && motionAllowed && visible && !sceneConcealed && !reducedMotion
    // One loop of the motion is one step of its phase; Float's quarter turn a
    // loop runs on over four loops, so that it ends in a whole turn and never
    // jumps back (as on a flat panel, IconScene).
    readonly property int pedestalLoops: pedestalAnimation === "float" ? 4 : 1
    readonly property real pedestalPhase: pedestalMotion.phase * pedestalLoops
    // The stands' own turn now (degrees): Spin's whole turns, Float's slow
    // quarter turn a loop.
    readonly property real pedestalTurn: !pedestalMotionActive ? 0
        : pedestalAnimation === "spin" ? pedestalPhase * 360
        : pedestalAnimation === "float" ? pedestalPhase * 90 : 0
    SteadyPhase {
        id: pedestalMotion
        running: root.pedestalMotionActive
        duration: root.pedestalLoops * 4000 / Math.max(0.1, root.pedestalAnimationSpeed)
    }
    // Holograms (the Hologram tabs): the icons' solids, the stands and the
    // platform drawn as light (LookMaterial), each icon floating over
    // its projector's light (HologramLight) where that is on, the light
    // leaving a lens (HologramOpening) in the middle of its stand's top or
    // on the platform, the icons turning as Turning says - all on the
    // holograms' one clock, still under reduced motion.
    readonly property var iconHologram: HologramLook.settings(sceneDefinition, "Icon")
    readonly property var iconHologramColours: HologramLook.colours(sceneDefinition, "Icon")
    readonly property var panelHologram: HologramLook.settings(sceneDefinition, "Panel")
    readonly property var panelHologramColours: HologramLook.colours(sceneDefinition, "Panel")
    readonly property var standHologram: HologramLook.settings(sceneDefinition, "Pedestal")
    readonly property var standHologramColours: HologramLook.colours(sceneDefinition, "Pedestal")
    readonly property bool standHologramShown: standHologram.on && standsDrawn
    // The panel's hologram: its platform, or the decoration standing in its
    // place, drawn as light.
    readonly property bool panelHologramShown: panelHologram.on
    readonly property bool hologramShown: (iconHologram.on && entriesSeen) || panelHologramShown || standHologramShown
    // Still while the panel is not seen: concealed, or its window hidden or
    // minimised.
    readonly property bool hologramMoving: hologramShown && (panelHologramShown || !entriesInHilt)
        && motionAllowed && visible && !sceneConcealed
        && Window.visibility !== Window.Hidden && Window.visibility !== Window.Minimized
        && !reducedMotion
    property bool holdingHologramClock: false
    function holdHologramClock(wanted) {
        if (wanted === holdingHologramClock)
            return
        holdingHologramClock = wanted
        if (wanted)
            HologramClock.hold()
        else
            HologramClock.release()
    }
    onHologramMovingChanged: holdHologramClock(hologramMoving)
    readonly property real hologramClock: hologramMoving ? HologramClock.time : 0
    readonly property real iconHologramTime: hologramClock * iconHologram.speed
    // The icons' turn as holograms, degrees about their upright axis.
    readonly property real hologramTurn: !iconHologram.on || !hologramMoving ? 0
        : iconHologram.turning === "turn" ? (iconHologramTime * 40) % 360
        : iconHologram.turning === "sway" ? Math.sin(iconHologramTime * 0.9) * 28 : 0
    // How far a hologram icon floats over its light's opening, in icon
    // sizes (Light height), and the light's motion.
    readonly property real hologramLift: iconHologram.beam ? 0.95 * iconHologram.beamHeight : 0
    // An edge panel's hologram light is a free panel's, the icon floating as
    // high in it, only it leaves its lens away from the screen's edge (in the
    // icons' frame: x right, y up the screen; PlatformGeometry.standDirection):
    // a top panel's icons hang from their light and a side panel's float
    // beside it, toward the screen's middle. Icons on stands float that way
    // too, and level stands stand that way. Null on a free panel, whose
    // light rises.
    readonly property var edgeHologramWay: {
        if (!edgePanel) return null
        const way = PlatformGeometry.standDirection(screenEdge, false)
        return Qt.vector2d(way.x, -way.y)
    }
    readonly property var hologramLightFlags: HologramLook.beamMotionFlags(iconHologram.beamMotion)
    // A colour as the shaders take it.
    function hologramColour(part) {
        return (part && part.colour) ? part.colour : "#ffffff"
    }
    function hologramOwn(colours) {
        const c = colours || ({})
        return Qt.vector4d(c.outline && c.outline.own ? 1 : 0, c.inline && c.inline.own ? 1 : 0,
                           c.volume && c.volume.own ? 1 : 0, c.glow && c.glow.own ? 1 : 0)
    }
    // How bright a panel's or a stand's own glow is (Glow intensity, 0 to
    // 1.5): on top of the hologram's own light it goes past white, by which
    // the view spreads it, and leaves the icons clear.
    function hologramGlowStrength(settings) {
        return settings.glow > 0 ? 0.4 + 0.7 * settings.glow : 0
    }
    // The glow's colour, or its material's (`ownColour`).
    function hologramGlowRgb(colours, ownColour) {
        return PlatformGeometry.parseColour(String(colours.glow.own ? ownColour : colours.glow.colour))
            || [0.6, 0.85, 1, 1]
    }
    // That light in its colour.
    function hologramGlowLight(settings, colours, ownColour) {
        const rgb = hologramGlowRgb(colours, ownColour)
        const light = hologramGlowStrength(settings) / Math.max(0.05, rgb[0], rgb[1], rgb[2])
        return Qt.vector3d(rgb[0] * light, rgb[1] * light, rgb[2] * light)
    }
    // The stands and the platform as holograms: in their own material's
    // colour, or their set's.
    LookLight {
        id: standLight
        objectName: "stand-hologram-light"
        // Its glow, in its own colours: a decoration's stand's in the
        // decoration's light, others' in the colour set for them or their
        // look's.
        ownColour: String((standDecoration.plasma && root.standDecorationShown ? standDecoration.disc.plasmaColour : "")
            || !root.standDecorationShown && root.pedestalColour
            || root.pedestalDecorationFinish && root.pedestalDecorationFinish.light
            || root.pedestalColour || (root.pedestalOwnMaterial
                ? LayoutEngine.themeStyle(root.pedestalMaterialLook, "", 48).stroke
                : (root.platformMaterial || ({})).rimEmissiveColor || (root.pedestalMaterialData || ({})).baseColor)
            || "#9fb8c8")
        outlineColour: root.hologramColour(root.standHologramColours.outline)
        inlineColour: root.hologramColour(root.standHologramColours.inline)
        volumeColour: root.hologramColour(root.standHologramColours.volume)
        own: root.hologramOwn(root.standHologramColours)
        time: root.hologramClock * root.standHologram.speed
        flicker: root.hologramMoving ? root.standHologram.flicker : 0
        seed: 1.7
        finerPixels: root.finerPixels
        // Its face beats a little with its glow: it hides as much of what is
        // behind it when dark, and would be a dark patch.
        brightness: (0.85 + 0.15 * root.standHologram.glow) * (0.75 + 0.25 * root.standHologramShine)
    }
    LookLight {
        id: platformLight
        // Its glow is in its decoration's own light, else its rim's, or in the
        // platform's own colour.
        ownColour: String(root.decorationShown && (platformDecoration.plasmaShown && platformDecoration.plasma.colour
                || (DecorationScene.standFinish(root.decoration, root.decorationChoices) || ({})).light)
            || (platformMaterial || ({})).rimEmissiveColor || (platformMaterial || ({})).baseColor || "#9fb8c8")
        outlineColour: root.hologramColour(root.panelHologramColours.outline)
        inlineColour: root.hologramColour(root.panelHologramColours.inline)
        volumeColour: root.hologramColour(root.panelHologramColours.volume)
        own: root.hologramOwn(root.panelHologramColours)
        time: root.hologramClock * root.panelHologram.speed
        flicker: root.hologramMoving ? root.panelHologram.flicker : 0
        seed: 0.37
        finerPixels: root.finerPixels
        brightness: 0.85 + 0.15 * root.panelHologram.glow
        // A platform of a theme's own has no rim to light (below).
        glowColour: root.hologramColour(root.panelHologramColours.glow)
        glowStrength: root.platformHologramRim ? 0 : root.hologramGlowStrength(root.panelHologram)
    }
    // The glow round a holographic platform: its rim drawn once more in the
    // glow's light. Round a holographic stand: the stand, a little larger,
    // seen from inside.
    readonly property var platformHologramRim: {
        const rim = Number((platformMesh || ({})).rimOffset || 0)
        if (!panelHologramShown || !(panelHologram.glow > 0) || rim <= 0)
            return null
        const mesh = extrudedMesh(platformMesh, 0.004)
        if (mesh)
            mesh.indexes = mesh.indexes.slice(rim)
        return mesh
    }
    readonly property bool standHologramGlows: standHologramShown && standHologram.glow > 0
    // Holographic stands share their light and their glow, and so one beat
    // where those pulse (Pedestals > Animation: Glow).
    readonly property real standHologramShine: pedestalMotionActive && pedestalAnimation === "glow"
        ? 0.6 + 0.4 * Math.sin(pedestalPhase * 2 * Math.PI) : 1
    readonly property real standHologramSpread: standGlowSpread(standHologram.glowReach)
    readonly property vector3d standHologramShift: standShellShift(standHologramSpread)
    HologramHalo {
        id: platformHologramGlow
        glowColour: "#ffffff"
        light: root.hologramGlowLight(root.panelHologram, root.panelHologramColours, platformLight.ownColour)
        gathering: 0
        cullMode: Material.NoCulling
    }
    HologramHalo {
        id: standHologramGlow
        glowColour: "#ffffff"
        light: root.glowLight(root.hologramGlowRgb(root.standHologramColours, standLight.ownColour),
                              root.standHologram.glow)
        gathering: 0
        // Less than round a solid stand.
        strength: 0.74 * root.standHologramShine
    }
    // A holographic stand hides the inside of its glow's shell, as a solid
    // one does (underGlow): the glow lies round the stand and its face keeps
    // its own look. What the stand stands on is drawn before it and shows
    // through. So is a holographic panel, before the icons on it: it hides
    // most of what is behind it, and would lie over the feet of the icons on
    // its far side. A Möbius strip has icons behind it as well as before it.
    readonly property real underStandsBias: standHologramShown || (panelHologramShown
        && !(generatedPlatform !== null && generatedPlatform.shape === "mobius")) ? cameraDistance * 8 : 0
    // The camera's right and up, seen from the entries' frame: how far an
    // icon turned to face the viewer leans toward the platform. Its stand
    // and icon rise by that much, so no part of them dips into the platform
    // at any camera angle.
    readonly property vector3d iconRight: iconFacing.times(Qt.vector3d(1, 0, 0))
    readonly property vector3d iconUp: iconFacing.times(Qt.vector3d(0, 1, 0))
    readonly property vector3d iconForward: iconFacing.times(Qt.vector3d(0, 0, 1))
    // How a stand turns (Stand facing). Auto, the default, is level and
    // faces the viewer, seen View angle degrees from above, on a panel seen
    // from 60 degrees up above its plane, and lies on a panel seen from 40
    // degrees or less, in step with its tilt and turn, blending between.
    // An edge panel, seen from close by, looks far flatter than its tilt:
    // there Auto is level at every tilt, and flatter by as much as the tilt
    // flattens the panel. Viewer is always level; On panel always lies on the
    // panel, in the panel's own proportion.
    readonly property string pedestalFacing: String((sceneDefinition || ({})).pedestalFacing || "auto").toLowerCase()
    readonly property real pedestalViewAngle: bounded("pedestalViewAngle", 20, 0, 90)
    readonly property real panelElevation: Math.asin(Math.max(0, Math.min(1, Math.abs(iconForward.z)))) * 180 / Math.PI
    readonly property real pedestalPanelShare: pedestalFacing === "on-panel" ? 1
        : pedestalFacing === "viewer" || edgePanel ? 0
        : Math.max(0, Math.min(1, (60 - panelElevation) / 20))
    readonly property vector3d pedestalAxis: {
        const flattened = edgePanel && pedestalFacing !== "viewer" ? Math.cos(edgeTilt * Math.PI / 180) : 1
        const t = Math.asin(Math.sin(pedestalViewAngle * Math.PI / 180) * flattened)
        // On an edge panel a level stand stands away from the screen's edge,
        // as a flat edge panel's does, and a stand lying on the plate stands
        // on the plate's own face, which on a top panel (or a bottom one
        // tilted below 0) faces down the screen.
        const way = edgeHologramWay
        const level = way ? Qt.vector3d(way.x * Math.cos(t), way.y * Math.cos(t), Math.sin(t))
            : Qt.vector3d(0, Math.cos(t), Math.sin(t))
        const share = pedestalPanelShare
        // The platform's normal as the viewer sees it, kept upright on the
        // screen where the camera looks from the other side.
        const lying = way ? Qt.vector3d(iconRight.z, iconUp.z, iconForward.z)
            : Qt.vector3d(iconRight.z, Math.abs(iconUp.z), Math.abs(iconForward.z))
        const mixed = level.times(1 - share).plus(lying.length() > 1e-6 ? lying.normalized().times(share) : level.times(share))
        return mixed.length() > 1e-6 ? mixed.normalized() : level
    }
    // Lying on the panel, each stand is fixed to it at its icon's place, as
    // if it were one more layer of the panel in pieces, so every tilt, turn,
    // move and rotation of the panel carries it. It stays a stand, not a
    // panel.
    readonly property bool pedestalOnPanel: pedestalDrawn && pedestalPanelShare >= 0.999
    // The camera and the point it looks at, in the entries' frame. A free
    // panel's stand is turned by the small angle between the camera's line to
    // the panel's centre and its line to the stand, so every stand round the
    // ring shows the panel's own orientation, or lies as level as the next,
    // rather than each a slightly different side of itself.
    function toEntryFrame(point) {
        const offset = edgePanel && edgeFrame ? edgeContentPoint(point)
            : point.minus(sceneContent.position).times(1 / Math.max(1e-6, sceneContent.scale.x))
        const turn = root.layoutAngle * Math.PI / 180
        return Qt.vector3d(offset.x * Math.cos(turn) - offset.y * Math.sin(turn),
                           offset.x * Math.sin(turn) + offset.y * Math.cos(turn), offset.z)
    }
    // A point of the scene in an edge panel's content, its turn about the
    // screen's edge, its scale and its move undone (edgeFrame). It turns about
    // one axis only, x or y.
    function edgeContentPoint(point) {
        const moved = point.minus(edgeFrame.position)
        const ax = edgeFrame.turn.x * Math.PI / 180, ay = edgeFrame.turn.y * Math.PI / 180
        const x = moved.x * Math.cos(ay) - moved.z * Math.sin(ay)
        const z = moved.x * Math.sin(ay) + moved.z * Math.cos(ay)
        const unturned = Qt.vector3d(x, moved.y * Math.cos(ax) + z * Math.sin(ax),
                                     -moved.y * Math.sin(ax) + z * Math.cos(ax))
        return unturned.times(1 / Math.max(1e-6, edgeFrame.scale)).plus(edgeFrame.pivot)
    }
    readonly property vector3d cameraInEntries: toEntryFrame(camera.scenePosition)
    readonly property vector3d sightCentreInEntries: toEntryFrame(Qt.vector3d(0, 0, 0))
    // An edge panel's near camera sees a long row's ends from up to 73
    // degrees aside, and draws whatever has depth there stretched along the
    // row: stands seen nearly from their side came out several icons wide.
    // A part slanted along the row by its slope (how far aside it is seen:
    // its distance along the row from the camera's axis over its distance
    // ahead) times how far each point comes toward the viewer is drawn
    // exactly as the same part on the camera's axis, only moved along the
    // row, and its faces keep their directions to the panel, so a stand still
    // lies on the plate and is lit as the plate is. A node turns and scales
    // but does not slant, so the slant is taken apart
    // (PlatformGeometry.slantParts): `after` the node's turn, `scale` its
    // stretch, `before` the turn of the node inside it (`beforeAngles` as
    // Euler angles), each turn in the plane of the row and the line of sight,
    // about the viewer's y on a top or bottom panel, its x on a side panel.
    function edgeRowSlant(slope) {
        const parts = PlatformGeometry.slantParts(slope)
        // Turns the row's direction toward the viewer by `degrees`.
        const turn = function(degrees) {
            const half = degrees * Math.PI / 360
            return edgeStanding ? Qt.quaternion(Math.cos(half), Math.sin(half), 0, 0)
                : Qt.quaternion(Math.cos(half), 0, -Math.sin(half), 0)
        }
        return {
            after: turn(parts.after),
            before: turn(parts.before),
            beforeAngles: edgeStanding ? Qt.vector3d(parts.before, 0, 0) : Qt.vector3d(0, -parts.before, 0),
            scale: edgeStanding ? Qt.vector3d(1, parts.stretch, parts.squeeze)
                : Qt.vector3d(parts.stretch, 1, parts.squeeze)
        }
    }
    readonly property real pedestalAxisTilt: Math.asin(Math.max(-1, Math.min(1, pedestalAxis.z))) * 180 / Math.PI
    readonly property real pedestalAxisLean: Math.atan2(pedestalAxis.x, pedestalAxis.y) * 180 / Math.PI
    // How tall a stand is per unit of its width, and its outline for its
    // axis per unit: how far it reaches up the screen, where its top's
    // middle is, how far it would reach below the platform's plane.
    // On an edge panel the outline is measured away from the screen's edge
    // (edgeHologramWay).
    readonly property real pedestalStretch: pedestalShape === "auto"
        ? autoColumnHeight / Math.max(1e-6, 0.18 * pedestalShownSize)
        : pedestalKind === "column" ? 0.4 * pedestalThickness / 0.18 : pedestalThickness
    readonly property var pedestalExtentsUnit: edgeHologramWay
        ? PlatformGeometry.pedestalExtentsToward(pedestalDrawn ? pedestalKind : "column", pedestalStretch,
            [pedestalAxis.x, pedestalAxis.y, pedestalAxis.z], [edgeHologramWay.x, edgeHologramWay.y],
            iconRight.z, iconUp.z, iconForward.z)
        : PlatformGeometry.pedestalExtents(pedestalDrawn ? pedestalKind : "column",
            pedestalStretch, [pedestalAxis.x, pedestalAxis.y, pedestalAxis.z], iconRight.z, iconUp.z, iconForward.z)
    // An edge panel's stands fit its thin plate, as a flat edge panel's fit
    // the panel (IconScene.standFit): as large as made, or as 0.86 of the
    // plate's width across allows. A stand lying on the plate, and Auto's
    // column, whose height is the Pedestal height whatever its width, are
    // measured by their width across the plate (the shape's own round
    // outline: a projector's sides, not its corners); a level stand by how
    // far it is seen to reach away from the screen's edge. Every measure of a
    // stand's size reads the fit through pedestalShownSize.
    readonly property real edgeStandFit: {
        if (!edgeHologramWay || !pedestalDrawn) return 1
        let across = 2 * PlatformGeometry.pedestalShapeWidest(pedestalKind)
        if (!pedestalOnPanel && pedestalShape !== "auto") {
            const stretch = pedestalKind === "column" ? 0.4 * pedestalThickness / 0.18 : pedestalThickness
            const seen = PlatformGeometry.pedestalExtentsToward(pedestalKind, stretch,
                [pedestalAxis.x, pedestalAxis.y, pedestalAxis.z], [edgeHologramWay.x, edgeHologramWay.y],
                iconRight.z, iconUp.z, iconForward.z)
            across = seen.top - seen.bottom
        }
        const made = across * iconCellSize * pedestalShapeScale * pedestalSize
        return Math.max(0.05, Math.min(1, edgeBand * 0.86 / Math.max(1e-6, made)))
    }
    readonly property real pedestalShownSize: edgeStandFit < 1 ? pedestalSize * edgeStandFit : pedestalSize
    // A picture is worn as it is: in its own colours and solid, with no
    // tint, vertex shades, metal sheen or look glow laid over it. The rim
    // keeps the look's own colour and glow.
    function wearPicture(material) {
        material.baseColor = "#ffffff"
        material.vertexColours = false
        material.metalness = 0
        material.roughness = 0.6
        material.opacity = 1
        material.alphaBlend = false
        material.emissiveColor = "#000000"
        material.emissiveStrength = 0
        material.emissiveThroughTexture = false
        return material
    }
    // A look's material properties, as the platform takes them for a chosen
    // look: metalness, roughness, opacity and an energy look's glow.
    function materialForLook(look, colour) {
        const material = ({})
        // The look's own colour, as a 3D panel in that look wears it (its
        // platform's top), unless a colour is chosen; a look on a clear
        // ground or in its picture's own colours stays white under it.
        const top = PlatformGeometry.paletteFromStyle(LayoutEngine.themeStyle(look, "", 48)).top
        const ownColours = clearLooks.includes(look) || look === "picture"
            || LayoutEngine.themeStyle(look, "", 48).ownColours === true
        material.baseColor = colour && colour.length ? colour
            : ownColours ? "#ffffff" : Qt.rgba(top[0], top[1], top[2], 1)
        material.metalness = ["metallic", "platform", "plate", "pedestal", "futuristic"].includes(look) ? 0.85 : 0
        material.roughness = ["glass", "floating-glass", "crystal"].includes(look) ? 0.12
            : look === "organic" || look === "minimal" ? 0.85 : 0.38
        material.opacity = LayoutEngine.themeStyle(look, "", 48).alpha
        if (["neon", "plasma", "lightning", "aurora", "futuristic", "magma"].includes(look)) {
            // Magma's light is the lava's own colours in its texture.
            material.emissiveColor = look === "magma" ? "#ffffff"
                : colour && colour.length ? colour : LayoutEngine.themeStyle(look, "", 48).stroke
            material.emissiveStrength = root.energyStrength(look)
            material.emissiveThroughTexture = true
        }
        if (clearLooks.includes(look)) {
            material.alphaBlend = true
            material.emissiveColor = colour && colour.length ? colour : "#ffffff"
        }
        return material
    }
    readonly property bool resourcesReady: sceneResources !== null
        && sceneResources.material !== undefined
        && sceneResources.material.format === "org.archdock.material"
        && platform.meshReady && partsReady
        && (generatedSpec !== null || (sceneResources.iconMesh !== undefined && iconResource.meshReady))
    readonly property bool textureRequired: Boolean(sceneDefinition && sceneDefinition.texture)
    readonly property bool textureReady: !textureRequired || textureImage.status === Image.Ready
        || (shownOnce && textureImage.status !== Image.Error)
    readonly property bool geometryWithinBudget: triangleCount * 3 <= Math.min(262144,
        Number((sceneResources || ({})).indexBudget || 262144))
    readonly property bool rendererReady: resourcesReady && textureReady && materialTextureReady && geometryWithinBudget
    readonly property string errorReason: !resourcesReady ? "scene3d-mesh-unavailable"
        : textureRequired && textureImage.status === Image.Error ? "scene3d-texture-unavailable"
        : !geometryWithinBudget ? "scene3d-resource-limit"
        : textureMaterial.length && materialImage.status === Image.Error ? "material-texture-unavailable"
        : !textureReady || !materialTextureReady ? "renderer-loading" : ""
    // The entries' triangles beside their stands, and how many stands are
    // drawn (one under every icon, with a tile or without), kept apart so a
    // stand's own share can be worked out from what the rest leaves without
    // going round in a circle.
    readonly property var entryTriangleParts: {
        let others = 0
        for (let index = 0; index < entryGeometry.length; ++index) {
            const visual = entryVisuals[index] ? entryVisuals[index].meshVisualItem : null
            others += 2 // Glyph.
            if (visual && !visual.tileRenderingEnabled) continue
            others += tileMeshes[index] ? tileMeshes[index].indexes.length / 3 : 2
            if (!generatedSpec && autoColumnHeight > 0) others += iconResource.triangleCount
            if (!visual || !visual.customTileActive) others += partTriangles(entryParts)
        }
        return { others: others, stands: pedestalDrawn ? entryGeometry.length : 0 }
    }
    readonly property int entryTriangleCount: entryTriangleParts.others + entryTriangleParts.stands * pedestalTriangles
    // How many triangles each stand wearing the panel's decoration, or a
    // picture, may be cut into for its relief: at most three quarters of what
    // the rest of the scene leaves under the limit (a picture's mesh takes the
    // plain stand's place, so nearly all of it), in steps (8000, the full cut,
    // for a ring of up to about eight icons), none when too little is left
    // (its relief then drawn by light only).
    readonly property int standTopAllowance: {
        const stands = entryTriangleParts.stands
        if (!pedestalDrawn || stands < 1) return 0
        const limit = Math.floor(Math.min(262144, Number((sceneResources || ({})).indexBudget || 262144)) / 3)
        const room = limit - platform.triangleCount - partTriangles(panelParts) - entryTriangleParts.others
            - stands * pedestalMesh.indexes.length / 3
        const each = Math.floor(room * (pedestalPictureRelief ? 0.95 : 0.75) / stands)
        for (const cap of [8000, 6000, 4000, 3000, 2000, 1000])
            if (cap <= each) return cap
        return 0
    }
    // Each entry's item and place, by its row's key: a node keeps its own
    // whatever is added, removed or moved before it.
    readonly property var entryItemsByKey: {
        const result = Object.create(null)
        for (const item of entryVisuals)
            if (item) result[item.entryKey] = item
        return result
    }
    readonly property var entryGeometryByKey: {
        const result = Object.create(null)
        for (const rect of entryGeometry)
            if (rect) result[rect.entryKey] = rect
        return result
    }
    // The plates under the icons, for the triangle count (in any order).
    readonly property var tileMeshes: entryVisuals.map(function(entry) {
        return tileMeshFor(entry ? entry.meshVisualItem : null)
    })
    function tileMeshFor(visual) {
        if (!visual || !visual.tileRenderingEnabled) return null
        const values = visual.tileSettings || ({})
        const logicalSize = Math.max(1, Number(visual.logicalSize || 52))
        const thickness = Math.max(0, Math.min(24, root.number(values, "iconTileThickness", 0)))
        if (thickness <= 0) return null
        let diameter = 0.92 * Number(visual.resolvedIconStyle.diameter || 1)
        if (!visual.customTileActive && visual.styledLayersActive) {
            const layer = visual.styleBaseItem.roleLayers.find(function(layer) {
                return layer.followsIconShape && layer.option !== "pedestal"
            })
            if (layer) diameter = (1 - 2 * Number(layer.inset || 0))
                * (layer.shape === "diamond" ? 0.96 : 1)
        }
        // A bubble takes the plate's place.
        if (bubbleWanted(visual)) return null
        return PlatformGeometry.tile({shape: visual.resolvedIconStyle.iconShape,
            thickness: 2 * thickness / logicalSize,
            bevel: 2 * Math.max(0, Math.min(12, root.number(values, "iconTileBevel", 0))) / logicalSize,
            diameter: diameter})
    }
    // How large an icon is drawn in its bubble: a little smaller in a bubble
    // with straight sides, which hug the icon's own, so it stands clear of
    // them; a ball round it is wider than the icon by its corners and
    // leaves room enough as it is.
    function bubbleIconShare(shape) {
        return String(shape) === "circle" ? 1 : 0.85
    }
    // Whether an entry has a bubble: every icon shown with a tile stands in
    // one, whatever the tile's shape.
    function bubbleWanted(visual) {
        return visual !== null && visual.tileRenderingEnabled
    }
    // How wide and how high an entry's bubble has to be to hold its icon
    // whole: wide enough for the icon's whole picture, whatever the shape
    // (a circle wider than the picture's diagonal, a diamond wider still),
    // with a margin for the outline; as deep as it is wide, so it is round
    // every way, and deeper still when the icon's volume and its rings at
    // its depth need it. In the tile's frame (1 = half the cell).
    function bubbleFit(visual) {
        const values = visual ? visual.tileSettings || ({}) : ({})
        const logicalSize = Math.max(1, Number(visual && visual.logicalSize || 52))
        const pictureScale = Math.max(0.25, Math.min(1.5, root.number(values, "iconTileIconScale", 100) / 100))
            * Math.max(1, Math.min(120, root.number(values, "iconLogoSize", 95)) / 100)
        const halfSide = 0.72 * pictureScale
        const offsetX = 2 * root.number(values, "iconTileIconOffsetX", 0) / logicalSize
        const offsetY = -2 * root.number(values, "iconTileIconOffsetY", 0) / logicalSize
        const shape = visual ? visual.resolvedIconStyle.iconShape : "rounded"
        const own = 0.92 * Number(visual && visual.resolvedIconStyle.diameter || 1)
        const diameter = Math.max(own, 1.08 * PlatformGeometry.containingScale(shape, halfSide, offsetX, offsetY))
        const mesh = visual ? visual.solidMesh : null
        const reach = mesh ? Number(mesh.reach || mesh.depth || 0) : 0
        // The icon's frame is a hundred units over 0.72 of the cell (of the
        // larger square its picture is drawn on): a unit is 0.0144 of half
        // the cell.
        // Each half of the shell, from the icon's middle: as deep as the
        // bubble is wide (a ball round a circle, a rhombus with depth round a
        // diamond, never a flat lens), and past the icon's reach.
        const stretch = IconSolid.depthStretch(mesh, root.iconDepth)
        const height = Math.max(diameter, 0.15 + 1.25 * stretch * reach * 0.0144 * pictureScale
            * (visual ? visual.glyphRoom : 1))
        // The icon's middle: its picture's plane plus half its volume, in
        // the tile's frame (the glyph's plane sits a hundredth of the cell
        // before the tile, the volume's back on it; a hologram's volume
        // stands half as far forward), at the size it is drawn in its bubble.
        const middle = 0.02 + 0.02 * (mesh ? Number(mesh.depth || 0) : 0) * stretch
            * (root.iconHologram.on ? 0.5 : 1) * bubbleIconShare(shape) * (visual ? visual.glyphRoom : 1)
        return { diameter: diameter, height: height, middle: middle }
    }
    // The bubble over an icon's tile: the tile's outline risen as a dome
    // round the icon, standing on the tile's face.
    function bubbleMeshFor(visual) {
        if (!bubbleWanted(visual)) return null
        const fit = bubbleFit(visual)
        return cachedBubble(String(visual.resolvedIconStyle.iconShape), fit.height, fit.diameter)
    }
    readonly property var sharedBubble: {
        for (const entry of entryVisuals) {
            const mesh = bubbleMeshFor(entry ? entry.meshVisualItem : null)
            if (mesh !== null) return mesh
        }
        return null
    }
    // Bubbles already built, by what shapes them: icons with alike bubbles
    // share one, and whatever leaves an icon's bubble as it was (a hover, a
    // press, a new size) hands back the same mesh and builds nothing.
    property var bubbleCache: ({})
    function cachedBubble(shape, height, diameter) {
        const key = shape + "|" + height.toFixed(4) + "|" + diameter.toFixed(4)
        if (!bubbleCache[key]) {
            // A slider dragged through many sizes keeps only the latest.
            const keys = Object.keys(bubbleCache)
            if (keys.length >= 32) keys.forEach(function(old) { delete bubbleCache[old] })
            const mesh = PlatformGeometry.bubble({shape: shape,
                height: Number(height.toFixed(4)), diameter: Number(diameter.toFixed(4))})
            mesh.box = meshBox(mesh)
            bubbleCache[key] = mesh
        }
        return bubbleCache[key]
    }
    // A bubble's glass: clear and glossy, a light tint of the tile's fill
    // colour (glass is paler than what it stands on), as clear as the tile's
    // opacity allows.
    function bubbleMaterial(visual) {
        const values = visual ? visual.tileSettings || ({}) : ({})
        const base = tileMaterial(visual)
        const tint = Qt.color(String(values.iconTileColor || "#334155"))
        return {format: "org.archdock.material",
            baseColor: Qt.rgba(0.62 + 0.38 * tint.r, 0.62 + 0.38 * tint.g, 0.62 + 0.38 * tint.b, 1),
            metalness: 0, roughness: 0.3,
            opacity: 0.4 * Math.max(0.05, Math.min(1, root.number(values, "iconTileOpacity", 0.8))),
            surfaceOpacity: 1, emissiveColor: base.emissiveColor, emissiveStrength: 0, look: "glass"}
    }
    function tileMaterial(visual) {
        const values = visual ? visual.tileSettings || ({}) : ({})
        const requested = String(values.iconTileMaterial || "minimal")
        const look = materialNames.includes(requested) ? requested : "minimal"
        const style = LayoutEngine.themeStyle(look, "", 52)
        const palette = PlatformGeometry.paletteFromStyle(style)
        const colour = Qt.rgba(palette.top[0],palette.top[1],palette.top[2],1)
        return mirroring({format: "org.archdock.material", baseColor: look === "minimal"
                ? String(values.iconTileColor || "#334155") : colour,
            metalness: ["metallic", "platform", "plate", "pedestal", "futuristic"].includes(look) ? 0.85 : 0,
            roughness: ["glass", "floating-glass", "crystal"].includes(look) ? 0.12
                : ["organic", "minimal"].includes(look) ? 0.85 : 0.38,
            opacity: style.alpha * (visual && visual.customTileActive
                ? Math.max(0, Math.min(1, root.number(values, "iconTileOpacity", 0.8))) : 1),
            surfaceOpacity: style.alpha, emissiveColor: colour,
            emissiveStrength: ["neon", "plasma", "lightning", "aurora", "futuristic"].includes(look) ? 0.2 : 0,
            look: look})
    }
    readonly property int triangleCount: platform.triangleCount
        + partTriangles(panelParts) + entryTriangleCount
    readonly property var qualityState: ({ quality: effectiveQuality,
        targetWidth: targetWidth, targetHeight: targetHeight,
        samples: effectiveQuality === "low" ? 1 : effectiveQuality === "high" ? 4 : 2 })
    readonly property var viewport: view
    // Set once by observeCompletedFrame() after a real window frame; a binding
    // to view.renderStats here re-evaluated on every rendered frame for nothing.
    readonly property bool frameRendered: completedFrameObserved
    property bool completedFrameObserved: false
    // Hit tests are asked for far more often than the scene changes: every
    // pointer move asks every entry's mask, and a test harness may sample
    // them continuously. Their answers are kept in a memo that is dropped
    // whenever anything they depend on changes, and the triangle test below
    // runs on flat arrays rather than a vector object per triangle.
    property int hitRevision: 0
    property var hitMemo: ({ revision: -1, values: ({}), count: 0 })
    // Flat corner coordinates of the meshes the hit tests walk, rebuilt only
    // when a mesh changes (plain arrays: the JavaScript engine's typed arrays
    // and weak maps stay out of this hot path).
    readonly property var platformTriangles: platformMeasured(platformMesh).triangles
    // A new look or colour leaves the platform's corners where they are:
    // they are gone over again only for a new shape.
    readonly property var platformMeasures: ({ corners: null, triangles: null, box: null })
    function platformMeasured(mesh) {
        const measures = root.platformMeasures
        if (!mesh || !mesh.indexes || measures.corners !== mesh.indexes) {
            measures.corners = mesh ? mesh.indexes : null
            measures.triangles = flatTriangles(mesh)
            measures.box = meshBox(mesh)
        }
        return measures
    }
    onPedestalKindChanged: projectionStale = true
    onPlatformTopChanged: projectionStale = true
    function hitTestsChanged() {
        root.hitRevision++
        root.projectionStale = true
    }
    onPlatformMeshChanged: hitTestsChanged()
    onEntryGeometryChanged: hitTestsChanged()
    onEntryVisualsChanged: hitTestsChanged()
    onWidthChanged: hitTestsChanged()
    onHeightChanged: hitTestsChanged()
    onLayoutAngleChanged: hitTestsChanged()
    onMotionAllowedChanged: hitTestsChanged()
    onShownPitchChanged: hitTestsChanged()
    onShownYawChanged: hitTestsChanged()
    onShownRollChanged: hitTestsChanged()
    onShownPositionChanged: hitTestsChanged()
    onShownScaleChanged: hitTestsChanged()
    onPlatformScaleChanged: hitTestsChanged()
    onProjectedEntryGeometryChanged: hitTestsChanged()
    onProjectedCentreChanged: hitTestsChanged()
    onRendererReadyChanged: {
        hitTestsChanged()
        if (rendererReady) shownOnce = true
    }
    onCameraDistanceChanged: hitTestsChanged()
    onMechanismChanged: hitTestsChanged()
    onCollapseProgressChanged: hitTestsChanged()
    function hitKey(prefix, point) {
        return prefix + ":" + Math.round(point.x * 2) + ":" + Math.round(point.y * 2)
    }
    function hitMemoGet(key) {
        const memo = root.hitMemo
        if (memo.revision !== root.hitRevision) {
            memo.revision = root.hitRevision
            memo.values = ({})
            memo.count = 0
        }
        return memo.values[key]
    }
    function hitMemoSet(key, value) {
        const memo = root.hitMemo
        if (memo.count >= 512) {
            memo.values = ({})
            memo.count = 0
        }
        memo.values[key] = value
        memo.count++
        return value
    }
    // A mesh's triangles as one flat array of corner coordinates.
    function flatTriangles(mesh) {
        if (!mesh || !mesh.positions || !mesh.indexes) return null
        const positions = mesh.positions, indexes = mesh.indexes
        const flat = []
        for (let i = 0; i < indexes.length; ++i) {
            const vertex = positions[indexes[i]]
            flat.push(Number(vertex[0]), Number(vertex[1]), Number(vertex[2]))
        }
        return flat
    }
    property var projectedEntryGeometry: []
    // Where the dock is centred on screen: the platform's middle at its top,
    // the dock a folder opens away from.
    property point projectedCentre: Qt.point(width / 2, height / 2)
    // The platform's reach from its centre across and up, in its own units:
    // 1 for a ring or a theme's mesh; an ellipse is wider than it is tall.
    readonly property real platformReachX: generatedPlatform ? generatedPlatform.reachX : 1
    readonly property real platformReachY: generatedPlatform ? generatedPlatform.reachY : 1
    // How far an icon's foot floats above its place with a stand under it,
    // for an icon of the panel's cell size: the platform shrinks by that
    // much, so a stand and its icon at the top of the panel stay inside it.
    readonly property real standRise: {
        if (!pedestalDrawn) return 0
        const unit = iconCellSize * pedestalShapeScale * pedestalSize
        const gap = pedestalShape === "auto" ? iconCellSize * 0.02 : iconCellSize * (0.03 + pedestalLift * 0.3)
        // To a quarter of a pixel: the platform's size follows it, and its
        // last digits wobble as the panel turns (the camera's directions in
        // the panel's frame come from a single-precision rotation), which
        // would otherwise lay the whole scene out again on every frame of
        // the turn.
        return Math.round(Math.max(0, pedestalExtentsUnit.top * unit + gap - iconCellSize * 0.07) * 4) / 4
    }
    readonly property real platformScale: {
        if (edgePanel) return edgeUnit
        const fitted = Math.min(width / platformReachX, height / platformReachY) * 0.40
            / (1 + Math.abs(platformFold) * platformThickness * 0.4)
        // The icons' line is 0.8 of the platform's reach; above its top
        // stands the stand, the gap and the icon. Only what would leave the
        // panel is taken off the platform.
        const lineReach = Math.max(0.01, platformReachY * PlatformGeometry.trackRadius / PlatformGeometry.reach)
        const excess = fitted * lineReach + standRise + iconCellSize * 1.05 - height / 2 * 0.98
        return standRise > 0 && excess > 0 ? Math.max(fitted * 0.4, fitted - excess / lineReach) : fitted
    }
    // Where the icons stand: a generated platform's flat top is level along
    // its centre line even when bent; a theme's top is its highest point.
    readonly property real platformTop: baseTopHeight * platformScale * platformThickness
    // The ring the icons stand on: the middle of the platform's flat top.
    readonly property real entryTrackRadius: platformScale * (generatedPlatform
        ? generatedPlatform.track : bounded("entryRadius", 0.84, 0.1, 1))

    // The scene's own transform from the Panels > 3D page. Pitch and yaw orbit
    // the camera, as they always have; roll turns it about its view axis.
    // Position moves the platform and its icons by a fraction of the room the
    // panel has around them, and scale resizes them, so no value can carry
    // the platform out of its panel. Everything is drawn, picked and pressed
    // through the same nodes, so input and anchors follow without a copy.
    readonly property bool gizmoDragging: dragStart !== null

    // Desktop 3D editing. In edit mode the platform carries Blender-style
    // handles, one set per operation: arrows move it along X (red), Y (green)
    // and Z (blue); the red and green rings tilt it (pitch and yaw) and the
    // white ring turns the view (roll); the cube handles scale it. Ctrl snaps,
    // Shift slows the drag for fine work, and Esc or the right button cancels.
    // A finished drag is reported once through transformEdited(); the host
    // keeps it as a draft until the edit is applied or cancelled.
    property bool editMode: false
    property string gizmoMode: "move"
    signal transformEdited(var values)
    // While a handle is dragged, and until the panel's settings come back with
    // the result, these values stand in for the saved ones.
    property var dragOverride: null
    property var dragStart: null
    readonly property real gizmoLength: platformScale * 0.55
    readonly property var transformKeys: ({
        cameraPitch: "scene3DCameraPitch", cameraYaw: "scene3DCameraYaw", roll: "scene3DRoll",
        positionX: "scene3DPositionX", positionY: "scene3DPositionY", positionZ: "scene3DPositionZ",
        scale: "scene3DScale", scaleX: "scene3DScaleX", scaleY: "scene3DScaleY", thickness: "scene3DThickness"
    })
    function transformValue(key, fallback, minimum, maximum) {
        const override = dragOverride && dragOverride[key] !== undefined ? Number(dragOverride[key]) : NaN
        return Number.isFinite(override) ? Math.max(minimum, Math.min(maximum, override))
            : bounded(key, fallback, minimum, maximum)
    }
    function wrapDegrees(value) { return ((value + 180) % 360 + 360) % 360 - 180 }
    function savedTransform() {
        return {
            cameraPitch: bounded("cameraPitch", 25, -180, 180), cameraYaw: bounded("cameraYaw", 0, -180, 180),
            roll: bounded("roll", 0, -180, 180), positionX: bounded("positionX", 0, -1, 1),
            positionY: bounded("positionY", 0, -1, 1), positionZ: bounded("positionZ", 0, -1, 1),
            scale: bounded("scale", 1, 0.05, 20), scaleX: bounded("scaleX", 1, 0.05, 20),
            scaleY: bounded("scaleY", 1, 0.05, 20), thickness: bounded("thickness", 1, 0.05, 20)
        }
    }
    function gizmoHandleAt(x, y) {
        const hits = pickAllAt(x, y)
        for (let index = 0; index < hits.length; ++index) {
            const name = hits[index].objectHit ? String(hits[index].objectHit.objectName) : ""
            const match = /^gizmo-(move|rotate|scale)-(x|y|z|view|all)/.exec(name)
            if (match && match[1] === gizmoMode)
                return { mode: match[1], axis: match[2] }
        }
        return null
    }
    function beginGizmoDrag(handle, x, y) {
        // (Its numbers: the position itself moves along with the handles.)
        const origin = Qt.vector3d(gizmo.scenePosition.x, gizmo.scenePosition.y, gizmo.scenePosition.z)
        const centre = root.projectScenePoint(origin)
        const values = savedTransform()
        if (dragOverride)
            for (const key of Object.keys(dragOverride)) values[key] = Number(dragOverride[key])
        dragStart = { mode: handle.mode, axis: handle.axis, pointer: Qt.point(x, y),
                      centre: Qt.point(centre.x, centre.y), origin: origin, values: values,
                      endOn: handle.mode === "move" && gizmoAxisEndOn(handle.axis) }
        dragOverride = Object.assign({}, values)
    }
    function gizmoAxisVector(axis) {
        return axis === "x" ? Qt.vector3d(1, 0, 0)
            : axis === "y" ? Qt.vector3d(0, 1, 0) : Qt.vector3d(0, 0, 1)
    }
    // Whether a move arrow points at the viewer, as drawn now.
    function gizmoAxisEndOn(axis) {
        const origin = gizmo.scenePosition
        const from = root.projectScenePoint(origin)
        const to = root.projectScenePoint(origin.plus(gizmoAxisVector(axis).times(gizmoLength)))
        return GizmoMath.axisEndOn(Qt.point(from.x, from.y), Qt.point(to.x, to.y))
    }
    // The move arrows drawn end-on, kept current while editing so the
    // toolbar can say how to drag them.
    property var endOnAxes: []
    function updateEndOnAxes() {
        const axes = editMode && rendererReady
            ? ["x", "y", "z"].filter(function(axis) { return gizmoAxisEndOn(axis) }) : []
        if (axes.join() !== endOnAxes.join()) endOnAxes = axes
    }
    function updateGizmoDrag(x, y, modifiers) {
        const start = dragStart
        const settings = GizmoMath.modifierSettings(modifiers)
        const delta = Qt.point((x - start.pointer.x) * settings.precision,
                               (y - start.pointer.y) * settings.precision)
        const pointer = Qt.point(start.pointer.x + delta.x, start.pointer.y + delta.y)
        const next = Object.assign({}, start.values)
        if (start.mode === "orbit") {
            // The platform's body: across turns it, up and down tilts it.
            const turned = GizmoMath.orbit(start.values.cameraPitch, start.values.cameraYaw,
                                           delta, settings.snap)
            next.cameraPitch = turned.pitch
            next.cameraYaw = turned.yaw
        } else if (start.mode === "move") {
            const axis = gizmoAxisVector(start.axis)
            const from = root.projectScenePoint(start.origin)
            const to = root.projectScenePoint(start.origin.plus(axis.times(gizmoLength)))
            // An arrow seen end-on has no direction on screen: up and down
            // move it instead of a drag that would do nothing.
            const travel = start.endOn ? GizmoMath.endOnTravel(delta, gizmoLength, 120)
                : GizmoMath.axisTravel(Qt.point(from.x, from.y), Qt.point(to.x, to.y),
                                       gizmoLength, delta)
            // Scene units back to the fractions the settings store.
            const perspective = (cameraDistance - targetDepth) / cameraDistance
            const span = start.axis === "x" ? roomX * perspective
                : start.axis === "y" ? roomY * perspective : platformScale * 0.5
            const key = start.axis === "x" ? "positionX" : start.axis === "y" ? "positionY" : "positionZ"
            let value = span > 1e-6 ? start.values[key] + travel / span : start.values[key]
            if (settings.snap) value = GizmoMath.snapped(value, 0.05)
            next[key] = GizmoMath.clamp(value, -1, 1)
        } else if (start.mode === "rotate") {
            if (start.axis === "x") {
                let pitch = start.values.cameraPitch - delta.y * 0.25
                if (settings.snap) pitch = GizmoMath.snapped(pitch, 15)
                next.cameraPitch = wrapDegrees(pitch)
            } else {
                let angle = start.axis === "y"
                    ? start.values.cameraYaw + delta.x * 0.25
                    : start.values.roll + GizmoMath.sweptDegrees(start.centre, start.pointer, pointer)
                if (settings.snap) angle = GizmoMath.snapped(angle, 15)
                next[start.axis === "y" ? "cameraYaw" : "roll"] = wrapDegrees(angle)
            }
        } else {
            // The arms scale their own way - sideways, up and down, the
            // platform's thickness - and the cube in the middle all ways.
            const key = start.axis === "x" ? "scaleX" : start.axis === "y" ? "scaleY"
                : start.axis === "z" ? "thickness" : "scale"
            let scale = start.values[key] * (start.axis === "all" ? GizmoMath.uniformScaleRatio(delta)
                : GizmoMath.scaleRatio(start.centre, start.pointer, pointer))
            if (settings.snap) scale = GizmoMath.snapped(scale, 0.05)
            next[key] = GizmoMath.clamp(scale, 0.05, 20)
        }
        dragOverride = next
    }
    function finishGizmoDrag() {
        const start = dragStart
        const result = dragOverride || ({})
        dragStart = null
        const values = {}
        for (const key of Object.keys(transformKeys))
            if (Math.abs(Number(result[key]) - Number(start.values[key])) > 1e-6)
                values[transformKeys[key]] = Number(result[key])
        if (Object.keys(values).length === 0) {
            dragOverride = null
            return
        }
        overrideRelease.restart()
        transformEdited(values)
    }
    function cancelGizmoDrag() {
        dragStart = null
        dragOverride = null
    }
    // The override gives way once the settings carry the edited values, or
    // after a while if they never do.
    onSceneDefinitionChanged: {
        if (dragStart || !dragOverride) return
        const saved = savedTransform()
        if (Object.keys(dragOverride).every(function(key) {
                return Math.abs(Number(saved[key]) - Number(dragOverride[key])) < 1e-3 }))
            dragOverride = null
    }
    onEditModeChanged: if (!editMode) cancelGizmoDrag()
    Timer {
        id: overrideRelease
        interval: 3000
        onTriggered: if (!root.dragStart) root.dragOverride = null
    }
    readonly property bool transitionsEnabled: !reducedMotion && !gizmoDragging
        && (sceneDefinition || ({})).transitions !== false
    // Seen from as near as an edge panel is, whatever is as deep as it is wide
    // shows its end walls, longer the farther along the panel it stands: a
    // round blade is looked at from far off.
    readonly property real cameraDistance: Math.max(1, edgePanel ? edgeAcross : height)
        / (2 * Math.tan(panelFieldOfView * Math.PI / 360)) + (decorationRound ? 5 * edgeAlong : 0)
    // The platform and its icons reach a little past the platform's radius.
    readonly property real sceneExtentX: platformScale * platformReachX * 1.05 * targetScaleX
    readonly property real sceneExtentY: platformScale * platformReachY * 1.05 * targetScaleY
    // An edge panel is neither turned, moved nor scaled by these: it stands
    // on its edge, tilted by edgeFrame.
    readonly property real targetScale: edgePanel ? 1 : transformValue("scale", 1, 0.05, 20)
    // Sideways and up and down on its own, in the panel's own frame: the
    // platform and where its icons stand stretch, the icons keep their
    // shape.
    readonly property real targetScaleX: edgePanel ? 1 : transformValue("scaleX", 1, 0.05, 20)
    readonly property real targetScaleY: edgePanel ? 1 : transformValue("scaleY", 1, 0.05, 20)
    readonly property real fitLimit: Math.min(width / 2 / Math.max(1, sceneExtentX),
                                              height / 2 / Math.max(1, sceneExtentY))
    // Nearer is larger: depth stops where the platform would outgrow the panel.
    readonly property real targetDepth: edgePanel ? 0
        : Math.min(transformValue("positionZ", 0, -1, 1) * platformScale * 0.5,
            cameraDistance * Math.max(0, 1 - targetScale / Math.max(targetScale, fitLimit)))
    readonly property real apparentScale: targetScale * cameraDistance
        / Math.max(1, cameraDistance - targetDepth)
    readonly property real roomX: Math.max(0, width / 2 - sceneExtentX * apparentScale)
    readonly property real roomY: Math.max(0, height / 2 - sceneExtentY * apparentScale)
    readonly property vector3d targetPosition: edgePanel ? Qt.vector3d(0, 0, 0) : Qt.vector3d(
        transformValue("positionX", 0, -1, 1) * roomX * (cameraDistance - targetDepth) / cameraDistance,
        transformValue("positionY", 0, -1, 1) * roomY * (cameraDistance - targetDepth) / cameraDistance,
        targetDepth)
    // An edge panel is seen straight on: its tilt turns the platform itself.
    readonly property real targetPitch: edgePanel ? 0 : transformValue("cameraPitch", 25, -180, 180)
    readonly property real targetYaw: edgePanel ? 0 : transformValue("cameraYaw", 0, -180, 180)
    readonly property real targetRoll: edgePanel ? 0 : transformValue("roll", 0, -180, 180)
    // What is drawn. It eases toward the targets when transitions are on and
    // jumps to them otherwise. One frame-driven easing instead of a Behavior
    // per value: Qt creates a Behavior's animation on its first use, which
    // would make the scene's objects depend on what it has been through.
    property real shownPitch: 0
    property real shownYaw: 0
    property real shownRoll: 0
    property vector3d shownPosition: Qt.vector3d(0, 0, 0)
    property real shownScale: 1
    property real shownScaleX: 1
    property real shownScaleY: 1
    // Exact: the easing lands each value on its target, then stops.
    readonly property bool transformSettled: shownPitch === targetPitch
        && shownYaw === targetYaw && shownRoll === targetRoll && shownScale === targetScale
        && shownScaleX === targetScaleX && shownScaleY === targetScaleY
        && shownPosition.x === targetPosition.x && shownPosition.y === targetPosition.y
        && shownPosition.z === targetPosition.z
    function angleStep(from, to) { return ((to - from) % 360 + 540) % 360 - 180 }
    function settleTransform() {
        shownPitch = targetPitch
        shownYaw = targetYaw
        shownRoll = targetRoll
        shownPosition = targetPosition
        shownScale = targetScale
        shownScaleX = targetScaleX
        shownScaleY = targetScaleY
    }
    function followTransform() { if (!transitionsEnabled) settleTransform() }
    function stepTransform(seconds) {
        // About 95 percent of the way in a quarter of a second, the short way
        // round for angles; within a hair of the target it lands on it.
        const share = 1 - Math.exp(-12 * Math.max(0, seconds))
        const toward = function(from, to, step, epsilon) {
            return Math.abs(step) < epsilon ? to : from + step * share
        }
        shownPitch = toward(shownPitch, targetPitch, angleStep(shownPitch, targetPitch), 1e-3)
        shownYaw = toward(shownYaw, targetYaw, angleStep(shownYaw, targetYaw), 1e-3)
        shownRoll = toward(shownRoll, targetRoll, angleStep(shownRoll, targetRoll), 1e-3)
        const offset = targetPosition.minus(shownPosition)
        shownPosition = offset.length() < 1e-3 ? targetPosition
            : shownPosition.plus(offset.times(share))
        shownScale = toward(shownScale, targetScale, targetScale - shownScale, 1e-4)
        shownScaleX = toward(shownScaleX, targetScaleX, targetScaleX - shownScaleX, 1e-4)
        shownScaleY = toward(shownScaleY, targetScaleY, targetScaleY - shownScaleY, 1e-4)
    }
    onTargetPitchChanged: followTransform()
    onTargetYawChanged: followTransform()
    onTargetRollChanged: followTransform()
    onTargetPositionChanged: followTransform()
    onTargetScaleChanged: followTransform()
    // Later, not inside the scene's extent being worked out from them.
    onTargetScaleXChanged: Qt.callLater(root.followTransform)
    onTargetScaleYChanged: Qt.callLater(root.followTransform)
    onShownScaleXChanged: hitTestsChanged()
    onShownScaleYChanged: hitTestsChanged()
    onTransitionsEnabledChanged: followTransform()
    Component.onCompleted: {
        settleTransform()
        holdHologramClock(hologramMoving)
    }
    FrameAnimation {
        running: root.transitionsEnabled && !root.transformSettled
        onTriggered: root.stepTransform(frameTime)
    }
    // A slow rise and fall, off unless chosen, and never under reduced motion.
    readonly property bool floatRunning: (sceneDefinition || ({})).float === true && !edgePanel
        && !reducedMotion && motionAllowed && !gizmoDragging
    // It rests a moment at its place, at the top and at the bottom.
    readonly property real floatOffset: {
        if (!floatRunning) return 0
        const at = floating.phase, eased = function(share) { return (1 - Math.cos(Math.PI * share)) / 2 }
        return platformScale * 0.03 * (at < 0.25 ? eased(at * 4)
            : at < 0.75 ? 1 - 2 * eased((at - 0.25) * 2) : eased((at - 0.75) * 4) - 1)
    }
    onFloatRunningChanged: if (!floatRunning) floating.phase = 0
    SteadyPhase {
        id: floating
        running: root.floatRunning
        duration: 7200
    }

    // Qt 6.11 picks custom meshes against their bounding volume. Refine that
    // coarse hit against the same validated triangles the GPU draws, including
    // a bend, so holes and hidden rear entries do not receive clicks.
    function meshHitDistance(model, mesh, point, flat) {
        if (!model || !mesh || !mesh.positions || !mesh.indexes) return Infinity
        const triangles = flat || flatTriangles(mesh)
        if (!triangles) return Infinity
        const sceneOrigin = root.unprojectViewPoint(Qt.vector3d(point.x, point.y, 0))
        const origin = model.mapPositionFromScene(sceneOrigin)
        const far = model.mapPositionFromScene(root.unprojectViewPoint(Qt.vector3d(point.x, point.y, 1000)))
        let dx = far.x - origin.x, dy = far.y - origin.y, dz = far.z - origin.z
        const length = Math.hypot(dx, dy, dz)
        if (!(length > 1e-9)) return Infinity
        dx /= length; dy /= length; dz /= length
        const ox = origin.x, oy = origin.y, oz = origin.z
        // Moeller-Trumbore against every triangle; the nearest hit along the
        // ray is the nearest in the scene as well, since the model transform
        // keeps the ray a straight line.
        let nearest = Infinity
        for (let i = 0; i < triangles.length; i += 9) {
            const ax = triangles[i], ay = triangles[i + 1], az = triangles[i + 2]
            const abx = triangles[i + 3] - ax, aby = triangles[i + 4] - ay, abz = triangles[i + 5] - az
            const acx = triangles[i + 6] - ax, acy = triangles[i + 7] - ay, acz = triangles[i + 8] - az
            const px = dy * acz - dz * acy, py = dz * acx - dx * acz, pz = dx * acy - dy * acx
            const determinant = abx * px + aby * py + abz * pz
            if (Math.abs(determinant) < 1e-8) continue
            const tx = ox - ax, ty = oy - ay, tz = oz - az
            const u = (tx * px + ty * py + tz * pz) / determinant
            if (u < 0 || u > 1) continue
            const qx = ty * abz - tz * aby, qy = tz * abx - tx * abz, qz = tx * aby - ty * abx
            const v = (dx * qx + dy * qy + dz * qz) / determinant
            if (v < 0 || u + v > 1) continue
            const along = (acx * qx + acy * qy + acz * qz) / determinant
            if (along >= 0 && along < nearest) nearest = along
        }
        if (nearest === Infinity) return Infinity
        const hit = model.mapPositionToScene(Qt.vector3d(ox + dx * nearest, oy + dy * nearest, oz + dz * nearest))
        return hit.minus(sceneOrigin).length()
    }

    // Each icon's picture, a #Rectangle in its own units, as two triangles.
    readonly property var pictureQuad: ({ positions: [[-50, -50, 0], [50, -50, 0], [50, 50, 0], [-50, 50, 0]],
                                          indexes: [0, 1, 2, 0, 2, 3] })
    readonly property var pictureTriangles: flatTriangles(pictureQuad)
    // An icon drawn smaller in its bubble keeps its full picture square for
    // the pointer.
    readonly property var bubblePictureQuad: ({ positions: [[-50 / 0.85, -50 / 0.85, 0], [50 / 0.85, -50 / 0.85, 0],
                                                [50 / 0.85, 50 / 0.85, 0], [-50 / 0.85, 50 / 0.85, 0]],
                                                indexes: [0, 1, 2, 0, 2, 3] })
    readonly property var bubblePictureTriangles: flatTriangles(bubblePictureQuad)
    // The icons' pictures under a point, nearest first, through the camera's
    // own frame like the platform's. Qt's picking (View3D.pickAll) answers
    // with the projection from before the view last changed shape until it
    // renders again, and a static scene keeps that answer: on the desktop a
    // panel whose view had just grown round it took no wheel over its icons.
    // The pointer finds an icon at its picture's resting square, as on a
    // flat panel: an icon that turns, moves or grows with its animation, or
    // turns as a hologram, never slips out from under the pointer.
    function pictureHits(point) {
        const hits = []
        for (let index = 0; index < worldEntries.count; ++index) {
            const node = worldEntries.objectAt(index)
            if (!node || !node.visible || !node.glyphModel || !node.glyphModel.visible) continue
            let distance
            if (node.restPicture) {
                distance = meshHitDistance(node.restPicture, pictureQuad, point, pictureTriangles)
            } else {
                const shrunk = node.iconShare < 1
                distance = meshHitDistance(node.glyphModel, shrunk ? bubblePictureQuad : pictureQuad, point,
                    shrunk ? bubblePictureTriangles : pictureTriangles)
            }
            if (Number.isFinite(distance)) hits.push({ index: index, distance: distance })
        }
        hits.sort(function(a, b) { return a.distance - b.distance })
        return hits
    }
    function entryPointVisible(index, point) {
        const key = hitKey((editMode ? "E" : "e") + index, point)
        const known = hitMemoGet(key)
        if (known !== undefined) return known
        return hitMemoSet(key, entryPointVisibleUncached(index, point))
    }
    function entryPointVisibleUncached(index, point) {
        if (!inputAllowed || !worldEntries.objectAt(index) || !worldEntries.objectAt(index).visible)
            return false
        const hits = pictureHits(point)
        const own = hits.find(function(hit) { return hit.index === index })
        if (!own) return false
        const distance = own.distance
        if (meshHitDistance(platform, platformMesh, point, platformTriangles) < distance - 0.01) return false
        for (let i = 0; i < panelPartNodes.count; ++i) {
            const part = panelPartNodes.objectAt(i)
            if (part && part.visible && meshHitDistance(part, part.meshData, point) < distance - 0.01)
                return false
        }
        // Overlapping entries are picked in the same near-to-far order as drawn.
        return hits[0].index === index
    }

    // Whether the platform or one of its parts is nearer than this entry's
    // glyph at the point. Stands and icons rise clear of the platform, so
    // none is ever hidden in it; the renderer test proves it.
    function entryPointBehindPlatform(index, point) {
        const own = pictureHits(point).find(function(hit) { return hit.index === index })
        if (!own) return false
        const distance = own.distance
        if (meshHitDistance(platform, platformMesh, point, platformTriangles) < distance - 0.01) return true
        for (let i = 0; i < panelPartNodes.count; ++i) {
            const part = panelPartNodes.objectAt(i)
            if (part && part.visible && meshHitDistance(part, part.meshData, point) < distance - 0.01)
                return true
        }
        return false
    }

    function containsInputPoint(point) {
        const key = hitKey(editMode ? "C" : "c", point)
        const known = hitMemoGet(key)
        if (known !== undefined) return known
        return hitMemoSet(key, containsInputPointUncached(point))
    }
    function containsInputPointUncached(point) {
        if (!inputAllowed) return false
        if (Number.isFinite(meshHitDistance(platform, platformMesh, point, platformTriangles))) return true
        for (const hit of pictureHits(point))
            if (entryPointVisible(hit.index, point)) return true
        // The handles while editing: Qt's picking, only while a session runs.
        if (editMode) {
            const hits = pickAllAt(point.x, point.y)
            for (let i = 0; i < hits.length; ++i)
                if (hits[i].objectHit && String(hits[i].objectHit.objectName).startsWith("gizmo-")) return true
        }
        return false
    }
    // "Along the dock": the platform's own icon track, projected like the
    // icons, then moved `outward` screen pixels out of the drawn dock, as
    // `count` samples spanning `span` radians around the folder. `scale` is
    // the perspective size there relative to the folder's own.
    // Scene positions to the panel's own pixels and back, through the
    // camera's own frame: one scene unit is one pixel at the depth of the
    // camera's target, wherever the view's margins stand, and z is the depth
    // from the near plane, as the camera's viewport mapping gives it. No
    // projection matrix is read: View3D's mapping overloads recalculate the
    // render camera's shared projection from the GUI thread, and the one the
    // renderer submitted lags a frame behind a view that has just grown.
    function projectScenePoint(point) {
        const local = camera.mapPositionFromScene(point)
        const depth = -local.z
        if (!(depth > 1e-6)) return Qt.vector3d(NaN, NaN, depth - camera.clipNear)
        const factor = cameraDistance / depth
        return Qt.vector3d(width / 2 + local.x * factor, height / 2 - local.y * factor,
                           depth - camera.clipNear)
    }
    function unprojectViewPoint(point) {
        const depth = camera.clipNear + point.z
        const factor = depth / Math.max(1e-6, cameraDistance)
        return camera.mapPositionToScene(Qt.vector3d((point.x - width / 2) * factor,
            (height / 2 - point.y) * factor, -depth))
    }
    // The view's own picking, at a point in the panel's coordinates. Only the
    // handles are pickable: for each pickable mesh Qt builds and keeps a tree
    // of all its triangles, more memory than a decoration's mesh itself.
    function pickAllAt(x, y) { return view.pickAll(x + overflowX, y + overflowY) }
    // The curve a folder's contents follow ("Along the dock"): the dock's
    // own track round the folder, `outward` pixels further out on the
    // platform's own plane, so the curve keeps the panel's tilt - a step out
    // on the far side of a tilted panel looks as short as the panel makes it
    // - and each child stands on it as the dock's icons stand on theirs.
    // `count` samples span `span` radians, centred on the folder; `scale` is
    // how large a child is drawn there, 1 at the folder's depth. A folder
    // tries its curve at several distances out of the dock: the track is
    // traced once per opening, and each distance is only arithmetic on it.
    property var folderTrackMemo: null
    function forgetFolderTrack() { folderTrackMemo = null }
    function folderTrackSamples(entryIndex, outward, span, count) {
        const key = [entryIndex, span, count, width, height].join("|")
        let base = folderTrackMemo && folderTrackMemo.key === key ? folderTrackMemo.base : null
        if (!base) {
            base = folderTrackBase(entryIndex, span, count)
            folderTrackMemo = { key: key, base: base }
            Qt.callLater(root.forgetFolderTrack)
        }
        const distance = Number(outward) || 0
        const result = []
        for (const sample of base.samples) {
            // The child's middle in the camera's frame, projected as
            // projectScenePoint() does.
            const depth = -(sample.at.z + sample.out.z * distance)
            if (!(depth > camera.clipNear + 1e-6)) continue
            const factor = cameraDistance / depth
            result.push({ x: width / 2 + (sample.at.x + sample.out.x * distance) * factor,
                          y: height / 2 - (sample.at.y + sample.out.y * distance) * factor,
                          scale: Math.min(base.biggest, base.depth / (depth - camera.clipNear)) })
        }
        return result
    }
    // The dock's track round the folder in the camera's frame: at each
    // sample where a child's middle is half an icon inside the platform's
    // rim, and how it moves for each pixel further out. A child's size
    // follows its depth, as the dock's icons' sizes do, but is never bigger
    // than the dock's nearest icon: the opening is a window before the
    // scene, and close to the camera the perspective would blow a child up
    // past anything the dock shows.
    function folderTrackBase(entryIndex, span, count) {
        const empty = { samples: [], depth: 1, biggest: Infinity }
        const node = worldEntries.objectAt(entryIndex)
        if (!rendererReady || !node || !node.inputAnchor || count < 2) return empty
        const anchor = node.inputAnchor
        // A child stands toward the camera's up from where it stands, by the
        // same offset as the folder's own icon.
        const foot = sceneContent.mapPositionFromScene(node.scenePosition)
        const lift = sceneContent.mapPositionFromScene(anchor.scenePosition).minus(foot)
        // The track in the panel's own frame, unstretched: a circle there is
        // the stretched dock's ellipse once stretched back.
        const own = entryFrame.mapPositionFromScene(node.scenePosition)
        const unstretched = Qt.vector3d(own.x / Math.max(1e-6, shownScaleX), own.y / Math.max(1e-6, shownScaleY), own.z)
        const radius = Math.hypot(unstretched.x, unstretched.y)
        if (radius <= 0) return empty
        const angle = Math.atan2(unstretched.y, unstretched.x)
        // A child a step out stands that far beyond the platform's rim, not
        // the icons' line on it: the curve starts half an icon inside the
        // rim along the folder's own direction (the rim measured on the
        // stretched platform, carried back to the unstretched track).
        const reach = Math.hypot(foot.x, foot.y)
        const rim = reach > 0 ? root.folderRimDistance(foot.x / reach, foot.y / reach, reach) * radius / reach : radius
        const start = Math.max(radius, rim - node.size / 2)
        const frame = root.cameraMap(function(x, y) {
            return sceneContent.mapPositionFromScene(entryFrame.mapPositionToScene(Qt.vector3d(x, y, own.z))).plus(lift)
        })
        const samples = []
        for (let index = 0; index < count; ++index) {
            const turn = angle - span / 2 + span * index / (count - 1)
            const x = Math.cos(turn) * shownScaleX, y = Math.sin(turn) * shownScaleY
            samples.push({ at: frame.at(start * x, start * y), out: frame.step(x, y) })
        }
        const drawn = projectedEntryGeometry[entryIndex]
        const tallest = Math.max.apply(null, projectedEntryGeometry.map(function(rect) { return Number(rect.height) || 0 }))
        return { samples: samples, depth: root.projectScenePoint(anchor.scenePosition).z,
                 biggest: drawn && drawn.height > 0 && tallest > 0 ? tallest / drawn.height : Infinity }
    }
    // How much of its track the dock's icons get as drawn, against the track
    // in the panel's own pixels, for neighbours that need their drawn size
    // and `gap` pixels between them. By default the panel at its size as
    // drawn, however it is turned: the platform's track and its icons at the
    // platform's middle. `asSeen` measures what the camera shows instead:
    // less where a tilt shortens the track or far icons stand closer, at the
    // worst place along it (a closed track's icons turn all the way round
    // it, an open one's stay between its ends), for neighbours as far apart
    // as they would stand once it is full.
    function seenTrackFactor(gap, closed, asSeen) {
        // Measured on the first icon that is before the camera.
        const measured = Math.max(0, projectedEntryGeometry.findIndex(function(rect) { return rect.height > 0 }))
        const node = worldEntries.count > measured ? worldEntries.objectAt(measured) : null
        const drawn = projectedEntryGeometry[measured]
        if (!rendererReady || !node || !node.inputAnchor || !drawn || !(drawn.height > 0)) return 1
        const size = Math.max(1, Number(node.size) || 1)
        const sx = Math.max(1e-6, shownScaleX), sy = Math.max(1e-6, shownScaleY)
        const own = entryFrame.mapPositionFromScene(node.scenePosition)
        const aspect = generatedShape && generatedShape.kind === "ring" ? Number(generatedShape.aspect) || 1 : 1
        // The platform's own radius, not the first icon's distance from its
        // middle: on an ellipse, a polygon or a star that distance changes
        // as the icons travel along the outline, and the room does not.
        const radius = entryTrackRadius
        const plane = Math.max(1, layoutTrackRadius)
        if (!(radius > 0)) return 1
        const foot = sceneContent.mapPositionFromScene(node.scenePosition)
        const lift = sceneContent.mapPositionFromScene(node.inputAnchor.scenePosition).minus(foot)
        const frame = root.cameraMap(function(x, y) {
            return sceneContent.mapPositionFromScene(entryFrame.mapPositionToScene(Qt.vector3d(x, y, own.z))).plus(lift)
        })
        // A Möbius strip's track is its ∞, its strands at their heights;
        // an ellipse's its outline; every other one a circle of the
        // platform's radius.
        const mobius = generatedPlatform !== null && generatedPlatform.shape === "mobius"
        const trackScale = mobius ? generatedPlatform.track * platformScale : radius
        const ownLift = mobius ? PlatformGeometry.standLift("mobius", (entryGeometry[measured] || ({})).progress) : 0
        const raised = root.cameraMap(function(x, y) {
            return sceneContent.mapPositionFromScene(entryFrame.mapPositionToScene(Qt.vector3d(x, y, own.z + 1))).plus(lift)
        }).at(0, 0)
        const level = frame.at(0, 0)
        const upward = { x: raised.x - level.x, y: raised.y - level.y, z: raised.z - level.z }
        // A place along the track `share` of the way round: in the camera's
        // frame, and in the panel's own pixels.
        const trackAt = function(share, from, to) {
            if (mobius) {
                const at = LayoutEngine.mobiusPoint(share, trackScale * LayoutEngine.mobiusReach)
                const own2d = LayoutEngine.mobiusPoint(share, plane * LayoutEngine.mobiusReach)
                const rise = (PlatformGeometry.standLift("mobius", share) - ownLift) * platformScale
                const base = frame.at(at.x * sx, -at.y * sy)
                return { point: { x: base.x + upward.x * rise, y: base.y + upward.y * rise, z: base.z + upward.z * rise },
                         flat: { x: own2d.x * sx, y: own2d.y * sy } }
            }
            const turn = from + (to - from) * share
            return { point: frame.at(radius * Math.cos(turn) * sx, radius * Math.sin(turn) * aspect * sy),
                     flat: { x: plane * Math.cos(turn) * sx, y: plane * Math.sin(turn) * aspect * sy } }
        }
        const nearDepth = Number(drawn.depth) + camera.clipNear
        if (!asSeen) {
            const middle = -frame.at(0, 0).z
            if (!(middle > camera.clipNear + 1e-6)) return 1
            const length = function(v) { return Math.sqrt(v.x * v.x + v.y * v.y + v.z * v.z) }
            const unit = (length(frame.step(1, 0)) + length(frame.step(0, 1))) / 2 * cameraDistance / middle
            const icon = drawn.height * nearDepth / middle
            const factor = trackScale * unit / plane * (size + gap) / (icon + gap)
            return Number.isFinite(factor) && factor > 0 ? Math.max(0.05, Math.min(1.5, factor)) : 1
        }
        // An open track runs between its end icons: the circle less the
        // widest gap between neighbouring icons.
        let from = 0, to = 2 * Math.PI
        if (!closed && worldEntries.count > 1) {
            const turns = []
            for (let index = 0; index < worldEntries.count; ++index) {
                const entry = worldEntries.objectAt(index)
                if (!entry) continue
                const at = entryFrame.mapPositionFromScene(entry.scenePosition)
                turns.push(Math.atan2(at.y / sy, at.x / sx))
            }
            turns.sort(function(a, b) { return a - b })
            let widest = turns[0] + 2 * Math.PI - turns[turns.length - 1], after = 0
            for (let index = 1; index < turns.length; ++index)
                if (turns[index] - turns[index - 1] > widest) {
                    widest = turns[index] - turns[index - 1]
                    after = index
                }
            from = turns[after]
            to = from + 2 * Math.PI - widest
        }
        // The track as drawn, in fine steps: where each place is seen, how
        // large an icon is drawn there (it goes with the distance from the
        // camera) and how far along the track it lies in the panel's pixels.
        const places = []
        let along = 0, previous = null
        for (let step = 0; step <= 360; ++step) {
            const sample = trackAt(step / 360, from, to)
            const point = sample.point
            const depth = -point.z
            if (!(depth > camera.clipNear + 1e-6)) return 1
            if (previous)
                along += Math.hypot(sample.flat.x - previous.x, sample.flat.y - previous.y)
            previous = sample.flat
            const factor = cameraDistance / depth
            places.push({ x: point.x * factor, y: -point.y * factor, icon: drawn.height * nearDepth / depth,
                          along: along })
        }
        const length = along
        if (!(length > 0)) return 1
        const placeAt = function(distance) {
            let low = 0, high = places.length - 1
            while (high - low > 1) {
                const middle = (low + high) >> 1
                if (places[middle].along <= distance) low = middle
                else high = middle
            }
            const a = places[low], b = places[high]
            const share = b.along > a.along ? (distance - a.along) / (b.along - a.along) : 0
            return { x: a.x + (b.x - a.x) * share, y: a.y + (b.y - a.y) * share,
                     icon: a.icon + (b.icon - a.icon) * share }
        }
        // Neighbours `spacing` apart, everywhere along the track: the least
        // of how far apart they are seen against what their drawn size and
        // the gap need, as a share of what the spacing gives a flat panel.
        const worst = function(spacing) {
            let least = Infinity
            for (let index = 0; index < places.length - 1; ++index) {
                let target = places[index].along + spacing
                if (target > length) {
                    if (!closed) break
                    target -= length
                }
                const a = places[index], b = placeAt(target)
                const apart = Math.hypot(b.x - a.x, b.y - a.y)
                least = Math.min(least, apart / spacing * (size + gap) / ((a.icon + b.icon) / 2 + gap))
            }
            return least
        }
        // Neighbours a step apart first, then as far apart as that many
        // icons would stand, until it settles.
        let factor = worst(length / 360)
        for (let round = 0; round < 4 && Number.isFinite(factor) && factor > 0; ++round)
            factor = worst(Math.min(length / 2, (size + gap) / factor))
        return Number.isFinite(factor) && factor > 0 ? Math.max(0.05, Math.min(1.5, factor)) : 1
    }
    // Points on a plane in the camera's frame, from `place(x, y)` giving
    // their places in the scene's content: the whole way there is affine,
    // so three points give every other one, as plain numbers. `at(x, y)` is
    // a point, `step(dx, dy)` how a point moves for that change.
    function cameraMap(place) {
        const seen = function(x, y) {
            const point = camera.mapPositionFromScene(sceneContent.mapPositionToScene(place(x, y)))
            return { x: point.x, y: point.y, z: point.z }
        }
        const origin = seen(0, 0), ex = seen(1, 0), ey = seen(0, 1)
        const xx = ex.x - origin.x, xy = ex.y - origin.y, xz = ex.z - origin.z
        const yx = ey.x - origin.x, yy = ey.y - origin.y, yz = ey.z - origin.z
        return {
            at: function(x, y) {
                return { x: origin.x + xx * x + yx * y, y: origin.y + xy * x + yy * y, z: origin.z + xz * x + yz * y }
            },
            step: function(dx, dy) {
                return { x: xx * dx + yx * dy, y: xy * dx + yy * dy, z: xz * dx + yz * dy }
            }
        }
    }
    // The platform's plane round an opened folder, for a fan, arc, stack or
    // ring that lies on it: the scene's own x and y, in the panel's pixels,
    // with the dock's middle at the origin. `origin` is the rim beside the
    // folder, `outward` the way out of the dock there, `radius` the rim's
    // distance there. `toView(x, y)` is where a child standing at that point
    // has its middle in this item's pixels, and how large it is drawn there
    // (1 at the folder's depth), or null behind the camera: children stand
    // on the plane as the dock's icons stand on the platform. `rimAt(turn)`
    // is the rim's distance in any direction, `icons` where the dock's icons
    // stand on the plane.
    function folderPlane(entryIndex) {
        const node = worldEntries.objectAt(entryIndex)
        if (!rendererReady || !node || !node.inputAnchor) return null
        const foot = sceneContent.mapPositionFromScene(node.scenePosition)
        const lift = sceneContent.mapPositionFromScene(node.inputAnchor.scenePosition).minus(foot)
        const radius = Math.hypot(foot.x, foot.y)
        if (!(radius > 0)) return null
        const ux = foot.x / radius, uy = foot.y / radius
        const edge = Math.max(radius, folderRimDistance(ux, uy, radius))
        const depth = root.projectScenePoint(node.inputAnchor.scenePosition).z
        const frame = root.cameraMap(function(x, y) { return Qt.vector3d(x, y, foot.z).plus(lift) })
        // A unit above the plane, in the camera's frame: a band twisting
        // out of the plane stands that way.
        const raised = root.cameraMap(function(x, y) { return Qt.vector3d(x, y, foot.z + 1).plus(lift) }).at(0, 0)
        const level = frame.at(0, 0)
        const up = { x: raised.x - level.x, y: raised.y - level.y, z: raised.z - level.z }
        const near = camera.clipNear, distance = cameraDistance, middleX = width / 2, middleY = height / 2
        // `h` raises the point that far above the plane.
        const view = function(x, y, h) {
            const base = frame.at(x, y), rise = Number(h) || 0
            const point = { x: base.x + up.x * rise, y: base.y + up.y * rise, z: base.z + up.z * rise }
            const ahead = -point.z
            if (!(ahead > near + 1e-6)) return null
            const factor = distance / ahead
            return { x: middleX + point.x * factor, y: middleY - point.y * factor, scale: depth / (ahead - near) }
        }
        // Where every icon of the dock, the folder's own among them, stands.
        const icons = []
        for (let index = 0; index < worldEntries.count; ++index) {
            const entry = worldEntries.objectAt(index)
            if (!entry) continue
            const base = sceneContent.mapPositionFromScene(entry.scenePosition)
            icons.push({ x: base.x, y: base.y })
        }
        return {
            origin: { x: ux * edge, y: uy * edge }, outward: { x: ux, y: uy }, radius: edge, icons: icons,
            // The rim's distance the way `turn` radians point on the plane.
            rimAt: function(turn) {
                return Math.max(radius, root.folderRimDistance(Math.cos(turn), Math.sin(turn), radius))
            },
            // Projected as projectScenePoint() does.
            toView: view,
            // The plane about (ox, oy) as the panel's middle is seen: a shape
            // beside the dock keeps the panel's own tilt and proportions
            // instead of turning with the perspective far out to one side,
            // placed and sized as seen at that point; each child keeps the
            // size its own place gives it.
            alignedAt: function(ox, oy) {
                const centre = view(0, 0), atX = view(1, 0), atY = view(0, 1), atZ = view(0, 0, 1), origin = view(ox, oy)
                if (!centre || !atX || !atY || !atZ || !origin) return null
                const k = origin.scale / centre.scale
                const xx = (atX.x - centre.x) * k, xy = (atX.y - centre.y) * k
                const yx = (atY.x - centre.x) * k, yy = (atY.y - centre.y) * k
                const zx = (atZ.x - centre.x) * k, zy = (atZ.y - centre.y) * k
                return function(x, y, h) {
                    const own = view(x, y, h)
                    if (!own) return null
                    const dx = x - ox, dy = y - oy, rise = Number(h) || 0
                    return { x: origin.x + xx * dx + yx * dy + zx * rise,
                             y: origin.y + xy * dx + yy * dy + zy * rise, scale: own.scale }
                }
            }
        }
    }
    // The decoration's outline as the camera sees it, in this item's pixels:
    // the points it gives of itself (PanelDecoration3D.outlineVertices), its
    // far half bent up as it is drawn (decoration-surface.vert), carried
    // through its frame, as the platform's vertices are below. One behind the
    // camera is seen nowhere (NaN).
    function decorationPointsSeen() {
        const frame = platformDecoration.solidFrame()
        const seen = function(point) {
            const local = camera.mapPositionFromScene(point)
            return { x: local.x, y: local.y, z: local.z }
        }
        const o = seen(frame.origin), ex = seen(frame.x), ey = seen(frame.y), ez = seen(frame.z)
        const flat = platformDecoration.outlineVertices, points = []
        for (let index = 0; index + 2 < flat.length; index += 3) {
            const bent = PlatformGeometry.foldPoint(
                [Number(flat[index]), Number(flat[index + 1]), Number(flat[index + 2])], platformFold, 0)
            const x = bent[0], y = bent[1], z = bent[2]
            const ahead = -(o.z + (ex.z - o.z) * x + (ey.z - o.z) * y + (ez.z - o.z) * z)
            if (!(ahead > camera.clipNear + 1e-6)) {
                points.push({ x: NaN, y: NaN })
                continue
            }
            const factor = cameraDistance / ahead
            points.push({ x: width / 2 + (o.x + (ex.x - o.x) * x + (ey.x - o.x) * y + (ez.x - o.x) * z) * factor,
                          y: height / 2 - (o.y + (ex.y - o.y) * x + (ey.y - o.y) * y + (ez.y - o.y) * z) * factor })
        }
        return points
    }
    // What an opened folder's children keep clear of, in this item's
    // pixels: the platform as drawn (`hull`, the convex outline round its
    // mesh as the camera sees it) and every icon with the stand under it
    // (`rects`). The mesh's corners go through one affine map to the
    // camera, so even a large platform is only arithmetic.
    function folderKeepOut() {
        if (!rendererReady) return null
        const points = []
        const mesh = platform.visible && platformMesh && platformMesh.positions ? platformMesh.positions : []
        if (mesh.length) {
            const seen = function(x, y, z) {
                const point = camera.mapPositionFromScene(platform.mapPositionToScene(Qt.vector3d(x, y, z)))
                return { x: point.x, y: point.y, z: point.z }
            }
            const o = seen(0, 0, 0), ex = seen(1, 0, 0), ey = seen(0, 1, 0), ez = seen(0, 0, 1)
            const stride = Math.max(1, Math.floor(mesh.length / 1500))
            for (let index = 0; index < mesh.length; index += stride) {
                const x = Number(mesh[index][0]), y = Number(mesh[index][1]), z = Number(mesh[index][2])
                const ahead = -(o.z + (ex.z - o.z) * x + (ey.z - o.z) * y + (ez.z - o.z) * z)
                if (!(ahead > camera.clipNear + 1e-6)) continue
                const factor = cameraDistance / ahead
                points.push({ x: width / 2 + (o.x + (ex.x - o.x) * x + (ey.x - o.x) * y + (ez.x - o.x) * z) * factor,
                              y: height / 2 - (o.y + (ex.y - o.y) * x + (ey.y - o.y) * y + (ez.y - o.y) * z) * factor })
            }
        }
        // Under a decoration the platform is not drawn: the decoration's
        // solid is the panel's outline then.
        if (decorationShown)
            for (const point of decorationPointsSeen())
                if (Number.isFinite(point.x)) points.push(point)
        // An icon's square with its tile round it, and its stand down to the
        // platform, as drawn; none for an icon behind the camera.
        const rects = (projectedEntryGeometry || []).filter(function(rect) {
            return rect.width > 0
        }).map(function(rect) {
            const footX = Number.isFinite(rect.footX) ? rect.footX : rect.x + rect.width / 2
            const footY = Number.isFinite(rect.footY) ? rect.footY : rect.y + rect.height
            const footHalf = Number(rect.footHalf) || 0
            const left = Math.min(rect.x - rect.width * 0.15, footX - footHalf)
            const right = Math.max(rect.x + rect.width * 1.15, footX + footHalf)
            const top = rect.y - rect.height * 0.15
            const bottom = Math.max(rect.y + rect.height * 1.5, footY + footHalf * 0.5)
            return { x: left, y: top, width: right - left, height: bottom - top }
        })
        return { hull: LayoutEngine.convexHull(points), rects: rects }
    }
    // How far the platform's rim is from the dock's middle along (ux, uy),
    // in the scene's units: an ellipse's reach for a generated platform, the
    // farthest vertex near that direction for a theme's mesh; `fallback`
    // without a platform to measure. The platform is stretched (Scale X and
    // Y) in its own frame, which then turns with the layout.
    function folderRimDistance(ux, uy, fallback) {
        const turn = Math.atan2(uy, ux) + layoutAngle * Math.PI / 180
        if (generatedPlatform)
            return platformScale / Math.hypot(Math.cos(turn) / Math.max(0.01, platformReachX * shownScaleX),
                                              Math.sin(turn) / Math.max(0.01, platformReachY * shownScaleY))
        if (platformMesh && platformMesh.positions) {
            let farthest = 0
            for (const vertex of platformMesh.positions) {
                const x = Number(vertex[0]) * shownScaleX, y = Number(vertex[1]) * shownScaleY
                const along = x * Math.cos(turn) + y * Math.sin(turn)
                const across = -x * Math.sin(turn) + y * Math.cos(turn)
                if (along > 0 && Math.abs(across) <= along * 0.27) farthest = Math.max(farthest, along)
            }
            if (farthest > 0) return farthest * platformScale
        }
        return fallback
    }
    // The platform's edge beside the entry and the way out of the platform
    // there, as drawn: where a folder's fan, arc, stack or ring opens from on
    // a 3D panel. `start` lies `margin` screen pixels outside the platform's
    // rim on the entry's own radial line, `direction` is that line as the
    // camera sees it; both in view pixels.
    function folderOutwardRay(entryIndex, margin) {
        const node = worldEntries.objectAt(entryIndex)
        if (!rendererReady || !node || !node.inputAnchor) return null
        const foot = sceneContent.mapPositionFromScene(node.scenePosition)
        const radius = Math.hypot(foot.x, foot.y)
        if (!(radius > 0)) return null
        const ux = foot.x / radius, uy = foot.y / radius
        const edge = Math.max(radius, folderRimDistance(ux, uy, radius))
        const usable = point => Number.isFinite(point.x) && Number.isFinite(point.y) && point.z > 0
        const at = distance => root.projectScenePoint(sceneContent.mapPositionToScene(
            Qt.vector3d(ux * distance, uy * distance, foot.z)))
        const start = at(edge), further = at(edge + Math.max(1, radius) * 0.25)
        if (!usable(start) || !usable(further)) return null
        const dx = further.x - start.x, dy = further.y - start.y, length = Math.hypot(dx, dy)
        if (!(length > 1e-6)) return null
        const gap = Math.max(0, Number(margin) || 0)
        return { start: { x: start.x + dx / length * gap, y: start.y + dy / length * gap },
                 direction: { x: dx / length, y: dy / length } }
    }
    // Whether the projection below is out of date. Every change it depends
    // on marks it: the view's size, the camera, the panel's frame, every
    // icon's resting square (its anchor, which a hologram's float and light
    // do not move) and stand, and whatever moves the hit tests. A frame that
    // changes none of it (a hologram's flicker, a decoration's lights, thirty
    // times a second) leaves the projection as it is; worked out after every
    // frame, it took over a millisecond each time. It is looked at once a
    // second all the same, should a change come without a signal.
    property bool projectionStale: true
    property double projectedAt: 0
    // Where an icon that reaches behind the camera stands for the pointer and
    // for folders: nowhere. No size, and far from every point.
    readonly property var unseenEntryRect: ({ x: -100000, y: -100000, width: 0, height: 0,
        centerX: -100000, centerY: -100000, depth: 0, footX: -100000, footY: -100000, footHalf: 0 })
    // True once every icon was looked at, one behind the camera too; false
    // while the scene or an icon is not ready to be.
    function updateProjection() {
        if (!rendererReady || width <= 0 || height <= 0) return false
        const result = []
        for (let i = 0; i < worldEntries.count; ++i) {
            const node = worldEntries.objectAt(i)
            if (!node || !node.inputAnchor) return false
            // The icon's resting square, as the camera sees it.
            const half = node.size / 2
            const points = [[-half, -half], [half, -half], [half, half], [-half, half]].map(p =>
                root.projectScenePoint(node.restsAt(p[0], p[1])))
            const left = Math.min(...points.map(p => p.x)), top = Math.min(...points.map(p => p.y))
            const right = Math.max(...points.map(p => p.x)), bottom = Math.max(...points.map(p => p.y))
            // On a panel scaled up and tilted the near icons pass the camera;
            // the others are still drawn, and stay where they are drawn.
            if (![left, top, right, bottom].every(Number.isFinite) || right <= left || bottom <= top) {
                result.push(unseenEntryRect)
                continue
            }
            const center = root.projectScenePoint(node.restsAt(0, 0))
            // Its stand as drawn: the foot on the platform and the stand's
            // reach there, so an opened folder keeps clear of the whole.
            // The stand's foot: the entry stands at the top of its stand, in the
            // platform's frame, so the foot is that place lowered by the stand's
            // height along the platform's normal. The stand's reach is its
            // shape's reach at the entry's pedestal scale; a bowl reaches the
            // same way all round, so the frame's x serves.
            const standHeight = root.pedestalDrawn ? Number(node.pedestalTop) || 0 : 0
            const reach = root.pedestalDrawn
                ? PlatformGeometry.pedestalShapeReach(root.pedestalKind) * (Number(node.pedestalScale) || 0) : 0
            const frame = node.parent && node.parent.mapPositionToScene ? node.parent : null
            const footPlace = Qt.vector3d(node.position.x, node.position.y, node.position.z - standHeight)
            const foot = frame && standHeight > 0 ? root.projectScenePoint(frame.mapPositionToScene(footPlace)) : center
            const footEdge = frame && standHeight > 0 && reach > 0
                ? root.projectScenePoint(frame.mapPositionToScene(footPlace.plus(Qt.vector3d(reach, 0, 0)))) : foot
            const footHalf = Number.isFinite(footEdge.x) && Number.isFinite(footEdge.y)
                ? Math.hypot(footEdge.x - foot.x, footEdge.y - foot.y) : 0
            result.push({x: left, y: top, width: right-left, height: bottom-top,
                centerX: center.x, centerY: center.y, depth: center.z,
                footX: Number.isFinite(foot.x) ? foot.x : center.x, footY: Number.isFinite(foot.y) ? foot.y : center.y,
                footHalf: footHalf})
        }
        if (JSON.stringify(result) !== JSON.stringify(projectedEntryGeometry)) projectedEntryGeometry = result
        // The dock's centre as drawn: the platform's middle at its top. A
        // folder's contents open away from it, not from the icons' heads.
        const centre = root.projectScenePoint(sceneContent.mapPositionToScene(Qt.vector3d(0, 0, platformTop)))
        if (Number.isFinite(centre.x) && Number.isFinite(centre.y)
                && (centre.x !== projectedCentre.x || centre.y !== projectedCentre.y))
            projectedCentre = Qt.point(centre.x, centre.y)
        return true
    }

    // The box round a mesh's corners in its own units, [least x, y, z,
    // greatest x, y, z], or null without a mesh.
    function meshBox(mesh) {
        const positions = mesh && mesh.positions
        if (!positions || !positions.length) return null
        const box = [Infinity, Infinity, Infinity, -Infinity, -Infinity, -Infinity]
        for (const vertex of positions)
            for (let axis = 0; axis < 3; ++axis) {
                const value = Number(vertex[axis])
                if (value < box[axis]) box[axis] = value
                if (value > box[axis + 3]) box[axis + 3] = value
            }
        return box.every(Number.isFinite) ? box : null
    }
    readonly property var platformBox: platformMeasured(platformMesh).box
    readonly property var pedestalBox: meshBox(pedestalMesh)
    // An icon's picture, a #Rectangle, in its own units.
    readonly property var pictureBox: [-50, -50, 0, 50, 50, 0]
    // Kept round what reaches out of the box: the glow's halo, and a little
    // for antialiasing and a stand's own motion.
    readonly property real overflowPadding: 12 + glowRoom
    readonly property real overflowStep: 32
    property int overflowRevision: -1
    // Measured again as a glow is switched on or off with nothing moving.
    onOverflowPaddingChanged: overflowRevision = -1
    onGlowRoomBesidesMotionChanged: overflowRevision = -1
    onOverflowXChanged: hitTestsChanged()
    onOverflowYChanged: hitTestsChanged()
    // How far the drawn scene reaches out of the panel's box, measured on the
    // corners of the platform and its parts, or on the decoration in its
    // place, of every icon's picture with its magnification and motion, of
    // the glass bubble round it, of every stand, and of the handles while
    // editing, as the camera sees them
    // now.
    function updateOverflow() {
        if (!rendererReady || width <= 0 || height <= 0) return
        const revision = hitRevision * 2 + (editMode ? 1 : 0)
        if (revision === overflowRevision) return
        overflowRevision = revision
        let left = Infinity, top = Infinity, right = -Infinity, bottom = -Infinity, lost = false
        const take = function(point) {
            if (!Number.isFinite(point.x) || !Number.isFinite(point.y)) {
                lost = true
                return
            }
            left = Math.min(left, point.x)
            right = Math.max(right, point.x)
            top = Math.min(top, point.y)
            bottom = Math.max(bottom, point.y)
        }
        const takeBox = function(node, box) {
            if (!node || !box || !node.visible) return
            for (let corner = 0; corner < 8; ++corner)
                take(projectScenePoint(node.mapPositionToScene(Qt.vector3d(
                    box[corner & 1 ? 3 : 0], box[corner & 2 ? 4 : 1], box[corner & 4 ? 5 : 2]))))
        }
        takeBox(platform, platformBox)
        // An edge panel's decoration, drawn in the platform's place.
        if (edgeDecorationSeen) {
            take({ x: width / 2 + edgeDecorationSeen.left, y: height / 2 + edgeDecorationSeen.top })
            take({ x: width / 2 + edgeDecorationSeen.right, y: height / 2 + edgeDecorationSeen.bottom })
        }
        // A free panel's decoration, by the points it gives of its outline;
        // between them it may reach a few pixels further, the more the
        // larger it is drawn.
        if (decorationShown && !edgePanel) {
            const between = 4 * Math.max(1, shownScale * Math.max(shownScaleX, shownScaleY))
            for (const point of decorationPointsSeen()) {
                take({ x: point.x - between, y: point.y - between })
                take({ x: point.x + between, y: point.y + between })
            }
        }
        for (let index = 0; index < panelPartNodes.count; ++index) {
            const part = panelPartNodes.objectAt(index)
            if (part) takeBox(part, part.meshBox)
        }
        for (let index = 0; index < worldEntries.count; ++index) {
            const node = worldEntries.objectAt(index)
            if (!node || !node.visible) continue
            takeBox(node.glyphModel, pictureBox)
            takeBox(node.bubbleShell, node.bubbleBox)
            if (pedestalDrawn)
                takeBox(pedestalOnPanel ? node.standOnPanel : node.standFacing, pedestalBox)
        }
        if (editMode) {
            const origin = gizmo.scenePosition, reach = gizmoLength * 1.25
            for (const direction of [Qt.vector3d(1, 0, 0), Qt.vector3d(0, 1, 0), Qt.vector3d(0, 0, 1),
                                     camera.right, camera.up])
                for (const sign of [-1, 1])
                    take(projectScenePoint(origin.plus(direction.times(sign * reach))))
        }
        // A scene that reaches behind the camera fills all it can. Otherwise
        // the reach is how far the scene reaches out of the box, less than
        // nothing while it stays inside: a ring that fits its box still
        // needs room for its glow's light.
        const limitX = Math.max(width, Screen.width), limitY = Math.max(height, Screen.height)
        const reachX = lost ? limitX : Math.min(limitX, Math.max(-left, right - width))
        const reachY = lost ? limitY : Math.min(limitY, Math.max(-top, bottom - height))
        overflowX = steppedOverflow(overflowX, reachX,
            edgePanel && !edgeStanding ? edgeAlongPadding(reachX) : overflowPadding)
        overflowY = steppedOverflow(overflowY, reachY,
            edgePanel && edgeStanding ? edgeAlongPadding(reachY) : overflowPadding)
    }
    // An edge panel's view runs the panel's whole length. Along it the room
    // is that of every glow but the icons' animation's, and the animation's
    // glow, kept ready or lit, gets room only as far as the view still fits
    // the texture its quality draws at (textureLimit): a long panel is never
    // drawn at a lower resolution for a glow the pointer may light, and its
    // view keeps its size when the pointer lights one. Across the panel,
    // where the see-through window or a bar's window follows the view, the
    // room is overflowPadding, as on a free panel.
    function edgeAlongPadding(reach) {
        const fit = (textureLimit / resolutionScale - edgeAlong) / 2 - Math.max(0, reach)
            - 12 - 2 * overflowStep
        return 12 + Math.max(glowRoomBesidesMotion, Math.min(glowRoom, fit))
    }
    // A margin with room for `reach` and the padding round it: none while
    // nothing reaches out and nothing glows (a larger view costs every frame
    // its pixels), room for the light as soon as something glows, grown in
    // steps with one to spare, given back only once two are free.
    function steppedOverflow(current, reach, padding) {
        const needed = reach > 0.5 || padding > 12 ? reach + padding : 0
        const stepped = needed > 0.5 ? (Math.ceil(needed / overflowStep) + 1) * overflowStep : 0
        return needed > current || needed <= current - 2 * overflowStep ? stepped : current
    }

    // RenderStats throttles change notifications. A static scene can stop
    // before that interval, so also inspect it after an actual window frame.
    function observeCompletedFrame() {
        if (view.visible && view.renderStats.frameTime > 0)
            completedFrameObserved = true
    }

    // Native frame updates belong to this scene. A Loader replacement may
    // invalidate its QML context before an engine-wide callLater runs.
    Timer {
        id: frameUpdates
        interval: 0
        repeat: false
        onTriggered: {
            if (!root.completedFrameObserved)
                root.observeCompletedFrame()
            if (root.projectionStale || Date.now() - root.projectedAt > 1000) {
                // Marked again by any change while it is worked out.
                root.projectionStale = false
                if (root.updateProjection())
                    root.projectedAt = Date.now()
                else
                    root.projectionStale = true
            }
            root.updateOverflow()
            if (root.editMode)
                root.updateEndOnAxes()
        }
    }
    Component.onDestruction: {
        holdHologramClock(false)
        frameUpdates.stop()
        // Every texture drawn from a live item lets go of it before the
        // scene leaves its window: Qt Quick 3D refreshes such a texture from
        // the item's window after every frame until the texture itself is
        // deleted, and a layer freed meanwhile crashed it. The mirror sheet,
        // the panel's and stands' looks, and the layers they are drawn
        // through; the icons' own let go with their entries.
        reflectionsAllowed = false
        reflectionTexture.sourceItem = null
        selectedMaterialTexture.sourceItem = null
        selectedPedestalTexture.sourceItem = null
        selectedPedestalNormal.sourceItem = null
        selectedMaterialNormal.sourceItem = null
        surfaceTexture.sourceItem = null
        panelLightningTexture.sourceItem = null
        standLightningTexture.sourceItem = null
        seamlessMaterial.sourceItem = null
        seamlessNormal.sourceItem = null
    }
    Connections {
        target: root.Window.window
        function onFrameSwapped() { frameUpdates.start() }
    }

    function bounded(key, fallback, minimum, maximum) {
        const value = Number((sceneDefinition || ({}))[key])
        return Number.isFinite(value) ? Math.max(minimum, Math.min(maximum, value)) : fallback
    }

    function partsForScope(scope) {
        const definitions = (sceneDefinition || ({})).parts || []
        const data = (sceneResources || ({})).parts || []
        const result = []
        for (let index = 0; index < definitions.length; ++index) {
            if (definitions[index].scope === scope)
                result.push({ definition: definitions[index], resources: data[index] || ({}) })
        }
        return result
    }
    function partTriangles(parts) {
        return parts.reduce(function(count, part) {
            return count + Number((part.resources.mesh || ({})).indexes?.length || 0) / 3
        }, 0)
    }
    function partOpenAmount(part) {
        return part.mechanism === mechanism ? Math.max(0, Math.min(1, 1 - collapseProgress)) : 1
    }
    function number(object, key, fallback) {
        const value = Number((object || ({}))[key])
        return Number.isFinite(value) ? value : fallback
    }

    // An icon's or a tile's picture on a flat card, as see-through as it is.
    component PictureCard: StraightOnSurface {
        reflections: root.reflections ? 1 : 0
        usePicture: 1
        seeThrough: 1
        // Only what is fully clear is left out.
        alphaCut: 1 / 255
        sourceBlend: CustomMaterial.SrcAlpha
        destinationBlend: CustomMaterial.OneMinusSrcAlpha
        sourceAlphaBlend: CustomMaterial.One
        destinationAlphaBlend: CustomMaterial.OneMinusSrcAlpha
        cullMode: Material.NoCulling
    }

    // A clear-ground look - lightning, aurora - in its palette over its dark
    // sky, as strong as the Background asks, for the 3D surfaces drawn in it:
    // the platform's and the stands'. Drawn only into their textures. It is
    // never fully clear: a built-in material makes a fully clear part of an
    // item's picture glow white on some graphics cards (StraightOnSurface), so
    // the sky, however faint, is always there.
    component LookComposite: Item {
        // Whether a surface is drawn in this look: only then is it loaded.
        property bool active: false
        property string look: "lightning"
        property string lookPalette: ""
        property real background: 0
        readonly property bool ready: light.status === Image.Ready
        visible: active
        width: 512
        height: 512
        Rectangle {
            anchors.fill: parent
            color: "rgb(" + LayoutEngine.themeStyle(parent.look, "", 48).skyColour + ")"
            opacity: Math.max(1 / 255, Math.min(1, parent.background))
        }
        Image {
            id: light
            anchors.fill: parent
            // Only a surface drawn in a clear-ground look loads its light.
            source: parent.active && parent.look.length
                ? Qt.resolvedUrl("../materials/" + LayoutEngine.lookTexture(parent.look, parent.lookPalette) + ".png") : ""
            sourceSize: Qt.size(512, 512)
            asynchronous: true
            cache: true
        }
    }
    readonly property var clearLooks: ["lightning", "aurora"]
    function lookPalette(look, prefix) {
        return String((sceneDefinition || ({}))[prefix + "LookColour"] || "")
    }
    readonly property string panelPalette: lookPalette(textureMaterial, "panel")
    readonly property string pedestalPalette: lookPalette(pedestalTextureLook, "pedestal")
    // A palette of its own replaces the look's colours, so nothing tints it.
    readonly property bool panelRepainted: LayoutEngine.lookTexture(textureMaterial, panelPalette) !== textureMaterial
    readonly property real panelLookBackground: bounded("panelLookBackground", 0.5, 0, 1)
    readonly property real pedestalLookBackground: bounded("pedestalLookBackground", 0.5, 0, 1)
    LookComposite {
        id: panelLightning
        active: root.clearLooks.includes(root.textureMaterial)
        look: root.textureMaterial
        lookPalette: root.lookPalette(root.textureMaterial, "panel")
        background: root.panelLookBackground
    }
    // Every picture a 3D surface wears through an item brings its own smaller
    // versions (mipmap): Qt Quick 3D makes none for such a texture, and a
    // picture 512 pixels wide on a stand 60 wide came out as grain and stripes.
    ShaderEffectSource {
        id: panelLightningTexture
        mipmap: true
        sourceItem: root.releasing ? null : panelLightning.active ? panelLightning : null
        hideSource: true
        live: true
        visible: false
        textureSize: Qt.size(512, 512)
    }
    LookComposite {
        id: standLightning
        active: root.clearLooks.includes(root.pedestalTextureLook)
        look: root.pedestalTextureLook
        lookPalette: root.lookPalette(root.pedestalTextureLook, "pedestal")
        background: root.pedestalLookBackground
    }
    ShaderEffectSource {
        id: standLightningTexture
        mipmap: true
        sourceItem: root.releasing ? null : standLightning.active ? standLightning : null
        hideSource: true
        live: true
        visible: false
        textureSize: Qt.size(512, 512)
    }

    Image {
        id: materialImage
        visible: false
        mipmap: true
        source: root.materialTextureSource
        sourceSize: Qt.size(512, 512)
        asynchronous: true
        cache: true
    }

    // The material and its relief map as a generated band wears them: a
    // photograph's two ends do not match, and where the band closes they
    // would meet as a line across it (a hologram's inline draws it bright).
    // Each is faded at its ends into itself (shaders/seamless.frag).
    ShaderEffect {
        id: seamlessMaterialEffect
        width: Math.max(1, materialImage.implicitWidth)
        height: Math.max(1, materialImage.implicitHeight)
        property variant source: materialImage
        property real blend: 0.25
        fragmentShader: "../shaders/seamless.frag.qsb"
    }
    ShaderEffectSource {
        id: seamlessMaterial
        mipmap: true
        visible: false
        sourceItem: root.releasing ? null : seamlessMaterialEffect
        hideSource: true
        width: seamlessMaterialEffect.width
        height: seamlessMaterialEffect.height
    }
    ShaderEffect {
        id: seamlessNormalEffect
        width: Math.max(1, materialNormalImage.implicitWidth)
        height: Math.max(1, materialNormalImage.implicitHeight)
        property variant source: materialNormalImage
        property real blend: 0.25
        fragmentShader: "../shaders/seamless.frag.qsb"
    }
    ShaderEffectSource {
        id: seamlessNormal
        mipmap: true
        visible: false
        sourceItem: root.releasing ? null : seamlessNormalEffect
        hideSource: true
        width: seamlessNormalEffect.width
        height: seamlessNormalEffect.height
    }

    Image {
        id: pedestalImage
        visible: false
        mipmap: true
        source: root.pedestalTextureSource
        sourceSize: Qt.size(512, 512)
        asynchronous: true
        cache: true
    }

    Image {
        id: pedestalNormalImage
        visible: false
        mipmap: true
        source: root.pedestalNormalSource
        sourceSize: Qt.size(512, 512)
        asynchronous: true
        cache: true
    }

    Image {
        id: materialNormalImage
        visible: false
        mipmap: true
        source: root.materialNormalSource
        sourceSize: Qt.size(512, 512)
        asynchronous: true
        cache: true
    }

    Image {
        id: textureImage
        visible: false
        mipmap: true
        source: root.textureSource
        asynchronous: true
        sourceSize: Qt.size(1024, 1024)
        cache: false
    }

    Row {
        objectName: "mesh-gizmo-toolbar"
        visible: root.editMode && root.rendererReady
        anchors.top: parent.top
        anchors.topMargin: 4
        anchors.horizontalCenter: parent.horizontalCenter
        spacing: 4
        z: 3
        Repeater {
            model: [{ mode: "move", label: qsTr("Move") }, { mode: "rotate", label: qsTr("Rotate") },
                    { mode: "scale", label: qsTr("Scale") }]
            delegate: Rectangle {
                id: modeButton
                required property var modelData
                objectName: "mesh-gizmo-mode-" + modelData.mode
                width: modeLabel.implicitWidth + 16
                height: modeLabel.implicitHeight + 8
                radius: 4
                color: root.gizmoMode === modelData.mode ? "#2f6f88" : "#cc1b2831"
                border.color: "#73cfe7"
                Accessible.role: Accessible.Button
                Accessible.name: modelData.label
                Accessible.onPressAction: root.gizmoMode = modelData.mode
                Text {
                    id: modeLabel
                    anchors.centerIn: parent
                    text: modeButton.modelData.label
                    color: "#f4f8fb"
                    font.pixelSize: 11
                }
                TapHandler { onTapped: root.gizmoMode = modeButton.modelData.mode }
            }
        }
    }
    // How to drag what is not obvious: the body itself, and an arrow that
    // points at the viewer.
    DesktopLabel {
        objectName: "mesh-gizmo-hint"
        visible: root.editMode && root.rendererReady
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 4
        anchors.horizontalCenter: parent.horizontalCenter
        // A whole number of pixels wide, so centred it stands on whole
        // pixels and its letters stay sharp.
        width: Math.ceil(Math.min(implicitWidth, parent.width - 8))
        z: 3
        wrapMode: Text.Wrap
        horizontalAlignment: Text.AlignHCenter
        color: "#f4f8fb"
        font.pixelSize: 11
        text: root.gizmoMode === "move" && root.endOnAxes.length > 0
            ? qsTr("The %1 arrow points at you: drag it up or down.")
                .arg(root.endOnAxes.map(function(axis) { return axis.toUpperCase() }).join(", "))
            : qsTr("Drag the platform to tilt and turn it.")
    }

    MouseArea {
        objectName: "mesh-gizmo-input"
        // Wherever the scene is drawn, the handles included.
        x: view.x
        y: view.y
        width: view.width
        height: view.height
        z: 2
        // While editing, the whole panel belongs to the handles: a press that
        // misses them does nothing, so no application starts by accident.
        // Outside the panel's box such a press is left to the desktop.
        enabled: root.editMode && root.rendererReady
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        preventStealing: true
        onPressed: function(mouse) {
            const x = mouse.x + view.x, y = mouse.y + view.y
            const outside = x < 0 || y < 0 || x > root.width || y > root.height
            if (mouse.button === Qt.RightButton) {
                if (outside && !root.dragStart) mouse.accepted = false
                root.cancelGizmoDrag()
                return
            }
            // A handle first; otherwise a press on the platform or its icons
            // takes the body, to tilt and turn it.
            const handle = root.gizmoHandleAt(x, y)
            if (handle)
                root.beginGizmoDrag(handle, x, y)
            else if (root.containsInputPoint(Qt.point(x, y)))
                root.beginGizmoDrag({ mode: "orbit", axis: "body" }, x, y)
            else if (outside)
                mouse.accepted = false
        }
        onPositionChanged: function(mouse) {
            if (root.dragStart)
                root.updateGizmoDrag(mouse.x + view.x, mouse.y + view.y, mouse.modifiers)
        }
        onReleased: function(mouse) {
            if (mouse.button !== Qt.LeftButton || !root.dragStart)
                return
            // The keys held when the button is let go decide the result.
            root.updateGizmoDrag(mouse.x + view.x, mouse.y + view.y, mouse.modifiers)
            root.finishGizmoDrag()
        }
        onCanceled: root.cancelGizmoDrag()
    }
    Shortcut {
        sequences: [StandardKey.Cancel]
        enabled: root.dragStart !== null
        onActivated: root.cancelGizmoDrag()
    }

    // The mirror images' sheet: as wide as the view, clipped away on screen,
    // drawn into the water's texture only.
    Item {
        clip: true
        width: 1
        height: 1
        Item {
            id: mirrorSheet
            objectName: "river-mirror-sheet"
            width: view.width
            height: view.height
            Repeater {
                model: root.waterReflections ? worldEntries.count : 0
                // A shader effect with Qt's own default shaders draws its
                // source's texture as it is: the icon's picture item is an
                // offscreen texture provider with no size of its own, which
                // a layer of it would render as nothing.
                delegate: ShaderEffect {
                    id: mirrorSprite
                    required property int index
                    objectName: "mirror-glyph-" + index
                    readonly property var entryNode: root.entryVisuals.length >= 0 ? worldEntries.objectAt(index) : null
                    readonly property var glyph: entryNode ? entryNode.glyphModel : null
                    // Where the icon's mirror image lies on the view, and how
                    // large it is there: the icon's picture is a hundred units
                    // square at the glyph's scale, seen at the mirror point's
                    // depth. Read with the camera's angles so a turn of the
                    // scene moves it too.
                    readonly property var place: {
                        if (!glyph || !glyph.visible) return null
                        const angles = [root.shownPitch, root.shownYaw, root.shownRoll, root.edgeTilt,
                                        root.cameraDistance, view.width, view.height]
                        const mapped = view.mapFrom3DScene(root.reflectedPoint(glyph.scenePosition))
                        if (!(mapped.z > 0)) return null
                        const focal = (view.height / 2) / Math.tan(root.viewFieldOfView * Math.PI / 360)
                        const size = 100 * glyph.sceneScale.y * focal / (mapped.z + camera.clipNear)
                        return { x: mapped.x, y: mapped.y, size: size }
                    }
                    // The icon's own picture item, as the entry's texture
                    // holds it: when the entry lets go of it, this does too.
                    property variant source: entryNode && entryNode.glyphTexture ? entryNode.glyphTexture.sourceItem : null
                    visible: place !== null && source !== null
                    width: place ? place.size : 1
                    height: place ? place.size : 1
                    x: place ? place.x - width / 2 : 0
                    y: place ? place.y - height / 2 : 0
                    opacity: glyph ? glyph.pictureOpacity : 1
                    // Upside down, as a mirror image in water is.
                    transform: Scale { origin.y: mirrorSprite.height / 2; yScale: -1 }
                }
            }
        }
    }
    // The pointer over the panel, only watched, for a decoration's lights.
    HoverHandler {
        id: decorationPointer
        enabled: root.decorationShown
    }
    View3D {
        id: view
        x: -root.overflowX
        y: -root.overflowY
        width: root.viewWidth
        height: root.viewHeight
        visible: root.rendererReady && !root.sceneConcealed && !root.releasing
        opacity: root.panelOpacity
        explicitTextureWidth: root.targetWidth
        explicitTextureHeight: root.targetHeight
        camera: camera
        environment: root.bloomWanted ? glowEnvironment : plainEnvironment
        SceneEnvironment {
            id: plainEnvironment
            backgroundMode: SceneEnvironment.Transparent
            antialiasingMode: root.effectiveQuality === "low" ? SceneEnvironment.NoAA
                : root.effectiveQuality === "high" ? SceneEnvironment.SSAA : SceneEnvironment.MSAA
            antialiasingQuality: root.effectiveQuality === "high"
                ? SceneEnvironment.VeryHigh : SceneEnvironment.High
        }
        SceneEnvironment {
            id: glowEnvironment
            // Whether the light is spread (the plain one has no such thing).
            readonly property bool glowEnabled: true
            backgroundMode: SceneEnvironment.Transparent
            antialiasingMode: plainEnvironment.antialiasingMode
            antialiasingQuality: plainEnvironment.antialiasingQuality
            // The glow turns the light into the screen's colours itself.
            tonemapMode: SceneEnvironment.TonemapModeNone
            // Every halving of the blur up to the reach (bloomLevels), each
            // scaled up again smoothly (bicubic): a round halo with a soft
            // edge at every quality - bilinear steps drew it square;
            // this strength and intensity are the chosen look.
            effects: PanelGlow {
                levels: root.bloomLevels
                fine: root.effectiveQuality !== "low"
                finerPixels: root.finerPixels
                strength: 0.9
                intensity: 1.6
            }
        }
        // The stand's mesh, one shape for the stand under every icon, and as a
        // whole for the shells of light round it.
        MeshShape {
            id: standShape
            meshData: root.pedestalDrawn ? root.pedestalShownMesh : null
            tangentsWanted: root.pedestalNormalTexture !== null || risesWanted
            risesWanted: root.pedestalPictureRelief || root.standDecorationShown
        }
        MeshShape {
            id: standShellShape
            meshData: root.pedestalDrawn && (root.pedestalGlowAmount > 0 || root.standHologramGlows)
                ? root.pedestalMesh : null
        }
        // The bubble most icons stand in (alike bubbles are one mesh).
        MeshShape {
            id: bubbleShape
            meshData: root.sharedBubble
        }
        // A holographic stand's surface drawn as light, as its look has it; and
        // a holographic platform's, and its rim's. They must be in the scene
        // even while nothing wears them: a material outside it that lets go of
        // a texture makes Qt free that texture under all the others wearing
        // it, and the next picture crashes.
        HologramLookSurface {
            id: standHologramLook
            light: standLight
            values: root.pedestalMaterialData || ({})
            surface: root.pedestalTexture
            surfaceNormal: standShape.tangentsReady ? root.pedestalNormalTexture : null
            vertexColoured: standShape.coloured
            emissionScale: root.emissionScale
        }
        HologramLookSurface {
            id: platformHologramLook
            lightShowsBehind: true
            light: platformLight
            values: root.platformMaterial || ({})
            surface: root.themeTexture
            surfaceNormal: platform.reliefReady ? root.themeNormalTexture : null
            vertexColoured: platform.vertexColoured
            emissionScale: root.emissionScale
        }
        HologramLookSurface {
            id: platformHologramRimLook
            lightShowsBehind: true
            light: platformLight
            values: platform.rimValues
            vertexColoured: platform.vertexColoured
            emissionScale: root.emissionScale
        }
        PrincipledMaterial {
            id: standGlowMaterial
            baseColor: "#000000"
            roughness: 1
            specularAmount: 0
            emissiveFactor: root.pedestalGlowLight
            // Drawn with the see-through objects, after what it wraps
            // (underGlow), which hides its inside.
            alphaMode: PrincipledMaterial.Blend
            cullMode: Material.FrontFaceCulling
        }
        PrincipledMaterial {
            id: platformGlowMaterial
            baseColor: "#000000"
            roughness: 1
            specularAmount: 0
            emissiveFactor: root.panelGlowLight
            // Drawn with the see-through objects, after what it wraps
            // (underGlow), which hides its inside.
            alphaMode: PrincipledMaterial.Blend
            cullMode: Material.FrontFaceCulling
        }
        // The glow over the shape itself at the top of its range: its light
        // laid on the platform's surface, as much as panelGlowWash.
        PrincipledMaterial {
            id: platformWashMaterial
            baseColor: "#000000"
            roughness: 1
            specularAmount: 0
            emissiveFactor: root.panelWashLight
            alphaMode: PrincipledMaterial.Blend
            cullMode: Material.BackFaceCulling
        }
        PrincipledMaterial {
            id: tileGlowMaterial
            baseColor: "#000000"
            roughness: 1
            specularAmount: 0
            emissiveFactor: root.tileGlowLight
            // Drawn with the see-through objects, after what it wraps
            // (underGlow), which hides its inside.
            alphaMode: PrincipledMaterial.Blend
            cullMode: Material.FrontFaceCulling
        }
        Texture {
            id: selectedMaterialTexture
            sourceItem: root.releasing || !root.Window.window ? null
                : root.clearLooks.includes(root.textureMaterial)
                    ? (panelLightningTexture.Window.window === root.Window.window ? panelLightningTexture : null)
                : materialImage.Window.window !== root.Window.window ? null
                : root.generatedPlatform ? seamlessMaterial : materialImage
            generateMipmaps: true
            mipFilter: Texture.Linear
            // A generated platform wraps the texture round its band, as
            // many times along it as keep the texture's scale the same both
            // ways; a theme's mesh maps its texture as the theme authored it.
            scaleU: !root.generatedPlatform ? 1
                : root.textureMaterial === "picture" ? root.pictureRepeats
                : Number(root.generatedPlatform.textureRepeats || 1)
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
            positionU: root.textureMaterial === "picture" ? 0
                : root.flowOffset + (root.textureMaterial === "lightning" ? root.lightningShift : 0)
        }
        Texture {
            id: selectedPedestalTexture
            sourceItem: root.releasing || !root.Window.window ? null
                : root.clearLooks.includes(root.pedestalTextureLook)
                    ? (standLightningTexture.Window.window === root.Window.window ? standLightningTexture : null)
                : pedestalImage.Window.window === root.Window.window ? pedestalImage : null
            generateMipmaps: true
            mipFilter: Texture.Linear
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
            positionU: root.pedestalTextureLook === "lightning" ? root.lightningShift : 0
        }
        Texture {
            id: selectedPedestalNormal
            sourceItem: !root.releasing && root.Window.window && pedestalNormalImage.Window.window === root.Window.window
                ? pedestalNormalImage : null
            generateMipmaps: true
            mipFilter: Texture.Linear
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
            positionU: selectedPedestalTexture.positionU
        }
        Texture {
            id: selectedMaterialNormal
            sourceItem: root.releasing || !root.Window.window || materialNormalImage.Window.window !== root.Window.window ? null
                : root.generatedPlatform ? seamlessNormal : materialNormalImage
            generateMipmaps: true
            mipFilter: Texture.Linear
            scaleU: selectedMaterialTexture.scaleU
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
            positionU: root.flowOffset + (root.textureMaterial === "lightning" ? root.lightningShift : 0)
        }
        Texture {
            id: surfaceTexture
            sourceItem: !root.releasing && root.Window.window && textureImage.Window.window === root.Window.window
                ? textureImage : null
            generateMipmaps: true
            mipFilter: Texture.Linear
        }
        // The picture a generated platform wears as a real surface, at its
        // full size, with the blurred halvings its rise follows.
        Texture {
            id: pictureReliefTexture
            source: root.pictureRelief ? root.panelPicture : ""
            generateMipmaps: true
            mipFilter: Texture.Linear
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
        }
        PictureRelief {
            id: platformRelief
            lightShowsBehind: true
            light: root.panelHologramShown ? platformLight : null
            reflections: root.reflections ? 1 : 0
            pictureMap: TextureInput {
                texture: pictureReliefTexture
                enabled: root.pictureRelief
            }
            repeatU: root.pictureRepeats
            lengthU: root.generatedPlatform ? Number(root.generatedPlatform.alongLength || 1) : 1
            lengthV: root.generatedPlatform ? Number(root.generatedPlatform.sectionLength || 1) : 1
            reliefDepth: root.pictureDepth
            keyLightDirection: keyLight.forward.times(-1)
            // A theme's own mesh gets the picture at a generated band's
            // scale, about one picture across 0.9 of the scene's units.
            boxScale: root.generatedPlatform ? 0 : 1.1
            reliefInvert: root.pictureRaisesDark ? 1 : 0
            reliefOutward: root.pictureRisesOut ? 1 : 0
            reliefLevel: root.pictureLevel
            reliefContrast: root.pictureContrast
            reliefSmoothing: root.pictureSmoothing
            meshStep: Number((root.platformMesh || ({})).meshStep || 0.02)
        }
        // The picture a stand wears as a real surface.
        Texture {
            id: pedestalReliefTexture
            source: root.pedestalPictureRelief ? root.pedestalPicture : ""
            generateMipmaps: true
            mipFilter: Texture.Linear
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
        }
        PictureRelief {
            id: standRelief
            light: root.standHologramShown ? standLight : null
            reflections: root.reflections ? 1 : 0
            pictureMap: TextureInput {
                texture: pedestalReliefTexture
                enabled: root.pedestalPictureRelief
            }
            reliefDepth: root.pedestalPictureDepth
            keyLightDirection: keyLight.forward.times(-1)
            // Laid on each face from the side it faces, about ten stones
            // across a stand, so they still read on a small one.
            boxScale: 0.4
            reliefInvert: root.pedestalPictureRaisesDark ? 1 : 0
            reliefOutward: root.pedestalPictureRisesOut ? 1 : 0
            reliefLevel: root.pedestalPictureLevel
            reliefContrast: root.pedestalPictureContrast
            reliefSmoothing: root.pedestalPictureSmoothing
            meshStep: Number((root.pedestalReliefMesh || ({})).meshStep || 0.05)
        }
        // The river or the magma: its water or lava and its relief flowing
        // along the band. A custom material reads its textures from files,
        // not from the rendered image items the built-in materials share.
        Texture {
            id: flowSurfaceTexture
            source: root.flowingSurface ? root.materialTextureSource : ""
            generateMipmaps: true
            mipFilter: Texture.Linear
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
        }
        Texture {
            id: flowReliefTexture
            source: root.flowingSurface ? root.materialNormalSource : ""
            generateMipmaps: true
            mipFilter: Texture.Linear
            tilingModeHorizontal: Texture.Repeat
            tilingModeVertical: Texture.Repeat
        }
        Texture {
            id: reflectionTexture
            sourceItem: !root.releasing && root.waterReflections && mirrorSheet.Window.window === root.Window.window
                ? mirrorSheet : null
        }
        FlowingSurface {
            id: platformFlow
            lightShowsBehind: true
            light: root.panelHologramShown ? platformLight : null
            reflections: root.reflections ? 1 : 0
            surfaceMap: TextureInput {
                texture: flowSurfaceTexture
                enabled: root.flowingSurface
            }
            reliefMap: TextureInput {
                texture: flowReliefTexture
                enabled: root.flowingSurface
            }
            reflectionMap: TextureInput {
                texture: reflectionTexture
                enabled: root.waterReflections
            }
            mirrored: root.waterReflections
            molten: root.moltenFlow
            repeatU: root.generatedPlatform ? Number(root.generatedPlatform.textureRepeats || 1) : 1
            flowOffset: root.flowOffset
        }
        // Tilt first, then turn about the tilted view's own up: tilted 90
        // degrees the panel lies level whatever its turn, which then spins
        // it like a turntable.
        Node {
            objectName: "mesh-camera-rig"
            eulerRotation.x: root.shownPitch
            Node {
            objectName: "mesh-camera-turn"
            eulerRotation.y: root.shownYaw
            PerspectiveCamera {
                id: camera
                fieldOfView: root.viewFieldOfView
                z: root.cameraDistance
                eulerRotation.z: root.shownRoll
                // Farther off, the near plane too, or what lies close together
                // in depth would not be told apart.
                clipNear: root.decorationRound ? Math.max(1, root.cameraDistance / 50) : 1
                onSceneTransformChanged: root.projectionStale = true
                onClipNearChanged: root.projectionStale = true
                // Picking (View3D.pickAll) and Qt's viewport mapping use a
                // projection the camera keeps from its last change, which a
                // view that only changes shape - a margin growing across the
                // panel - leaves behind, so picks missed what is drawn. The
                // far plane moves by a hair with the view's size, so every
                // new shape renews that projection too.
                clipFar: Math.max(100, z * 5) + (root.viewWidth + root.viewHeight) * 1e-4
                // Camera-local coordinates preserve the logical pixel centers
                // without querying viewport matrices during scene construction.

            }
            }
        }
        Node {
            id: sceneContent
            objectName: "mesh-scene-content"
            onSceneTransformChanged: root.projectionStale = true
            // An edge panel turns about its screen's edge (edgeFrame). When
            // a panel becomes an edge panel these may be read a moment before
            // its frame is worked out; they keep the plain place till then.
            position: root.edgePanel && root.edgeFrame ? root.edgeFrame.position
                : Qt.vector3d(root.shownPosition.x, root.shownPosition.y,
                              root.shownPosition.z + root.floatOffset)
            pivot: root.edgePanel && root.edgeFrame ? root.edgeFrame.pivot : Qt.vector3d(0, 0, 0)
            eulerRotation: root.edgePanel && root.edgeFrame ? root.edgeFrame.turn : Qt.vector3d(0, 0, 0)
            scale: root.edgePanel && root.edgeFrame
                ? Qt.vector3d(root.edgeFrame.scale, root.edgeFrame.scale, root.edgeFrame.scale)
                : Qt.vector3d(root.shownScale * root.radialCollapseScale,
                              root.shownScale * root.radialCollapseScale,
                              root.shownScale * root.radialCollapseScale)
        Node {
            id: entryFrame
            eulerRotation.z: -root.layoutAngle
        // One node for each of the panel's own rows: an entry added, removed
        // or moved (a window opening or closing) adds, removes or moves only
        // its own node, at the same moment as its flat delegate, and every
        // other node keeps its textures and solid.
        Repeater3D {
            id: worldEntries
            model: root.geometryWithinBudget && root.entryRowModel ? root.entryRowModel : 0
            onCountChanged: root.projectionStale = true
            delegate: Node {
                id: entryNode
                required property int index
                required property string entryKey
                objectName: "mesh-entry-" + index
                onSizeChanged: root.projectionStale = true
                onPedestalTopChanged: root.projectionStale = true
                onPedestalScaleChanged: root.projectionStale = true
                onPositionChanged: root.projectionStale = true
                readonly property var rect: root.entryGeometryByKey[entryKey] || ({})
                // Typed: finding the same item again tells nothing below it
                // that anything changed.
                readonly property Item entry: root.entryItemsByKey[entryKey] || null
                readonly property Item visual: entry ? entry.meshVisualItem : null
                readonly property var iconMotion: root.motionAllowed && entry ? entry.iconMotion : ({})
                readonly property var glyphMotion: root.motionAllowed && entry ? entry.glyphMotion : ({})
                readonly property var tileMotion: root.motionAllowed && entry ? entry.tileMotion : ({})
                readonly property real size: Number(rect.width || 1)
                readonly property real hoverScale: entry ? Number(entry.visualScale || 1) : 1
                readonly property real elevation: root.autoColumnHeight
                // The stand, in the viewer's frame (x right, y up the screen,
                // z toward the viewer): its foot's middle on the platform at
                // the icon's place, turned by Stand facing; its width per
                // unit and its height (Thickness stretches it; Auto's column is
                // the 3D page's Pedestal height tall). The icon floats its
                // Float height above the stand's top, centred over it.
                readonly property real pedestalScale: size * root.pedestalShapeScale * root.pedestalShownSize
                readonly property real pedestalDepth: root.pedestalShape === "auto" ? size * elevation
                    : root.pedestalKind === "column" ? size * 0.4 * root.pedestalShownSize * root.pedestalThickness
                    : pedestalScale * root.pedestalThickness
                readonly property real pedestalTop: root.pedestalDrawn ? root.pedestalExtentsUnit.top * pedestalScale : 0
                readonly property real pedestalTopX: root.pedestalDrawn ? root.pedestalExtentsUnit.topX * pedestalScale : 0
                readonly property real pedestalGap: !root.pedestalDrawn ? 0
                    : root.pedestalShape === "auto" ? size * 0.02 : size * (0.03 + root.pedestalLift * 0.3)
                // The icon's foot above the entry's root. The picture keeps a
                // margin of 0.07 icon sizes inside its square, as on a flat
                // panel, so the gap the eye sees is the Float height's.
                // A stand wearing the panel's decoration stands as high as its
                // relief rises out of its top.
                readonly property real pedestalReliefRise: root.standDecorationShown
                    ? standDecoration.rise * size / Math.max(1, root.iconCellSize) : 0
                readonly property real standFootLift: root.pedestalDrawn
                    ? Math.max(pedestalTop + pedestalReliefRise, pedestalTop + pedestalReliefRise + pedestalGap - size * 0.07)
                    : 0
                // A hologram's light leaves a lens in the middle of the stand's
                // top, or on the platform where there is none; where it is in
                // the icon's frame (x right, y up, z toward the viewer), how
                // wide, and the icon floating its Light height over it.
                readonly property var openingSpot: root.pedestalDrawn ? PlatformGeometry.pedestalOpening(root.pedestalKind)
                    : ({ radius: 0, height: 0, hole: false })
                // On an edge panel the light leaves the lens as it is drawn on
                // the slanted stand: up the stand's axis from its foot (on the
                // plate under a stand lying on it), slanted as the stand is;
                // `edgeLensSeen` is where that lens is seen in the icon's plane,
                // which the icon floats from (the lens itself without a stand).
                readonly property real edgeLensHeight: (openingSpot.height + 0.004) * pedestalDepth + pedestalReliefRise
                readonly property vector3d edgeLensDrawn: {
                    if (!edgeSlant) return Qt.vector3d(0, 0, 0)
                    const lens = root.pedestalAxis.times(pedestalBob + edgeLensHeight
                        - (root.pedestalOnPanel ? baseLift + tileLift : 0))
                    const row = root.edgeStanding ? Qt.vector3d(0, 1, 0) : Qt.vector3d(1, 0, 0)
                    return lens.minus(row.times(edgeSlope * lens.z))
                }
                readonly property vector3d openingInIcon: root.pedestalDrawn
                    ? (edgeSlant ? edgeLensDrawn
                       : root.pedestalAxis.times(openingSpot.height * pedestalDepth + pedestalReliefRise + pedestalBob))
                    : facing.inverted().times(Qt.vector3d(0, 0, -(baseLift + tileLift)))
                readonly property vector2d edgeLensSeen: {
                    if (!edgeSlant) return Qt.vector2d(openingInIcon.x, openingInIcon.y)
                    const seen = edgeOnSight(edgeLensDrawn, 0)
                    return Qt.vector2d(seen.x, seen.y)
                }
                readonly property real openingRadius: root.pedestalDrawn ? openingSpot.radius * pedestalScale : size * 0.4
                readonly property bool hologramLightShown: root.iconHologram.beam && visual !== null
                // On an edge panel an icon without a stand is centred on its
                // place, as on the flat panel, rather than standing on it, and
                // grows about its middle.
                readonly property bool edgeCentred: root.edgePanel && !root.pedestalDrawn && !hologramLightShown
                // On an edge panel the icon's near side floats as far past the
                // opening, the way the light leaves it: its middle half an
                // icon further on.
                readonly property bool edgeHologram: hologramLightShown && root.edgeHologramWay !== null
                // On an edge panel an icon on a stand floats past it away from
                // the screen's edge, as a flat edge panel's does: its near side
                // the Float height past the stand's outline that way
                // (pedestalTop is measured along it there), centred across the
                // stand's top, and it grows about that side.
                readonly property bool edgeOnStand: root.edgeHologramWay !== null && root.pedestalDrawn && !hologramLightShown
                // The outline as the edge panel's near camera sees it: a stand
                // reaching toward the viewer (a tall Auto column, a thick
                // column lying on the plate) is seen larger and further out
                // than pedestalTop, and would cover its icon. Its foot is
                // where the hologram's lens is measured from (edgeLensDrawn),
                // the stand at the top of its bob or float and the height of
                // its pulse, so that the icon stays still while it moves. One
                // reaching almost to the camera cannot be told (NaN): its icon
                // keeps the outline's place.
                readonly property real edgeStandReach: edgeOnStand ? PlatformGeometry.pedestalReachSeen(
                    root.pedestalKind, [root.pedestalAxis.x, root.pedestalAxis.y, root.pedestalAxis.z],
                    pedestalScale * (root.pedestalAnimation === "pulse" ? 1.06 : 1), pedestalDepth,
                    [root.pedestalAxis.x * edgeFootRise, root.pedestalAxis.y * edgeFootRise,
                     root.pedestalAxis.z * edgeFootRise],
                    root.edgeStanding ? [0, 1] : [1, 0], edgeSlope, [edgeCamera.x, edgeCamera.y, edgeCamera.z],
                    [root.edgeHologramWay.x, root.edgeHologramWay.y]) : 0
                readonly property real edgeFootRise: size * (root.pedestalAnimation === "bob" ? 0.06
                    : root.pedestalAnimation === "float" ? 0.04 : 0)
                    - (root.pedestalOnPanel ? baseLift + tileLift : 0)
                readonly property real edgeStandLift: edgeOnStand && isFinite(edgeStandReach)
                    ? Math.max(standFootLift, edgeStandReach + Math.max(0, pedestalGap - size * 0.07)) : standFootLift
                readonly property vector2d edgeStandMiddle: edgeOnStand ? Qt.vector2d(
                    root.edgeHologramWay.x * (edgeStandLift + size / 2) + root.edgeHologramWay.y * pedestalTopX,
                    root.edgeHologramWay.y * (edgeStandLift + size / 2) - root.edgeHologramWay.x * pedestalTopX)
                    : Qt.vector2d(0, 0)
                readonly property bool edgeAway: edgeHologram || edgeOnStand
                readonly property vector2d edgeHologramMiddle: edgeHologram ? Qt.vector2d(
                    edgeLensSeen.x + root.edgeHologramWay.x * (root.hologramLift + 0.5) * size,
                    edgeLensSeen.y + root.edgeHologramWay.y * (root.hologramLift + 0.5) * size)
                    : Qt.vector2d(0, 0)
                readonly property real footLift: edgeHologram ? edgeHologramMiddle.y - size / 2
                    : hologramLightShown ? openingInIcon.y + root.hologramLift * size
                    : edgeCentred ? -size / 2 : edgeOnStand ? edgeStandMiddle.y - size / 2 : standFootLift
                readonly property real iconX: edgeHologram ? edgeHologramMiddle.x
                    : hologramLightShown ? openingInIcon.x : edgeOnStand ? edgeStandMiddle.x : pedestalTopX
                // There it grows about its side nearest its light or stand, from
                // its foot's middle, so it stays hanging from it or beside it.
                readonly property vector2d edgeHologramHold: edgeAway
                    ? Qt.vector2d(-root.edgeHologramWay.x * size / 2, (1 - root.edgeHologramWay.y) * size / 2)
                    : Qt.vector2d(0, 0)
                // The lens the hologram's light leaves, in its colour or its
                // icon's main colour, its square with room for the soft light
                // round it: more as Light glow reach carries it further.
                readonly property real openingSpread: 1.6 * (1 + Math.max(0, root.iconHologram.beamGlowReach))
                property Material openingMaterial: HologramOpening {
                    picture.texture: glyphTexture
                    tint: root.hologramColour(root.iconHologramColours.opening)
                    own: root.iconHologramColours.opening && root.iconHologramColours.opening.own ? 1 : 0
                    time: root.iconHologramTime
                    lens: 1 / entryNode.openingSpread
                    strength: Math.min(1.2, root.iconHologram.beamStrength)
                    glow: root.iconHologram.beamGlow
                    reach: root.iconHologram.beamGlowReach
                }
                // The panel's decoration on this stand: the one piece for them
                // all, or on a panel of plasma a disc of its own, so that no two
                // show the same threads.
                readonly property Material standDecorationMaterial: !root.standDecorationShown ? null
                    : standDecoration.plasma ? standPlasma : standDecoration.material
                readonly property Material standPlasma: PlasmaStand {
                    objectName: "mesh-stand-plasma-" + entryNode.index
                    light: standDecoration.light
                    plasmaColour: standDecoration.disc.plasmaColour
                    plasmaCore: standDecoration.disc.plasmaCore
                    rainbow: standDecoration.disc.rainbow
                    time: standDecoration.disc.time
                    threadSeed: entryNode.index * 7.3
                    halo: standDecoration.disc.halo
                    level: standDecoration.disc.level
                    emissionScale: standDecoration.disc.emissionScale
                    standReach: standDecoration.disc.standReach
                    standTurn: standDecoration.disc.standTurn
                    reflections: standDecoration.disc.reflections
                }
                // A hologram's gentle float, each icon a little after the one
                // before it.
                readonly property real hologramFloat: root.iconHologram.on && root.iconHologram.float
                    ? Math.sin(root.iconHologramTime * 1.3 + index * 0.7) * size * 0.025 : 0
                // This entry's motion: its own phase along the scene's.
                readonly property real pedestalBeat: root.pedestalMotionActive
                    ? Math.sin((root.pedestalPhase + index * 0.17) * 2 * Math.PI) : 0
                readonly property real pedestalBob: root.pedestalAnimation === "bob" ? pedestalBeat * size * 0.06
                    : root.pedestalAnimation === "float" ? pedestalBeat * size * 0.04 : 0
                readonly property real pedestalPulse: root.pedestalAnimation === "pulse" ? 1 + pedestalBeat * 0.06 : 1
                readonly property real pedestalSpin: root.pedestalTurn
                readonly property real pedestalSway: root.pedestalAnimation === "sway" ? pedestalBeat * 8 : 0
                readonly property real pedestalWobble: root.pedestalAnimation === "wobble" ? pedestalBeat * 10 : 0
                readonly property real pedestalShine: root.pedestalAnimation === "glow" ? 0.6 + 0.4 * pedestalBeat : 1
                readonly property real baseLift: size * 0.02
                // On a Möbius strip each entry rides the band's one face: its
                // stand and icon stay as on any panel - the stand on the face,
                // turned with the band there, the icon standing up from it
                // facing the viewer - and the band only decides whether the
                // two are in front of it or behind it (`depthPush` below).
                // Going round they pass through the twist to what looks like
                // the band's other side, behind it, and two laps on are back
                // in front. `surfaceTurn` turns the entry with the band; what
                // faces the viewer is turned back.
                readonly property bool riding: root.generatedPlatform !== null
                    && root.generatedPlatform.shape === "mobius"
                readonly property real surfaceTwist: Math.PI * (Number(rect.surface) || 0) - Math.PI / 2
                readonly property vector3d surfaceWay: {
                    if (!riding) return Qt.vector3d(1, 0, 0)
                    const turn = LayoutEngine.mobiusPoint((Number(rect.surface) || 0) % 1, 1).tangent * Math.PI / 180
                    return Qt.vector3d(Math.cos(turn), -Math.sin(turn), 0)
                }
                readonly property quaternion surfaceTurn: riding
                    ? Qt.quaternion(Math.cos(surfaceTwist / 2), surfaceWay.x * Math.sin(surfaceTwist / 2),
                                    surfaceWay.y * Math.sin(surfaceTwist / 2), 0)
                    : Qt.quaternion(1, 0, 0, 0)
                readonly property vector3d surfaceUp: surfaceTurn.times(Qt.vector3d(0, 0, 1))
                readonly property quaternion facing: riding ? surfaceTurn.inverted().times(root.iconFacing) : root.iconFacing
                readonly property vector3d facingRight: riding ? surfaceTurn.inverted().times(root.iconRight) : root.iconRight
                readonly property vector3d facingUp: riding ? surfaceTurn.inverted().times(root.iconUp) : root.iconUp
                readonly property vector3d facingForward: riding ? surfaceTurn.inverted().times(root.iconForward) : root.iconForward
                // On an edge panel with stands: how far aside this entry is seen
                // along the row, as a slope (root.edgeRowSlant), and its stand's
                // slant about the entry's place, so the stand and its icon stay
                // together as the middle ones do; and the camera in the icon's
                // frame (x right, y up, z toward the viewer, the entry's place
                // at 0), with a point at a given depth on its line of sight
                // through another. None elsewhere.
                readonly property real edgeSlope: {
                    if (!root.edgePanel || !root.pedestalDrawn) return 0
                    const away = position.minus(root.cameraInEntries)
                    const ahead = -away.dotProduct(root.iconForward)
                    return ahead > 1e-6 ? away.dotProduct(root.edgeStanding ? root.iconUp : root.iconRight) / ahead : 0
                }
                readonly property var edgeSlant: root.edgePanel && root.pedestalDrawn ? root.edgeRowSlant(edgeSlope) : null
                readonly property vector3d edgeCamera: edgeSlant
                    ? facing.inverted().times(root.cameraInEntries.minus(position)) : Qt.vector3d(0, 0, 1)
                // A point no nearer than a tenth of the camera's distance is
                // taken as there: a stand tall enough to reach the near camera
                // would otherwise throw its lens's sight line far off.
                function edgeAhead(depth) {
                    return Math.max(0.1 * edgeCamera.z, edgeCamera.z - depth)
                }
                function edgeOnSight(point, depth) {
                    return edgeCamera.plus(point.minus(edgeCamera)
                        .times((edgeCamera.z - depth) / edgeAhead(point.z)))
                }
                // How far the stand and its icon move along the line of sight,
                // as a share of their distance from the camera: moved so, each
                // of their points stays exactly where it is seen and as large,
                // and only what covers what changes. Riding the face turned
                // toward the viewer they come just in front of the band where
                // it is seen across the icon; riding the face turned away they
                // go just behind it, so the band hides what of them it covers
                // and nothing of the band cuts through them. The stand lies on
                // the face, on the right side of the band already.
                readonly property real depthPush: {
                    // While the panel changes to another shape the band can be
                    // gone a moment before `riding` says so.
                    const platform = root.generatedPlatform
                    if (!riding || !platform) return root.edgePanel ? edgePush : clearPush
                    const camera = root.cameraInEntries, ahead = root.iconForward
                    const right = root.iconRight, upward = root.iconUp
                    const rest = position
                    const view = function(point) {
                        const away = point.minus(camera)
                        return { x: away.dotProduct(right), y: away.dotProduct(upward), depth: -away.dotProduct(ahead) }
                    }
                    // The icon's square on its stand, as seen: it faces the
                    // viewer, so all of it is as far away as its middle. A
                    // level stand lies below it and reaches out of that
                    // distance, before it and behind it (standReach).
                    const shown = size * hoverScale
                    const middle = view(rest.plus(root.iconFacing.times(Qt.vector3d(pedestalTopX, footLift + shown / 2, 0))))
                    const foot = view(rest)
                    if (!(middle.depth > 0) || !(foot.depth > 0)) return 1
                    const box = { left: (middle.x - shown / 2) / middle.depth, right: (middle.x + shown / 2) / middle.depth,
                                  low: (middle.y - shown / 2) / middle.depth, high: (middle.y + shown / 2) / middle.depth }
                    if (!root.pedestalOnPanel) {
                        const wide = root.pedestalDrawn ? pedestalScale * root.pedestalShapeReach : 0
                        const under = root.pedestalDrawn ? pedestalScale * root.pedestalExtentsUnit.bottom : 0
                        box.left = Math.min(box.left, (foot.x - wide) / foot.depth)
                        box.right = Math.max(box.right, (foot.x + wide) / foot.depth)
                        box.low = Math.min(box.low, (foot.y + under) / foot.depth)
                    }
                    // The part of a straight piece of the band, p to q, seen
                    // inside the square: how far away its two ends are.
                    const inside = function(p, q) {
                        let from = 0, to = 1
                        const dx = q.x - p.x, dy = q.y - p.y, dd = q.depth - p.depth
                        const sides = [[p.x - box.left * p.depth, dx - box.left * dd],
                                       [box.right * p.depth - p.x, box.right * dd - dx],
                                       [p.y - box.low * p.depth, dy - box.low * dd],
                                       [box.high * p.depth - p.y, box.high * dd - dy]]
                        for (const side of sides) {
                            if (Math.abs(side[1]) < 1e-12) {
                                if (side[0] < 0) return null
                                continue
                            }
                            const t = -side[0] / side[1]
                            if (side[1] > 0) from = Math.max(from, t)
                            else to = Math.min(to, t)
                            if (from > to) return null
                        }
                        return [p.depth + dd * from, p.depth + dd * to]
                    }
                    // The band an icon and a half along it either way, as the
                    // platform builds it, a cross-section every sixth of an
                    // icon: its two faces and its two edges, with the shell of
                    // its glow round it, which is drawn as part of it.
                    const trackReach = platform.track * LayoutEngine.mobiusReach
                    const glowShell = root.panelGlowAmount > 0 ? 0.02 + 0.04 * root.panelGlowReach : 0
                    const half = Math.min(PlatformGeometry.maximumBand, Math.max(PlatformGeometry.minimumBand,
                        Number(root.resolvedBand) || 0.11)) + (PlatformGeometry.innerBevel + PlatformGeometry.outerBevel) / 2
                        + glowShell
                    const thick = (PlatformGeometry.topHeight - PlatformGeometry.bottomHeight) / 2 + glowShell
                    const sx = root.platformScale * root.shownScaleX, sy = root.platformScale * root.shownScaleY
                    const sz = root.platformScale * root.platformThickness
                    const step = size / 6 / Math.max(1e-6, LayoutEngine.mobiusLength() * trackReach * root.platformScale)
                    let near = Infinity, far = -Infinity
                    for (let index = -9; index <= 9; ++index) {
                        const share = (Number(rect.progress) || 0) + index * step
                        const at = LayoutEngine.mobiusPoint(share, trackReach)
                        const turn = at.tangent * Math.PI / 180
                        const nx = Math.sin(turn), ny = Math.cos(turn)
                        const twist = Math.PI * share - Math.PI / 2
                        const cosine = Math.cos(twist), sine = Math.sin(twist)
                        const lift = PlatformGeometry.standLift("mobius", share)
                        const point = function(a, h) {
                            return view(Qt.vector3d((at.x + nx * cosine * a - nx * sine * h) * sx,
                                                    (-at.y + ny * cosine * a - ny * sine * h) * sy,
                                                    (lift + sine * a + cosine * h) * sz))
                        }
                        const pieces = [[point(-half, -thick), point(half, -thick)], [point(-half, thick), point(half, thick)],
                                        [point(-half, -thick), point(-half, thick)], [point(half, -thick), point(half, thick)]]
                        for (const piece of pieces) {
                            if (!(piece[0].depth > 0) || !(piece[1].depth > 0)) continue
                            const seen = inside(piece[0], piece[1])
                            if (!seen) continue
                            near = Math.min(near, seen[0], seen[1])
                            far = Math.max(far, seen[0], seen[1])
                        }
                    }
                    if (!Number.isFinite(near)) return 1
                    const margin = size * 0.02
                    const before = Math.min(1, (near - margin) / (middle.depth + standReach))
                    const behind = Math.max(1, (far + margin) / Math.max(1, middle.depth - standReach))
                    // While the face turns across the line of sight the two
                    // move from one side of the band to the other gradually,
                    // so the band, which is thick even seen edge on, uncovers
                    // the icon as it comes out from behind its edge instead of
                    // letting it jump out at once.
                    const turned = surfaceUp.dotProduct(camera.minus(rest).normalized())
                    const share = Math.max(0, Math.min(1, (turned + 0.2) / 0.4))
                    const smooth = share * share * (3 - 2 * share)
                    return behind + (before - behind) * smooth
                }
                // That move, in the entry's own turned frame.
                readonly property vector3d depthShift: surfaceTurn.inverted()
                    .times(root.cameraInEntries.minus(position).times(1 - depthPush))
                // On an edge panel the same move brings the stand and the icon
                // in front of the tilted platform: the platform lies behind
                // the panel's own plane (its near edge in it), so they come
                // forward of that plane by an icon's size, which their own
                // depth does not reach back through. Moving the way they are
                // seen and shrinking in step, they stay where they are on the
                // screen and as large; a free panel's clearance move, along
                // the camera's axis, would enlarge them under an edge panel's
                // near camera.
                readonly property real edgePush: {
                    if (!root.edgePanel) return 1
                    const camera = root.cameraDistance
                    const front = Math.min(size, camera / 2)
                    const depth = scenePosition.z
                    return depth < front ? (camera - front) / Math.max(1e-6, camera - depth) : 1
                }
                // On a bent band the stand and its icon rise to the band's
                // highest point beneath the stand.
                readonly property real bendRise: root.platformBendSlope > 0 && root.pedestalDrawn
                    ? root.platformBendSlope * Math.min(pedestalScale * root.pedestalShapeReach / Math.max(1e-6, root.platformScale),
                        root.resolvedBand + PlatformGeometry.outerBevel) * root.platformScale * root.platformThickness
                    : 0
                // The stand and the icon face the viewer. Where the camera
                // looks across the platform a part of them would reach into it:
                // how far below the entry's place their lowest point lies, the
                // icon magnified and a level stand's turn to its line of sight
                // included.
                readonly property real facingClearance: {
                    const rz = facingRight.z, uz = facingUp.z
                    let lowest = root.pedestalDrawn ? root.pedestalExtentsUnit.lowest * pedestalScale : 0
                    if (!root.pedestalOnPanel)
                        lowest -= pedestalScale * root.pedestalShapeReach * Math.sin(sightTurn.angle)
                    const half = size * 0.85
                    for (const x of [pedestalTopX - half, pedestalTopX + half])
                        for (const y of [footLift, footLift + size * 1.7])
                            lowest = Math.min(lowest, x * rz + y * uz)
                    return Math.max(0, -lowest)
                }
                // On a free panel seen from above, the move along the line of
                // sight lifts them until that point is as high as the entry's
                // place, or as the top of the decoration the panel wears, whose
                // tall parts beside the icon would hide it. They stay where they
                // are on the screen and as large.
                readonly property real clearTop: root.decorationShown && platformDecoration.box
                    ? Math.max(position.z, standPoint[2] * root.platformThickness + baseLift
                               + platformDecoration.box[5] * root.platformThickness)
                    : position.z
                readonly property bool seenFromAbove: !riding && !root.edgePanel && root.cameraInEntries.z > clearTop
                readonly property real clearPush: {
                    const lowest = position.z - facingClearance
                    return seenFromAbove && lowest < clearTop
                        ? Math.max(0.5, (root.cameraInEntries.z - clearTop) / (root.cameraInEntries.z - lowest)) : 1
                }
                // A level stand's near side comes toward the viewer past the
                // icons beside it, whose places lie as far away as its own, and
                // would hide a part of them. So the icon stands as far before its
                // place as its own stand reaches, moved along its line of sight
                // too, a share of its distance.
                readonly property real standReach: root.edgePanel || !root.pedestalDrawn || root.pedestalOnPanel ? 0
                    : Math.max(0, pedestalScale * (root.pedestalExtentsUnit.nearest
                                                   + root.pedestalShapeReach * Math.sin(sightTurn.angle)))
                readonly property real iconPush: {
                    const ahead = root.cameraInEntries.minus(position).dotProduct(root.iconForward)
                    return standReach > 0 && ahead > 0 ? Math.max(0.5, 1 - standReach / ahead) : 1
                }
                // Seen from the platform's other side they move straight toward
                // the viewer as far as they would reach into it. (Riding a
                // Möbius strip, `depthPush` keeps them clear.)
                readonly property real clearanceTravel: riding || root.edgePanel || seenFromAbove ? 0
                    : facingClearance / Math.max(0.3, Math.abs(facingForward.z))
                readonly property real tileLift: visual ? Math.max(-24, Math.min(96,
                    root.number(visual.tileSettings, "iconTileElevation", 0)))
                    * size / Math.max(1, Number(visual.logicalSize || 52)) : 0
                readonly property var tileMesh: root.tileMeshFor(visual)
                readonly property var tileMaterial: root.tileMaterial(visual)
                readonly property var bubbleMesh: root.bubbleMeshFor(visual)
                // The bubble's box with its outline, in its own units.
                readonly property var bubbleBox: bubbleMesh ? bubbleMesh.box.map(v => v
                    * (1 + 2 * bubbleOutlineWidth / Math.max(1, size))) : null
                onBubbleBoxChanged: root.hitTestsChanged()
                readonly property var bubbleMaterial: root.bubbleMaterial(visual)
                // Where the bubble's middle lies: the icon's own middle, in
                // the tile's frame.
                readonly property real bubbleMiddle: bubbleMesh !== null ? root.bubbleFit(visual).middle : 0
                readonly property color bubbleOutlineColour: String((visual && visual.tileSettings || ({})).iconTileBorderColor || "#94a3b8")
                readonly property real bubbleOutlineWidth: Math.max(0.5, Math.min(12,
                    root.number(visual ? visual.tileSettings : null, "iconTileBorderWidth", 1)))
                readonly property bool tileShown: visual !== null && visual.tileRenderingEnabled
                // An icon in a bubble faces the viewer: neither it nor its
                // bubble turns about the upright axis (no Spin, Wobble or
                // Swing turn, no hologram turning), so neither shows its thin
                // side; Icon turn still shows a 3D icon's depth.
                readonly property bool facesViewer: tileShown && bubbleMesh !== null
                readonly property real iconShare: facesViewer && visual
                    ? root.bubbleIconShare(visual.resolvedIconStyle.iconShape) : 1
                // The square its picture is drawn on, as a share of its place:
                // larger where the picture reaches out of it.
                readonly property real pictureShare: iconShare * (visual ? visual.glyphRoom : 1)
                // The camera stands close to a panel, a long edge panel most of
                // all, so an icon away from the view's middle would show its side
                // - its glass bubble's, a 3D icon's, a 3D hologram's - and look as
                // if it leaned away from the panel's middle. Every icon is drawn
                // upright, as it is seen straight on, instead:
                // slid across its line of sight, each point keeping its depth,
                // as far as it lies before or behind the plane its picture
                // rests in (PlatformGeometry.straightOnTurns) - what a shift
                // lens does for something off the middle of a picture. The
                // picture, in that plane, stays where it is. (An edge panel's
                // stand is slanted the same way along the row, edgeSlant; a free
                // panel's is turned to its line of sight, sightTurn.)
                // Where the picture rests, in the icon's frame (x right, y up
                // the screen, z toward the viewer): the pointer's square
                // (restPicture) and the slide go by it.
                readonly property vector3d restSpot: Qt.vector3d(iconX, footLift + size / 2, size * 0.01)
                // The slope of the line of sight to it, per unit of depth.
                readonly property vector2d sightSlope: {
                    const seen = root.iconFacing.inverted().times(position.minus(root.cameraInEntries)).plus(restSpot)
                        .plus(Qt.vector3d(0, 0, clearanceTravel))
                    return seen.z < -1e-6 ? Qt.vector2d(seen.x / -seen.z, seen.y / -seen.z) : Qt.vector2d(0, 0)
                }
                readonly property real straightOnPlane: restSpot.z
                readonly property var straightOn: PlatformGeometry.straightOnTurns(sightSlope.x, sightSlope.y)
                // The same slide in the scene's own frame, for the materials
                // that light the icon as it is seen straight on.
                readonly property vector3d straightOnSlide:
                    camera.sceneRotation.times(Qt.vector3d(sightSlope.x, sightSlope.y, 0))
                // A turn [w, x, y, z] as a quaternion.
                function turnOf(parts) { return Qt.quaternion(parts[0], parts[1], parts[2], parts[3]) }
                // Where the entry stands. On a generated platform the layout's
                // own position, carried onto the platform's centre line: the
                // platform is that layout's path. On a theme's mesh, its
                // direction from the scene centre on the theme's own track;
                // scaling a layout that is not the mesh's shape could put an
                // icon in the hole.
                readonly property real reachX: Number(rect.centerX) - root.width / 2
                readonly property real reachY: root.height / 2 - Number(rect.centerY)
                readonly property real reach: Math.hypot(reachX, reachY)
                onIconMotionChanged: root.hitTestsChanged()
                onGlyphMotionChanged: root.hitTestsChanged()
                onHoverScaleChanged: root.hitTestsChanged()
                onVisibleChanged: root.hitTestsChanged()
                readonly property var baseStandPoint: root.generatedPlatform
                    ? root.platformPlace(reachX, reachY)
                    : [(reach > 0.001 ? reachX / reach : 0) * root.entryTrackRadius / root.platformScale,
                       (reach > 0.001 ? reachY / reach : 1) * root.entryTrackRadius / root.platformScale]
                // The path's direction at the icon's place, degrees from x.
                readonly property real pathAngle: Math.atan2(baseStandPoint[1], baseStandPoint[0]) * 180 / Math.PI
                // A free panel's stand's turn to its own line of sight, in the
                // entry's frame, and its angle (radians): turned so, it is seen as
                // it would be in the panel's middle. On an edge panel the stand is
                // slanted along the row instead (edgeSlant).
                readonly property var sightTurn: {
                    const still = { angle: 0, turn: Qt.quaternion(1, 0, 0, 0) }
                    if (!root.pedestalDrawn || root.edgePanel) return still
                    const centre = root.cameraInEntries.minus(root.sightCentreInEntries).normalized()
                    const own = root.cameraInEntries.minus(position).normalized()
                    const axis = centre.crossProduct(own)
                    const length = axis.length()
                    if (!(length > 1e-9)) return still
                    const angle = Math.atan2(length, centre.dotProduct(own))
                    const unit = axis.times(Math.sin(angle / 2) / length)
                    const turn = Qt.quaternion(Math.cos(angle / 2), unit.x, unit.y, unit.z)
                    // Riding a Möbius strip the stand is turned with the
                    // band first; that turn is undone here, so the view's
                    // turn acts as on the panel and the band's after it.
                    return { angle: angle, turn: riding ? surfaceTurn.inverted().times(turn).times(surfaceTurn) : turn }
                }
                // A stand fixed to the panel: its turn so that it shows the
                // panel's orientation as seen at the panel's centre, and the
                // lift that keeps its tilted foot on the platform.
                readonly property real panelStandTilt: root.pedestalOnPanel ? sightTurn.angle : 0
                readonly property quaternion panelStandRotation: {
                    const view = root.pedestalOnPanel ? sightTurn.turn : Qt.quaternion(1, 0, 0, 0)
                    const along = (pathAngle + 90 + pedestalSpin) * Math.PI / 180
                    const sway = pedestalSway * Math.PI / 180, wobble = pedestalWobble * Math.PI / 180
                    return view.times(Qt.quaternion(Math.cos(along / 2), 0, 0, Math.sin(along / 2)))
                        .times(Qt.quaternion(Math.cos(sway / 2), Math.sin(sway / 2), 0, 0))
                        .times(Qt.quaternion(Math.cos(wobble / 2), 0, Math.sin(wobble / 2), 0))
                }
                // A stand lying on an edge panel's plate, slanted about the
                // entry's place (edgeSlant): where its foot comes to lie, slid
                // along the row on the plate, and its own turn (its path, Spin,
                // Sway, Wobble) after the slant's turn before, as the Euler
                // angles its node takes.
                readonly property vector3d edgeFootSlide: edgeSlant
                    ? (root.edgeStanding ? root.iconUp : root.iconRight)
                        .times(-edgeSlope * (pedestalBob - baseLift - tileLift) * root.iconForward.z)
                    : Qt.vector3d(0, 0, 0)
                readonly property vector3d edgeStandAngles: {
                    if (!edgeSlant) return Qt.vector3d(0, 0, 0)
                    const turn = edgeSlant.before.times(facing.inverted()).times(panelStandRotation)
                    const angles = PlatformGeometry.eulerDegrees(turn.scalar, turn.x, turn.y, turn.z)
                    return Qt.vector3d(angles[0], angles[1], angles[2])
                }
                readonly property var standPoint: {
                    // On a Möbius strip, as high as its strand is there.
                    const lift = root.generatedPlatform
                        ? PlatformGeometry.standLift(root.generatedPlatform.shape, rect.progress) : 0
                    const point = PlatformGeometry.foldPoint(
                        [baseStandPoint[0], baseStandPoint[1], root.baseTopHeight + lift],
                        root.platformFold, root.baseTopHeight).map(v => v * root.platformScale)
                    return [point[0] * root.shownScaleX, point[1] * root.shownScaleY, point[2]]
                }
                property alias glyphModel: glyphModel
                property alias bubbleShell: bubbleShell
                property alias glyphTexture: glyphTexture
                property alias restPicture: restPicture
                property alias inputAnchor: inputAnchor
                property alias standOnPanel: standOnPanel
                property alias standFacing: standFacing
                readonly property real glow: Math.max(root.number(iconMotion, "glow", 0),
                    root.number(glyphMotion, "glow", 0), root.number(tileMotion, "glow", 0))
                // An animation's glow lights the icon's own glow (Icons >
                // Glow) too, as on a flat panel, and the view keeps its glow
                // pass while any icon is lit by one.
                readonly property real iconGlowShown: Math.max(root.iconGlowAmount, Math.min(1, glow))
                readonly property bool motionGlowing: glow > 0
                // Whether this entry is in root.motionGlowCount: kept beside
                // the count so an entry is counted once, whenever it starts
                // glowing, and let go of once.
                property bool glowCounted: false
                function countGlow(glowing) {
                    if (glowing === glowCounted) return
                    glowCounted = glowing
                    root.motionGlowCount += glowing ? 1 : -1
                }
                onMotionGlowingChanged: countGlow(motionGlowing)
                Component.onCompleted: countGlow(motionGlowing)
                // An entry off its path is not drawn, and one leaving or coming
                // back onto an open path fades, exactly as its 2D delegate does.
                readonly property real trackVisibility: rect.visibility === undefined
                    ? (rect.onTrack === false ? 0 : 1) : Math.max(0, Math.min(1, Number(rect.visibility)))
                visible: trackVisibility > 0 && bladeRide.share > 0
                // Riding on a blade of light out of its hilt (PanelScene): moved
                // through the pivot, so that where it stands stays as it is.
                readonly property var bladeRide: entry && entry.bladeRide || ({ x: 0, y: 0, share: 1 })
                readonly property real bladeGrowth: Math.max(0.01, bladeRide.share)
                scale: Qt.vector3d(bladeGrowth, bladeGrowth, bladeGrowth)
                pivot: Qt.vector3d(-bladeRide.x / bladeGrowth, bladeRide.y / bladeGrowth, 0)
                // Where a point of the icon's resting square (inputAnchor) is in
                // the scene once the light is out. The ride is worked out from
                // it, so it must not move with the ride: that would never settle.
                function restsAt(x, y) {
                    const own = facing.times(Qt.vector3d(iconX + x, footLift + size / 2 + y, 0))
                        .plus(facingForward.times(clearanceTravel))
                    return parent.mapPositionToScene(position.plus(rotation.times(own)))
                }
                // The entry's origin is where its icon stands: on the platform's
                // track, on top of its pedestal. Motion offsets move it along.
                // The entry's origin travels with the layout; the icon's own
                // motion moves the icon alone (below) and the pedestal's
                // motion moves the pedestal alone, so neither drags the other.
                position: {
                    const rise = bendRise + baseLift + tileLift
                    if (!riding)
                        return Qt.vector3d(standPoint[0], standPoint[1], standPoint[2] * root.platformThickness + rise
                                       + root.decorationLift(index))
                    // On the band's face: its middle line at its strand's
                    // height, then out of the face as far as its top is.
                    const middle = PlatformGeometry.standLift("mobius", rect.progress) * root.platformScale
                    const out = root.baseTopHeight * root.platformScale * root.platformThickness + rise
                    return Qt.vector3d(standPoint[0] + surfaceUp.x * out, standPoint[1] + surfaceUp.y * out,
                                       middle + surfaceUp.z * out)
                }
                rotation: surfaceTurn
                opacity: root.number(iconMotion, "opacity", 1) * trackVisibility

                Texture {
                    id: glyphTexture
                    // Drawn small from its smaller versions (IconScene's
                    // mipmap) in the scene's own materials too, which take
                    // them only when this says so.
                    generateMipmaps: true
                    mipFilter: Texture.Linear
                    readonly property Item candidateSource:
                        entryNode.visual ? entryNode.visual.glyphTextureItem : null
                    // A detached source releases its layer before QObject
                    // destruction, and an icon going away releases it first.
                    sourceItem: !root.releasing && candidateSource && root.Window.window
                        && candidateSource.Window.window === root.Window.window
                        && entryNode.visual.meshVisualActive && !entryNode.visual.goingAway
                        ? candidateSource : null
                }
                Texture {
                    id: tileTexture
                    readonly property Item candidateSource:
                        entryNode.visual ? entryNode.visual.tileTextureItem : null
                    sourceItem: !root.releasing && candidateSource && root.Window.window
                        && candidateSource.Window.window === root.Window.window
                        && entryNode.visual.meshVisualActive && !entryNode.visual.goingAway
                        ? candidateSource : null
                }
                // Qt Quick 3D refreshes a texture taken from an icon's layer
                // after every frame until the texture is deleted. The Loader
                // that drops this scene, or the repeater that drops this
                // entry, first turns the bindings above off and deletes the
                // node a moment later; an icon leaving the window in that
                // moment left a texture refreshing a freed layer, and Arch
                // Dock crashed when Panel Studio went from a 3D free panel to
                // the Top or Side panel. Destruction is
                // announced while the bindings still run: let go here.
                Component.onDestruction: {
                    glyphTexture.sourceItem = null
                    tileTexture.sourceItem = null
                    countGlow(false)
                }
                // What `depthPush` moves along the line of sight: the stand,
                // the theme's own parts for the entry and the icon.
                Node {
                    objectName: "mesh-stand-and-icon-" + entryNode.index
                    position: entryNode.depthShift
                    scale: Qt.vector3d(entryNode.depthPush, entryNode.depthPush, entryNode.depthPush)
                // With no stand, the hologram's lens lies on the platform under
                // its icon.
                Model {
                    objectName: "mesh-hologram-opening-on-panel-" + entryNode.index
                    source: "#Rectangle"
                    pickable: false
                    visible: entryNode.hologramLightShown && !root.pedestalDrawn
                    z: -(entryNode.baseLift + entryNode.tileLift) + entryNode.size * 0.005
                    scale: Qt.vector3d(entryNode.openingRadius * 2 * entryNode.openingSpread / 100,
                                       entryNode.openingRadius * 2 * entryNode.openingSpread / 100, 1)
                    materials: entryNode.openingMaterial
                }
                // The stand: its foot's middle on the platform at the icon's
                // place, turned by Stand facing, in the platform's material or
                // its own. Its own motion moves it, not the icon. It and the
                // icon share the move toward the viewer.
                // Lying on the panel, it stands on the platform at the icon's place,
                // part of the panel, turned with its path there, its foot on
                // the platform's top whatever moves the icon. On an edge panel
                // it is slanted along the row about the entry's place instead
                // of turned to its line of sight (edgeSlant).
                Node {
                    objectName: "mesh-stand-panel-" + entryNode.index
                    visible: root.pedestalOnPanel
                    // On an edge panel slanted about the entry's place: its
                    // foot slid along the row, this node's turn and stretch the
                    // slant's, the stand's own turn after the slant's other one
                    // (edgeStandAngles).
                    x: entryNode.edgeFootSlide.x
                    y: entryNode.edgeFootSlide.y
                    z: -(entryNode.baseLift + entryNode.tileLift) + entryNode.pedestalBob
                        + entryNode.pedestalScale * root.pedestalShapeReach * Math.sin(entryNode.panelStandTilt)
                    rotation: entryNode.edgeSlant ? entryNode.facing.times(entryNode.edgeSlant.after)
                        : entryNode.panelStandRotation
                    scale: entryNode.edgeSlant ? entryNode.edgeSlant.scale : Qt.vector3d(1, 1, 1)
                    IconStyle3D {
                        id: standOnPanel
                        objectName: "mesh-pedestal-" + entryNode.index
                        // A stand has no theme part's turn of its own
                        // (IconStyle3D's eulerRotation is a part's); on an edge
                        // panel it takes the slant's.
                        eulerRotation: entryNode.edgeSlant ? entryNode.edgeStandAngles : Qt.vector3d(0, 0, 0)
                        underGlow: root.standHologramShown ? root.standHologramGlows : root.pedestalGlowAmount > 0
                        meshData: root.pedestalShownMesh
                        shape: standShape
                        materialData: root.pedestalMaterialData
                        shellMaterial: !root.standHologramShown ? null : reliefMaterial ? reliefMaterial : standHologramLook
                        reliefMaterial: root.pedestalPictureRelief ? standRelief
                            : entryNode.standDecorationMaterial
                        surfaceTexture: root.pedestalTexture
                        surfaceNormalTexture: root.pedestalNormalTexture
                        emissionScale: root.emissionScale * entryNode.pedestalShine * (1 + entryNode.glow)
                        scale: Qt.vector3d(entryNode.pedestalScale * entryNode.pedestalPulse,
                                           entryNode.pedestalScale * entryNode.pedestalPulse,
                                           Math.max(1e-3, entryNode.pedestalDepth))
                        // The hologram's light leaves its lens here, in the
                        // middle of the stand's top (or, through a ring or a
                        // halo, the panel inside it).
                        Model {
                            objectName: "mesh-hologram-opening-panel-" + entryNode.index
                            source: "#Rectangle"
                            pickable: false
                            visible: entryNode.hologramLightShown
                            z: entryNode.openingSpot.height + 0.004
                               + entryNode.pedestalReliefRise / Math.max(1e-3, entryNode.pedestalDepth)
                            scale: Qt.vector3d(entryNode.openingSpot.radius * 2 * entryNode.openingSpread / 100,
                                               entryNode.openingSpot.radius * 2 * entryNode.openingSpread / 100, 1)
                            materials: entryNode.openingMaterial
                        }
                        IconStyle3D {
                            objectName: "mesh-pedestal-glow-" + entryNode.index
                            visible: root.pedestalGlowAmount > 0 && !root.standHologramShown
                            meshData: root.pedestalMesh
                            shape: standShellShape
                            materialData: ({})
                            shellMaterial: standGlowMaterial
                            opacity: entryNode.pedestalShine
                            position: root.pedestalGlowShift
                            scale: Qt.vector3d(root.pedestalGlowSpread, root.pedestalGlowSpread, root.pedestalGlowSpread)
                        }
                        IconStyle3D {
                            objectName: "mesh-pedestal-hologram-glow-" + entryNode.index
                            visible: root.standHologramGlows
                            meshData: root.pedestalMesh
                            shape: standShellShape
                            materialData: ({})
                            shellMaterial: standHologramGlow
                            position: root.standHologramShift
                            scale: Qt.vector3d(root.standHologramSpread, root.standHologramSpread,
                                               root.standHologramSpread)
                        }
                    }
                }
                Node {
                    objectName: "mesh-stand-frame-" + entryNode.index
                    position: entryNode.facingForward.times(entryNode.clearanceTravel)
                    // Level as seen from where it stands (sightTurn). On an edge
                    // panel slanted along the row as a stand lying
                    // on the plate is (edgeSlant): this node's turn and stretch,
                    // the slant's other turn in the node below.
                    rotation: entryNode.edgeSlant ? entryNode.facing.times(entryNode.edgeSlant.after)
                        : entryNode.sightTurn.turn.times(entryNode.facing)
                    scale: entryNode.edgeSlant ? entryNode.edgeSlant.scale : Qt.vector3d(1, 1, 1)
                    visible: root.pedestalDrawn && !root.pedestalOnPanel
                    Node {
                        position: entryNode.edgeSlant
                            ? entryNode.edgeSlant.before.times(root.pedestalAxis.times(entryNode.pedestalBob))
                            : Qt.vector3d(root.pedestalAxis.x * entryNode.pedestalBob,
                                          root.pedestalAxis.y * entryNode.pedestalBob,
                                          root.pedestalAxis.z * entryNode.pedestalBob)
                        eulerRotation.x: entryNode.edgeSlant ? entryNode.edgeSlant.beforeAngles.x : 0
                        eulerRotation.y: entryNode.edgeSlant ? entryNode.edgeSlant.beforeAngles.y : 0
                        eulerRotation.z: -root.pedestalAxisLean + entryNode.pedestalSway
                        Node {
                            eulerRotation.x: -90 + root.pedestalAxisTilt + entryNode.pedestalWobble
                            IconStyle3D {
                                id: standFacing
                                objectName: "mesh-pedestal-facing-" + entryNode.index
                                underGlow: root.standHologramShown ? root.standHologramGlows : root.pedestalGlowAmount > 0
                                meshData: root.pedestalShownMesh
                                shape: standShape
                                materialData: root.pedestalMaterialData
                                shellMaterial: !root.standHologramShown ? null : reliefMaterial ? reliefMaterial : standHologramLook
                                reliefMaterial: root.pedestalPictureRelief ? standRelief
                                    : entryNode.standDecorationMaterial
                                surfaceTexture: root.pedestalTexture
                                surfaceNormalTexture: root.pedestalNormalTexture
                                emissionScale: root.emissionScale * entryNode.pedestalShine * (1 + entryNode.glow)
                                eulerRotation.z: entryNode.pedestalSpin
                                scale: Qt.vector3d(entryNode.pedestalScale * entryNode.pedestalPulse,
                                                   entryNode.pedestalScale * entryNode.pedestalPulse,
                                                   Math.max(1e-3, entryNode.pedestalDepth))
                                // The hologram's light leaves its lens here, in the
                                // middle of the stand's top (or, through a ring or a
                                // halo, the panel inside it).
                                Model {
                                    objectName: "mesh-hologram-opening-facing-" + entryNode.index
                                    source: "#Rectangle"
                                    pickable: false
                                    visible: entryNode.hologramLightShown
                                    z: entryNode.openingSpot.height + 0.004
                                       + entryNode.pedestalReliefRise / Math.max(1e-3, entryNode.pedestalDepth)
                                    scale: Qt.vector3d(entryNode.openingSpot.radius * 2 * entryNode.openingSpread / 100,
                                                       entryNode.openingSpot.radius * 2 * entryNode.openingSpread / 100, 1)
                                    materials: entryNode.openingMaterial
                                }
                                IconStyle3D {
                                    objectName: "mesh-pedestal-facing-glow-" + entryNode.index
                                    visible: root.pedestalGlowAmount > 0 && !root.standHologramShown
                                    meshData: root.pedestalMesh
                                    shape: standShellShape
                                    materialData: ({})
                                    shellMaterial: standGlowMaterial
                                    opacity: entryNode.pedestalShine
                                    position: root.pedestalGlowShift
                                    scale: Qt.vector3d(root.pedestalGlowSpread, root.pedestalGlowSpread,
                                                       root.pedestalGlowSpread)
                                }
                                IconStyle3D {
                                    objectName: "mesh-pedestal-facing-hologram-glow-" + entryNode.index
                                    visible: root.standHologramGlows
                                    meshData: root.pedestalMesh
                                    shape: standShellShape
                                    materialData: ({})
                                    shellMaterial: standHologramGlow
                                    position: root.standHologramShift
                                    scale: Qt.vector3d(root.standHologramSpread, root.standHologramSpread,
                                                       root.standHologramSpread)
                                }
                            }
                        }
                    }
                }
                // A theme's own icon base, lying on the platform around the
                // pedestal's foot.
                IconStyle3D {
                    objectName: "mesh-icon-base-" + entryNode.index
                    meshData: iconResource.meshData
                    materialData: iconResource.materialData
                    surfaceTexture: root.themeTexture
                    surfaceNormalTexture: root.themeNormalTexture
                    visible: !root.generatedSpec && entryNode.tileShown && entryNode.elevation > 0
                    z: -(entryNode.baseLift + entryNode.tileLift)
                    scale: Qt.vector3d(entryNode.size * 0.3, entryNode.size * 0.3, entryNode.size * 0.15)
                    emissionScale: root.emissionScale * (1 + entryNode.glow)
                }
                // A theme's own parts for each entry (such as a ring that sinks
                // as the panel closes), at the pedestal's foot.
                Node {
                    objectName: "mesh-tile-parts-" + entryNode.index
                    visible: !entryNode.visual || (entryNode.visual.tileRenderingEnabled
                        && !entryNode.visual.customTileActive)
                    z: -(entryNode.baseLift + entryNode.tileLift)
                    scale: Qt.vector3d(entryNode.size * 0.55, entryNode.size * 0.55, entryNode.size * 0.55)
                    Repeater3D {
                        model: root.entryParts.length
                        delegate: IconStyle3D {
                            required property int index
                            objectName: "mesh-entry-part-" + entryNode.index + "-" + index
                            partDefinition: root.entryParts[index].definition
                            visible: partDefinition.mechanism === root.mechanism
                            meshData: root.entryParts[index].resources.mesh || null
                            materialData: root.mirroring(root.entryParts[index].resources.material)
                            surfaceTexture: root.themeTexture
                            surfaceNormalTexture: root.themeNormalTexture
                            openAmount: root.partOpenAmount(partDefinition)
                            emissionScale: root.emissionScale * (1 + entryNode.glow)
                        }
                    }
                }
                // The icon, its light and the place the pointer finds it, before
                // the stands beside it (iconPush).
                Node {
                    objectName: "mesh-icon-in-front-" + entryNode.index
                    position: entryNode.surfaceTurn.inverted()
                        .times(root.cameraInEntries.minus(entryNode.position).times(1 - entryNode.iconPush))
                    scale: Qt.vector3d(entryNode.iconPush, entryNode.iconPush, entryNode.iconPush)
                // The icon's picture square where it rests, never drawn: the
                // pointer finds the icon there (pictureHits), so an icon
                // turned, moved or grown by its animation keeps its pointer as
                // on a flat panel. Kept beside the icon here, it moves with it
                // along the line of sight (depthPush).
                Node {
                    rotation: entryNode.facing
                    position: entryNode.facingForward.times(entryNode.clearanceTravel)
                    Node {
                        id: restPicture
                        objectName: "mesh-icon-rest-picture-" + entryNode.index
                        x: entryNode.restSpot.x
                        y: entryNode.restSpot.y
                        z: entryNode.restSpot.z
                        scale: Qt.vector3d(entryNode.size / 100, entryNode.size / 100, 1)
                    }
                }
                // The icon faces the viewer at every pitch, yaw and roll, so it
                // keeps the application's own glyph readable instead of lying
                // flat on the platform; it stands on its pedestal.
                Node {
                    objectName: "mesh-icon-" + entryNode.index
                    rotation: entryNode.facing
                    // The icon's own motion offsets, on the icon alone, and the
                    // stand's move toward the viewer. They go across and up the
                    // screen, as on a flat panel; on an edge panel too, not
                    // along its tilted plate.
                    position: entryNode.facingForward.times(entryNode.clearanceTravel).plus(
                        entryNode.facingRight.times(root.number(entryNode.iconMotion, "x", 0)).plus(
                            entryNode.facingUp.times(-root.number(entryNode.iconMotion, "y", 0))))
                    // The hologram's light, a strip facing the viewer from its
                    // lens up into the icon's near part. On a free panel it is drawn
                    // as it is seen straight on, with its icon (below); on an edge
                    // panel its ends are placed as drawn, and these two nodes
                    // stand still.
                    Node {
                        objectName: "mesh-hologram-light-straight-on-" + entryNode.index
                        readonly property var slide: root.edgePanel ? PlatformGeometry.straightOnTurns(0, 0)
                            : entryNode.straightOn
                        id: lightStraightOn
                        position: Qt.vector3d(0, 0, entryNode.straightOnPlane)
                        rotation: entryNode.turnOf(slide.outer)
                        scale: Qt.vector3d(slide.scale[0], slide.scale[1], slide.scale[2])
                    Node {
                        pivot: Qt.vector3d(0, 0, entryNode.straightOnPlane)
                        rotation: entryNode.turnOf(lightStraightOn.slide.inner)
                    Model {
                        id: hologramLightStrip
                        objectName: "mesh-hologram-light-" + entryNode.index
                        source: "#Rectangle"
                        pickable: false
                        visible: entryNode.hologramLightShown
                        // On an edge panel the light runs the way it leaves the
                        // lens, as far into the icon's near part.
                        readonly property var edgeWay: entryNode.edgeHologram ? root.edgeHologramWay : null
                        // Over an edge panel's stand it lies flat, facing the
                        // viewer, at the lens's depth (or the icon's, where the
                        // lens lies behind it): from the lens as drawn to as far
                        // into the icon's near part as the icon floats from where
                        // that lens is seen, each end on its line of sight, and as
                        // wide at each end as it would be drawn there. Running
                        // between the two depths under the near camera its width
                        // would slant across the screen; starting behind the lens,
                        // the stand would hide it.
                        readonly property bool onStand: edgeWay !== null && root.pedestalDrawn
                        readonly property real edgeDepth: onStand ? Math.max(0, entryNode.openingInIcon.z) : 0
                        readonly property real nearer: onStand
                            ? entryNode.edgeCamera.z / entryNode.edgeAhead(edgeDepth) : 1
                        readonly property real lensNearer: onStand
                            ? entryNode.edgeCamera.z / entryNode.edgeAhead(entryNode.openingInIcon.z) : 1
                        readonly property vector3d from: onStand
                            ? entryNode.edgeOnSight(entryNode.openingInIcon, edgeDepth) : entryNode.openingInIcon
                        readonly property vector3d to: onStand
                            ? entryNode.edgeOnSight(Qt.vector3d(
                                  entryNode.edgeLensSeen.x + edgeWay.x * (root.hologramLift + 0.42) * entryNode.size,
                                  entryNode.edgeLensSeen.y + edgeWay.y * (root.hologramLift + 0.42) * entryNode.size, 0),
                                  edgeDepth)
                            : edgeWay
                            ? Qt.vector3d(from.x + edgeWay.x * (root.hologramLift + 0.42) * entryNode.size,
                                          from.y + edgeWay.y * (root.hologramLift + 0.42) * entryNode.size, 0)
                            : Qt.vector3d(entryNode.iconX, entryNode.footLift + entryNode.size * 0.42, 0)
                        readonly property real length: edgeWay ? Math.max(1, to.minus(from).length())
                            : Math.max(1, Math.hypot(to.y - from.y, to.z - from.z))
                        readonly property real sheet: onStand
                            ? 2 * Math.max(entryNode.openingRadius * 1.04 * lensNearer, entryNode.size * 0.59) / nearer
                            : 2 * Math.max(entryNode.openingRadius * 1.04, entryNode.size * 0.59)
                        position: edgeWay ? from.plus(to).times(0.5)
                            : Qt.vector3d(from.x, (from.y + to.y) / 2, (from.z + to.z) / 2)
                        // There the strip is rolled about the line of sight to the
                        // light's way, then leaned toward the viewer as far as the
                        // lens lies behind the icon. The way runs straight down,
                        // up or sideways, so after the roll the lean is a turn
                        // about the screen's x or y axis (Euler order Z, X, Y).
                        readonly property real edgeRoll: edgeWay ? Math.atan2(from.x - to.x, to.y - from.y) : 0
                        readonly property real edgeLean: edgeWay
                            ? Math.atan2(to.z - from.z, Math.hypot(to.x - from.x, to.y - from.y)) * 180 / Math.PI : 0
                        eulerRotation.x: edgeWay ? Math.cos(edgeRoll) * edgeLean
                            : Math.atan2(to.z - from.z, to.y - from.y) * 180 / Math.PI
                        eulerRotation.y: edgeWay ? Math.sin(edgeRoll) * edgeLean : 0
                        eulerRotation.z: edgeWay ? edgeRoll * 180 / Math.PI : 0
                        scale: Qt.vector3d(sheet / 100, length / 100, 1)
                        materials: HologramLight {
                            picture.texture: glyphTexture
                            tint: root.hologramColour(root.iconHologramColours.light)
                            own: root.iconHologramColours.light && root.iconHologramColours.light.own ? 1 : 0
                            motion: Qt.vector4d(root.hologramLightFlags.rise, root.hologramLightFlags.drift,
                                                root.hologramLightFlags.pulse, root.hologramLightFlags.sweep)
                            time: root.hologramLightFlags.moving ? root.iconHologramTime : 0
                            startHalf: hologramLightStrip.onStand
                                ? entryNode.openingRadius * 0.95 * hologramLightStrip.lensNearer
                                    / (hologramLightStrip.sheet * hologramLightStrip.nearer)
                                : entryNode.openingRadius * 0.95 / hologramLightStrip.sheet
                            endHalf: hologramLightStrip.onStand
                                ? entryNode.size * 0.59 / (hologramLightStrip.sheet * hologramLightStrip.nearer)
                                : entryNode.size * 0.59 / hologramLightStrip.sheet
                            streaks: 30
                            sparks: 0.1
                            seed: entryNode.index * 0.37
                            fade: 1.6
                            strength: root.iconHologram.beamStrength
                            glow: root.iconHologram.beamGlow
                        }
                    }
                    }
                    }
                    // The body seen straight on (entryNode.straightOn): it slides
                    // across its line of sight about the plane its picture rests
                    // in - a turned stretch here over a turn below, the slide as
                    // Qt's nodes take it - so its bubble and its 3D icon are drawn
                    // as on the view's middle. Its picture lies in that plane and
                    // stays where it is. Plain nodes made with the entry; nothing
                    // in them comes or goes on its own.
                    Node {
                        objectName: "mesh-icon-straight-on-" + entryNode.index
                        position: Qt.vector3d(0, 0, entryNode.straightOnPlane)
                        rotation: entryNode.turnOf(entryNode.straightOn.outer)
                        scale: Qt.vector3d(entryNode.straightOn.scale[0], entryNode.straightOn.scale[1],
                                           entryNode.straightOn.scale[2])
                    Node {
                        objectName: "mesh-icon-straight-on-turn-" + entryNode.index
                        pivot: Qt.vector3d(0, 0, entryNode.straightOnPlane)
                        rotation: entryNode.turnOf(entryNode.straightOn.inner)
                    Node {
                        objectName: "mesh-icon-body-" + entryNode.index
                        // Its foot floats over the stand's top, centred on it,
                        // or over its hologram's light; on an edge panel past its
                        // light or its stand, away from the screen's edge, grown
                        // about its side nearest them.
                        x: entryNode.iconX - (entryNode.edgeAway
                            ? (entryNode.hoverScale * root.number(entryNode.iconMotion, "scale", 1)
                               * root.number(entryNode.iconMotion, "scaleX", 1) - 1) * entryNode.edgeHologramHold.x : 0)
                        y: entryNode.footLift + entryNode.hologramFloat - (entryNode.edgeCentred
                            ? (entryNode.hoverScale * root.number(entryNode.iconMotion, "scale", 1)
                               * root.number(entryNode.iconMotion, "scaleY", 1) - 1) * entryNode.size / 2 : 0)
                            - (entryNode.edgeAway
                            ? (entryNode.hoverScale * root.number(entryNode.iconMotion, "scale", 1)
                               * root.number(entryNode.iconMotion, "scaleY", 1) - 1) * entryNode.edgeHologramHold.y : 0)
                        // Hover magnification and icon motion grow the icon about
                        // its foot, so it stays standing on the pedestal. A turn
                        // in the icon's plane (Spin, Wobble, Swing) becomes a turn
                        // about the vertical axis here, the way a stand spins,
                        // instead of a roll of the picture; so does a hologram's
                        // turning, each icon a little after the one before it.
                        eulerRotation: Qt.vector3d(0, entryNode.facesViewer ? 0
                            : root.number(entryNode.iconMotion, "rotateY", 0)
                            + root.number(entryNode.iconMotion, "rotateZ", 0)
                            + (root.hologramTurn !== 0 ? root.hologramTurn
                               + (root.iconHologram.turning === "turn" ? entryNode.index * 37 : 0) : 0),
                            -Number(entryNode.rect.rotation || 0))
                        scale: Qt.vector3d(entryNode.hoverScale * root.number(entryNode.iconMotion, "scale", 1)
                                * root.number(entryNode.iconMotion, "scaleX", 1),
                            entryNode.hoverScale * root.number(entryNode.iconMotion, "scale", 1)
                                * root.number(entryNode.iconMotion, "scaleY", 1), 1)
                        PictureCard {
                            id: tileFaceMaterial
                            readonly property bool minimal: entryNode.tileMaterial.look === "minimal"
                            picture.texture: tileTexture
                            unlit: minimal ? 1 : 0
                            own: unlit
                            specularAmount: 1 - unlit
                            surfaceColour: minimal ? "#ffffff" : entryNode.tileMaterial.baseColor
                            surfaceOpacity: entryNode.tileMaterial.surfaceOpacity
                            metalness: minimal ? 0 : entryNode.tileMaterial.metalness
                            roughness: entryNode.tileMaterial.roughness
                            // Riding a Möbius strip, its solid part keeps whatever
                            // see-through part of the panel is drawn after it (a
                            // glow, a rim) behind it.
                            depthDrawMode: root.tileGlowAmount > 0 ? Material.AlwaysDepthDraw
                                : entryNode.riding ? Material.OpaquePrePassDepthDraw : Material.OpaqueOnlyDepthDraw
                        }
                        IconStyle3D {
                            objectName: "mesh-tile-solid-" + entryNode.index
                            underGlow: root.tileGlowAmount > 0
                            meshData: entryNode.tileMesh
                            materialData: entryNode.tileMaterial
                            faceMaterial: tileFaceMaterial
                            // The tile's glow (Icon Tiles > Glow): a shell of the
                            // tile, a little larger, seen only from inside.
                            IconStyle3D {
                                objectName: "mesh-tile-glow-" + entryNode.index
                                visible: root.tileGlowAmount > 0
                                meshData: entryNode.tileMesh
                                materialData: ({})
                                shellMaterial: tileGlowMaterial
                                scale: Qt.vector3d(root.tileGlowSpread, root.tileGlowSpread, root.tileGlowSpread)
                            }
                            visible: entryNode.tileShown && entryNode.tileMesh !== null && root.collapseProgress < 1
                            position: Qt.vector3d(root.number(entryNode.tileMotion, "x", 0),
                                entryNode.size / 2 - root.number(entryNode.tileMotion, "y", 0), -entryNode.size * 0.001)
                            eulerRotation: Qt.vector3d(0, root.number(entryNode.tileMotion, "rotateY", 0)
                                + root.number(entryNode.tileMotion, "rotateZ", 0), 0)
                            scale: Qt.vector3d(entryNode.size / 2 * root.number(entryNode.tileMotion, "scale", 1)
                                    * root.number(entryNode.tileMotion, "scaleX", 1),
                                entryNode.size / 2 * root.number(entryNode.tileMotion, "scale", 1)
                                    * root.number(entryNode.tileMotion, "scaleY", 1), entryNode.size / 2)
                            opacity: root.number(entryNode.tileMotion, "opacity", 1) * (1 - root.collapseProgress)
                        }
                        // The bubble: a closed glass shell in the tile's shape
                        // round the icon, in the tile's place, its middle on the
                        // icon's own middle so the icon sits at its centre from
                        // every side, its outline drawn round it (a shell a
                        // little larger, seen only from inside) so the bubble
                        // shows for all its clearness. It follows the tile and
                        // grows as far as the icon swells past it, so the icon
                        // never leaves it.
                        IconStyle3D {
                            id: bubbleShell
                            objectName: "mesh-tile-bubble-" + entryNode.index
                            readonly property real holdScale: Math.max(root.number(entryNode.tileMotion, "scale", 1),
                                root.number(entryNode.glyphMotion, "scale", 1))
                            meshData: entryNode.bubbleMesh
                            shape: entryNode.bubbleMesh !== null && entryNode.bubbleMesh === root.sharedBubble
                                ? bubbleShape : ownShape
                            materialData: entryNode.bubbleMaterial
                            // Its glass, lit as it is seen straight on: the look
                            // of the body material IconStyle3D gives other parts.
                            property Material glass: StraightOnSurface {
                                reflections: root.reflections ? 1 : 0
                                surfaceColour: entryNode.bubbleMaterial.baseColor
                                surfaceOpacity: entryNode.bubbleMaterial.opacity
                                roughness: entryNode.bubbleMaterial.roughness
                                straightOnSlide: entryNode.straightOnSlide
                                sourceBlend: CustomMaterial.SrcAlpha
                                destinationBlend: CustomMaterial.OneMinusSrcAlpha
                                sourceAlphaBlend: CustomMaterial.One
                                destinationAlphaBlend: CustomMaterial.OneMinusSrcAlpha
                                depthDrawMode: Material.AlwaysDepthDraw
                            }
                            reliefMaterial: glass
                            // Drawn after the icon inside it, whose middle it
                            // shares, so the glass lies over the picture and never
                            // hides it (see-through parts are drawn furthest first,
                            // and a tie falls either way), and before its outline:
                            // sorted a quarter of the icon nearer, far less than
                            // lies between icons that overlap on the screen.
                            depthBias: -Math.sqrt(0.25 * entryNode.size * Math.abs(sceneContent.scale.x))
                            visible: entryNode.tileShown && entryNode.bubbleMesh !== null && root.collapseProgress < 1
                            position: Qt.vector3d(root.number(entryNode.tileMotion, "x", 0),
                                entryNode.size / 2 - root.number(entryNode.tileMotion, "y", 0),
                                entryNode.bubbleMiddle * entryNode.size / 2)
                            scale: Qt.vector3d(entryNode.size / 2 * holdScale
                                    * root.number(entryNode.tileMotion, "scaleX", 1),
                                entryNode.size / 2 * holdScale
                                    * root.number(entryNode.tileMotion, "scaleY", 1), entryNode.size / 2 * holdScale)
                            opacity: root.number(entryNode.tileMotion, "opacity", 1) * (1 - root.collapseProgress)
                            Model {
                                objectName: "mesh-tile-bubble-outline-" + entryNode.index
                                readonly property real spread: 1 + 2 * entryNode.bubbleOutlineWidth / Math.max(1, entryNode.size)
                                pickable: false
                                visible: entryNode.bubbleMesh !== null
                                // After the glass, whose depth hides all of it but
                                // the rim.
                                depthBias: -Math.sqrt(0.3 * entryNode.size * Math.abs(sceneContent.scale.x))
                                scale: Qt.vector3d(spread, spread, spread)
                                // The glass's own mesh, not built a second time.
                                geometry: bubbleShell.geometry
                                materials: PrincipledMaterial {
                                    lighting: PrincipledMaterial.NoLighting
                                    baseColor: entryNode.bubbleOutlineColour
                                    opacity: 0.85
                                    alphaMode: PrincipledMaterial.Blend
                                    cullMode: Material.FrontFaceCulling
                                }
                            }
                            // The tile's glow (Icon Tiles > Glow) round the bubble:
                            // the glass's mesh a little larger, seen only from
                            // inside, after the glass, whose depth keeps its light
                            // round the bubble and never through it.
                            Model {
                                objectName: "mesh-tile-bubble-glow-" + entryNode.index
                                pickable: false
                                visible: root.tileGlowAmount > 0 && entryNode.bubbleMesh !== null
                                depthBias: -Math.sqrt(0.35 * entryNode.size * Math.abs(sceneContent.scale.x))
                                scale: Qt.vector3d(root.tileGlowSpread, root.tileGlowSpread, root.tileGlowSpread)
                                geometry: bubbleShell.geometry
                                materials: [tileGlowMaterial]
                            }
                        }
                        Model {
                            objectName: "mesh-tile-glow-flat-" + entryNode.index
                            source: "#Rectangle"
                            pickable: false
                            visible: root.tileGlowAmount > 0 && entryNode.tileShown && entryNode.tileMesh === null
                                && entryNode.bubbleMesh === null && root.collapseProgress < 1
                            position: Qt.vector3d(root.number(entryNode.tileMotion, "x", 0),
                                entryNode.size / 2 - root.number(entryNode.tileMotion, "y", 0), -entryNode.size * 0.004)
                            scale: Qt.vector3d(entryNode.size / 100 * root.tileGlowSpread,
                                               entryNode.size / 100 * root.tileGlowSpread, 1)
                            materials: PrincipledMaterial {
                                baseColor: "#000000"
                                roughness: 1
                                specularAmount: 0
                                emissiveFactor: root.tileGlowLight
                                opacityMap: tileTexture
                                opacityChannel: Material.A
                                alphaMode: PrincipledMaterial.Blend
                                cullMode: Material.NoCulling
                            }
                        }
                        Model {
                            objectName: "mesh-tile-" + entryNode.index
                            source: "#Rectangle"
                            pickable: false
                            // Not under a bubble, which takes the tile's place.
                            visible: entryNode.tileShown && entryNode.tileMesh === null && entryNode.bubbleMesh === null
                                && root.collapseProgress < 1
                            position: Qt.vector3d(root.number(entryNode.tileMotion, "x", 0),
                                entryNode.size / 2 - root.number(entryNode.tileMotion, "y", 0), 0)
                            eulerRotation: Qt.vector3d(0, root.number(entryNode.tileMotion, "rotateY", 0)
                                + root.number(entryNode.tileMotion, "rotateZ", 0), 0)
                            scale: Qt.vector3d(entryNode.size / 100 * root.number(entryNode.tileMotion, "scale", 1)
                                    * root.number(entryNode.tileMotion, "scaleX", 1),
                                entryNode.size / 100 * root.number(entryNode.tileMotion, "scale", 1)
                                    * root.number(entryNode.tileMotion, "scaleY", 1), 1)
                            opacity: root.number(entryNode.tileMotion, "opacity", 1) * (1 - root.collapseProgress)
                            materials: tileFaceMaterial
                        }
                        // The icon as a solid (Icon depth): made into an object
                        // (Icon relief "Modelled", IconModel: its front seen
                        // from either side) or its own picture's outline cut
                        // from its transparency, drawn as a block or its parts
                        // rounded (the picture on front and back); the solid's
                        // back where the flat picture would lie, turned by Icon
                        // turn so its depth shows.
                        Model {
                            id: solidModel
                            objectName: "mesh-icon-solid-" + entryNode.index
                            readonly property var mesh: entryNode.visual ? entryNode.visual.solidMesh : null
                            readonly property bool shown: root.iconDepth > 0 && mesh !== null
                                && entryNode.visual !== null && root.collapseProgress < 1
                            // A 3D icon (or a 3D hologram), not a flat hologram's
                            // thin card: an icon is one or the other, never a 3D
                            // icon with a flat copy of its picture.
                            readonly property bool threeD: root.iconSolid && shown
                            // An object is drawn from its model, in a material of
                            // its own (IconSurface).
                            readonly property bool twoSided: mesh !== null && mesh.kind === "modelled"
                            pickable: false
                            visible: shown
                            // Its back where the flat picture lay.
                            // As a hologram, its middle on the axis it turns about.
                            position: Qt.vector3d(glyphModel.position.x, glyphModel.position.y,
                                                  glyphModel.position.z + (mesh ? mesh.depth : 50) * scale.z
                                                      * (root.iconHologram.on ? 0.5 : 1))
                            eulerRotation: Qt.vector3d(0, glyphModel.eulerRotation.y + root.iconTurn, 0)
                            scale: Qt.vector3d(glyphModel.scale.x, glyphModel.scale.y,
                                               glyphModel.scale.x * IconSolid.depthStretch(mesh, root.iconDepth))
                            opacity: glyphModel.pictureOpacity
                            // A hologram is drawn in this order, whatever the
                            // angle: its dark inside, its light, its glow.
                            readonly property bool asLight: shown && root.iconHologram.on
                            readonly property real drawStep: asLight ? entryNode.size * 0.1 : 0
                            depthBias: drawStep
                            geometry: IconModelGeometry { model: solidModel.mesh }
                            // An object's surface: each point in the object's
                            // own colour there, the light modelling it as far as
                            // Icon lighting says.
                            property Material surfaceMaterial: IconSurface {
                                reflections: root.reflections ? 1 : 0
                                roughness: 0.7 - 0.5 * root.iconLighting
                                own: 0.5 * (1 - root.iconLighting)
                                straightOnSlide: entryNode.straightOnSlide
                            }
                            // Its picture lit as it is seen straight on: the light
                            // models the parts as far as Icon lighting says; the rest
                            // is the picture's own brightness, so its colours stay
                            // readable in shade. A see-through part inside the picture
                            // stays see-through on the caps; the cut lies below the
                            // outline's own threshold, so the caps reach their walls.
                            // Whole it hides what lies behind it; drawn less than whole
                            // (fading in or out) it lets that through by as much.
                            property Material litMaterial: StraightOnSurface {
                                reflections: root.reflections ? 1 : 0
                                readonly property bool fading: entryNode.opacity * solidModel.opacity < 1
                                usePicture: 1
                                picture.texture: glyphTexture
                                alphaCut: 0.25
                                own: 0.5 * (1 - root.iconLighting)
                                // Glossier as the light takes over.
                                roughness: 0.7 - 0.5 * root.iconLighting
                                straightOnSlide: entryNode.straightOnSlide
                                sourceBlend: fading ? CustomMaterial.SrcAlpha : CustomMaterial.NoBlend
                                destinationBlend: fading ? CustomMaterial.OneMinusSrcAlpha : CustomMaterial.NoBlend
                                sourceAlphaBlend: fading ? CustomMaterial.One : CustomMaterial.NoBlend
                                destinationAlphaBlend: fading ? CustomMaterial.OneMinusSrcAlpha : CustomMaterial.NoBlend
                            }
                            // As a flat hologram's thin card: its picture drawn
                            // as light.
                            property Material hologramMaterial: HologramSurface {
                                picture.texture: glyphTexture
                                outlineColour: root.hologramColour(root.iconHologramColours.outline)
                                inlineColour: root.hologramColour(root.iconHologramColours.inline)
                                volumeColour: root.hologramColour(root.iconHologramColours.volume)
                                own: root.hologramOwn(root.iconHologramColours)
                                time: root.iconHologramTime
                                flicker: root.hologramMoving ? root.iconHologram.flicker : 0
                                seed: entryNode.index * 1.37
                                brightness: 1 + 0.3 * root.iconHologram.glow
                                finerPixels: root.finerPixels
                                cullMode: Material.BackFaceCulling
                            }
                            // As a 3D hologram: the solid itself made of light,
                            // its shape showing from every side.
                            property Material solidHologramMaterial: HologramSolid {
                                objectName: "mesh-icon-solid-hologram-" + entryNode.index
                                picture.texture: glyphTexture
                                fromItem: true
                                outlineColour: root.hologramColour(root.iconHologramColours.outline)
                                inlineColour: root.hologramColour(root.iconHologramColours.inline)
                                volumeColour: root.hologramColour(root.iconHologramColours.volume)
                                own: root.hologramOwn(root.iconHologramColours)
                                time: root.iconHologramTime
                                flicker: root.hologramMoving ? root.iconHologram.flicker : 0
                                seed: entryNode.index * 1.37
                                brightness: 1 + 0.3 * root.iconHologram.glow
                                straightOnSlide: entryNode.straightOnSlide
                            }
                            // An object as a 3D hologram: made of light from its own
                            // colours (HologramObject).
                            property Material objectHologramMaterial: HologramObject {
                                objectName: "mesh-icon-object-hologram-" + entryNode.index
                                outlineColour: solidModel.solidHologramMaterial.outlineColour
                                inlineColour: solidModel.solidHologramMaterial.inlineColour
                                volumeColour: solidModel.solidHologramMaterial.volumeColour
                                own: solidModel.solidHologramMaterial.own
                                time: root.iconHologramTime
                                flicker: solidModel.solidHologramMaterial.flicker
                                seed: entryNode.index * 1.37
                                brightness: solidModel.solidHologramMaterial.brightness
                                finerPixels: root.finerPixels
                                straightOnSlide: entryNode.straightOnSlide
                            }
                            materials: !root.iconHologram.on
                                ? [twoSided ? surfaceMaterial : litMaterial]
                                : threeD ? [twoSided ? objectHologramMaterial : solidHologramMaterial] : [hologramMaterial]
                            // A 3D icon's glows (Icons > Glow, a hologram's glow):
                            // its own solid a little larger, seen only from inside,
                            // so the light shines round its shape from every side.
                            Model {
                                objectName: "mesh-icon-solid-glow-" + entryNode.index
                                pickable: false
                                visible: solidModel.threeD && entryNode.iconGlowShown > 0
                                scale: Qt.vector3d(root.iconGlowSpread, root.iconGlowSpread, root.iconGlowSpread)
                                geometry: solidModel.geometry
                                materials: PrincipledMaterial {
                                    baseColor: "#000000"
                                    roughness: 1
                                    specularAmount: 0
                                    emissiveFactor: root.glowLight(root.iconGlowRgb, entryNode.iconGlowShown)
                                    alphaMode: PrincipledMaterial.Blend
                                    cullMode: Material.FrontFaceCulling
                                }
                            }
                            // What a hologram is seen against: its own back,
                            // nearly black, so that its light keeps its colours on
                            // a bright desktop, and so that its glow, drawn behind
                            // it, shines round its shape and not through it.
                            Model {
                                objectName: "mesh-hologram-solid-inside-" + entryNode.index
                                pickable: false
                                visible: solidModel.asLight
                                depthBias: 2 * solidModel.drawStep
                                geometry: solidModel.geometry
                                materials: HologramInside {}
                            }
                            // Its glow (Glow intensity, none at 0), in the glow's
                            // colour or in its picture's own mean colour, made as
                            // bright as a light of that colour is.
                            Model {
                                objectName: "mesh-hologram-solid-glow-" + entryNode.index
                                readonly property real spread: 1.03 + 0.03 * root.iconHologram.glowReach
                                readonly property bool ownGlow: Boolean(root.iconHologramColours.glow
                                    && root.iconHologramColours.glow.own && solidModel.mesh && solidModel.mesh.colour)
                                readonly property var glowRgb: ownGlow ? solidModel.mesh.colour
                                    : PlatformGeometry.parseColour(root.hologramColour(root.iconHologramColours.glow))
                                        || [0.13, 0.85, 1, 1]
                                readonly property real strength: root.iconHologram.glow * 2.6
                                    / Math.max(0.05, glowRgb[0], glowRgb[1], glowRgb[2])
                                pickable: false
                                visible: solidModel.asLight && root.iconHologram.glow > 0
                                scale: Qt.vector3d(spread, spread, spread)
                                geometry: solidModel.geometry
                                materials: HologramHalo {
                                    glowColour: "#ffffff"
                                    light: Qt.vector3d(parent.glowRgb[0] * parent.strength,
                                                       parent.glowRgb[1] * parent.strength,
                                                       parent.glowRgb[2] * parent.strength)
                                    gathering: 0
                                    // Behind the dark inside however the icon is
                                    // turned, a flat hologram's thin card too, which
                                    // grows hardly thicker with it.
                                    behind: 0.02 * entryNode.size * Math.abs(sceneContent.scale.x)
                                        / Math.max(1, root.cameraDistance)
                                }
                            }
                        }
                        Model {
                            id: glyphModel
                            objectName: "mesh-glyph-" + entryNode.index
                            source: "#Rectangle"
                            visible: entryNode.visual !== null && root.collapseProgress < 1
                            // In front of its tile.
                            position: Qt.vector3d(root.number(entryNode.glyphMotion, "x", 0),
                                entryNode.size / 2 - root.number(entryNode.glyphMotion, "y", 0),
                                entryNode.size * 0.01)
                            eulerRotation: Qt.vector3d(0, entryNode.facesViewer ? 0
                                : root.number(entryNode.glyphMotion, "rotateY", 0)
                                + root.number(entryNode.glyphMotion, "rotateZ", 0), 0)
                            // In a bubble at the share it is drawn at there; its
                            // solid, glows and mirror image take their size from it.
                            scale: Qt.vector3d(entryNode.size / 100 * entryNode.pictureShare
                                    * root.number(entryNode.glyphMotion, "scale", 1)
                                    * root.number(entryNode.glyphMotion, "scaleX", 1),
                                entryNode.size / 100 * entryNode.pictureShare * root.number(entryNode.glyphMotion, "scale", 1)
                                    * root.number(entryNode.glyphMotion, "scaleY", 1), 1)
                            // The picture's own opacity, which its solid, its glow
                            // and its mirror image share.
                            readonly property real pictureOpacity: root.number(entryNode.glyphMotion, "opacity", 1)
                                * (1 - root.collapseProgress)
                            // Drawn clear while the icon's solid stands in for it,
                            // yet still there: the scene's hit tests and the
                            // water's mirror images go by this picture.
                            opacity: pictureOpacity * (solidModel.shown ? 0 : 1)
                            property Material litMaterial: PictureCard {
                                picture.texture: glyphTexture
                                unlit: 1
                                own: 1
                                specularAmount: 0
                                // Riding a Möbius strip, the picture's solid part keeps
                                // the panel's see-through parts drawn after it (its
                                // glowing rim) behind it, as they are; its clear corners
                                // hide nothing.
                                depthDrawMode: entryNode.riding ? Material.OpaquePrePassDepthDraw
                                    : Material.OpaqueOnlyDepthDraw
                            }
                            // As a hologram, until its solid is cut: its picture
                            // drawn as light, seen from both sides as it turns.
                            property Material hologramMaterial: HologramSurface {
                                picture.texture: glyphTexture
                                outlineColour: root.hologramColour(root.iconHologramColours.outline)
                                inlineColour: root.hologramColour(root.iconHologramColours.inline)
                                volumeColour: root.hologramColour(root.iconHologramColours.volume)
                                own: root.hologramOwn(root.iconHologramColours)
                                time: root.iconHologramTime
                                flicker: root.hologramMoving ? root.iconHologram.flicker : 0
                                seed: entryNode.index * 1.37
                                brightness: 1 + 0.3 * root.iconHologram.glow
                                finerPixels: root.finerPixels
                                cullMode: Material.NoCulling
                            }
                            materials: root.iconHologram.on ? [hologramMaterial] : [litMaterial]
                        }
                        // A hologram's glow until its solid is cut: its picture's
                        // shape, a little larger, just behind it, brighter than
                        // white in the glow's colour or the picture's own, which
                        // the view spreads round it. The solid's is a shell of it.
                        Model {
                            objectName: "mesh-hologram-glow-" + entryNode.index
                            source: "#Rectangle"
                            pickable: false
                            visible: root.iconHologram.on && root.iconHologram.glow > 0 && glyphModel.visible
                                && !solidModel.shown
                            position: Qt.vector3d(glyphModel.position.x, glyphModel.position.y, -entryNode.size * 0.02)
                            eulerRotation: glyphModel.eulerRotation
                            scale: Qt.vector3d(glyphModel.scale.x * (1.06 + 0.12 * root.iconHologram.glowReach),
                                               glyphModel.scale.y * (1.06 + 0.12 * root.iconHologram.glowReach), 1)
                            opacity: glyphModel.pictureOpacity * 0.85
                            readonly property var glowRgb: PlatformGeometry.parseColour(
                                root.hologramColour(root.iconHologramColours.glow)) || [0.13, 0.85, 1, 1]
                            readonly property bool ownGlow: Boolean(root.iconHologramColours.glow
                                && root.iconHologramColours.glow.own)
                            materials: PrincipledMaterial {
                                baseColor: "#000000"
                                roughness: 1
                                specularAmount: 0
                                emissiveMap: parent.ownGlow ? glyphTexture : null
                                emissiveFactor: parent.ownGlow
                                    ? Qt.vector3d(1.4 * root.iconHologram.glow, 1.4 * root.iconHologram.glow,
                                                  1.4 * root.iconHologram.glow)
                                    : root.glowLight(parent.glowRgb, root.iconHologram.glow)
                                opacityMap: glyphTexture
                                opacityChannel: Material.A
                                alphaMode: PrincipledMaterial.Blend
                                cullMode: Material.NoCulling
                                depthDrawMode: Material.NeverDepthDraw
                            }
                        }
                        // A flat icon's glow (Icons > Glow): its picture's shape, a
                        // little larger, just behind it and brighter than white,
                        // which the view spreads round the picture. A 3D icon's is
                        // a shell of its solid.
                        Model {
                            objectName: "mesh-glyph-glow-" + entryNode.index
                            source: "#Rectangle"
                            pickable: false
                            visible: entryNode.iconGlowShown > 0 && glyphModel.visible && !solidModel.threeD
                            position: Qt.vector3d(glyphModel.position.x, glyphModel.position.y, entryNode.size * 0.006)
                            eulerRotation: glyphModel.eulerRotation
                            scale: Qt.vector3d(glyphModel.scale.x * root.iconGlowSpread,
                                               glyphModel.scale.y * root.iconGlowSpread, 1)
                            opacity: glyphModel.pictureOpacity
                            materials: PrincipledMaterial {
                                baseColor: "#000000"
                                roughness: 1
                                specularAmount: 0
                                emissiveFactor: root.glowLight(root.iconGlowRgb, entryNode.iconGlowShown)
                                opacityMap: glyphTexture
                                opacityChannel: Material.A
                                alphaMode: PrincipledMaterial.Blend
                                cullMode: Material.NoCulling
                            }
                        }
                    }
                    }
                    }
                }
                }
                }
                // The icon's resting square, untouched by hover, motion and
                // the move along the line of sight: its projection is the
                // entry's input rectangle, so the rectangle does not breathe
                // under the pointer, and the folder openings stand where the
                // icon stands.
                Node {
                    objectName: "mesh-icon-rest-" + entryNode.index
                    rotation: entryNode.facing
                    position: entryNode.facingForward.times(entryNode.clearanceTravel)
                    Node {
                        id: inputAnchor
                        objectName: "mesh-input-anchor-" + entryNode.index
                        onSceneTransformChanged: root.projectionStale = true
                        x: entryNode.iconX
                        y: entryNode.footLift + entryNode.size / 2
                    }
                }
            }
        }
        }
        Node {
            objectName: "mesh-platform-motion"
            eulerRotation.z: -root.layoutAngle
            scale: Qt.vector3d(root.platformScale * root.shownScaleX, root.platformScale * root.shownScaleY,
                               root.platformScale * root.platformThickness)
            IconStyle3D {
                id: platform
                objectName: "mesh-platform"
                // Under a decoration it is not drawn; its mesh stays the
                // panel's shape for input.
                visible: !root.decorationShown
                underGlow: root.platformGlowMesh !== null
                depthBias: root.underStandsBias + (underGlow || root.platformHologramRim ? 10 : 0)
                meshData: root.platformMesh
                materialData: root.platformMaterial
                surfaceTexture: root.themeTexture
                surfaceNormalTexture: root.themeNormalTexture
                reliefMaterial: root.pictureRelief ? platformRelief : root.flowingSurface ? platformFlow : null
                // A holographic panel (Panels > Hologram) is drawn as light.
                shellMaterial: !root.panelHologramShown ? null : reliefMaterial ? reliefMaterial : platformHologramLook
                rimShellMaterial: root.panelHologramShown ? platformHologramRimLook : null
                emissionScale: root.emissionScale
                IconStyle3D {
                    objectName: "mesh-platform-glow"
                    visible: root.platformGlowMesh !== null && !root.panelHologramShown
                    meshData: root.platformGlowMesh
                    materialData: ({})
                    shellMaterial: platformGlowMaterial
                    // On a Möbius strip, whose icons ride in front of it and
                    // behind it, drawn before every see-through part of them,
                    // as if furthest away: its light, all round the band,
                    // never shows through an icon's soft edge in front of it.
                    depthBias: root.generatedPlatform !== null && root.generatedPlatform.shape === "mobius"
                        ? root.cameraDistance * 8 : root.underStandsBias
                }
                IconStyle3D {
                    objectName: "mesh-platform-hologram-glow"
                    visible: root.platformHologramRim !== null
                    meshData: root.platformHologramRim
                    materialData: ({})
                    shellMaterial: platformHologramGlow
                    depthBias: root.underStandsBias
                }
                IconStyle3D {
                    objectName: "mesh-platform-glow-wash"
                    visible: root.platformWashMesh !== null && !root.panelHologramShown
                    meshData: root.platformWashMesh
                    materialData: ({})
                    shellMaterial: platformWashMaterial
                    depthBias: root.underStandsBias
                    opacity: root.panelGlowWash
                }
            }
            Repeater3D {
                id: panelPartNodes
                model: root.panelParts.length
                delegate: IconStyle3D {
                    required property int index
                    readonly property var meshBox: root.meshBox(meshData)
                    objectName: "mesh-panel-part-" + index
                    partDefinition: root.panelParts[index].definition
                    visible: partDefinition.mechanism === root.mechanism && !root.decorationShown
                    meshData: PlatformGeometry.foldMesh(root.panelParts[index].resources.mesh || null,
                        root.platformFold, root.baseTopHeight)
                    materialData: root.mirroring(root.panelParts[index].resources.material)
                    surfaceTexture: root.themeTexture
                    surfaceNormalTexture: root.themeNormalTexture
                    openAmount: root.partOpenAmount(partDefinition)
                    emissionScale: root.emissionScale
                }
            }
            PanelDecoration3D {
                id: platformDecoration
                objectName: "mesh-platform-decoration-node"
                decoration: root.decorationWanted ? root.decoration : ""
                choices: root.decorationWorn
                animated: root.decorationAnimated && !root.reducedMotion
                motionSpeed: root.decorationSpeed
                bladesOut: root.bladesOut
                running: root.motionAllowed
                centreRuns: root.decorationRuns
                outward: root.edgeOutward
                iconPoints: root.decorationIconPoints
                hiltAt: root.edgePanel && root.decorationLine && root.decorationLine.hiltAt >= 0
                    ? Number(root.decorationLine.hiltAt) : -1
                hiltBefore: root.edgePanel ? -1 : root.hiltBefore
                unit: root.platformScale
                depthScale: root.decorationThickness / root.platformThickness
                halfWidth: root.decorationHalfWidth
                reflections: root.reflections
                fold: root.platformFold
                lightDirection: keyLight.forward.times(-1)
                cameraTransform: camera.sceneTransform
                // A round light under the pointer lights up.
                pointer: decorationPointer.hovered ? decorationPointer.point.position : null
                project: root.projectScenePoint
                // Twice as many pixels as the panel shows at rest, so its
                // grain holds as it turns toward the viewer or is scaled up.
                pictureScale: 2 * (root.Window.window ? root.Window.window.devicePixelRatio : 1)
                emissionScale: root.emissionScale
                plasmaGlow: root.plasmaGlowAmount
                // A holographic panel's decoration is drawn as light, as its
                // platform would be.
                light: root.panelHologramShown ? platformLight : null
                // Its outline is thinner than a platform's rim.
                lightGlow: root.panelHologramShown ? 2 * root.hologramGlowStrength(root.panelHologram) : 0
                depthBias: root.underStandsBias
            }
            // The panel's decoration as its stands wear it: one piece of it
            // worked out for them all, lit as the panel's is and its lights
            // following the panel's.
            StandDecoration3D {
                id: standDecoration
                objectName: "mesh-stand-decoration"
                decoration: root.standsWearDecoration ? root.decoration : ""
                choices: root.decorationChoices
                halfWidth: Math.max(6, root.iconCellSize / 1.7)
                standUnit: root.iconCellSize * root.pedestalShapeScale * root.pedestalShownSize
                standReach: root.pedestalShapeReach
                topHeight: root.pedestalBox ? root.pedestalBox[5] : 0
                meshStep: root.pedestalShapeReach / Math.max(1, Number((root.pedestalDecorationMesh || ({})).topCuts) || 1)
                // How much deeper than wide a stand is drawn (its depth over
                // its width per unit, as each entry sizes it).
                depthRatio: root.pedestalShape === "auto"
                    ? root.autoColumnHeight / Math.max(1e-6, root.pedestalShapeScale * root.pedestalShownSize)
                    : root.pedestalKind === "column" ? 0.4 * root.pedestalThickness / Math.max(1e-6, root.pedestalShapeScale)
                    : root.pedestalThickness
                panelDecoration: platformDecoration
                reflections: root.reflections
                lightDirection: keyLight.forward.times(-1)
                cameraTransform: camera.sceneTransform
                pictureScale: platformDecoration.pictureScale
                emissionScale: root.emissionScale
                turn: root.pedestalTurn
                light: root.standHologramShown ? standLight : null
            }
        }
        }
        Node {
            id: gizmo
            objectName: "mesh-gizmo"
            visible: root.editMode
            position: Qt.vector3d(root.shownPosition.x, root.shownPosition.y,
                root.shownPosition.z + root.floatOffset + root.platformTop * root.shownScale)
            // In the middle, while scaling: the cube that scales all ways.
            Model {
                objectName: "gizmo-scale-all-tip"
                visible: root.gizmoMode === "scale"
                source: "#Cube"
                pickable: true
                scale: Qt.vector3d(root.gizmoLength * 0.0024, root.gizmoLength * 0.0024, root.gizmoLength * 0.0024)
                materials: PrincipledMaterial {
                    lighting: PrincipledMaterial.NoLighting
                    baseColor: "#f4f8fb"
                }
            }
            // Arrows to move, along the scene's own directions; the scale
            // arms turn with the panel, the ways its own stretch goes.
            Node {
            eulerRotation.z: root.gizmoMode === "scale" ? -root.layoutAngle : 0
            Repeater3D {
                // Arrows to move, cube-tipped arms to scale.
                model: [
                    { axis: "x", color: "#ff5a5a", turn: Qt.vector3d(0, 0, -90) },
                    { axis: "y", color: "#7be37b", turn: Qt.vector3d(0, 0, 0) },
                    { axis: "z", color: "#5aa8ff", turn: Qt.vector3d(90, 0, 0) }
                ]
                delegate: Node {
                    id: arm
                    required property var modelData
                    readonly property string handleMode: root.gizmoMode === "scale" ? "scale" : "move"
                    visible: root.gizmoMode !== "rotate"
                    eulerRotation: modelData.turn
                    Model {
                        objectName: "gizmo-" + arm.handleMode + "-" + arm.modelData.axis + "-shaft"
                        source: "#Cylinder"
                        pickable: true
                        position: Qt.vector3d(0, root.gizmoLength / 2, 0)
                        scale: Qt.vector3d(root.gizmoLength * 0.0006, root.gizmoLength / 100,
                                           root.gizmoLength * 0.0006)
                        materials: PrincipledMaterial {
                            lighting: PrincipledMaterial.NoLighting
                            baseColor: arm.modelData.color
                        }
                    }
                    Model {
                        objectName: "gizmo-" + arm.handleMode + "-" + arm.modelData.axis + "-tip"
                        source: arm.handleMode === "scale" ? "#Cube" : "#Cone"
                        pickable: true
                        position: Qt.vector3d(0, root.gizmoLength, 0)
                        scale: Qt.vector3d(root.gizmoLength * 0.0016, root.gizmoLength * 0.0022,
                                           root.gizmoLength * 0.0016)
                        materials: PrincipledMaterial {
                            lighting: PrincipledMaterial.NoLighting
                            baseColor: arm.modelData.color
                        }
                    }
                }
            }
            }
            Repeater3D {
                // Rings to turn: pitch about X, yaw about Y, roll about the view.
                model: [
                    { axis: "x", color: "#ff5a5a", turn: Qt.vector3d(0, 90, 0) },
                    { axis: "y", color: "#7be37b", turn: Qt.vector3d(90, 0, 0) },
                    { axis: "view", color: "#f4f8fb" }
                ]
                delegate: Node {
                    id: ring
                    required property var modelData
                    visible: root.gizmoMode === "rotate"
                    readonly property real radius: root.gizmoLength * (modelData.axis === "view" ? 1.15 : 0.9)
                    // The view ring always faces the camera.
                    rotation: modelData.axis === "view" ? camera.sceneRotation : Quaternion.fromEulerAngles(modelData.turn)
                    Repeater3D {
                        model: 32
                        delegate: Model {
                            required property int index
                            readonly property real angle: index * Math.PI * 2 / 32
                            objectName: "gizmo-rotate-" + ring.modelData.axis + "-" + index
                            source: "#Cube"
                            pickable: true
                            position: Qt.vector3d(ring.radius * Math.cos(angle), ring.radius * Math.sin(angle), 0)
                            eulerRotation: Qt.vector3d(0, 0, angle * 180 / Math.PI + 90)
                            scale: Qt.vector3d(ring.radius * 2 * Math.PI / 32 / 100 * 0.9,
                                               root.gizmoLength * 0.0005, root.gizmoLength * 0.0005)
                            materials: PrincipledMaterial {
                                lighting: PrincipledMaterial.NoLighting
                                baseColor: ring.modelData.color
                            }
                        }
                    }
                }
            }
        }
        // Lights stay in world space; only the platform and its icons move.
        DirectionalLight {
            id: keyLight
            objectName: "mesh-key-light"
            eulerRotation: Qt.vector3d(-35, -35, 0)
            brightness: root.bounded("keyLightBrightness", 1, 0, 4)
            ambientColor: "#202630"
        }
        DirectionalLight {
            objectName: "mesh-fill-light"
            eulerRotation: Qt.vector3d(25, 140, 0)
            brightness: root.bounded("fillLightBrightness", 0.4, 0, 2)
            color: "#78c8ff"
        }
        // The key light's twin from behind: a panel turned past its edge shows
        // its underside lit as its face is. It only reaches surfaces facing
        // away from the front, so the face keeps its look.
        DirectionalLight {
            objectName: "mesh-back-light"
            eulerRotation: Qt.vector3d(-35, 145, 0)
            brightness: root.bounded("keyLightBrightness", 1, 0, 4) * 0.85
            ambientColor: "#000000"
        }
        // The shared geometry is retained even with no entries. Its readiness
        // participates in the whole scene's safe fallback decision.
        IconStyle3D {
            id: iconResource
            meshData: (root.sceneResources || ({})).iconMesh || null
            materialData: (root.sceneResources || ({})).material || ({})
            visible: false
        }
    }
}
