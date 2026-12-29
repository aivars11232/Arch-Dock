pragma ComponentBehavior: Bound

import QtQuick
import org.kde.kirigami as Kirigami
import ArchDock.Rendering 1.0

// A panel drawn by the real PanelScene for Panel Studio's preview and the
// preset and theme cards: in a chosen mode (free, horizontal, vertical),
// state (open, collapsed, hovered) and icon state, without touching the
// panel itself.
Item {
    id: root

    property var panelDefinition: ({})
    property var runtimeState: ({})
    property var orderedEntries: []
    property bool useProvidedEntries: false
    property var hostCapabilities: ({})
    property var themeDefinition: ({})
    property var iconStyleDefinition: ({})
    property var indicatorStyleDefinition: ({})
    property var animationProfiles: ({})
    property string previewMode: defaultPreviewMode()
    property string presentationState: "open"
    property string transitionState: "idle"
    property real presentationProgress: -1
    property int hoveredEntry: -1
    property int stateEntry: 1
    property string iconState: "normal"
    property real contentMargin: 12
    // Studio can play motion explicitly; catalog cards remain deterministic.
    property bool animateRotation: false
    // Who shows a panel along a screen edge: "plasma" (a Plasma panel) or
    // "bar" (an Arch Dock bar). Panel Studio's preview of such a panel draws
    // it on its own edge, as thick and laid out as the dock draws it; empty
    // (the cards) draws a panel as before.
    property string edgeHost: ""
    // The shared settings (Magnification) the dock draws this panel with,
    // where the panel's draft carries none: a saved profile's copy.
    property var drawnGlobals: ({})
    readonly property string drawnMode: modeOf(previewMode)
    // The screen edge the previewed panel stands on, where it is one.
    readonly property string edgePanelEdge: {
        if (edgeHost !== "plasma" && edgeHost !== "bar")
            return ""
        const edge = String(definitionValue(panelDefinition, "placement", "edge", "edge", ""))
        return (drawnMode === "horizontal" && (edge === "top" || edge === "bottom"))
            || (drawnMode === "vertical" && (edge === "left" || edge === "right")) ? edge : ""
    }
    readonly property bool drawsEdgePanel: edgePanelEdge.length > 0
    // How long a Plasma-held panel runs along its edge, as the dock has it:
    // its screen's side where it fills the edge, else its own length held
    // to the side, or longer where its icons need more, up to 8 px from each
    // end of the edge (another panel standing nearer is not known here);
    // where the screen is not known, its own length or what its icons need.
    readonly property real plasmaPanelLength: {
        const definition = panelDefinition || ({})
        const vertical = drawnMode === "vertical"
        const side = Number((vertical ? definition.screenHeight : definition.screenWidth) || 0)
        const own = Number((vertical ? definition.height : definition.width) || 0)
        if (side > 0 && String(definition.lengthMode || "") === "fill")
            return side
        const set = side > 0 ? Math.min(own, side) : own
        const needed = panelScene.edgeLookLength + panelScene.madeDecorationAlong
        return Math.max(set, side > 0 ? Math.min(needed, side - 16) : needed)
    }
    // How thick that panel is set to be, across its edge.
    readonly property real edgeThickness: {
        if (!drawsEdgePanel)
            return 0
        const key = drawnMode === "vertical" ? "width" : "height"
        const value = Number(definitionValue(panelDefinition, "placement", key, key, 0))
        return isFinite(value) && value > 0 ? value : 0
    }
    // How thick it is: a Plasma panel grows for a decoration that rises past
    // its band, up to half its screen, as Arch Dock makes it; a bar for its
    // widgets and for icons that hang from its look, as far as its host lets it
    // (BarLayout's grownThickness).
    readonly property real drawnThickness: {
        if (edgeHost === "bar") {
            const most = Math.floor(Math.max(Math.floor(edgeThickness * 1.7), drawnMode === "vertical" ? 135 : 120) * panelScene.barBodyWidth)
            return edgeThickness > 0 ? Math.max(edgeThickness, Math.min(barWanted, most)) : 0
        }
        const wanted = edgeHost === "plasma" && edgeThickness > 0 ? panelScene.thicknessWanted : 0
        const definition = panelDefinition || ({})
        const across = Number((drawnMode === "vertical" ? definition.screenWidth : definition.screenHeight) || 0)
        return Math.max(edgeThickness, across > 0 ? Math.min(wanted, Math.floor(across / 2)) : wanted)
    }
    // How thick the bar's look asks it to be: taken once the scene knows, which
    // is told how thick the bar is.
    property real barWanted: 0
    Binding {
        target: root
        property: "barWanted"
        value: root.drawsBar ? panelScene.barThicknessWanted : 0
        delayed: true
    }
    // Whether the bar holds a widget that stands inside its look, as the bar
    // itself tells: not its launcher and spacers, nor the task managers, which
    // fill what room there is, nor the first power button and user switcher,
    // which are parts of the bar.
    readonly property bool barHoldsWidgets: {
        if (!drawsBar)
            return false
        const bare = ["", "kickoff", "kicker", "kickerdash", "panelspacer", "spacer", "marginsseparator", "taskmanager", "icontasks"]
        const parts = ["lock_logout", "userswitcher"]
        return Array.from((panelDefinition || ({})).barWidgets || []).some(function(widget) {
            const name = (String(widget).split(":")[1] || "").split(".").pop(), part = parts.indexOf(name)
            if (part >= 0)
                parts.splice(part, 1)
            return part < 0 && bare.indexOf(name) < 0
        })
    }
    // The dock's own row, from the panel's settings alone, as the dock widget
    // lays an edge panel's row out: its cell, and the room it keeps round its
    // icons for Magnification and the icon animation's travel
    // (motionRoom: how far a hovered icon hops or swells past its cell).
    readonly property var dockRow: {
        const source = panelDefinition || ({})
        const cell = LayoutEngine.edgeCellSize(Number(source.iconSize || 52))
        const name = String(source.iconAnimation || "none")
        let profile = source.animationProfile && source.animationProfile.id ? source.animationProfile : null
        const list = source.animationProfiles || []
        for (let index = 0; !profile && index < (list.length || 0); ++index) {
            const candidate = list[index]
            if (candidate && (candidate.id === name || (candidate.legacyNames || []).indexOf(name) >= 0))
                profile = candidate
        }
        // Idle rotate turns an icon over its stand on a 3D panel alone.
        if (profile && profile.id === "idle-rotate"
                && String(source.effectiveRendererTier || source.rendererTier || "") !== "true3d")
            profile = null
        const profiles = profile && profile.id ? [profile] : []
        const intensity = Number(source.animationIntensity || 1)
        const still = (source.reducedMotion !== undefined ? source.reducedMotion
            : (drawnGlobals || ({})).reducedMotion) === true
        const reach = still ? 0 : cell * MotionChannels.maximumDisplacement(profiles, intensity)
        const swell = still ? 1 : MotionChannels.maximumScale(profiles, intensity)
            * MotionChannels.maximumTurnReach(profiles, intensity)
        // A saved profile's copy carries no shared settings: the dock draws
        // it with the desktop's (drawnGlobals).
        const shared = drawnGlobals || ({})
        const magnified = source.magnificationEnabled !== undefined ? source.magnificationEnabled
            : shared.magnificationEnabled === true
        const magnification = source.magnification !== undefined ? source.magnification : shared.magnification
        return ({ cell: cell,
                  padding: Kirigami.Units.largeSpacing
                      + (magnified ? cell * Math.max(0, Number(magnification || 1.65) - 1) : 0)
                      + reach,
                  motionRoom: reach + cell * Math.max(0, swell - 1) / 2 })
    }

    // A bar keeps its icons off a blade's hilt, and so does its picture: they
    // start after one at the bar's end, which takes this much more of the bar
    // there, and part round one in the middle, for which the scene is told
    // where each group of them stands.
    readonly property bool drawsBar: drawsEdgePanel && edgeHost === "bar"
    readonly property real barHiltRoom: {
        if (!drawsBar || !panelScene.bladeHilt || panelScene.middleHilt)
            return 0
        const span = panelScene.hiltDrawnAtEnd ? null : panelScene.barHiltSpan
        const length = panelScene.hiltDrawnAtEnd ? panelScene.barHiltAtEnd : span ? Number(span[1]) : 0
        return length > 0 ? Math.max(0, length + panelScene.iconSpacing - dockRow.padding) : 0
    }
    // The same before what stands at the bar's other end.
    readonly property real barHiltEndRoom: drawsBar && panelScene.barHiltEndLength > 0
        ? Math.max(0, panelScene.barHiltEndLength + panelScene.iconSpacing - dockRow.padding) : 0
    readonly property var barGroupPlaces: {
        const places = ({})
        if (!drawsBar || !panelScene.middleHilt)
            return places
        let at = dockRow.padding
        for (const group of panelScene.barGroups) {
            places[group.id] = at
            at += Number(group.length || 0) + 2 * dockRow.padding + panelScene.iconSpacing
        }
        return places
    }

    readonly property var resolvedPanelDefinition:
        definitionForMode(panelDefinition, previewMode)
    readonly property var previewRuntimeState:
        runtimeForPreview(runtimeState)
    // A panel along an edge is drawn as a track from its first entry to its
    // last, so one with nothing on it drew nothing at all. Panel Studio shows
    // such a panel bare: laid out over a few empty places, with no icon in
    // them.
    property bool showBarePanel: false
    // Out of sight, as a card scrolled off its page: its motion rests.
    property bool resting: false
    readonly property var barePanelEntries: [
        { id: "bare-place-1", placeholder: true },
        { id: "bare-place-2", placeholder: true },
        { id: "bare-place-3", placeholder: true }
    ]
    readonly property var effectiveEntries: showBarePanel ? barePanelEntries
        : useProvidedEntries || (orderedEntries && orderedEntries.length > 0)
        ? orderedEntries : defaultEntries
    readonly property string activeRendererTier:
        panelScene.effectiveRendererTier
    readonly property bool fallbackApplied: panelScene.fallbackApplied
    readonly property string fallbackReason: panelScene.fallbackReason
    readonly property string rendererStatusText:
        activeRendererTier + (fallbackApplied
            ? " · " + (fallbackReason || "fallback") : "")
    // The collapse a viewer sees is the panel's own, drawn by PanelScene from
    // PanelMotionController. The preview used to fade and shrink the whole
    // card on its own, which meant a preset card could show a collapse the
    // desktop would never perform. These forward the scene's answer instead.
    readonly property real collapseProgress: panelScene.collapseProgress
    readonly property string presentationTrackForm:
        panelScene.presentationTrackForm
    readonly property string mechanismFallbackReason:
        panelScene.mechanismFallbackReason
    // A 3D scene drawn out of its box (scaled, tilted, moved) is fitted
    // whole, as the desktop shows it: its reach about the box's centre.
    readonly property var sceneDrawnBounds: panelScene.activeSurfaceRenderer
        && panelScene.activeSurfaceRenderer.drawnBounds !== undefined
        ? panelScene.activeSurfaceRenderer.drawnBounds : null
    // What a flat edge panel's picture shows, in the scene's coordinates:
    // its look along the panel, as thick as the panel, each icon's cell with
    // room for its stand, hologram and hover animation, and its glow. The
    // room the dock keeps across for Magnification, empty in a picture, is
    // left out. It is fitted whole and centred.
    readonly property rect edgeShownArea: {
        if (!drawsEdgePanel || sceneDrawnBounds)
            return Qt.rect(0, 0, 0, 0)
        const side = drawnMode === "vertical"
        const effect = panelScene.effectBounds
        const thick = drawnThickness > 0 ? drawnThickness : (side ? panelScene.width : panelScene.height)
        const middle = side ? panelScene.width / 2 - panelScene.rowShift.x : panelScene.height / 2 - panelScene.rowShift.y
        let left = side ? middle - thick / 2 : Number(effect.x)
        let right = side ? middle + thick / 2 : Number(effect.x) + Number(effect.width)
        let top = side ? Number(effect.y) : middle - thick / 2
        let bottom = side ? Number(effect.y) + Number(effect.height) : middle + thick / 2
        // A tree's buttons hang past the bar, into the screen.
        const past = panelScene.barButtonsPast, edge = panelScene.screenEdge
        if (past > 0) {
            if (edge === "left") right = Math.max(right, middle + thick / 2 + past)
            else if (edge === "right") left = Math.min(left, middle - thick / 2 - past)
            else if (edge === "top") bottom = Math.max(bottom, middle + thick / 2 + past)
            else top = Math.min(top, middle - thick / 2 - past)
        }
        // A bar runs on to a hilt at its end.
        const before = panelScene.surfaceSpanBefore, after = panelScene.surfaceSpanAfter
        if (side) {
            top = Math.min(top, -before)
            bottom = Math.max(bottom, panelScene.height + after)
        } else {
            left = Math.min(left, -before)
            right = Math.max(right, panelScene.width + after)
        }
        const room = panelScene.pedestalHeadroom
        const motion = Number(dockRow.motionRoom) || 0
        const cells = panelScene.entryRects || []
        for (let index = 0; index < cells.length; ++index) {
            const cell = cells[index]
            if (!(cell.width > 0 && cell.height > 0))
                continue
            left = Math.min(left, cell.x - Math.max(room.left, motion))
            right = Math.max(right, cell.x + cell.width + Math.max(room.right, motion))
            top = Math.min(top, cell.y - Math.max(room.top, motion))
            bottom = Math.max(bottom, cell.y + cell.height + Math.max(room.bottom, motion))
        }
        const glow = panelScene.edgeGlowBounds
        if (glow.width > 0 && glow.height > 0) {
            left = Math.min(left, glow.x)
            right = Math.max(right, glow.x + glow.width)
            top = Math.min(top, glow.y)
            bottom = Math.max(bottom, glow.y + glow.height)
        }
        return Qt.rect(left, top, right - left, bottom - top)
    }
    readonly property bool edgeFitted: edgeShownArea.width > 0 && edgeShownArea.height > 0
    readonly property real sceneSpanX: edgeFitted ? edgeShownArea.width
        : sceneDrawnBounds ? Math.max(panelScene.width,
        2 * Math.max(panelScene.width / 2 - sceneDrawnBounds.x,
                     sceneDrawnBounds.x + sceneDrawnBounds.width - panelScene.width / 2)) : panelScene.width
    readonly property real sceneSpanY: edgeFitted ? edgeShownArea.height
        : sceneDrawnBounds ? Math.max(panelScene.height,
        2 * Math.max(panelScene.height / 2 - sceneDrawnBounds.y,
                     sceneDrawnBounds.y + sceneDrawnBounds.height - panelScene.height / 2)) : panelScene.height
    // How far that shown area's middle lies from the scene's, which the
    // picture is moved by so that the area is centred in it.
    readonly property real sceneShiftX: edgeFitted
        ? panelScene.width / 2 - (edgeShownArea.x + edgeShownArea.width / 2) : 0
    readonly property real sceneShiftY: edgeFitted
        ? panelScene.height / 2 - (edgeShownArea.y + edgeShownArea.height / 2) : 0
    // The height a side panel's picture asks for: its length along the side
    // and what it shows past it. A top or bottom panel, a card and a free
    // panel ask for none (0) and are fitted to the room they are given.
    readonly property real naturalHeight: drawsEdgePanel && drawnMode === "vertical"
        ? Math.ceil(Math.max(Number(panelScene.effectBounds.height) || 0, edgeShownArea.height)) + 2 * contentMargin
        : 0
    readonly property real sceneFitScale: Math.max(0, Math.min(
        1,
        (width - contentMargin * 2) / Math.max(1, sceneSpanX),
        (height - contentMargin * 2) / Math.max(1, sceneSpanY)))
    readonly property alias panelSceneItem: panelScene
    readonly property alias sceneLayerItem: sceneLayer

    readonly property var defaultEntries: [
        {
            id: "preview-launcher",
            displayName: qsTr("Launcher"),
            iconName: "start-here-kde",
            running: false
        },
        {
            id: "preview-browser",
            displayName: qsTr("Browser"),
            iconName: "applications-internet",
            running: true,
            active: true,
            windowCount: 1
        },
        {
            id: "preview-files",
            displayName: qsTr("Files"),
            iconName: "system-file-manager",
            running: true,
            minimized: true,
            windowCount: 2
        },
        {
            id: "preview-terminal",
            displayName: qsTr("Terminal"),
            iconName: "utilities-terminal",
            running: false,
            badgeText: "2"
        }
    ]

    function listLike(value) {
        return Array.isArray(value) || (value !== null && typeof value === "object"
            && Number.isInteger(value.length) && value.length >= 0
            && typeof value.slice === "function")
    }

    function copied(value) {
        if (listLike(value)) {
            const result = []
            for (let index = 0; index < value.length; ++index)
                result.push(copied(value[index]))
            return result
        }
        if (value !== null && value !== undefined
                && typeof value === "object") {
            const result = {}
            const keys = Object.keys(value)
            for (let index = 0; index < keys.length; ++index)
                result[keys[index]] = copied(value[keys[index]])
            return result
        }
        return value
    }

    function definitionValue(definition, sectionName, key, flatKey,
                             fallback) {
        const source = definition || {}
        const section = source[sectionName]
        if (section && typeof section === "object"
                && section[key] !== undefined && section[key] !== null)
            return section[key]
        if (source[flatKey] !== undefined && source[flatKey] !== null
                && typeof source[flatKey] !== "object")
            return source[flatKey]
        return fallback
    }

    function setDefinitionValue(definition, sectionName, key, flatKey,
                                value) {
        if (definition[sectionName]
                && typeof definition[sectionName] === "object") {
            const section = copied(definition[sectionName])
            section[key] = value
            definition[sectionName] = section
        } else {
            definition[flatKey] = value
        }
    }

    function modeOf(mode) {
        return ["horizontal", "vertical", "free"].includes(String(mode)) ? String(mode) : defaultPreviewMode()
    }

    function defaultPreviewMode() {
        const edge = String(definitionValue(
            panelDefinition, "placement", "edge", "edge", "bottom"))
        if (edge === "free")
            return "free"
        return edge === "left" || edge === "right"
            ? "vertical" : "horizontal"
    }

    function definitionForMode(definition, mode) {
        const result = Object.assign({}, definition || {})
        // Qt's own lists, which are not JavaScript arrays, are made into
        // them. The parts changed below are copied as they are changed.
        for (const key of Object.keys(result))
            if (listLike(result[key]) && !Array.isArray(result[key]))
                result[key] = copied(result[key])
        // The desktop's shared switches, where a saved profile's copy has none.
        for (const key of ["showReflections", "showIndicators", "reducedMotion"]) {
            const shared = (drawnGlobals || ({}))[key]
            if (result[key] === undefined && shared !== undefined)
                result[key] = shared
        }
        const normalizedMode = modeOf(mode)
        let layout = "horizontal"
        let edge = "bottom"
        if (normalizedMode === "vertical") {
            layout = "vertical"
            edge = "left"
        } else if (normalizedMode === "free") {
            const configuredLayout = String(definitionValue(
                result, "layout", "pathType", "layout", "circular"))
            layout = root.useProvidedEntries ? configuredLayout
                : ["", "adaptive", "horizontal", "vertical"]
                .includes(configuredLayout) ? "circular" : configuredLayout
            edge = "free"
        }
        setDefinitionValue(result, "layout", "pathType", "layout", layout)
        setDefinitionValue(result, "placement", "edge", "edge", edge)
        // A panel along a screen edge: on the edge it stands on, its row laid
        // out as the dock lays it out (still as a bottom or a left one).
        if (drawsEdgePanel && normalizedMode !== "free") {
            result.screenEdge = edgePanelEdge
            setDefinitionValue(result, "iconStyle", "size", "iconSize", dockRow.cell)
            setDefinitionValue(result, "layout", "padding", "layoutPadding", dockRow.padding)
            setDefinitionValue(result, "layout", "scale", "layoutScale", 1)
            setDefinitionValue(result, "layout", "angle", "layoutAngle", 0)
        }
        return result
    }

    function runtimeForPreview(state) {
        const result = copied(state || {})
        result.hoveredEntry = hoveredEntry
        result.hovered = hoveredEntry >= 0 || iconState === "hover"
            || (animateRotation && previewHover.hovered)
        result.presentationState = presentationState
        result.transitionState = transitionState
        result.presentationProgress = presentationProgress
        return result
    }

    function iconValue(key, flatKey, fallback) {
        const style = iconStyleDefinition || {}
        if (style[key] !== undefined && style[key] !== null)
            return style[key]
        return definitionValue(
            panelScene.settings, "iconStyle", key, flatKey, fallback)
    }

    function animationValue(key, flatKey, fallback) {
        const profiles = animationProfiles || {}
        if (profiles[key] !== undefined && profiles[key] !== null)
            return profiles[key]
        return definitionValue(
            panelScene.settings, "animation", key, flatKey, fallback)
    }

    function stateEnabled(state, index) {
        return index === stateEntry && iconState === state
    }

    implicitWidth: 420
    implicitHeight: 180
    clip: true

    HoverHandler { id: previewHover }

    Item {
        id: sceneLayer

        anchors.centerIn: parent
        anchors.horizontalCenterOffset: root.sceneShiftX * root.sceneFitScale
        anchors.verticalCenterOffset: root.sceneShiftY * root.sceneFitScale
        width: panelScene.width
        height: panelScene.height
        scale: root.sceneFitScale

        PanelScene {
            id: panelScene

            panelDefinition: root.resolvedPanelDefinition
            runtimeState: root.previewRuntimeState
            orderedEntries: root.effectiveEntries
            hostCapabilities: root.hostCapabilities
            themeDefinition: root.themeDefinition
            iconStyleDefinition: root.iconStyleDefinition
            animationProfiles: root.animationProfiles
            entryDelegate: previewIconDelegate
            entryInteractionEnabled: false
            sceneResting: root.resting
            geometryCompatibilityProfile: "canonical"
            rotationAnimationEnabled: root.animateRotation
            // A panel along an edge as thick as the dock widget gives it: a
            // Plasma panel its own thickness, a bar the depth its look spans.
            panelThickness: root.edgeHost === "plasma" ? root.drawnThickness : 0
            setThickness: root.edgeHost === "plasma" ? root.edgeThickness : 0
            // A Plasma-held panel filling its edge or set to a length (Fit
            // content off) runs it, as the dock does.
            panelLength: root.edgeHost === "plasma" && root.drawsEdgePanel
                && (root.panelDefinition || ({})).dynamic === false
                ? Math.max(0, root.plasmaPanelLength - madeDecorationAlong) : 0
            surfaceSpanThickness: root.edgeHost === "bar" ? root.drawnThickness : 0
            barSetThickness: root.edgeHost === "bar" ? root.edgeThickness : 0
            barHasWidgets: root.barHoldsWidgets
            barEmptyRoom: !root.barHoldsWidgets
            surfaceSpanBefore: hiltDrawnAtEnd ? 0 : root.barHiltRoom
            surfaceSpanAfter: hiltDrawnAtEnd ? root.barHiltRoom : root.barHiltEndRoom
            segmentPlaces: root.barGroupPlaces
            barVertical: root.drawsEdgePanel && root.drawnMode === "vertical"
            entryDelegateContext: ({
                preview: true,
                hostKind: root.previewMode === "free" ? "free" : "native"
            })
        }
    }

    Component {
        id: previewIconDelegate

        IconScene {
            id: previewIcon

            readonly property var previewEntry: parent.sceneEntry || ({})
            readonly property int previewIndex: parent.sceneIndex

            anchors.fill: parent
            entry: previewEntry
            iconStyleDefinition: root.iconStyleDefinition
            logicalSize: Number(parent.sceneGeometry.iconSize || width)
            tileSettings: panelScene.settings
            pedestalOnPath: panelScene.pedestalOnPath
            standPiece: panelScene.standPiece
            // Icons on a decoration stand bare, as on the desktop.
            panelDecorated: panelScene.wearsDecoration
            screenEdge: panelScene.screenEdge
            standsOnPanel: true
            panelThickness: panelScene.freeHost ? 0 : root.edgeThickness > 0 ? (root.drawsBar ? root.drawnThickness : root.edgeThickness)
                : panelScene.verticalLayout ? panelScene.width : panelScene.height
            tileShape: String(root.iconValue(
                "shape", "iconShape", "rounded"))
            appearance: String(root.iconValue(
                "appearance", "appearance", "glass"))
            showReflection: Boolean(root.iconValue(
                "showReflection", "showReflections", false))
            showIndicator: Boolean(root.iconValue(
                "showIndicator", "showIndicators", true))
            vertical: !panelScene.freeHost && panelScene.verticalLayout
            hovered: previewIndex === root.hoveredEntry
                || root.stateEnabled("hover", previewIndex)
            pressed: root.stateEnabled("pressed", previewIndex)
            active: Boolean(previewEntry.active)
                || root.stateEnabled("active", previewIndex)
            running: Boolean(previewEntry.running)
                || root.stateEnabled("running", previewIndex)
            minimized: Boolean(previewEntry.minimized)
                || root.stateEnabled("minimized", previewIndex)
            urgent: Boolean(previewEntry.attention || previewEntry.urgent)
                || root.stateEnabled("urgent", previewIndex)
            launching: Boolean(previewEntry.launching)
                || root.stateEnabled("launching", previewIndex)
            disabled: Boolean(previewEntry.disabled)
                || root.stateEnabled("disabled", previewIndex)
            dropTarget: root.stateEnabled("drop", previewIndex)
            editMode: root.stateEnabled("edit", previewIndex)
            indicatorStyle: root.indicatorStyleDefinition
            reducedMotion: Boolean(root.animationValue(
                "reducedMotion", "reducedMotion", true))
            meshVisualActive: Boolean(parent.sceneMeshActive)
            solidDepth: Number(parent.sceneIconDepth || 0)
            solidRelief: String(parent.sceneIconRelief || "auto")
            solidOnFlat: Boolean(parent.sceneIconSolidOnFlat)
            solidTurn: Number(parent.sceneIconTurn || 0)
            solidLighting: Number(parent.sceneIconLighting === undefined ? 0.5 : parent.sceneIconLighting)
            glyphMotion: parent.sceneGlyphMotion || ({})
            tileMotion: parent.sceneTileMotion || ({})
            indicatorMotion: parent.sceneIndicatorMotion || ({})
        }
    }
}
