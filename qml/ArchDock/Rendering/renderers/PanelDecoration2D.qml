import QtQuick
import QtQuick.Shapes
import QtQuick.Window
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// A panel decoration on a flat panel: the panel's outline remade by one of
// the decorations (DecorationCatalogue.js) along the panel's own path, on
// any panel shape, lit per pixel off the panel's thread (DecorationBaker).
// Its lights pulse, flicker, twinkle, crackle or blink as the decoration
// says; its motion (an outline in waves, a picture drifting, light flowing,
// parts swaying, footprints walking, gauges spinning, colours cycling)
// plays as a loop of lit frames, each blended into the next. On an edge
// panel it faces into the screen, fits the panel's thickness and fades out
// where the panel ends; a Plasma-held one is made thicker for a decoration
// that rises past its band (thicknessWanted).
Item {
    id: root
    objectName: "panel-decoration"

    // The decoration's id; empty draws nothing.
    property string decoration: ""
    // The viewer's colours (DecorationScene.scene's choices).
    property var choices: ({})
    // Its animations (on by default), and how fast they run.
    property bool animated: true
    property real motionSpeed: 1
    property string layout: "horizontal"
    property var geometry: ({
        width: 0,
        height: 0,
        iconSize: 40,
        padding: 0,
        radius: 40,
        layout: "horizontal"
    })
    property real layoutAngle: 0
    // A turning free panel is drawn at its resting angle and the drawing
    // turned as a whole, as the flat surface is (PanelProcedural2D).
    property real restingAngle: layoutAngle
    readonly property bool turnsAsDrawn:
        Boolean(geometry && geometry.rotationEnvelope === true)
    readonly property real drawnAngle: turnsAsDrawn ? restingAngle : layoutAngle
    readonly property real drawingTurn: turnsAsDrawn ? layoutAngle - restingAngle : 0
    property int polygonSides: 6
    // The icons' centres at rest, at the resting angle, in this item's
    // pixels: arches stand over them, a band is cut between them.
    property var iconCentres: []
    // The screen edge an edge panel stands on ("bottom", "top", "left",
    // "right"); empty for a free panel.
    property string edge: ""
    // In an Arch Dock bar, the bar's own window in this item's pixels
    // ({x, y, width, height}), or null. Along a bar the band runs down the
    // bar's middle from one end of the bar to the other and stays inside
    // it: its own ends land on the bar's ends, and it is as deep as the bar
    // but for a little room at its sides, as the flat band keeps. `toEdge`:
    // how far from the bar's middle towards the screen's edge its line runs
    // (DecorationReach.barFit). `holds`: what stands along it, in its order.
    property var barWindow: null
    readonly property bool inBar: barWindow !== null && barWindow !== undefined
        && Number(barWindow.width) > 0 && Number(barWindow.height) > 0
    readonly property real barMargin: DecorationReach.barMargin
    // On a Plasma-held edge panel, how thick the panel is across its edge;
    // this item is deeper (room for magnification) and centred across it,
    // and the band fits inside the panel. 0: the item's own thickness.
    property real panelThickness: 0
    // How thick that panel was set to be, where a decoration has made it
    // thicker since; 0: as thick as it is.
    property real setThickness: 0
    property real panelOpacity: 0.9
    property var motionTracks: null
    property bool reducedMotion: false
    property bool sceneConcealed: false
    // How much of its blades of light is out of their hilt, 0 to 1
    // (PanelScene.bladesOut), and where they are in this item's pixels.
    property real bladesOut: 1
    // A bar's buttons on it: how they move under the pointer, which one that is
    // on and which is pressed (ButtonPictures).
    property var buttonMotion: null
    property int buttonPointed: -1
    property int buttonPressed: -1
    // The buttons that come out of one of those (HiltButtons2D, null for none),
    // `buttonOpened`: the scroll over it, a picture after the buttons', is drawn
    // growing with them while they are out.
    property var buttonsOut: null
    property int buttonOpened: -1
    readonly property var openedPlace: buttonsOut && buttonsOut.ready && buttonsOut.out > 0 && decorationBaker.buttons
        ? decorationBaker.buttons.pieces[buttonOpened] || null : null
    readonly property point openedAt: openedPlace ? Qt.point(openedPlace.x - decorationBaker.bounds.x, openedPlace.y - decorationBaker.bounds.y)
                                                  : Qt.point(0, 0)
    readonly property bool scrollGrows: openedPlace !== null && Boolean(buttonsOut.scroll)
    readonly property var blades: hiltSlide === 0 ? decorationBaker.blades : decorationBaker.blades.map(function(blade) {
        return Object.assign({}, blade, { x: blade.x + hiltSlide * Math.abs(blade.dx), y: blade.y + hiltSlide * Math.abs(blade.dy),
                                          length: Math.max(0, blade.length - hiltSlide * (blade.dx + blade.dy)) })
    })

    readonly property var entry: decoration.length ? DecorationCatalogue.decoration(decoration) : null
    readonly property bool rendererReady: width > 0 && height > 0 && decorationBaker.frames > 0
    readonly property string errorReason: decorationBaker.error
    // A segmented edge panel says where its line runs
    // (PanelScene.segmentedDecorationLine); every other panel's runs along
    // its own path.
    readonly property var surfacePath: geometry && geometry.decorationLine
        ? straightPath(geometry.decorationLine.from, geometry.decorationLine.to)
        : withLength(LayoutEngine.surface(layout, geometry, drawnAngle, polygonSides))
    // A straight row holding one icon has no length, and a band along it no
    // way to run: it is taken a pixel long, in the direction the row grows.
    function withLength(path) {
        const points = path.points
        let length = 0
        for (let index = 1; index < points.length && length < 1; ++index)
            length += Math.hypot(points[index].x - points[index - 1].x, points[index].y - points[index - 1].y)
        if (path.closed || length >= 1) return path
        const first = points[0], last = points[points.length - 1]
        const way = LayoutEngine.entryGeometry(layout, 0, 1, geometry, drawnAngle, polygonSides).tangentAngle
            * Math.PI / 180
        const x = (first.x + last.x) / 2, y = (first.y + last.y) / 2
        const halfX = Math.cos(way) / 2, halfY = Math.sin(way) / 2
        return straightPath({ x: x - halfX, y: y - halfY }, { x: x + halfX, y: y + halfY })
    }
    // A straight line, sampled as LayoutEngine.surface samples a row.
    function straightPath(from, to) {
        const points = []
        for (let index = 0; index < 72; ++index) {
            const t = index / 71
            points.push({ x: from.x + (to.x - from.x) * t, y: from.y + (to.y - from.y) * t })
        }
        return { points: points, closed: false }
    }
    readonly property real iconSize: Number(geometry.iconSize || 40)
    // The band is as wide as the decorations were designed round an icon: in a
    // bar round one as large as was set (`bandIcon`), whatever fits in it.
    readonly property real halfWidth: Math.max(6, Number(geometry.bandIcon || iconSize) / 1.7)
    // Into the screen, from an edge panel.
    readonly property var outward: {
        if (edge === "bottom") return ({ x: 0, y: -1 })
        if (edge === "top") return ({ x: 0, y: 1 })
        if (edge === "left") return ({ x: 1, y: 0 })
        if (edge === "right") return ({ x: -1, y: 0 })
        return null
    }
    // The bar's middle line, from its start to its end (down a side bar),
    // the same little room in from its ends as from its sides.
    readonly property var barLine: {
        if (!inBar) return []
        const w = barWindow, m = barMargin
        const down = outward ? outward.x !== 0 : Number(w.height) > Number(w.width)
        const points = [], aside = Number(w.toEdge) || 0
        const x = w.x + w.width / 2 - (outward ? outward.x * aside : 0)
        const y = w.y + w.height / 2 - (outward ? outward.y * aside : 0)
        for (let index = 0; index < 72; ++index) {
            const t = index / 71
            points.push(down ? ({ x: x, y: w.y + m + t * Math.max(1, w.height - 2 * m) })
                             : ({ x: w.x + m + t * Math.max(1, w.width - 2 * m), y: y }))
        }
        return points
    }
    // Where a hilt stands along the line when that is not its middle (-1).
    property real barHiltAt: -1
    readonly property real hiltAlong: {
        if (inBar) return barHiltAt >= 0 ? Math.max(0, barHiltAt - barMargin) : -1
        const line = geometry ? geometry.decorationLine : null
        return line ? line.hiltAt : DecorationScene.hiltAmongIcons(plainPath, iconCentres, Number(geometry.hiltBefore))
    }
    // While the viewer slides the hilt by hand its picture goes with it, the
    // blades growing and shrinking (DecorationLayer.hiltSlide); the decoration
    // is made anew where it is let go. Any other look is made anew on the way,
    // as often as one is ready (one asked for before that would take its place,
    // and none would ever be), and the buttons in its middle go with the
    // pointer meanwhile (`buttonSlide`).
    property bool hiltHeld: false
    property bool hiltSlid: false
    property real hiltMadeAlong: -1
    property var placesMade: []
    readonly property var placesNow: DecorationScene.slotsOnPath(plainPath, iconCentres)
    function followHilt() {
        if (!hiltHeld) {
            hiltMadeAlong = hiltAlong
            placesMade = placesNow
        } else if (decorationBaker.blades.length === 0 && !hiltFollows.running) {
            hiltFollows.start()
        }
    }
    onHiltAlongChanged: followHilt()
    onPlacesNowChanged: followHilt()
    onHiltHeldChanged: {
        if (hiltHeld) hiltSlid = true
        else followHilt()
    }
    Timer {
        id: hiltFollows
        interval: 140
        onTriggered: {
            if (root.hiltHeld && decorationBaker.busy) {
                restart()
                return
            }
            root.hiltMadeAlong = root.hiltAlong
            root.placesMade = root.placesNow
        }
    }
    // A free panel's has no blades to draw longer and shorter (`outward`): it
    // is made anew for each gap the hilt comes to.
    readonly property real pathMiddle: hiltHeld && outward !== null ? hiltMadeAlong : hiltAlong
    readonly property var plainPath: ({
        points: inBar ? barLine : surfacePath.points,
        closed: !inBar && surfacePath.closed === true,
        outward: outward,
        // The band's own ends at the path's ends (a bar's), not past them.
        within: inBar
    })
    readonly property var decorationPath: pathMiddle >= 0 ? Object.assign({ middleAt: pathMiddle }, plainPath) : plainPath
    readonly property var iconPlaces: hiltHeld && outward !== null && decorationBaker.blades.length === 0 ? placesMade : placesNow
    // How far from where it was made the hilt is drawn, along the panel, until
    // it is made there.
    readonly property real hiltSlide: {
        const made = decorationBaker.blades, points = plainPath.points
        if (made.length !== 2 || points.length < 2) return 0
        const down = Math.abs(made[0].dy) > Math.abs(made[0].dx)
        const start = down ? points[0].y : points[0].x
        const wanted = hiltAlong >= 0 ? hiltAlong : DecorationScene.pathLength(points) / 2
        const away = start + wanted - (down ? made[0].y + made[1].y : made[0].x + made[1].x) / 2
        return Math.abs(away) < 0.75 ? 0 : away
    }
    // The same for the buttons in the middle of any other look on a bar, from
    // when they are taken hold of until they are drawn where they were let go.
    readonly property real buttonSlide: {
        const made = decorationBaker.buttons ? decorationBaker.buttons.pieces : [], points = plainPath.points
        if (!hiltSlid || !inBar || decorationBaker.blades.length > 0 || hiltAlong < 0 || made.length === 0
                || made.some(function(piece) { return piece.at !== "middle" })) return hiltSlide
        const along = made.map(function(piece) { return runsDown ? piece.y : piece.x })
        const away = (runsDown ? points[0].y : points[0].x) + hiltAlong - (Math.min.apply(null, along) + Math.max.apply(null, along)) / 2
        return Math.abs(away) < 0.75 ? 0 : away
    }
    // Where it lies, for the pointer to take hold of it
    // (DecorationScene.hiltOnPath), turned as the drawing is.
    readonly property var hilt: {
        const lies = rendererReady && !inBar && entry && entry.hilt && !DecorationScene.wornOn(entry, layout)
            ? DecorationScene.hiltOnPath(DecorationScene.hiltAsAsked(entry, choices),
                  Object.assign({}, plainPath, hiltAlong >= 0 ? { middleAt: hiltAlong } : ({})),
                  decorationBaker.drawnHalfWidth > 0 ? decorationBaker.drawnHalfWidth : halfWidth, pathEnds) : null
        if (!lies || drawingTurn === 0) return lies
        const way = drawingTurn * Math.PI / 180, c = Math.cos(way), s = Math.sin(way)
        const turned = function(point) {
            const x = point.x - width / 2, y = point.y - height / 2
            return ({ x: width / 2 + x * c - y * s, y: height / 2 + x * s + y * c })
        }
        return ({ from: turned(lies.from), to: turned(lies.to), across: lies.across,
                  first: turned(lies.first), last: turned(lies.last) })
    }
    // The band runs on past the end icons as it was designed round them;
    // along a bar it already runs from end to end.
    readonly property real pathEnds: inBar ? 0 : 2.5

    // ---- A Plasma-held panel's thickness --------------------------------
    // The decoration the reach below was measured on.
    property string madeDecoration: ""
    readonly property bool inPlasmaPanel: outward !== null && !inBar && panelThickness > 0
    // Its band as wide as the thickness set holds it, as on every decorated
    // panel, and how far the decoration then reaches toward the screen's
    // middle and toward its edge: no less than the band itself, on which the
    // icons stand.
    readonly property real setBand: Math.min(halfWidth,
        Math.max(1, (setThickness > 0 ? setThickness : panelThickness) / 2 - barMargin))
    readonly property real risesOut: setBand * Math.max(1, decorationBaker.designedOut)
    readonly property real risesIn: setBand * Math.max(1, decorationBaker.designedIn)
    // How thick the panel has to be to hold the decoration whole at that
    // width: a launcher seat, spires or a crown rise past the band. One that
    // needs less than a tenth more than the thickness set asks for nothing
    // and is drawn that little smaller. 0: nothing asked; -1: not known yet.
    readonly property real thicknessWanted: {
        if (!inPlasmaPanel || !entry || decorationBaker.error.length > 0) return 0
        if (madeDecoration !== decoration) return -1
        return DecorationScene.edgeThickness(risesOut, risesIn, barMargin, setThickness > 0 ? setThickness : panelThickness)
    }
    // How far the row stands from the panel's middle toward the screen's
    // edge, so that a decoration rising farther one way has the room there.
    readonly property real rowShift: inPlasmaPanel && madeDecoration === decoration
        ? DecorationScene.edgeRowShift(risesOut, risesIn, barMargin, panelThickness) : 0
    // The same along this item's axis across the panel.
    readonly property real rowShiftAcross: outward ? (outward.x + outward.y < 0 ? rowShift : -rowShift) : 0
    // An edge panel's room across its band, either side of its path, and
    // the window the panel is seen through.
    // Across the panel, where its window starts and ends: a bar's own
    // window, a Plasma-held panel's thickness (this item's middle standing
    // rowShift from its own), or the whole item.
    readonly property bool runsDown: outward ? outward.x !== 0 : false
    readonly property real ownAcross: runsDown ? width : height
    readonly property real windowNear: inBar ? Number(runsDown ? barWindow.x : barWindow.y)
        : panelThickness > 0 ? (ownAcross - panelThickness) / 2 - rowShiftAcross : 0
    readonly property real windowFar: inBar ? windowNear + Number(runsDown ? barWindow.width : barWindow.height)
        : panelThickness > 0 ? windowNear + panelThickness : ownAcross
    readonly property var fitRoom: {
        const first = decorationPath.points.length ? decorationPath.points[0] : null
        if (!outward || !first) return undefined
        // Clear of the fade at the window's edge; inside a panel's own
        // window (a bar's, or a Plasma-held panel's thickness), as close to
        // its sides as the flat band keeps.
        const margin = inBar || panelThickness > 0 ? barMargin : Math.ceil(halfWidth * 0.35) + 1
        if (outward.y < 0) return ({ out: first.y - windowNear - margin, in: windowFar - first.y - margin })
        if (outward.y > 0) return ({ out: windowFar - first.y - margin, in: first.y - windowNear - margin })
        if (outward.x > 0) return ({ out: windowFar - first.x - margin, in: first.x - windowNear - margin })
        return ({ out: first.x - windowNear - margin, in: windowFar - first.x - margin })
    }
    // How far past the bar into the screen its buttons are drawn: a tree's
    // hang on their shoots.
    readonly property real buttonsPast: inBar && outward && fitRoom && entry
        ? Math.ceil(DecorationScene.buttonsPastBar(entry, choices, outward, fitRoom.out / halfWidth) * halfWidth) : 0
    // A bar's own window, its halo and shadow fading out at its edges; an
    // edge panel's runs on along the panel, which is made longer for the
    // decoration's ends.
    readonly property var panelWindow: {
        if (!outward) return undefined
        if (inBar) {
            const past = buttonsPast, aside = Math.abs(outward.x) * past, over = Math.abs(outward.y) * past
            return ({ x: Number(barWindow.x) - (outward.x < 0 ? past : 0), y: Number(barWindow.y) - (outward.y < 0 ? past : 0),
                      width: Number(barWindow.width) + aside, height: Number(barWindow.height) + over, fade: barMargin * 0.75 })
        }
        const far = 100000
        const fade = panelThickness > 0 ? barMargin * 0.75 : halfWidth * 0.35
        return outward.y !== 0
            ? ({ x: -far, y: windowNear, width: width + 2 * far, height: windowFar - windowNear, fade: fade })
            : ({ x: windowNear, y: -far, width: windowFar - windowNear, height: height + 2 * far, fade: fade })
    }
    // How far the decoration reaches out of the panel's box on each side
    // (the scene's effect margins make room for it).
    // The box it was last made for. Its reach is how far what it draws goes
    // past that box: measured against a box it has not been made for yet, it
    // was not true, and a panel sized by it (a panel set to a length) chased
    // itself.
    property real madeWidth: 0
    property real madeHeight: 0
    Connections {
        target: decorationBaker
        function onBaked() {
            if (!root.hiltHeld) root.hiltSlid = false
            root.madeWidth = root.width
            root.madeHeight = root.height
            root.madeDecoration = root.decoration
        }
    }
    readonly property var reach: decorationBaker.bounds.width > 0 && madeWidth > 0 ? ({
        left: Math.max(0, Math.ceil(-decorationBaker.bounds.x)),
        top: Math.max(0, Math.ceil(-decorationBaker.bounds.y)),
        right: Math.max(0, Math.ceil(decorationBaker.bounds.x + decorationBaker.bounds.width
                                     - madeWidth)),
        bottom: Math.max(0, Math.ceil(decorationBaker.bounds.y + decorationBaker.bounds.height
                                      - madeHeight))
    }) : ({ left: 0, top: 0, right: 0, bottom: 0 })
    // Where the decoration's launcher seat is, in this item's pixels, or
    // null.
    readonly property var launcherSeat: decorationBaker.launcher
    // Where a bar's application launcher and power button are drawn on it, in
    // this item's pixels (DecorationScene.buttonPlaces), or null.
    readonly property var buttons: decorationBaker.buttons || null
    // How far from their middles the bar reaches into the screen: what grows
    // out of it is cut at the bar's side, where another window goes on with it.
    readonly property real buttonsToEdge: {
        const at = inBar && outward && buttons && buttons.pieces.length ? buttons.pieces[0] : null
        if (!at) return 0
        const side = barWindow.near !== undefined ? Number(barWindow.near) : windowNear
        const near = side - buttonsPast, far = side + windowFar - windowNear + buttonsPast
        return outward.y < 0 ? at.y - near : outward.y > 0 ? far - at.y : outward.x < 0 ? at.x - near : far - at.x
    }
    // Its round lights (lenses), each brightening while the pointer is over
    // it.
    readonly property var lightSpots: decorationBaker.lightSpots
    // A light's colour (a "#rrggbb" name) at an opacity, and the same
    // colour a share of the way to white.
    function tinted(colour, alpha) {
        const c = Qt.color(String(colour || "#ff3b1f"))
        return Qt.rgba(c.r, c.g, c.b, alpha)
    }
    function lighter(colour, share, alpha) {
        const c = Qt.color(String(colour || "#ff3b1f"))
        return Qt.rgba(c.r + (1 - c.r) * share, c.g + (1 - c.g) * share, c.b + (1 - c.b) * share, alpha)
    }

    property alias baker: decorationBaker

    width: Number(geometry.width || 0)
    height: Number(geometry.height || 0)

    DecorationBaker {
        id: decorationBaker
        directory: Qt.resolvedUrl("..")
        decoration: root.entry ? root.decoration : ""
        decorationData: DecorationScene.wornOn(root.entry, root.layout)
        path: root.decorationPath
        halfWidth: root.halfWidth
        iconPlaces: root.iconPlaces
        choices: root.choices
        animated: root.animated && !root.reducedMotion
        ends: root.pathEnds
        fit: root.fitRoom
        holds: root.inBar ? String(root.barWindow.holds || "") : ""
        clip: root.panelWindow
        scale: root.Window.window ? root.Window.window.devicePixelRatio : Screen.devicePixelRatio
        finer: true
    }

    // ---- Animation ----------------------------------------------------
    // The kinds of light animation (the rest move the decoration and are
    // in its frames).
    readonly property var lightAnimations: DecorationScene.lightAnimations(entry)
    readonly property bool looping: decorationBaker.frameCount > 1 && decorationBaker.frames === decorationBaker.frameCount
        && decorationBaker.loop > 0
    // Whether they reach a light: one in its pictures, or on the stands that
    // wear a piece of it and follow its levels. With none its clock rests.
    readonly property bool lightsAnimated: rendererReady && lightAnimations.length > 0
        && (DecorationScene.lightsReached(lightAnimations, decorationBaker.buttonPictures.reduce(function(all, button) {
                return all.concat(button.lights) }, decorationBaker.layers))
            || DecorationScene.standsLit(entry, choices, false))
    readonly property bool playing: animated && !reducedMotion && !sceneConcealed && visible
        && panelOpacity > 0 && motionOpacity > 0 && rendererReady && (looping || lightsAnimated)
        // A blade drawn back into its hilt shows no light.
        && (blades.length === 0 || bladesOut > 0)
    property bool holdingClock: false
    function holdClock(wanted) {
        if (wanted === holdingClock)
            return
        holdingClock = wanted
        if (wanted)
            HologramClock.hold()
        else
            HologramClock.release()
    }
    // The decoration's own running clock, in seconds. It moves on the
    // holograms' one clock (HologramClock), so a panel with holograms and a
    // moving decoration redraws once for all of them: each step of that
    // clock, times the decoration's speed. A new speed changes only the
    // pace; the shared clock starting again (every half hour, after a pause,
    // or when the computer's clock is set) is no step. Kept while paused.
    property real clock: 0
    property real sharedAt: 0
    property bool sharedKnown: false
    Connections {
        target: HologramClock
        enabled: root.playing
        function onTimeChanged() {
            const time = HologramClock.time
            const step = root.sharedKnown ? time - root.sharedAt : 0
            root.sharedAt = time
            root.sharedKnown = true
            if (step > 0 && step < 1)
                root.clock += step * Math.max(0.1, Math.min(3, root.motionSpeed))
        }
    }
    function follow(wanted) {
        sharedKnown = false
        holdClock(wanted)
        sharedAt = HologramClock.time
        sharedKnown = wanted
    }
    onPlayingChanged: follow(playing)
    Component.onCompleted: follow(playing)
    Component.onDestruction: holdClock(false)
    readonly property real loopPosition: looping ? (clock / decorationBaker.loop % 1) * decorationBaker.frameCount : 0
    readonly property int frameA: looping ? Math.floor(loopPosition) % decorationBaker.frameCount : 0
    readonly property int frameB: looping ? (frameA + 1) % decorationBaker.frameCount : 0
    // A loop of many frames shows them one after another: they follow each
    // other as fast as the clock steps, and a line of light laid over the next
    // one's would be dimmer half way.
    readonly property bool stepped: looping && decorationBaker.frameCount / decorationBaker.loop * motionSpeed >= 12
    readonly property real blend: looping && !stepped ? loopPosition - Math.floor(loopPosition) : 0
    // Two layers show the two frames, the one always the even frame of them,
    // the other the odd one: each layer keeps what it has shown on the
    // graphics card, and so half the loop each. The body's next frame comes
    // in over the one before it, which stays whole under it; of the lights,
    // which add up, the one goes as the other comes.
    readonly property bool evenFirst: frameA % 2 === 0
    readonly property int evenFrame: evenFirst ? frameA : frameB
    readonly property int oddFrame: evenFirst ? frameB : frameA
    readonly property real evenShare: evenFirst ? 1 - blend : blend
    readonly property real oddShare: 1 - evenShare

    // How bright a group of lights is now (1 as lit).
    function lightLevel(group, time) {
        return DecorationScene.lightLevel(lightAnimations, group, time)
    }
    // How bright a group of its lights is drawn now: as its pulse has it
    // while it plays, fully lit while it does not (what stands wearing a
    // piece of it follow, as a 3D panel's decoration's level() is).
    function level(group) {
        return playing ? lightLevel(group, clock) : 1
    }
    // The light on the hilt comes up as the blades come out.
    function drawnLevel(group) {
        return level(group) * (blades.length ? Math.min(1, bladesOut * 8) : 1)
    }

    // The same for the lights of one of a bar's buttons, or of the scroll over
    // them (-1), as a still picture of it is drawn: a light that chases along
    // the panel is in the pictures of a loop, two of them laid over each other,
    // and so is the still one: how bright under and over.
    function ownLevels(index, group) {
        const pictures = decorationBaker.buttonPictures, own = pictures[index >= 0 || !buttons ? index : buttons.pieces.length]
        if (!looping || !own || own.flow === undefined) return [drawnLevel(group), 0]
        const at = (frame, share) => drawnLevel(group) * share * DecorationScene.chasing(own.flow, 2 * Math.PI * frame / decorationBaker.frameCount)
        return [at(evenFrame, evenShare), at(oddFrame, oddShare)]
    }

    // ---- The collapse track, as the flat surface follows it ------------
    readonly property var surfaceMotionTrack: {
        const source = motionTracks && typeof motionTracks === "object" ? motionTracks : null
        const track = source ? source["surface"] : null
        return track && typeof track === "object" ? track : null
    }
    function motionNumber(key, fallback) {
        const value = Number(surfaceMotionTrack && surfaceMotionTrack[key] !== undefined
                             ? surfaceMotionTrack[key] : fallback)
        return isFinite(value) ? value : fallback
    }
    readonly property real motionOpacity: Math.max(0, Math.min(1, motionNumber("opacity", 1)))
    // A collapse's clip, while it cuts into the panel's box; the open panel
    // reaches out as far as it is drawn.
    readonly property var motionClipRect: {
        const clip = surfaceMotionTrack && surfaceMotionTrack.clip
                && typeof surfaceMotionTrack.clip === "object" ? surfaceMotionTrack.clip : null
        if (!clip) return null
        const number = function(value, fallback) {
            const candidate = Number(value)
            return isFinite(candidate) ? candidate : fallback
        }
        const rect = Qt.rect(Math.max(0, number(clip.x, 0)), Math.max(0, number(clip.y, 0)),
                             Math.max(0, number(clip.width, width)), Math.max(0, number(clip.height, height)))
        const cuts = rect.width < width - 0.0001 || rect.height < height - 0.0001
            || rect.x > 0.0001 || rect.y > 0.0001
        return cuts ? rect : null
    }

    Item {
        id: clipper
        // A collapse clips the decoration to what is left of the panel;
        // otherwise it reaches out as far as it is drawn.
        x: root.motionClipRect ? root.motionClipRect.x : -root.reach.left
        y: root.motionClipRect ? root.motionClipRect.y : -root.reach.top
        width: root.motionClipRect ? root.motionClipRect.width : root.width + root.reach.left + root.reach.right
        height: root.motionClipRect ? root.motionClipRect.height : root.height + root.reach.top + root.reach.bottom
        clip: root.motionClipRect !== null

        Item {
            id: drawing
            objectName: "panel-decoration-drawing"
            x: -clipper.x
            y: -clipper.y
            width: root.width
            height: root.height
            opacity: Math.max(0, Math.min(1, root.panelOpacity)) * root.motionOpacity
            rotation: root.drawingTurn
            transform: [
                Scale {
                    origin.x: drawing.width / 2
                    origin.y: drawing.height / 2
                    xScale: Math.max(0, root.motionNumber("scaleX", 1))
                    yScale: Math.max(0, root.motionNumber("scaleY", 1))
                },
                Translate {
                    x: root.motionNumber("offsetX", 0)
                    y: root.motionNumber("offsetY", 0)
                }
            ]

            Item {
                id: pictures
                objectName: "panel-decoration-pictures"
                x: decorationBaker.bounds.x
                y: decorationBaker.bounds.y
                width: decorationBaker.bounds.width
                height: decorationBaker.bounds.height
                // Seen through as the one thing it is: not the panel through
                // the buttons on it.
                layer.enabled: drawing.opacity < 1 && decorationBaker.buttonPictures.length > 0
                layer.smooth: true

                Item {
                    anchors.fill: parent
                    DecorationLayer {
                        objectName: "panel-decoration-base"
                        anchors.fill: parent
                        baker: decorationBaker
                        picture: "base"
                        bladesOut: root.bladesOut
                        hiltSlide: root.hiltSlide
                        frame: root.evenFrame
                        opacity: root.evenFirst ? 1 : root.evenShare
                        z: root.evenFirst ? 0 : 1
                    }
                    DecorationLayer {
                        objectName: "panel-decoration-base-odd"
                        anchors.fill: parent
                        baker: decorationBaker
                        picture: "base"
                        bladesOut: root.bladesOut
                        hiltSlide: root.hiltSlide
                        frame: root.oddFrame
                        visible: root.looping
                        opacity: root.evenFirst ? root.oddShare : 1
                        z: root.evenFirst ? 1 : 0
                    }
                }
                Repeater {
                    model: decorationBaker.layers
                    delegate: Item {
                        id: lightLayer
                        required property string modelData
                        readonly property real level: root.drawnLevel(modelData)
                        anchors.fill: parent
                        DecorationLayer {
                            objectName: "panel-decoration-" + lightLayer.modelData
                            anchors.fill: parent
                            baker: decorationBaker
                            picture: lightLayer.modelData
                            bladesOut: root.bladesOut
                            hiltSlide: root.hiltSlide
                            frame: root.evenFrame
                            opacity: lightLayer.level * (root.looping ? root.evenShare : 1)
                        }
                        DecorationLayer {
                            anchors.fill: parent
                            baker: decorationBaker
                            picture: lightLayer.modelData
                            bladesOut: root.bladesOut
                            hiltSlide: root.hiltSlide
                            frame: root.oddFrame
                            visible: root.looping
                            opacity: lightLayer.level * root.oddShare
                        }
                    }
                }
                // The scroll over a bar's buttons.
                ButtonPictures {
                    objectName: "panel-decoration-scroll"
                    anchors.fill: parent
                    // (A blade's hilt has none: its pictures are all buttons.)
                    first: decorationBaker.buttons ? decorationBaker.buttons.pieces.length : 0
                    count: decorationBaker.buttons ? Math.max(0, decorationBaker.buttonPictures.length - first) : 0
                    baker: decorationBaker
                    visible: !root.scrollGrows
                    level: root.drawnLevel
                    frames: buttonPictures.frames
                }
                GrowingScroll {
                    anchors.fill: parent
                    buttons: root.scrollGrows ? root.buttonsOut : null
                    origin: root.openedAt
                    to: root.buttonsOut ? root.buttonsOut.barEdge : 0
                    levels: group => root.ownLevels(-1, group)
                }
                // What joins those that come out of one of them to it.
                ButtonNecks {
                    objectName: "panel-decoration-necks"
                    buttons: root.openedPlace && root.buttonsOut.necksUnder ? root.buttonsOut : null
                    origin: root.buttonsOut ? Qt.point(root.openedAt.x + root.buttonsOut.way.x * root.buttonsOut.rimmed,
                                                       root.openedAt.y + root.buttonsOut.way.y * root.buttonsOut.rimmed) : root.openedAt
                    to: root.buttonsOut ? root.buttonsOut.necksFrom : 0
                }
                // A bar's buttons, on the hilt while that is slid.
                ButtonPictures {
                    id: buttonPictures
                    objectName: "panel-decoration-buttons"
                    count: decorationBaker.buttons ? decorationBaker.buttons.pieces.length : decorationBaker.buttonPictures.length
                    x: root.runsDown ? 0 : root.buttonSlide
                    y: root.runsDown ? root.buttonSlide : 0
                    width: parent.width
                    height: parent.height
                    baker: decorationBaker
                    motion: root.reducedMotion ? null : root.buttonMotion
                    pointed: root.buttonPointed
                    pressed: root.buttonPressed
                    size: !decorationBaker.buttons ? (root.entry && root.entry.hilt && root.entry.hilt.launcher
                            ? Number(root.entry.hilt.launcher.size) * decorationBaker.drawnHalfWidth : 0)
                        : decorationBaker.buttons.pieces.length ? Number(decorationBaker.buttons.pieces[0].size) : 0
                    sizes: decorationBaker.buttons ? decorationBaker.buttons.pieces.map(function(piece) { return Number(piece.size) }) : []
                    room: root.panelWindow ? Qt.rect(root.panelWindow.x, root.panelWindow.y, root.panelWindow.width, root.panelWindow.height)
                                           : Qt.rect(-100000, -100000, 200000, 200000)
                    way: root.outward || ({ x: 0, y: -1 })
                    lightColour: DecorationScene.recolourLight(root.entry && root.entry.contour && root.entry.contour.colours
                        && root.entry.contour.colours.light || "#ffffff", root.choices ? root.choices.light : "")
                    level: root.drawnLevel
                    frames: root.looping ? ({ even: root.evenFrame, odd: root.oddFrame, evenFirst: root.evenFirst, evenShare: root.evenShare }) : null
                }
                // Under the pointer a round light lights up: a glow of its
                // own colour swells over it, brightest at its middle and
                // fading out round it, and fades back as the pointer leaves.
                // The pointer is only watched here, never taken from the
                // icons.
                HoverHandler {
                    id: pointerWatch
                    objectName: "panel-decoration-hover"
                }
                Repeater {
                    model: root.lightSpots
                    delegate: Item {
                        id: spotLight
                        required property var modelData
                        required property int index
                        objectName: "panel-decoration-light-spot-" + index
                        readonly property real radius: Math.max(1, Number(modelData.radius) || 0)
                        readonly property real reach: radius * 2.3
                        readonly property bool hovered: pointerWatch.hovered
                            && Math.hypot(pointerWatch.point.position.x + pictures.x - Number(modelData.x),
                                          pointerWatch.point.position.y + pictures.y - Number(modelData.y)) <= radius * 1.3
                        x: Number(modelData.x) - pictures.x - reach
                        y: Number(modelData.y) - pictures.y - reach
                        width: 2 * reach
                        height: 2 * reach
                        opacity: hovered ? 1 : 0
                        scale: hovered ? 1.06 : 0.9
                        visible: opacity > 0.01
                        Behavior on opacity {
                            enabled: !root.reducedMotion
                            NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
                        }
                        Behavior on scale {
                            enabled: !root.reducedMotion
                            NumberAnimation { duration: 240; easing.type: Easing.OutBack }
                        }
                        Shape {
                            anchors.fill: parent
                            ShapePath {
                                strokeColor: "transparent"
                                fillGradient: RadialGradient {
                                    centerX: spotLight.reach
                                    centerY: spotLight.reach
                                    centerRadius: spotLight.reach
                                    focalX: spotLight.reach
                                    focalY: spotLight.reach
                                    // The lens lit a brighter red from its
                                    // middle, a soft glow round it.
                                    GradientStop { position: 0; color: root.lighter(spotLight.modelData.colour, 0.4, 0.85) }
                                    GradientStop { position: 0.3; color: root.tinted(spotLight.modelData.colour, 0.6) }
                                    GradientStop { position: 0.6; color: root.tinted(spotLight.modelData.colour, 0.18) }
                                    GradientStop { position: 1; color: root.tinted(spotLight.modelData.colour, 0) }
                                }
                                PathAngleArc {
                                    centerX: spotLight.reach
                                    centerY: spotLight.reach
                                    radiusX: spotLight.reach
                                    radiusY: spotLight.reach
                                    startAngle: 0
                                    sweepAngle: 360
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
