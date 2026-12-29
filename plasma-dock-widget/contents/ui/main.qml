import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls as QQC2
import ArchDock.Rendering 1.0
import ArchDock.Integration 1.0
import ArchDock.Input 1.0
import org.kde.plasma.plasmoid
import org.kde.plasma.core as PlasmaCore
import org.kde.kirigami as Kirigami
import org.kde.plasma.workspace.dbus as PlasmaDBus
import org.kde.plasma.plasma5support as P5Support
import "FreeEntryPolicy.js" as FreeEntryPolicy
import "DockWindowPolicy.js" as DockWindowPolicy
import "SceneDefinition.js" as SceneDefinition

// The Arch Dock Plasma applet. One applet hosts one panel: a native edge
// panel inside a Plasma panel, or a free panel on the desktop. It fetches its
// panel's configuration and entries from the backend over D-Bus, draws them
// with the shared PanelScene, and does what only the host can: pointer,
// wheel and drag-and-drop input, folder popups and window previews, opening,
// collapsing and concealing the panel, and native placement.
PlasmoidItem {
    id: root

    DropBackend { id: dropBackend }
    ClickToken { id: clickToken }

    // Start on an Arch Dock that does not answer: a stop asked for earlier
    // (Quit, or an older Arch Dock stopped for its update) ends with the
    // click, and the panel asks again; the session bus then starts Arch
    // Dock as usual, outside Plasma.
    P5Support.DataSource {
        id: resumeCommand
        engine: "executable"
        onNewData: function(source) {
            disconnectSource(source)
            root.refresh()
        }
    }

    // Plasma tells a widget when its owner removes it, or the Plasma panel it
    // sits in, and again if the removal is undone. Arch Dock removes the
    // panel entirely once Plasma has deleted it, keeping its settings to
    // bring back; a profile keeps its own copy. The widget names itself, so
    // that a stray second copy of a panel going away is not taken for the
    // panel's own widget.
    function reportRemoval(removing) {
        if (panelId.length > 0)
            callDock("panelRemovalReported", [panelId, removing, Number(Plasmoid.id)]);
    }
    Connections {
        target: Plasmoid
        function onDestroyedChanged(destroyed) { root.reportRemoval(destroyed) }
    }
    Connections {
        target: root.freeSurface ? null : Plasmoid.containment
        ignoreUnknownSignals: true
        function onDestroyedChanged(destroyed) { root.reportRemoval(destroyed) }
    }

    readonly property bool renderingModuleReady: RenderingModuleProbe.ready
    readonly property string panelId: Plasmoid.configuration.panelId || ""
    // In an Arch Dock bar, how far the bar reaches before and after this
    // dock along it and how deep it is, set by the bar: the dock draws the
    // bar's look over all of it, a panel its icons and the bar's other
    // widgets stand inside.
    property real barSurfaceBefore: 0
    property real barSurfaceAfter: 0
    property real barSurfaceThickness: 0
    readonly property bool drawsBarSurface: barSurfaceThickness > 0
    // Read by the bar: where its widgets stand inside the panel drawn along
    // it, and the room this dock keeps where it stands at the bar's end.
    readonly property Item barScene: drawsBarSurface && activeDockRepresentation
        ? activeDockRepresentation.scene || null : null
    readonly property var barWidgetRoom: barScene ? barScene.barWidgetRoom
        : ({ start: 0, end: 0, sideStart: 0, sideEnd: 0 })
    readonly property var barDockRoom: barScene ? barScene.barDockRoom : ({ start: 0, end: 0 })
    readonly property var barEndCaps: barScene ? barScene.barEndCaps : ({ start: 0, end: 0 })
    readonly property real barSurfaceLightness: barScene ? barScene.surfaceLightness : -1
    // Read by the bar: the glass its widgets stand on ("off", "together" or
    // "each"), the room in it before and after them, and whether their letters
    // are "light" or "dark" on it. Set by the bar: where each bubble lies.
    readonly property string barGlass: barScene ? barScene.barGlass : "off"
    readonly property real barGlassRoom: barScene ? barScene.barGlassRoom : 0
    readonly property string barGlassInk: barScene ? barScene.barGlassInk : ""
    readonly property real barGlassCorner: barScene ? barScene.barGlassCorner : 0
    // Set by the bar: where the bubbles of glass are.
    property var barGlassPlaces: []
    // Set by the bar: whether it holds a clock, a tray or any other widget that
    // stands inside its look. Read by it: how deep it has to be for them to (0:
    // as deep as it was set).
    property bool barHasWidgets: false
    // Set by the bar: whether it holds anything else at all, a launcher or a
    // spacer too.
    property bool barHasOthers: false
    readonly property real barThicknessWanted: barScene ? barScene.barThicknessWanted : 0
    // How many times as wide as usual its look is made.
    readonly property real barBodyWidth: barScene ? barScene.barBodyWidth : 1
    // Read by the bar: how its widgets' letters and symbols are drawn, and on
    // what they stand.
    readonly property var barSymbols: barScene ? barScene.barSymbols : null
    readonly property var barSymbolGround: barScene ? barScene.barSymbolGround : null
    // Read by the bar: the groups of this dock's icons it lays out among its
    // widgets, and the gap between icons. Set by the bar: where along it
    // each group's first icon stands, by group id.
    readonly property var barGroups: barScene ? barScene.barGroups : []
    readonly property var barSegments: barScene ? barScene.barSegments : []
    readonly property string barRowSegment: barScene ? barScene.barRowSegment : ""
    readonly property real barIconGap: barScene ? Number(barScene.layoutGeometry.spacing || 0) : 0
    // How far the first icon stands inside the scene: the room a group first
    // along the bar keeps before it, so that the scene starts at the bar's
    // start and the look's end lands on the bar's end, not past it.
    readonly property real barGroupLead: barScene ? Number(barScene.barGroupsStart || 0) : 0
    property var barGroupPlaces: ({})
    // Set by the bar: the parts its groups of icons have where widgets stand
    // between them (PanelScene). Told to it when one was dragged: which icon
    // each part now starts with, of those that change ({ <part>: <icon>, "" for
    // none }), whether that one's place among the icons changes too, and which
    // icon it then stands before ("" for the last place).
    property var barCuts: []
    // Set by the bar: how much smaller than set the icons are drawn, for all
    // that stands on the bar to have room on its edge.
    property real barLengthFit: 1
    signal barPartsStart(var heads, bool ordered, string before)
    function moveAmongParts(movedId, targetId, beforeId) {
        const heads = FreeEntryPolicy.partHeads(barGroups, movedId, targetId, beforeId)
        if (beforeId !== null || Object.keys(heads).length > 0)
            barPartsStart(heads, beforeId !== null, beforeId || "")
    }
    // Read by the bar: where a blade of light's hilt lies along it ([from, to],
    // null for none), which its icons start after when it is at the bar's
    // start and on which its widgets stand light, the hilt being dark metal.
    readonly property var barHiltSpan: barScene ? barScene.barHiltSpan : null
    // The same of the look's other end, where that has one of the two there.
    readonly property var barHiltEndSpan: barScene ? barScene.barHiltEndSpan : null
    // Read by the bar: where its application launcher and its power widget's
    // button stand as pieces of that hilt, or as parts of any other decoration
    // ({ places, size } along it, null for neither).
    readonly property var barLauncherPlace: barScene ? barScene.barLauncherPlace : null
    readonly property var barRowLook: barScene ? barScene.barRowLook : null
    // Read by the bar: whether it runs from its end back to its start, as its
    // hilt is there.
    readonly property bool barRunsBack: barScene ? barScene.runsBack === true : false
    // Read by the bar: whether the hilt can be slid along it by hand now; it
    // is held, slid `by` so far along the bar in all, and let go.
    readonly property bool barHiltSlides: barScene ? barScene.hiltSlides : false
    function holdBarHilt(atEnd) { if (barScene) barScene.holdHilt(atEnd) }
    function slideBarHilt(by) { if (barScene) barScene.slideHilt(by, barScene.barLength) }
    function dropBarHilt() { if (barScene) barScene.dropHilt() }
    // Its launcher and its power button, one at each end, each to the other's.
    function changeBarEnds() { if (barScene) barScene.changeEnds() }
    // Read by the bar: where the widget standing there along it is, as a blade
    // of light carries it: { shift, scale, seen }.
    function barRide(from, length, icon) {
        return barScene ? barScene.barRide(from, length, icon) : ({ shift: 0, scale: 1, seen: 1, over: false, cut: null, tuck: 0 })
    }
    // Set by the bar: where each of its widgets stands, and the icon of each
    // that shows only its icon, as Plasma's launchers do. This dock draws
    // those icons as its own, where the widgets stand (read by the bar).
    property var barWidgetPlaces: []
    // And how its launcher and its power button move on the panel's look, and
    // which of them the pointer is on, and which is pressed (PanelScene).
    property var barButtonMotion: null
    property int barButtonPointed: -1
    property int barButtonPressed: -1
    // The buttons that come out of one of them now, and which that is.
    property var barButtonsOut: null
    property int barButtonOpened: -1
    readonly property bool barDrawsWidgetIcons: barScene !== null
    readonly property var barWidgetIcons: barDrawsWidgetIcons
        ? (barWidgetPlaces || []).filter(function(place) { return String(place.icon || "").length > 0 }) : []
    // As 3D icons where the dock's icons are 3D (Icons > 3D), each in a small
    // 3D view of its own as on a flat panel: on a 3D bar the widgets stand
    // beside its platform.
    readonly property bool barWidgetIconSolid: barScene !== null && barScene.iconSolidValue("iconSolid", false) === true
    // How far the scene moves from the middle of its place in a bar: so that
    // its first group of icons starts where the bar put that group, or, until
    // the bar says, at the start of the place. `lead` is where that group
    // starts inside the scene.
    function barSceneOffset(room, own, lead) {
        let first = Infinity
        for (const group of barGroups) {
            const place = Number((barGroupPlaces || ({}))[group.id])
            if (isFinite(place) && place < first)
                first = place
        }
        if (!isFinite(first))
            return -(room - own) / 2
        // Never before the start of the place: the look's end would reach
        // past the bar and be cut.
        return Math.max(0, first - lead) - (room - own) / 2
    }
    readonly property string configuredPanelType: Plasmoid.configuration.panelType || "hybrid"
    readonly property bool bootstrapPending: panelId.length === 0
        && Boolean(Plasmoid.configuration.bootstrapFreeDock)
    readonly property bool freeSurface: panelId.startsWith("free-") || bootstrapPending
    // A free host's applet stores panelType=empty as an ownership marker, so
    // its content type comes from the panel record the backend publishes.
    // Native applets keep their own configured type.
    readonly property string panelType: freeSurface
        ? String(configuration.type || "empty")
        : ["empty", "launcher", "tasks", "hybrid"].includes(configuredPanelType)
            ? configuredPanelType : "hybrid"
    // A free panel, or an Empty one along an edge, holds the folders, files
    // and applications added to it alone; the other edge panels share their
    // launchers.
    readonly property bool ownsEntries: freeSurface || panelType === "empty"
    readonly property bool vertical: Plasmoid.formFactor === PlasmaCore.Types.Vertical
    readonly property bool plasmaEditMode: {
        const containment = Plasmoid.containment;
        return containment && containment.corona ? containment.corona.editMode : false;
    }
    // Plasma's edit mode or this panel's own Plasma settings: reported to the
    // backend as the edit guard, which leaves the panel to Plasma meanwhile.
    readonly property bool plasmaEditing: DockWindowPolicy.plasmaEditing(plasmaEditMode,
        plasmaPanel !== null && plasmaPanel.userConfiguring === true)
    readonly property real iconSize: Number(configuration.iconSize || 52)
    // How large the place of an icon is, as LayoutEngine.metrics makes it: a free
    // panel's by its layout's scale.
    readonly property real baseCellSize: LayoutEngine.edgeCellSize(iconSize)
        * (freeSurface ? Math.max(16, iconSize * Number(configuration.layoutScale || 1)) / iconSize : 1)
    // Icons on stands, floating as holograms, or grown, swollen and hopping
    // past their panel reach past it, which would cut them. A Plasma edge
    // panel always shown draws its dock in Arch Dock's own window over the
    // panel (OverflowHost); one that hides at times, or is switched off
    // (Panels > Behavior > Visible), draws it in itself, so that Plasma can
    // hide it (DockWindowPolicy.js), and holds its icons whole there. An Arch
    // Dock bar never uses that window: its own window reaches past the bar
    // (barReach), as deep as the dock needs. That the dock stands in a
    // Plasma panel is known from its first frame.
    readonly property bool standsOrHolograms: String(configuration.pedestalShape || "none") !== "none"
        || configuration.hologramIcons === true
    // Settings Arch Dock has sent, not the built-in ones the widget starts
    // with: growth counts only from those, as stands arrive.
    readonly property bool settingsAnswered: configuration.builtInDefaults !== true
    // The edge Plasma holds the panel at: one moved in Plasma's own edit
    // mode stands elsewhere than Arch Dock put it.
    readonly property string plasmaEdge: Plasmoid.location === PlasmaCore.Types.TopEdge ? "top"
        : Plasmoid.location === PlasmaCore.Types.LeftEdge ? "left"
        : Plasmoid.location === PlasmaCore.Types.RightEdge ? "right"
        : Plasmoid.location === PlasmaCore.Types.BottomEdge ? "bottom" : ""
    // The edge the dock is drawn for, its stands and decorations facing away
    // from it, and the one Arch Dock's window over the panel lies along:
    // where Plasma holds the panel, which is the edge the panel's settings
    // say except while a move made in Plasma's own edit mode waits to be
    // followed.
    readonly property string drawnEdge: plasmaPanel !== null && plasmaEdge !== "" ? plasmaEdge
        : String(configuration.edge || "bottom")
    // How much farther the chosen animation makes an icon reach (1: not at
    // all): its swell, and its turn of a square tile's corners.
    readonly property real motionScaleHeadroom: configuration.reducedMotion ? 1
        : MotionChannels.maximumScale(activeAnimationProfiles, Number(configuration.animationIntensity || 1))
          * MotionChannels.maximumTurnReach(activeAnimationProfiles, Number(configuration.animationIntensity || 1))
    // The thickness the window rule reads, held while Plasma's edit mode
    // drags it, so the dock does not move between windows at every step.
    readonly property real edgeThickness: drawsBarSurface ? barSurfaceThickness : panelCrossSize
    property real gateThickness: 0
    Binding on gateThickness {
        when: !root.plasmaEditMode
        value: root.edgeThickness
        restoreMode: Binding.RestoreNone
    }
    // Whether grown icons and a glow may be drawn past the panel: once Arch
    // Dock has answered, on a bar, or on a Plasma panel standing where Arch
    // Dock put it and wearing a look fitted to it (baked artwork keeps them
    // inside the panel, as it is not fitted to one).
    readonly property bool pastPanelAllowed: settingsAnswered && !freeSurface
        && (drawsBarSurface || (plasmaPanel !== null && effectiveRendererTier !== "baked2.5d"
                                && plasmaEdge === String(configuration.edge || "bottom")))
    // How far an icon's tile reaches from its middle at rest, the widest of
    // the dock's (a round or hexagonal tile reaches past its cell): read live
    // here, and used as taken on the next event after it changes. Whether the
    // icons reach past the panel decides their room, which their tiles read,
    // so reading it at once could chase itself.
    property real tileReach: 0
    onTileReachNowChanged: Qt.callLater(takeTileReach)
    function takeTileReach() { tileReach = tileReachNow }
    readonly property real tileReachNow: {
        let widest = 0
        const scene = activeDockRepresentation ? activeDockRepresentation.scene : null
        for (let index = 0; scene && index < scene.entryCount; ++index) {
            const item = scene.entryItemAt(index)
            const entry = item ? item.delegateItem : null
            if (entry)
                widest = Math.max(widest, Number(entry.restReach) || 0)
        }
        return widest
    }
    // Icons grown, swollen or hopping past the panel.
    readonly property bool growthReachesPast: pastPanelAllowed
        && DockWindowPolicy.iconReachPast(gateThickness, Math.max(baseCellSize, 2 * tileReach),
               configuration.magnificationEnabled ? magnification : 1, motionScaleHeadroom, motionHeadroom) > 0.5
    // The panel's own glow, or its holographic panel's, drawn round it.
    readonly property bool panelGlowsPast: pastPanelAllowed && activeDockRepresentation !== null
        && activeDockRepresentation.glowsPast === true
    // A bar's buttons hanging past it on their shoots.
    readonly property bool buttonsReachPast: drawsBarSurface && barScene !== null && Number(barScene.barButtonsPast) > 0
    readonly property bool reachesPastPanel: standsOrHolograms || growthReachesPast || panelGlowsPast || buttonsReachPast
    readonly property bool dockReachesPastPanel: DockWindowPolicy.overlayWanted(
        plasmaPanel !== null, reachesPastPanel, configuration.visibilityMode, configuration.visible)
    // Where no window reaches past an edge panel (a Plasma panel that draws
    // its dock in itself, or a bar whose dock stays inside it), its icons
    // grow and hop only as far as the panel holds them whole.
    readonly property bool growthKeptInPanel: !freeSurface
        && (plasmaPanel !== null ? !dockReachesPastPanel : drawsBarSurface && !reachesPastPanel)
    // Read by the bar: how far past its inner side this dock reaches, and
    // where its icons show there, in the dock's own coordinates.
    readonly property real barReach: DockWindowPolicy.barReachWanted(drawsBarSurface, reachesPastPanel)
        && activeDockRepresentation ? Math.max(0, Math.ceil(activeDockRepresentation.reachPast || 0)) : 0
    // How far its glow reaches the other way, toward the screen's edge.
    readonly property real barEdgeReach: barReach > 0
        ? Math.ceil(activeDockRepresentation.glowPastEdgeSide || 0) : 0
    // And past the bar's ends.
    readonly property real barEndReach: barReach > 0
        ? Math.ceil(activeDockRepresentation.glowPastEnds || 0) : 0
    readonly property var barShownRects: barReach > 0 ? activeDockRepresentation.shownPast || [] : []
    // How thick the edge panel is across its edge: the widget's own size
    // there, which Plasma gives it.
    readonly property real panelCrossSize: activeDockRepresentation
        ? (vertical ? activeDockRepresentation.width : activeDockRepresentation.height) : 0
    // The margins Plasma keeps round the dock there, and how thick the dock
    // is in a panel of the thickness set: a decoration that rises past its
    // band, or a skin round icons too large for it, makes the panel thicker
    // than that.
    readonly property real plasmaMargin: plasmaPanel !== null && nativeHostWindow
        ? DockWindowPolicy.plasmaMargin(Number(nativeHostWindow.thickness) || 0, panelCrossSize) : 0
    readonly property real setCrossSize: plasmaPanel === null || !settingsAnswered ? 0
        : Math.max(0, Number(vertical ? configuration.width : configuration.height) - plasmaMargin || 0)
    // How thick the band the icons stand on is: the panel, but for what a
    // decoration or a skin makes it thicker by.
    readonly property real bandCrossSize: setCrossSize > 0 && activeDockRepresentation
        && activeDockRepresentation.scene.thicknessWanted > 0 ? Math.min(panelCrossSize, setCrossSize) : panelCrossSize
    // How far the row stands from the panel's middle, across it.
    readonly property real rowShiftAcross: activeDockRepresentation
        ? Math.abs(activeDockRepresentation.scene.rowShift.x + activeDockRepresentation.scene.rowShift.y) : 0
    readonly property real magnification: Number(configuration.magnification || 1.65)
    readonly property real panelOpacity: configuration.opacity === undefined
        ? 0.9 : Number(configuration.opacity)
    readonly property int motionDuration: configuration.reducedMotion
        ? 0 : Math.max(80, Math.min(1200,
            Number(configuration.animationDuration || 170)
            / Math.max(0.2, Number(configuration.animationSpeed || 1))))
    readonly property var capabilityResolution:
        configuration.capabilityResolution || ({})
    // The validated profile selected for this panel, plus the catalog used to
    // resolve reduced-motion substitutes.
    readonly property var activeAnimationProfiles: {
        const profile = root.configuration.animationProfile
        // Idle rotate is a 3D panel's turn of each icon over its stand; a
        // flat panel does not spin its icons flat.
        if (profile && profile.id === "idle-rotate" && root.effectiveRendererTier !== "true3d")
            return []
        return profile && profile.id ? [profile] : []
    }
    readonly property var animationCatalogMap: {
        const result = ({})
        const list = root.configuration.animationProfiles || []
        for (let index = 0; index < list.length; ++index) {
            const profile = list[index]
            if (profile && profile.id)
                result[profile.id] = profile
        }
        return result
    }
    // Profile timings are declared against a 170 ms baseline, so passing the
    // ratio keeps the user's animation-duration setting authoritative.
    readonly property real motionSpeedScale: configuration.reducedMotion
        ? 1 : MotionChannels.profileSpeed(configuration.animationDuration, configuration.animationSpeed)
    readonly property string effectiveRendererTier:
        String(configuration.effectiveRendererTier || "")
    readonly property bool sceneInputEnabled: freeSurface
        ? FreeEntryPolicy.interactionEnabled(plasmaEditMode)
        : dockService.registered && (!plasmaEditMode || reordersInEditMode)
    // Headroom the panel must reserve so an effect is not clipped by the host
    // it lives in: magnification growth plus the furthest the bound profile can
    // actually travel. Reduced motion holds still, so it reserves nothing.
    readonly property real motionHeadroom: configuration.reducedMotion
        ? 0
        : baseCellSize * MotionChannels.maximumDisplacement(
            activeAnimationProfiles,
            Number(configuration.animationIntensity || 1))
    readonly property real nativeScenePadding: Kirigami.Units.largeSpacing
        + (configuration.magnificationEnabled
            ? baseCellSize * Math.max(0, magnification - 1) : 0)
        + motionHeadroom
    readonly property var scenePanelDefinition: buildScenePanelDefinition()
    // The stands under an opened folder's items: the panel's pedestal
    // settings, their shape chosen on the Pedestals page ("same" keeps the
    // panel's own shape); with "Own settings" on, the folder items' own
    // size, thickness, lift, material, texture, colour, opacity, glow and
    // motion.
    readonly property var folderPedestalSettings: {
        const source = configuration || ({})
        const settings = {}
        const keys = ["Size", "Thickness", "Lift", "ViewAngle", "Material", "Texture", "Picture",
                      "PictureDepth", "PictureRise", "PictureDirection", "PictureLevel", "PictureContrast",
                      "PictureSmoothing", "Color", "Opacity",
                      "Glow", "GlowReach", "Animation", "AnimationSpeed"]
        for (const key of ["pedestalShape"].concat(keys.map(name => "pedestal" + name)))
            if (source[key] !== undefined) settings[key] = source[key]
        // The glow's colour and the look's palette and background have no
        // folder settings of their own, so stands with "Own settings" on keep
        // their look's.
        if (source.folderPedestalOwnStyle !== true)
            for (const key of ["pedestalGlowColor", "pedestalLookColour", "pedestalLookBackground"])
                if (source[key] !== undefined) settings[key] = source[key]
        // The panel's picture, palette and background, worn by stands in the
        // panel's look.
        for (const key of ["panelPicture", "panelLookColour", "panelLookBackground"])
            if (source[key] !== undefined) settings[key] = source[key]
        const folderShape = String(source.folderPedestalShape || "same").toLowerCase()
        if (folderShape !== "same") settings.pedestalShape = folderShape
        if (source.folderPedestalOwnStyle === true)
            for (const name of keys)
                if (source["folderPedestal" + name] !== undefined)
                    settings["pedestal" + name] = source["folderPedestal" + name]
        // An opened folder is no panel: its items face the viewer, their
        // stands level, seen View angle degrees from above.
        settings.pedestalFacing = "viewer"
        return settings
    }
    // The folder's stands as drawn: on a panel drawn in 3D they are seen
    // `angle` degrees from above, the way the panel's own stands are
    // (PanelScene.standSeenAngle), so the two match; NaN keeps View angle.
    function folderStandsSeenAt(angle) {
        if (!Number.isFinite(angle)) return folderPedestalSettings
        return Object.assign({}, folderPedestalSettings, { pedestalSeenAngle: angle })
    }
    // The runtime state the scene draws from. Before this, the
    // presentation controller existed but nothing read it, so the live surface
    // was permanently "open" however the panel was configured. These three
    // fields are the wiring: one state machine, one surface.
    readonly property var sceneRuntimeState: ({
        hovered: hoveredIndex >= 0 || panelPointerInside,
        hoveredEntry: hoveredIndex,
        editMode: plasmaEditMode,
        dragInProgress: entryDragActive || panelDropActive,
        popupOpen: presentationController.popupOpen || presentationController.windowPreviewOpen,
        // A hover preview gives way to the wheel; a folder or menu does not.
        modalPopupOpen: menuOpen,
        rendererFallback: "",
        presentationState: presentationController.surfaceState,
        transitionState: presentationController.transitionState,
        presentationProgress: presentationController.progress,
        hostPhase: presentationController.hostPhase
    })

    // How the panel is asked to open. "manual" leaves it to an explicit
    // request, which is what a panel driven only by its host wants.
    readonly property string presentationTrigger: {
        const value = String(configuration.presentationTrigger || "hover")
        return ["hover", "click", "edge", "manual"].includes(value)
            ? value : "hover"
    }
    readonly property bool opensOnHover:
        presentationTrigger === "hover" || presentationTrigger === "edge"
    readonly property bool opensOnClick: presentationTrigger === "click"
    readonly property var sceneHostCapabilities:
        capabilityResolution && typeof capabilityResolution === "object"
            && Object.keys(capabilityResolution).length > 0
        ? capabilityResolution : ({
            available: dockService.registered,
            renderer: {
                effectiveTier: effectiveRendererTier || "procedural2d",
                fallbackApplied: false
            }
        })

    property var entries: []
    // Whether the icons shown are Arch Dock's answer: not before its first,
    // nor while its service is away (they are then cleared).
    property bool entriesAnswered: false
    readonly property bool contentUpdatesVisible: presentationController.hostPhase !== "concealed"
        && presentationController.surfaceState !== "collapsed"
    onContentUpdatesVisibleChanged: {
        if (contentUpdatesVisible) refreshEntries();
    }
    property var nativeHostState: ({})
    readonly property var nativeHostWindow: activeDockRepresentation
        ? activeDockRepresentation.Window.window : null
    // Where the panel's window is, how long the dock asks to be along the
    // panel (lengthAsked, for a panel set to a length) and how long it is:
    // Arch Dock gives a panel set to a length the room its icons need along
    // its edge from these. And how thick the decoration or skin it wears
    // needs the panel to be (DockWindowPolicy.thicknessAsked), and what it
    // wears, as Arch Dock's settings told it. `appletId`: reportedAs.
    readonly property var nativeHostBounds: nativeHostWindow ? ({
        x: nativeHostWindow.x, y: nativeHostWindow.y,
        width: nativeHostWindow.width, height: nativeHostWindow.height,
        natural: Math.max(0, Number(activeDockRepresentation.lengthAsked) || 0),
        slot: vertical ? activeDockRepresentation.height : activeDockRepresentation.width,
        thick: DockWindowPolicy.thicknessAsked(settingsAnswered, activeDockRepresentation.scene.thicknessWanted,
                                               plasmaMargin),
        wearing: String(configuration.wornLook || ""),
        appletId: reportedAs
    }) : ({})
    // Which widget tells: the dock in a copy of the panel (Plasma's Clone
    // Panel) names the same panel. A bar's own dock is no widget of Plasma's.
    readonly property int reportedAs: drawsBarSurface ? -1 : Number(Plasmoid.id)
    onNativeHostBoundsChanged: refreshNativeHostState()
    // How far along its edge the panel's window stands from where Qt has it:
    // KWin centres a side panel in the room the panels on the other edges
    // leave, which Plasma's window is not told. The see-through window the
    // dock is drawn in goes by it (OverflowHost). Read anew on another edge
    // or screen.
    property real nativeAlongShift: 0
    readonly property string nativePlace: [panelId, drawnEdge, activeDockRepresentation
        ? String(activeDockRepresentation.Screen.name || "") : ""].join("|")
    onNativePlaceChanged: nativeAlongShift = 0

    function refreshNativeHostState() {
        if (freeSurface || panelId.length === 0 || !nativeHostWindow || !dockService.registered) {
            nativeHostState = ({});
            return;
        }
        const requestedPanel = panelId;
        const asked = nativeHostBounds;
        const place = nativePlace;
        callDock("nativePanelHostState", [requestedPanel, asked], function(reply) {
            if (root.panelId === requestedPanel)
                root.nativeHostState = normalizeReply(reply) || ({});
            if (root.nativePlace === place)
                root.nativeAlongShift = DockWindowPolicy.alongShift(root.nativeHostState, asked,
                                                                    root.drawnEdge, root.nativeAlongShift);
        }, function() { root.nativeHostState = ({}); });
    }

    function invalidateContentFeedback() {
        entries = entries.map(function(source) {
            const entry = Object.assign({}, source);
            entry.badgeText = ""; entry.progress = -1; entry.urgent = false;
            entry.temporaryStatus = ""; entry.overlayAvailable = false;
            if (entry.isStatus) {
                entry.statusAvailable = false;
                entry.statusText = qsTr("Unavailable");
            }
            return entry;
        });
    }

    // Plasma's item for the panel holding this widget, which opens the
    // widget's own menu (ContainmentItem.openContextMenu).
    function plasmaContainmentItem() {
        for (let item = root.parent; item; item = item.parent) {
            if (typeof item.openContextMenu === "function")
                return item
        }
        return null
    }

    // The panel's settings as Arch Dock sends them, each telling of its own
    // change, so a new icon size works out again only what the size decides.
    // Until Arch Dock answers, the built-in settings the widget starts with.
    // The record is asked for its source first: while the widget is being
    // made, that is what hands it those.
    readonly property QtObject configuration: { configurationRecord.source; return configurationRecord.values }
    SettingsRecord {
        id: configurationRecord
        source: ({
            builtInDefaults: true,
            iconSize: 52,
            spacing: 8,
            opacity: 0.9,
            color: "",
            iconShape: "rounded",
            appearance: "glass",
            themeAsset: "",
            themeFit: "cover",
            themeStatus: "",
            iconStyleDefinition: ({}),
            iconAnimation: "scale",
            animationTrigger: "hover",
            animationSpeed: 1,
            animationIntensity: 1,
            acceptDrops: true,
            magnification: 1.65,
            magnificationEnabled: true,
            magnificationRadius: 1.0,
            magnificationFalloff: "linear",
            showReflections: false,
            showIndicators: true,
            showTooltips: true,
            animationDuration: 170,
            reducedMotion: false,
            animationProfile: ({}),
            animationProfiles: []
        })
    }
    property int hoveredIndex: -1
    property bool requestFailed: false
    property bool bootstrapRequested: false

    // Interaction guards collected from the whole panel. Per-entry guards are
    // reported by the delegates, keyed by entry so two open menus cannot
    // cancel each other out; panel-wide guards come from the representation.
    property var entryGuardFlags: ({})
    // The pointer on the dock itself, between it and the screen's edge in a
    // floating Plasma panel, or anywhere on the Arch Dock bar it fills.
    property bool dockPointerInside: false
    property bool edgeGapPointerInside: false
    readonly property bool panelPointerInside: dockPointerInside || edgeGapPointerInside
        || (drawsBarSurface && barPointerInside)
    // Set by the bar: the pointer is on it, one of its widgets is open, or is
    // being moved along it.
    property bool barPointerInside: false
    property bool barWidgetOpen: false
    // Set by the bar: the window of its buttons' colours is open. That keeps
    // the bar open too, but it is no menu: the dock moves on under the pointer,
    // and nothing done in Panel Studio has to wait for it.
    property bool barSettingsOpen: false
    readonly property bool menuOpen: entryMenuOpen || (drawsBarSurface && barWidgetOpen && !barSettingsOpen)
    property bool barWidgetMoving: false
    // Read by the bar: the pointer opens this dock where it touches the bar.
    readonly property bool barOpensToPointer: drawsBarSurface && opensOnHover
        && String(configuration.presentationMode || "open") === "collapsed"
    // How long the pointer may be away before a panel that rests collapsed
    // closes, with no Closing delay set: crossing from the panel to a folder
    // it opened, or slipping off its rim for a moment, is not leaving it.
    readonly property int closeGrace: 300
    property bool panelKeyboardFocus: false
    property bool panelDropActive: false

    readonly property bool entryMenuOpen: guardActive("menu")
        || (activeDockRepresentation !== null && activeDockRepresentation.folderExpansionVisible)
    readonly property Item activeDockRepresentation: {
        if (fullRepresentationItem && fullRepresentationItem.visible)
            return fullRepresentationItem;
        if (compactRepresentationItem && compactRepresentationItem.visible)
            return compactRepresentationItem;
        // Retain an owner while concealed so it can report host visibility.
        return fullRepresentationItem || compactRepresentationItem;
    }
    readonly property bool entryPreviewOpen: activeDockRepresentation !== null
        && activeDockRepresentation.windowPreviewVisible === true
    readonly property bool entryDragActive: guardActive("drag")

    function setEntryGuard(index, name, active) {
        const key = String(name) + ":" + String(index);
        const source = entryGuardFlags || ({});
        if (Boolean(source[key]) === Boolean(active))
            return;
        const next = ({});
        for (const existing of Object.keys(source)) {
            if (existing !== key)
                next[existing] = source[existing];
        }
        if (active)
            next[key] = true;
        entryGuardFlags = next;
    }

    function guardActive(name) {
        const prefix = String(name) + ":";
        const source = entryGuardFlags || ({});
        for (const key of Object.keys(source)) {
            if (key.indexOf(prefix) === 0 && source[key])
                return true;
        }
        return false;
    }

    Plasmoid.title: qsTr("Arch Dock")
    Plasmoid.icon: "org.archdock.ArchDock"
    Plasmoid.backgroundHints: PlasmaCore.Types.NoBackground
    // A Plasma panel draws its theme's panel background behind its widgets.
    // The dock draws its panel's look itself, so while it stands in a Plasma
    // panel that background is turned off, and given back when the dock
    // leaves. Nothing is saved: Plasma's panel settings stay as they are.
    // A widget with no panel of Arch Dock's (added by hand from Plasma's
    // widget list) leaves the Plasma panel it stands in as it is.
    readonly property var plasmaPanel: !freeSurface && panelId.length > 0 && Plasmoid.containment
        && Plasmoid.containment.pluginName === "org.kde.panel" ? Plasmoid.containment : null
    // A Plasma panel set to a length (Fit content off) is the dock all along:
    // the dock fills it, its look runs the panel's length and its row is
    // centred there, instead of packing at the panel's start beside an
    // invisible rest. With Fit content on the panel is as long as the dock.
    readonly property bool fillsPlasmaPanel: plasmaPanel !== null && configuration.dynamic === false
    // Panel Studio's Length for that Plasma panel: "fit", "fill" or "fixed"
    // (Custom), "" outside one. Set to a length, the panel grows with its
    // icons where it has room (the dock's lengthAsked).
    readonly property string plasmaLengthChoice: DockWindowPolicy.plasmaLengthChoice(plasmaPanel !== null,
        configuration.dynamic, configuration.lengthMode)
    // While Panel Studio edits this panel a panel that hides stays shown, so
    // a change can be seen: Plasma keeps a hiding panel shown while one of its
    // widgets asks for attention. Nothing is saved; a switched-off panel stays
    // off.
    readonly property bool holdsPlasmaPanelShown: DockWindowPolicy.holdsPanelShown(plasmaPanel !== null,
        configuration.studioHoldsShown, configuration.visible, dockService.registered)
    property int heldPlasmoidStatus: -1
    onHoldsPlasmaPanelShownChanged: {
        if (holdsPlasmaPanelShown) {
            heldPlasmoidStatus = Plasmoid.status
            Plasmoid.status = PlasmaCore.Types.NeedsAttentionStatus
        } else if (heldPlasmoidStatus >= 0) {
            Plasmoid.status = heldPlasmoidStatus
            heldPlasmoidStatus = -1
        }
    }
    // Outside Plasma's edit mode a Plasma panel holding the dock takes no
    // drops itself: what the dock does not take (on Tasks, with Accept drops
    // off, while Arch Dock is stopped) became a Plasma launcher widget. The
    // panel's own switch is held while the dock stands there, never saved.
    readonly property bool holdsPlasmaPanelDrops: DockWindowPolicy.holdsPanelDropsOff(plasmaPanel !== null,
        plasmaEditing)
    property var heldDropSwitch: null
    function holdPlasmaPanelDrops() {
        const wanted = holdsPlasmaPanelDrops ? DockWindowPolicy.panelDropSwitch(root) : null
        const held = heldDropSwitch
        heldDropSwitch = wanted
        DockWindowPolicy.holdDropSwitch(held, wanted)
    }
    onHoldsPlasmaPanelDropsChanged: holdPlasmaPanelDrops()
    onParentChanged: Qt.callLater(followParent)
    function followParent() {
        holdPlasmaPanelDrops()
        desktopContainer = findDesktopContainer()
        // Dragged onto another screen, a free panel is in a container of that
        // screen's desktop: moved by its owner, and followed there.
        const dock = activeDockRepresentation
        if (dock && desktopContainer && dock.reportedArea !== null
                && dock.placedContainer !== desktopContainer) {
            dock.placedContainer = desktopContainer
            dock.placeChanged(true)
        }
    }
    // The desktop's own item, which fills the screen - but in Plasma's edit
    // mode, which draws the whole desktop smaller and further in. A place on
    // the desktop is taken from it then.
    function desktopInEditMode() {
        const container = plasmaEditMode ? findDesktopContainer() : null
        return container && container.layout ? container.layout.containmentItem || null : null
    }
    // The desktop's container holding this widget, null in a panel. (That it has
    // an edit frame of its own is asked here: the frame's setting read where it
    // is held would come round to itself.)
    property Item desktopContainer: null
    function findDesktopContainer() {
        let container = root.parent
        while (container && !(container.applet && container.layout && container.applet.plasmoid
               && container.applet.plasmoid.id === Plasmoid.id))
            container = container.parent
        return container && container.editModeCondition !== undefined ? container : null
    }
    DesktopFrameHold {
        target: root.desktopContainer
        plasmaEditMode: root.plasmaEditMode
    }
    Connections {
        target: root.heldDropSwitch
        ignoreUnknownSignals: true
        // Plasma's own task manager lets it go after its drags.
        function onAppletRequestsInhibitDnDChanged() {
            if (root.heldDropSwitch && root.heldDropSwitch.appletRequestsInhibitDnD !== true)
                root.heldDropSwitch.appletRequestsInhibitDnD = true
        }
    }
    property var heldPlasmaPanel: null
    property int heldPlasmaPanelHints: 0
    function holdPlasmaPanelBackground() {
        if (heldPlasmaPanel === plasmaPanel) return;
        releasePlasmaPanelBackground();
        if (!plasmaPanel) return;
        heldPlasmaPanel = plasmaPanel;
        heldPlasmaPanelHints = plasmaPanel.backgroundHints;
        plasmaPanel.backgroundHints = PlasmaCore.Types.NoBackground;
    }
    function releasePlasmaPanelBackground() {
        // Let go of the window's pointer area first: giving the background
        // back makes Plasma set its own pointer area, which must stay.
        const panel = heldPlasmaPanel;
        heldPlasmaPanel = null;
        if (panel) panel.backgroundHints = heldPlasmaPanelHints;
    }
    onPlasmaPanelChanged: holdPlasmaPanelBackground()
    // Plasma takes a panel window's pointer area from its background. With
    // no background it uses the window's size, read when it asks for a new
    // size, before the window has it, and never reads it again: a panel that
    // grows as its icons arrive would take the pointer only over the part it
    // had before. While the background is held off, the whole panel window
    // takes the pointer, set again after every real size change.
    WindowInputShape {
        window: root.heldPlasmaPanel ? root.Window.window : null
        // On letting go the whole-window area stays, which is what Plasma
        // itself sets for a panel with no background; Plasma replaces it at
        // its next measurement. A window with no area at all would put the
        // panel's popups at its corner.
        clearsWhenReleased: false
        rects: {
            const window = root.Window.window
            return window ? [Qt.rect(0, 0, window.width, window.height)] : []
        }
    }
    // One dock per widget. With switch sizes set, Plasma chooses the
    // representation by the widget's size, ignores this preference, and in
    // its compact mode builds the full representation as well, for the
    // expander popup: every free panel narrower than the switch width and
    // every thin edge panel then held two complete docks, two 3D scenes and
    // two sets of textures, one of them invisible. Without switch sizes the
    // preference decides, and the dock is built once.
    preferredRepresentation: fullRepresentation

    function callDock(methodName, parameters, onResolved, onRejected) {
        const message = new PlasmaDBus.dbusMessage({
            service: "org.archdock.ArchDock",
            path: "/Control",
            member: methodName
        });
        message.iface = "local.PanelWindow";
        message.arguments = parameters || [];
        // KDE's callback overload uses a single-shot connection: a finished
        // callback must not keep its reply and decoded values alive in a cycle.
        function completed(reply) {
            try {
                if (!root)
                    return;
                if (reply.isError) {
                    const error = {
                        name: reply.error.name,
                        message: reply.error.message
                    };
                    if (onRejected)
                        onRejected(error);
                    else
                        console.warn("Arch Dock D-Bus call failed:", methodName,
                                     error.name, error.message);
                    return;
                }
                if (onResolved) {
                    const value = JSON.parse(JSON.stringify(reply.value));
                    onResolved(value);
                }
            } finally {
                reply.destroy();
            }
        }
        PlasmaDBus.SessionBus.asyncCall(message, completed, completed);
    }

    function normalizeReply(reply) {
        if (Array.isArray(reply))
            return reply.map(normalizeReply);
        if (reply && typeof reply === "object") {
            const keys = Object.keys(reply);
            if (keys.length === 1 && keys[0] === "value")
                return normalizeReply(reply.value);
            const result = {};
            for (const key of keys)
                result[key] = normalizeReply(reply[key]);
            return result;
        }
        return reply;
    }

    // Asks for an answer written out as text (JSON), which is read many times
    // faster than the bus's own nested maps. Arch Dock tells every panel of
    // every change, so most answers say what the panel already shows: one that
    // is the same text as `held` comes back as undefined, unread. An Arch Dock
    // too old to write its answers out is asked for the maps.
    function callDockForText(methodName, parameters, held, onResolved, onRejected) {
        callDock(methodName + "Text", parameters, function(text) {
            const answer = String(normalizeReply(text));
            onResolved(answer === held ? undefined : JSON.parse(answer), answer);
        }, function(error) {
            if (String(error.name) === "org.freedesktop.DBus.Error.UnknownMethod")
                callDock(methodName, parameters, function(reply) { onResolved(normalizeReply(reply), ""); }, onRejected);
            else if (onRejected)
                onRejected(error);
            else
                console.warn("Arch Dock D-Bus call failed:", methodName, error.name, error.message);
        });
    }
    // As callDock, for what a click opens: the program's window may then come
    // to the front.
    function callDockToOpen(methodName, parameters, onResolved, onRejected) {
        clickToken.ask(root.Window.window, function(token) {
            if (token.length > 0)
                callDock("giveActivationToken", [token]);
            callDock(methodName, parameters, onResolved, onRejected);
        });
    }
    // The answers the panel shows, as they were sent; empty once the panel
    // has changed what it holds itself.
    property string configurationText: ""
    property string entriesText: ""
    onEntriesChanged: if (!takingEntries) entriesText = ""
    property bool takingEntries: false

    function buildScenePanelDefinition() {
        return SceneDefinition.build(configurationRecord.source, {
            freeSurface: freeSurface,
            vertical: vertical,
            screenEdge: drawnEdge,
            effectiveRendererTier: effectiveRendererTier,
            nativeScenePadding: nativeScenePadding,
            baseCellSize: baseCellSize
        });
    }

    function refreshConfiguration(onUpdated) {
        if (panelId.length === 0) {
            requestFailed = false;
            bootstrapFreeDock();
            return;
        }
        if (!dockService.registered) {
            requestFailed = false;
            return;
        }
        callDockForText("panelRendererConfiguration", [panelId], configurationText, function(value, text) {
            // A panel the backend no longer knows (just removed, its bar or
            // Plasma panel about to go) keeps the look it has until then.
            if (value !== undefined && !(value && typeof value === "object" && Object.keys(value).length > 0))
                return;
            if (value !== undefined) {
                configurationText = text;
                configurationRecord.source = value;
            }
            if (typeof onUpdated === "function") onUpdated();
        });
    }

    // Plasma 6's scripting geometry setter is a no-op. Restore only our own
    // desktop container, after the backend has removed its preview projection.
    property var pendingAuditionGeometry: null
    // A move the backend asked for is under way, and whether the panel then
    // keeps its distance from the other free panels (a change of place in
    // Panel Studio does; a profile or a preview keeps the place it gives).
    property bool commandedMove: false
    property bool commandedMoveKeepsApart: false
    Timer {
        id: auditionGeometryMove
        interval: 25
        onTriggered: {
            // The move ends with the panel's next report; one that changes
            // nothing would bring none of its own.
            if (root.activeDockRepresentation)
                root.activeDockRepresentation.reportSoon();
            const command = root.pendingAuditionGeometry;
            root.pendingAuditionGeometry = null;
            if (!command || String(Plasmoid.configuration.auditionRestoreGeometry || "") !== command.raw
                    || !root.freeSurface || root.panelId !== command.requested.panelId
                    || Plasmoid.configuration.ownerToken !== command.requested.ownerToken
                    || root.configuredPanelType !== "empty" || Plasmoid.configuration.bootstrapFreeDock)
                return;
            const container = command.container;
            if (!container || !container.applet || !container.applet.plasmoid || !container.layout
                    || container.applet.plasmoid.id !== Plasmoid.id)
                return;
            // Plasma's zero-interval size-hint timer can reposition a newly
            // resized container. Move after that queued resize has settled.
            // The place asked for is on the screen, as Plasma reports a
            // widget's place and Panel Studio shows it; Plasma's widget area
            // starts below a top panel and beside a side one, so the place
            // is taken from where the area itself lies on the screen. (Set
            // within the area as asked, the panel stood as much lower as the
            // top panel is high, and each place read back and set again moved
            // it lower once more. Taken from where it lies on its own desktop,
            // which fills the screen: Plasma's edit mode draws that smaller,
            // and another activity's waits beside the screen.) An older
            // Arch Dock's command gave its place in the widget area itself.
            const target = DockWindowPolicy.freeTarget(command.requested,
                container.layout.mapToItem(container.layout.containmentItem || null, 0, 0), command.requested.space);
            const position = container.applet.mapToItem(container.layout, 0, 0);
            container.x += target.x - position.x;
            container.y += target.y - position.y;
            container.layout.save();
        }
    }

    function restoreAuditionGeometry() {
        const raw = String(Plasmoid.configuration.auditionRestoreGeometry || "");
        if (!freeSurface || !panelId || !raw || raw.length > 4096) return;
        let requested;
        try { requested = JSON.parse(raw); } catch (error) { return; }
        if (requested.panelId !== panelId ||
            requested.ownerToken !== Plasmoid.configuration.ownerToken ||
            !requested.ownerToken || configuredPanelType !== "empty" ||
            Plasmoid.configuration.bootstrapFreeDock) return;
        for (const key of ["x", "y", "width", "height"])
            if (typeof requested[key] !== "number" || !isFinite(requested[key]) ||
                Math.abs(requested[key]) > 1000000 ||
                ((key === "width" || key === "height") && requested[key] <= 0)) return;
        refreshConfiguration(function() {
            Qt.callLater(function() {
                if (String(Plasmoid.configuration.auditionRestoreGeometry || "") !== raw) return;
                const container = root.findDesktopContainer();
                if (!container || typeof container.layout.save !== "function") return;
                // Plasma can reposition a managed container when its size
                // hints grow. Finish resizing before setting the requested
                // position, so that relayout cannot replace the move.
                root.commandedMove = true;
                root.commandedMoveKeepsApart = requested.keepApart === true;
                // A profile's place in 3D is no edit of Panel Studio's, open on it.
                if (requested.keepApart !== true && root.activeDockRepresentation)
                    root.activeDockRepresentation.placeBeforeEdit = root.activeDockRepresentation.placeInSpace();
                // Read in Plasma's edit mode, a size is as small as the desktop is drawn then.
                if (!root.plasmaEditMode) {
                    container.width = requested.width + container.leftPadding + container.rightPadding;
                    container.height = requested.height + container.topPadding + container.bottomPadding;
                }
                root.pendingAuditionGeometry = {raw: raw, requested: requested, container: container};
                auditionGeometryMove.restart();
            });
        });
    }

    Connections {
        target: Plasmoid.configuration
        function onAuditionRestoreGeometryChanged() { root.restoreAuditionGeometry(); }
    }

    function refreshEntries() {
        // Marked first, so that what the dock asks of its panel along the
        // edge is kept from the icons answered, not from none.
        if (panelId.length === 0) {
            entriesAnswered = false;
            entries = [];
            requestFailed = false;
            return;
        }
        if (!dockService.registered) {
            entriesAnswered = false;
            if (!ownsEntries)
                entries = [];
            else invalidateContentFeedback();
            requestFailed = false;
            return;
        }
        callDockForText("dockEntriesForPanel", [panelId, panelType], entriesText, function(value, text) {
            if (value !== undefined) {
                takingEntries = true;
                entries = Array.isArray(value) ? value : [];
                takingEntries = false;
                entriesText = text;
            }
            entriesAnswered = true;
            requestFailed = false;
        }, function() {
            if (!FreeEntryPolicy.keepEntriesOnServiceFailure(root.ownsEntries)) {
                entriesAnswered = false;
                entries = [];
            }
            else invalidateContentFeedback();
            requestFailed = true;
        });
    }

    function refresh() {
        refreshConfiguration();
        refreshEntries();
        refreshNativeHostState();
        coverAsked += 1;
    }

    function bootstrapFreeDock() {
        if (bootstrapRequested || panelId.length > 0 ||
            !Plasmoid.configuration.bootstrapFreeDock || !dockService.registered)
            return;
        const containment = Plasmoid.containment;
        const containmentId = containment ? Number(containment.id) : -1;
        const appletId = Number(Plasmoid.id);
        if (containmentId < 0 || appletId < 0) {
            requestFailed = true;
            return;
        }
        bootstrapRequested = true;
        callDock("adoptFreePanelApplet", [containmentId, appletId], function(reply) {
            const value = normalizeReply(reply);
            const transaction = Array.isArray(value) && value.length === 1
                ? value[0] : value;
            if (transaction && transaction.success === true
                    && String(transaction.panelId || "").length > 0) {
                Plasmoid.configuration.panelId = String(transaction.panelId);
                Plasmoid.configuration.bootstrapFreeDock = false;
                requestFailed = false;
                refresh();
            } else {
                bootstrapRequested = false;
                requestFailed = true;
            }
        }, function() {
            bootstrapRequested = false;
            requestFailed = true;
        });
    }

    function invokeEntry(methodName, appId, onOutcome) {
        if (methodName === "launchDockEntry") {
            // Launch the selected panel entry's desktop file, including a
            // pinned free entry with a separately identified running instance.
            callDockToOpen(methodName, [panelId, appId,
                typeof onOutcome === "string" ? onOutcome : ""], refresh);
            return;
        }
        if (methodName === "openDockEntryWith") {
            callDockToOpen(methodName, [panelId, appId], refresh);
            return;
        }
        if (methodName === "activateDockEntry") {
            activateEntry(appId, onOutcome);
            return;
        }
        if (ownsEntries) {
            // Pinning on a panel holding its own entries is panel-specific: an
            // owned entry is removed from this panel only, and a running-only
            // application is added to this panel as its desktop entry. The
            // shared pin list is never touched from such a panel.
            if (methodName === "togglePinnedDockEntry") {
                const ownedId = FreeEntryPolicy.panelEntryId(root.entries, appId);
                if (ownedId.length > 0)
                    callDock("removePanelEntry", [panelId, ownedId], changeAnswered);
                else
                    callDock("addPanelEntries", [panelId, [appId]], pinAnswered);
                return;
            }
            callDock(methodName,
                     [FreeEntryPolicy.actionAppId(root.entries, appId)], refresh);
            return;
        }
        callDock(methodName, [appId], methodName === "togglePinnedDockEntry" ? pinAnswered : refresh);
    }

    // An icon asked to be pinned in its menu: a full panel says why not.
    function pinAnswered(reply) {
        refresh();
        if (normalizeReply(reply) === false) explainRefusedDrop(1);
    }

    // An icon asked to leave the panel: one that stays says why.
    function changeAnswered(reply) {
        refresh();
        if (normalizeReply(reply) === false) explainRefusedDrop(0);
    }

    // Activates an entry and reports what actually happened.
    //
    // "succeeded" is only ever reported for an outcome the platform confirmed.
    // When it cannot confirm one - a window handed to the compositor, which
    // never answers - the outcome stays "requested" and the caller must not
    // present it as a success.
    function activateEntry(appId, onOutcome) {
        function report(outcome, reason) {
            if (onOutcome)
                onOutcome({ outcome: outcome, reason: reason || "" });
        }
        let targetAppId = appId;
        if (ownsEntries) {
            // A pinned desktop entry with a running instance activates that
            // instance through the application model; otherwise Arch Dock
            // opens the entry, where this window could only ask with which
            // application.
            targetAppId = FreeEntryPolicy.actionAppId(root.entries, appId);
            const targetUrl = targetAppId === appId
                ? FreeEntryPolicy.openedUrl(root.entries, appId) : "";
            if (targetUrl.length > 0 && !dockService.registered) {
                if (Qt.openUrlExternally(targetUrl))
                    report("succeeded", "");
                else
                    report("failed", "no-url-handler");
                return;
            }
        }
        if (!dockService.registered) {
            report("failed", "service-unavailable");
            return;
        }
        callDockToOpen("activateDockEntryOutcome", [targetAppId], function(reply) {
            const value = normalizeReply(reply);
            report(value && value.outcome ? String(value.outcome) : "requested",
                   value && value.reason ? String(value.reason) : "");
            refresh();
        }, function(error) {
            report("failed", error && error.name
                   ? String(error.name) : "call-failed");
        });
    }

    // The icon sitting in the panel's decoration's launcher seat.
    function setDecorationSeat(appId) {
        if (dockService.registered)
            callDock("setPanelDecorationSeat", [panelId, String(appId || "")], function(reply) {
                seatAnswered(reply, 0);
            });
    }
    // The hilt of the panel's blade of light, slid by hand to a new place.
    // Where the panel does not take it, it goes back.
    function setDecorationHandle(scene, place) {
        if (!dockService.registered) {
            scene.returnHilt();
            return;
        }
        callDock("setPanelDecorationHandle", [panelId, String(place)], function(reply) {
            if (normalizeReply(reply) === false) scene.returnHilt();
            refresh();
        }, function() {
            scene.returnHilt();
        });
    }
    // The seat is kept in the panel's own settings, whatever its icons are.
    function seatAnswered(reply, added) {
        refresh();
        if (normalizeReply(reply) === false) explainRefusedDrop(added, true);
    }
    // An application or a file dropped on that seat: the panel gains it, in
    // the seat.
    function seatDroppedUrl(url) {
        if (!dockService.registered)
            return false;
        callDock("seatPanelUrl", [panelId, String(url)], function(reply) {
            seatAnswered(reply, 1);
        });
        return true;
    }

    // A bar's edit mode is Arch Dock's own, with nothing of Plasma's over the
    // dock: its icons are dragged to new places then too. In Plasma's edit
    // mode Plasma moves the whole widget instead.
    readonly property bool reordersInEditMode: drawsBarSurface
    function reorderEntry(appId, beforeAppId) {
        if (!dockService.registered || (plasmaEditMode && !reordersInEditMode) || !configuration.acceptDrops
                || appId === beforeAppId) {
            console.warn("Arch Dock reorder skipped:", appId, "before", beforeAppId, "service",
                dockService.registered, "edit mode", plasmaEditMode, "drops", configuration.acceptDrops);
            return false;
        }
        let movedId = appId;
        let beforeId = beforeAppId;
        if (ownsEntries) {
            // A panel's own entries reorder within it. A running-only entry is
            // not owned by the panel and cannot be ordered.
            movedId = FreeEntryPolicy.panelEntryId(root.entries, appId);
            beforeId = beforeAppId
                ? FreeEntryPolicy.panelEntryId(root.entries, beforeAppId) : "";
            if (movedId.length === 0 || (beforeAppId && beforeId.length === 0)) {
                console.warn("Arch Dock reorder skipped: no panel entry for", appId, "or", beforeAppId);
                return false;
            }
        }
        const accepted = dropBackend.moveEntry(panelId, movedId, beforeId);
        if (accepted) refresh();
        else {
            console.warn("Arch Dock reorder refused:", dropBackend.lastError);
            explainRefusedDrop(0);
        }
        return accepted;
    }

    // The panels that take applications, folders and files dropped on them:
    // an Empty one, as its own items, and those holding launchers; not one
    // showing open applications alone.
    readonly property bool takesDroppedItems: ["empty", "launcher", "hybrid"].includes(panelType)
    function pinDroppedUrls(urls) {
        if (!dockService.registered || plasmaEditMode || !configuration.acceptDrops || !takesDroppedItems)
            return false;
        const values = [];
        for (const url of urls)
            values.push(url.toString());
        const accepted = dropBackend.addUrls(panelId, ownsEntries, values);
        if (accepted) refresh();
        else {
            console.warn("Arch Dock drop refused:", dropBackend.lastError);
            explainRefusedDrop(values.length);
        }
        return accepted;
    }

    // Icons refused (`added` of them, 0 for a change of those it has) because
    // the panel holds as many as its shape has room for, or an edge panel as
    // many as it may, say so on the panel for a few seconds. So does a change
    // of the panel's own settings (`ownChange`: its own icons, or its seat)
    // refused while a preview runs on the panel, or a profile change is
    // under way or waits to be recovered. While Arch Dock is being updated
    // every change is refused, shared icons included.
    property string fullNotice: ""
    function explainRefusedDrop(added, ownChange = ownsEntries) {
        callDock("panelIconRoom", [panelId], function(reply) {
            const room = normalizeReply(reply);
            if (!room || room.success !== true) return;
            if (String(room.updateRefusal || "").length > 0) {
                showRefusal(String(room.updateRefusal));
                return;
            }
            if (ownChange && String(room.changeRefusal || "").length > 0) {
                showRefusal(String(room.changeRefusal));
                return;
            }
            if (added < 1) return;
            if (!takesDroppedItems) {
                showRefusal(qsTr("This panel shows open applications only: one that is not open cannot sit there."));
                return;
            }
            if (!(room.capacity >= 0) || room.count + added <= room.capacity) return;
            // Dropped things are added all together or not at all.
            const left = room.capacity - room.count;
            if (left > 0) {
                fullNotice = (left === 1
                    ? qsTr("Only 1 more icon fits on this panel, so none of the %1 dropped was added.")
                    : qsTr("Only %1 more icons fit on this panel, so none of the %2 dropped was added.").arg(left))
                    .arg(added);
                fullNoticeTimer.restart();
                return;
            }
            if (!root.freeSurface) {
                fullNotice = qsTr("An edge panel holds at most %1 icons; this one has %2. Remove one to add another.")
                    .arg(room.capacity).arg(room.count);
                fullNoticeTimer.restart();
                return;
            }
            const ways = qsTr("Make it larger or its icons smaller in Panel Studio.");
            fullNotice = (room.capacity === 0 ? qsTr("No icon fits on this panel as it is now.")
                : room.count > room.capacity
                ? qsTr("This panel is full: it holds %1 icons, more than the %2 that fit as it is now.")
                    .arg(room.count).arg(room.capacity)
                : qsTr("This panel is full: %1 icons fit as it is now.").arg(room.capacity)) + " " + ways;
            fullNoticeTimer.restart();
        });
    }
    // A handle let go where the panel's icons would no longer fit: the panel
    // goes back and says why.
    function explainTooSmall() {
        fullNotice = qsTr("Its icons would not fit: this panel cannot be made smaller. Remove icons or make them smaller first.");
        fullNoticeTimer.restart();
    }
    Timer {
        id: fullNoticeTimer
        interval: 4000
        onTriggered: {
            root.fullNotice = ""
            interval = 4000
        }
    }

    function openPanelStudio() {
        callDock(panelId.length > 0 ? "showPanelSettings" : "showSettings",
                 panelId.length > 0 ? [panelId] : []);
    }

    // How a folder's opening shows its contents, chosen in the folder icon's
    // menu (Icons): Arch Dock keeps it in the icon's own override.
    function setFolderView(appId, values) {
        if (!dockService.registered || panelId.length === 0)
            return;
        callDock("setPanelFolderView", [panelId, String(appId), values], function(reply) {
            refreshEntries();
            const result = normalizeReply(reply);
            if (result && ["preset-audition-active", "profile-recovery-or-apply-active", "update-active"]
                    .includes(result.errorCode))
                showRefusal(String(result.errorMessage || result.message));
        });
    }
    function openIconProperties(entry) {
        const candidate = entry || ({});
        const identity = String(candidate.stableIdentity || "");
        if (!dockService.registered || panelId.length === 0
                || candidate.iconPropertiesSupported !== true
                || identity.length === 0)
            return false;
        callDock("showIconProperties", [panelId, identity], function(reply) {
            const result = normalizeReply(reply);
            if (!result || result.success !== true)
                console.warn("Arch Dock Icon Properties could not open:",
                             result && result.errorCode
                                 ? result.errorCode : "unavailable");
        });
        return true;
    }

    // The panel's own presentation state machine. Phase B feeds it every
    // declared guard; the surface state it publishes is wired into the scene
    // and to host visibility in Phase D.
    PanelPresentationController {
        id: presentationController

        restingState: String(root.configuration.presentationMode || "open")
        openDelay: Number(root.configuration.openDelay || 0)
        closeDelay: Number(root.configuration.closeDelay || 0) || root.closeGrace
        transitionDuration: root.motionDuration
        reducedMotion: Boolean(root.configuration.reducedMotion)

        popupOpen: root.entryMenuOpen || (root.drawsBarSurface && root.barWidgetOpen)
        // A hilt slid along the panel is held as an icon is, and so is a
        // bar's widget.
        dragActive: root.entryDragActive || root.panelDropActive || (root.drawsBarSurface && root.barWidgetMoving)
            || Boolean(root.activeDockRepresentation && root.activeDockRepresentation.scene
                       && root.activeDockRepresentation.scene.hiltHeld)
        pointerInside: root.panelPointerInside
        keyboardFocus: root.panelKeyboardFocus
        editMode: root.plasmaEditing
        revealZoneActive: root.revealZoneActive
        windowPreviewOpen: root.entryPreviewOpen
        // Panel Studio's preview lock does not apply to the live applet.
        previewLock: false
    }

    // The guards this panel is currently holding, reported to the backend so
    // the host visibility decision cannot conceal a panel that is in use. The
    // controller owns the surface; the backend owns the host; this is the one
    // channel between them.
    readonly property var reportedGuards: ({
        pointerInside: presentationController.pointerInside,
        revealZoneActive: presentationController.revealZoneActive,
        popupOpen: root.menuOpen || presentationController.windowPreviewOpen,
        dragActive: presentationController.dragActive,
        keyboardFocus: presentationController.keyboardFocus,
        editMode: presentationController.editMode,
        appletId: reportedAs
    })

    onReportedGuardsChanged: root.publishGuards()

    function publishGuards() {
        if (panelId.length === 0 || !dockService.registered)
            return;
        callDock("reportPanelInteractionGuards", [panelId, reportedGuards]);
    }

    // The resting surface state and host phase this panel has actually
    // reached, reported to the backend so the live panel can be observed
    // without injecting input. Progress is deliberately excluded: it changes
    // every frame and the observer only needs the endpoints.
    readonly property var reportedPresentation: ({
        surfaceState: presentationController.surfaceState,
        transitionState: presentationController.transitionState,
        hostPhase: presentationController.hostPhase,
        appletId: reportedAs
    })

    onReportedPresentationChanged: root.publishPresentationState()

    LoggingCategory {
        id: rendererLog
        name: "org.archdock.rendering"
        defaultLogLevel: LoggingCategory.Warning
    }

    function publishPresentationState() {
        if (panelId.length === 0 || !dockService.registered)
            return;
        callDock("reportPanelPresentationState", [panelId, reportedPresentation]);
    }

    // Explicit requests are the producer for the "manual" trigger and are
    // honoured for every trigger. A request is taken from the backend exactly
    // once, so a request cannot be replayed after the panel has acted on it.
    function consumePresentationRequest() {
        if (panelId.length === 0 || !dockService.registered)
            return;
        callDock("takePanelPresentationRequest", [panelId, reportedAs], function(reply) {
            const value = normalizeReply(reply);
            if (!value || value.pending !== true)
                return;
            const request = String(value.request || "");
            if (request === "open")
                root.requestPresentationOpen();
            else if (request === "collapse")
                root.requestPresentationCollapse();
        });
    }

    // Opening and closing requests.
    //
    // Hover and edge open the panel when the pointer enters it; click opens it
    // through the tap handler below. Whatever opened it, the pointer leaving
    // asks it to close, and the controller holds that request until every
    // guard clears. "manual" is the one trigger the pointer never drives: such
    // a panel opens and closes only through an explicit request delivered by
    // the backend, so it can rest collapsed without becoming unreachable.
    property bool revealZoneActive: false

    function requestPresentationOpen() {
        presentationController.requestOpen();
    }

    function requestPresentationCollapse() {
        if (String(root.configuration.presentationMode || "open") !== "collapsed")
            return;
        presentationController.requestCollapse();
    }

    // A bar's widgets stand on its light: one resting closed opens while it is
    // being edited, or they could not be reached.
    readonly property bool barEdited: drawsBarSurface && plasmaEditMode
    property bool openedToEdit: false
    function openToEdit() {
        if (!barEdited || presentationController.surfaceState !== "collapsed")
            return;
        openedToEdit = true;
        requestPresentationOpen();
    }
    onBarEditedChanged: {
        openToEdit();
        if (barEdited || !openedToEdit)
            return;
        openedToEdit = false;
        requestPresentationCollapse();
    }

    onPanelPointerInsideChanged: {
        if (root.presentationTrigger === "manual")
            return;
        if (root.panelPointerInside) {
            if (root.opensOnHover)
                root.requestPresentationOpen();
        } else {
            root.requestPresentationCollapse();
        }
    }

    // The host has actually taken the panel off screen, or put it back. This is
    // an observed fact rather than a request, so it goes straight to the one
    // state machine instead of becoming a second notion of "concealed".
    property bool hostConcealed: false

    onHostConcealedChanged: presentationController.applyHostVisibility(
        !root.hostConcealed)

    Connections {
        target: presentationController

        // A panel reconfigured mid-transition must not keep animating toward a
        // target that no longer exists.
        function onRestingStateChanged() {
            presentationController.reset();
            // The new state is one it rests in on screen: a panel its host
            // holds hidden is told so again.
            if (root.hostConcealed)
                presentationController.applyHostVisibility(false);
            root.openToEdit();
        }
    }

    PlasmaCore.Action {
        id: configurePanelStudioAction
        text: qsTr("Configure Arch Dock…")
        icon.name: "configure"
        onTriggered: root.openPanelStudio()
    }

    // While Arch Dock is stopped every panel can start it from its menu: an
    // edge panel whose icons stay in place shows no notice over them.
    PlasmaCore.Action {
        id: startArchDockAction
        text: qsTr("Start Arch Dock")
        icon.name: "media-playback-start"
        visible: !dockService.registered
        onTriggered: resumeCommand.connectSource("arch-dock --resume")
    }

    // An edge panel Plasma holds for Arch Dock becomes a bar of Arch Dock's
    // own, its Plasma widgets and their settings with it: Arch Dock's looks
    // then reach the whole panel.
    PlasmaCore.Action {
        id: moveIntoBarAction
        text: qsTr("Make it an Arch Dock bar")
        icon.name: "transform-move"
        visible: !root.freeSurface && !root.drawsBarSurface && root.panelId.length > 0
        // A panel that stays as it is says so for a few seconds.
        onTriggered: root.callDock("moveEdgePanelIntoBar", [root.panelId, Number(Plasmoid.id)], function(reply) {
            const result = root.normalizeReply(reply)
            if (result && result.success === false)
                root.showRefusal(String(result.message || "")
                    || qsTr("This panel could not be made an Arch Dock bar. Try again in a moment."))
        }, function() {
            root.showRefusal(dockService.registered
                ? qsTr("Arch Dock did not answer. Try again in a moment.")
                : qsTr("Arch Dock is stopped. Start it, then try again."))
        })
    }

    Component {
        id: dockRepresentation

        Item {
            id: representation

            // The scene this dock draws, read where the bar asks for it.
            readonly property Item scene: panelScene
            // Whether the decoration's launcher seat takes an icon let go at
            // a point of the window.
            function overSeat(scenePoint) {
                return seatDropArea.enabled
                    && seatDropArea.contains(seatDropArea.mapFromItem(null, scenePoint.x, scenePoint.y))
            }
            // The window round this widget, in its own coordinates. The
            // widget stays in it wherever the dock is drawn: in the panel, or
            // in the clear window laid exactly over the widget.
            readonly property rect panelWindowRect: Window.window
                ? Qt.rect(-Kirigami.ScenePosition.x, -Kirigami.ScenePosition.y,
                          Window.window.width, Window.window.height)
                : Qt.rect(0, 0, 0, 0)

            // Where this free panel is drawn on the screen, and the room its
            // folder's smallest opening needs there, for the other free
            // panels: their folders keep clear of it, and free panels keep
            // that far apart. Once its owner has moved it - on the desktop,
            // in Panel Studio or with the 3D handles - and it stands too
            // close to another, it moves straight away from it, just far
            // enough. Starting up, a profile or a preview moves nothing.
            // Where it comes to rest after a move on the desktop, or after
            // moving away itself, is saved. One that no screen shows - its
            // activity is another, or its screen is gone - is in nobody's way.
            property var reportedArea: null
            property bool areaTold: false
            property double reportedSeen: 0
            property bool settledSinceStart: false
            property bool keepApartArmed: false
            property bool placeToSave: false
            property bool movingItself: false
            property Item placedContainer: null
            // While its owner may move it in 3D: with its handles, or in
            // Panel Studio, open on it. The place and scale it had then.
            readonly property bool editedInSpace: Boolean(root.configuration.sceneEditActive)
                || Boolean(root.configuration.studioHoldsShown)
            property string placeBeforeEdit: ""
            function placeInSpace() {
                const c = root.configuration
                return [c.scene3DPositionX, c.scene3DPositionY, c.scene3DPositionZ, c.scene3DScale,
                        c.scene3DScaleX, c.scene3DScaleY].join(",")
            }
            onEditedInSpaceChanged: {
                if (!editedInSpace)
                    editOver.restart()
                else if (!editOver.running)
                    placeBeforeEdit = placeInSpace()
            }
            // It moves away from another panel only once the edit is over,
            // not under its owner's hand, and changes that were dropped have
            // gone from it by then.
            Timer {
                id: editOver
                interval: 500
                onTriggered: {
                    if (!representation.editedInSpace
                            && representation.placeInSpace() !== representation.placeBeforeEdit)
                        representation.placeChanged(true)
                }
            }
            function seenArea() {
                const bounds = panelScene.seenBounds()
                const desktop = root.desktopInEditMode()
                const onScreen = function(x, y) {
                    if (!desktop) return panelScene.mapToGlobal(x, y)
                    const at = panelScene.mapToItem(desktop, x, y)
                    return { x: at.x + representation.Screen.virtualX, y: at.y + representation.Screen.virtualY }
                }
                const a = onScreen(bounds.x, bounds.y)
                const b = onScreen(bounds.x + bounds.width, bounds.y + bounds.height)
                return { x: Math.min(a.x, b.x), y: Math.min(a.y, b.y),
                         width: Math.abs(b.x - a.x), height: Math.abs(b.y - a.y) }
            }
            // Started by its first report. A timer, not the time of day: the
            // computer's clock may be set back.
            Timer {
                id: settleTimer
                interval: 3000
                onTriggered: representation.settledSinceStart = true
            }
            // A change of place: one its owner made arms the distance check,
            // once the panel has stood still a few seconds after starting. On
            // the desktop its owner moves it in Plasma's edit mode only. The
            // place Plasma gives it at another resolution or beside another
            // panel is saved, and pushes nothing: Plasma places them all then,
            // and one looked up the others' places while they were still old.
            function placeChanged(byOwner) {
                const settled = settledSinceStart
                if (root.commandedMove) {
                    keepApartArmed = keepApartArmed || (settled && root.commandedMoveKeepsApart)
                } else if (settled && !movingItself) {
                    placeToSave = true
                    keepApartArmed = keepApartArmed || byOwner || root.plasmaEditMode
                }
                areaReport.restart()
            }
            // The screen's size or place changed: what Plasma then does to the
            // panel's size is not its owner's doing.
            Timer {
                id: screenSettles
                interval: 3000
            }
            function screenChanged() {
                if (!root.freeSurface) return
                screenSettles.restart()
                areaReport.restart()
            }
            Connections {
                target: representation.Screen
                function onWidthChanged() { representation.screenChanged() }
                function onHeightChanged() { representation.screenChanged() }
                function onVirtualXChanged() { representation.screenChanged() }
                function onVirtualYChanged() { representation.screenChanged() }
            }
            Window.onWindowChanged: if (root.freeSurface) areaReport.restart()
            // Held by its frame in Plasma's edit mode, when Plasma keeps no
            // place for it until it is let go.
            function heldByFrame() {
                const container = root.freeSurface && root.plasmaEditMode ? root.findDesktopContainer() : null
                return container !== null && typeof container.layout.itemIsManaged === "function"
                    && !container.layout.itemIsManaged(container)
            }
            // A free panel Plasma had no room for at the size it first asked
            // takes its place on the desktop once it asks for another one.
            function takeRoom() {
                const container = root.freeSurface && root.panelId.length > 0 ? root.findDesktopContainer() : null
                if (!container) return
                // Told first: the container reports its move as it is made.
                const moving = movingItself
                movingItself = true
                const placed = DockWindowPolicy.takeDesktopRoom(container, container.layout,
                    implicitWidth + container.leftPadding + container.rightPadding,
                    implicitHeight + container.topPadding + container.bottomPadding)
                movingItself = placed || moving
                // The place Plasma gave it is saved with the report after this.
                if (placed && settledSinceStart && !root.commandedMove) placeToSave = true
            }
            onImplicitWidthChanged: if (root.freeSurface) roomAgain.restart()
            onImplicitHeightChanged: if (root.freeSurface) roomAgain.restart()
            // After Plasma's own step, which follows the change at once.
            Timer {
                id: roomAgain
                interval: 50
                onTriggered: representation.takeRoom()
            }
            function reportArea() {
                if (!root.freeSurface || root.panelId.length === 0 || !dockService.registered) return
                if (!placedContainer) placedContainer = root.findDesktopContainer()
                if (hostConcealed || Window.window === null) {
                    if (areaTold) root.callDock("reportFreePanelArea", [root.panelId, 0, 0, 0, 0, 0])
                    areaTold = movingItself = root.commandedMove = false
                    savePlace()
                    return
                }
                const area = seenArea()
                if (!(area.width > 0 && area.height > 0)) return
                const room = folderTrack.childExtent * panelScene.drawnIconScale()
                root.callDock("reportFreePanelArea", [root.panelId, area.x, area.y, area.width, area.height, room])
                areaTold = true
                // How much of its track its icons get at its size as drawn,
                // however it is tilted: how many it holds follows it.
                const seen = panelScene.seenTrackFactor(16, false)
                if (Math.abs(seen - reportedSeen) > 0.005) {
                    reportedSeen = seen
                    root.callDock("reportPanelSeenRoom", [root.panelId, seen])
                }
                if (reportedArea === null) settleTimer.start()
                reportedArea = area
                movingItself = false
                root.commandedMove = false
                if (keepApartArmed) {
                    keepApartArmed = false
                    keepApart(area, room)
                } else {
                    savePlace()
                }
            }
            // Arch Dock reads the place from Plasma itself, which gives it as
            // drawn: in its edit mode, on the smaller desktop, a wrong one. It
            // is saved once that is over.
            function savePlace() {
                if (!placeToSave || root.plasmaEditMode) return
                placeToSave = false
                root.callDock("freePanelMoved", [root.panelId])
            }
            function keepApart(area, room) {
                root.callDock("freePanelAreas", [root.panelId], function(reply) {
                    const value = root.normalizeReply(reply)
                    const screen = { x: representation.Screen.virtualX, y: representation.Screen.virtualY,
                                     width: representation.Screen.width, height: representation.Screen.height }
                    // Of a panel on another screen only what reaches onto this
                    // one: no folder opens past its own screen.
                    const others = (Array.isArray(value) ? value : []).map(function(other) {
                        const left = Math.max(screen.x, Number(other.x)), top = Math.max(screen.y, Number(other.y))
                        return { x: left, y: top,
                                 width: Math.min(screen.x + screen.width, Number(other.x) + Number(other.width)) - left,
                                 height: Math.min(screen.y + screen.height, Number(other.y) + Number(other.height)) - top,
                                 gap: Math.max(room, Number(other.room) || 0) + 8 }
                    }).filter(function(other) { return other.width > 0 && other.height > 0 })
                    const move = LayoutEngine.keepApart(area, others, screen)
                    const container = placedContainer || root.findDesktopContainer()
                    if (heldByFrame()) {
                        // Taken in hand again meanwhile.
                        keepApartArmed = true
                        areaReport.restart()
                        return
                    }
                    if (Math.hypot(move.x, move.y) < 0.5 || !container || !container.layout
                            || typeof container.layout.save !== "function") {
                        savePlace()
                        return
                    }
                    // Its place is saved with the report after this move.
                    movingItself = placeToSave = true
                    container.x += move.x
                    container.y += move.y
                    container.layout.save()
                })
            }
            function reportSoon() { areaReport.restart() }
            Timer {
                id: areaReport
                interval: 400
                onTriggered: {
                    if (representation.heldByFrame()) {
                        restart()
                        return
                    }
                    representation.reportArea()
                    representation.checkCovered()
                }
            }
            // Whether windows hide all of what the panel draws: a free panel
            // lies under windows, an edge panel or a bar under a full-screen
            // one only. Asked when windows change what they cover and when
            // the panel has moved; only by the representation shown.
            function checkCovered() {
                if (!authoritativeHost)
                    return
                if (root.panelId.length === 0 || !dockService.registered) {
                    root.panelCovered = false
                    return
                }
                const bounds = panelScene.drawnBounds
                const a = panelScene.mapToGlobal(bounds.x, bounds.y)
                const b = panelScene.mapToGlobal(bounds.x + bounds.width, bounds.y + bounds.height)
                let left = Math.min(a.x, b.x), top = Math.min(a.y, b.y)
                let right = Math.max(a.x, b.x), bottom = Math.max(a.y, b.y)
                // Only what can be seen: nothing of the panel is drawn past
                // the window that draws it (the desktop, its Plasma panel or
                // its bar), so what reaches past it needs no covering.
                const drawing = panelScene.Window.window
                if (drawing) {
                    left = Math.max(left, drawing.x)
                    top = Math.max(top, drawing.y)
                    right = Math.min(right, drawing.x + drawing.width)
                    bottom = Math.min(bottom, drawing.y + drawing.height)
                }
                const area = { x: left, y: top, width: Math.max(0, right - left),
                               height: Math.max(0, bottom - top) }
                const asked = root.panelId
                root.callDock("panelAreaCovered", [area, root.freeSurface], function(reply) {
                    if (root.panelId === asked)
                        root.panelCovered = root.normalizeReply(reply) === true
                }, function() { root.panelCovered = false })
            }
            Connections {
                target: root
                function onCoverAskedChanged() { representation.checkCovered() }
            }
            Connections {
                target: panelScene
                function onVisibleBoundsChanged() { areaReport.restart() }
            }
            Connections {
                target: representation.placedContainer
                ignoreUnknownSignals: true
                function onXChanged() { representation.placeChanged(false) }
                function onYChanged() { representation.placeChanged(false) }
                // Grown with its icons or a setting.
                function onWidthChanged() { representation.placeChanged(!screenSettles.running) }
                function onHeightChanged() { representation.placeChanged(!screenSettles.running) }
            }
            Connections {
                target: root
                function onPlasmaEditModeChanged() {
                    if (root.freeSurface && !root.plasmaEditMode) areaReport.restart()
                }
            }
            Connections {
                target: dockService
                function onRegisteredChanged() {
                    // An Arch Dock that has just started knows nothing yet.
                    representation.reportedSeen = 0
                    areaReport.restart()
                }
            }

            property string previewAppId: ""
            readonly property int previewEntryIndex: {
                for (let index = 0; index < root.entries.length; ++index) {
                    if (String(root.entries[index].appId) === previewAppId)
                        return index
                }
                return -1
            }
            readonly property var previewEntry: previewEntryIndex >= 0
                ? root.entries[previewEntryIndex] : ({})
            readonly property var previewAnchorData: previewEntryIndex >= 0
                ? panelScene.popupAnchors.entries[previewEntryIndex] : null
            readonly property bool windowPreviewVisible: windowPreview.visible
            property string folderAppId: ""
            property int folderRequest: 0
            property bool folderPending: false
            readonly property int folderEntryIndex: root.entries.findIndex(function(entry) {
                return String(entry.appId) === representation.folderAppId && entry.isFolder === true
            })
            readonly property var folderEntry: folderEntryIndex >= 0 ? root.entries[folderEntryIndex] : ({})
            readonly property var folderAnchorData: folderEntryIndex >= 0
                ? panelScene.popupAnchors.entries[folderEntryIndex] : null
            readonly property bool folderExpansionVisible: folderPending || folderExpansion.visible
                || folderTrack.visible
            // A free panel opens its folders on a path outside the dock: a
            // curved one can open them on its own curve, "Along the dock",
            // and any free panel as a fan, an arc or a ring.
            // Grid, and every edge panel, open a popup.
            // Along the dock kept from a curved shape opens as a fan once the
            // panel's shape has no curve (a straight row), never as a popup
            // that cannot draw it.
            // A folder opens as a fan, a grid, a ring or a Möbius band, and
            // on a free panel along the dock, which one saved as an arc does
            // too.
            readonly property string savedFolderLayout: {
                const saved = String(root.configuration.folderLayout || "fan")
                if (saved === "arc" || saved === "track")
                    return root.freeSurface ? "track" : "fan"
                return saved
            }
            readonly property string folderLayout: savedFolderLayout === "track" && root.freeSurface
                && !LayoutEngine.curvedLayout(panelScene.layoutPath) ? "fan" : savedFolderLayout
            // A grid lies on a 3D panel's plane too; elsewhere it is a popup.
            readonly property bool folderOnPath: root.freeSurface
                && (["track", "fan", "arc", "ring", "mobius"].includes(folderLayout)
                    || (folderLayout === "grid" && panelScene.folderPlaneReady))
            onFolderEntryIndexChanged: if (folderEntryIndex < 0) hideFolderExpansion()

            // The folder's opening as its icon asks (Icons in its menu): the
            // children's icon size by its name, and previews.
            readonly property var folderView: folderEntry && folderEntry.folderView ? folderEntry.folderView : ({})
            readonly property int folderChildSize: ({ "tiny": 16, "very-small": 22, "small": 32, "small-medium": 48,
                "medium": 64, "large": 96, "huge": 128 })[String(folderView.iconSize || "small-medium")] || 48
            // Previews come as KIO makes them, and a network drive in the
            // folder may only be waking up: the opening asks for its contents
            // again a few times after it opened.
            function folderDriveAway(snapshot) {
                return (snapshot.entries || []).some(child => child.driveAway === true)
            }
            function folderChangesSoon(snapshot) {
                return Number(snapshot.previewsPending || 0) > 0 || folderDriveAway(snapshot)
            }
            Timer {
                id: folderRefresh
                property int request: -1
                property int left: 0
                interval: 1500
                onTriggered: {
                    if (request !== representation.folderRequest || representation.folderEntryIndex < 0)
                        return
                    root.callDock("panelFolderSnapshot", [root.panelId, representation.folderAppId], function(reply) {
                        if (folderRefresh.request !== representation.folderRequest)
                            return
                        const value = root.normalizeReply(reply)
                        const snapshot = Array.isArray(value) && value.length === 1 ? value[0] : value
                        const host = representation.folderOnPath && !folderExpansion.requested ? folderTrack : folderExpansion
                        host.snapshot = snapshot
                        if (representation.folderChangesSoon(snapshot) && --folderRefresh.left > 0)
                            folderRefresh.restart()
                    })
                }
            }
            function hideFolderExpansion() {
                ++folderRequest
                folderPending = false
                folderExpansion.closeFolder()
                folderTrack.closeFolder()
            }
            function showFolderExpansion(entry) {
                if (!folderExpansion.interactionAllowed) return false
                hideWindowPreview()
                folderAppId = String(entry.appId || "")
                if (folderEntryIndex < 0) return false
                const request = ++folderRequest
                folderPending = true
                function show(snapshot) {
                    if (request !== representation.folderRequest || !folderExpansion.interactionAllowed
                            || representation.folderEntryIndex < 0) return
                    const host = representation.folderOnPath ? folderTrack : folderExpansion
                    host.snapshot = snapshot
                    // A path that cannot be traced opens the popup instead.
                    if (!host.openFolder() && host === folderTrack) {
                        folderExpansion.snapshot = snapshot
                        folderExpansion.openFolder()
                    }
                    representation.folderPending = false
                    if (Number(snapshot.previewsPending || 0) > 0)
                        root.callDock("requestFolderPreviews", [root.panelId, representation.folderAppId])
                    if (representation.folderChangesSoon(snapshot)) {
                        folderRefresh.request = request
                        folderRefresh.left = representation.folderDriveAway(snapshot) ? 10 : 3
                        folderRefresh.restart()
                    }
                }
                root.callDock("panelFolderSnapshot", [root.panelId, folderAppId], function(reply) {
                    const value = root.normalizeReply(reply)
                    show(Array.isArray(value) && value.length === 1 ? value[0] : value)
                }, function() { show({ status: "unavailable", entries: [] }) })
                return true
            }

            function showWindowPreview(entry, keyboard) {
                // A list opened for the keys stays theirs when the pointer
                // comes to rest on its icon.
                if (!keyboard && windowPreview.visible && windowPreview.keyboardOpened
                        && previewAppId === String(entry.appId || ""))
                    return true
                hideFolderExpansion()
                previewAppId = String(entry.appId || "")
                return windowPreview.openPreview(keyboard)
            }
            function hideWindowPreview() { windowPreview.closePreview() }

            // The clicked folder's drawn icon. Its popup opens against this
            // square, on the side that faces out of the dock.
            Item {
                id: folderIcon
                parent: panelScene
                readonly property real size: panelScene.layoutGeometry.iconSize
                x: representation.folderAnchorData ? representation.folderAnchorData.x
                    - representation.folderAnchorData.outwardNormal.x * size / 2 - size / 2 : 0
                y: representation.folderAnchorData ? representation.folderAnchorData.y
                    - representation.folderAnchorData.outwardNormal.y * size / 2 - size / 2 : 0
                width: size; height: size
            }
            FolderExpansionHost {
                id: folderExpansion
                folderItem: folderIcon
                folderTitle: String(representation.folderEntry.displayName || "")
                folderLayout: representation.folderLayout
                folderSpeed: Number(root.configuration.folderSpeed || 260)
                folderEasing: String(root.configuration.folderEasing || "outBack")
                reducedMotion: Boolean(root.configuration.reducedMotion)
                showNames: root.configuration.folderShowNames !== false
                childIconSize: representation.folderChildSize
                iconStyleDefinition: root.configuration.iconStyleDefinition || ({})
                scrollSensitivity: panelScene.folderScrollSensitivity
                // The edge the dock is drawn for: where Plasma holds the
                // panel, while a move made there waits to be followed too.
                panelEdge: root.freeSurface ? "free" : root.drawnEdge
                outwardNormal: representation.folderAnchorData
                    ? representation.folderAnchorData.outwardNormal : ({ x: 0, y: -1 })
                fanOpening: Number(root.configuration.folderFanOpening || 90)
                dockReaches: panelScene.pedestalHeadroom
                // The children stand on Folder item stands, as on a free
                // panel's opening: on a 3D panel seen as its own stands are.
                pedestalSettings: root.folderStandsSeenAt(panelScene.standSeenAngle)
                standAppearance: panelScene.appearance
                interactionAllowed: representation.authoritativeHost && dockService.registered
                    && root.sceneInputEnabled && !root.plasmaEditMode
                    && !root.entryDragActive && !root.requestFailed
                onInteractionAllowedChanged: if (!interactionAllowed) representation.hideFolderExpansion()
                onChildSelected: childId => root.callDockToOpen("openPanelFolderChild",
                    [root.panelId, representation.folderAppId, childId], root.refreshEntries)
            }
            FolderTrackHost {
                id: folderTrack
                folderItem: folderIcon
                folderLayout: representation.folderLayout
                trackSamples: function(extra, span) {
                    // One icon and a gap out of the dock, centred on the
                    // folder, `span` radians round it: a quarter of the way
                    // unless the host asks for more.
                    const turn = Number(span) || Math.PI / 2
                    return panelScene.folderTrackSamples(representation.folderEntryIndex,
                        panelScene.layoutGeometry.iconSize + 16 + (Number(extra) || 0), turn,
                        Math.max(31, Math.round(91 * turn / (2 * Math.PI / 3))))
                }
                outwardNormal: representation.folderAnchorData
                    ? representation.folderAnchorData.outwardNormal : ({ x: 0, y: -1 })
                obstacles: function() {
                    return panelScene.folderObstacles(representation.folderEntryIndex)
                }
                outwardRay: function() {
                    // The shape opens from the platform's rim itself.
                    return panelScene.folderOutwardRay(representation.folderEntryIndex, 0)
                }
                // On a 3D panel the shape lies on the panel's own plane.
                folderPlane: function() {
                    return panelScene.folderPlane(representation.folderEntryIndex)
                }
                // What its contents keep clear of on a 3D panel.
                keepOut: function() { return panelScene.folderKeepOut() }
                // A ring the size of the panel needs a dock with a radius.
                dockCentre: function() {
                    return LayoutEngine.supportsWholeSceneRotation(panelScene.layoutPath)
                        ? panelScene.dockCentre() : null
                }
                fanOpening: Number(root.configuration.folderFanOpening || 90)
                ringSize: String(root.configuration.folderRingSize || "small")
                trackReach: String(root.configuration.folderTrackReach || "auto")
                appearance: panelScene.appearance
                customColor: panelScene.customColor
                panelOpacity: panelScene.panelOpacity
                scrollSensitivity: panelScene.folderScrollSensitivity
                // As large as the dock's icons, unless the folder's menu set a size.
                iconSize: representation.folderView.iconSize ? representation.folderChildSize
                    : panelScene.layoutGeometry.iconSize
                folderTitle: String(representation.folderEntry.displayName || "")
                folderSpeed: Number(root.configuration.folderSpeed || 260)
                folderEasing: String(root.configuration.folderEasing || "outBack")
                reducedMotion: Boolean(root.configuration.reducedMotion)
                showNames: root.configuration.folderShowNames !== false
                iconStyleDefinition: root.configuration.iconStyleDefinition || ({})
                pedestalSettings: root.folderStandsSeenAt(panelScene.standSeenAngle)
                // On a free panel wearing a decoration, the children's stands
                // in the panel's look wear it too, as the panel's own do.
                panelDecoration: panelScene.panelDecoration
                decorationChoices: panelScene.decorationChoices
                decorationLevels: root.freeSurface ? panelScene.decorationLevels : null
                decorationHalfWidth: Math.max(6, Number(panelScene.layoutGeometry.iconSize || 52) / 1.7)
                standsInPanelLook: panelScene.standsWearPanelLook(folderTrack.pedestalSettings)
                interactionAllowed: folderExpansion.interactionAllowed
                onInteractionAllowedChanged: if (!interactionAllowed) representation.hideFolderExpansion()
                onChildSelected: childId => root.callDockToOpen("openPanelFolderChild",
                    [root.panelId, representation.folderAppId, childId], root.refreshEntries)
            }

            // The hovered icon's point on its outward side; its window list
            // opens against it. On a free panel it is the icon's square: a
            // list that opens on the icon's other side leaves the icon free.
            Item {
                id: previewAnchor
                parent: panelScene
                readonly property var place: representation.previewAnchorData
                readonly property real size: root.freeSurface ? panelScene.layoutGeometry.iconSize : 0
                x: place ? place.x - (place.outwardNormal.x + 1) * size / 2 : 0
                y: place ? place.y - (place.outwardNormal.y + 1) * size / 2 : 0
                width: Math.max(1, size)
                height: width
            }

            WindowPreviewHost {
                id: windowPreview
                anchorItem: previewAnchor
                windowEntries: representation.previewEntry.windowPreviews || []
                applicationTitle: String(representation.previewEntry.displayName || "")
                panelEdge: root.freeSurface ? "free" : root.drawnEdge
                outwardNormal: representation.previewAnchorData
                    ? representation.previewAnchorData.outwardNormal : ({ x: 0, y: -1 })
                anchorHovered: root.hoveredIndex === representation.previewEntryIndex
                    && root.panelPointerInside
                interactionAllowed: representation.authoritativeHost && dockService.registered
                    && root.sceneInputEnabled && !root.plasmaEditMode
                    && !root.entryDragActive && !root.requestFailed
                onWindowSelected: windowId => {
                    const appId = FreeEntryPolicy.actionAppId(root.entries, representation.previewAppId)
                    root.callDock("activateDockWindow", [appId, windowId], root.refreshEntries)
                }
                onWindowActionRequested: (windowId, action) => {
                    const appId = FreeEntryPolicy.actionAppId(root.entries, representation.previewAppId)
                    root.callDock("requestDockWindowAction", [appId, windowId, action], root.refreshEntries)
                }
            }

            // Size is deliberately independent of the collapse.
            //
            // Native: the scene's size comes from the panel's entries and its
            // theme slice, never from the presentation track, so collapsing
            // moves artwork inside fixed bounds and the Plasma panel geometry
            // is not renegotiated on every hover. That is the first safe
            // implementation the plan asks for; animating a real panel's length
            // is a later capability-gated change.
            //
            // Free: the widget must additionally cover the theme's declared
            // effect margins, so a glow or an open-state overhang is not
            // clipped by the applet that draws it.
            readonly property real sceneEffectWidth:
                Math.max(panelScene.width,
                         Number(panelScene.effectBounds.width || 0))
            readonly property real sceneEffectHeight:
                Math.max(panelScene.height,
                         Number(panelScene.effectBounds.height || 0))

            // An edge panel is as long again as its decoration's ends reach.
            // Holding nothing, it keeps a square of its thickness, where the
            // sign inviting drops stands, clear of the widgets beside it.
            // A panel set to a length is stretched to it by the fill hints,
            // and its row drawn smaller where it would not fit; what the
            // dock asks of the panel is lengthAsked.
            implicitWidth: root.freeSurface ? sceneEffectWidth
                : Math.max(panelScene.width - (root.vertical ? 0 : panelScene.edgeLengthExtra)
                           + Number(panelScene.decorationAlongRoom.width || 0),
                           root.entries.length === 0 && !root.vertical ? height : 0)
            implicitHeight: root.freeSurface ? sceneEffectHeight
                : Math.max(panelScene.height - (root.vertical ? panelScene.edgeLengthExtra : 0)
                           + Number(panelScene.decorationAlongRoom.height || 0),
                           root.entries.length === 0 && root.vertical ? width : 0)
            // Its whole look along the panel at full size: as drawn, and what
            // its row lacks to be drawn at full size.
            readonly property real naturalAlong: (root.vertical ? implicitHeight : implicitWidth)
                + panelScene.edgeLengthShort
            // That length as last asked for, kept while Arch Dock's service
            // is away (the icons are then cleared), so the panel does not
            // drop to the length set for it and grow back when it returns.
            property real keptNaturalAlong: 0
            Binding on keptNaturalAlong {
                when: root.ownsEntries || root.entriesAnswered
                value: representation.naturalAlong
                restoreMode: Binding.RestoreNone
            }
            // What it asks its Plasma panel for along the edge: its whole
            // look at full size, so Plasma grows the panel with its icons, up
            // to the room Arch Dock gives a panel set to a length and to the
            // whole edge for one fitting its content, and they keep their
            // size. Resting sizes only: hover zoom never changes what it asks.
            readonly property real lengthAsked: DockWindowPolicy.edgeLengthAsked(root.plasmaLengthChoice,
                root.vertical ? implicitHeight : implicitWidth, keptNaturalAlong,
                root.vertical ? Screen.height : Screen.width)
            // Whether the panel is shorter than the whole look at full size.
            // It may only be on its way (Plasma makes room for an added icon
            // a moment later): for that moment the row keeps its size and its
            // place (growsNow), so an added icon never makes the others
            // shrink and swell. A panel still too short then has no more
            // room, and the row is drawn to fit it (heldShort). Neither
            // length here follows the size the row is drawn at.
            readonly property bool lacksLength: (root.plasmaLengthChoice === "fit" || root.plasmaLengthChoice === "fixed")
                && panelScene.settledLength > 0 && panelScene.edgeLookLength > panelScene.settledLength + 1
            property bool heldShort: false
            readonly property bool growsNow: lacksLength && !heldShort
            onLacksLengthChanged: if (!lacksLength) heldShort = false
            Timer {
                interval: 400
                running: representation.growsNow
                onTriggered: representation.heldShort = true
            }
            // How far the row, longer than the panel for that moment, is
            // moved from the panel's middle to stay where it stands.
            readonly property real growthShift: growsNow ? DockWindowPolicy.growthShift(
                root.vertical ? panelScene.height - height : panelScene.width - width,
                root.vertical, String(root.configuration.alignment || "")) : 0
            // In a Plasma panel its length is the panel's: it asks for no
            // more than a square at least, so Plasma can hold it at the end
            // of its room, and the scene runs the panel's length
            // (PanelScene.panelLength).
            Layout.minimumWidth: root.plasmaLengthChoice !== "" && !root.vertical ? Math.min(implicitWidth, height) : implicitWidth
            Layout.minimumHeight: root.plasmaLengthChoice !== "" && root.vertical ? Math.min(implicitHeight, width) : implicitHeight
            Layout.preferredWidth: root.vertical ? (root.fillsPlasmaPanel ? implicitWidth : -1) : lengthAsked
            Layout.preferredHeight: root.vertical ? lengthAsked : (root.fillsPlasmaPanel ? implicitHeight : -1)
            Layout.fillWidth: root.fillsPlasmaPanel && !root.vertical
            Layout.fillHeight: root.fillsPlasmaPanel && root.vertical

            // A free panel has no edge of its own: its 3D scene is drawn
            // out of the widget's box as far as it reaches. The pointer over
            // what is drawn there is over the panel, and presses, the wheel
            // and drops reach it; the empty desktop around it stays the
            // desktop's. The widget's own size stays the box's, so Plasma
            // keeps it where it was put.
            containmentMask: root.freeSurface ? drawnArea : null
            QtObject {
                id: drawnArea
                function contains(point: point): bool {
                    if (point.x >= 0 && point.y >= 0
                            && point.x <= representation.width && point.y <= representation.height)
                        return true
                    const local = representation.mapToItem(panelScene, point.x, point.y)
                    return panelScene.containsInputPoint(Qt.point(local.x, local.y))
                }
            }

            // The panel is concealed when its own item is hidden or fully
            // transparent, or when the window holding it is not on screen -
            // which is what a Plasma auto-hide panel does. Nothing is inferred
            // from focus: a dock stays visible while another window is active.
            //
            // This is reported to the presentation controller rather than used
            // directly: host concealment and surface collapse are separate
            // layers, and only the controller may combine them.
            // Wayland auto-hide can leave QWindow.visible true. The existing
            // KWin watcher supplies actual hidden state for a unique matching
            // native frame; ambiguous frames remain unavailable.
            readonly property bool hostConcealed: !visible || opacity <= 0
                || (!root.freeSurface && root.nativeHostState.available === true
                    && root.nativeHostState.hidden === true)
                || (Window.window !== null
                    && (!Window.window.visible
                        || Window.visibility === Window.Hidden
                        || Window.visibility === Window.Minimized))

            // Desktop applets may instantiate both representations, while a
            // thin native panel may instantiate only the compact one. Only
            // the displayed owner may report host facts or open its preview.
            readonly property bool authoritativeHost:
                root.activeDockRepresentation === representation
            // How far past the panel the dock is drawn and where it shows
            // something there (read by the bar it stands in).
            // Whether the panel's glow is drawn, which reaches past the panel.
            readonly property bool glowsPast: panelScene.panelGlows
            readonly property real reachPast: overflowHost.reach
            readonly property var shownPast: overflowHost.shownRects
            // How far the glow is drawn past the side at the screen's edge.
            readonly property real glowPastEdgeSide: DockWindowPolicy.glowPastEdgeSide(
                root.drawnEdge, panelScene.barGlowBounds, panelScene.x, panelScene.y, width, height)
            readonly property real glowPastEnds: DockWindowPolicy.glowPastEnds(
                root.vertical, panelScene.barGlowBounds, -panelScene.surfaceSpanBefore,
                (root.vertical ? panelScene.height : panelScene.width) + panelScene.surfaceSpanAfter)

            function publishHostConcealed() {
                if (authoritativeHost)
                    root.hostConcealed = hostConcealed;
            }

            onHostConcealedChanged: {
                publishHostConcealed()
                if (hostConcealed) {
                    hideWindowPreview()
                    hideFolderExpansion()
                }
                if (root.freeSurface) areaReport.restart()
            }
            onAuthoritativeHostChanged: {
                publishHostConcealed()
                checkCovered()
            }
            Component.onCompleted: publishHostConcealed()

            onActiveFocusChanged: root.panelKeyboardFocus = activeFocus
            Component.onDestruction: {
                root.dockPointerInside = false;
                root.edgeGapPointerInside = false;
                root.panelKeyboardFocus = false;
                root.panelDropActive = false;
            }

            // A floating Plasma panel's window reaches the screen's edge, and
            // the dock stands off it: the pointer thrown against the edge is
            // in that window beside the dock, and is on the panel all the same.
            HoverHandler {
                id: edgeGapHover

                readonly property point at: representation.mapFromItem(parent, point.position.x, point.position.y)
                readonly property bool beside: hovered && root.plasmaPanel !== null
                    && (root.vertical ? at.y >= 0 && at.y <= representation.height
                                      : at.x >= 0 && at.x <= representation.width)
                parent: root.plasmaPanel !== null && representation.Window.window
                    ? representation.Window.window.contentItem : representation
                enabled: root.plasmaPanel !== null
                onBesideChanged: root.edgeGapPointerInside = beside
            }

            // The dock as it is drawn and handled: in the panel, or, on an edge
            // panel whose stands and holograms reach past it, in Arch Dock's
            // own clear window over the panel (OverflowHost), laid exactly
            // over this widget, which stays in the panel as the dock's place.
            Item {
                id: dockContent

                parent: overflowHost.hosting ? overflowHost.dockLayer : representation
                x: overflowHost.hosting ? overflowHost.layerPlace.x : 0
                y: overflowHost.hosting ? overflowHost.layerPlace.y : 0
                width: representation.width
                height: representation.height
                // A free panel's dock reaches as far as its representation
                // does, over what is drawn past the widget's box. On an edge
                // panel or bar, what the dock shows past the panel
                // (an icon over its stand, a hanging hologram) is the dock's
                // own while the panel is open: pointing at it is not leaving
                // the panel (its window list stays, a hiding panel stays).
                containmentMask: root.freeSurface ? drawnArea : shownPastArea
                QtObject {
                    id: shownPastArea
                    // Typed, as Qt looks for contains(QPointF) on a mask.
                    function contains(point: point): bool {
                        return DockWindowPolicy.pointOnDock(point, dockContent.width, dockContent.height,
                                                            overflowHost.shownRects, panelScene.collapseProgress <= 0)
                    }
                }

                // Panel-wide interaction guards. The pointer being anywhere over
                // the panel holds it open, not merely the pointer being over an
                // icon, so the gaps between entries are not a way to make a dock
                // close under the user's cursor.
                HoverHandler {
                    id: panelHover

                    onHoveredChanged: root.dockPointerInside = hovered
                }

                // In Arch Dock's window over the panel, a right-click on the
                // dock's empty space opens the widget's menu, as it does in
                // the panel itself: its own entries, and Plasma's panel
                // options. Below everything else, so an icon's own menu comes
                // first.
                MouseArea {
                    objectName: "dock-plasma-menu-area"
                    anchors.fill: parent
                    z: -1
                    enabled: overflowHost.hosting && !root.plasmaEditMode
                    acceptedButtons: Qt.RightButton
                    onPressed: mouse => {
                        const at = mapToGlobal(mouse.x, mouse.y)
                        widgetMenu.openedAt = Qt.point(at.x, at.y)
                        // At the click: Qt does not know the pointer's place
                        // over this window on its own.
                        widgetMenu.x = mouse.x
                        widgetMenu.y = mouse.y
                        widgetMenu.open()
                    }
                }

                QQC2.Menu {
                    id: widgetMenu
                    objectName: "dock-widget-menu"
                    // Where it was opened, for Plasma's own panel menu.
                    property point openedAt: Qt.point(0, 0)
                    popupType: QQC2.Popup.Window
                    QQC2.MenuItem {
                        text: startArchDockAction.text
                        icon.name: "media-playback-start"
                        visible: startArchDockAction.visible
                        onTriggered: startArchDockAction.trigger()
                    }
                    QQC2.MenuItem {
                        text: moveIntoBarAction.text
                        icon.name: "transform-move"
                        visible: moveIntoBarAction.visible
                        onTriggered: moveIntoBarAction.trigger()
                    }
                    QQC2.MenuItem {
                        text: removePanelAction.text
                        icon.name: "delete"
                        visible: removePanelAction.visible
                        onTriggered: removePanelAction.trigger()
                    }
                    QQC2.MenuItem {
                        text: configurePanelStudioAction.text
                        icon.name: "configure"
                        onTriggered: configurePanelStudioAction.trigger()
                    }
                    QQC2.MenuSeparator {}
                    QQC2.MenuItem {
                        text: qsTr("Panel Options")
                        icon.name: "configure-toolbars"
                        onTriggered: {
                            const containment = root.plasmaContainmentItem()
                            if (containment)
                                containment.openContextMenu(widgetMenu.openedAt)
                        }
                    }
                }

                // The reveal zone is the strip the panel keeps when it is
                // collapsed. It is deliberately inside the applet's own bounds: an
                // edge-approach detector outside the widget is not something this
                // host can honestly provide, so the handle the user can actually
                // see is what opens the panel.
                //
                // The scene is thicker than a Plasma panel (room for magnification
                // and motion) and centred in it, so the scene's own handle strip
                // lies outside the panel window on every edge (audit E-01). The
                // strip is laid along this item's own edge instead: the whole
                // panel length, as thick as the Reveal zone setting.
                Item {
                    id: revealZone

                    readonly property string edge: root.freeSurface ? "bottom" : root.drawnEdge
                    readonly property bool alongWidth: edge === "top" || edge === "bottom"
                    readonly property real thickness: Math.max(1, Number(alongWidth
                        ? panelScene.revealHandle.height : panelScene.revealHandle.width) || 8)

                    x: edge === "right" ? Math.max(0, parent.width - thickness) : 0
                    y: edge === "bottom" ? Math.max(0, parent.height - thickness) : 0
                    width: alongWidth ? parent.width : Math.min(thickness, parent.width)
                    height: alongWidth ? Math.min(thickness, parent.height) : parent.height
                    visible: root.presentationTrigger === "edge"
                        && presentationController.hostVisible
                        && panelScene.collapseProgress > 0
                    z: 30

                    HoverHandler {
                        enabled: revealZone.visible
                        onHoveredChanged: root.revealZoneActive = hovered
                    }
                }

                // Click-to-open applies only while the panel is closed, so it can
                // never intercept a click meant for an entry that is on screen.
                TapHandler {
                    enabled: root.opensOnClick
                        && panelScene.collapseProgress >= 1
                        && !root.plasmaEditMode
                    gesturePolicy: TapHandler.ReleaseWithinBounds
                    onTapped: root.requestPresentationOpen()
                }

                PanelScene {
                    id: panelScene
                    barEdited: root.barEdited

                    readonly property string rendererObservation: JSON.stringify({
                        panelId: root.panelId, appletId: Number(Plasmoid.id),
                        themeId: String((root.configuration.themeDefinition || ({})).id || ""),
                        requested: requestedRendererTier, effective: effectiveRendererTier,
                        reason: fallbackReason,
                        triangles: activeSurfaceRenderer ? Number(activeSurfaceRenderer.triangleCount || 0) : 0,
                        frameRendered: activeSurfaceRenderer ? Boolean(activeSurfaceRenderer.frameRendered) : false,
                        quality: activeSurfaceRenderer ? activeSurfaceRenderer.qualityState || ({}) : ({})
                    })
                    onRendererObservationChanged: {
                        if (requestedRendererTier === "true3d")
                            console.debug(rendererLog, "ArchDockRenderer " + rendererObservation);
                    }

                    // A decoration's launcher seat takes an icon dropped on it:
                    // one of the panel's own, or an application or a file from
                    // elsewhere, which the panel gains. In a bar's edit mode it
                    // takes icons, as their places in the row do, but no files.
                    DropArea {
                        id: seatDropArea
                        readonly property var seat: panelScene.decorationSeat
                        readonly property bool present: seat !== null && seat !== undefined && Number(seat.size) > 0
                        visible: present
                        enabled: present && Boolean(root.configuration.acceptDrops)
                            && (!root.plasmaEditMode || root.reordersInEditMode)
                            && root.sceneInputEnabled
                        x: present ? Number(seat.x) - Number(seat.size) * 0.65 : 0
                        y: present ? Number(seat.y) - Number(seat.size) * 0.65 : 0
                        width: present ? Number(seat.size) * 1.3 : 0
                        height: width
                        keys: ["application/x-archdock-app", "text/uri-list"]
                        onDropped: drop => {
                            drop.accepted = false;
                            const source = drop.source;
                            const appId = source && source.entry && source.entry.appId !== undefined
                                ? String(source.entry.appId)
                                : String(drop.getDataAsString("application/x-archdock-app") || "");
                            if (appId.length > 0) {
                                root.setDecorationSeat(appId);
                                drop.acceptProposedAction();
                            } else if (!root.plasmaEditMode && drop.hasUrls && drop.urls.length > 0
                                       && root.seatDroppedUrl(drop.urls[0])) {
                                drop.acceptProposedAction();
                            }
                        }
                    }

                    anchors.centerIn: parent
                    // An edge panel's decoration may reach farther at one end;
                    // in a bar it spans the whole bar already, and the bar's
                    // reach is measured from where the scene stands. In a bar
                    // its groups of icons stand where the bar laid them out
                    // among its widgets, and across it where the look it wears
                    // holds them (rowShift).
                    anchors.horizontalCenterOffset: root.freeSurface ? 0
                        : root.drawsBarSurface ? (root.vertical ? rowShift.x : root.barSceneOffset(parent.width, width, barGroupsStart))
                        : Number(decorationAlongRoom.offsetX || 0) + rowShift.x + (root.vertical ? 0 : representation.growthShift)
                    anchors.verticalCenterOffset: root.freeSurface ? 0
                        : root.drawsBarSurface ? (root.vertical ? root.barSceneOffset(parent.height, height, barGroupsStart) : rowShift.y)
                        : Number(decorationAlongRoom.offsetY || 0) + rowShift.y + (root.vertical ? representation.growthShift : 0)
                    barVertical: root.vertical
                    segmentPlaces: root.drawsBarSurface ? (root.barGroupPlaces || ({})) : ({})
                    barCuts: root.drawsBarSurface ? root.barCuts : []
                    barLengthFit: root.barLengthFit
                    barGlassPlaces: root.drawsBarSurface ? root.barGlassPlaces || [] : []
                    barHasWidgets: root.drawsBarSurface && root.barHasWidgets
                    barEmptyRoom: emptyHint.signs
                    hiltPieces: JSON.stringify((root.drawsBarSurface ? root.barWidgetPlaces || [] : [])
                        .filter(function(place) { return place.cap === true })
                        .sort(function(a, b) { return a.piece - b.piece })
                        .map(function(place) {
                            return Object.assign({ icon: String((place.button ? place.buttonIcon : place.icon) || ""), button: place.button === true },
                                                 place.colour ? { colour: place.colour } : ({}),
                                                 place.symbolColour ? { symbolColour: place.symbolColour } : ({}))
                        }))
                    buttonMotion: root.drawsBarSurface ? root.barButtonMotion : null
                    buttonPointed: root.barButtonPointed
                    buttonPressed: root.barButtonPressed
                    buttonsOut: root.drawsBarSurface ? root.barButtonsOut : null
                    buttonOpened: root.barButtonOpened
                    // The viewer takes hold of the hilt and slides it, on the
                    // desktop as it is; in edit mode the pointer moves the
                    // panel and its widgets.
                    hiltSlidable: root.panelId.length > 0 && dockService.registered && root.sceneInputEnabled
                        && !root.plasmaEditMode && !Boolean(root.configuration.sceneEditActive)
                    onHiltPlaced: function(place) { root.setDecorationHandle(panelScene, place) }
                    // What stands in a middle hilt goes where that goes, so
                    // it is not in the hilt's way; nor is a spacer,
                    // which is the bar's free room.
                    barWidgetSpans: root.drawsBarSurface ? (root.barWidgetPlaces || []).filter(function(place) {
                        return !middleHilt || (place.cap !== true && place.plugin !== "org.kde.plasma.panelspacer")
                    }).map(function(place) {
                        const from = root.vertical ? place.rect.y : place.rect.x
                        return [from, from + (root.vertical ? place.rect.height : place.rect.width), Number(place.asks || 0)]
                    }) : []
                    // Along a bar holding other widgets, from where the bar
                    // starts to where it ends: the dock's surface spans the
                    // whole bar, its groups of icons keeping their room among
                    // the bar's widgets. The bar may end inside the room
                    // the dock keeps after its last icon (below 0 then).
                    surfaceSpanBefore: root.drawsBarSurface
                        ? Math.max(0, root.barSurfaceBefore + (root.vertical ? y : x)) : 0
                    surfaceSpanAfter: root.drawsBarSurface
                        ? Math.max(-barRoomAtEnd, root.barSurfaceAfter + (root.vertical ? dockContent.height - y - height
                                                                                       : dockContent.width - x - width)) : 0
                    surfaceSpanThickness: root.drawsBarSurface ? root.barSurfaceThickness : 0
                    barSetThickness: root.drawsBarSurface ? Number(root.vertical ? root.configuration.width : root.configuration.height) || 0 : 0
                    // A bar filling its edge is as long as the edge leaves it.
                    barSetLength: {
                        if (!root.drawsBarSurface) return 0;
                        const choice = DockWindowPolicy.plasmaLengthChoice(true, root.configuration.dynamic, root.configuration.lengthMode);
                        if (choice === "fit") return 0;
                        if (choice === "fill") return Math.round(root.vertical ? dockContent.height : dockContent.width);
                        return Number(root.vertical ? root.configuration.height : root.configuration.width) || 0;
                    }
                    panelThickness: root.freeSurface || root.drawsBarSurface ? 0 : root.panelCrossSize
                    setThickness: root.freeSurface || root.drawsBarSurface ? 0 : root.setCrossSize
                    // The length of a Plasma panel set to one, or too short
                    // for the row though it fits its content, less what a
                    // decoration's ends take past the scene (as last made),
                    // taken once a change of the dock's size has settled (on
                    // the next event): the icons that length may draw smaller
                    // decide how far they reach past the panel, and so where
                    // the dock is drawn, which can change its size again.
                    property real settledLength: 0
                    function takeSettledLength() {
                        settledLength = Math.max(0, (root.vertical ? representation.height : representation.width)
                                                 - madeDecorationAlong)
                    }
                    Connections {
                        target: representation
                        function onWidthChanged() { Qt.callLater(panelScene.takeSettledLength) }
                        function onHeightChanged() { Qt.callLater(panelScene.takeSettledLength) }
                    }
                    Connections {
                        target: root
                        function onFillsPlasmaPanelChanged() { Qt.callLater(panelScene.takeSettledLength) }
                        function onVerticalChanged() { Qt.callLater(panelScene.takeSettledLength) }
                    }
                    onMadeDecorationAlongChanged: Qt.callLater(takeSettledLength)
                    panelLength: !representation.growsNow && (root.fillsPlasmaPanel || representation.heldShort) ? settledLength : 0
                    motionKeptInPanel: root.growthKeptInPanel
                    // Whether a window reaches past the panel: the see-through
                    // window for a Plasma panel, the bar's own deeper window.
                    roomPastPanel: root.freeSurface
                        || (root.drawsBarSurface ? root.reachesPastPanel : overflowHost.hosting)
                    // The Plasma panel's window round the dock, in the scene's
                    // own coordinates, wherever the dock is drawn: a glow that
                    // cannot pass it fades at its edge, and a segment's own
                    // background is drawn no deeper than it holds round the
                    // panel's middle.
                    hostWindowRect: !root.freeSurface && representation.panelWindowRect.width > 0
                        ? Qt.rect(representation.panelWindowRect.x - x, representation.panelWindowRect.y - y,
                                  representation.panelWindowRect.width, representation.panelWindowRect.height)
                        : Qt.rect(0, 0, 0, 0)
                    panelDefinition: root.scenePanelDefinition
                    runtimeState: root.sceneRuntimeState
                    orderedEntries: root.entries
                    hostCapabilities: root.sceneHostCapabilities
                    themeDefinition: root.configuration.themeDefinition || ({})
                    iconStyleDefinition:
                        root.configuration.iconStyleDefinition || ({})
                    animationProfiles: ({
                        reducedMotion: root.configuration.reducedMotion,
                        duration: root.motionDuration
                    })
                    entryDelegate: liveEntryDelegate
                    // While Panel Studio holds a desktop 3D edit, presses belong
                    // to the handles and no application can start.
                    entryInteractionEnabled: root.sceneInputEnabled
                        && !Boolean(root.configuration.sceneEditActive)
                    sceneEditActive: Boolean(root.configuration.sceneEditActive)
                    onSceneTransformEdited: function(values) {
                        root.callDock("updateSceneEditDraft", [root.panelId, values], function(reply) {
                            const result = root.normalizeReply(reply);
                            if (result && result.errorCode === "panel-too-small") root.explainTooSmall();
                        });
                    }
                    // Turning the dock with the wheel closes a hover preview,
                    // which would otherwise stand beside an icon that moved.
                    onWheelUsed: if (root.activeDockRepresentation)
                        root.activeDockRepresentation.hideWindowPreview()
                    sceneConcealed: !presentationController.hostVisible
                    // Covered by windows, or its bar hidden at the edge: only
                    // its motion rests.
                    sceneResting: root.panelCovered || root.barHidden
                    hiddenAway: root.hostConcealed || root.barHidden
                    geometryCompatibilityProfile: root.freeSurface
                        ? "live" : "canonical"
                    entryDelegateContext: ({
                        hostKind: root.freeSurface ? "free" : "native",
                        vertical: root.vertical
                    })
                }

                // Behind the stopped notice where the panel's icons are, in
                // the look of the panel's other notices, so it can be read.
                Rectangle {
                    readonly property bool overIcons: emptyHint.visible && root.entries.length > 0
                    visible: overIcons
                    anchors.centerIn: emptyHint
                    width: emptyHint.width + 2 * Kirigami.Units.largeSpacing
                    height: emptyHint.height + 2 * Kirigami.Units.smallSpacing
                    radius: Kirigami.Units.smallSpacing
                    color: Qt.rgba(0, 0, 0, 0.75)
                    z: 19
                }

                Column {
                    id: emptyHint

                    objectName: "dock-empty-hint"
                    anchors.centerIn: parent
                    // In a bar, in the room the bar keeps for the dock's icons
                    // among its widgets; and across a bar or an edge panel
                    // where its look holds them.
                    readonly property point iconShift: compact ? representation.scene.rowShift : Qt.point(0, 0)
                    anchors.horizontalCenterOffset: root.vertical ? iconShift.x : root.drawsBarSurface ? barSlotOffset(parent.width) : 0
                    anchors.verticalCenterOffset: !root.vertical ? iconShift.y : root.drawsBarSurface ? barSlotOffset(parent.height) : 0
                    z: 20
                    spacing: Kirigami.Units.smallSpacing
                    // On an empty panel; on a free panel with icons also while
                    // Arch Dock is stopped (see backendStopped).
                    visible: (root.entries.length === 0 && signs) || (root.backendStopped && !compact)
                    // Among a bar's widgets it is as empty as Plasma's own list
                    // of open applications: no sign, unless it asks to start
                    // Arch Dock again, or the bar is being edited. Beside a
                    // launcher or a power button alone it keeps room for what
                    // can be dropped there.
                    readonly property bool signs: !(root.drawsBarSurface && (root.barHasWidgets || (root.barHasOthers && !takesDrops)))
                                                  || retries || root.plasmaEditing
                    // Along an edge or in a bar the panel is too thin for words:
                    // its sign alone, sized to the panel, the words when the
                    // pointer rests on it, and a click on it does what the
                    // button would (Start or Retry).
                    readonly property bool compact: !root.freeSurface
                    readonly property bool retries: !dockService.registered || root.requestFailed
                    // A widget added from Plasma's widget list has no panel
                    // behind it and never gets one by itself (its bootstrap
                    // is off); it must not invite drops.
                    readonly property bool unbound: root.panelId.length === 0
                        && !Plasmoid.configuration.bootstrapFreeDock
                    // Whether something dropped here is taken, as the drop
                    // area below decides it; else the panel does not ask for it.
                    readonly property bool takesDrops: root.takesDroppedItems && Boolean(root.configuration.acceptDrops)
                    // Arch Dock not running: quit, or not started yet. Start
                    // ends a Quit and starts it (see retry()).
                    readonly property string message: !dockService.registered
                        ? (compact ? qsTr("Arch Dock is stopped. Click to start it.") : qsTr("Arch Dock is stopped"))
                        : root.requestFailed
                            ? qsTr("Could not load dock entries")
                            : unbound
                                ? qsTr("This widget has no panel. Open Arch Dock from the application menu, pick Free panel and press Add to desktop, or use the desktop's Add Panel > Empty Arch Dock Panel: Free. Then remove this widget.")
                                : takesDrops
                                    ? qsTr("Drop applications or folders here, from the application menu or a file manager")
                                    : root.panelType === "tasks"
                                        ? qsTr("No open applications")
                                        : qsTr("This panel is empty and takes no drops. To add icons, turn on Accept drops in Panel Studio under Panels > Behavior.")
                    function retry() {
                        if (dockService.registered)
                            root.refresh()
                        else
                            resumeCommand.connectSource("arch-dock --resume")
                    }
                    // From the middle of the dock's room (`room` long) to the
                    // middle of the place the bar keeps for its icons.
                    function barSlotOffset(room) {
                        const group = (root.barGroups || [])[0]
                        const place = group ? Number((root.barGroupPlaces || ({}))[group.id]) : NaN
                        return isFinite(place) ? place + Number(group.length || 0) / 2 - room / 2 : 0
                    }

                    Kirigami.Icon {
                        objectName: "dock-empty-hint-sign"
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: emptyHint.compact
                            ? Math.max(Kirigami.Units.iconSizes.small, Math.min(Kirigami.Units.iconSizes.medium,
                                Math.min(emptyHint.parent.width, emptyHint.parent.height) - 2 * Kirigami.Units.smallSpacing))
                            : Kirigami.Units.iconSizes.medium
                        height: width
                        // An empty panel that takes what is dropped on it has
                        // no sign.
                        visible: emptyHint.retries || emptyHint.unbound || !emptyHint.takesDrops
                        source: dockService.registered
                            ? (root.requestFailed ? "data-error" : "dialog-information")
                            : "network-disconnect"
                        // White on the dark notice over icons, as its words
                        // are; elsewhere the panel's own colours.
                        color: root.entries.length > 0 ? "white" : "transparent"
                        HoverHandler {
                            id: emptyHintHover
                            enabled: emptyHint.compact
                        }
                        TapHandler {
                            enabled: emptyHint.compact && emptyHint.retries
                            onTapped: emptyHint.retry()
                        }
                        QQC2.ToolTip.visible: emptyHint.compact && emptyHintHover.hovered
                        QQC2.ToolTip.text: emptyHint.message
                        QQC2.ToolTip.delay: Kirigami.Units.toolTipDelay
                    }
                    QQC2.Label {
                        anchors.horizontalCenter: parent.horizontalCenter
                        visible: !emptyHint.compact
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        width: Math.min(implicitWidth, Math.max(120, parent.width - 2 * Kirigami.Units.largeSpacing))
                        text: emptyHint.message
                        // White on the dark notice over icons.
                        color: root.entries.length > 0 ? "white" : Kirigami.Theme.textColor
                    }
                    QQC2.Button {
                        anchors.horizontalCenter: parent.horizontalCenter
                        objectName: "dock-empty-hint-button"
                        text: dockService.registered ? qsTr("Retry") : qsTr("Start")
                        visible: !emptyHint.compact && emptyHint.retries
                        onClicked: emptyHint.retry()
                    }
                }

                // A bar or panel along a side edge, or one with room for an
                // icon or two only, is too small for a sentence: there the
                // notice opens beside it, as an icon's name does.
                Loader {
                    objectName: "dock-notice-beside"
                    active: root.fullNotice.length > 0 && fullNoticeBox.beside
                    sourceComponent: NameTipHost {
                        text: root.fullNotice
                        panelEdge: root.drawnEdge
                        anchorItem: dockContent
                    }
                }

                Rectangle {
                    id: fullNoticeBox
                    readonly property bool fits: height <= parent.height
                        && fullNoticeText.contentWidth <= fullNoticeText.width + 0.5
                    readonly property bool beside: !root.freeSurface && (root.vertical || !fits)
                    visible: root.fullNotice.length > 0 && !beside
                    anchors.centerIn: parent
                    // (On a small free panel it reaches past the icons, wide
                    // enough for its words.)
                    width: Math.min(Math.max(root.freeSurface ? 220 : 0, parent.width - 2 * Kirigami.Units.largeSpacing),
                                    fullNoticeText.implicitWidth + 2 * Kirigami.Units.largeSpacing)
                    height: fullNoticeText.implicitHeight + 2 * Kirigami.Units.smallSpacing
                    radius: Kirigami.Units.smallSpacing
                    color: Qt.rgba(0, 0, 0, 0.75)
                    z: 1000
                    QQC2.Label {
                        id: fullNoticeText
                        anchors.centerIn: parent
                        width: parent.width - 2 * Kirigami.Units.largeSpacing
                        horizontalAlignment: Text.AlignHCenter
                        wrapMode: Text.WordWrap
                        color: "white"
                        text: root.fullNotice
                    }
                }

                // The desktop's colours for dark panels, for what stands on dark metal.
                Item {
                    id: darkPanelColours
                    Kirigami.Theme.colorSet: Kirigami.Theme.Complementary
                    Kirigami.Theme.inherit: false
                }
                // In a bar: its icon widgets (its application launchers), each
                // drawn as one of this dock's icons where the widget stands -
                // the widget's own icon, a picture chosen for it too, with the
                // dock's tiles, 3D icons and holograms. The widget stays under
                // its icon, unseen, taking its clicks and its menu; where its
                // icon floats past the bar as a hologram, a click there opens
                // it as a click on the widget would. One drawing per widget,
                // kept while the bar's widgets only change (hover, a picture,
                // a place): by count, each reading its widget from the list,
                // so a drawing is made anew only when widgets come or go, not
                // each time the bar sends the list.
                Repeater {
                    id: barWidgetIconRepeater
                    model: root.barWidgetIcons.length
                    delegate: Item {
                        id: widgetIconPlace
                        required property int index
                        readonly property var modelData: root.barWidgetIcons[index]
                            || ({ id: "", icon: "", title: "", cap: false, rect: Qt.rect(0, 0, 0, 0) })
                        objectName: "bar-widget-icon-" + modelData.id
                        // On a blade's hilt it is drawn as a part of that.
                        visible: !(modelData.cap && root.barLauncherPlace && !root.barLauncherPlace.plain)
                        readonly property var stand: root.barScene && modelData.cap ? root.barScene.buttonStanding(modelData.piece) : ({ x: 0, y: 0, scale: 1, opacity: 1 })
                        // On the look's start piece as large as the piece holds
                        // it; along the bar as large as the dock's own icons.
                        readonly property real size: modelData.cap
                            ? Math.min(modelData.rect.width, modelData.rect.height)
                            : Number(root.barScene && root.barScene.layoutGeometry.iconSize || root.iconSize)
                        // Where it shows itself at rest, in the dock's coordinates.
                        readonly property rect shownRect: Qt.rect(x + widgetIcon.restingIconRect.x,
                            y + widgetIcon.restingIconRect.y, widgetIcon.restingIconRect.width,
                            widgetIcon.restingIconRect.height)
                        x: modelData.rect.x + (modelData.rect.width - size) / 2
                        y: modelData.rect.y + (modelData.rect.height - size) / 2
                        width: size
                        height: size
                        readonly property var ride: root.barRide(root.vertical ? y : x, size, true)
                        opacity: ride.seen * stand.opacity
                        scale: ride.scale * stand.scale
                        transform: Translate {
                            x: (root.vertical ? 0 : widgetIconPlace.ride.shift) + widgetIconPlace.stand.x
                            y: (root.vertical ? widgetIconPlace.ride.shift : 0) + widgetIconPlace.stand.y
                        }
                        // On a blade's hilt, dark metal, its symbol is light. The
                        // colour itself is set: an item turned to another colour
                        // set while it runs gets black from Plasma.
                        Kirigami.Theme.inherit: false
                        Kirigami.Theme.textColor: DockWindowPolicy.onSpan(root.barLauncherPlace && root.barLauncherPlace.plain ? null : root.barHiltSpan,
                            root.vertical ? modelData.rect.y : modelData.rect.x,
                            root.vertical ? modelData.rect.height : modelData.rect.width)
                            ? darkPanelColours.Kirigami.Theme.textColor : root.Kirigami.Theme.textColor
                        IconScene {
                            id: widgetIcon
                            anchors.fill: parent
                            entry: ({ id: "widget-" + widgetIconPlace.modelData.id,
                                      iconName: widgetIconPlace.modelData.icon,
                                      displayName: widgetIconPlace.modelData.title })
                            iconStyleDefinition: root.configuration.iconStyleDefinition || ({})
                            logicalSize: widgetIconPlace.size
                            tileShape: root.configuration.iconShape
                            tileSettings: root.configuration
                            pedestalOnPath: false
                            // Its stand stands on the bar as the dock's own do.
                            standsOnPanel: true
                            panelThickness: root.bandCrossSize
                            screenEdge: root.drawnEdge
                            appearance: root.configuration.appearance
                            vertical: root.vertical
                            hovered: widgetIconPlace.modelData.hovered === true || widgetIconFloat.containsMouse
                            pressed: widgetIconFloat.pressed
                            active: widgetIconPlace.modelData.expanded === true
                            showReflection: root.configuration.showReflections
                            showIndicator: false
                            reducedMotion: root.configuration.reducedMotion === true
                            // At rest with the bar, and while the closed bar hides it.
                            shown: (!root.barScene || root.barScene.entriesAnimatable) && widgetIconPlace.opacity > 0
                            solidOnFlat: root.barWidgetIconSolid
                            solidDepth: root.barWidgetIconSolid && root.barScene ? Number(root.barScene.flatIconDepth) : 0
                            solidRelief: root.barScene ? String(root.barScene.flatIconRelief || "auto") : "auto"
                            solidTurn: root.barScene ? Number(root.barScene.flatIconTurn) : 15
                            solidLighting: root.barScene ? Number(root.barScene.flatIconLighting) : 0.5
                            // Stands in the bar's look wear its decoration, as the dock's do.
                            standPiece: root.barScene ? root.barScene.standPiece : null
                            panelDecorated: root.barScene !== null && root.barScene.decorationDrawn
                        }
                        MouseArea {
                            id: widgetIconFloat
                            // Unseen on a bar that is closed, it is not there.
                            enabled: widgetIconPlace.opacity > 0
                            x: widgetIcon.restingIconRect.x
                            y: widgetIcon.restingIconRect.y
                            width: widgetIcon.restingIconRect.width
                            height: widgetIcon.restingIconRect.height
                            hoverEnabled: true
                            acceptedButtons: Qt.LeftButton
                            onClicked: {
                                const applet = widgetIconPlace.modelData.applet
                                if (applet && typeof applet.activated === "function")
                                    applet.activated()
                            }
                        }
                    }
                }

                DropArea {
                    id: panelDropArea

                    anchors.fill: parent
                    containmentMask: root.freeSurface ? drawnArea : null
                    enabled: Boolean(root.configuration.acceptDrops) && !root.plasmaEditMode
                        && root.sceneInputEnabled && root.takesDroppedItems
                    keys: ["text/uri-list"]
                    onContainsDragChanged: root.panelDropActive = containsDrag
                    onDropped: drop => {
                        drop.accepted = false;
                        try {
                            if (!drop.hasUrls || drop.urls.length === 0)
                                return;
                            // This area lies in front of the scene and its
                            // decoration's launcher seat: what is let go on
                            // the seat sits there, the first of several.
                            const urls = Array.from(drop.urls);
                            const seats = representation.overSeat(
                                panelDropArea.mapToItem(null, drop.x, drop.y))
                                && root.seatDroppedUrl(urls.shift());
                            const pins = urls.length > 0 && root.pinDroppedUrls(urls);
                            if (seats || pins)
                                drop.acceptProposedAction();
                        } finally {
                            root.panelDropActive = false;
                        }
                    }
                }
            }

            OverflowHost {
                id: overflowHost

                // Along the edge Plasma holds the panel at, over where it
                // stands: a panel moved in Plasma's own edit mode too.
                edge: root.drawnEdge
                placeholder: representation
                alongShift: root.nativeAlongShift
                wanted: root.dockReachesPastPanel && representation.authoritativeHost
                // Plasma's edit mode handles the panel and its widgets: the
                // dock is still drawn here, and every press goes to Plasma.
                takesPointer: !root.plasmaEditMode
                // Grown icons alone are drawn no further along the edge than
                // the panel; stands, holograms and a glow are not cut.
                clipsAlong: !root.standsOrHolograms && !root.panelGlowsPast
                // How far the dock is drawn past the panel, away from the
                // screen edge (the scene's own drawn bounds), and where.
                reach: {
                    const drawn = panelScene.drawnBounds
                    const top = panelScene.y + drawn.y, left = panelScene.x + drawn.x
                    const bottom = top + drawn.height, right = left + drawn.width
                    return edge === "top" ? bottom - representation.height
                        : edge === "left" ? right - representation.width
                        : edge === "right" ? -left : -top
                }
                shownRects: {
                    const rects = (panelScene.entryShownRects || []).map(function(rect) {
                        return Qt.rect(panelScene.x + rect.x, panelScene.y + rect.y, rect.width, rect.height)
                    })
                    for (let index = 0; index < barWidgetIconRepeater.count; ++index) {
                        const place = barWidgetIconRepeater.itemAt(index)
                        if (place)
                            rects.push(place.shownRect)
                    }
                    return rects
                }
            }
        }
    }

    Component {
        id: liveEntryDelegate

        DockEntry {
            id: liveEntry
            anchors.centerIn: parent
            entry: parent.sceneEntry
            entryIndex: parent.sceneIndex
            iconStyleDefinition:
                parent.sceneIconStyleDefinition || ({})
            iconOverrideResolution:
                parent.sceneEntry.iconOverrideResolution || ({})
            vertical: root.freeSurface ? false : root.vertical
            // Its cell as set, drawn smaller with its row where the row is
            // drawn smaller, to fit an edge panel's length or inside a skin.
            baseSize: Number(parent.sceneGeometry.iconSize || root.baseCellSize * (Number(parent.sceneRowFit) || 1))
            entryGeometry: parent.sceneGeometry
            magnification: root.magnification
            growthRoom: root.growthKeptInPanel ? markRoom : 0
            markRoom: root.freeSurface ? 0 : Math.max(1, root.panelCrossSize / 2 - root.rowShiftAcross)
            growthSwell: root.motionScaleHeadroom
            // The hop an icon drawn smaller with its row makes, as much
            // smaller as the icon.
            growthHop: root.motionHeadroom * (Number(parent.sceneRowFit) || 1)
            magnificationEnabled: root.configuration.magnificationEnabled
            magnificationRadius: Number(
                root.configuration.magnificationRadius || 1.0)
            magnificationFalloff: String(
                root.configuration.magnificationFalloff || "linear")
            hoveredIndex: root.hoveredIndex
            tileShape: root.configuration.iconShape
            tileSettings: root.configuration
            // Given by the scene: this delegate is made outside the
            // representation, where `panelScene` is not in reach (it read as
            // undefined, and a free panel's stands stood as in a row).
            pedestalOnPath: parent.scenePedestalOnPath === true
            standPiece: parent.sceneStandPiece || null
            // On a panel wearing a decoration the icons stand bare, as in
            // Panel Studio's preview.
            panelDecorated: parent.scenePanelDecorated === true
            screenEdge: String(parent.sceneScreenEdge || "bottom")
            panelThickness: root.freeSurface ? 0 : root.bandCrossSize
            swung: Number(parent.sceneSwung || 0)
            seatAvailable: parent.sceneSeatAvailable === true
            seated: parent.sceneSeated === true
            setSeat: root.setDecorationSeat
            overSeat: function(scenePoint) {
                return root.activeDockRepresentation !== null
                    && root.activeDockRepresentation.overSeat(scenePoint)
            }
            panelEntries: function() {
                const scene = root.activeDockRepresentation ? root.activeDockRepresentation.scene : null
                const entries = []
                for (let index = 0; scene && index < scene.entryCount; ++index) {
                    const place = scene.entryItemAt(index)
                    if (place && place.delegateItem)
                        entries.push(place.delegateItem)
                }
                return entries
            }
            rowClosed: function() {
                return root.activeDockRepresentation !== null
                    && root.activeDockRepresentation.scene.trackWindow.closed === true
            }
            barRow: function() {
                const on = root.barRunsBack ? -1 : 1
                return root.barScene ? { parts: root.barGroups, way: root.barScene.barVertical ? { x: 0, y: on } : { x: on, y: 0 } } : null
            }
            appearance: root.configuration.appearance
            showReflection: root.configuration.showReflections
            showIndicator: root.configuration.showIndicators
            showTooltip: root.configuration.showTooltips
            // An edge panel's or bar's names stand beside it on the desktop.
            nameBesidePanel: !root.freeSurface
            motion: root.configuration.iconAnimation
            motionTrigger: root.configuration.animationTrigger
            motionIntensity: root.configuration.animationIntensity
            motionDuration: root.motionDuration
            motionSpeed: root.motionSpeedScale
            animationProfiles: root.activeAnimationProfiles
            animationCatalog: root.animationCatalogMap
            reducedMotion: root.configuration.reducedMotion
            inputEnabled: parent.sceneInputEnabled
            revealed: parent.sceneRevealed
            inputContainsPoint: function(point) {
                return parent.sceneEntryPointVisible(liveEntry.mapToItem(parent, point.x, point.y));
            }
            sceneVisible: parent.sceneVisible
            panelShown: parent.scenePanelShown !== false
            meshVisualActive: parent.sceneMeshActive
            solidDepth: Number(parent.sceneIconDepth || 0)
            solidRelief: String(parent.sceneIconRelief || "auto")
            solidOnFlat: Boolean(parent.sceneIconSolidOnFlat)
            solidTurn: Number(parent.sceneIconTurn || 0)
            solidLighting: Number(parent.sceneIconLighting === undefined ? 0.5 : parent.sceneIconLighting)
            motionContextKey: parent.sceneMotionContextKey
            editMode: root.plasmaEditMode
            reordersInEditMode: root.reordersInEditMode
            acceptDrops: root.configuration.acceptDrops
            invoke: root.invokeEntry
            reorder: root.reorderEntry
            moveAmongParts: root.moveAmongParts
            setFolderView: root.setFolderView
            pinUrls: root.pinDroppedUrls
            setHoveredIndex: function(value) { root.hoveredIndex = value }
            setEntryGuard: root.setEntryGuard
            openWindowPreview: function(entry, keyboard) {
                return root.activeDockRepresentation !== null
                    && root.activeDockRepresentation.showWindowPreview(entry, keyboard)
            }
            closeWindowPreview: function() {
                if (root.activeDockRepresentation !== null)
                    root.activeDockRepresentation.hideWindowPreview()
            }
            folderExpandOnClick: root.configuration.folderExpandOnClick !== false
            openFolderExpansion: function(entry) {
                return root.activeDockRepresentation !== null
                    && root.activeDockRepresentation.showFolderExpansion(entry)
            }
            closeFolderExpansion: function() {
                if (root.activeDockRepresentation !== null)
                    root.activeDockRepresentation.hideFolderExpansion()
            }
            openPanelStudio: root.openPanelStudio
            openIconProperties: root.openIconProperties
        }
    }

    compactRepresentation: dockRepresentation
    fullRepresentation: dockRepresentation

    PlasmaDBus.DBusServiceWatcher {
        id: dockService
        busType: PlasmaDBus.BusType.Session
        watchedService: "org.archdock.ArchDock"
        onRegisteredChanged: {
            // A backend that has stopped edits nothing: a panel its Panel
            // Studio held shown is let go, and stays let go when Arch Dock
            // comes back, until it says otherwise.
            if (!registered && root.configuration.studioHoldsShown === true) {
                root.configurationText = "";
                configurationRecord.source = Object.assign({}, configurationRecord.source, { studioHoldsShown: false });
            }
            root.bootstrapFreeDock();
            root.refresh();
            root.publishGuards();
            root.publishPresentationState();
            root.consumePresentationRequest();
            if (registered)
                root.backendStopped = false;
            else
                stoppedNoticeDelay.restart();
        }
        Component.onCompleted: if (!registered) stoppedNoticeDelay.restart()
    }

    // Whether windows hide all of the panel, as Arch Dock last answered
    // (PanelWindow.panelAreaCovered): its motion rests while they do.
    // coverAsked grows whenever it should be asked again.
    property bool panelCovered: false
    property int coverAsked: 0
    // A bar of Arch Dock's own that has hidden itself (BarWindow.concealed;
    // Plasma's windows have no such property): its motion rests too. Only
    // the motion: what the bar is and reaches stays as it is.
    readonly property bool barHidden: Boolean(Window.window && Window.window.concealed === true)

    // Arch Dock gone for more than a moment (quit, or not started again): a
    // free panel says so with its Start button even while it shows icons. A
    // restart (an update's, or after a crash) is over before the panel
    // speaks.
    property bool backendStopped: false
    Timer {
        id: stoppedNoticeDelay
        interval: 3000
        onTriggered: root.backendStopped = !dockService.registered
    }

    PlasmaDBus.Properties {
        busType: PlasmaDBus.BusType.Session
        service: "org.archdock.ArchDock"
        path: "/Control"
        iface: "local.PanelWindow"
        onPropertiesChanged: function(interfaceName, changedProperties) {
            if (changedProperties.dockRevision !== undefined)
                root.refresh();
            else if (changedProperties.dockEntriesRevision !== undefined
                     && (!root.freeSurface
                         || FreeEntryPolicy.followsTaskModel(root.configuration.type)))
                root.refreshEntries();
            if (changedProperties.contentRevision !== undefined && root.contentUpdatesVisible)
                root.refreshEntries();
            if (changedProperties.nativeVisibilityRevision !== undefined)
                root.refreshNativeHostState();
            if (changedProperties.coverRevision !== undefined)
                root.coverAsked += 1;
            if (changedProperties.presentationRequestRevision !== undefined)
                root.consumePresentationRequest();
        }
        onRefreshed: root.refresh()
    }

    Connections {
        target: Plasmoid.configuration

        function onBootstrapFreeDockChanged() {
            root.bootstrapFreeDock();
        }

        // A free host learns its panel id only after bootstrap, so everything
        // that was skipped for an empty id is published now: an unchanged
        // resting state would otherwise never be reported at all.
        function onPanelIdChanged() {
            root.refresh();
            root.publishGuards();
            root.publishPresentationState();
            root.consumePresentationRequest();
        }
    }

    // Takes this panel off the desktop, as Plasma's Delete Panel does: a bar,
    // an edge panel or a free panel, with what it holds (a built-in panel is
    // hidden). A profile that holds the panel keeps its copy.
    PlasmaCore.Action {
        id: removePanelAction
        text: qsTr("Remove Panel")
        icon.name: "delete"
        visible: root.panelId.length > 0
        // When the panel stays (Plasma refused or did not answer, or Arch
        // Dock itself did not), the panel says why for a few seconds. The
        // widget's number tells a copy Plasma's Clone Panel made from the
        // panel itself; a bar's own dock is in no Plasma panel and sends none.
        onTriggered: root.callDock("removePanelOfWidget",
                                   [root.panelId, String(Plasmoid.configuration.ownerToken || ""),
                                    root.drawsBarSurface ? -1 : Number(Plasmoid.id)], function(reply) {
            const result = root.normalizeReply(reply)
            if (result && result.success === false && String(result.message || "").length > 0)
                root.showRefusal(String(result.message))
        }, function() {
            root.showRefusal(dockService.registered
                ? qsTr("Arch Dock did not answer, so the panel stays. Try again in a moment.")
                : qsTr("Arch Dock is stopped, so the panel stays. Start it, then remove the panel."))
        })
    }
    // Why something asked of the panel was not done, on the panel for a few
    // seconds.
    function showRefusal(message) {
        fullNotice = message
        fullNoticeTimer.interval = 8000
        fullNoticeTimer.restart()
    }

    // New panels come from Panel Studio's own page for them, not from a
    // panel that is already there.
    Plasmoid.contextualActions: [startArchDockAction, moveIntoBarAction, removePanelAction]

    Component.onCompleted: {
        Qt.callLater(takeTileReach)
        Qt.callLater(followParent)
        Plasmoid.setInternalAction("configure", configurePanelStudioAction);
        root.bootstrapFreeDock();
        root.refresh();
        root.publishPresentationState();
        root.consumePresentationRequest();
        root.holdPlasmaPanelBackground();
    }
    Component.onDestruction: {
        if (root.heldPlasmoidStatus >= 0)
            Plasmoid.status = root.heldPlasmoidStatus
        // Forget the switch before letting go of it: while it is still held,
        // the change below would be taken back at once.
        const held = root.heldDropSwitch
        root.heldDropSwitch = null
        DockWindowPolicy.holdDropSwitch(held, null)
        root.releasePlasmaPanelBackground()
    }
}
