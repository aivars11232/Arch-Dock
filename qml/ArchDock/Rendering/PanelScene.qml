import QtQuick
import QtQuick.Window
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0
import ArchDock.Input 1.0
import "PlatformGeometry.js" as PlatformGeometry
import "LayoutEngine.js" as LayoutEngine
import "DecorationScene.js" as DecorationScene
import "WidgetGlass.js" as WidgetGlassRules
import "SymbolStyles.js" as SymbolStyleRules

// The shared panel renderer. Given a panel's definition, its runtime state,
// its entries and what the host and theme allow, it lays the entries out
// (LayoutEngine), draws the surface with the right renderer (procedural 2D,
// skinned 2D, baked 2.5D or true 3D, through PanelSurfaceLoader), animates
// opening and closing, rotation and icon motion, and reports what the host
// needs: entry rectangles, input region, popup anchors and the folder curve.
// The native applet, the free applet, Panel Studio's preview and preset
// cards all draw panels through it, so they cannot drift apart.
Item {
    id: root

    property var panelDefinition: ({})
    property var runtimeState: ({})
    property var orderedEntries: []
    property var hostCapabilities: ({})
    property var themeDefinition: ({})
    property var iconStyleDefinition: ({})
    property var animationProfiles: ({})
    // The definition's settings and the icons' motion, each of which tells of
    // its own change: what is drawn from one is worked out again when that
    // one changes, not with every new definition. The records are asked for
    // their source first: while the scene is being made, that is what hands
    // it to them, before anything is worked out from them.
    SettingsRecord { id: settingsRecord; source: root.panelDefinition }
    SettingsRecord { id: motionRecord; source: root.animationProfiles }
    readonly property QtObject settings: { settingsRecord.source; return settingsRecord.values }
    readonly property QtObject motionSettings: { motionRecord.source; return motionRecord.values }
    property var screenBounds: ({ x: 0, y: 0, width: 0, height: 0 })
    property var availableBounds: ({ x: 0, y: 0, width: 0, height: 0 })
    property Component entryDelegate: null
    property bool entryInteractionEnabled: true
    // Set by the host when the panel cannot be seen - hidden window, concealed
    // by auto-hide, or drawn at zero opacity. Continuous motion stops while it
    // is true. The default is false so a host that reports nothing still
    // animates rather than silently freezing.
    property bool sceneConcealed: false
    // Set by the host while the panel stays in place but cannot be seen:
    // covered by windows, or in a bar that has hidden at its edge. Only its
    // motion rests; it is drawn as it is and takes input as before, so it is
    // whole and answers at once the moment it shows again.
    property bool sceneResting: false
    readonly property bool sceneShown: !sceneConcealed && visible && opacity > 0
        && (!Window.window || Window.window.visible)
    readonly property bool entriesAnimatable: sceneShown && !sceneResting
    // What moves on the icons themselves rests also while none of them can be
    // seen: all in their blade's hilt, or clipped away on a closed panel.
    readonly property bool entriesMoving: entriesAnimatable && !(bladeClosed && bladesOut <= 0) && !entriesClippedAway
    // Read once the state has settled: as a panel begins to close it counts as
    // closed for a moment, before its progress starts, and every motion would
    // begin anew.
    property bool entriesClippedAway: false
    function settleClip() {
        entriesClippedAway = entryClipActive && (entryClipRect.width <= 0 || entryClipRect.height <= 0)
    }
    onEntryClipRectChanged: Qt.callLater(settleClip)
    // Set by the host while the panel is away at its screen edge: hidden by
    // Plasma, or in a bar that has hidden itself.
    property bool hiddenAway: false
    // A blade of light opens as a hidden panel shows itself: its hilt is seen
    // first, then the blade shoots out of it with the icons riding on it. Away,
    // the panel stands ready with the hilt alone.
    readonly property bool bladeOpens: !freeHost && decorationAnimated && !reducedMotion
        && Boolean((DecorationCatalogue.decoration(panelDecoration) || ({})).hilt)
    // A panel that rests collapsed and wears a blade of light rests as its
    // hilt alone, whole and where it stands on the open panel; nothing is
    // squeezed. It opens as the light shoots out of the hilt with the icons
    // on it, and closes as the light goes back in.
    readonly property bool bladeCollapses: collapseMechanism !== "open" && surfaceLoader.decorationBlades.length > 0
    readonly property bool bladeClosed: bladeCollapses && presentationState === "collapsed"
    property real bladesOut: 1
    onBladesOutChanged: if (bladesOut >= 1 && surfaceToneAwaited) surfaceToneTimer.restart()
    onHiddenAwayChanged: {
        if (!hiddenAway) hiltShownAt = Date.now()
        openBlades()
    }
    onBladeOpensChanged: openBlades()
    onBladeClosedChanged: openBlades()
    // A panel at rest whose blades only now are known, its decoration just
    // made, was never open: it stands closed at once.
    onBladeCollapsesChanged: {
        if (!bladeCollapses || presentationState !== "collapsed") return
        bladeOpening.stop()
        bladeClosing.stop()
        bladesOut = 0
    }
    // How long the hilt is seen before its light, and since when it is.
    readonly property int hiltFirst: 160
    property double hiltShownAt: 0
    function openBlades() {
        bladeOpening.stop()
        bladeClosing.stop()
        if (hiddenAway && bladeOpens) {
            bladesOut = 0
        } else if (bladeClosed) {
            if (reducedMotion || !sceneShown) bladesOut = 0
            else if (bladesOut > 0) bladeClosing.start()
        } else if (reducedMotion || !(bladeOpens || bladeCollapses)) {
            bladesOut = 1
        } else if (bladesOut < 1) {
            hiltPause.duration = Math.max(0, Math.min(hiltFirst, hiltShownAt + hiltFirst - Date.now()))
            bladeOpening.start()
        }
    }
    SequentialAnimation {
        id: bladeOpening
        PauseAnimation { id: hiltPause; duration: root.hiltFirst }
        NumberAnimation {
            target: root
            property: "bladesOut"
            to: 1
            duration: 380
            easing.type: Easing.OutCubic
        }
    }
    NumberAnimation {
        id: bladeClosing
        target: root
        property: "bladesOut"
        to: 0
        duration: 260
        easing.type: Easing.InCubic
    }
    readonly property var noBladeRide: ({ x: 0, y: 0, share: 1 })

    // ---- A blade's hilt --------------------------------------------------
    // Icons stand on the light, never on the hilt it comes out of; a bar's
    // widgets may stand on it. A hilt at the band's start lies before the
    // first icon already, and a bar starts its icons after it (barHiltEnd).
    // One in the middle parts the row there, and is not drawn on a layout
    // whose icons cannot part (DecorationScene.wornOn). A Möbius strip in 3D
    // wears no decoration at all.
    // Every other decoration has what takes its place in a bar alone
    // (PanelButtons, `handle`): where the bar's application launcher and power
    // button stand, side by side at one of its ends or one at each, made as
    // parts of the look. A skin along a bar has them on its end pieces, and any
    // other bar on its round ends.
    readonly property var bladeHilt: inBar && String(resolvedRendererTier) === "skinned2d" && skinMetadataUsable
        ? DecorationScene.buttonsOnSkin(DecorationCatalogue.skin(themeId), activeThemeSlice, activeThemeContentRegion,
                                        { hiltEnd: hiltSide, hiltHold: buttonHold, hiltPieces: hiltPieceList,
                                          icon: 2 * iconSize * layoutScale * lookIconFit / Math.max(1, surfaceSpanThickness) })
        : panelDecoration.length && ["procedural2d", "true3d"].includes(String(resolvedRendererTier))
        ? (barFit ? hiltAlongBar()
                  : DecorationScene.hiltAsAsked(DecorationCatalogue.decoration(panelDecoration) || null,
                                                { hiltEnd: hiltSide, hiltHold: buttonHold, hiltPieces: inBar ? hiltPieceList : null })
           || ({})).hilt || null
        : onPlainBand ? DecorationScene.buttonsOnBand((surfaceBand - 4) / (surfaceBand / 2), 4 / (surfaceBand / 2),
                                                      { hiltEnd: hiltSide, hiltHold: buttonHold, hiltPieces: hiltPieceList }) : null
    // A decoration in a bar as its picture will be made there (DecorationJob):
    // the bar is laid out by this until the first picture says.
    function hiltAlongBar() {
        const worn = DecorationScene.atEdge(DecorationCatalogue.decoration(panelDecoration) || null, true)
        const half = surfaceSpanThickness / 2 - DecorationReach.barMargin
        return DecorationScene.hiltAsAsked(DecorationScene.alongBar(worn, worn && worn.bar ? barForm : null, barFit.halfWidth, []),
            { hiltEnd: hiltSide, hiltHold: buttonHold, hiltPieces: hiltPieceList, down: verticalLayout,
              out: { x: screenEdge === "left" ? 1 : screenEdge === "right" ? -1 : 0, y: screenEdge === "top" ? 1 : screenEdge === "bottom" ? -1 : 0 },
              room: { out: (half + barFit.toEdge) / barFit.halfWidth, in: (half - barFit.toEdge) / barFit.halfWidth },
              icon: barFit.icon / barFit.halfWidth })
    }
    // A bar with no decoration and no skin has them on its round ends.
    readonly property bool onPlainBand: inBar && surfaceSpanned && surfaceBand > 8 && !panelDecoration.length
        && String(resolvedRendererTier) === "procedural2d"
    readonly property bool barButtons: bladeHilt !== null && bladeHilt.handle === true
    // Side by side ("together"), one at each end ("both"), or as the look has
    // them ("").
    readonly property string buttonHold: ["together", "both"].includes(String(settings.panelDecorationButtons || ""))
        ? String(settings.panelDecorationButtons) : ""
    readonly property bool middleHilt: bladeHilt !== null && bladeHilt.at === "middle"
        && DecorationScene.partsRoundHilt(layoutPath)
        && !(layoutPath === "mobius" && String(resolvedRendererTier) === "true3d")
    // Where the viewer has it: a single blade's at the panel's start or end, a
    // twin one's a share of the way along the panel. As the panel is set, or as
    // the hilt was just slid by hand (hiltSlid), until the panel says the same.
    property var hiltSlid: null
    readonly property string hiltSideSet: String(settings.panelDecorationHandleSide || "") === "end" ? "end" : "start"
    readonly property real hiltPlaceSet: {
        const place = settings.panelDecorationHandlePlace
        return typeof place === "number" && isFinite(place) ? Math.max(0.001, Math.min(0.999, place)) : 0.5
    }
    // Only a panel with two ends has it at the other one.
    readonly property bool hasTwoEnds: ["horizontal", "vertical", "adaptive", "diagonal", "arc", "semicircle", "fan",
                                        "radial", "ribbon", "horizontal-curve", "vertical-curve"].includes(layoutPath)
    readonly property string hiltSide: !hasTwoEnds ? "start" : hiltSlid && hiltSlid.side ? hiltSlid.side : hiltSideSet
    readonly property real hiltPlace: hiltSlid && hiltSlid.place > 0 ? hiltSlid.place : hiltPlaceSet
    onHiltSideSetChanged: if (!hiltHeld) hiltSlid = null
    onHiltPlaceSetChanged: if (!hiltHeld) hiltSlid = null
    // What is seen on the way: where one at the panel's end is between that and
    // the other, 0 with the side "start" and 1 with "end". It goes with the
    // pointer that holds it, and rolls to its place when that lets go or the
    // side is set another way. How it looks is one of three ways of the panel's
    // look (ButtonSlides.slidesOf).
    property real hiltShare: 0
    readonly property real hiltHome: hiltSide === "end" ? 1 : 0
    readonly property bool hiltGoesOver: bladeHilt !== null && bladeHilt.at !== "middle" && hasTwoEnds
    readonly property string hiltWay: String(settings.panelDecorationSlide || "first")
    readonly property var hiltSlideWay: bladeHilt === null ? null : bladeHilt.plain ? ({})
        : ButtonSlides.slideOf(panelDecoration, hiltWay, String((decorationChoices || ({})).light || ""), bladeHilt.skin ? DecorationCatalogue.skin(themeId) : null)
    // Only what changes on a look that was there before is seen on its way: not
    // what a panel starts with, nor its saved settings coming in, nor another look.
    readonly property string hiltLook: settings.builtInDefaults === true ? "" : panelDecoration + "\n" + themeId
    property string hiltLookSeen: ""
    function seeHiltLook() { hiltLookSeen = hiltLook }
    onHiltLookChanged: {
        hiltSample.stop()
        hiltRolls.stop()
        hiltShare = hiltHome
        Qt.callLater(root.seeHiltLook)
    }
    // (Nor anything on a panel that is closed, or closing.)
    readonly property bool hiltShut: bladesOut < 1 || collapseProgress > 0
    onHiltShutChanged: {
        if (!hiltShut || hiltHeld) return
        hiltSample.stop()
        rollHilt()
    }
    readonly property bool hiltAtOnce: reducedMotion || !sceneShown || hiltShut || hiltLook === "" || hiltLookSeen !== hiltLook
    onHiltHomeChanged: rollHilt()
    onHiltGoesOverChanged: rollHilt()
    function rollHilt() {
        if (hiltHeld || hiltSample.running) return
        hiltRolls.stop()
        if (!hiltGoesOver || hiltAtOnce) {
            hiltShare = hiltHome
            return
        }
        if (hiltShare === hiltHome) return
        const own = hiltSlideWay || ({}), whole = hiltShare === 1 - hiltHome
        hiltRolls.from = hiltShare
        hiltRolls.to = hiltHome
        hiltRolls.duration = (260 + 720 * Math.abs(hiltHome - hiltShare)) / Number(own.pace || 1)
        hiltRolls.easing.type = own.spring ? Easing.OutBack : whole ? Easing.InOutCubic : Easing.OutCubic
        hiltRolls.start()
    }
    NumberAnimation {
        id: hiltRolls
        target: root
        property: "hiltRolled"
    }
    // (One with a spring in it runs against the panel's end and back a little.)
    property real hiltRolled: 0
    onHiltRolledChanged: hiltShare = hiltRolled < 0 ? -hiltRolled : hiltRolled > 1 ? 2 - hiltRolled : hiltRolled
    // Another way chosen is shown once: there and back, or a little to either
    // side of the middle. Nothing is made anew for that.
    property real hiltNudged: 0
    onHiltWayChanged: {
        if (hiltAtOnce || hiltHeld || !bladeHilt || (barButtons && !hiltPieceList.length)) return
        hiltSample.stop()
        hiltRolls.stop()
        hiltSample.start()
    }
    SequentialAnimation {
        id: hiltSample
        readonly property int time: 950 / Number((root.hiltSlideWay || ({})).pace || 1)
        ParallelAnimation {
            NumberAnimation { target: root; property: "hiltRolled"; from: root.hiltHome; to: root.hiltGoesOver ? 1 - root.hiltHome : root.hiltHome; duration: hiltSample.time; easing.type: Easing.InOutCubic }
            NumberAnimation { target: root; property: "hiltNudged"; from: 0; to: root.hiltGoesOver ? 0 : -1; duration: hiltSample.time; easing.type: Easing.InOutCubic }
        }
        NumberAnimation { target: root; property: "hiltNudged"; to: root.hiltGoesOver ? 0 : 1; duration: root.hiltGoesOver ? 200 : 1.4 * hiltSample.time; easing.type: Easing.InOutCubic }
        ParallelAnimation {
            NumberAnimation { target: root; property: "hiltRolled"; to: root.hiltHome; duration: hiltSample.time; easing.type: Easing.InOutCubic }
            NumberAnimation { target: root; property: "hiltNudged"; to: 0; duration: hiltSample.time; easing.type: Easing.InOutCubic }
        }
        onStopped: {
            root.hiltNudged = 0
            root.rollHilt()
        }
    }
    // Where they are on the panel now, [{ along, radius, much }], for what
    // stands on it to make room: how much of something `length` long at `along`
    // is seen beside them. On a single blade's light it goes with that, into
    // the hilt and out of it again: how far it is moved, and how much is seen.
    readonly property var hiltPasses: skinSlide.item ? skinSlide.item.passes : (surfaceLoader.decorationItem || ({})).slidePlaces || []
    function besideHilt(along, length) {
        let seen = 1
        for (const own of hiltPasses)
            seen *= 1 - own.much * ButtonSlides.eased((own.radius + 0.75 * length - Math.abs(own.along - along)) / Math.max(1, 0.7 * length))
        return seen
    }
    readonly property bool hiltCarries: hiltPasses.length === 1 && hiltPasses[0].ride !== undefined
    function hiltRide(along, length, whole) {
        return hiltCarries ? hiltPasses[0].ride(along, length, whole === true) : ({ shift: 0, share: besideHilt(along, length) })
    }
    function entryRide(x, y, size) {
        const own = hiltRide(verticalLayout ? y : x, size)
        return { x: verticalLayout ? 0 : own.shift, y: verticalLayout ? own.shift : 0, share: own.share }
    }
    // Set by the dock: what stands on the hilt in a bar, from where the bar
    // starts on, as text ([{icon, button}]): the icon of its application
    // launcher, and with `button` that of Plasma's power widget or its user
    // switcher. They are pieces of the hilt, its end at the bar's end or its
    // middle in the middle.
    property string hiltPieces: "[]"
    readonly property var hiltPieceList: JSON.parse(hiltPieces || "[]")
    // Set by the dock: how those move under the pointer, { hover, click, pace }
    // (ButtonPictures; null: not at all), which of them that is on and which is
    // pressed (-1: none).
    property var buttonMotion: null
    property int buttonPointed: -1
    property int buttonPressed: -1
    // Where one of those the dock itself draws, a plain bar's launcher, is on
    // its way to the other end.
    readonly property var buttonStill: ({ x: 0, y: 0, scale: 1, opacity: 1 })
    function buttonStanding(index) { return skinSlide.item && index >= 0 ? skinSlide.item.standing(index) : buttonStill }
    // The buttons that come out of one of them now, and which that is
    // (PanelDecoration2D).
    property var buttonsOut: null
    property int buttonOpened: -1
    // What only the panel's own surface wears, not its stands.
    readonly property var surfaceDecorationChoices: {
        if (!bladeHilt || bladeHilt.skin || bladeHilt.plain) return decorationChoices
        const own = ({})
        if (barButtons ? bladeHilt.drawn : hiltPieceList.length && bladeHilt.launcher) own.hiltPieces = hiltPieceList
        if (barButtons && bladeHilt.drawn && buttonHold.length) own.hiltHold = buttonHold
        if (barButtons ? bladeHilt.drawn && hiltSide === "end" : bladeHilt.at === "end") own.hiltEnd = "end"
        return Object.keys(own).length ? Object.assign({}, decorationChoices, own) : decorationChoices
    }
    // Half the hilt's length, with icons `icon` large: the band is as wide as
    // the renderers make it. (A blade fills little of it, so an edge panel
    // that holds the icons holds it whole.)
    function hiltHalfLength(icon) {
        if (!middleHilt) return 0
        return Number(bladeHilt.mouth) * (barFit ? barFit.halfWidth : Math.max(6, icon / 1.7))
    }
    // Where a bar's buttons are drawn on its look (DecorationScene.buttonPlaces),
    // once they are, and how far in from the bar's ends they reach.
    readonly property var buttonsDrawn: barButtons ? surfaceLoader.decorationButtons : null
    readonly property real buttonHalf: {
        if (bladeHilt && bladeHilt.skin) return surfaceSpanThickness / 2
        if (bladeHilt && bladeHilt.plain) return surfaceBand / 2
        const decoration = surfaceLoader.decorationItem, baker = decoration ? decoration.baker : null
        return baker && baker.drawnHalfWidth > 0 ? Number(baker.drawnHalfWidth)
            : barFit ? barFit.halfWidth : Math.max(6, iconSize * layoutScale / 1.7)
    }
    readonly property real buttonMargin: Number((surfaceLoader.decorationItem || ({})).barMargin || 0)
    // How far past the bar into the screen they, and the shoots its icons hang
    // from, reach.
    readonly property real barButtonsPast: barButtons || barFit && barFit.hung ? Number((surfaceLoader.decorationItem || ({})).buttonsPast || 0) : 0
    readonly property var buttonHoldsDrawn: {
        if (!barButtons) return ({ start: 0, end: 0 })
        const reach = function(end) {
            const own = buttonsDrawn ? Number(buttonsDrawn.hold[end])
                : bladeHilt.hold[end] !== null ? (bladeHilt.hold[end] + bladeHilt.past[end]) * buttonHalf : 0
            return own > 0 ? Math.ceil(own + buttonMargin) : 0
        }
        return ({ start: reach("start"), end: reach("end") })
    }
    // The icons stand clear of them, and the look is drawn round the icons: a
    // look drawn anew round icons a tenth of a pixel away holds its buttons a
    // tenth of a pixel differently, which moved the icons again, for ever.
    // They keep the room they have until it is out by more than a pixel.
    property var buttonHolds: ({ start: 0, end: 0 })
    onButtonHoldsDrawnChanged: holdButtons()
    function holdButtons() {
        const drawn = buttonHoldsDrawn, held = buttonHolds
        if (["start", "end"].some(place => Math.abs(drawn[place] - held[place]) > (drawn[place] > 0 ? 1 : 0)))
            buttonHolds = drawn
    }
    // How much of the row a middle hilt keeps free, from the middle of the
    // icon on one side to the other's, the row drawn at `scale`.
    function hiltRoomAt(scale) {
        if (!middleHilt || (inBar && !barHiltParts)) return 0
        const icon = iconSize * scale
        return 2 * hiltHalfLength(icon) + icon + Math.max(4, iconSpacing * scale)
    }
    function segmentHiltAt(scale) {
        const room = hiltRoomAt(scale)
        return room > 0 ? ({ room: room, segment: inBar ? barHiltGroup : "", before: hiltBefore }) : null
    }
    // How many of the icons it parts stand before it, once it is slid out of
    // the middle of a straight row; -1 in the middle. Of a bar's icons, the
    // parted group's.
    readonly property bool rowSlides: ["horizontal", "vertical", "adaptive"].includes(layoutPath)
    readonly property int hiltBefore: !middleHilt ? -1 : inBar ? (barHiltParts ? barHiltBefore : -1)
        : rowSlides && hiltPlace !== 0.5 && rowEntryCount > 1
            ? Math.max(1, Math.min(rowEntryCount - 1, Math.round(hiltPlace * rowEntryCount))) : -1

    // Along a bar the hilt stands where no icons do: on free room, as near
    // the bar's middle as there is some long enough; else under its widgets;
    // and only in a bar full of icons between them, their group parted
    // (barHiltParts, barHiltGroup). -1: in the middle, or no such hilt.
    // Set by the bar: where its widgets stand along it, and how much room
    // each asks for ([from, to, asks] each).
    property var barWidgetSpans: []
    // Set by the bar: where the bubbles of glass its widgets stand on lie, in
    // the bar's own coordinates ({ x, y, width, height } each), and whether they
    // are told for a bar that runs from its end `back`.
    property var barGlassPlaces: []
    // Set by the bar: whether it holds a clock, a tray or any other widget that
    // stands inside its look.
    property bool barHasWidgets: false
    // Set by the dock: whether it keeps one icon's room for its sign while it
    // holds no icon. Among widgets nothing is left where the last icon was.
    property bool barEmptyRoom: true
    property real barHiltAt: -1
    property bool barHiltParts: false
    property string barHiltGroup: ""
    property int barHiltBefore: -1
    readonly property real barLength: surfaceSpanBefore + surfaceSpanAfter + (verticalLayout ? height : width)
    readonly property string barHiltKey: inBar && middleHilt && surfaceSpanned
        ? JSON.stringify([barLength, barGroups, segmentPlaces, barWidgetSpans, hiltHalfLength(iconSize * layoutScale),
                          hiltPlace]) : ""
    onBarHiltKeyChanged: Qt.callLater(placeBarHilt)
    // Set by the dock: the length the bar is set to, 0 for one that fits
    // what it holds.
    property real barSetLength: 0
    // What decides whether the icons leave room for the hilt: the bar's set
    // length, how many icons stand in each group and how large, and what
    // the widgets ask for. Parting a group changes none of it, though it
    // changes where everything stands and may make the bar longer.
    readonly property string barHiltContent: inBar && middleHilt ? JSON.stringify([
        barSetLength, (laidEntries || []).map(function(entry) { return String(entry.segmentId || "") }),
        iconSize * layoutScale, iconSpacing, hiltHalfLength(iconSize * layoutScale),
        (barWidgetSpans || []).map(function(span) { return Math.round(Number(span[2]) || 0) })]) : ""
    onBarHiltContentChanged: Qt.callLater(placeBarHilt)
    // What a group was last parted for, and the longest bar tried for it.
    property string barHiltPartedFor: ""
    property real barHiltTriedLength: 0
    // Where the groups stood as one closed up: the bar moves what stands
    // after it only a frame later, and until then nothing is parted again.
    property string barHiltClosedPlaces: ""
    Timer {
        id: barHiltSettle
        interval: 100
        onTriggered: root.placeBarHilt()
    }
    function placeBarHilt() {
        if (barHiltKey.length === 0) {
            barHiltParts = false
            barHiltAt = -1
            return
        }
        const half = hiltHalfLength(iconSize * layoutScale), gap = Math.max(4, iconSpacing / 2)
        const room = { from: 0, to: barLength, half: half + gap }
        // The hilt may stand over the sign an empty dock keeps, unless the bar
        // has no other room for it and grows, as for one icon alone.
        const noIcons = rowEntryCount === 0
        const overSign = noIcons && !barHiltParts && DecorationScene.freePlace(barWidgetSpans || [], room, barHiltAt) >= 0
        const groups = []
        for (const group of overSign ? [] : barGroups) {
            const place = Number((segmentPlaces || ({}))[group.id])
            if (isFinite(place))
                groups.push({ id: group.id, from: place, to: place + Number(group.length || 0),
                              count: Number(group.count || 1), slot: Number(group.slot || 1) })
        }
        if (hiltPlace !== 0.5) {
            slideBarHilt(groups, half + gap)
            return
        }
        barHiltBefore = -1
        barHiltHeldBy = null
        const icons = groups.map(function(group) { return [group.from, group.to] })
        let at = DecorationScene.freePlace(icons.concat(barWidgetSpans || []), room, barHiltAt)
        // Under widgets only in a bar that has no room for its icons to part.
        if (at < 0 && !barRoomToPart(groups)) at = DecorationScene.freePlace(noIcons ? [] : icons, room, barHiltAt)
        if (at >= 0) {
            barHiltParts = false
            barHiltAt = at
            return
        }
        // A parted group stands as long as the hilt's gap makes it, and
        // everything after it farther on. Where the icons may leave room
        // for the hilt without that gap, the group closes up once for each
        // change and the bar is looked at again as it then stands.
        if (barHiltParts) {
            const extra = barGroups.reduce(function(sum, group) { return sum + Number(group.hiltExtra || 0) }, 0)
            const whole = groups.reduce(function(sum, group) { return sum + group.to - group.from }, 0) - extra
            // A bar the gap made longer shrinks by it again.
            const length = Math.min(barLength, Math.max(barSetLength, barLength - extra))
            if ((barHiltContent !== barHiltPartedFor || barLength > barHiltTriedLength + 1)
                    && length - whole >= 2 * (half + gap)) {
                barHiltPartedFor = barHiltContent
                barHiltTriedLength = barLength
                barHiltClosedPlaces = JSON.stringify(segmentPlaces)
                barHiltSettle.restart()
                barHiltParts = false
                return
            }
        } else if (barHiltSettle.running && JSON.stringify(segmentPlaces) === barHiltClosedPlaces) {
            return
        }
        // The group nearest the bar's middle is parted; the hilt follows it.
        let nearest = null, distance = Infinity
        for (const group of groups) {
            const away = Math.max(0, group.from - barLength / 2, barLength / 2 - group.to)
            if (away < distance) { nearest = group; distance = away }
        }
        if (!nearest) {
            // (Not where a longer bar had it.)
            if (barHiltAt + half > barLength) barHiltAt = -1
            return
        }
        barHiltGroup = nearest.id
        // A bar grown by the gap was tried at that length too, and is not
        // tried again for it.
        if (!barHiltParts) {
            barHiltTriedLength = barHiltPartedFor === barHiltContent ? Math.max(barHiltTriedLength, barLength) : barLength
            barHiltPartedFor = barHiltContent
        }
        barHiltParts = true
        // Read again: the group says where its icons part once they do.
        const parted = barGroups.filter(function(group) { return group.hiltAt !== undefined })[0]
        barHiltAt = parted ? nearest.from + parted.hiltAt : (nearest.from + nearest.to) / 2
    }
    // Whether the bar has the room for a group of its icons to part round the
    // hilt: one that fits what it holds grows, one of a set length needs that
    // much more than its icons and widgets take, with the room round them.
    function barRoomToPart(groups) {
        if (!groups.length) return false
        if (!(barSetLength > 0)) return true
        const scale = layoutScale, icon = iconSize * scale, space = Math.max(4, iconSpacing * scale)
        const widgets = barWidgetSpans || []
        const taken = groups.concat(widgets.map(function(span) { return { from: Number(span[0]), to: Number(span[1]) } }))
            .reduce(function(sum, span) { return sum + Math.max(0, span.to - span.from) }, 0)
            - barGroups.reduce(function(sum, group) { return sum + Number(group.hiltExtra || 0) }, 0)
        // (With the glass round the widgets, which is one bubble or one each.)
        const glass = barGlass === "off" || !widgets.length ? 0
            : (barGlass === "each" ? widgets.length : Math.max(1, (barGlassPlaces || []).length)) * (2 * barGlassRoom + 4)
        return barLength - taken - glass - (groups.length + widgets.length) * space - Number(barWidgetRoom.start) - Number(barWidgetRoom.end)
            >= 2 * hiltHalfLength(icon) + space
    }
    // Where the hilt stands that the viewer has slid along the bar
    // (DecorationScene.hiltPlaceOnBar), and what that said last.
    property var barHiltHeldBy: null
    function slideBarHilt(groups, half) {
        // A group that closed up stands closed a frame later.
        if (barHiltSettle.running && JSON.stringify(segmentPlaces) === barHiltClosedPlaces)
            return
        const scale = layoutScale, icon = iconSize * scale
        const at = Math.max(half, Math.min(barLength - half, hiltPlace * barLength))
        const had = barHiltHeldBy && barHiltHeldBy.content === barHiltContent ? barHiltHeldBy
            : barHiltParts ? ({ group: barHiltGroup }) : null
        const now = DecorationScene.hiltPlaceOnBar(at, groups, barWidgetSpans, icon,
            2 * hiltHalfLength(icon) + icon + Math.max(4, iconSpacing * scale), half, barLength, barRoomToPart(groups), had)
        barHiltHeldBy = Object.assign({ content: barHiltContent }, now)
        if (barHiltParts && !now.group) {
            barHiltClosedPlaces = JSON.stringify(segmentPlaces)
            barHiltSettle.restart()
        }
        barHiltGroup = now.group
        barHiltBefore = now.before
        barHiltParts = now.group.length > 0
        barHiltAt = now.at
    }

    // ---- Sliding the hilt by hand ----------------------------------------
    // The viewer holds the hilt and slides it along the panel, on the desktop
    // as it is: a twin blade's goes where the pointer takes it, its two blades
    // growing and shrinking and the icons stepping aside; a single one's goes
    // over to the panel's other end once it is past the middle. Let go, its new
    // place is given to the panel (hiltPlaced).
    property bool hiltSlidable: false
    readonly property bool hiltSlides: hiltSlidable && bladeHilt !== null
        && (middleHilt ? rowSlides : bladeHilt.at !== "middle" && hasTwoEnds)
        && (barButtons ? hiltPieceList.length > 0
            : inBar ? barHiltSpan !== null : surfaceLoader.decorationHilt !== null)
    property bool hiltHeld: false
    // Whether it was taken hold of at the panel's end.
    property bool hiltHeldAtEnd: false
    property real hiltHeldFrom: 0
    // How much shorter than the panel its way from one end to the other is.
    property real hiltHeldBack: 0
    property real hiltHeldSlot: 1
    signal hiltPlaced(string place)
    // Where the hilt stands, from the middle of its row or along its bar.
    function hiltStands() {
        if (!middleHilt) return 0
        if (inBar) return barHiltAt >= 0 ? barHiltAt : barLength / 2
        let before = hiltBefore
        // In a row of segments it stands inside one of them, so not always
        // where it was asked to: after as many icons as are really before it.
        if (segmentLayout && segmentLayout.hiltAt >= 0)
            before = segmentLayout.entries.filter(function(entry) {
                return entry && Number(verticalLayout ? entry.y : entry.x) < segmentLayout.hiltAt
            }).length
        return before > 0 ? (before - rowEntryCount / 2) * hiltRowSlot : 0
    }
    // From one icon to the next, where the hilt stands: a segment may have a
    // spacing of its own.
    readonly property real hiltRowSlot: {
        const run = segmentLayout ? segmentLayout.segments.find(function(own) { return Number(own.geometry.hiltRoom) > 0 }) : null
        const row = run ? run.geometry : layoutGeometry
        return Number(row.iconSize || 0) + Number(row.spacing || 0)
    }
    // (`atEnd`: where a bar has its launcher at one end and its power button at
    // the other, which of them. Slid over, they change ends.)
    function holdHilt(atEnd) {
        if (!hiltSlides) return
        // (A look may have its buttons at the far end with the side "start".)
        hiltHeldAtEnd = barButtons && bladeHilt.at === "both" && !bladeHilt.far && !bladeHilt.conjures ? atEnd === true
            : barButtons && buttonsDrawn && buttonsDrawn.pieces.length ? buttonsDrawn.pieces[0].at === "end" : hiltSideSet === "end"
        hiltSample.stop()
        hiltRolls.stop()
        const places = barButtons && barLauncherPlace ? barLauncherPlace.places : []
        // (A free panel's hilt lies beyond its row: it goes the whole length.)
        hiltHeldBack = !barButtons ? Math.max(0, Number((surfaceLoader.decorationBlades[0] || ({})).behind || 0))
            : !places.length ? 0 : 2 * (hiltHeldAtEnd ? barLength - Math.max.apply(null, places) : Math.min.apply(null, places))
        hiltHeldFrom = hiltStands()
        // Kept while it is held: the hilt may cross into another segment,
        // and must not jump under the pointer there.
        hiltHeldSlot = Math.max(1, hiltRowSlot)
        hiltHeld = true
    }
    // `by`: how far along the panel it was slid since it was held, in the
    // scene's pixels; `length`: how long the panel is that way, for a single
    // blade's.
    function slideHilt(by, length) {
        if (!hiltHeld) return
        if (!middleHilt) {
            const gone = Math.max(0, Math.min(1, (hiltHeldAtEnd ? -by : by) / Math.max(1, length - hiltHeldBack))), set = hiltSideSet === "end" ? 1 : 0
            // (Once over, it does not go to and fro about the middle.)
            const over = gone > (hiltSlid && hiltSlid.side !== hiltSideSet ? 0.44 : 0.5)
            hiltSlid = { side: over === (hiltSideSet === "end") ? "start" : "end" }
            hiltShare = reducedMotion ? hiltHome : Math.abs(set - gone)
            return
        }
        const at = hiltHeldFrom + by
        if (inBar) {
            // It stops at the bar's middle for a moment.
            hiltSlid = { place: Math.abs(at - barLength / 2) < 8 ? 0.5
                                : Math.max(0.001, Math.min(0.999, at / Math.max(1, barLength))) }
            return
        }
        const count = rowEntryCount
        if (count < 2) return
        const before = Math.max(1, Math.min(count - 1, Math.round(at / hiltHeldSlot + count / 2)))
        const away = Math.abs(at - (before - count / 2) * hiltHeldSlot)
        // (A row of segments may have none in its middle: there it goes
        // between the icons as anywhere else.)
        hiltSlid = { place: segmentLayout ? before / count - (2 * before === count ? 0.0005 : 0)
                            : Math.abs(at) <= away ? 0.5 : before / count }
    }
    function dropHilt() {
        if (!hiltHeld) return
        hiltHeld = false
        rollHilt()
        if (!hiltSlid) return
        if (!middleHilt) {
            if (hiltSlid.side === hiltSideSet) hiltSlid = null
            else hiltPlaced(hiltSlid.side)
            return
        }
        // Along a bar it is kept where it really stands.
        if (inBar && hiltSlid.place !== 0.5 && barHiltAt >= 0) {
            const share = barHiltAt / Math.max(1, barLength)
            hiltSlid = { place: Math.max(0.001, Math.min(0.999, Math.abs(share - 0.5) < 0.0005 ? 0.4995 : share)) }
        }
        if (Math.abs(hiltSlid.place - hiltPlaceSet) < 0.0001) hiltSlid = null
        else hiltPlaced(hiltSlid.place.toFixed(4))
    }
    // Over to the panel's other end at once.
    function changeEnds() {
        hiltSlid = { side: hiltSideSet === "end" ? "start" : "end" }
        hiltPlaced(hiltSlid.side)
    }
    // The panel would not take it: back where it was.
    function returnHilt() {
        hiltHeld = false
        hiltSlid = null
        rollHilt()
    }

    // Where a hilt lies along the bar ([from, to]), null for none: read by the
    // bar, which starts its icons after one at its start and draws what
    // stands on it light, as the metal is dark.
    readonly property var barHiltSpan: {
        if (barButtons && inBar && surfaceSpanned)
            return hiltDrawnAtEnd ? [barLength - barHiltAtEnd, barLength] : buttonHolds.start > 0 ? [0, buttonHolds.start] : null
        const blades = inBar && surfaceSpanned && bladeHilt ? surfaceLoader.decorationBlades : []
        if (!blades.length) return null
        const along = function(blade) { return Number(verticalLayout ? blade.y : blade.x) - surfaceLineInset }
        return middleHilt && blades.length > 1 ? [along(blades[1]), along(blades[0])]
            : hiltDrawnAtEnd ? [barLength - barHiltAtEnd, barLength]
            : [0, bladeMadeBack ? barLength - along(blades[0]) : along(blades[0])]
    }
    // Whether the picture of a single blade is made for its hilt at the panel's
    // end: slid there it is for a while before the row turns round, or after.
    readonly property bool bladeMadeBack: {
        const blades = surfaceLoader.decorationBlades
        return blades.length === 1 && Number(blades[0].dx) + Number(blades[0].dy) < 0
    }
    // The same of what stands at the bar's other end, its look having the
    // launcher at one and the power button at the other: the bar's widgets end
    // before it.
    readonly property real barHiltEndLength: barButtons && inBar && surfaceSpanned && bladeHilt.at === "both"
        ? buttonHolds.end : 0
    readonly property var barHiltEndSpan: barHiltEndLength > 0 ? [barLength - barHiltEndLength, barLength] : null
    // The panel starts at a single blade's hilt: with that at the panel's end
    // its icons, and a bar's widgets, run from there back to the panel's start,
    // the first of them next to the hilt. Once the hilt was slid there they
    // follow its picture, not before that is made.
    readonly property bool runsBack: hiltDrawnAtEnd
    readonly property bool hiltDrawnAtEnd: {
        if (!bladeHilt || bladeHilt.at === "middle" || bladeHilt.at === "both") return false
        if (barButtons)
            return buttonsDrawn && buttonsDrawn.pieces.length ? buttonsDrawn.pieces.every(piece => piece.at === "end")
                : bladeHilt.at === "end"
        // (Slid, its light carries them the one way or the other before that.)
        const turned = Number((surfaceLoader.decorationItem || ({ slideTurned: -1 })).slideTurned ?? -1)
        if (turned >= 0) return turned === 1
        return surfaceLoader.decorationBlades.length ? bladeMadeBack : bladeHilt.at === "end"
    }
    // How long a hilt at the bar's end is, 0 for none there.
    // Not where its blade is drawn: a bar as long as what it holds would grow
    // by as much as the drawing is behind it, over and over.
    readonly property real barHiltAtEnd: {
        if (barButtons) return inBar && surfaceSpanned && hiltDrawnAtEnd ? buttonHolds.end : 0
        const blade = inBar && surfaceSpanned && hiltDrawnAtEnd ? surfaceLoader.decorationBlades[0] : null
        return blade ? Number(blade.behind || 0) + Number((surfaceLoader.decorationItem || ({})).barMargin || 0) : 0
    }
    // Where a bar's widget is, `length` long and standing at `from` along the
    // bar: how far it is moved along it and how much it shows (0 to 1). On a
    // blade's light it goes with that into the hilt and out of it, cut off at
    // its mouth (`cut`, `tuck`: ButtonSlides.rideOn, tucked); an `icon` of one is
    // drawn smaller there instead (`scale`), as the dock's own are. What stands
    // on the hilt stays. On a bar with no blade that closes it shows as much as
    // the bar is open. `over`: it runs the other way round there, what is first
    // in it last.
    readonly property var barStill: ({ shift: 0, scale: 1, seen: 1, over: false, cut: null, tuck: 0 })
    function barRide(from, length, icon) {
        if (!inBar) return barStill
        if (!bladeCollapses && collapseProgress > 0) return Object.assign({}, barStill, { seen: 1 - collapseProgress })
        const opening = bladesOut < 1 && surfaceSpanned, at = surfaceLineInset + from + length / 2
        if (!opening && !hiltPasses.length) return barStill
        const own = opening ? DecorationScene.bladeRide(surfaceLoader.decorationBlades, bladesOut, verticalLayout ? 0 : at, verticalLayout ? at : 0, length, true, !icon)
            : hiltRide(at, length, !icon)
        if (!opening && !hiltCarries) return Object.assign({}, barStill, { seen: own.share })
        const cut = own.cut ? { at: own.cut.at - surfaceLineInset, way: own.cut.way } : null, shift = opening ? own.x + own.y : own.shift
        return { shift: shift, scale: own.share, seen: own.seen === undefined ? (own.share > 0 ? 1 : 0) : own.seen, over: own.over === true,
                 cut: cut, tuck: ButtonSlides.tucked(cut, from + shift, length) }
    }
    property int entryVisualRevision: 0
    property int motionContextRevision: 0
    onThemeDefinitionChanged: motionContextRevision += 1
    readonly property string motionContextKey: String(motionContextRevision) + ":" + effectiveRendererTier
    readonly property var entryVisuals: {
        const revision = entryVisualRevision
        const result = []
        for (let index = 0; index < entryRepeater.count; ++index)
            result.push(entryRepeater.itemAt(index))
        return result
    }
    readonly property var motionCatalog: {
        const result = ({})
        const list = motionSettings.animationProfiles || settings.animationProfiles || []
        for (let index = 0; index < list.length; ++index)
            result[list[index].id] = list[index]
        return result
    }
    readonly property var defaultIconProfiles: {
        const context = motionContextKey
        const selected = motionSettings.animationProfile || settings.animationProfile
            || motionCatalog[String(motionSettings.iconAnimation
                || definitionValue("motion", "iconProfile", "iconAnimation", "none"))]
        if (!selected) return []
        // Idle rotate is a 3D panel's turn of each icon over its stand; a
        // flat panel does not spin its icons flat.
        if (selected.id === "idle-rotate" && effectiveRendererTier !== "true3d") return []
        const copy = Object.assign({}, selected)
        const trigger = AnimationProfileRuntime.normalizeTrigger(motionSettings.animationTrigger
            || settings.animationTrigger || selected.trigger)
        if (trigger) copy.trigger = trigger
        return [copy]
    }
    property string geometryCompatibilityProfile: "canonical"
    property var entryDelegateContext: ({})
    // Previews freeze whole-scene rotation at the configured angle while still
    // reporting whether it is configured and available.
    property bool rotationAnimationEnabled: true

    readonly property int entryCount:
        orderedEntries && orderedEntries.length !== undefined
        ? orderedEntries.length : 0
    // Each entry's key: its id, and for a second entry with the same id that
    // id with its count, so no two rows share a key.
    function entryKeysOf(entries) {
        const seen = Object.create(null)
        return (entries || []).map(function(entry, index) {
            const base = String(entry.id || entry.appId || index)
            seen[base] = (seen[base] || 0) + 1
            return seen[base] > 1 ? base + "\u0001" + seen[base] : base
        })
    }
    // State snapshots change on every window update. Only membership/order
    // changes may replace delegates; otherwise their open menus lose owners.
    readonly property string entryIdentityOrder: JSON.stringify(entryKeysOf(orderedEntries))
    // The entries' rows, by key: a window opening or closing (or an icon
    // added, removed or moved) inserts, removes or moves its own row, and
    // every other entry keeps its delegate, with its icon, its 3D solid and
    // its menus. A plain list as the model would make them all anew. The 3D
    // scene makes its icons from the same rows, so both always agree.
    ListModel { id: entryRows }
    readonly property QtObject entryRowModel: entryRows
    function synchronizeEntryRows() {
        const wanted = JSON.parse(entryIdentityOrder)
        const kept = new Set(wanted)
        for (let row = entryRows.count - 1; row >= 0; --row) {
            if (!kept.has(entryRows.get(row).entryKey))
                entryRows.remove(row)
        }
        for (let place = 0; place < wanted.length; ++place) {
            if (place < entryRows.count && entryRows.get(place).entryKey === wanted[place])
                continue
            let found = -1
            for (let row = place + 1; row < entryRows.count; ++row) {
                if (entryRows.get(row).entryKey === wanted[place]) {
                    found = row
                    break
                }
            }
            if (found >= 0)
                entryRows.move(found, place, 1)
            else
                entryRows.insert(place, { entryKey: wanted[place] })
        }
        while (entryRows.count > wanted.length)
            entryRows.remove(entryRows.count - 1)
        // A moved row adds or removes no delegate: the list of the entries'
        // items is read again, for what reads them by place (the river's
        // mirror images, the 3D scene's hit areas).
        Qt.callLater(root.refreshEntryVisuals)
    }
    function refreshEntryVisuals() {
        entryVisualRevision += 1
    }
    onEntryIdentityOrderChanged: synchronizeEntryRows()
    // Holograms move at their full rate while the pointer is over the panel.
    HologramPointer {}
    Component.onCompleted: {
        hiltShare = hiltHome
        Qt.callLater(root.seeHiltLook)
        synchronizeEntryRows()
        if (surfaceToneKey.length > 0) surfaceToneTimer.restart()
    }
    readonly property string layoutPath: String(definitionValue(
        "layout", "pathType", "layout", "horizontal"))
    readonly property bool verticalLayout:
        layoutPath === "vertical"
        || (layoutPath === "adaptive"
            && ["left", "right"].includes(String(definitionValue(
                "placement", "edge", "edge", "bottom"))))
    readonly property real layoutScale: Number(definitionValue(
        "layout", "scale", "layoutScale", 1))
    readonly property real layoutAngle: Number(definitionValue(
        "layout", "angle", "layoutAngle", 0))
    readonly property real layoutRadius: Number(definitionValue(
        "layout", "radius", "layoutRadius", 150))
    readonly property int layoutRows: Number(definitionValue(
        "layout", "rows", "layoutRows", 2))
    readonly property real layoutPadding: Number(definitionValue(
        "layout", "padding", "layoutPadding", 18))
    readonly property int polygonSides: Number(definitionValue(
        "layout", "polygonSides", "pathSides", 6))
    readonly property string pathOrientation: String(definitionValue(
        "layout", "orientation", "pathOrientation", "upright"))
    // The host edge this panel is docked to. A linear row has no outward side
    // of its own, so the edge is what tells motion which way is "out".
    readonly property string placementEdge: String(definitionValue(
        "placement", "edge", "edge", "bottom"))
    // The screen edge an edge panel really stands on, where the host knows
    // it (the dock widget lays every edge panel's row out as a bottom or a
    // left one).
    readonly property string screenEdge: {
        const edge = String(settings.screenEdge || "")
        return ["top", "bottom", "left", "right"].indexOf(edge) >= 0 ? edge : placementEdge
    }
    // The edge an entry's outward side is taken from: an edge panel's real
    // screen edge (a top panel's icons hop down into the screen and its
    // window lists are anchored below it), a free panel's own placement.
    readonly property string normalEdge: freeHost ? placementEdge : screenEdge
    readonly property real iconSize: Number(iconValue("size", "iconSize", 52))
    readonly property real iconSpacing: Number(iconValue("spacing", "spacing", 8))
    readonly property string iconShape: String(iconValue(
        "shape", "iconShape", "rounded"))
    readonly property string appearance: String(definitionValue(
        "surface", "appearance", "appearance", "glass"))
    // The picture of the "picture" look, Arch Dock's copy of it, and its
    // relief: how far it stands out and which parts, light or dark, do.
    readonly property string picture: String(definitionValue(
        "surface", "picture", "panelPicture", ""))
    readonly property real pictureDepth: {
        const value = Number(settings.panelPictureDepth)
        return Number.isFinite(value) ? Math.max(0, Math.min(1, value)) : 0.8
    }
    readonly property bool pictureRaisesDark: String(settings.panelPictureRise || "light") === "dark"
    function pictureNumber(key, fallback) {
        const value = Number(settings[key])
        return Number.isFinite(value) ? Math.max(0, Math.min(1, value)) : fallback
    }
    readonly property real pictureLevel: pictureNumber("panelPictureLevel", 0.38)
    readonly property real pictureContrast: pictureNumber("panelPictureContrast", 0.35)
    readonly property real pictureSmoothing: pictureNumber("panelPictureSmoothing", 0)
    readonly property string customColor: String(definitionValue(
        "surface", "color", "color", ""))
    // The panel decoration remaking a flat panel's outline (Appearance >
    // Panel decorations): its id, the viewer's colours for it, whether it
    // animates and how fast. None on a free panel split into segments, whose
    // own strips are drawn instead (not lookAlongPanel; asked by what that
    // rests on, as how far a bar's surface reaches follows from the row,
    // which follows from this).
    readonly property string panelDecoration: segmentedScene && !inBar && !edgePanelBand
        ? "" : String(settings.panelDecoration || "")
    readonly property var decorationChoices: {
        const definition = settings
        const choices = ({})
        // Each as designed until chosen: no colour, a solid finish, the
        // designed metal, no change to a picture.
        for (const [key, choice, designed] of [["panelDecorationLight", "light", ""],
                                               ["panelDecorationLightFinish", "lightFinish", "solid"],
                                               ["panelDecorationMain", "main", ""],
                                               ["panelDecorationFinish", "mainFinish", "solid"],
                                               ["panelDecorationMetal", "metal", "designed"],
                                               ["panelDecorationMaterial", "material", ""]]) {
            const value = definition[key]
            if (typeof value === "string" && value.length && value !== designed) choices[choice] = value
        }
        // A body too thin to stand in a 3D scene has no colour there, so
        // neither have the stands in its look (DecorationScene.colourControls).
        if (surfaceLoader.true3DEnabled && (choices.main || choices.mainFinish)) {
            const look = DecorationCatalogue.decoration(panelDecoration)
            if (look && !DecorationScene.bodyStands(look)) {
                delete choices.main
                delete choices.mainFinish
            }
        }
        const palette = definition.panelDecorationPalette
        const colours = Array.isArray(palette) ? palette
            : typeof palette === "string" && palette.length ? palette.split(",") : []
        if (colours.length) choices.palette = colours.map(function(c) { return String(c).trim() })
        for (const [key, choice, designed] of [["panelDecorationHue", "hue", 0], ["panelDecorationStrength", "saturation", 1],
                                               ["panelDecorationBrightness", "brightness", 1]]) {
            const value = Number(definition[key])
            if (definition[key] !== undefined && definition[key] !== null && Number.isFinite(value)
                    && Math.abs(value - designed) > 1e-6)
                choices[choice] = value
        }
        // A bar's look in depth: how tall its body stands, how deep its relief is.
        for (const [key, choice] of inBar ? [["barBodyThickness", "thickness"], ["barRelief", "relief"]] : []) {
            const value = Number(definition[key])
            if (definition[key] !== undefined && definition[key] !== null && Number.isFinite(value) && Math.abs(value - 1) > 1e-6)
                choices[choice] = Math.max(0, Math.min(2, value))
        }
        return choices
    }
    readonly property bool decorationAnimated: settings.panelDecorationAnimation !== false
    // Whether stands whose settings are `values` are drawn in the panel's
    // look: Look and Texture Same as the panel (or Picture with no
    // picture), not a stand made for a hologram, which wears its own finish.
    function standsWearPanelLook(values) {
        const v = values || ({})
        const noPicture = !String(v.pedestalPicture || "").length
        const material = String(v.pedestalMaterial || "panel")
        const texture = String(v.pedestalTexture || "material")
        const layout = PlatformGeometry.pedestalLayout(v, iconSize, true)
        return layout.drawn && (material === "panel" || (material === "picture" && noPicture))
            && (texture === "material" || (texture === "picture" && noPicture))
            && !PlatformGeometry.pedestalFinish(layout.kind)
    }
    // A flat panel wearing a decoration: its stands in the panel's look
    // wear a piece of it (StandPiece2D), lit once for them all, its lights
    // following the panel's.
    readonly property var flatStandLayout: PlatformGeometry.pedestalLayout(settings,
        Number(layoutGeometry.iconSize || iconSize), true)
    readonly property bool flatStandsWearDecoration: surfaceLoader.decorationActive
        && standsWearPanelLook(settings)
    readonly property QtObject standPiece: flatStandsWearDecoration ? flatStandPiece : null
    StandPiece2D {
        id: flatStandPiece
        decoration: root.flatStandsWearDecoration ? root.panelDecoration : ""
        choices: root.decorationChoices
        halfWidth: surfaceLoader.decorationItem ? Number(surfaceLoader.decorationItem.halfWidth || 30)
            : Math.max(6, Number(root.layoutGeometry.iconSize || root.iconSize) / 1.7)
        kind: root.flatStandLayout.kind === "none" ? "column" : root.flatStandLayout.kind
        standUnit: root.flatStandLayout.unit
        pictureScale: root.Window.window ? root.Window.window.devicePixelRatio : Screen.devicePixelRatio
        levels: surfaceLoader.decorationItem
    }
    // The panel's decoration as worn now, whose lights' levels stands wearing
    // a piece of it follow (level(group)): a flat panel's, or a 3D panel's
    // (an opened folder's stands are drawn flat in either), null when it
    // wears none.
    readonly property var decorationLevels: surfaceLoader.decorationActive ? surfaceLoader.decorationItem
        : surfaceLoader.true3DReady && surfaceLoader.true3DItem && surfaceLoader.true3DItem.decorationShown === true
            ? surfaceLoader.true3DItem.decorationLevels : null
    // Whether the icons' animation can light their glow: Glow does, and with
    // reduced motion every animation is a still glow while it holds. A 3D
    // panel keeps its glow pass and the room round it ready for it, so a
    // glow lit by the pointer never switches the view's glow on and off or
    // resizes the view; how far the glow reaches follows what is lit.
    readonly property bool iconMotionMayGlow: defaultIconProfiles.some(function(profile) {
        return reducedMotion || (profile.tracks || []).some(function(track) {
            return String(track.property) === "glow"
        })
    })
    // A decoration's launcher seat (a raptor's head): the entry put there
    // leaves the row and sits in the seat, at the seat's size, where the lit
    // decoration says the seat is.
    readonly property bool decorationSeatAvailable: {
        const decoration = panelDecoration.length ? DecorationCatalogue.decoration(panelDecoration) : null
        return Boolean(decoration && decoration.contour && decoration.contour.launcher) && surfaceLoader.decorationActive
    }
    readonly property string seatedEntryId: decorationSeatAvailable
        ? String(settings.panelDecorationSeat || "") : ""
    readonly property int seatedIndex: {
        if (!seatedEntryId.length) return -1
        const list = orderedEntries || []
        for (let index = 0; index < list.length; ++index)
            if (String(list[index].appId || list[index].id || "") === seatedEntryId) return index
        return -1
    }
    // The entries the row lays out.
    readonly property int rowEntryCount: Math.max(0, entryCount - (seatedIndex >= 0 ? 1 : 0))
    // Where the seat is, in the scene's pixels ({ x, y, size }), once the
    // decoration is lit. The decoration knows it in the surface's own pixels,
    // and along a bar the surface starts before this scene does.
    readonly property var decorationSeat: {
        const seat = decorationSeatAvailable ? surfaceLoader.decorationLauncher : null
        return seat && Number(seat.size) > 0
            ? { x: Number(seat.x) + surfaceBox.x, y: Number(seat.y) + surfaceBox.y, size: Number(seat.size) } : null
    }
    function seatedEntryGeometry() {
        const seat = decorationSeat
        const size = Number(layoutGeometry.iconSize || 52)
        const shown = seat !== null && seat !== undefined && Number(seat.size) > 0
        const cx = shown ? Number(seat.x) : Number(layoutGeometry.width || 0) / 2 + contentBounds.x
        const cy = shown ? Number(seat.y) : Number(layoutGeometry.height || 0) / 2 + contentBounds.y
        const seatSize = shown ? Number(seat.size) : size
        const panelBounds = { x: 0, y: 0, width: Number(layoutGeometry.width || 0), height: Number(layoutGeometry.height || 0) }
        const entryBounds = { x: cx - seatSize / 2, y: cy - seatSize / 2, width: seatSize, height: seatSize }
        return {
            position: { x: cx - size / 2, y: cy - size / 2 }, x: cx - size / 2, y: cy - size / 2,
            rotation: 0, tangentAngle: 0, outwardNormal: { x: 0, y: -1, angle: -90 },
            depthOrder: cy + seatSize, scaleFactor: seatSize / size, pathProgress: 0.5, surfaceProgress: 0.5,
            bounds: panelBounds, panelBounds: panelBounds, entryBounds: entryBounds, safeInputRegion: panelBounds,
            onTrack: true, trackVisibility: shown ? 1 : 0, position3D: null, orientation3D: null,
            seated: true, effectBounds: effectBounds, effectAllowance: entryEffectAllowance(entryBounds)
        }
    }
    readonly property real decorationSpeed: {
        const value = Number(settings.panelDecorationSpeed)
        return Number.isFinite(value) && value > 0 ? Math.max(0.1, Math.min(3, value)) : 1
    }
    readonly property real panelOpacity: Number(definitionValue(
        "surface", "opacity", "opacity", 0.9))
    readonly property real sparkleIntensity: Number(settings.sparkleIntensity !== undefined
        ? settings.sparkleIntensity
        : definitionValue("surface", "parameters2D", "surface2D", ({})).sparkleIntensity || 0)
    readonly property real glowIntensity: {
        const candidate = Number(definitionValue(
            "surface", "glowIntensity", "glowIntensity", 1))
        return isFinite(candidate) ? candidate : 1
    }
    // Whether the panel's looks take a glow at all (LayoutEngine.glowFitsLook):
    // a 3D panel's material and texture, a flat panel's look.
    readonly property bool glowFitsPanel: {
        const definition = root.settings
        const looks = resolvedRendererTier === "true3d"
            ? [String(definition.scene3DMaterial || "theme"), String(definition.scene3DTexture || "theme")]
            : [String(definition.appearance || "glass")]
        return looks.every(function(look) { return LayoutEngine.glowFitsLook(look) })
    }
    // Whether the panel's own glow, or its holographic panel's, is drawn:
    // light round its shape, which reaches past an edge panel. Read from
    // the settings alone, as each look draws it (a 3D panel as its view
    // does), so that a 3D view made anew elsewhere cannot change it.
    readonly property bool panelGlows: {
        // Segments on a free panel draw strips of their own, with no glow.
        if (segmentedScene && !lookAlongPanel) return false
        const hologram = surfaceLoader.panelHologram
        if (hologram.on) return hologram.glow > 0
        const d = settings
        if (!(Number(d.panelGlow || 0) > 0)) return false
        const theme3D = (themeDefinition || ({})).scene3D || ({})
        const decorated = panelDecoration.length > 0 && Boolean(DecorationCatalogue.decoration(panelDecoration))
        const tier = resolvedRendererTier
        if (tier === "true3d") {
            // A decoration stands in a generated platform's place; only one
            // of plasma shines brighter by this glow.
            if (decorated && theme3D.generated)
                return DecorationScene.hasPlasma(DecorationCatalogue.decoration(panelDecoration))
            const own = function(value) {
                const v = String(value || "theme")
                return v === "picture" && !picture.length ? "theme" : v
            }
            const material = own(d.scene3DMaterial), texture = own(d.scene3DTexture)
            const look = texture === "none" ? "" : texture !== "theme" ? texture
                : material !== "theme" ? material
                : theme3D.generated && !theme3D.texture ? LayoutEngine.themeStyle(appearance, "", 48).material : ""
            return LayoutEngine.glowFitsLook(look)
        }
        if (tier === "skinned2d" || tier === "baked2.5d") return glowFitsPanel
        return glowFitsPanel && !decorated
    }
    readonly property color tintColor:
        customColor.length > 0 ? customColor : "#78e9f4"
    readonly property string themeId: String(definitionValue(
        "surface", "panelThemeId", "panelThemeId", ""))
    readonly property string themeSource: String(definitionValue(
        "surface", "themeAsset", "themeAsset", ""))
    readonly property string requestedRendererTier: String(definitionValue(
        "surface", "rendererTier", "rendererTier", "procedural2d")
        || "procedural2d")
    readonly property var capabilityRenderer:
        hostCapabilities && typeof hostCapabilities.renderer === "object"
        ? hostCapabilities.renderer : ({})
    readonly property string resolvedRendererTier: String(
        capabilityRenderer.effectiveTier
        || (hostCapabilities ? hostCapabilities.effectiveRendererTier : "")
        || requestedRendererTier || "procedural2d")
    readonly property string presentationState: {
        const requested = String(runtimeState
                                 ? runtimeState.presentationState || "open"
                                 : "open").toLowerCase()
        return ["normal", "open", "collapsed"].includes(requested)
            ? requested : "open"
    }
    readonly property string transitionState: {
        const requested = String(runtimeState
            ? runtimeState.transitionState || "idle" : "idle").toLowerCase()
        return ["opening", "closing"].includes(requested)
            ? requested : "idle"
    }
    readonly property real presentationProgress: {
        const candidate = Number(runtimeState
            ? runtimeState.presentationProgress : -1)
        return isFinite(candidate) && candidate >= 0 && candidate <= 1
            ? candidate : -1
    }
    readonly property bool panelHovered:
        Boolean(runtimeState ? runtimeState.hovered : false)
    // 3D icons on a flat panel (Icons > 3D): each icon's own picture stands
    // as a solid in its place, as on a 3D panel, which draws its own.
    function iconSolidValue(name, fallback) {
        const definition = root.settings
        const parameters = (definition.surface || {}).parameters3D || definition.surface3D || ({})
        const own = definition["scene3D" + name.charAt(0).toUpperCase() + name.slice(1)]
        const value = own !== undefined ? own : parameters[name]
        return value !== undefined && value !== null ? value : fallback
    }
    function iconSolidNumber(name, fallback, minimum, maximum) {
        const value = Number(iconSolidValue(name, fallback))
        return isFinite(value) ? Math.max(minimum, Math.min(maximum, value)) : fallback
    }
    readonly property bool flatIconSolid: !surfaceLoader.true3DEnabled && iconSolidValue("iconSolid", false) === true
    readonly property real flatIconDepth: iconSolidNumber("iconDepth", 0.3, 0, 1)
    readonly property real flatIconTurn: iconSolidNumber("iconTurn", 15, -60, 60)
    readonly property real flatIconLighting: iconSolidNumber("iconLighting", 0.5, 0, 1)
    readonly property string flatIconRelief: ["auto", "rounded", "block", "modelled"].includes(String(iconSolidValue("iconRelief", "auto")))
        ? String(iconSolidValue("iconRelief", "auto")) : "auto"
    readonly property bool reducedMotion:
        motionSettings
            && motionSettings.reducedMotion !== undefined
        ? Boolean(motionSettings.reducedMotion)
        : Boolean(definitionValue(
            "motion", "reducedMotion", "reducedMotion", false))
    readonly property string themeOrientation:
        verticalLayout ? "vertical"
        : ["horizontal", "adaptive"].includes(layoutPath)
            ? "horizontal" : "free"
    // On a free panel's path a stand stands on the path at its icon's place
    // and the icon floats above it; in an edge panel's row icon and stand are
    // centred together in the row.
    readonly property bool pedestalOnPath: themeOrientation === "free"
    // An icon as large as it is drawn in its place, larger with a free panel's
    // layout, on which its stand and its light are reckoned.
    readonly property real drawnIconSize:
        Math.max(16, (Number(definitionValue("iconStyle", "size", "iconSize", 52)) || 52) * layoutScale) * rowFit
    // A flat scene leaves room round its layout for an icon that floats over
    // its stand, and its growth about its foot when magnified; for a
    // hologram icon, its light and glow too. The stands stand at the screen
    // edge's side of an edge panel's icons (IconScene.screenEdge), so the
    // room lies away from that edge: above a bottom panel's icons, below a
    // top panel's, inward of a side panel's.
    readonly property var pedestalHeadroom: {
        const size = drawnIconSize
        const none = ({ top: 0, bottom: 0, left: 0, right: 0 })
        if (effectiveRendererTier === "true3d")
            return none
        const hologram = PlatformGeometry.hologramLayout(settings, size, pedestalOnPath, screenEdge)
        const layout = PlatformGeometry.pedestalLayout(settings, size, true)
        // How far it reaches past the cells toward the icons' side, toward
        // the stands' side, and to either side across.
        let ahead = 0, behind = 0, across = 0
        if (hologram.on) {
            ahead = hologram.above
            behind = hologram.below
            across = hologram.across
        } else if (layout.drawn) {
            ahead = layout.above + layout.height * 0.1
            behind = layout.below + 4
            across = Math.max(0, layout.width / 2 - size / 2)
        }
        // A hologram icon without its light still glows round itself.
        if (settings.hologramIcons === true) {
            ahead = Math.max(ahead, size * 0.3)
            behind = Math.max(behind, size * 0.3)
            across = Math.max(across, size * 0.3)
        }
        if (ahead <= 0 && behind <= 0 && across <= 0)
            return none
        const way = PlatformGeometry.standDirection(screenEdge, pedestalOnPath).name
        const sides = way === "down" ? { top: behind, bottom: ahead, left: across, right: across }
            : way === "right" ? { top: across, bottom: across, left: behind, right: ahead }
            : way === "left" ? { top: across, bottom: across, left: ahead, right: behind }
            : { top: ahead, bottom: behind, left: across, right: across }
        return ({ top: Math.ceil(sides.top), bottom: Math.ceil(sides.bottom),
                  left: Math.ceil(sides.left), right: Math.ceil(sides.right) })
    }
    // Free-panel motion. The entries travel along the
    // panel's own path, the whole scene turns, or both, as "Continuous motion
    // moves" says, and the wheel and a drag move the same thing. Travel is a
    // phase in entry slots that every geometry call receives
    // (LayoutEngine.trackPlacement); a turn is an angle offset added to the
    // configured layout angle. Entries, hover targets, drop targets and popup
    // anchors follow either, because they are positioned by geometry rather
    // than by a visual transform. Both are transient and never saved.
    readonly property bool freeHost:
        String(entryDelegateContext && entryDelegateContext.hostKind
               ? entryDelegateContext.hostKind : "") === "free"
    // A free panel drawn in 3D, whose folders open on its own plane
    // (folderPlane()).
    readonly property bool folderPlaneReady: freeHost && surfaceLoader.true3DReady
    readonly property bool rotationCapabilityAvailable:
        Boolean(hostCapabilities && hostCapabilities.rotation
                && typeof hostCapabilities.rotation === "object"
                && hostCapabilities.rotation.available === true)
    readonly property string rotationMode: String(definitionValue(
        "layout", "rotationMode", "panelRotationMode", "none"))
    readonly property real rotationSpeed: Number(definitionValue(
        "layout", "rotationSpeed", "panelRotationSpeed", 12))
    readonly property string rotationTrigger: String(definitionValue(
        "layout", "rotationTrigger", "panelRotationTrigger", "idle"))
    readonly property real travelSpeed: Number(definitionValue(
        "layout", "travelSpeed", "panelTravelSpeed", 0.5))
    // How many slots one wheel notch, or one slot's distance of touchpad
    // travel, moves the entries.
    readonly property real scrollSensitivity: {
        const value = Number(definitionValue(
            "layout", "scrollSensitivity", "scrollSensitivity", 1))
        return isFinite(value) ? Math.max(0.25, Math.min(4, value)) : 1
    }
    // Panel Studio offers Scroll sensitivity where the wheel moves the panel's
    // own entries or turns it, a free radial panel; its folders scroll by it
    // there too, and one child or row per notch elsewhere.
    readonly property real folderScrollSensitivity:
        freeHost && rotationCapabilityAvailable && LayoutEngine.supportsWholeSceneRotation(layoutPath)
        ? scrollSensitivity : 1
    // A baked panel turns when its own track is closed, whatever the
    // configured path says: the artwork, not the layout, decides whether
    // sweeping the entries keeps them on the platform.
    readonly property bool rotationLayoutSupported:
        bakedTierRequested && activeThemeTrack !== null
        ? LayoutEngine.trackSupportsRotation(activeThemeTrack)
        : LayoutEngine.supportsWholeSceneRotation(layoutPath)
    // What moves: the entries along the path, the whole panel, or
    // both. Where the scene cannot turn - an open baked track - only the
    // entries can, whatever the record says.
    readonly property string motionTarget: {
        const value = String(definitionValue(
            "layout", "motionTarget", "panelMotionTarget", "items")).trim().toLowerCase()
        return rotationLayoutSupported && ["panel", "both"].includes(value)
            ? value : "items"
    }
    readonly property bool sceneRotationEnabled: rotationController.enabled
    readonly property bool sceneRotationActive: rotationController.running
    readonly property bool travelMotionEnabled: rotationController.travelEnabled
    readonly property bool travelMotionActive: rotationController.travelRunning
    // The wheel's and a drag's share of the turn and of the travel. A wheel
    // step eases the share towards its target (stepMotion); a drag moves it
    // directly. The remainder is wheel input not yet worth a whole step.
    property real wheelRotationAngle: 0
    property real wheelRotationTarget: 0
    property real wheelTravel: 0
    property real wheelTravelTarget: 0
    property real wheelRemainder: 0
    property bool rotationDragActive: false
    readonly property bool rotationGeometryAvailable:
        freeHost && rotationCapabilityAvailable && rotationLayoutSupported
    // The loop the row's entries travel round: whether they travel at all,
    // how many of them stand on the path and after how many slots they are
    // back. One in a decoration's seat is not in the row.
    readonly property var trackWindow: bakedMetadataUsable && bakedTrackMetrics
        ? ({ travels: entryCount > 1, closed: bakedTrackMetrics.closed === true,
             windowed: bakedTrackMetrics.windowed === true,
             capacity: Number(bakedTrackMetrics.capacity || 0),
             loop: Number(bakedTrackMetrics.loop || entryCount) })
        : LayoutEngine.pathWindow(layoutPath, rowEntryCount, trackGeometry)
    readonly property bool travelGeometryAvailable:
        freeHost && trackWindow.travels === true
    // A folder or menu holds the dock still; a hover preview does not, so a
    // wheel turn is never swallowed by a preview the pointer passed over.
    readonly property bool modalPopupOpen: Boolean(runtimeState.modalPopupOpen !== undefined
        ? runtimeState.modalPopupOpen : runtimeState.popupOpen)
    readonly property bool wheelInputAvailable:
        entryInteractionEnabled && sceneShown && !dragInProgress
        && !editModeActive && !modalPopupOpen && presentationState !== "collapsed"
    readonly property bool wheelTravelAvailable:
        travelGeometryAvailable && motionTarget !== "panel" && wheelInputAvailable
    readonly property bool wheelRotationAvailable:
        rotationGeometryAvailable && motionTarget !== "items" && wheelInputAvailable
    // Desktop 3D editing, set by the host while Panel Studio holds an edit of
    // this panel. The handles take the whole panel; wheel and drag motion
    // wait until the edit ends.
    property bool sceneEditActive: false
    signal sceneTransformEdited(var values)
    // The wheel moved the entries or turned the dock.
    signal wheelUsed()
    // The last wheel event the scene took, as Qt delivered it, and where.
    property var lastWheelInput: ({})
    // A wheel spin keeps its place: for a moment after the scene took a
    // notch it takes the next ones at the same spot too, though what was
    // under the pointer moved on - a 3D panel's icon stands up from its
    // band, so a turn of the panel leaves a still pointer over nothing. As
    // Firefox's wheel transactions do, the spin ends after a pause or once
    // the pointer moves: a wheel turned over a ring's empty middle still
    // reaches what lies under it.
    readonly property int wheelLatchMs: 1000
    readonly property real wheelLatchReach: 6
    function wheelLatched(point) {
        const last = lastWheelInput || ({})
        const since = Date.now() - Number(last.at || 0)
        return since >= 0 && since < wheelLatchMs && Number.isFinite(Number(last.x))
            && Math.hypot(point.x - Number(last.x), point.y - Number(last.y)) < wheelLatchReach
    }
    // How long one wheel step takes to arrive, eased out. It ends
    // within 120 ms of the wheel event, the frame that shows it included.
    readonly property int stepDuration: 100
    readonly property real sceneRotationAngle:
        rotationController.angleOffset + wheelRotationAngle
    readonly property real effectiveLayoutAngle:
        layoutAngle + sceneRotationAngle
    // How far the entries have travelled along their path, in entry slots.
    readonly property real entryTravel: travelGeometryAvailable
        ? wheelTravel + rotationController.travelOffset : 0
    // The distance and the turn between two neighbouring entries of the row
    // at rest: what one slot of travel is on screen. Touchpad pixels and a
    // drag's angle are counted in it.
    readonly property var travelPitch: {
        if (!travelGeometryAvailable || rowEntryCount < 2)
            return ({ pixels: 0, degrees: 0 })
        const centre = travelCentre()
        const neighbours = [0, 1, 2].filter(function(index) { return index !== seatedIndex }).slice(0, 2)
        const points = neighbours.map(function(index) {
            const bounds = baseEntryGeometryAt(index, 0).entryBounds
            return { x: bounds.x + bounds.width / 2, y: bounds.y + bounds.height / 2 }
        })
        const turn = (Math.atan2(points[1].y - centre.y, points[1].x - centre.x)
            - Math.atan2(points[0].y - centre.y, points[0].x - centre.x)) * 180 / Math.PI
        return ({ pixels: Math.hypot(points[1].x - points[0].x, points[1].y - points[0].y),
                  degrees: Math.abs(((turn % 360) + 540) % 360 - 180) })
    }
    onRotationGeometryAvailableChanged: if (!rotationGeometryAvailable) resetTurn()
    // A turn the wheel or a drag gave the panel ends where they no longer
    // turn it: nothing could straighten it then.
    onMotionTargetChanged: if (motionTarget === "items") resetTurn()
    onTravelGeometryAvailableChanged: if (!travelGeometryAvailable) resetTravel()
    // Another layout starts with its entries in their own places and the
    // panel unturned.
    onLayoutPathChanged: {
        resetTravel()
        resetTurn()
    }
    // So does a polygon given another number of corners.
    onPolygonSidesChanged: {
        if (layoutPath === "polygon") {
            resetTravel()
            resetTurn()
        }
    }
    onReducedMotionChanged: if (reducedMotion) foldContinuousTravel()

    // The centre a drag turns about and a slot's turn is measured from: the
    // baked track's centre, otherwise the middle of the laid-out scene.
    function travelCentre() {
        if (bakedMetadataUsable && bakedTrackMetrics && bakedTrackMetrics.center)
            return bakedTrackMetrics.center
        return { x: contentBounds.x + layoutGeometry.width / 2,
                 y: contentBounds.y + layoutGeometry.height / 2 }
    }

    // Wheel input gathers until it makes whole steps: 120 angle
    // units are one notch, and touchpad pixels count by the distance between
    // two neighbouring entries. One step moves the entries one slot, or
    // turns the panel 15 degrees, and Scroll sensitivity says how many steps
    // a notch makes. Returns the steps taken.
    function takeWheel(angleDelta, pixelDelta) {
        const pixels = Number(pixelDelta) || 0
        const notches = pixels !== 0 && travelPitch.pixels > 0
            ? pixels / travelPitch.pixels : (Number(angleDelta) || 0) / 120
        wheelRemainder += notches * scrollSensitivity
        const steps = wheelRemainder >= 0
            ? Math.floor(wheelRemainder + 1e-6) : Math.ceil(wheelRemainder - 1e-6)
        wheelRemainder -= steps
        stepMotion(steps)
        return steps
    }

    // A step eases out over stepDuration measured from the wheel event, so the
    // very next frame already shows it moving. Steps that arrive while one is
    // running retarget it from where the entries are, so a spun wheel never
    // builds up a backlog.
    function stepMotion(steps) {
        if (steps === 0)
            return
        if (motionTarget !== "panel" && travelGeometryAvailable) {
            wheelTravelTarget += steps
            easeTravel()
        }
        if (motionTarget !== "items" && rotationGeometryAvailable) {
            wheelRotationTarget += steps * 15
            easeTurn()
        }
    }

    // Where a running step started, and when. A step counts the frame that
    // first shows it and takes that frame's share at once: the frame drawn
    // next always moves, before the frame clock has ticked for the step.
    readonly property real frameInterval: 1000 / 60
    property real travelStepFrom: 0
    property real travelStepStarted: 0
    property bool travelStepping: false
    property real turnStepFrom: 0
    property real turnStepStarted: 0
    property bool turnStepping: false

    function easeTravel() {
        if (reducedMotion || !entriesAnimatable) {
            travelStepping = false
            wheelTravel = wheelTravelTarget
            restTravel()
            return
        }
        travelStepFrom = wheelTravel
        travelStepStarted = Date.now() - frameInterval
        travelStepping = true
        advanceSteps()
    }

    function easeTurn() {
        if (reducedMotion || !entriesAnimatable) {
            turnStepping = false
            wheelRotationAngle = wheelRotationTarget
            restTurn()
            return
        }
        turnStepFrom = wheelRotationAngle
        turnStepStarted = Date.now() - frameInterval
        turnStepping = true
        advanceSteps()
    }

    // Ease out (cubic) by the time since the step began. One whose start lies
    // ahead (the computer's clock was set back meanwhile) arrives at once.
    function stepShare(started) {
        const since = Date.now() - started
        const share = since < 0 ? 1 : Math.min(1, since / stepDuration)
        return { done: share >= 1, eased: 1 - Math.pow(1 - share, 3) }
    }

    function advanceSteps() {
        if (travelStepping) {
            const step = stepShare(travelStepStarted)
            wheelTravel = step.done ? wheelTravelTarget
                : travelStepFrom + (wheelTravelTarget - travelStepFrom) * step.eased
            if (step.done) {
                travelStepping = false
                restTravel()
            }
        }
        if (turnStepping) {
            const step = stepShare(turnStepStarted)
            wheelRotationAngle = step.done ? wheelRotationTarget
                : turnStepFrom + (wheelRotationTarget - turnStepFrom) * step.eased
            if (step.done) {
                turnStepping = false
                restTurn()
            }
        }
    }

    // At rest the shares are brought back into one turn of their loop, which
    // draws the same and keeps the numbers small.
    function restTravel() {
        const loop = Number(trackWindow.loop || 0)
        if (loop > 0 && Math.abs(wheelTravel) >= loop) {
            const turns = Math.trunc(wheelTravel / loop) * loop
            wheelTravel -= turns
            wheelTravelTarget -= turns
        }
    }

    function restTurn() {
        const turns = Math.floor(wheelRotationAngle / 360) * 360
        wheelRotationAngle -= turns
        wheelRotationTarget -= turns
    }

    // A drag moves the entries, or turns the panel, by the pointer's turn
    // about the centre, without easing.
    function dragMotion(degrees) {
        if (motionTarget !== "panel" && travelGeometryAvailable
                && travelPitch.degrees > 0) {
            travelStepping = false
            wheelTravel += degrees / travelPitch.degrees
            wheelTravelTarget = wheelTravel
        }
        if (motionTarget !== "items" && rotationGeometryAvailable) {
            turnStepping = false
            wheelRotationAngle += degrees
            wheelRotationTarget = wheelRotationAngle
        }
    }

    // Released entries come to rest in their slots, so none is left half
    // faded at the end of an open path.
    function endDragMotion() {
        rotationDragActive = false
        if (wheelTravel !== Math.round(wheelTravel)) {
            wheelTravelTarget = Math.round(wheelTravel)
            easeTravel()
        }
        // A wheel step still easing brings its own numbers back at its end:
        // taken a turn off here, it would go on from where it began and
        // swing all the way round.
        if (!turnStepping)
            restTurn()
    }

    // Continuous travel that stops leaves its share with the wheel's, and
    // the entries ease into the nearest slots instead of jumping back.
    function foldContinuousTravel() {
        const offset = rotationController.travelOffset
        rotationController.travelOffset = 0
        if (offset === 0 && wheelTravel === Math.round(wheelTravel))
            return
        travelStepping = false
        wheelTravel += offset
        wheelTravelTarget = Math.round(wheelTravel)
        easeTravel()
    }

    function resetTravel() {
        travelStepping = false
        wheelTravel = 0
        wheelTravelTarget = 0
        wheelRemainder = 0
        rotationController.travelOffset = 0
    }

    function resetTurn() {
        turnStepping = false
        wheelRotationAngle = 0
        wheelRotationTarget = 0
    }

    FrameAnimation {
        running: root.travelStepping || root.turnStepping
        onTriggered: root.advanceSteps()
    }

    Connections {
        target: rotationController
        function onTravelEnabledChanged() {
            if (!rotationController.travelEnabled)
                root.foldContinuousTravel()
        }
    }
    readonly property bool dragInProgress:
        Boolean(runtimeState ? runtimeState.dragInProgress : false)
    readonly property bool editModeActive:
        Boolean(runtimeState ? runtimeState.editMode : false)
    readonly property var segmentDefinitions: settings.segments || []
    // Set by a bar: the parts its row of icons has with widgets between them
    // (LayoutEngine.partedRow), and the segments and icons as they are laid out
    // for that.
    property var barCuts: []
    readonly property var partedRow: inBar && barCuts && barCuts.length > 0
        && ["horizontal", "vertical", "adaptive"].includes(layoutPath) && ["procedural2d", "skinned2d"].includes(String(resolvedRendererTier))
        ? LayoutEngine.partedRow(segmentDefinitions, orderedEntries || [], barCuts, String(resolvedRendererTier) === "skinned2d" || !segmentsShow) : null
    readonly property var laidSegments: partedRow ? partedRow.segments : segmentDefinitions
    readonly property var laidEntries: partedRow ? partedRow.entries : orderedEntries
    readonly property bool segmentedScene: partedRow !== null || segmentsShow
    // Whether the panel's segments are anything else than one plain row,
    // whatever its one segment is called.
    readonly property bool segmentsShow: resolvedRendererTier === "procedural2d"
        && ["horizontal", "vertical", "adaptive"].includes(layoutPath)
        && (segmentDefinitions.length > 1 || segmentDefinitions.some(function(segment) {
            return ![undefined, "inherited"].includes(segment.background)
                || ![undefined, "inherited"].includes(segment.corners)
                || Number(segment.padding) >= 0 || Number(segment.spacing) >= 0
                || segment.presentation === "closed" || Boolean(segment.motionProfile)
        }))
    // A Plasma-held edge panel set to a length (Fit content off): its look
    // runs the panel's length, its row centred on it and drawn smaller where
    // it would not fit (as a skin draws its icons, lookIconFit). 0: as long
    // as its row.
    property real panelLength: 0
    readonly property bool edgeLengthSet: !freeHost && !inBar && panelThickness > 0 && panelLength > 0
        && ["horizontal", "vertical", "adaptive"].includes(layoutPath)
    // How much smaller than set a bar's icons are drawn where all that stands
    // on it is longer than its room on the edge, worked out and set by the bar.
    property real barLengthFit: 1
    // The smallest a place of a row drawn `fit` times its size is laid out:
    // LayoutEngine's own smallest place, as much smaller. So every row can be
    // drawn to fit, and none of its icons is cut off.
    function edgeSmallestPlace(fit) { return Math.max(1, 16 * fit) }
    // The look's length along the panel, drawn `fit` times its size: its row
    // and, in a skin or on a baked platform, what is drawn round it.
    function edgeLookLengthAt(fit) {
        const padding = Math.max(0, fitPadding), scale = layoutScale * lookIconFit * fit
        const row = segmentedScene ? LayoutEngine.segmentGeometry(
            laidSegments, laidEntries, layoutPath, iconSize, iconSpacing, scale,
            padding, verticalLayout, layoutAngle, pathOrientation, geometryCompatibilityProfile,
            placementEdge, segmentPlaces, edgeSmallestPlace(fit), segmentHiltAt(scale), seatedIndex, runsBack).geometry
            : LayoutEngine.metrics(layoutPath, rowEntryCount, iconSize, iconSpacing, scale,
                layoutRadius, layoutRows, padding, verticalLayout, layoutAngle, polygonSides, edgeSmallestPlace(fit),
                hiltRoomAt(scale), hiltBefore)
        const look = bakedMetadataUsable ? bakedTrackMetricsFor(row)
            : skinMetadataUsable && !skinSpansBar ? skinSizeFor(row) : row
        return Number(verticalLayout ? look.height : look.width) || 0
    }
    // The look's length at full size, whatever the panel's length.
    readonly property real edgeLookLength: edgeLookLengthAt(1)
    // The padding the fit counts with, taken once a change has settled (on
    // the next event): a dock's padding is its room for moving icons, which
    // follows its icons, whose size the fit sets.
    property real fitPadding: -1
    onLayoutPaddingChanged: Qt.callLater(takeFitPadding)
    function takeFitPadding() { fitPadding = layoutPadding }
    // How much smaller than set the look is drawn to fit the panel's length
    // (1: as set). It grows with this (the icons and their gaps) from what
    // does not (the paddings). The dock draws its icons, and the room round
    // them for their stands, holograms and glow, that much smaller too.
    readonly property real edgeLengthFit: {
        // Never under the smallest scale LayoutEngine takes.
        const least = Math.min(1, Math.max(0.05, 0.05 / (layoutScale * lookIconFit)))
        if (inBar) return Math.max(least, Math.min(1, barLengthFit))
        if (!edgeLengthSet) return 1
        if (fitPadding < 0) {
            Qt.callLater(takeFitPadding)
            return 1
        }
        const whole = edgeLookLength
        if (!(whole > panelLength)) return 1
        const growth = 2 * (whole - edgeLookLengthAt(0.5))
        if (!(growth > 0)) return 1
        let fit = Math.max(least, Math.min(1, (panelLength - (whole - growth)) / growth))
        // A baked platform does not grow evenly with its icons: drawn
        // smaller until it fits.
        for (let turn = 0; turn < 8 && fit > least; ++turn) {
            const past = edgeLookLengthAt(fit) - panelLength
            if (!(past > 1)) break
            fit = Math.max(least, fit - past / growth)
        }
        return fit
    }
    // How much smaller than set the row is drawn (1: as set): to fit an edge
    // panel's or a bar's length, and to stand inside a skin.
    readonly property real rowFit: edgeLengthFit * lookIconFit
    // How much longer the look is at full size than as drawn to fit the
    // panel's length: with that much more room its icons keep their size,
    // so the dock asks its panel for it.
    readonly property real edgeLengthShort: edgeLengthSet && edgeLengthFit < 1
        ? Math.max(0, edgeLookLength - edgeLookLengthAt(edgeLengthFit)) : 0
    readonly property var segmentLayout: segmentedScene ? LayoutEngine.segmentGeometry(
        laidSegments, laidEntries, layoutPath, iconSize, iconSpacing,
        layoutScale * lookIconFit * edgeLengthFit, layoutPadding, verticalLayout, layoutAngle,
        pathOrientation, geometryCompatibilityProfile, normalEdge, segmentPlaces,
        edgeSmallestPlace(edgeLengthFit), segmentHiltAt(layoutScale * lookIconFit * edgeLengthFit), seatedIndex,
        runsBack) : null
    // A bar lays this scene's segments out among its widgets: where along
    // the bar each segment's first icon stands, by segment id.
    property var segmentPlaces: ({})
    readonly property var segmentSurfaces: segmentRepeater
    // Consumers ask for the segment layout itself. Asking whether the scene is
    // segmented and then reading the layout fails for one evaluation whenever
    // the flag changes first.
    readonly property var configuredLayoutGeometry: segmentLayout
        ? segmentLayout.geometry : LayoutEngine.metrics(
        layoutPath, rowEntryCount, iconSize, iconSpacing, layoutScale * lookIconFit * edgeLengthFit,
        layoutRadius, layoutRows, layoutPadding, verticalLayout,
        layoutAngle, polygonSides, edgeSmallestPlace(edgeLengthFit),
        hiltRoomAt(layoutScale * lookIconFit * edgeLengthFit), hiltBefore)
    // While rotation is enabled the scene keeps the square every angle fits
    // in, so the host is not asked to resize on every frame.
    readonly property var layoutGeometry: sceneRotationEnabled || rotationGeometryAvailable
        ? LayoutEngine.rotationEnvelope(configuredLayoutGeometry)
        : configuredLayoutGeometry
    // A mesh scene draws its entries on the platform's own track, which is
    // not the layout radius. Spacing is measured where the icons really are.
    readonly property real meshTrackRadius:
        surfaceLoader.true3DReady && surfaceLoader.true3DItem
        ? Number(surfaceLoader.true3DItem.entryTrackRadius || 0) : 0
    readonly property var trackGeometry: Object.assign({}, layoutGeometry, {
        trackRadius: meshTrackRadius
    })
    // What the entries are placed with: the track geometry plus how far they
    // have travelled along it.
    readonly property var entryLayoutGeometry: Object.assign({}, trackGeometry, {
        travel: entryTravel
    })
    readonly property var activeThemeSlice: themeRecord(
        themeDefinition ? themeDefinition.slices : [],
        presentationState, themeOrientation)
    readonly property var activeThemeContentRegion: themeRecord(
        themeDefinition ? themeDefinition.contentRegions : [],
        presentationState, themeOrientation)
    readonly property bool skinMetadataUsable: usableSkinMetadata()

    // ---- Baked 2.5D ------------------------------------------------------
    // A baked panel is laid out on the theme's declared anchor track rather
    // than by the path engine. The artwork fixes where an icon may stand, so
    // the track is the geometry; the configured radius only says how large the
    // artwork is drawn, and the configured angle turns it.
    readonly property bool bakedTierRequested:
        String(resolvedRendererTier || "").toLowerCase() === "baked2.5d"
        || (surfaceLoader.true3DRequested && surfaceLoader.bakedRequested)
    readonly property var activeThemeTrack:
        ThemeStateSelection.trackFor(themeDefinition, presentationState)
    readonly property var bakedArtworkSize: buildBakedArtworkSize()
    readonly property bool bakedMetadataUsable: usableBakedMetadata()
    // Limited perspective tilt, declared and clamped by the theme.
    readonly property real bakedTiltDegrees: {
        // definitionValue() deliberately refuses object values on the flat
        // form, because every flat key is a scalar. The 2.5D parameter map is
        // the exception, so it is read directly from both shapes.
        const definition = settings
        if (definition.bakedTilt !== undefined)
            return Number(definition.bakedTilt)
        const section = definition.surface
        const nested = section && typeof section === "object"
            ? section.parameters2_5D : null
        const parameters = nested && typeof nested === "object"
            ? nested
            : definition.surface2_5D && typeof definition.surface2_5D === "object"
                ? definition.surface2_5D : null
        if (!parameters)
            return NaN
        const value = Number(parameters.tilt)
        return isFinite(value) ? value : NaN
    }
    readonly property var bakedTrackMetrics: bakedMetadataUsable
        ? bakedTrackMetricsFor(configuredLayoutGeometry) : null
    // The platform's track for a row laid out as `geometry` says.
    function bakedTrackMetricsFor(geometry) {
        return LayoutEngine.trackMetrics(
            activeThemeTrack, bakedArtworkSize.width, bakedArtworkSize.height,
            entryCount, geometry.iconSize, geometry.padding, geometry.radius,
            // A free panel's entries can go round its track, by turning or
            // travelling, so its box holds every place they pass through.
            bakedTiltDegrees, freeHost || sceneRotationEnabled,
            // The canonical spacing regulates a baked track as it does every
            // other curved one.
            ({ spacing: geometry.spacing, spacingReference: geometry.spacingReference }))
    }

    readonly property var surfaceMetrics: buildSurfaceMetrics()
    readonly property var rendererGeometry: buildRendererGeometry()
    readonly property var rendererStyle: LayoutEngine.themeStyle(
        appearance, customColor, layoutGeometry.iconSize)
    // Requested presentation mechanism and axis, and the mechanisms the
    // resolver actually allowed. The scene passes all three to the motion
    // controller and never decides availability itself.
    readonly property string collapseMechanism: String(definitionValue(
        "presentation", "collapseMechanism", "collapseMechanism", "open"))
    readonly property string collapseAxis: String(definitionValue(
        "presentation", "collapseAxis", "collapseAxis", ""))
    readonly property var availablePresentationMechanisms:
        availableMechanismIds()

    // (More for a free panel's look whose glow is turned up, and the pixel
    // its room is rounded up by.)
    readonly property real effectMargin: Math.max(
        Math.ceil(Math.max(0, Number(rendererStyle.blur || 0)) + Number(rendererStyle.lineWidth || 0) / 2),
        !freeHost || panelDecoration.length > 0 ? 0
            : LayoutEngine.haloPast(rendererStyle, LayoutEngine.lookGlow(rendererStyle, glowIntensity),
                                    Number(layoutGeometry.iconSize || 0) / 2 + Math.max(0, layoutPadding || 0) - 1))

    // A baked panel's content area is the whole scene box: its entries are
    // placed by the track in scene coordinates, not inset into a rectangle.
    readonly property var contentBounds: ({
        x: surfaceMetrics.contentX,
        y: surfaceMetrics.contentY,
        width: bakedMetadataUsable
            ? surfaceMetrics.width : layoutGeometry.width,
        height: bakedMetadataUsable
            ? surfaceMetrics.height : layoutGeometry.height
    })
    readonly property var visualBounds: ({
        x: 0,
        y: 0,
        width: surfaceMetrics.width,
        height: surfaceMetrics.height
    })
    readonly property var effectBounds: ({
        x: -surfaceMetrics.effectLeft,
        y: -surfaceMetrics.effectTop,
        width: surfaceMetrics.width + surfaceMetrics.effectLeft
            + surfaceMetrics.effectRight,
        height: surfaceMetrics.height + surfaceMetrics.effectTop
            + surfaceMetrics.effectBottom
    })
    // How far an edge panel's icons over their stands and its holograms are
    // drawn round the box its icons are laid out in (pedestalHeadroom: away
    // from the screen's edge, a little toward it and to the sides), and that
    // box itself, in which icons grow and hop. A flat look's margins hold
    // this already; a skin's margins are only the skin's own. None on a free
    // panel or in a bar, which keep their own room.
    readonly property var edgeIconRoom: {
        const room = pedestalHeadroom
        if (freeHost || inBar || !(panelThickness > 0)
                || (room.top + room.bottom + room.left + room.right <= 0 && !skinFitsEdgePanel))
            return null
        const box = contentBounds
        return ({ x: box.x - room.left, y: box.y - room.top,
                  width: box.width + room.left + room.right,
                  height: box.height + room.top + room.bottom })
    }
    // How far a flat edge panel's or bar's glow is drawn round its look:
    // the halo its effect draws round the look's shape, the band an edge
    // panel draws or the whole box. None on a free panel, a preview or a 3D
    // panel (its view keeps its glow's room itself).
    readonly property rect edgeGlowBounds: {
        const halo = !freeHost && (inBar || panelThickness > 0) && resolvedRendererTier !== "true3d" && panelGlows
            ? surfaceLoader.glowHalo : 0
        if (!(halo > 0)) return Qt.rect(0, 0, 0, 0)
        const box = surfaceBox, grow = surfaceLoader.glowScale, side = verticalLayout
        // A decoration draws past its box: its glow lies round all it draws.
        if (surfaceLoader.decorationActive) {
            const reach = surfaceLoader.decorationReach || ({})
            const left = Number(reach.left || 0), right = Number(reach.right || 0)
            const top = Number(reach.top || 0), bottom = Number(reach.bottom || 0)
            return Qt.rect(box.x - left - halo, box.y - top - halo,
                           box.width + left + right + 2 * halo, box.height + top + bottom + 2 * halo)
        }
        const boxAcross = side ? box.width : box.height, boxAlong = side ? box.height : box.width
        const shape = skinSpansBar ? boxAcross : surfaceSpanned ? surfaceBand
            : edgePanelBand ? Number(edgePanelGeometry.bandWidth) : boxAcross
        const across = shape * grow / 2 + halo, along = boxAlong * grow / 2 + halo
        const middleX = box.x + box.width / 2, middleY = box.y + box.height / 2
        return side ? Qt.rect(middleX - across, middleY - along, 2 * across, 2 * along)
                    : Qt.rect(middleX - along, middleY - across, 2 * along, 2 * across)
    }
    // The same for a bar's window, which reaches as far as its glow: in 3D
    // all its view covers, the glow's room with it.
    readonly property rect barGlowBounds: resolvedRendererTier === "true3d"
        ? (panelGlows && surfaceLoader.true3DReady && surfaceLoader.true3DItem
            ? surfaceLoader.true3DItem.drawnBounds : Qt.rect(0, 0, 0, 0))
        : edgeGlowBounds
    // Where the panel is drawn, in its own coordinates: its box with the
    // effects' margins, as far as a 3D scene reaches out of the box -
    // scaled, tilted or moved, nothing of it is cut at the box - and, on an
    // edge panel, as far as its icons over their stands, its holograms and
    // its glow are drawn. The host lets input reach it there; the widget's
    // own size stays the box's.
    readonly property rect drawnBounds: {
        const effect = effectBounds
        const parts = [effect]
        if (surfaceLoader.true3DReady && surfaceLoader.true3DItem)
            parts.push(surfaceLoader.true3DItem.drawnBounds)
        const glow = edgeGlowBounds
        if (glow.width > 0 && glow.height > 0)
            parts.push(glow)
        if (barButtonsPast > 0) {
            const box = surfaceBox, deep = surfaceSpanThickness + barButtonsPast
            const from = barSide - (screenEdge === "right" || screenEdge === "bottom" ? barButtonsPast : 0)
            parts.push(verticalLayout ? Qt.rect(from, box.y, deep, box.height) : Qt.rect(box.x, from, box.width, deep))
        }
        // Only room that really reaches past the margins counts, so a panel
        // whose margins hold it already is drawn exactly as before.
        const room = edgeIconRoom
        if (room && (room.x < effect.x - 0.01 || room.y < effect.y - 0.01
                     || room.x + room.width > effect.x + effect.width + 0.01
                     || room.y + room.height > effect.y + effect.height + 0.01))
            parts.push(room)
        if (parts.length === 1)
            return Qt.rect(effect.x, effect.y, effect.width, effect.height)
        const box = LayoutEngine.unitedBounds(parts)
        return Qt.rect(box.x, box.y, box.width, box.height)
    }
    // Where the panel is seen, in its own coordinates: on a 3D panel the
    // scene alone, which may stand away from the widget's box; elsewhere
    // the box with its effects.
    readonly property rect visibleBounds: {
        const scene = surfaceLoader.true3DReady && surfaceLoader.true3DItem
            ? surfaceLoader.true3DItem.drawnBounds : null
        return scene && scene.width > 0 && scene.height > 0
            ? Qt.rect(scene.x, scene.y, scene.width, scene.height) : drawnBounds
    }
    // The panel as drawn, in its own coordinates: on a 3D panel the box
    // round its platform and icons as drawn (folderKeepOut()), which may
    // stand away from the widget's box; elsewhere the box with its effects.
    function seenBounds() {
        const keep = surfaceLoader.true3DReady ? folderKeepOut() : null
        if (keep) {
            const parts = (keep.hull || []).map(function(point) {
                return { x: point.x, y: point.y, width: 0, height: 0 }
            }).concat(keep.rects || [])
            const box = parts.length ? LayoutEngine.unitedBounds(parts) : null
            if (box && box.width > 0 && box.height > 0) return box
        }
        return { x: drawnBounds.x, y: drawnBounds.y, width: drawnBounds.width, height: drawnBounds.height }
    }
    // How much of its track the panel's icons get as drawn: on a 3D panel
    // its platform's size as drawn, or with `asSeen` what its tilt and depth
    // leave them (PanelScene3D.seenTrackFactor); on a flat one 1.
    function seenTrackFactor(gap, asSeen) {
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        if (!mesh || typeof mesh.seenTrackFactor !== "function") return 1
        const closed = ["circular", "ring", "ellipse", "polygon", "triangle", "square", "pentagon",
                        "hexagon", "octagon", "star", "mobius"].includes(layoutPath)
        const open = ["arc", "semicircle", "fan", "radial"].includes(layoutPath)
        return closed || open ? mesh.seenTrackFactor(gap, closed, asSeen === true) : 1
    }
    // How large the panel's icons are drawn against their own size: on a 3D
    // panel the nearest one's, elsewhere 1.
    function drawnIconScale() {
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        const drawn = mesh && mesh.projectedEntryGeometry ? mesh.projectedEntryGeometry : []
        let largest = 0
        for (let index = 0; index < drawn.length; ++index)
            if (drawn[index]) largest = Math.max(largest, Number(drawn[index].height) || 0)
        return largest > 0 ? largest / Math.max(1, layoutGeometry.iconSize) : 1
    }
    readonly property var inputRegion: ({
        x: 0,
        y: 0,
        width: surfaceMetrics.width,
        height: surfaceMetrics.height
    })
    // Presentation tracks. These are outputs of one controller, so the live
    // applet, the Studio preview and a preset card cannot draw a collapse
    // differently from one another.
    readonly property var motionTracks: motionController.tracks
    readonly property string presentationTrackForm: motionController.trackForm
    readonly property string resolvedPresentationMechanism:
        motionController.resolvedMechanism
    readonly property string mechanismFallbackReason:
        motionController.fallbackReason
    readonly property string mechanismRequiredRendererTier:
        motionController.requiresRendererTier
    readonly property real collapseProgress: motionController.collapseProgress
    onCollapseProgressChanged: if (collapseProgress <= 0 && surfaceToneAwaited) surfaceToneTimer.restart()
    // Where entries may still be drawn. While the panel is open this is the
    // whole scene box, so magnification and motion headroom are untouched.
    readonly property var entryClipRect: entryClipActive
        ? motionController.contentClip
        : ({ x: 0, y: 0, width: surfaceMetrics.width,
             height: surfaceMetrics.height })
    readonly property bool entryClipActive: collapseProgress > 0 && !bladeCollapses

    readonly property var revealHandle: buildRevealHandle()
    readonly property var popupAnchors: buildPopupAnchors()
    readonly property var previewAnchors: ({
        center: {
            x: surfaceMetrics.width / 2,
            y: surfaceMetrics.height / 2
        },
        entries: popupAnchors.entries
    })
    readonly property bool fallbackApplied:
        surfaceLoader.fallbackApplied
        || Boolean(capabilityRenderer.fallbackApplied)
        || String(runtimeState ? runtimeState.rendererFallback || "" : "")
            .length > 0
    readonly property string fallbackReason: {
        const runtimeReason = String(
            runtimeState ? runtimeState.rendererFallback || "" : "")
        if (runtimeReason.length > 0)
            return runtimeReason
        if (surfaceLoader.fallbackReason.length > 0)
            return surfaceLoader.fallbackReason
        if (capabilityRenderer.fallbackApplied)
            return String(capabilityRenderer.reasonCode || "capability-fallback")
        return ""
    }
    readonly property string effectiveRendererTier:
        surfaceLoader.effectiveRendererTier
    readonly property var true3DCapability: rendererCapabilityProbe.capability
    readonly property var runtimeCapabilityStatus: ({
        available: hostCapabilities
            && hostCapabilities.available !== undefined
            ? Boolean(hostCapabilities.available) : true,
        requestedRendererTier: requestedRendererTier,
        resolvedRendererTier: resolvedRendererTier,
        effectiveRendererTier: effectiveRendererTier,
        true3d: true3DCapability,
        fallbackApplied: fallbackApplied,
        fallbackReason: fallbackReason
    })
    RendererCapabilityProbe {
        id: rendererCapabilityProbe
    }
    readonly property var visualPanel: surfaceLoader.surfaceItem
    readonly property var iconDelegates: entryRepeater
    // Baked 2.5D outputs. `activeTrackMetrics` is null whenever the scene is
    // not laid out on a track, so a consumer cannot mistake a procedural or
    // skinned panel for a perspective one.
    // The instantiated renderer item for the active tier. `visualPanel` is the
    // drawn stack inside it; this is the renderer that owns that stack, which
    // is what a host or a test asks about resource and animation state.
    readonly property var activeSurfaceRenderer:
        surfaceLoader.true3DReady ? surfaceLoader.true3DItem
        : surfaceLoader.bakedReady ? surfaceLoader.bakedItem
        : surfaceLoader.skinnedReady ? surfaceLoader.skinnedItem : null
    readonly property var activeTrackMetrics: bakedTrackMetrics
    readonly property real occlusionDepth: surfaceLoader.occlusionDepth
    readonly property var foregroundOcclusionItem: foregroundOcclusion.item
    // Which input region is active: the package alpha mask for a skin, the
    // geometry band for a free radial scene, or the plain rectangle.
    // A baked platform is a solid shape inside a much larger box, so its input
    // region is the package's own alpha mask combined with the entry
    // rectangles: the empty desktop around and inside the platform passes
    // through, while an icon standing proud of the rim stays clickable.
    readonly property bool bakedInputActive:
        bakedMetadataUsable && surfaceLoader.inputMaskItem !== null
    // A true-3D free scene answers for itself whatever its layout, so input
    // reaches it wherever it is drawn, out of the box too.
    readonly property bool geometryHitRegionActive:
        freeHost && (bakedInputActive || surfaceLoader.true3DReady
                     || (!surfaceLoader.inputMaskItem
                         && LayoutEngine.supportsWholeSceneRotation(layoutPath)))
    readonly property string activeInputRegionKind:
        bakedInputActive && geometryHitRegionActive ? "platform-mask"
        : surfaceLoader.inputMaskItem ? "alpha-mask"
        : geometryHitRegionActive ? "geometry-band" : "rectangle"
    // The entries' rectangles, the row's alone (rowRects) and with the entry
    // in a decoration's seat. The row's are worked out without the seat: a
    // bar places this scene by them, and the seat's place in the scene
    // follows from where the scene stands.
    readonly property var rowRects: buildRowRects()
    readonly property var entryRects: seatedIndex < 0 ? rowRects : rowRects.map(function(rect, index) {
        return index === seatedIndex ? entryGeometryAt(index).entryBounds : rect
    })
    // Where each entry shows itself at rest, in the scene's coordinates: its
    // cell and, over a stand or in a hologram's light, its icon away from
    // the screen edge, with room round it for its glow - where an edge
    // panel drawn past its panel takes the pointer. On a 3D edge panel the
    // entry's rectangle is already its icon as drawn, floating where it
    // floats: it is joined with the entry's own place in the row, each at
    // its own size, rather than with a copy of it moved further out (which
    // took clicks in an empty strip past the icon).
    readonly property var entryShownRects: {
        const size = drawnIconSize
        const definition = settings
        const hologram = PlatformGeometry.hologramLayout(definition, size, pedestalOnPath, screenEdge)
        const stand = PlatformGeometry.pedestalLayout(definition, size, true)
        const raise = hologram.on ? hologram.raise : stand.drawn ? stand.raise : 0
        const way = PlatformGeometry.standDirection(screenEdge, pedestalOnPath)
        const glow = definition.hologramIcons === true ? size * 0.2 : 0
        const drawn3D = !freeHost && surfaceLoader.true3DReady
        return entryRects.map(function(cell, index) {
            if (!(cell.width > 0)) return cell
            const place = drawn3D ? baseEntryGeometryAt(index).entryBounds : null
            const other = place && place.width > 0 ? place
                : { x: cell.x + way.x * raise, y: cell.y + way.y * raise, width: cell.width, height: cell.height }
            const left = Math.min(cell.x, other.x) - glow, top = Math.min(cell.y, other.y) - glow
            const right = Math.max(cell.x + cell.width, other.x + other.width) + glow
            const bottom = Math.max(cell.y + cell.height, other.y + other.height) + glow
            return { x: left, y: top, width: right - left, height: bottom - top }
        })
    }

    containmentMask: sceneEditActive ? null
        : geometryHitRegionActive ? geometryHitRegion
        : surfaceLoader.inputMaskItem ? surfaceLoader.inputMaskItem : null

    function containsInputPoint(point) {
        if (segmentLayout) {
            return segmentLayout.segments.some(function(run) {
                return point.x >= run.x && point.y >= run.y
                    && point.x <= run.x + run.width && point.y <= run.y + run.height
            })
        }
        if (geometryHitRegionActive)
            return geometryHitRegion.contains(point)
        if (surfaceLoader.inputMaskItem)
            return surfaceLoader.inputMaskItem.contains(point)
        const x = Number(point.x)
        const y = Number(point.y)
        return x >= 0 && y >= 0 && x <= width && y <= height
    }

    function entryPointVisible(index, point) {
        if (index < 0 || index >= entryCount) return false
        // The entry's own item already holds this geometry; recomputing the
        // placement for every hit test was the cost of every pointer move.
        const item = entryItemAt(index)
        const geometry = item && item.geometryOutput ? item.geometryOutput : entryGeometryAt(index)
        if (geometry.onTrack === false || Number(geometry.trackVisibility ?? 1) <= 0) return false
        if (surfaceLoader.true3DReady)
            return surfaceLoader.true3DItem.entryPointVisible(index, point)
        if (bakedMetadataUsable && Number(geometry.depthOrder) < occlusionDepth
                && foregroundOcclusion.item && foregroundOcclusion.item.occludesPoint(point))
            return false
        return true
    }

    function buildRowRects() {
        const rects = []
        for (let index = 0; index < entryCount; ++index) {
            const output = index === seatedIndex ? null : entryGeometryAt(index)
            // An entry off its path (or leaving or coming back onto an open
            // one) has no rectangle to press, nor has the row one for the
            // entry in the seat. The list keeps one record per entry; this
            // one can contain no point.
            if (!output || output.onTrack === false) {
                rects.push({ x: -100000, y: -100000, width: 0, height: 0 })
                continue
            }
            rects.push(output.entryBounds || {
                x: output.position.x, y: output.position.y,
                width: layoutGeometry.iconSize, height: layoutGeometry.iconSize
            })
        }
        return rects
    }

    function definitionValue(sectionName, key, flatKey, fallback) {
        const definition = settings
        const section = definition[sectionName]
        if (section && typeof section === "object"
                && section[key] !== undefined && section[key] !== null)
            return section[key]
        const flatValue = definition[flatKey]
        if (flatValue !== undefined && flatValue !== null
                && typeof flatValue !== "object")
            return flatValue
        return fallback
    }

    function iconValue(key, flatKey, fallback) {
        if (iconStyleDefinition && typeof iconStyleDefinition === "object"
                && iconStyleDefinition[key] !== undefined
                && iconStyleDefinition[key] !== null)
            return iconStyleDefinition[key]
        return definitionValue("iconStyle", key, flatKey, fallback)
    }

    function values(value) {
        return value && value.length !== undefined ? value : []
    }

    function themeRecord(collection, state, orientation) {
        const candidates = values(collection)
        for (let index = 0; index < candidates.length; ++index) {
            const candidate = candidates[index]
            if (String(candidate.state || "") === state
                    && String(candidate.orientation || "") === orientation)
                return candidate
        }
        return null
    }

    function availableMechanismIds() {
        const source = hostCapabilities && typeof hostCapabilities === "object"
            ? hostCapabilities.presentationMechanisms : null
        const decisions = values(source)
        const result = []
        for (let index = 0; index < decisions.length; ++index) {
            const decision = decisions[index]
            if (decision && typeof decision === "object"
                    && decision.available === true)
                result.push(String(decision.id || ""))
        }
        return result
    }

    function usableSkinMetadata() {
        if (String(resolvedRendererTier || "").toLowerCase() !== "skinned2d"
                && !(surfaceLoader.true3DRequested && surfaceLoader.skinnedRequested))
            return false
        const theme = themeDefinition || ({})
        if (theme.valid !== true
                || String(theme.format || "") !== "org.archdock.theme"
                || Number(theme.version || 0) !== 2)
            return false
        const candidateId = String(theme.id || theme.themeId || "")
        if (themeId.length > 0 && candidateId.length > 0
                && candidateId !== themeId)
            return false
        const slice = activeThemeSlice
        const region = activeThemeContentRegion
        if (!slice || !slice.sourceRect || !region || !region.rect
                || String(region.shape || "rect") !== "rect")
            return false
        const source = slice.sourceRect
        const content = region.rect
        const sourceWidth = Number(source.width || 0)
        const sourceHeight = Number(source.height || 0)
        const fixedStart = Number(slice.fixedStart || 0)
        const fixedEnd = Number(slice.fixedEnd || 0)
        const centerStart = Number(source.x || 0) + fixedStart
        const centerEnd = Number(source.x || 0) + sourceWidth - fixedEnd
        const contentStart = Number(content.x || 0)
        const contentEnd = contentStart + Number(content.width || 0)
        return sourceWidth > 0 && sourceHeight > 0
            && fixedStart >= 0 && fixedEnd >= 0
            && fixedStart + fixedEnd < sourceWidth
            && Number(content.width || 0) > 0
            && Number(content.height || 0) > 0
            && Number(content.y || 0) >= Number(source.y || 0)
            && Number(content.y || 0) + Number(content.height || 0)
                <= Number(source.y || 0) + sourceHeight
            && contentStart >= centerStart && contentEnd <= centerEnd
    }

    // Which declared state's artwork describes the panel's size. Kept strict:
    // a theme that does not declare the state it is asked for has no baked
    // geometry, and the scene falls back rather than guessing at one.
    function buildBakedArtworkSize() {
        const stateId = ThemeStateSelection.normalizedState(presentationState)
        const roles = ["rear", "surface"]
        for (let index = 0; index < roles.length; ++index) {
            const layer = ThemeStateSelection.layerForRole(
                themeDefinition, stateId, roles[index])
            if (!layer)
                continue
            const rect = layer.sourceRect
            if (rect && Number(rect.width) > 0 && Number(rect.height) > 0) {
                return {
                    width: Number(rect.width),
                    height: Number(rect.height)
                }
            }
            const asset = ThemeStateSelection.objectById(
                themeDefinition ? themeDefinition.assets : [], layer.asset)
            const natural = asset ? asset.naturalSize : null
            if (natural && Number(natural.width) > 0
                    && Number(natural.height) > 0) {
                return {
                    width: Number(natural.width),
                    height: Number(natural.height)
                }
            }
        }
        return { width: 0, height: 0 }
    }

    function usableBakedMetadata() {
        if (!bakedTierRequested)
            return false
        if (!ThemeStateSelection.isThemeProjection(themeDefinition))
            return false
        const candidateId = String(
            themeDefinition.id || themeDefinition.themeId || "")
        if (themeId.length > 0 && candidateId.length > 0
                && candidateId !== themeId)
            return false
        const track = activeThemeTrack
        if (!track)
            return false
        return bakedArtworkSize.width > 0 && bakedArtworkSize.height > 0
            && Number(track.radiusX) > 0 && Number(track.radiusY) > 0
    }

    // How much longer than its row a panel set to a length is drawn. A skin
    // or a baked platform is drawn as long as its row makes it.
    readonly property real edgeLengthExtra: edgeLengthSet && !bakedMetadataUsable
            && (!skinMetadataUsable || skinSpansBar)
        ? Math.max(0, panelLength - Number((verticalLayout ? layoutGeometry.height : layoutGeometry.width) || 0)) : 0
    function buildSurfaceMetrics() {
        if (bakedMetadataUsable && bakedTrackMetrics) {
            const margins = themeDefinition.effectMargins || ({})
            const scale = Number(bakedTrackMetrics.scale || 1)
            return {
                width: bakedTrackMetrics.width,
                height: bakedTrackMetrics.height,
                contentX: 0,
                contentY: 0,
                effectLeft: Math.max(0, Number(margins.left || 0)) * scale,
                effectTop: Math.max(0, Number(margins.top || 0)) * scale,
                effectRight: Math.max(0, Number(margins.right || 0)) * scale,
                effectBottom: Math.max(0, Number(margins.bottom || 0)) * scale,
                // A baked platform declares no end caps, so a collapse keeps
                // no handle of its own; the presentation controller supplies
                // the bounded minimum instead.
                handleExtent: 0
            }
        }
        // A skin along a bar is drawn along the whole bar, round icons laid
        // out as on a flat panel.
        if (!skinMetadataUsable || skinSpansBar) {
            const extra = edgeLengthExtra
            return {
                width: layoutGeometry.width + (verticalLayout ? 0 : extra),
                height: layoutGeometry.height + (verticalLayout ? extra : 0),
                contentX: verticalLayout ? 0 : extra / 2,
                contentY: verticalLayout ? extra / 2 : 0,
                // A decoration reaches out as far as it is drawn; in a bar
                // it is drawn within the bar's panel.
                effectLeft: Math.max(effectMargin, sceneDecorationReach.left) + pedestalHeadroom.left,
                effectTop: Math.max(effectMargin, sceneDecorationReach.top) + pedestalHeadroom.top,
                effectRight: Math.max(effectMargin, sceneDecorationReach.right) + pedestalHeadroom.right,
                effectBottom: Math.max(effectMargin, sceneDecorationReach.bottom) + pedestalHeadroom.bottom,
                handleExtent: 0
            }
        }

        const source = activeThemeSlice.sourceRect
        const content = activeThemeContentRegion.rect
        const sourceX = Number(source.x || 0)
        const sourceY = Number(source.y || 0)
        const fixedStart = Number(activeThemeSlice.fixedStart || 0)
        const skin = skinSizeFor(layoutGeometry)
        const verticalScale = skin.verticalScale
        const margins = themeDefinition.effectMargins || ({})
        return {
            width: skin.width,
            height: skin.height,
            contentX: skin.startWidth
                + (Number(content.x || 0) - sourceX - fixedStart)
                    * skin.centerScale,
            // The row's middle on the middle of the skin's inside. On a panel
            // Plasma holds the row's box is deeper than that: it holds the
            // room its icons grow and hop in.
            contentY: (Number(content.y || 0) - sourceY) * verticalScale + (skinFitsEdgePanel
                ? (Number(content.height || 0) * verticalScale - layoutGeometry.height) / 2 : 0),
            effectLeft: Math.max(0, Number(margins.left || 0))
                * verticalScale,
            effectTop: Math.max(0, Number(margins.top || 0))
                * verticalScale,
            effectRight: Math.max(0, Number(margins.right || 0))
                * verticalScale,
            effectBottom: Math.max(0, Number(margins.bottom || 0))
                * verticalScale,
            // The declared end caps are what a fully collapsed shell keeps,
            // and therefore what the user has left to hover it back open.
            handleExtent: skin.startWidth + skin.endWidth
        }
    }
    // A skin round a row laid out as `geometry` says: its middle as long as
    // the row, and as deep as the panel Plasma holds along an edge, elsewhere
    // as deep as the row.
    function skinSizeFor(geometry) {
        const source = activeThemeSlice.sourceRect
        const content = activeThemeContentRegion.rect
        const fixedStart = Number(activeThemeSlice.fixedStart || 0)
        const fixedEnd = Number(activeThemeSlice.fixedEnd || 0)
        const verticalScale = skinFitsEdgePanel ? skinScale : geometry.height / Number(content.height || 1)
        const centerScale = geometry.width / Number(content.width || 1)
        const startWidth = fixedStart * verticalScale
        const endWidth = fixedEnd * verticalScale
        return {
            width: startWidth + (Number(source.width || 0) - fixedStart - fixedEnd) * centerScale + endWidth,
            height: Number(source.height || 0) * verticalScale,
            startWidth: startWidth, endWidth: endWidth,
            verticalScale: verticalScale, centerScale: centerScale
        }
    }

    // How much longer an edge panel's widget is made for its decoration's
    // ends (a hilt, a broom's tail, a band running on past its end icons),
    // and how far the scene stands off the widget's centre so each end has
    // its own room: the ends lie along the panel, where a thin panel has
    // room; across it the decoration fits the panel's thickness, which grows
    // for one that rises past its band (thicknessWanted).
    // Whether a decoration is drawn in the look's place.
    readonly property bool decorationDrawn: surfaceLoader.decorationActive
    // Whether the panel wears one, flat or in 3D: its icons stand on it bare
    // (IconScene.panelDecorated).
    readonly property bool wearsDecoration: decorationDrawn || decoratedScene !== null
    // The 3D scene that wears it in its platform's place, null elsewhere.
    readonly property var decoratedScene: surfaceLoader.true3DReady && surfaceLoader.true3DItem !== null
        && surfaceLoader.true3DItem.decorationWanted === true ? surfaceLoader.true3DItem : null
    // The room its ends take along the panel (decorationAlongRoom) as
    // measured when it was last made. Its live reach is measured against the
    // scene's length, which a panel set to a length takes from this room;
    // while the decoration is made again for a new length that reach is not
    // yet true, and reading it at once would chase itself. A change of a
    // pixel or two (rounding) is left, so that it settles.
    property real madeDecorationAlong: 0
    // That room whole, kept for a 3D scene whose decoration is still being
    // made (the flat one it was drawn as had about the same), so that the
    // panel does not shrink and grow again meanwhile.
    property var madeDecorationRoom: null
    // Without a decoration there is no room to keep (read by a handler: the
    // decoration's readiness follows its size, which this room sets; and once
    // a change from flat to 3D is through).
    onWearsDecorationChanged: Qt.callLater(root.dropDecorationRoom)
    function dropDecorationRoom() {
        if (wearsDecoration) return
        madeDecorationAlong = 0
        madeDecorationRoom = null
    }
    Connections {
        target: decoratedScene ? decoratedScene.decorationBaker
            : surfaceLoader.decorationItem ? surfaceLoader.decorationItem.baker : null
        ignoreUnknownSignals: true
        // Read once the decoration has noted the box it was made for (after
        // this signal's other handlers), outside the signal's own pass.
        function onBaked() { Qt.callLater(root.takeMadeDecorationAlong) }
    }
    // A 3D one's room follows its tilt too.
    onDecorationAlongRoomChanged: if (decoratedScene) Qt.callLater(root.takeMadeDecorationAlong)
    function takeMadeDecorationAlong() {
        if (!wearsDecoration || (decoratedScene && !decoratedScene.edgeDecorationReach)) return
        const room = Number((verticalLayout ? decorationAlongRoom.height : decorationAlongRoom.width) || 0)
        if (Math.abs(room - madeDecorationAlong) > 2 || !madeDecorationRoom) {
            madeDecorationAlong = room
            madeDecorationRoom = decorationAlongRoom
        }
    }
    readonly property var decorationAlongRoom: {
        const none = ({ width: 0, height: 0, offsetX: 0, offsetY: 0 })
        if (freeHost || inBar || !(decoratedScene || surfaceLoader.decorationActive)) return none
        const reach = decoratedScene ? decoratedScene.edgeDecorationReach : sceneDecorationReach
        if (!reach) return madeDecorationRoom || none
        return verticalLayout
            ? ({ width: 0, height: reach.top + reach.bottom, offsetX: 0, offsetY: (reach.top - reach.bottom) / 2 })
            : ({ width: reach.left + reach.right, height: 0, offsetX: (reach.left - reach.right) / 2, offsetY: 0 })
    }

    // The icons' centres at rest, for a decoration to stand round: where
    // they stand before any travel along the path, and on a turning panel
    // turned back to the resting angle the decoration is drawn at.
    // An Arch Dock bar draws its look along its whole length and as deep as
    // the bar, its widgets and icons inside it: the surface
    // reaches surfaceSpanBefore before this scene's box and surfaceSpanAfter
    // after it along the bar, and surfaceSpanThickness across, while the
    // entries keep their place. For looks drawn flat along a line.
    property real surfaceSpanBefore: 0
    property real surfaceSpanAfter: 0
    property real surfaceSpanThickness: 0
    // How thick a Plasma-held edge panel is across its edge (the widget's
    // own size there, which Plasma gives it); 0 elsewhere. This scene is
    // deeper than the panel (room for magnification) and centred across it,
    // but for rowShift.
    property real panelThickness: 0
    // How thick that panel was set to be, where its decoration or skin has
    // made it thicker since; 0: as thick as it is.
    property real setThickness: 0
    readonly property bool inPlasmaPanel: !freeHost && !inBar && panelThickness > 0
    // How thick a Plasma-held panel has to be for the decoration it wears to
    // be drawn whole, its band as wide as the thickness set holds it, or for
    // the skin it wears to hold its icons at the size set. 0: nothing asked;
    // -1: not known yet, the decoration still being made.
    readonly property real thicknessWanted: {
        if (skinFitsEdgePanel) return skinThicknessWanted
        if (!inPlasmaPanel || !panelDecoration.length) return 0
        if (decoratedScene) return Number(decoratedScene.thicknessWanted)
        // In 3D, whose scene is still on its way.
        if (edgePanel3D && surfaceLoader.fallbackReason === "renderer-loading") return -1
        if (!surfaceLoader.decorationActive) return 0
        const item = surfaceLoader.decorationItem
        return item ? Number(item.thicknessWanted) : -1
    }
    // How far this scene's middle stands from the panel's across it: a
    // decoration that rises farther one way has the room there. The host
    // places the scene by it.
    readonly property point rowShift: {
        const item = freeHost || inBar ? null
            : decoratedScene || (surfaceLoader.decorationActive ? surfaceLoader.decorationItem : null)
        const toEdge = screenEdge === "bottom" || screenEdge === "right" ? 1 : -1
        const across = item ? Number(item.rowShiftAcross) || 0 : barFit ? toEdge * barFit.iconToEdge : 0
        return verticalLayout ? Qt.point(across, 0) : Qt.point(0, across)
    }
    // In an Arch Dock bar: told by the bar's depth alone, which nothing in
    // this scene's own size feeds back into.
    readonly property bool inBar: surfaceSpanThickness > 0
    // An edge panel that holds its icons whole (no window reaches past it)
    // keeps their motion inside it, across its row.
    property bool motionKeptInPanel: false
    readonly property bool motionWithinPanel: motionKeptInPanel && !freeHost && !inBar && panelThickness > 0
    // Whether a window reaches past the panel for what the dock draws there
    // (the host says; true where it does not). A Plasma-held flat panel
    // without one fades its glow out over the last pixels before its
    // window's inner edge, as a decoration fades at a window's edge.
    property bool roomPastPanel: true
    // The window round the scene, in the scene's own coordinates, where the
    // host knows it (a Plasma panel's window, taller than the dock where
    // Plasma keeps margins, as round a floating panel); empty where it does
    // not.
    property rect hostWindowRect: Qt.rect(0, 0, 0, 0)
    // How deep a Plasma-held edge panel's segments may draw their own
    // backgrounds, round its middle: as far as its window reaches on the
    // nearer side (the screen's edge bounds the window on one side), and at
    // least the panel's thickness. Deeper, a background would be cut flat.
    // 0 (no limit) where no window is known, as in Panel Studio's preview:
    // nothing cuts the background there, so it keeps its own depth.
    readonly property real segmentAcrossRoom: {
        if (!edgePanelBand) return 0
        if (!(hostWindowRect.width > 0 && hostWindowRect.height > 0)) return 0
        const side = verticalLayout, middle = (side ? width : height) / 2
        const start = side ? hostWindowRect.x : hostWindowRect.y
        const end = start + (side ? hostWindowRect.width : hostWindowRect.height)
        return Math.max(panelThickness, 2 * Math.min(middle - start, end - middle))
    }
    readonly property real edgeWindowFade: 3
    readonly property var edgeGlowFade: {
        if (roomPastPanel || !edgePanelBand || !(surfaceLoader.glowHalo > 0)) return null
        const side = verticalLayout, extent = side ? width : height, thickness = panelThickness
        const inward = screenEdge === "bottom" || screenEdge === "right" ? 1 : -1
        // The panel window's inner edge: where the host says it is, else the
        // panel's thickness round the panel's middle.
        const known = hostWindowRect.width > 0 && hostWindowRect.height > 0
        const windowStart = side ? hostWindowRect.x : hostWindowRect.y
        const windowEnd = windowStart + (side ? hostWindowRect.width : hostWindowRect.height)
        const gone = known ? (inward > 0 ? Math.ceil(windowStart) : Math.floor(windowEnd))
            : inward > 0 ? Math.ceil((extent - thickness) / 2 - (side ? rowShift.x : rowShift.y))
                         : Math.floor((extent + thickness) / 2 - (side ? rowShift.x : rowShift.y))
        const whole = gone + inward * edgeWindowFade
        const drawn = drawnBounds
        const alongStart = Math.floor(side ? drawn.y : drawn.x)
        const alongEnd = Math.ceil(side ? drawn.y + drawn.height : drawn.x + drawn.width)
        const acrossStart = inward > 0 ? gone : Math.floor(side ? drawn.x : drawn.y)
        const acrossEnd = inward > 0 ? Math.ceil(side ? drawn.x + drawn.width : drawn.y + drawn.height) : gone
        return ({ gone: gone, whole: whole, acrossX: side,
                  rect: side ? Qt.rect(acrossStart, alongStart, acrossEnd - acrossStart, alongEnd - alongStart)
                             : Qt.rect(alongStart, acrossStart, alongEnd - alongStart, acrossEnd - acrossStart) })
    }
    // Along a side bar the bar runs down the screen.
    property bool barVertical: false
    // The groups of icons a bar lays out among its widgets, each as far as
    // its icons reach along the bar: one per segment, or one for all the
    // icons; and where the first of them starts inside this scene.
    // The lengths come from the segments laid out on their own, not where
    // the bar put them: the bar sizes the groups' places from them, and
    // puts the groups by those places, so the places must not feed back.
    readonly property var barGroups: {
        if (!inBar) return []
        // Holding nothing, the dock keeps one icon's room, where its sign
        // inviting drops stands (barEmptyRoom); the same with its only icon in
        // the decoration's seat, which is not in the row. A hilt the bar grows
        // for stands beside it, as beside one icon alone.
        if (rowEntryCount === 0) {
            const room = hiltRoomAt(layoutScale * rowFit), own = barEmptyRoom ? iconSize : 0
            return [Object.assign({ id: "main", length: own + room, whole: own + room },
                                  room > 0 ? { hiltAt: (own + room) / 2, hiltAlone: true, hiltExtra: room } : ({}))]
        }
        if (!segmentedScene)
            return [barGroup("main", rowRects, null)]
        const packed = LayoutEngine.segmentGeometry(
            laidSegments, laidEntries, layoutPath, iconSize, iconSpacing,
            layoutScale * rowFit, layoutPadding, verticalLayout, layoutAngle,
            pathOrientation, geometryCompatibilityProfile, placementEdge, undefined, edgeSmallestPlace(edgeLengthFit),
            segmentHiltAt(layoutScale * rowFit), seatedIndex)
        return packed.segments.map(function(run) {
            return barGroup(run.id, packed.entries.map(function(output) {
                return output ? output.entryBounds : null }), run.indices)
        })
    }
    // What the groups are called, without the parts they are cut into: the
    // segments' own names, or "main" for one plain row, whatever its segment is
    // called.
    readonly property var barSegments: segmentsShow
        ? segmentDefinitions.map(function(segment) { return String(segment.id || "main") }) : ["main"]
    // And what the one segment is called that such a row is ("" with more).
    readonly property string barRowSegment: segmentDefinitions.length === 1 ? String(segmentDefinitions[0].id || "main") : ""
    // One of them, from its icons in `rects` (those at `indices`, or all).
    // The one parted for a hilt also says where from its start the hilt's
    // middle is (`hiltAt`): half way between the icons either side of it, of
    // which an odd group has one more before it than after. And how much
    // longer the hilt makes it (`hiltExtra`): one icon alone (`hiltAlone`)
    // has the hilt's whole room after it. `whole`: its length with the icons as
    // large as they are set.
    function barGroup(id, rects, indices) {
        const length = rectsExtent(rects, indices), scale = layoutScale * rowFit
        const room = segmentedScene && id !== barHiltGroup ? 0 : hiltRoomAt(scale)
        const own = (indices ? indices.map(function(index) { return rects[index] }) : rects)
            .filter(function(rect) { return rect && rect.x > -1000 })
        const segment = segmentedScene ? laidSegments.filter(function(own) { return String(own.id) === id })[0] : null
        const spacing = segment && Number(segment.spacing) >= 0 ? Number(segment.spacing) : iconSpacing
        const icons = Object.assign({ count: own.length, slot: (iconSize + spacing) * scale }, barGroupIcons(id, rects, indices))
        if (!(room > 0) || !own.length) return Object.assign({ id: id, length: length, whole: length / edgeLengthFit }, icons)
        const along = barVertical ? "y" : "x", size = barVertical ? "height" : "width"
        const middle = function(rect) { return Number(rect[along]) + Number(rect[size]) / 2 }
        const before = own.length > 1 && hiltBefore > 0 ? Math.min(own.length - 1, hiltBefore) : Math.ceil(own.length / 2)
        const last = own[before - 1], next = own[before]
        const at = next ? (middle(last) + middle(next)) / 2 : middle(last) + room / 2
        const long = next ? length : length + room
        return Object.assign({ id: id, length: long, whole: long / edgeLengthFit, hiltAt: at - Number(own[0][along]),
                               hiltAlone: !next, hiltExtra: next ? Math.max(0, room - icons.slot) : room }, icons)
    }
    // Its icons by id, in their order, and where between two of them something
    // else can be put: how far from the side of the first (whichever way the
    // row runs), and the part of it that then goes on behind that (`barCuts`).
    function barGroupIcons(id, rects, indices) {
        const along = barVertical ? "y" : "x", size = barVertical ? "height" : "width", segment = id.split("~")[0]
        const own = (indices || rects.map(function(rect, index) { return index })).filter(function(index) {
            return rects[index] && rects[index].x > -1000 && orderedEntries[index] }).sort(function(a, b) { return a - b })
        const idOf = function(index) { return String(orderedEntries[index].id || orderedEntries[index].appId || "") }
        const middle = function(index) { return Number(rects[index][along]) + Number(rects[index][size]) / 2 }
        return { icons: own.map(idOf), borders: own.slice(1).map(function(index, k) {
            return { at: Math.abs((middle(own[k]) + middle(index)) / 2 - middle(own[0])) + Number(rects[own[0]][size]) / 2,
                     part: segment + "~" + encodeURIComponent(idOf(index)) }
        }) }
    }
    // How far the icons in `rects` (those at `indices`, or all) reach along
    // the bar, from the first to the end of the last.
    function rectsExtent(rects, indices) {
        let start = Infinity, end = -Infinity
        const chosen = indices || rects.map(function(rect, index) { return index })
        for (const index of chosen) {
            const rect = rects[index]
            if (!rect || rect.x < -1000) continue
            const from = Number(barVertical ? rect.y : rect.x)
            start = Math.min(start, from)
            end = Math.max(end, from + Number(barVertical ? rect.height : rect.width))
        }
        return end > start ? end - start : 0
    }
    // Where the first group's first icon stands inside this scene, as the
    // scene is drawn now.
    readonly property real barGroupsStart: {
        let start = Infinity
        for (const rect of rowRects) {
            if (!rect || rect.x < -1000) continue
            start = Math.min(start, Number(barVertical ? rect.y : rect.x))
        }
        return isFinite(start) ? start : layoutPadding
    }
    // The room this scene keeps after its last icon: its padding, and the
    // place an odd group parted for a hilt leaves empty (LayoutEngine.rowAlong).
    // A group's place in the bar ends with its icons, so where it stands last
    // the bar ends inside that room. The room after one icon alone that a
    // hilt stands beside is the hilt's. Without an icon it is what the scene
    // keeps after the one icon's place that invites drops (barGroups).
    readonly property real barRoomAtEnd: {
        if (!inBar) return 0
        if (barHiltParts && barGroups.some(function(group) { return group.hiltAlone === true })) return barGroupsStart
        let end = -Infinity
        for (const rect of rowRects) {
            if (!rect || rect.x < -1000) continue
            end = Math.max(end, Number(barVertical ? rect.y + rect.height : rect.x + rect.width))
        }
        return Math.max(0, (barVertical ? height : width) - (isFinite(end) ? end : barGroupsStart + (barEmptyRoom ? iconSize : 0)))
    }
    // How far a decoration reaches past the panel. A bar's panel spans the
    // whole bar and holds the decoration's ends: no reach adds to the scene
    // there, which would otherwise feed the bar-wide surface back into its
    // own size.
    readonly property var sceneDecorationReach: inBar
        ? ({ left: 0, top: 0, right: 0, bottom: 0 }) : surfaceLoader.decorationReach
    // Along a bar the surface spans the bar in segments too: the segments
    // are the groups of icons the bar lays out among its widgets, under the
    // one look drawn along the whole bar.
    // (Told by the bar's depth alone: how far it reaches past this scene
    // follows from where its groups stand, which follow from the look's icons.)
    readonly property bool surfaceSpanned: inBar
        && ["horizontal", "vertical", "adaptive"].includes(layoutPath)
        && !bakedMetadataUsable && resolvedRendererTier !== "true3d"
    // A skin along a bar is drawn whole, its ends and rims as deep as the
    // bar, its middle stretched between them; the icons stand in its content
    // region, drawn smaller where they would not fit it.
    readonly property bool skinSpansBar: inBar && surfaceSpanned && skinMetadataUsable
    // On a top or bottom panel Plasma holds a skin is as deep as the panel in
    // the same way, round the panel's row; the panel grows thicker so that
    // its icons keep their size in it (skinThicknessWanted).
    readonly property bool skinFitsEdgePanel: inPlasmaPanel && themeOrientation === "horizontal" && skinMetadataUsable
    // How large the skin is drawn there, to its artwork.
    readonly property real skinScale: skinSpansBar || skinFitsEdgePanel
        ? (skinSpansBar ? surfaceSpanThickness : panelThickness)
            / Math.max(1, Number(activeThemeSlice.sourceRect.height || 0)) : 1
    // The least room it keeps above and below its icons.
    readonly property real skinIconMargin: 2
    // How thick the panel has to be for them to keep their size (as
    // DecorationScene.edgeThickness: 0 where the thickness set about does),
    // by the open panel's artwork, so that closing changes nothing of it.
    readonly property real skinThicknessWanted: {
        if (!skinFitsEdgePanel) return 0
        const slice = themeRecord(themeDefinition.slices, "open", themeOrientation) || activeThemeSlice
        const region = themeRecord(themeDefinition.contentRegions, "open", themeOrientation) || activeThemeContentRegion
        const inside = Number(((region || ({})).rect || ({})).height || 0)
        const whole = Number(((slice || ({})).sourceRect || ({})).height || 0)
        if (!(inside > 0) || !(whole > 0)) return 0
        return DecorationScene.edgeThickness((iconSize * layoutScale + 2 * skinIconMargin) * whole / inside, 0, 0,
                                             setThickness > 0 ? setThickness : panelThickness)
    }
    // A decoration along a bar: how large it is drawn there, how far to one
    // side, and how large its icons are, which stand inside it
    // (DecorationReach.barFit).
    readonly property var barFit: inBar && surfaceSpanned && !skinSpansBar && surfaceLoader.decorationActive
        ? DecorationReach.barFit(panelDecoration, barUsualFit ? barUsualFit.icon : iconSize * layoutScale, surfaceSpanThickness, barHolds, screenEdge, barBandWider) : null
    // What the look is drawn by there (DecorationScene.alongBar).
    readonly property var barForm: barFit ? Object.assign({ full: barHolds > 0 || barFit.hung === true, icon: barFit.hung ? barFit.icon : 0,
                                                            away: barFit.hung ? barFit.toEdge - barFit.iconToEdge : 0 },
                                                          barWiderBy > 1 ? { wider: barWiderBy } : null,
                                                          barFit.hung && barUsualFit ? { rise: 2 * (barUsualFit.toEdge - barUsualFit.iconToEdge) / barUsualFit.icon } : null) : null
    // Whether the icons hang beside the look (from a branch's twigs, from a
    // vine), and whether one swings there as the pointer comes onto it: the way
    // the pointer goes along them, or, come to from beside them, the other way
    // than the last one did. None does with the icons' animation off.
    readonly property bool iconsHang: barFit !== null && barFit.hung === true
    readonly property bool iconsSwing: iconsHang && !reducedMotion && !(runtimeState && runtimeState.editMode)
        && String(motionSettings.iconAnimation || definitionValue("motion", "iconProfile", "iconAnimation", "")) !== "none"
    readonly property int pointedEntry: runtimeState && runtimeState.hoveredEntry !== undefined && !hiltHeld ? Number(runtimeState.hoveredEntry) : -1
    property int pushedLast: -1
    property int pushedWay: -1
    onPointedEntryChanged: {
        const item = pointedEntry >= 0 && iconsSwing ? entryRepeater.itemAt(pointedEntry) : null
        if (!item) return
        pushedWay = pushedLast < 0 || pushedLast === pointedEntry || verticalLayout ? -pushedWay : pointedEntry > pushedLast ? 1 : -1
        pushedLast = pointedEntry
        item.push(pushedWay)
    }
    // How much room across the look the bar's widgets ask for, with the glass
    // they stand on: in a look that has less the bar is made deeper, as far as
    // its host lets it, which takes that by how deep it was set. 0 for a bar
    // that has none, or is to stay as deep as set. (A look its icons hang beside
    // asks for room for them and its wood without any widgets too.)
    readonly property real usualWidgetRoom: verticalLayout ? 40 : 28
    readonly property real barHolds: inBar && surfaceSpanned && barHasWidgets && settings.barGrows !== false
        ? usualWidgetRoom + (barGlass !== "off" ? 9 : 1) : 0
    // How many times as wide as usual the viewer has a decoration's band made
    // (Studio's Body width): the bar, set to be `barSetThickness` thick, grows
    // for it, and what stands on it keeps the size it has usually
    // (`barUsualFit`). Half how wide the band is then; 0: as wide as usual.
    property real barSetThickness: 0
    readonly property real barBodyWidth: !inBar || !surfaceSpanned || skinSpansBar || !panelDecoration.length ? 1
        : Math.max(1, Math.min(2, Number(settings.barBodyWidth) || 1))
    readonly property var barUsualFit: {
        const set = barSetThickness > 0 ? barSetThickness : surfaceSpanThickness
        return !(barBodyWidth > 1) ? null
            : DecorationReach.usualFit(panelDecoration, iconSize * layoutScale, set, barHolds, screenEdge,
                                       settings.barGrows === false ? 0 : Math.max(1.7 * set, verticalLayout ? 135 : 120))
    }
    readonly property real barBandWider: barUsualFit ? barBodyWidth * barUsualFit.halfWidth : 0
    readonly property real barWiderBy: barUsualFit && barFit ? Math.max(1, barFit.halfWidth / barUsualFit.halfWidth) : 1
    // Half how wide a decoration's band is made where the bar has the room.
    readonly property real barBandAsked: barBandWider > 0 ? barBandWider : Math.max(iconSize * layoutScale / 1.7, DecorationReach.bandFor(panelDecoration, barHolds, iconSize * layoutScale))
    readonly property real barThicknessWanted: {
        if (barBandWider > 0)
            return DecorationReach.depthFor(panelDecoration, barBandWider, barHolds, barUsualFit.icon, screenEdge)
        if (!(barHolds > 0)) return inBar && surfaceSpanned && !skinSpansBar && settings.barGrows !== false && DecorationReach.hanging[panelDecoration]
            ? DecorationReach.barDepth(panelDecoration, 0, iconSize * layoutScale, screenEdge) : 0
        if (skinSpansBar) {
            const whole = Number(activeThemeSlice.sourceRect.height || 0), inside = Number(activeThemeContentRegion.rect.height || 0)
            return whole > 0 && inside > 0 ? Math.ceil(barHolds * whole / inside) : 0
        }
        return panelDecoration.length ? DecorationReach.barDepth(panelDecoration, barHolds, iconSize * layoutScale, screenEdge) : barHolds + 8
    }
    // How much smaller than set the icons are drawn to stand inside the look.
    readonly property real lookIconFit: {
        if (barFit) return barFit.icon / Math.max(1, iconSize * layoutScale)
        if (!skinSpansBar && !skinFitsEdgePanel) return 1
        const inside = Number(activeThemeContentRegion.rect.height || 0) * skinScale - 2 * skinIconMargin
        const icon = iconSize * layoutScale
        return icon > 0 && inside > 0 ? Math.min(1, inside / icon) : 1
    }
    // The band, as deep as the bar but for a little room at its sides.
    readonly property real surfaceBand: surfaceSpanned && surfaceSpanThickness > 0
        ? Math.max(1, surfaceSpanThickness - 8) : 0
    // The band is drawn round a line that ends half an icon and the padding
    // in from its box's ends, with round ends half the band deep: the box
    // reaches that much past the bar's ends, so the band ends at them. A
    // skin's own ends are its box's. (By whole pixels, for the panel's picture
    // to lie on the screen's.)
    readonly property real surfaceLineInset: skinSpansBar ? 0 : Math.max(0, Math.floor(Number(layoutGeometry.padding || 0)
        + Number(layoutGeometry.iconSize || 0) / 2
        - (surfaceBand > 0 ? surfaceBand : Number(rendererStyle.lineWidth || 0)) / 2))
    // The surface's box in this scene's coordinates, round the bar's middle
    // wherever the row stands (rowShift). A skin's box is exactly as deep as
    // the bar, even where the scene is deeper.
    readonly property rect surfaceBox: {
        if (!surfaceSpanned) return Qt.rect(0, 0, width, height)
        const before = surfaceSpanBefore + surfaceLineInset
        const along = surfaceSpanBefore + surfaceSpanAfter + 2 * surfaceLineInset
        const deeper = surfaceSpanThickness - (verticalLayout ? width : height)
        const across = skinSpansBar ? deeper : Math.max(0, deeper)
        const from = !inBar ? -across / 2 : across !== 0 ? barSide : -(verticalLayout ? rowShift.x : rowShift.y)
        return verticalLayout ? Qt.rect(from, -before, width + across, height + along)
                              : Qt.rect(-before, from, width + along, height + across)
    }
    // Where the bar's top (or left) side is in this scene, and in the
    // surface's box. The scene is centred across the bar on a whole pixel:
    // Qt counts an odd size as one more there (Item's alignWhenCentered).
    readonly property real barSide: {
        const half = function(size) { return (Math.floor(size) % 2 ? size + 1 : size) / 2 }
        return half(verticalLayout ? width : height) - half(surfaceSpanThickness) - (verticalLayout ? rowShift.x : rowShift.y)
    }
    readonly property real barNear: barSide - (verticalLayout ? surfaceBox.x : surfaceBox.y)
    // Where the bar's widgets stand inside the panel drawn along it: so far
    // in from the bar's ends, and from its long sides (sideStart the top or
    // left one, sideEnd the bottom or right one). Clear of the flat band's
    // round ends and inside its sides; inside a skin's content region;
    // inside a decoration's own band, which may lean to one side of its line
    // (a console into the screen), and not what it raises round its icons and
    // at its ends (`clearStart`, `clearEnd`: how far in from there it is as
    // wide as that; `iconStart`, `iconEnd` the same for a group of icons). On a thin one (a branch, a wand) as high as they can still
    // be read, in its middle.
    // (`least`: on a bar down a side, a look that cannot be made as wide as they
    // are usually has them a little narrower. `air`: how much farther than that
    // room the band reaches at its narrowest, for the glass they stand on.)
    readonly property real leastWidgetRoom: {
        const baker = verticalLayout && barFit && !barFit.thin && surfaceLoader.decorationItem ? surfaceLoader.decorationItem.baker : null
        const across = baker && baker.reachIn > 0 && baker.reachOut > 0 ? (Number(baker.reachIn) + Number(baker.reachOut)) / barWiderBy : usualWidgetRoom + 8
        return Math.min(surfaceSpanThickness, Math.max(Math.min(30, usualWidgetRoom), Math.min(usualWidgetRoom, across - (barGlass !== "off" ? 8 : 0))))
    }
    readonly property var barWidgetRoom: {
        if (!inBar || !surfaceSpanned) return ({ start: 0, end: 0, sideStart: 0, sideEnd: 0 })
        if (skinSpansBar) {
            const source = activeThemeSlice.sourceRect
            const content = activeThemeContentRegion.rect
            const sourceX = Number(source.x || 0), sourceY = Number(source.y || 0)
            const contentX = Number(content.x || 0), contentY = Number(content.y || 0)
            const afterX = sourceX + Number(source.width || 0) - contentX - Number(content.width || 0)
            const afterY = sourceY + Number(source.height || 0) - contentY - Number(content.height || 0)
            return ({ start: (contentX - sourceX) * skinScale, end: Math.max(afterX * skinScale, barHiltEndSpan ? buttonHolds.end : 0),
                      sideStart: (contentY - sourceY) * skinScale, sideEnd: afterY * skinScale })
        }
        if (surfaceLoader.decorationActive) {
            const decoration = surfaceLoader.decorationItem
            const baker = decoration ? decoration.baker : null
            const half = decoration ? Number(decoration.halfWidth || 0) : Number(layoutGeometry.iconSize || 0) / 1.7
            // How far the drawn band reaches from its line where they stand,
            // towards the screen's edge and into the screen.
            const reachIn = baker && baker.reachIn > 0 ? Number(baker.reachIn) : half
            const reachOut = baker && baker.reachOut > 0 ? Number(baker.reachOut) : half
            const more = Math.max(0, leastWidgetRoom - reachIn - reachOut) / 2, toEdge = barFit ? barFit.toEdge : 0
            // (What is not to be had on the one side is on the other.)
            const roomIn = surfaceSpanThickness / 2 - toEdge - reachIn - more, roomOut = surfaceSpanThickness / 2 + toEdge - reachOut - more
            const nearest = [Math.max(0, roomIn + Math.min(0, roomOut)), Math.max(0, roomOut + Math.min(0, roomIn))]
            // (No larger beside its icons than on any other look: on one much
            // wider than they are, in its middle.)
            // (Nor than on the same look made no wider.)
            const large = Math.min(Math.max(leastWidgetRoom + 9, 1.1 * iconSize * layoutScale * lookIconFit),
                                   barWiderBy > 1 ? Math.max(leastWidgetRoom, (reachIn + reachOut) / barWiderBy) : Infinity)
            const spare = Math.max(0, surfaceSpanThickness - nearest[0] - nearest[1] - large) / 2
            const sideIn = nearest[0] + spare, sideOut = nearest[1] + spare
            // Into the screen is up from a bottom bar and left from a right one.
            const outFirst = screenEdge === "bottom" || screenEdge === "right"
            const margin = decoration ? Number(decoration.barMargin || 0) : 0
            const clear = baker ? [margin + Number(baker.clearStart), margin + Number(baker.clearEnd)] : [0, 0]
            // Icons that have an arch or a step each: the first and the last
            // of those are whole too. On others none stands on a thin tip.
            const bay = barFit ? barFit.bay : 0, tips = DecorationReach.tips[panelDecoration] || [0, 0]
            const seat = clear.map(function(from, k) { return bay > 0 ? from + bay : tips[k] > 0 ? margin + tips[k] * half : 0 })
            // Nor does the last icon stand on the cap of a broom's handle.
            const last = barHiltEndSpan ? buttonHolds.end : barButtons && bladeHilt.far ? 1.2 * half : 0
            const near = (surfaceLoader.decorationBlades.length === 1 ? bladeMadeBack : runsBack) ? 1 : 0, far = 1 - near
            return ({ least: leastWidgetRoom, air: Math.min(sideIn, sideOut, more > 0 ? 3 : Math.max(1, 0.1 * half / barWiderBy - 0.5)), clearStart: clear[near], clearEnd: clear[far],
                      iconStart: seat[near], iconEnd: seat[far], start: barBandAsked, end: Math.max(barBandAsked, last), sideStart: outFirst ? sideOut : sideIn,
                      sideEnd: outFirst ? sideIn : sideOut })
        }
        const side = Math.max(0, (surfaceSpanThickness - surfaceBand) / 2)
        return ({ start: surfaceBand / 2, end: Math.max(surfaceBand / 2, barHiltEndSpan ? buttonHolds.end : 0), sideStart: side, sideEnd: side, air: 0 })
    }
    // What stands along the bar, in its order: its widgets and its groups of
    // icons. What stands first decides how much room the look's end needs. While
    // it is edited everything has a strip beside it, and stands elsewhere.
    property bool barEdited: false
    readonly property string barOrder: !inBar ? "" : (barWidgetSpans || []).map(function(span) { return ["-", Number(span[0])] })
        .concat(barGroups.map(function(group) { return [String(group.id), Number((segmentPlaces || ({}))[group.id])] }))
        .filter(function(own) { return isFinite(own[1]) }).sort(function(a, b) { return a[1] - b[1] })
        .map(function(own) { return own[0] }).join(" ") + (barEdited ? " edited" : "")
    // In a bar, the bar's own window inside the surface's box, which a
    // decoration keeps inside: its ends at the bar's ends and its band no
    // deeper than the bar. This scene is deeper than the bar (room for
    // magnification) and centred across it, and the box reaches
    // surfaceLineInset past the bar's ends; a decoration fitted to the box
    // instead reached past the bar on every side, where the bar's window cut
    // it off.
    readonly property var barDecorationWindow: {
        if (!inBar || !surfaceSpanned || skinSpansBar || !panelDecoration.length) return null
        const box = surfaceBox, inset = surfaceLineInset, deep = surfaceSpanThickness, toEdge = barFit ? barFit.toEdge : 0, icon = barFit ? barFit.icon : 0
        return verticalLayout
            ? ({ x: (box.width - deep) / 2, y: inset, width: deep, height: Math.max(1, box.height - 2 * inset), toEdge: toEdge, near: barNear, holds: barOrder, form: barForm, icon: icon })
            : ({ x: inset, y: (box.height - deep) / 2, width: Math.max(1, box.width - 2 * inset), height: deep, toEdge: toEdge, near: barNear, holds: barOrder, form: barForm, icon: icon })
    }
    // The room a dock standing at a bar's end keeps there: its own padding
    // keeps its icons clear of a round end, not of a skin's ends.
    readonly property var barDockRoom: skinSpansBar
        ? ({ start: Math.max(0, barWidgetRoom.start - layoutPadding),
             end: Math.max(0, barWidgetRoom.end - layoutPadding) })
        : ({ start: 0, end: 0 })
    // The panel's ends along a bar (`start` where its icons start: at a hilt,
    // on whichever end that is), which the bar makes its application menu
    // and its tray's hidden-icons button, in any look: a skin's end pieces,
    // the flat band's round ends, a decoration's band as wide as it is deep,
    // a hilt's end piece.
    readonly property var barEndCaps: {
        if (!inBar || !surfaceSpanned) return ({ start: 0, end: 0 })
        const end = skinSpansBar ? Number(activeThemeSlice.fixedEnd || 0) * skinScale
            : surfaceLoader.decorationActive ? 2 * barWidgetRoom.start : surfaceBand
        // Its launcher and power button are its ends, where they stand.
        if (barButtons)
            return ({ start: hiltDrawnAtEnd ? buttonHolds.end : buttonHolds.start,
                      end: barHiltEndSpan || bladeHilt.far ? 0 : end })
        return ({ start: barLauncherPlace && middleHilt ? 0
                      : bladeHilt && bladeHilt.cap > 0 ? bladeHilt.cap * barWidgetRoom.start : end, end: end })
    }
    // Where along a bar its application launcher and the power widget's button
    // stand as pieces of a blade's hilt, or as parts of any other decoration
    // (`handle`; `both`: one at each end; `conjures`: all behind a wand's
    // light), the place of each, and of the first
    // where none stands there yet, and how large each is, with what the
    // buttons coming out of that one are drawn by. Null where there is none.
    readonly property var barLauncherPlace: {
        if (barButtons) {
            if (!inBar || !surfaceSpanned || !(skinSpansBar || onPlainBand || surfaceLoader.decorationActive)) return null
            const drawn = buttonsDrawn ? buttonsDrawn.pieces : [], length = barLength, margin = buttonMargin, half = buttonHalf
            const places = bladeHilt.pieces.map(function(piece, k) {
                const at = drawn[k] ? drawn[k].at : piece.at
                const away = drawn[k] ? Number(drawn[k].away) : (piece.s + (bladeHilt.past[piece.at] || 0)) * half
                return at === "end" ? length - margin - away : margin + away
            })
            const size = drawn.length ? Number(drawn[0].size) : bladeHilt.pieces.length ? bladeHilt.pieces[0].size * half : 2 * half
            return ({ handle: true, plain: bladeHilt.plain === true, both: bladeHilt.at === "both" && !bladeHilt.conjures && !bladeHilt.far, conjures: bladeHilt.conjures === true, places: places.length ? places : [half], size: size,
                      across: !drawn.length ? 0 : Number(verticalLayout ? drawn[0].x : drawn[0].y) - barNear - surfaceSpanThickness / 2,
                      look: { decoration: bladeHilt.skin || panelDecoration, choices: bladeHilt.skin ? ({}) : decorationChoices,
                              halfWidth: half, size: size,
                              glass: bladeHilt.plain ? barRowLook.glass : null,
                              // The scroll over them, where each is for that, and how far
                              // from them the bar reaches into the screen (HiltButtons2D).
                              scroll: buttonsDrawn ? buttonsDrawn.scroll || null : null,
                              // (`toEnd`: how far from one it is to the bar's end there;
                              // `size`: its own, as at a look's two ends they may differ.)
                              stand: bladeHilt.plain ? bladeHilt.pieces.map(function(piece) { return ({ at: piece.at, s: piece.s, x: 0, y: 0, size: piece.size * half, toEnd: 0 }) })
                                  : drawn.map(function(piece) { return ({ at: piece.at, s: piece.s, x: piece.x, y: piece.y,
                                                                          size: Number(piece.size), toEnd: margin + Number(piece.away) }) }),
                              barEdge: Number((surfaceLoader.decorationItem || ({})).buttonsToEdge || 0),
                              levels: (surfaceLoader.decorationItem || ({})).ownLevels || null,
                              opacity: panelOpacity, still: reducedMotion, hologram: buttonHologram, halo: buttonHalo } })
        }
        const place = inBar && surfaceSpanned && !skinSpansBar && surfaceLoader.decorationActive && bladeHilt
            ? bladeHilt.launcher : null
        const half = place ? barWidgetRoom.start : 0
        if (!(half > 0) || ((middleHilt || bladeHilt.at === "middle") && !(middleHilt && barHiltSpan))) return null
        // The band starts a little in from the bar's end.
        const from = middleHilt ? (barHiltSpan[0] + barHiltSpan[1]) / 2
            : Number((surfaceLoader.decorationItem || ({})).barMargin || 0)
        const turnedRound = hiltDrawnAtEnd, length = barLength
        return ({ places: (place.pieces || [place.at]).map(function(at) {
                      return turnedRound ? length - from - at * half : from + at * half }),
                  size: Number(place.size) * half,
                  look: { decoration: panelDecoration, choices: decorationChoices, halfWidth: half, size: Number(place.size) * half, opacity: panelOpacity,
                          still: reducedMotion, hologram: buttonHologram, halo: buttonHalo } })
    }
    // How the buttons are drawn that come out of a bar's power button where the
    // look has no place of its own for that: as those of its skin, or on glass
    // like the button's own (GlassButtons).
    readonly property var barRowLook: ({ decoration: String(resolvedRendererTier) === "skinned2d" ? DecorationCatalogue.skin(themeId).id : "",
                                         glass: String(resolvedRendererTier) === "skinned2d" ? null
                                             : { made: barGlassMade, shape: barGlassShape, worn: barGlassWorn, shine: barGlassShine,
                                                 none: barGlass === "off", lightInk: barGlass === "off" && surfaceLightness >= 0 ? surfaceLightness < 0.5 : barGlassMade.light,
                                                 under: barGlassUnder ? barGlassUnder.colour : null, dress: barSymbols, ground: barSymbolGround },
                                         choices: ({}), opacity: panelOpacity, still: reducedMotion, hologram: buttonHologram, halo: buttonHalo })
    // What draws a holographic panel as light, for the buttons that come out
    // of the one on it, and how far its glow reaches round them.
    readonly property Component buttonHologram: surfaceLoader.panelHologramDrawn ? surfaceLoader.panelHologramLayer : null
    readonly property real buttonHalo: surfaceLoader.panelHologramDrawn ? surfaceLoader.glowHalo : 0
    // How light the panel drawn along a bar is where its widgets stand (0
    // black to 1 white, -1 not measured yet), measured from what is drawn,
    // whatever draws it: the bar gives its widgets light text on a dark
    // panel and dark text on a light one.
    property real surfaceLightness: -1
    // The glass a bar's widgets stand on: none, one round those standing next
    // to each other ("together", the tray apart, "one" with it) or one for each;
    // read by the bar, with how much room there is in it before and after them.
    readonly property string barGlass: {
        if (!inBar || !surfaceSpanned) return "off"
        const choice = String(settings.barGlass || "together")
        return ["off", "one", "each"].includes(choice) ? choice : "together"
    }
    // More where its ends come to a point, above all on a bar that stands
    // upright: a clock's date goes from side to side of it there, and would
    // stand out of the point.
    readonly property real barGlassRoom: Math.max(0, Math.min(24, Number(settings.barGlassRoom === undefined ? 8 : settings.barGlassRoom)))
        + (barGlassForm !== 1 && barGlassForm !== 2 ? Math.max(0, verticalLayout ? barGlassTip - 8 : 0)
                                                    : Math.max(barGlassForm === 2 ? 5 : 2, verticalLayout ? barGlassTip - 6 : 0))
    readonly property real barGlassTip: {
        const deep = surfaceSpanThickness - Number(barWidgetRoom.sideStart) - Number(barWidgetRoom.sideEnd)
        return deep > 0 ? WidgetGlassRules.endRoom(WidgetGlassRules.outline(barGlassShape, deep, barGlassWorn), deep, 0.8 * deep) : 0
    }
    // What it takes from the look for glass or an outline like the panel's.
    readonly property var barGlassWorn: {
        if (skinSpansBar) return ({ family: "sci-fi", ends: "chamfer" })
        const own = panelDecoration.length ? DecorationCatalogue.decoration(panelDecoration) : null
        const ends = own && own.contour ? own.contour.ends || ({}) : ({})
        return own ? ({ family: own.family, ends: String(ends.kind || (ends.start || ({})).kind || ""), own: own }) : null
    }
    readonly property string barGlassShape: String(settings.barGlassShape || "round")
    readonly property int barGlassForm: WidgetGlassRules.outline(barGlassShape, 40, barGlassWorn).form
    // How far its corners reach past where a round end's would lie, read by the bar.
    readonly property real barGlassCorner: WidgetGlassRules.cornerPast(WidgetGlassRules.outline(barGlassShape, 40, barGlassWorn))
    // The colour of its lamps or its trim, for glass, letters and symbols like
    // the panel's own.
    readonly property var barLamp: barGlassWorn ? WidgetGlassRules.lampOf(barGlassWorn.own, decorationChoices.light || "") : null
    // How the bar draws its widgets' letters and symbols (SymbolDresser), and
    // what they stand on: the glass over the panel, or the panel itself.
    readonly property var barSymbols: !inBar ? null : SymbolStyleRules.dress({
        style: settings.barSymbolStyle, finish: settings.barSymbolFinish, colour: settings.barSymbolColour, strength: settings.barSymbolStrength
    }, { worn: barGlassWorn, material: panelDecoration.length ? "" : appearance, lamp: barLamp, tone: barGlassUnder ? barGlassUnder.colour : null })
    readonly property var barSymbolGround: {
        if (barGlass === "off")
            return surfaceLightness < 0 ? null : { r: surfaceLightness, g: surfaceLightness, b: surfaceLightness }
        const veil = barGlassMade.veil
        return barGlassUnder ? SymbolStyleRules.mixed(barGlassUnder.colour, veil, veil.a) : null
    }
    // What lies under it, as measured, and what it is like then
    // (WidgetGlass.js); and whether the widgets' letters are "light" or
    // "dark" on it ("" for no glass).
    property var barGlassUnder: null
    readonly property var barGlassMade: {
        const own = String(settings.barGlassColour || ""), colour = own.length ? Qt.color(own) : null
        const kind = String(settings.barGlassKind || "frosted")
        return WidgetGlassRules.made({ kind: kind, clearness: settings.barGlassClearness, text: String(settings.barGlassText || "auto"),
                                       lamp: kind === "panel" ? barLamp : null,
                                       look: barGlassWorn,
                                       colour: colour ? { r: colour.r, g: colour.g, b: colour.b } : null }, barGlassUnder)
    }
    readonly property real barGlassShine: Math.max(0, Math.min(1, Number(settings.barGlassEdge === undefined ? 0.6 : settings.barGlassEdge)))
    readonly property string barGlassInk: barGlass === "off" ? "" : barGlassMade.light ? "light" : "dark"
    // The same places on the look's own box. (Those told for a bar that runs the
    // other way, `back`, are turned with it: the new ones come a moment later.)
    readonly property var glassOnSurface: barGlass === "off" ? [] : (barGlassPlaces || []).map(function(place) {
        const along = verticalLayout ? place.y : place.x, long = verticalLayout ? place.height : place.width
        const at = (place.back !== undefined && place.back !== runsBack ? barLength - along - long : along) + surfaceLineInset
        return verticalLayout ? { x: place.x + barNear, y: at, width: place.width, height: place.height }
                              : { x: at, y: place.y + barNear, width: place.width, height: place.height }
    })
    readonly property string surfaceToneKey: inBar && surfaceSpanned ? JSON.stringify([
        resolvedRendererTier, themeId, panelDecoration, decorationChoices, rendererStyle, panelOpacity, picture, pictureDepth,
        pictureLevel, pictureContrast, pictureSmoothing, pictureRaisesDark, surfaceLoader.lookPalette,
        surfaceLoader.lightningBackground, surfaceLoader.panelHologramDrawn, surfaceLoader.panelHologramColours,
        surfaceBox.width, surfaceBox.height, barWidgetRoom,
        glassOnSurface.map(function(place) { return [Math.round(place.x / 16), Math.round(place.y / 16), Math.round((place.x + place.width) / 16),
                                                     Math.round((place.y + place.height) / 16)] }),
        surfaceLoader.skinnedReady, surfaceLoader.decorationReady]) : ""
    onSurfaceToneKeyChanged: if (surfaceToneKey.length > 0) surfaceToneTimer.restart()
    // A decoration in new colours is drawn once it is lit, which may take
    // longer than the timer waits. (Each picture of a loop comes by itself,
    // soon after the one before: none puts the measuring off.)
    Connections {
        target: surfaceLoader.decorationItem ? surfaceLoader.decorationItem.baker : null
        function onBaked() { if (root.surfaceToneKey.length > 0) surfaceToneTimer.start() }
    }
    // A scene made inside a bar is measured too, not only one that moves in
    // (see Component.onCompleted at the top).
    Timer {
        id: surfaceToneTimer
        // Once the look has been drawn.
        interval: 600
        onTriggered: root.measureSurfaceTone()
    }
    // Set first thing when the scene is being destroyed: no picture of it is
    // taken any more, and the answer to one asked for earlier is dropped (a
    // grab hooks into the window's drawing, and one of an item being
    // destroyed crashed the bars).
    property bool sceneGoingAway: false
    Component.onDestruction: sceneGoingAway = true
    // Set while there was nothing of the look to measure.
    property bool surfaceToneAwaited: false
    function measureSurfaceTone() {
        const item = surfaceLoader
        if (!inBar || !surfaceSpanned || item.width <= 0 || item.height <= 0 || sceneGoingAway)
            return
        // Not while the 3D scene lets go or waits for its new window: the
        // flat look shown meanwhile is not the bar's; measured again after.
        if (item.lettingGo || (item.windowHeld && item.Window.window)) {
            surfaceToneTimer.restart()
            return
        }
        // Nor while a blade of light is in its hilt or the bar is closed, when
        // the glass is not to be seen: measured once it is out.
        surfaceToneAwaited = bladesOut < 1 || (collapseProgress > 0 && !bladeCollapses)
        if (surfaceToneAwaited)
            return
        const room = barWidgetRoom
        const along = verticalLayout ? item.height : item.width
        const deep = verticalLayout ? item.width : item.height
        const from = surfaceLineInset + Math.max(Number(room.start || 0),
            barHiltSpan && barHiltSpan[0] <= 0 ? barHiltSpan[1] : 0)
        const to = along - surfaceLineInset - Math.max(Number(room.end || 0),
            !barHiltEndSpan && barHiltSpan && barHiltSpan[1] >= barLength ? barLength - barHiltSpan[0] : 0)
        const near = (deep - surfaceSpanThickness) / 2 + Number(room.sideStart || 0)
        const far = (deep + surfaceSpanThickness) / 2 - Number(room.sideEnd || 0)
        if (to - from < 2 || far - near < 2)
            return
        const scale = Math.min(1, 256 / Math.max(item.width, item.height))
        // (In parts of the picture: it has more pixels than are asked for on a
        // screen shown larger.)
        const wide = Number(item.width), high = Number(item.height)
        const area = verticalLayout
            ? Qt.rect(near / wide, from / high, (far - near) / wide, (to - from) / high)
            : Qt.rect(from / wide, near / high, (to - from) / wide, (far - near) / high)
        surfacePicture.take(item, Qt.size(Math.max(1, Math.round(item.width * scale)), Math.max(1, Math.round(item.height * scale))),
            function(result) {
                if (sceneGoingAway) return
                const light = surfacePicture.lightness(result.image, area)
                // (Without glass, for letters in the panel's own colour.)
                const under = surfacePicture.tones(result.image, !glassOnSurface.length ? [area] : glassOnSurface.map(function(place) {
                    return Qt.rect(place.x / wide, place.y / high, place.width / wide, place.height / high)
                }))
                if (under.mean !== undefined) barGlassUnder = under
                if (light >= 0) surfaceLightness = light
                // Nothing of the look was there yet.
                else surfaceToneAwaited = true
            })
    }
    ItemPicture { id: surfacePicture }
    readonly property var spannedRendererGeometry: Object.assign({}, rendererGeometry, {
        width: surfaceBox.width, height: surfaceBox.height, bandWidth: surfaceBand,
        // (As wide as it is drawn: how far a look reaches where the widgets
        // stand is measured at that size.)
        bandIcon: !inBar ? undefined : barFit ? 1.7 * barFit.halfWidth : 1.7 * barBandAsked
    })
    // A Plasma-held edge panel draws its look as the panel itself, as a bar
    // does: a band as deep as the panel but for a little room at its sides,
    // from one end of the dock to the other, its ends round. The look's own
    // line ran only between the end icons' middles, hidden under them, and
    // was cut flat along the panel. Split into segments it is drawn so too,
    // as a segmented bar is: a segment adds only a background of its own.
    readonly property bool edgePanelBand: !freeHost && !inBar && panelThickness > 0
        && ["horizontal", "vertical", "adaptive"].includes(layoutPath)
        && resolvedRendererTier === "procedural2d"
    // The same panel in 3D.
    readonly property bool edgePanel3D: !freeHost && !inBar && panelThickness > 0
        && ["horizontal", "vertical", "adaptive"].includes(layoutPath) && resolvedRendererTier === "true3d"
    // The panel's own look drawn along the whole panel, segmented or not: a
    // bar's, or a Plasma-held edge panel's band.
    readonly property bool lookAlongPanel: surfaceSpanned || edgePanelBand
    // On a segmented edge panel the decoration runs from the first icon's
    // middle to the last's, as on the panel unsegmented. The line the
    // panel's own padding gives misses them where an end segment has a
    // padding of its own or holds nothing (an added segment starts empty).
    // A segment holding nothing with no background of its own (Inherited,
    // None) would be left bare under the decoration, which takes the band's
    // place: the line runs to its middle.
    readonly property var segmentedDecorationLine: {
        if (!(edgePanelBand || edgePanel3D) || !segmentLayout || !panelDecoration.length) return null
        const along = verticalLayout ? "y" : "x", length = verticalLayout ? "height" : "width"
        let first = Infinity, last = -Infinity
        // Where the row stands on a panel longer than it (contentX/Y, read
        // without the surface's own metrics, which the decoration sets).
        const offset = edgeLengthExtra / 2
        segmentLayout.entries.forEach(function(output, index) {
            if (!output || !output.entryBounds) return
            const centre = output.entryBounds[along] + output.entryBounds[length] / 2 + offset
            first = Math.min(first, centre)
            last = Math.max(last, centre)
        })
        segmentLayout.segments.forEach(function(run) {
            // A hilt stands after a segment's only icon: the line runs over it
            // and as far beyond, to where the next icon would stand.
            const hiltRoom = Number(run.geometry.hiltRoom || 0)
            if (hiltRoom > 0 && run.indices.length === 1)
                last = Math.max(last, segmentLayout.hiltAt + offset + hiltRoom / 2)
            if (run.indices.length || String((run.definition || {}).background || "inherited") === "solid") return
            const centre = run[along] + run[length] / 2 + offset
            first = Math.min(first, centre)
            last = Math.max(last, centre)
        })
        if (!isFinite(first)) return null
        // A panel longer than its row: as the unsegmented line, from the
        // panel's padding and a half icon in at each end.
        if (edgeLengthExtra > 0) {
            const inset = layoutPadding + Number(layoutGeometry.iconSize || 0) / 2
            const total = Number((verticalLayout ? layoutGeometry.height : layoutGeometry.width) || 0) + edgeLengthExtra
            first = Math.min(first, inset)
            last = Math.max(last, total - inset)
        }
        // One icon alone gives a line of no length, along which a decoration
        // has no way to run: it is taken a pixel long.
        if (last - first < 1) {
            first = (first + last) / 2 - 0.5
            last = first + 1
        }
        const middle = Number(verticalLayout ? layoutGeometry.width : layoutGeometry.height) / 2
        const hiltAt = segmentLayout.hiltAt >= 0 ? segmentLayout.hiltAt + offset - first : -1
        return verticalLayout ? { from: { x: middle, y: first }, to: { x: middle, y: last }, hiltAt: hiltAt }
                              : { from: { x: first, y: middle }, to: { x: last, y: middle }, hiltAt: hiltAt }
    }
    readonly property var edgePanelGeometry: Object.assign({}, rendererGeometry, {
        bandWidth: Math.max(1, panelThickness - 8), bandToEnds: true
    }, segmentedDecorationLine ? { decorationLine: segmentedDecorationLine } : ({}))
    // The surface's motion as the surface has it: a clip (an opening or
    // closing panel's) reaching this box's sides reaches the surface's.
    readonly property var spannedMotionTracks: {
        const tracks = motionTracks
        const clip = tracks && tracks.surface ? tracks.surface.clip : null
        if (!surfaceSpanned || !clip || typeof clip !== "object") return tracks
        const box = surfaceBox
        const fit = (start, length, full, boxStart, boxLength) => {
            const end = start + length
            const first = start <= 0 ? 0 : start - boxStart
            const last = end >= full ? boxLength : end - boxStart
            return [first, Math.max(0, last - first)]
        }
        const x = fit(Number(clip.x || 0), Number(clip.width === undefined ? width : clip.width),
                      width, box.x, box.width)
        const y = fit(Number(clip.y || 0), Number(clip.height === undefined ? height : clip.height),
                      height, box.y, box.height)
        const spannedClip = Object.assign({}, clip, { x: x[0], width: x[1], y: y[0], height: y[1] })
        return Object.assign({}, tracks, { surface: Object.assign({}, tracks.surface, { clip: spannedClip }) })
    }
    // The icons' centres where the surface has them.
    readonly property var surfaceIconCentres: !surfaceSpanned ? decorationIconCentres
        : decorationIconCentres.map(centre => ({ x: centre.x - surfaceBox.x, y: centre.y - surfaceBox.y }))
    readonly property var decorationIconCentres: {
        if (!panelDecoration.length) return []
        const turn = layoutGeometry && layoutGeometry.rotationEnvelope === true ? sceneRotationAngle : 0
        const cx = Number(layoutGeometry.width || 0) / 2, cy = Number(layoutGeometry.height || 0) / 2
        const radians = -turn * Math.PI / 180, cos = Math.cos(radians), sin = Math.sin(radians)
        const centres = []
        for (let index = 0; index < entryCount; ++index) {
            if (index === seatedIndex) continue
            const rect = baseEntryGeometryAt(index, 0).entryBounds
            if (!rect) continue
            const x = rect.x + rect.width / 2 - cx, y = rect.y + rect.height / 2 - cy
            // (Half way between two of them the same way at every angle, whatever
            // the turn there and back leaves in the last digits.)
            const told = place => Math.round(place * 2 + 1e-6) / 2
            centres.push({ x: told(cx + x * cos - y * sin), y: told(cy + x * sin + y * cos) })
        }
        return centres
    }

    // The icons' centres at rest - no travel - in the scene's pixels, to the
    // half pixel: what a 3D panel's decoration is worked out round, so the
    // icons' turning round the dock does not start its bake over.
    readonly property var restEntryCentres: {
        if (!panelDecoration.length || !surfaceLoader.true3DReady) return []
        const centres = []
        for (let index = 0; index < entryCount; ++index) {
            const rect = baseEntryGeometryAt(index, 0).entryBounds
            if (!rect) continue
            centres.push({ x: Math.round((rect.x + rect.width / 2) * 2) / 2,
                           y: Math.round((rect.y + rect.height / 2) * 2) / 2 })
        }
        return centres
    }

    function buildRendererGeometry() {
        const result = ({})
        const keys = Object.keys(layoutGeometry || ({}))
        for (let index = 0; index < keys.length; ++index)
            result[keys[index]] = layoutGeometry[keys[index]]
        result.width = surfaceMetrics.width
        result.height = surfaceMetrics.height
        return result
    }

    // Whether an icon reaches behind a 3D panel's camera (its rectangle has
    // no size then): it is not drawn whole and cannot be pressed.
    function entryBehindCamera(index) {
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        const rect = mesh && mesh.projectedEntryGeometry ? mesh.projectedEntryGeometry[index] : null
        return Boolean(rect) && !(rect.height > 0)
    }
    function entryGeometryAt(index) {
        const base = baseEntryGeometryAt(index)
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        const rect = mesh && mesh.projectedEntryGeometry ? mesh.projectedEntryGeometry[index] : null
        if (!rect) return base
        return Object.assign({}, base, {
            x: rect.x, y: rect.y,
            position: {x: rect.x + (rect.width-layoutGeometry.iconSize)/2,
                y: rect.y + (rect.height-layoutGeometry.iconSize)/2},
            entryBounds: {x: rect.x, y: rect.y, width: rect.width, height: rect.height},
            projectedWidth: rect.width, projectedHeight: rect.height, rotation: 0,
            depthOrder: -rect.depth,
            // An edge panel's icons hop by their row's room, measured from
            // the cell as on a flat panel; the 3D view measures the hop it
            // draws.
            effectAllowance: freeHost ? entryEffectAllowance(rect) : base.effectAllowance
        })
    }
    // `travel` places the entry as if the entries had travelled that far; by
    // default it is where they are now.
    function baseEntryGeometryAt(index, travel) {
        const phase = travel === undefined ? entryTravel : Number(travel)
        if (index === seatedIndex)
            return seatedEntryGeometry()
        if (segmentLayout && segmentLayout.entries[index]) {
            const result = Object.assign({}, segmentLayout.entries[index])
            // Where the row stands in the scene (a panel set to a length).
            const dx = contentBounds.x, dy = contentBounds.y
            if (dx || dy) {
                const moved = function(rect) {
                    return rect ? Object.assign({}, rect, { x: Number(rect.x || 0) + dx, y: Number(rect.y || 0) + dy })
                                : rect
                }
                result.position = moved(result.position)
                result.x = result.position.x
                result.y = result.position.y
                result.entryBounds = moved(result.entryBounds)
                result.bounds = result.panelBounds = result.safeInputRegion = moved(result.bounds)
            }
            result.effectBounds = effectBounds
            result.effectAllowance = entryEffectAllowance(result.entryBounds)
            return result
        }
        if (bakedMetadataUsable && bakedTrackMetrics) {
            // Track output is already in scene coordinates, so it needs no
            // content offset. Depth order stays the normalized 0..1 depth,
            // which is the same space the foreground layer's z uses.
            const track = LayoutEngine.trackEntryGeometry(
                activeThemeTrack, index, entryCount, bakedTrackMetrics,
                effectiveLayoutAngle, pathOrientation, bakedTiltDegrees, phase)
            const output = ({})
            const trackKeys = Object.keys(track || ({}))
            for (let keyIndex = 0; keyIndex < trackKeys.length; ++keyIndex)
                output[trackKeys[keyIndex]] = track[trackKeys[keyIndex]]
            output.effectBounds = effectBounds
            output.effectAllowance = entryEffectAllowance(output.entryBounds)
            return output
        }
        // A seated entry leaves its place in the row to the next.
        const inRow = seatedIndex >= 0 && index > seatedIndex ? index - 1 : index
        const rowIndex = runsBack ? rowEntryCount - 1 - inRow : inRow
        const geometry = LayoutEngine.entryGeometry(
            layoutPath, rowIndex, rowEntryCount, travel === undefined
                ? entryLayoutGeometry : Object.assign({}, trackGeometry, { travel: phase }),
            surfaceLoader.true3DReady ? 0 : effectiveLayoutAngle,
            polygonSides, pathOrientation, geometryCompatibilityProfile,
            normalEdge)
        const result = ({})
        const keys = Object.keys(geometry || ({}))
        for (let keyIndex = 0; keyIndex < keys.length; ++keyIndex)
            result[keys[keyIndex]] = geometry[keys[keyIndex]]
        result.position = {
            x: Number(geometry.position.x || 0) + contentBounds.x,
            y: Number(geometry.position.y || 0) + contentBounds.y
        }
        result.x = result.position.x
        result.y = result.position.y
        result.depthOrder = Number(geometry.depthOrder || 0) + contentBounds.y
        result.bounds = contentBounds
        result.panelBounds = contentBounds
        result.safeInputRegion = contentBounds
        if (geometry.entryBounds) {
            result.entryBounds = {
                x: Number(geometry.entryBounds.x || 0) + contentBounds.x,
                y: Number(geometry.entryBounds.y || 0) + contentBounds.y,
                width: Number(geometry.entryBounds.width || 0),
                height: Number(geometry.entryBounds.height || 0)
            }
        }
        result.effectBounds = effectBounds
        result.effectAllowance = entryEffectAllowance(result.entryBounds)
        return result
    }

    // How far this entry may be displaced on each side before it escapes the
    // declared effect bounds. Motion clamps against these, so an effect can
    // never draw outside the margin the theme actually reserved.
    function entryEffectAllowance(entryBounds) {
        const bounds = entryBounds || ({})
        const left = Number(bounds.x || 0)
        const top = Number(bounds.y || 0)
        const right = left + Number(bounds.width || 0)
        const bottom = top + Number(bounds.height || 0)
        // Across its row, an edge panel that holds its icons whole lets them
        // move only within its band: its thickness round the panel's middle.
        const middle = verticalLayout ? width / 2 - rowShift.x : height / 2 - rowShift.y
        const across = motionWithinPanel
            ? { start: middle - panelThickness / 2, end: middle + panelThickness / 2 } : null
        const fromX = across && verticalLayout ? across.start : effectBounds.x
        const toX = across && verticalLayout ? across.end : effectBounds.x + effectBounds.width
        const fromY = across && !verticalLayout ? across.start : effectBounds.y
        const toY = across && !verticalLayout ? across.end : effectBounds.y + effectBounds.height
        return {
            left: Math.max(0, left - fromX),
            top: Math.max(0, top - fromY),
            right: Math.max(0, toX - right),
            bottom: Math.max(0, toY - bottom)
        }
    }

    function entryLabel(entry, index) {
        const source = String(entry && (entry.displayName || entry.name
                              || entry.label || entry.id) || index + 1)
        return source.length > 0 ? source.charAt(0).toUpperCase() : "•"
    }

    function entryColor(entry) {
        if (entry && entry.active)
            return "#60d6ff"
        const configured = iconStyleDefinition
            ? iconStyleDefinition.color || iconStyleDefinition.foreground : ""
        return configured || "#d4e3eb"
    }

    function buildRevealHandle() {
        const edge = placementEdge
        const configuredSize = Number(definitionValue(
            "visibility", "revealZone", "revealZone", 8))
        const size = Math.max(1, Math.min(
            Math.max(surfaceMetrics.width, surfaceMetrics.height),
            isFinite(configuredSize) ? configuredSize : 8))
        let rect = {
            x: 0,
            y: surfaceMetrics.height - size,
            width: surfaceMetrics.width,
            height: size
        }
        if (edge === "top")
            rect = { x: 0, y: 0, width: surfaceMetrics.width, height: size }
        else if (edge === "left")
            rect = { x: 0, y: 0, width: size, height: surfaceMetrics.height }
        else if (edge === "right") {
            rect = {
                x: surfaceMetrics.width - size,
                y: 0,
                width: size,
                height: surfaceMetrics.height
            }
        }
        return {
            mode: String(definitionValue(
                "presentation", "revealHandle", "revealHandle", "edge-strip")),
            edge: edge,
            rect: rect,
            x: rect.x,
            y: rect.y,
            width: rect.width,
            height: rect.height
        }
    }

    // The centre a curved free panel is drawn around, in scene coordinates:
    // the projected platform in true 3D, the artwork's track when baked.
    // Other layouts' own normals already point away from what is drawn.
    function drawnCentre() {
        if (!freeHost) return null
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        if (mesh && mesh.projectedCentre) return mesh.projectedCentre
        if (bakedMetadataUsable && bakedTrackMetrics && bakedTrackMetrics.center)
            return bakedTrackMetrics.center
        return null
    }
    // The middle of the dock as drawn, or of its laid-out scene.
    function dockCentre() {
        return drawnCentre() || { x: contentBounds.x + layoutGeometry.width / 2,
                                  y: contentBounds.y + layoutGeometry.height / 2 }
    }
    // The drawn centres of every entry but `folderIndex`: a folder's fan,
    // arc, stack or ring keeps clear of them.
    function folderObstacles(folderIndex) {
        const size = layoutGeometry.iconSize
        return popupAnchors.entries.filter(function(anchor) {
            return anchor.index !== folderIndex && !root.entryBehindCamera(anchor.index)
        }).map(function(anchor) {
            return { x: anchor.x - anchor.outwardNormal.x * size / 2,
                     y: anchor.y - anchor.outwardNormal.y * size / 2 }
        })
    }

    // How far from above a true 3D panel's own stands are seen, in whole
    // degrees (90 straight on), or NaN on any other panel. An opened
    // folder draws its items' stands at this angle so they match the ones
    // on the panel; whole degrees, so a moving camera does not repaint the
    // folder's stands at every frame.
    readonly property real standSeenAngle: {
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        const angle = mesh ? Number(mesh.pedestalAxisTilt) : NaN
        return Number.isFinite(angle) ? Math.round(angle) : NaN
    }

    // "Along the dock": the curve a folder's contents follow, `outward`
    // pixels out of the dock, as `count` scene-coordinate samples spanning
    // `span` radians around the folder at `folderIndex`. True 3D projects the
    // platform's own track; a baked or flat curve is the ellipse through the
    // folder with the drawn track's proportions. `scale` is the icons' drawn
    // size there relative to a flat icon. None for a folder behind the camera.
    function folderTrackSamples(folderIndex, outward, span, count) {
        if (!freeHost || folderIndex < 0 || folderIndex >= entryCount || count < 2
                || entryBehindCamera(folderIndex)) return []
        const output = entryGeometryAt(folderIndex)
        const folder = { x: output.position.x + layoutGeometry.iconSize / 2,
                         y: output.position.y + layoutGeometry.iconSize / 2 }
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        if (mesh && mesh.folderTrackSamples) {
            const drawn = mesh.projectedEntryGeometry ? mesh.projectedEntryGeometry[folderIndex] : null
            const size = drawn ? drawn.height / Math.max(1, layoutGeometry.iconSize) : 1
            return mesh.folderTrackSamples(folderIndex, outward, span, count).map(function(sample) {
                return { x: sample.x, y: sample.y, scale: sample.scale * size }
            })
        }
        const centre = dockCentre()
        const metrics = bakedMetadataUsable ? bakedTrackMetrics : null
        const ratio = metrics && metrics.radiusX > 0 ? metrics.radiusY / metrics.radiusX
            : layoutPath === "ellipse" ? 0.62 : 1
        const dx = folder.x - centre.x, dy = (folder.y - centre.y) / Math.max(0.05, ratio)
        const angle = Math.atan2(dy, dx)
        // The step out of the dock that appears `outward` pixels long on
        // screen at the folder, however far the drawn track is tilted there.
        const stretch = Math.hypot(Math.cos(angle), ratio * Math.sin(angle))
        const radius = Math.hypot(dx, dy) + Math.max(0, outward) / Math.max(0.05, stretch)
        const result = []
        for (let index = 0; index < count; ++index) {
            const turn = angle - span / 2 + span * index / (count - 1)
            result.push({ x: centre.x + radius * Math.cos(turn),
                          y: centre.y + radius * ratio * Math.sin(turn), scale: 1 })
        }
        return result
    }

    // Where a folder's shape opens from on a true-3D panel: the platform's
    // edge beside the folder and the way out of the platform there, as
    // drawn ({ start, direction } in scene coordinates), or null where the
    // shape opens from the folder icon itself (flat and baked panels).
    // A 3D panel's plane round the folder at `folderIndex`, for a folder's
    // fan, arc, stack or ring to lie on (PanelScene3D.folderPlane), with a
    // child's scale relative to a flat icon, as along the dock. Null on any
    // other panel, and for a folder behind the camera.
    function folderPlane(folderIndex) {
        if (!freeHost || folderIndex < 0 || folderIndex >= entryCount || entryBehindCamera(folderIndex)) return null
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        const plane = mesh && mesh.folderPlane ? mesh.folderPlane(folderIndex) : null
        if (!plane) return bakedFolderPlane(folderIndex)
        const drawn = mesh.projectedEntryGeometry ? mesh.projectedEntryGeometry[folderIndex] : null
        const size = drawn ? drawn.height / Math.max(1, layoutGeometry.iconSize) : 1
        const sized = function(map) {
            // (A Möbius strip's two sides rise out of the plane there; it was
            // chosen drawn flat on it, so their height is left out.)
            return function(x, y) {
                const view = map(x, y)
                return view ? { x: view.x, y: view.y, scale: view.scale * size } : null
            }
        }
        return { origin: plane.origin, outward: plane.outward, radius: plane.radius, rimAt: plane.rimAt,
                 icons: plane.icons, toView: sized(plane.toView),
                 alignedAt: function(ox, oy) {
                     const map = plane.alignedAt(ox, oy)
                     return map ? sized(map) : null
                 } }
    }

    // A baked platform's plane for a folder's shapes: the artwork is the
    // platform seen at its tilt, squashed about the dock's middle by the
    // tilt's factor, so the plane is the drawn circle unsquashed, and a
    // rise above it shows lifted as the tilt lifts it. The shapes then lie
    // on the picture's own tilt, as they do on a true 3D panel. Null on a
    // flat panel, which has no tilt.
    function bakedFolderPlane(folderIndex) {
        const metrics = bakedMetadataUsable ? bakedTrackMetrics : null
        if (!metrics || !(metrics.radiusX > 0)) return null
        const ratio = Math.max(0.05, Math.min(1, Number(metrics.tiltFactor) || metrics.radiusY / metrics.radiusX))
        const lift = Math.sqrt(Math.max(0, 1 - ratio * ratio))
        const centre = dockCentre()
        const half = layoutGeometry.iconSize / 2
        const onPlane = function(point) { return { x: point.x - centre.x, y: (point.y - centre.y) / ratio } }
        const output = entryGeometryAt(folderIndex)
        if (!output || !output.position) return null
        const folder = onPlane({ x: output.position.x + half, y: output.position.y + half })
        const radius = Math.hypot(folder.x, folder.y)
        if (!(radius > 0)) return null
        const ux = folder.x / radius, uy = folder.y / radius
        // The platform's rim: the artwork's own half width about the middle.
        const rim = Math.max(radius, metrics.platform && metrics.platform.width > 0
            ? metrics.platform.width / 2 : radius + half)
        const view = function(x, y, h) {
            return { x: centre.x + x, y: centre.y + y * ratio - (Number(h) || 0) * lift, scale: 1 }
        }
        const icons = []
        for (let index = 0; index < entryCount; ++index) {
            const geometry = entryGeometryAt(index)
            if (geometry && geometry.position)
                icons.push(onPlane({ x: geometry.position.x + half, y: geometry.position.y + half }))
        }
        return { origin: { x: ux * rim, y: uy * rim }, outward: { x: ux, y: uy }, radius: rim, icons: icons,
                 rimAt: function() { return rim }, toView: view,
                 // No perspective: the plane is the same everywhere.
                 alignedAt: function() { return view } }
    }
    // What a 3D panel's opened folder keeps clear of - the platform as
    // drawn and its icons with their stands (PanelScene3D.folderKeepOut) -
    // or null on any other panel.
    function folderKeepOut() {
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        return freeHost && mesh && mesh.folderKeepOut ? mesh.folderKeepOut() : null
    }

    function folderOutwardRay(folderIndex, margin) {
        if (!freeHost || folderIndex < 0 || folderIndex >= entryCount) return null
        const mesh = surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        if (!mesh || !mesh.folderOutwardRay) return null
        return mesh.folderOutwardRay(folderIndex, margin)
    }

    // Popups open away from the dock as it is drawn: a tilted, turned or
    // projected platform faces out of its drawn centre.
    function buildPopupAnchors() {
        const anchors = []
        const centre = drawnCentre()
        for (let index = 0; index < entryCount; ++index) {
            // A popup of an icon behind the camera opens at the icon's place
            // in the panel's own layout, on the panel.
            const output = entryBehindCamera(index) ? baseEntryGeometryAt(index) : entryGeometryAt(index)
            let normal = output.outwardNormal
            if (centre) {
                const dx = output.position.x + layoutGeometry.iconSize / 2 - centre.x
                const dy = output.position.y + layoutGeometry.iconSize / 2 - centre.y
                const length = Math.hypot(dx, dy)
                if (length > 1)
                    normal = { x: dx / length, y: dy / length, angle: Math.atan2(dy, dx) * 180 / Math.PI }
            }
            anchors.push({
                index: index,
                entryId: String(orderedEntries[index]
                                ? orderedEntries[index].id || "" : ""),
                x: output.position.x + layoutGeometry.iconSize / 2
                    + normal.x * layoutGeometry.iconSize / 2,
                y: output.position.y + layoutGeometry.iconSize / 2
                    + normal.y * layoutGeometry.iconSize / 2,
                outwardNormal: normal
            })
        }
        const hovered = Number(runtimeState
                               ? runtimeState.hoveredEntry : -1)
        const primaryIndex = hovered >= 0 && hovered < anchors.length
            ? hovered : Math.max(0, Math.floor((anchors.length - 1) / 2))
        return {
            primary: anchors.length > 0 ? anchors[primaryIndex] : {
                index: -1,
                entryId: "",
                x: surfaceMetrics.width / 2,
                y: surfaceMetrics.height / 2,
                outwardNormal: { x: 0, y: -1, angle: -90 }
            },
            entries: anchors
        }
    }

    width: surfaceMetrics.width
    height: surfaceMetrics.height

    SceneRotationController {
        id: rotationController

        mode: root.rotationLayoutSupported || root.travelGeometryAvailable
            ? root.rotationMode : "none"
        speedDegreesPerSecond: root.rotationSpeed
        trigger: root.rotationTrigger
        available: root.freeHost && root.rotationCapabilityAvailable
            && root.rotationLayoutSupported
        turnsPanel: root.motionTarget !== "items"
        movesItems: root.motionTarget !== "panel"
        travelAvailable: root.travelGeometryAvailable
        travelSpeed: root.travelSpeed
        travelPeriod: Number(root.trackWindow.loop || 0)
        hovered: root.panelHovered
        dragActive: root.dragInProgress
        editMode: root.editModeActive
        configuring: Boolean(root.runtimeState.popupOpen) || root.rotationDragActive
        sceneConcealed: !root.entriesAnimatable || root.presentationState === "collapsed"
        reducedMotion: root.reducedMotion
        animationEnabled: root.rotationAnimationEnabled
    }

    // Scrolling up moves the entries clockwise along the path (or turns the
    // panel clockwise), scrolling down the other way. This is transient
    // geometry, not a saved edit.
    ScrollInput {
        id: scrollInput
        enabled: (root.wheelRotationAvailable || root.wheelTravelAvailable) && !root.sceneEditActive
        containmentMask: QtObject {
            function contains(point: point): bool {
                if (root.wheelLatched(point))
                    return true
                const mask = root.containmentMask
                return mask ? mask.contains(point)
                    : point.x >= 0 && point.y >= 0 && point.x < scrollInput.width && point.y < scrollInput.height
            }
        }
        verticalOnly: true
        acceptedModifiers: Qt.NoModifier
        wheelConsumer: function(event, normalizedPixels) {
            const angle = event.angleDelta.y
            const pixels = normalizedPixels.y
            if (angle === 0 && pixels === 0) {
                event.accepted = false
                return
            }
            root.lastWheelInput = { angleDelta: angle, pixelDelta: pixels, at: Date.now(), x: event.x, y: event.y }
            root.takeWheel(angle, pixels)
            event.accepted = true
            root.wheelUsed()
        }
    }

    MouseArea {
        // Wherever the panel is drawn, out of its box too.
        x: root.drawnBounds.x
        y: root.drawnBounds.y
        width: root.drawnBounds.width
        height: root.drawnBounds.height
        z: 0.5 // Entry delegates remain above this background gesture.
        enabled: (root.wheelRotationAvailable || root.wheelTravelAvailable) && !root.sceneEditActive
        acceptedButtons: Qt.LeftButton
        property real previousAngle: 0
        onPressed: mouse => {
            const point = Qt.point(mouse.x + x, mouse.y + y)
            if (!root.containsInputPoint(point)) { mouse.accepted = false; return }
            const centre = root.travelCentre()
            previousAngle = Math.atan2(point.y - centre.y, point.x - centre.x)
            root.rotationDragActive = true
        }
        onPositionChanged: mouse => {
            if (!pressed || !root.rotationDragActive) return
            const centre = root.travelCentre()
            const angle = Math.atan2(mouse.y + y - centre.y, mouse.x + x - centre.x)
            const delta = Math.atan2(Math.sin(angle-previousAngle), Math.cos(angle-previousAngle))
            previousAngle = angle
            root.dragMotion(delta * 180 / Math.PI)
        }
        onReleased: root.endDragMotion()
        onCanceled: root.endDragMotion()
    }

    // What the pointer takes hold of the hilt by, over it as it is drawn, under
    // the icons. In a bar the bar has its own, among its widgets.
    Item {
        id: hiltGrip
        objectName: "hilt-grip"
        readonly property var hilt: root.inBar ? null : surfaceLoader.decorationHilt
        readonly property real dx: hilt ? hilt.to.x - hilt.from.x : 0
        readonly property real dy: hilt ? hilt.to.y - hilt.from.y : 0
        enabled: hilt !== null && root.hiltSlides && !root.sceneEditActive && root.bladesOut >= 1
        visible: enabled
        z: 0.6
        width: Math.hypot(dx, dy)
        height: hilt ? 2 * hilt.across : 0
        x: hilt ? surfaceLoader.x + (hilt.from.x + hilt.to.x) / 2 - width / 2 : 0
        y: hilt ? surfaceLoader.y + (hilt.from.y + hilt.to.y) / 2 - height / 2 : 0
        rotation: Math.atan2(dy, dx) * 180 / Math.PI
        // The arrows that say it can be slid, along the panel. It takes no
        // press, and the panel under it still feels the pointer.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.NoButton
            cursorShape: Math.abs(hiltGrip.dy) > Math.abs(hiltGrip.dx) ? Qt.SizeVerCursor : Qt.SizeHorCursor
        }
        DragHandler {
            id: hiltDrag
            target: null
            acceptedButtons: Qt.LeftButton
            // Which way along the panel, one step long, and how long it is that
            // way: a single blade's hilt goes from the panel's one end to its
            // other, a twin one's along itself.
            property var way: ({ x: 1, y: 0 })
            property real length: 1
            onActiveChanged: {
                if (!active) {
                    root.dropHilt()
                    return
                }
                const hilt = hiltGrip.hilt
                if (!hilt) return
                const from = root.middleHilt ? hilt.from : hilt.first, to = root.middleHilt ? hilt.to : hilt.last
                length = Math.max(1, Math.hypot(to.x - from.x, to.y - from.y))
                way = { x: (to.x - from.x) / length, y: (to.y - from.y) / length }
                root.holdHilt()
            }
            onCentroidChanged: {
                if (!active) return
                const by = root.mapFromItem(null, centroid.scenePosition.x, centroid.scenePosition.y)
                const from = root.mapFromItem(null, centroid.scenePressPosition.x, centroid.scenePressPosition.y)
                root.slideHilt((by.x - from.x) * way.x + (by.y - from.y) * way.y, length)
            }
        }
    }

    GeometryHitRegion {
        id: geometryHitRegion

        layout: root.layoutPath
        geometry: root.layoutGeometry
        angle: root.effectiveLayoutAngle
        polygonSides: root.polygonSides
        entryRects: root.entryRects
        entryPointFilter: function(index, point) { return root.entryPointVisible(index, point) }
        projectedScene: surfaceLoader.true3DReady ? surfaceLoader.true3DItem : null
        bandWidth: root.layoutGeometry.iconSize * 1.2
        entryMargin: root.layoutGeometry.iconSize * 0.4
        enabled: root.geometryHitRegionActive
        maskItem: root.bakedInputActive ? surfaceLoader.inputMaskItem : null
        maskOriginX: surfaceLoader.inputMaskOriginX
        maskOriginY: surfaceLoader.inputMaskOriginY
    }

    PanelMotionController {
        id: motionController

        surfaceWidth: root.surfaceMetrics.width
        surfaceHeight: root.surfaceMetrics.height
        handleExtent: Number(root.surfaceMetrics.handleExtent || 0)
        contentBounds: root.contentBounds
        // Closing into its hilt, a blade leaves everything where it stands.
        mechanism: root.bladeCollapses ? "open" : root.collapseMechanism
        axis: root.collapseAxis
        availableMechanisms: root.availablePresentationMechanisms
        surfaceState: root.presentationState
        transitionState: root.transitionState
        presentationProgress: root.presentationProgress
        reducedMotion: root.reducedMotion
        rendererTier: root.effectiveRendererTier
        partMechanisms: ((root.themeDefinition.scene3D || ({})).parts || []).map(function(part) {
            return part.mechanism
        })
    }

    PanelSurfaceLoader {
        id: surfaceLoader

        // The scene's box, or along a bar the bar's whole length and depth.
        x: root.surfaceBox.x
        y: root.surfaceBox.y
        width: root.surfaceBox.width
        height: root.surfaceBox.height
        visible: !root.segmentedScene || root.lookAlongPanel
        requestedRendererTier: root.resolvedRendererTier
        builtInLook: root.settings.builtInDefaults === true
        // Set only on an edge panel's own box (not along a bar), where the
        // loader's pixels are the scene's.
        glowFade: root.edgeGlowFade
        themeId: root.themeId
        themeSource: root.themeSource
        themeDefinition: root.themeDefinition
        layout: root.layoutPath
        presentationState: root.bladeCollapses ? "open" : root.presentationState
        transitionState: root.bladeCollapses ? "idle" : root.transitionState
        presentationProgress: root.bladeCollapses ? -1 : root.presentationProgress
        hovered: root.panelHovered
        tintColor: root.tintColor
        glowIntensity: root.glowIntensity
        // Light round the panel's shape, in its own colour or its look's;
        // none round a look that takes no glow.
        panelGlow: root.glowFitsPanel ? Math.max(0, Math.min(1, Number(root.settings.panelGlow || 0))) : 0
        panelGlowReach: Math.max(0, Math.min(1, Number(root.settings.panelGlowReach === undefined
            ? 0.75 : root.settings.panelGlowReach)))
        panelGlowColour: String(root.settings.panelGlowColor || "").length
            ? String(root.settings.panelGlowColor) : String(root.rendererStyle.stroke || "#a8dcff")
        lightningBackground: Math.max(0, Math.min(1, Number(root.settings.panelLookBackground === undefined
            ? 0.5 : root.settings.panelLookBackground)))
        lookMotionSpeed: Math.max(0.1, Math.min(3, Number(root.settings.lookMotionSpeed || 1)))
        lookPalette: String(root.settings.panelLookColour || "")
        reducedMotion: root.reducedMotion
        decoration: root.panelDecoration
        decorationChoices: root.surfaceDecorationChoices
        decorationHiltAt: root.inBar ? root.barHiltAt : -1
        decorationHiltHeld: root.hiltHeld || root.hiltNudged !== 0
        decorationHiltNudge: root.hiltNudged * root.iconSize * 2
        decorationHiltShare: root.hiltGoesOver ? root.hiltShare : -1
        decorationSlide: root.hiltWay
        decorationAnimated: root.decorationAnimated
        decorationSpeed: root.decorationSpeed
        bladesOut: root.bladesOut
        buttonMotion: root.buttonMotion
        buttonPointed: root.buttonPointed
        buttonPressed: root.buttonPressed
        buttonsOut: root.buttonsOut
        buttonOpened: root.buttonOpened
        iconMotionMayGlow: root.iconMotionMayGlow
        decorationEdge: root.freeHost ? "" : root.screenEdge
        decorationWindow: root.barDecorationWindow
        decorationPanelThickness: root.freeHost || root.inBar ? 0 : root.panelThickness
        decorationSetThickness: root.freeHost || root.inBar ? 0 : root.setThickness
        edgePanelThickness: root.freeHost ? 0 : root.inBar ? root.surfaceSpanThickness : root.panelThickness
        segmentedDecorationLine: root.edgePanel3D ? root.segmentedDecorationLine : null
        iconCentres: root.surfaceIconCentres
        restEntryCentres: root.restEntryCentres
        geometry: root.surfaceSpanned ? root.spannedRendererGeometry
            : root.edgePanelBand ? root.edgePanelGeometry : root.rendererGeometry
        layoutAngle: root.effectiveLayoutAngle
        restingAngle: root.layoutAngle
        polygonSides: root.polygonSides
        appearance: root.appearance
        picture: root.picture
        pictureDepth: root.pictureDepth
        paperRelief: root.inBar ? Math.max(0, Math.min(1, Number(root.settings.barPaperRelief) || 0)) : 0
        paperThickness: root.inBar ? Math.max(0, Math.min(1, Number(root.settings.barPaperThickness) || 0)) : 0
        pictureRaisesDark: root.pictureRaisesDark
        pictureLevel: root.pictureLevel
        pictureContrast: root.pictureContrast
        pictureSmoothing: root.pictureSmoothing
        customColor: root.customColor
        panelOpacity: root.panelOpacity
        sparkleIntensity: root.sparkleIntensity
        motionTracks: root.spannedMotionTracks
        collapseProgress: root.bladeCollapses ? 0 : root.collapseProgress
        mechanism: root.collapseMechanism
        trackMetrics: root.bakedTrackMetrics || ({})
        true3DCapability: root.true3DCapability
        sceneEditMode: root.sceneEditActive
        onSceneTransformEdited: function(values) { root.sceneTransformEdited(values) }
        sceneQuality: String(root.definitionValue("surface", "parameters3D", "surface3D", ({})).quality
            || root.settings.scene3DQuality
            || (root.themeDefinition.scene3D || ({})).defaultQuality || "medium")
        cameraPitch: {
            const definition = root.settings
            const parameters = (definition.surface || {}).parameters3D || definition.surface3D || ({})
            return Number(definition.scene3DCameraPitch !== undefined
                ? definition.scene3DCameraPitch : parameters.cameraPitch !== undefined
                    ? parameters.cameraPitch : NaN)
        }
        sceneParameters: {
            const definition = root.settings
            const parameters = Object.assign({}, (definition.surface || {}).parameters3D || definition.surface3D || ({}))
            for (const [key, parameter] of [["scene3DCameraYaw", "cameraYaw"],
                    ["scene3DThickness", "thickness"], ["scene3DIconElevation", "iconElevation"],
                    ["scene3DIconSolid", "iconSolid"], ["scene3DIconDepth", "iconDepth"],
                    ["scene3DIconTurn", "iconTurn"], ["scene3DIconRelief", "iconRelief"],
                    ["scene3DIconLighting", "iconLighting"],
                    ["scene3DRoll", "roll"], ["scene3DPositionX", "positionX"],
                    ["scene3DPositionY", "positionY"], ["scene3DPositionZ", "positionZ"],
                    ["scene3DScale", "scale"], ["scene3DScaleX", "scaleX"], ["scene3DScaleY", "scaleY"], ["scene3DFieldOfView", "fieldOfView"],
                    ["scene3DKeyLight", "keyLightBrightness"], ["scene3DFillLight", "fillLightBrightness"],
                    ["scene3DTransitions", "transitions"], ["scene3DFloat", "float"],
                    ["showReflections", "reflections"],
                    ["scene3DBand", "band"], ["scene3DBend", "bend"],
                    ["scene3DFold", "fold"],
                    ["scene3DColor", "color"], ["scene3DMaterial", "material"],
                    ["scene3DTexture", "texture"],
                    ["pedestalShape", "pedestalShape"], ["pedestalSize", "pedestalSize"],
                    ["pedestalLift", "pedestalLift"], ["pedestalMaterial", "pedestalMaterial"],
                    ["pedestalColor", "pedestalColor"], ["pedestalAnimation", "pedestalAnimation"],
                    ["pedestalAnimationSpeed", "pedestalAnimationSpeed"],
                    ["pedestalThickness", "pedestalThickness"], ["pedestalTexture", "pedestalTexture"],
                    ["pedestalPicture", "pedestalPicture"],
                    ["pedestalPictureDepth", "pedestalPictureDepth"], ["pedestalPictureRise", "pedestalPictureRise"],
                    ["pedestalPictureDirection", "pedestalPictureDirection"],
                    ["pedestalOpacity", "pedestalOpacity"], ["pedestalGlow", "pedestalGlow"],
                    ["pedestalGlowReach", "pedestalGlowReach"], ["pedestalGlowColor", "pedestalGlowColor"],
                    ["panelGlow", "panelGlow"], ["panelGlowReach", "panelGlowReach"],
                    ["panelGlowColor", "panelGlowColor"], ["iconGlow", "iconGlow"],
                    ["iconGlowReach", "iconGlowReach"], ["iconGlowColor", "iconGlowColor"],
                    ["iconTileGlow", "iconTileGlow"], ["iconTileGlowReach", "iconTileGlowReach"],
                    ["iconTileGlowColor", "iconTileGlowColor"],
                    ["iconTileBorderColor", "iconTileBorderColor"],
                    ["panelLookBackground", "panelLookBackground"],
                    ["panelPictureDepth", "panelPictureDepth"], ["panelPictureRise", "panelPictureRise"],
                    ["panelPictureDirection", "panelPictureDirection"],
                    ["panelDecorationShape", "panelDecorationShape"],
                    ["panelPictureLevel", "panelPictureLevel"], ["panelPictureContrast", "panelPictureContrast"],
                    ["panelPictureSmoothing", "panelPictureSmoothing"],
                    ["pedestalPictureLevel", "pedestalPictureLevel"], ["pedestalPictureContrast", "pedestalPictureContrast"],
                    ["pedestalPictureSmoothing", "pedestalPictureSmoothing"],
                    ["pedestalLookBackground", "pedestalLookBackground"],
                    ["lookMotionSpeed", "lookMotionSpeed"],
                    ["panelLookColour", "panelLookColour"], ["pedestalLookColour", "pedestalLookColour"],
                    ["pedestalFacing", "pedestalFacing"], ["pedestalViewAngle", "pedestalViewAngle"],
                    ["folderPedestalShape", "folderPedestalShape"],
                    ["hologramIcons", "hologramIcons"], ["hologramIconColours", "hologramIconColours"],
                    ["hologramIconOutlineColor", "hologramIconOutlineColor"], ["hologramIconInlineColor", "hologramIconInlineColor"],
                    ["hologramIconVolumeColor", "hologramIconVolumeColor"], ["hologramIconGlowColor", "hologramIconGlowColor"],
                    ["hologramIconGlow", "hologramIconGlow"], ["hologramIconGlowReach", "hologramIconGlowReach"],
                    ["hologramIconFlicker", "hologramIconFlicker"], ["hologramIconFloat", "hologramIconFloat"],
                    ["hologramIconTurning", "hologramIconTurning"], ["hologramIconSpeed", "hologramIconSpeed"],
                    ["hologramBeam", "hologramBeam"], ["hologramLightColor", "hologramLightColor"],
                    ["hologramOpeningColor", "hologramOpeningColor"], ["hologramBeamStrength", "hologramBeamStrength"],
                    ["hologramBeamGlow", "hologramBeamGlow"], ["hologramBeamGlowReach", "hologramBeamGlowReach"],
                    ["hologramBeamHeight", "hologramBeamHeight"], ["hologramBeamMotion", "hologramBeamMotion"],
                    ["hologramPanel", "hologramPanel"], ["hologramPanelColours", "hologramPanelColours"],
                    ["hologramPanelOutlineColor", "hologramPanelOutlineColor"], ["hologramPanelInlineColor", "hologramPanelInlineColor"],
                    ["hologramPanelVolumeColor", "hologramPanelVolumeColor"], ["hologramPanelGlowColor", "hologramPanelGlowColor"],
                    ["hologramPanelGlow", "hologramPanelGlow"], ["hologramPanelGlowReach", "hologramPanelGlowReach"],
                    ["hologramPanelFlicker", "hologramPanelFlicker"], ["hologramPanelSpeed", "hologramPanelSpeed"],
                    ["hologramPedestals", "hologramPedestals"], ["hologramPedestalColours", "hologramPedestalColours"],
                    ["hologramPedestalOutlineColor", "hologramPedestalOutlineColor"], ["hologramPedestalInlineColor", "hologramPedestalInlineColor"],
                    ["hologramPedestalVolumeColor", "hologramPedestalVolumeColor"], ["hologramPedestalGlowColor", "hologramPedestalGlowColor"],
                    ["hologramPedestalGlow", "hologramPedestalGlow"], ["hologramPedestalGlowReach", "hologramPedestalGlowReach"],
                    ["hologramPedestalFlicker", "hologramPedestalFlicker"], ["hologramPedestalSpeed", "hologramPedestalSpeed"]])
                if (definition[key] !== undefined) parameters[parameter] = definition[key]
            return parameters
        }
        entryVisuals: root.entryVisuals
        entryRowModel: root.entryRowModel
        // Each place with its entry's key, from the same pass as the keys of
        // the rows, so a place is never paired with an older key.
        entryGeometry: {
            const keys = root.entryKeysOf(root.orderedEntries)
            return root.orderedEntries.map(function(entry, index) {
            const output = root.baseEntryGeometryAt(index)
            const rect = output.entryBounds
            return { entryKey: keys[index], centerX: rect.x + rect.width / 2, centerY: rect.y + rect.height / 2,
                     width: rect.width, height: rect.height,
                     rotation: output.rotation, onTrack: output.onTrack !== false,
                     visibility: output.trackVisibility === undefined ? 1 : output.trackVisibility,
                     progress: Number(output.pathProgress) || 0,
                     surface: Number(output.surfaceProgress) || 0 }
            })
        }
        sceneConcealed: !root.sceneShown
        sceneResting: root.sceneResting
    }
    // The glass under a bar's widgets, over its look and under its icons.
    WidgetGlass {
        id: widgetGlass
        objectName: "widget-glass"
        x: root.surfaceBox.x
        y: root.surfaceBox.y
        width: root.surfaceBox.width
        height: root.surfaceBox.height
        // No picture is taken of a look that is going, or of a 3D scene.
        look: Window.window && !root.sceneGoingAway && !surfaceLoader.true3DItem && !surfaceLoader.lettingGo ? surfaceLoader : null
        places: root.glassOnSurface
        glass: root.barGlassMade
        shape: root.barGlassShape
        worn: root.barGlassWorn
        shine: root.barGlassShine
        lengthwise: root.verticalLayout
        ride: function(place) {
            const along = (root.verticalLayout ? place.y : place.x) - root.surfaceLineInset
            return root.barRide(along, root.verticalLayout ? place.height : place.width)
        }
    }
    // The launcher and the power button on a skin along a bar, plates on its
    // end pieces, each drawn as those that come out of the power button; a
    // holographic panel's of light, as its skin is. On a band with neither skin
    // nor decoration the power button's bubble (the dock draws the launcher).
    Item {
        id: ownButtons
        readonly property bool wanted: Boolean(root.bladeHilt && (root.bladeHilt.skin || root.bladeHilt.plain))
        // (A skin along a bar lies as if that ran across the screen.)
        readonly property bool down: wanted && root.bladeHilt.plain === true && root.verticalLayout
        readonly property real line: down ? width / 2 : height / 2
        readonly property real from: root.surfaceLineInset
        x: root.surfaceBox.x
        y: root.surfaceBox.y
        width: root.surfaceBox.width
        height: root.surfaceBox.height
        layer.enabled: skinButtons.count > 0 && root.buttonHologram !== null
        layer.effect: surfaceLoader.shaded ? root.buttonHologram : null
        // On their way to the skin's other end.
        Loader {
            id: skinSlide
            readonly property bool wanted: root.hiltGoesOver && ownButtons.wanted && skinButtons.count > 0 && !root.reducedMotion
                && (root.hiltHeld || root.hiltShare !== root.hiltHome)
            property bool on: false
            onWantedChanged: if (wanted) on = true
            anchors.fill: parent
            active: on && !root.hiltShut
            sourceComponent: ButtonSlide {
                readonly property var passes: lively > 0.001 ? places.map(place => ({ along: place.along, radius: place.radius, much: lively })) : []
                slide: root.hiltSlideWay
                course: {
                    const own = root.barLauncherPlace, length = root.barLength
                    return ({ homes: !own ? [] : own.places.map((at, k) => ({ along: ownButtons.from + at, across: ownButtons.line,
                                  size: Number((own.look.stand[k] || own).size), to: ownButtons.from + length - at })),
                              share: Math.abs(root.hiltShare - root.hiltHome) })
                }
                held: root.hiltHeld
                down: ownButtons.down
                outward: down ? ({ x: root.screenEdge === "left" ? 1 : -1, y: 0 }) : ({ x: 0, y: root.screenEdge === "top" ? 1 : -1 })
                line: ownButtons.line
                half: root.buttonHalf
                room: ({ out: ownButtons.line, in: ownButtons.line })
                first: ownButtons.from
                last: ownButtons.from + root.barLength
                over: skinMarks
                onRested: if (!skinSlide.wanted) skinSlide.on = false
            }
        }
        Repeater {
            id: skinButtons
            model: ownButtons.wanted && root.barLauncherPlace ? root.bladeHilt.pieces.length : 0
            HiltButtons2D {
                required property int index
                readonly property real along: ownButtons.from + Number((root.barLauncherPlace || ({ places: [] })).places[index] || 0)
                readonly property point seat: ownButtons.down ? Qt.point(ownButtons.line, along) : Qt.point(along, ownButtons.line)
                objectName: "skin-button-" + index
                anchors.fill: parent
                decoration: root.bladeHilt ? String(root.bladeHilt.skin || "") : ""
                halfWidth: root.buttonHalf
                glass: root.bladeHilt && root.bladeHilt.plain ? Object.assign({ onPanel: true, sees: widgetGlass.look }, root.barRowLook.glass) : null
                visible: !glass || (root.hiltPieceList[index] || ({})).button === true
                buttonSize: root.barLauncherPlace ? Number((root.barLauncherPlace.look.stand[index] || root.barLauncherPlace).size) : 0
                icons: root.hiltPieceList.slice(index, index + 1)
                motion: root.reducedMotion ? null : root.buttonMotion
                pointed: root.buttonPointed === index ? 0 : -1
                pressed: root.buttonPressed === index ? 0 : -1
                joined: false
                way: ownButtons.down ? ({ x: 0, y: 1 }) : ({ x: 1, y: 0 })
                rises: ({ x: 0, y: root.screenEdge === "top" ? 1 : -1 })
                origin: Qt.point(seat.x - way.x * step, seat.y - way.y * step)
                readonly property var way0: skinSlide.item ? skinSlide.item.standing(index) : ({ x: 0, y: 0, scale: 1, turn: 0, opacity: 1, wide: 1, high: 1 })
                opacity: root.panelOpacity * way0.opacity * (skinSlide.item ? 1 : root.barRide(along - ownButtons.from - size / 2, size).seen)
                transform: [
                    Scale { origin.x: seat.x; origin.y: seat.y; xScale: way0.scale * way0.wide; yScale: way0.scale * way0.high },
                    Rotation { origin.x: seat.x; origin.y: seat.y; angle: way0.turn },
                    Translate { x: way0.x; y: way0.y }
                ]
            }
        }
        Item {
            id: skinMarks
            anchors.fill: parent
        }
    }

    Repeater {
        id: segmentRepeater
        model: root.segmentLayout ? root.segmentLayout.segments.map(function(run) { return run.id }) : []
        delegate: PanelSegment {
            required property int index
            readonly property var run: root.segmentLayout.segments[index]
            x: run.x + root.contentBounds.x
            y: run.y + root.contentBounds.y
            definition: run.definition
            geometry: run.geometry
            layout: root.verticalLayout ? "vertical" : "horizontal"
            layoutAngle: root.layoutAngle
            runtimeState: root.runtimeState
            // The segment's icon in a decoration's seat holds it open too,
            // though it has no place in it.
            entryHovered: {
                const entry = root.laidEntries[Number(root.runtimeState.hoveredEntry ?? -1)]
                return entry !== undefined && String(entry.segmentId || "main") === String(run.id)
            }
            motionCatalog: root.motionCatalog
            appearance: root.appearance
            customColor: root.customColor
            panelOpacity: root.panelOpacity
            glowIntensity: surfaceLoader.glowIntensity
            lightningBackground: surfaceLoader.lightningBackground
            lookMotionSpeed: surfaceLoader.lookMotionSpeed
            lookPalette: surfaceLoader.lookPalette
            sparkleIntensity: surfaceLoader.sparkleIntensity
            reducedMotion: root.reducedMotion
            concealed: !root.sceneShown
            resting: root.sceneResting
            // The panel's own look runs under it (a bar's, an edge panel's
            // band): it draws only a background it was given.
            panelLookUnder: root.lookAlongPanel
            // Centred across a Plasma-held edge panel, it is drawn no deeper
            // than the panel's window holds it.
            acrossRoom: root.segmentAcrossRoom
            // Under the look drawn along a bar, a segment shows a band of its
            // own only where it was given a background of its own; holding no
            // icon among others that do, it has no length there and shows none.
            // One that shows none does not close: nothing would be left to
            // point at, and its icons would be gone from the bar.
            readonly property bool drawsBand: !root.surfaceSpanned
                || ![undefined, "inherited"].includes(run.definition.background)
            forceOpen: !drawsBand
            visible: root.collapseProgress < 1 && run.width > 0 && run.height > 0 && drawsBand
            opacity: 1 - root.collapseProgress
        }
    }

    function segmentItemForEntry(index) {
        if (!segmentedScene) return null
        const owner = String((laidEntries[index] || {}).segmentId || "main")
        for (let i = 0; i < segmentRepeater.count; ++i) {
            const item = segmentRepeater.itemAt(i)
            if (item && item.definition.id === owner) return item
        }
        return null
    }

    // Entries are clipped by the same track that closes the shell, so an icon
    // is never left drawn outside a panel that has already collapsed. While the
    // panel is open the clipper covers the whole scene and does nothing.
    Item {
        id: entryClipper
        z: 1

        x: root.entryClipRect.x
        y: root.entryClipRect.y
        width: root.entryClipRect.width
        height: root.entryClipRect.height
        clip: root.entryClipActive

    Item {
        id: entryLayer

        x: -entryClipper.x
        y: -entryClipper.y
        width: root.surfaceMetrics.width
        height: root.surfaceMetrics.height

    // Foreground occlusion. Declared before the entries and given the theme's
    // occlusion depth as its z, so an entry nearer than that depth paints over
    // it and a further one paints under it. This is the only reason a real
    // application icon can pass behind a perspective platform rim.
    Loader {
        id: foregroundOcclusion

        anchors.fill: parent
        active: root.bakedMetadataUsable
            && surfaceLoader.foregroundComponent !== null
        sourceComponent: surfaceLoader.foregroundComponent
        z: surfaceLoader.occlusionDepth
    }

    Repeater {
        id: entryRepeater

        model: entryRows
        onItemAdded: Qt.callLater(root.refreshEntryVisuals)
        onItemRemoved: Qt.callLater(root.refreshEntryVisuals)

        delegate: Item {
            id: entryItem

            required property int index
            // The row's key, by which the 3D scene finds this entry's item.
            required property string entryKey
            readonly property var geometryOutput: root.entryGeometryAt(index)
            readonly property var sceneEntry: root.orderedEntries[index] || ({})
            readonly property int sceneIndex: index
            readonly property var segmentItem: root.segmentItemForEntry(index)
            readonly property bool segmentOpen: !root.segmentedScene
                || Boolean(segmentItem && segmentItem.expanded)
            // False for an entry that is off its path, or leaving or coming
            // back onto an open one; such an entry takes no input.
            readonly property bool onTrack: geometryOutput.onTrack !== false
            // Where it is on a blade of light coming out of its hilt, or going
            // along the panel with it.
            readonly property var bladeRide: root.bladesOut < 1
                ? DecorationScene.bladeRide(surfaceLoader.decorationBlades, root.bladesOut,
                    x + width / 2 - root.surfaceBox.x, y + height / 2 - root.surfaceBox.y, width)
                : root.hiltPasses.length ? root.entryRide(x + width / 2 - root.surfaceBox.x, y + height / 2 - root.surfaceBox.y, width)
                : root.noBladeRide
            readonly property real trackVisibility: geometryOutput.trackVisibility === undefined
                ? 1 : Math.max(0, Math.min(1, Number(geometryOutput.trackVisibility)))
            // The delegate switches its own input by this. The item stays
            // enabled: KDE draws an icon grey and faint inside a disabled
            // one, and an entry that takes no input keeps its colours.
            // (The pointer that holds a hilt goes over them with it: they are
            // there as before. One still inside the hilt is no larger than
            // a point: Qt cannot undo that scale, and takes the window's
            // corner for the entry's.)
            readonly property bool sceneRevealed: root.entryInteractionEnabled && segmentOpen && onTrack
            readonly property bool sceneInputEnabled: sceneRevealed && !root.hiltHeld && bladeRide.share > 0
            readonly property bool sceneVisible:
                root.entriesMoving && segmentOpen && onTrack
            readonly property var sceneGeometry: geometryOutput
            readonly property var sceneRuntimeState: root.runtimeState
            readonly property var scenePanelDefinition: root.settings
            readonly property var sceneHostCapabilities: root.hostCapabilities
            readonly property var sceneIconStyleDefinition:
                root.iconStyleDefinition
            readonly property var sceneContext: root.entryDelegateContext
            readonly property var delegateItem: entryLoader.item
            readonly property var meshVisualItem: delegateItem ? delegateItem.meshVisualItem || null : null
            readonly property var motionController: delegateItem && delegateItem.motionController
                ? delegateItem.motionController : fallbackMotion.item
            readonly property var motionContext: ({ size: width,
                normal: geometryOutput.outwardNormal, tangentAngle: geometryOutput.tangentAngle,
                allowance: geometryOutput.effectAllowance })
            readonly property var motionChannels: motionController ? motionController.channels : ({})
            readonly property var iconMotion: MotionChannels.motionFor(motionChannels, "icon", motionContext)
            readonly property var glyphMotion: MotionChannels.motionFor(motionChannels, "glyph", motionContext)
            readonly property var tileMotion: MotionChannels.motionFor(motionChannels, "tile", motionContext)
            readonly property var indicatorMotion: MotionChannels.motionFor(motionChannels, "indicator", motionContext)
            readonly property real visualScale: delegateItem && delegateItem.hoverScale !== undefined
                ? delegateItem.hoverScale : 1

            objectName: "panel-entry-" + index
            visible: segmentOpen && trackVisibility > 0
            containmentMask: QtObject {
                function contains(point: point): bool {
                    // Visibility narrows the local rectangle. Qt uses
                    // this result instead of its default bounds check.
                    return root !== null && entryItem !== null
                        && point.x >= 0 && point.y >= 0
                        && point.x <= entryItem.width && point.y <= entryItem.height
                        && root.entryPointVisible(entryItem.index,
                        entryItem.mapToItem(root, point.x, point.y))
                }
            }
            x: geometryOutput.position.x
            y: geometryOutput.position.y
            z: geometryOutput.depthOrder
            width: root.layoutGeometry.iconSize
            height: width
            rotation: geometryOutput.rotation
            transform: [
                Scale {
                    origin.x: entryItem.width / 2; origin.y: entryItem.height / 2
                    xScale: Number(entryItem.geometryOutput.projectedWidth || entryItem.width) / entryItem.width
                        * entryItem.bladeRide.share
                    yScale: Number(entryItem.geometryOutput.projectedHeight || entryItem.height) / entryItem.height
                        * entryItem.bladeRide.share
                },
                Translate { x: entryItem.bladeRide.x; y: entryItem.bladeRide.y }
            ]
            scale: geometryOutput.scaleFactor

            // How far it hangs to one side as it swings, in degrees; what draws
            // it turns it so about its top (where the pointer finds it stays).
            readonly property real swung: swinging.item ? swinging.item.angle : 0
            function push(way: int) {
                if (swinging.item)
                    swinging.item.push(way, 13 * Math.max(0.3, Math.min(1.8, Number(root.motionSettings.animationIntensity || root.settings.animationIntensity || 1))))
            }
            Loader {
                id: swinging
                active: root.iconsSwing
                // (A larger one swings slower, and no two next to each other alike.)
                sourceComponent: HangingSwing {
                    period: 0.8 * Math.sqrt(Math.max(16, entryItem.width) / 48) * (1 + 0.04 * (entryItem.index * 2 % 5))
                        / Math.max(0.2, Number(root.motionSettings.animationSpeed || root.settings.animationSpeed || 1))
                }
            }
            opacity: trackVisibility * (root.entryDelegate === null && sceneEntry.minimized ? 0.55 : 1)

            Loader {
                id: fallbackMotion
                active: entryLoader.item !== null && !entryLoader.item.motionController
                    && root.defaultIconProfiles.length > 0
                readonly property int sceneIndex: entryItem.index
                readonly property var visual: entryLoader.item
                visible: false
                sourceComponent: Component {
                    IconMotionController {
                        profiles: root.defaultIconProfiles
                        catalog: root.motionCatalog
                        entryIndex: parent.sceneIndex
                        reducedMotion: root.reducedMotion
                        sceneVisible: root.entriesMoving
                        intensity: Number(root.motionSettings.animationIntensity
                            || root.settings.animationIntensity || 1)
                        speed: MotionChannels.profileSpeed(
                            root.motionSettings.animationDuration || root.settings.animationDuration,
                            root.motionSettings.animationSpeed || root.settings.animationSpeed)
                        hovered: Boolean(parent.visual && parent.visual.hovered)
                        pressed: Boolean(parent.visual && parent.visual.pressed)
                        running: Boolean(parent.visual && parent.visual.running)
                        urgent: Boolean(parent.visual && parent.visual.urgent)
                        revealed: root.presentationState === "open"
                    }
                }
            }

            Loader {
                id: entryLoader

                function sceneEntryPointVisible(point) {
                    return root.entryPointVisible(entryItem.index,
                        entryLoader.mapToItem(root, point.x, point.y))
                }

                readonly property var sceneEntry: entryItem.sceneEntry
                readonly property int sceneIndex: entryItem.sceneIndex
                readonly property bool sceneInputEnabled:
                    entryItem.sceneInputEnabled
                readonly property bool sceneRevealed: entryItem.sceneRevealed
                readonly property bool sceneVisible: entryItem.sceneVisible
                // Whether the panel can be seen at all (not hidden, not
                // covered): unlike sceneVisible, not whether this entry is
                // on its track, for one fading off it is still drawn.
                readonly property bool scenePanelShown: root.entriesMoving
                readonly property var sceneGeometry: entryItem.sceneGeometry
                readonly property var sceneRuntimeState:
                    entryItem.sceneRuntimeState
                readonly property var scenePanelDefinition:
                    entryItem.scenePanelDefinition
                readonly property var sceneHostCapabilities:
                    entryItem.sceneHostCapabilities
                readonly property var sceneIconStyleDefinition:
                    entryItem.sceneIconStyleDefinition
                readonly property var sceneContext: entryItem.sceneContext
                readonly property bool sceneMeshActive: surfaceLoader.true3DReady
                // How deep the 3D scene makes its icons (Icon depth), for the
                // icons' solids.
                readonly property real sceneIconDepth: surfaceLoader.true3DReady && surfaceLoader.true3DItem
                    ? Number(surfaceLoader.true3DItem.iconDepth || 0) : root.flatIconSolid ? root.flatIconDepth : 0
                // A 3D panel's hologram card (holograms with 3D icons off)
                // is a thin slab of the picture: never an AI-made object.
                readonly property string sceneIconRelief: surfaceLoader.true3DReady && surfaceLoader.true3DItem
                    ? (surfaceLoader.true3DItem.iconSolid ? String(surfaceLoader.true3DItem.iconRelief || "auto") : "auto")
                    : root.flatIconSolid ? root.flatIconRelief : "auto"
                // 3D icons on a flat panel: the solids' switch, turn and
                // lighting, for the icons' own 3D views.
                readonly property bool sceneIconSolidOnFlat: root.flatIconSolid
                readonly property real sceneIconTurn: root.flatIconTurn
                readonly property real sceneIconLighting: root.flatIconLighting
                // Whether a stand stands on the path at its icon's place (a
                // free panel's) or with its icon in the row (an edge panel's).
                readonly property bool scenePedestalOnPath: root.pedestalOnPath
                // A piece of the panel's decoration for the stands to wear.
                readonly property var sceneStandPiece: root.standPiece
                // Whether the panel wears a decoration: its icons stand on it
                // bare (IconScene.panelDecorated).
                readonly property bool scenePanelDecorated: root.wearsDecoration
                // The screen edge an edge panel stands on: its stands stand
                // at that side of their icons.
                readonly property string sceneScreenEdge: root.screenEdge
                // How much smaller than set the row is drawn (rowFit). The
                // icons are drawn as much smaller as their places are, so
                // they keep apart.
                readonly property real sceneRowFit: root.rowFit
                // Whether the decoration has a launcher seat, and whether this
                // entry sits in it.
                readonly property bool sceneSeatAvailable: root.decorationSeatAvailable
                readonly property bool sceneSeated: index === root.seatedIndex
                readonly property string sceneMotionContextKey: root.motionContextKey
                readonly property real sceneSwung: entryItem.swung
                readonly property var sceneGlyphMotion: entryItem.glyphMotion
                readonly property var sceneTileMotion: entryItem.tileMotion
                readonly property var sceneIndicatorMotion: entryItem.indicatorMotion

                anchors.fill: parent
                // A place kept free (a bare panel's) has no icon to draw, nor
                // one's motion to run.
                active: sceneEntry.placeholder !== true
                sourceComponent: root.entryDelegate || defaultEntryDelegate
            }
        }
    }
    }
    }

    Component {
        id: defaultEntryDelegate

        IconScene {
            readonly property int entryIndex: parent.sceneIndex

            anchors.fill: parent
            entry: parent.sceneEntry
            iconStyleDefinition: parent.sceneIconStyleDefinition
            tileSettings: root.settings
            pedestalOnPath: root.pedestalOnPath
            standsOnPanel: true
            screenEdge: parent.sceneScreenEdge
            panelThickness: root.freeHost ? 0 : root.verticalLayout ? root.width : root.height
            logicalSize: Number(parent.sceneGeometry.iconSize || width)
            tileShape: root.iconShape
            appearance: root.appearance
            panelDecorated: root.wearsDecoration
            standPiece: root.standPiece
            // (On a free panel the mark stands under the icon on every layout.)
            vertical: !root.freeHost && root.verticalLayout
            hovered: Number(root.runtimeState
                            ? root.runtimeState.hoveredEntry : -1)
                === entryIndex
            editMode: Boolean(root.runtimeState
                              ? root.runtimeState.editMode : false)
            showReflection: Boolean(root.definitionValue(
                "iconStyle", "showReflection", "showReflections", false))
            showIndicator: Boolean(root.definitionValue(
                "indicator", "visible", "showIndicators", true))
            reducedMotion: root.reducedMotion
            shown: root.entriesMoving
            meshVisualActive: Boolean(parent.sceneMeshActive)
            solidDepth: Number(parent.sceneIconDepth || 0)
            solidRelief: String(parent.sceneIconRelief || "auto")
            solidOnFlat: root.flatIconSolid
            solidTurn: root.flatIconTurn
            solidLighting: root.flatIconLighting
            glyphMotion: parent.sceneGlyphMotion
            tileMotion: parent.sceneTileMotion
            indicatorMotion: parent.sceneIndicatorMotion
            transform: Rotation { origin.x: width / 2; angle: parent ? parent.sceneSwung : 0 }
        }
    }

    function entryItemAt(index) {
        return entryRepeater.itemAt(index)
    }
}
