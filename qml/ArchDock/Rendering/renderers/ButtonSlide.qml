import QtQuick
import QtQuick.Shapes
import ArchDock.Rendering 1.0

// What is seen while a panel's launcher and power button, or a blade's hilt,
// slide along it, in the way chosen for the look (ButtonSlides.js): where each
// of them is and how it stands there, how the panel gives way under them, and
// the light and the marks they leave. It is there only while something moves,
// and says when all has come to rest (`rested`). It covers what they stand on;
// all places are in its pixels, along the panel and across it.
Item {
    id: root

    // ButtonSlides.slideOf.
    property var slide: null
    // Where they are at home, and how far on their way from there:
    // { homes: [{ along, across, size, to }], share }, `to` where each comes to
    // at the panel's other end; without it they stand in the panel's middle and
    // were slid `slid` pixels from there.
    property var course: ({ homes: [], share: 0 })
    property real slid: 0
    property bool held: false
    // The panel runs down the screen; which way the screen is from it.
    property bool down: false
    property var outward: ({ x: 0, y: -1 })
    // The panel's line across, half as wide as its band is, how far the look
    // reaches from the line and how far it may, to either side.
    property real line: 0
    property real half: 24
    property real reach: half
    property var room: ({ out: 100000, in: 100000 })
    // Where the panel starts and ends, along it.
    property real first: 0
    property real last: 0
    // A hull that grows into its heads (PanelButtons.hullAtRest).
    property var hull: null
    // A single blade of light with its hilt: { mouth, facing, tip, hilt, grip, share },
    // `share` where the hilt is, 0 at the panel's start and 1 at its end.
    property var blade: null
    // What the marks fly over: over the buttons, not under them.
    property Item over: root

    signal rested()

    // How they are now: { along, across, radius } each, and how much they are
    // on their way, 0 at home and 1 well out on it.
    property var places: []
    property real lively: 0
    // A single blade with its hilt as they are now (ButtonSlides.bladeOn); null
    // for anything else. How far it has turned round, 0 to 1, for the panel's
    // end (-1: not known yet), and whether what stands on its light stands as
    // for that end by now: from half way round on, its light being in then, and
    // with light on both sides once it is there.
    property var bladeNow: null
    property real turned: -1
    property bool rowTurned: false
    // The panel's picture bent under them (DecorationLayer.bend, in so many rows).
    property var bend: []
    readonly property int bendRows: blade ? 3 : hull && hull.crest && course.homes.length && course.homes[0].to !== undefined ? 7 : 5
    property var stands: []
    function standing(index) { return blade ? onHilt(index) : stands[index] || still }

    readonly property var still: ({ x: 0, y: 0, scale: 1, turn: 0, opacity: 1, wide: 1, high: 1 })
    readonly property var way: slide || ({})
    readonly property var lights: way.lights || []
    readonly property color shine: way.light || "#ffffff"

    // ---- One step after the other ----------------------------------------
    property real time: 0
    property real speed: 0
    property real swift: 0
    property int heading: 1
    property real swung: 0
    property real swinging: 0
    property real stirred: 0
    property real quiet: 0
    property var before: []
    property var homesBefore: null
    property var settling: []
    property var trail: []

    FrameAnimation {
        running: true
        onTriggered: root.step(Math.min(0.05, frameTime))
    }
    // (A hull is bent once a frame, with what goes on it, however often the
    // pointer says how far they are.)
    onCourseChanged: if (!hull || blade || !homesBefore || !sameHomes(course.homes, homesBefore)) step(0)
    onSlidChanged: step(0)
    onBladeChanged: step(0)
    Component.onCompleted: step(0)

    function hash(n) { const v = Math.sin(n * 91.7 + 3.1) * 43758.5453; return v - Math.floor(v) }

    function sameHomes(homes, others) {
        return homes.length === others.length && homes.every((home, k) => Math.abs(home.along - others[k].along) <= 0.01
            && (home.to === others[k].to || Math.abs(home.to - others[k].to) <= 0.01))
    }

    function step(dt) {
        const homes = course.homes, share = course.share
        let turning = false
        if (blade) {
            // (Slid by hand it turns as the panel changes ends, by a setting half
            // way there.)
            const to = Math.abs(blade.share - blade.end) > 0.56 ? 1 - blade.end : blade.end
            if (turned < 0) rowTurned = to === 1
            turned = turned < 0 ? to : Math.max(0, Math.min(1, turned + Math.sign(to - turned) * Math.min(Math.abs(to - turned), dt / ButtonSlides.turnTime)))
            turning = turned !== to
            if (way.blade !== "along") rowTurned = turned >= 0.5
            else if (blade.share < 0.0005 || blade.share > 0.9995) rowTurned = blade.share > 0.5
            bladeNow = ButtonSlides.bladeOn(way, blade.share, blade.hilt, first, last, turned, rowTurned)
        } else if (bladeNow) {
            bladeNow = null
        }
        if (!homes.length) {
            quiet += dt
            if (quiet > 0.9) rested()
            return
        }
        const middle = homes[0].to === undefined
        // Side by side they go as one, and change places half way: the first of
        // them is the outermost at either end.
        const mean = homes.reduce((sum, home) => sum + home.along, 0) / homes.length
        const asOne = !middle && homes.every(home => (home.to > home.along) === (homes[0].to > homes[0].along))
        const over = asOne ? 1 - 2 * ButtonSlides.eased((share - 0.34) / 0.32) : 1 - 2 * share
        const raw = homes.map(home => middle ? home.along + slid
            : asOne ? mean + ((home.to + home.along) - 2 * mean) * share + (home.along - mean) * over : home.along + (home.to - home.along) * share)
        // Drawn anew for the panel's other end they may be a little off from
        // where they were just seen: they go there, they do not jump.
        // (The same homes are often told again: only others count.)
        if (homesBefore && homesBefore.length === homes.length && before.length === raw.length && !sameHomes(homes, homesBefore)) {
            settling = raw.map((at, k) => {
                const off = before[k] + (settling[k] || 0) - at
                return Math.abs(off) < homes[k].size ? off : 0
            })
            before = raw
        }
        homesBefore = homes
        if (dt > 0) {
            time += dt
            const now = before.length === raw.length ? (raw[0] - before[0]) / dt : 0, last = speed
            speed += (now - speed) * Math.min(1, dt * 16)
            swift = Math.min(1, Math.abs(speed) / (homes[0].size * 6))
            if (Math.abs(speed) > 6) heading = speed > 0 ? 1 : -1
            // What hangs is left behind, and swings on once they stand.
            swinging += (70 * (-heading * swift - swung) - 5 * swinging) * dt
            swung += swinging * dt
            const moving = held || Math.abs(speed) > 4 || Math.abs(speed - last) > 4
            stirred += ((moving ? 1 : 0) - stirred) * Math.min(1, dt * (moving ? 10 : 6))
            settling = settling.map(off => off * Math.exp(-dt / 0.07))
            leaveMarks(raw, dt)
            quiet = moving || turning || Math.abs(swung) > 0.02 || Math.abs(swinging) > 0.1 ? 0 : quiet + dt
            // (It may be gone after that.)
            if (quiet > 0.9) {
                rested()
                return
            }
        }
        if (dt > 0 || before.length !== raw.length) before = raw
        // (At home at either end there is nothing of it.)
        const travel = middle ? 0 : Math.abs(homes[0].to - homes[0].along)
        const out = middle ? stirred : ButtonSlides.eased(Math.min(share, 1 - share) * travel / (0.9 * homes[0].size)) * Math.max(stirred, held ? 1 : 0.6)
        lively = out
        const made = homes.map((home, k) => stood(home, k, raw[k] + (settling[k] || 0), share, out))
        // Two that pass each other: the one goes behind the other.
        if (made.length === 2 && !middle) {
            const apart = Math.abs(made[0].along - made[1].along) / (made[0].radius + made[1].radius)
            const passing = ButtonSlides.eased(1 - (apart - 0.1) / 0.9)
            made[0].stand.scale *= 1 - ButtonSlides.behind * passing
            made[0].stand.opacity *= 1 - 0.5 * passing
        }
        if (blade) made.forEach((each, k) => { each.along = homes[k].along + (down ? onHilt(k).y : onHilt(k).x) })
        places = made
        stands = made.map(each => each.stand)
        bend = bent(made, homes, share, out)
    }

    // One of them at `along`, out on its way as much as `out` says.
    function stood(home, k, along, share, out) {
        const own = way, radius = home.size / 2, middle = home.to === undefined
        const travel = middle ? 0 : home.to - home.along, gone = along - home.along
        let at = along, high = 0, scale = 1, turn = 0, opacity = 1, long = 1, thin = 1
        if (own.step > 0) {
            const unit = own.step * radius, f = Math.abs(gone) / unit
            at += (home.along + Math.sign(gone) * (Math.floor(f) + ButtonSlides.eased((f - Math.floor(f)) * 1.7)) * unit - along) * out
        }
        const done = Math.abs(travel) > 1 ? Math.max(0, Math.min(1, (at - home.along) / travel)) : 0
        if (own.hop) high += own.hop * radius * Math.abs(Math.sin(Math.PI * gone / (own.hopLong * radius))) * out
        if (own.rise) high += own.rise * radius * (middle ? swift * out : Math.sin(Math.PI * done))
        if (own.sway) {
            high += own.sway * radius * Math.sin(time * 5.2 + 2 * k) * out
            at += 0.6 * own.sway * radius * Math.sin(time * 3.3 + k) * out
        }
        if (own.shake) {
            const beat = Math.floor(time * 24) + 40 * k
            high += own.shake * radius * (2 * hash(beat) - 1) * out
            at += own.shake * radius * (2 * hash(beat + 0.5) - 1) * out
        }
        // A wheel on its way: upright where it starts and where it comes to.
        if (own.roll) turn += middle ? gone / radius * 57.3 * out
            : 360 * Math.max(1, Math.round(Math.abs(travel) / (2 * Math.PI * radius))) * done * Math.sign(travel)
        if (own.spins) turn += 360 * own.spins * done * Math.sign(travel)
        if (own.swing) turn += own.swing * swung
        if (own.lean) turn += own.lean * heading * swift * out
        if (own.small) scale *= 1 + (own.small - 1) * out
        if (own.flip) long *= Math.max(0.05, Math.abs(Math.cos(Math.PI * (middle ? gone / (own.flip * 2 * radius) * out : 3 * done))))
        if (own.blinks) thin *= 1 - 0.92 * Math.pow(Math.max(0, Math.sin(time * 8)), 6) * out
        if (own.fade !== undefined) {
            const least = Math.max(own.fade, held ? 0.4 : 0)
            opacity = 1 - (1 - least) * out * (own.fade > 0.15 ? hash(Math.floor(time * 18) + 9 * k) : 1)
        }
        // Nothing of it is cut off: what has no room to rise goes away from the
        // viewer instead, and is that much smaller.
        const own0 = (home.across - line) * (down ? outward.x : outward.y)
        if (own.hangs) high -= Math.max(0, own0 - radius * scale - 0.86 * half) * out
        const side = high < 0 ? "in" : "out"
        const free = Math.max(0, room[side] - (side === "out" ? own0 : -own0) - radius * scale)
        if (Math.abs(high) > free) {
            const less = Math.min(0.3, (Math.abs(high) - free) / (2 * radius))
            scale *= 1 - less
            high = Math.sign(high) * Math.min(Math.abs(high), free + less * radius)
        }
        const moved = at - home.along - (middle ? slid : 0)
        return { along: at, across: home.across + (down ? outward.x : outward.y) * high, radius: radius,
                 stand: { x: down ? outward.x * high : moved, y: down ? moved : outward.y * high, scale: scale, turn: turn, opacity: opacity,
                          wide: down ? thin : long, high: down ? long : thin } }
    }

    // The panel's picture under them.
    function bent(made, homes, share, out) {
        const state = { places: made.map(each => each.along), most: out, time: time, half: half, line: line, out: (down ? outward.x : outward.y) < 0 ? -1 : 1,
                        near: 0, far: down ? width : height, first: first, last: last, room: room, reach: reach }
        if (blade) {
            const passing = { from: Math.max(...homes.map(home => Math.abs(offMiddle(home)))), size: homes[0].size }
            return ButtonSlides.bladeBent(bladeNow, blade, blade.hilt, first, last, Object.assign(state, { first: Math.min(0, first), last: Math.max(down ? height : width, last), passing: passing }))
        }
        if (hull && homes[0].to !== undefined) {
            const travel = Math.abs(homes[0].to - homes[0].along)
            // (It is told from the bar's start.)
            const own = Object.assign({}, hull, { from: first + hull.from, to: first + hull.to, first: first + hull.first, last: first + hull.last })
            return share > 0 && share < 1 ? ButtonSlides.headsBent(way, own, Object.assign(state, { left: share * travel, missing: (1 - share) * travel })) : []
        }
        return way.body && out > 0.001 ? ButtonSlides.bandBent(way, state) : []
    }

    // How far one of them is from the middle of all that stand on a hilt.
    function offMiddle(home) { return (home.along - blade.mouth) * blade.facing + (blade.hilt + blade.grip) / 2 }
    // What stands on a single blade's hilt goes and turns round with it, round
    // itself all the time: a little smaller where they pass each other. On one
    // that is as a twin blade's meanwhile it is in the middle, and the one goes
    // behind the other.
    function onHilt(index) {
        const home = course.homes[index]
        if (!home || !bladeNow) return still
        const on = bladeNow
        const away = (home.along - blade.mouth) * blade.facing, behind = on.twin && index === 0 && course.homes.length > 1 ? ButtonSlides.eased(1 - Math.abs(on.turn)) : 0
        const at = on.twin ? on.middle + blade.grip * (on.parted - 0.5) + offMiddle(home) * on.turn : on.middle + (away + blade.hilt / 2) * on.facing
        const moved = at - home.along
        return { x: down ? 0 : moved, y: down ? moved : 0, scale: on.twin ? 1 - ButtonSlides.behind * behind : 0.4 + 0.6 * Math.abs(on.facing), turn: 0, opacity: 1 - 0.5 * behind, wide: 1, high: 1 }
    }

    // How far `place` is from where the panel's window ends, on its nearer side.
    function freeAt(across) {
        const out = (across - line) * (down ? outward.x : outward.y)
        return Math.min(room.out - out, room.in + out)
    }

    // ---- What they leave behind ------------------------------------------
    property int nextMark: 0
    readonly property int markCount: way.mark ? 26 : 0
    function leaveMarks(raw, dt) {
        if (!way.mark || before.length !== raw.length) return
        const left = trail.length === raw.length ? trail.slice() : raw.map(() => 0)
        raw.forEach((at, k) => {
            const radius = course.homes[k].size / 2
            left[k] += Math.abs(at - before[k]) * (lively > 0.02 ? 1 : 0)
            for (let n = 0; n < 3 && left[k] >= way.each * radius; ++n) {
                left[k] -= way.each * radius
                leaveOne(k, radius)
            }
            left[k] = Math.min(left[k], way.each * radius)
        })
        trail = left
    }
    function leaveOne(k, radius) {
        const mark = marks.itemAt(nextMark++ % Math.max(1, markCount)), place = places[k]
        if (!mark || !place) return
        const chance = () => 2 * Math.random() - 1, fall = way.fall || 0
        const along = place.along - heading * radius * (0.35 + 0.5 * Math.random()), across = place.across + 0.62 * radius * chance()
        const back = -heading * radius * (fall ? 0.35 : 0.9) + 0.4 * radius * chance()
        const x = down ? across : along, y = down ? along : across
        const dx = down ? 0.35 * radius * chance() : back, dy = down ? back : fall ? 0 : 0.25 * radius * chance()
        mark.fly({ k: k, x: x, y: y, dx: dx, dy: dy + fall * radius * (0.5 + 0.7 * Math.random()), falls: fall * radius * (fall > 0 ? 0.7 : 0.2),
                   size: 2 * way.large * radius * (0.7 + 0.6 * Math.random()), turn: 360 * Math.random(), turns: 200 * chance(),
                   away: radius * (1.05 + 0.4 * Math.random()), last: 520 + 380 * Math.random(), colour: way.tints[Math.floor(Math.random() * way.tints.length)] })
    }

    // A round soft light, as wide and high as the item is.
    component Glow: Item {
        id: glow
        property color colour: root.shine
        property real strength: 0.8
        // White-hot in its middle.
        property real hot: 0
        Shape {
            width: 100
            height: 100
            preferredRendererType: Shape.CurveRenderer
            transform: Scale { xScale: glow.width / 100; yScale: glow.height / 100 }
            ShapePath {
                strokeColor: "transparent"
                fillGradient: RadialGradient {
                    centerX: 50; centerY: 50; centerRadius: 50; focalX: 50; focalY: 50
                    GradientStop { position: 0; color: glow.toned(1, glow.hot) }
                    GradientStop { position: 0.3; color: glow.toned(0.55, glow.hot * 0.4) }
                    GradientStop { position: 0.65; color: glow.toned(0.16, 0) }
                    GradientStop { position: 1; color: glow.toned(0, 0) }
                }
                PathAngleArc { centerX: 50; centerY: 50; radiusX: 50; radiusY: 50; startAngle: 0; sweepAngle: 360 }
            }
        }
        function toned(share, white) {
            const c = colour
            return Qt.rgba(c.r + (1 - c.r) * white, c.g + (1 - c.g) * white, c.b + (1 - c.b) * white, share * strength)
        }
    }

    // The light round each of them; of a single blade, round either end of its
    // hilt as far as light comes out there.
    Repeater {
        model: !root.lights.length ? 0 : root.bladeNow ? 2 : root.course.homes.length
        Item {
            id: lit
            required property int index
            readonly property var place: root.bladeNow ? ({ along: root.bladeNow.middle + root.bladeNow.hilt * (index - 0.5), across: root.line, radius: 0.8 * root.half })
                : root.places[index] || ({ along: 0, across: 0, radius: 1 })
            readonly property real size: 2 * place.radius
            // The light has faded where the panel's window ends, and does not
            // run out over the panel's own ends.
            readonly property real free: Math.max(place.radius, root.freeAt(place.across))
            readonly property real behind: Math.max(0, root.heading > 0 ? place.along - root.first : root.last - place.along)
            function has(kind) { return root.lights.indexOf(kind) >= 0 }
            // Along the panel to the right, whichever way that runs.
            x: root.down ? place.across : place.along
            y: root.down ? place.along : place.across
            rotation: root.down ? 90 : 0
            opacity: root.lively * (root.bladeNow ? Math.min(1, 2 * (index ? 1 - root.bladeNow.parted : root.bladeNow.parted)) : 1)

            Glow {
                visible: lit.has("halo")
                width: lit.size * (1.95 + 0.12 * Math.sin(root.time * 7))
                height: Math.min(width, 2.1 * lit.free)
                x: -width / 2
                y: -height / 2
                strength: 0.75
            }
            // The tail of a comet.
            Repeater {
                model: lit.has("streak") ? 2 : 0
                Glow {
                    required property int index
                    width: Math.min(lit.size * (index ? 2.6 : 4.2) * (0.25 + 0.75 * root.swift), lit.behind / 0.8)
                    height: lit.size * (index ? 0.4 : 1.05)
                    x: -width / 2 - root.heading * width * 0.36
                    y: -height / 2
                    strength: (index ? 1 : 0.7) * Math.min(1, root.swift * 2.5)
                    hot: index ? 0.7 : 0
                }
            }
            Repeater {
                model: lit.has("rings") ? 3 : 0
                Rectangle {
                    required property int index
                    readonly property real gone: (root.time * 0.95 + index / 3) % 1
                    width: lit.size * (0.95 + 1.1 * gone)
                    height: width
                    radius: width / 2
                    x: -width / 2
                    y: -height / 2
                    // (Flatter as they grow, where there is no room for whole ones.)
                    transform: Scale { origin.y: lit.size * (0.475 + 0.55 * gone); yScale: (lit.size * 0.475 * (1 - gone) + Math.min(lit.size * 1.025, lit.free) * gone) / (lit.size * (0.475 + 0.55 * gone)) }
                    color: "transparent"
                    border.width: Math.max(1, lit.size * 0.05 * (1 - 0.6 * gone))
                    border.color: root.shine
                    opacity: (1 - gone) * Math.min(1, gone * 6)
                }
            }
            // A column of light it is carried in, from one side of the window to the other.
            Repeater {
                model: lit.has("beam") ? 2 : 0
                Glow {
                    required property int index
                    width: lit.size * (index ? 0.75 : 1.5) * (1 + 0.05 * Math.sin(root.time * 19 + 2 * index))
                    height: Math.min(6 * lit.size, 1.1 * (root.room.out + root.room.in))
                    x: -width / 2
                    // (Turned with a panel that runs down, up is to the right.)
                    y: (root.line + (root.down ? root.outward.x : root.outward.y) * (root.room.out - root.room.in) / 2 - lit.place.across) * (root.down ? -1 : 1) - height / 2
                    strength: index ? 0.85 : 0.75
                    hot: index ? 0.8 : 0.2
                }
            }
            // Waves of light running away from it both ways.
            Repeater {
                model: lit.has("run") ? 4 : 0
                Glow {
                    required property int index
                    readonly property real gone: (root.time * 1.1 + Math.floor(index / 2) / 2) % 1
                    width: lit.size * 1.5
                    height: lit.size * 0.62
                    x: -width / 2 + (index % 2 ? 1 : -1) * lit.size * (0.4 + 4.2 * gone)
                    y: -height / 2
                    strength: (1 - gone) * Math.max(0, Math.min(1, ((index % 2 ? root.last - lit.place.along : lit.place.along - root.first) - lit.size * (0.4 + 4.2 * gone)) / lit.size + 0.5))
                    hot: 0.6
                }
            }
        }
    }
    // A flash of lightning from where each came from to where it is.
    Repeater {
        model: root.lights.indexOf("arc") >= 0 ? root.course.homes.length : 0
        Shape {
            id: flash
            required property int index
            readonly property var place: root.places[index] || ({ along: 0, across: 0, radius: 1 })
            readonly property int beat: Math.floor(root.time * 17)
            readonly property var line: {
                const from = root.course.homes[index].along + (root.course.homes[index].to === undefined ? root.slid - root.heading * 5 * place.radius : 0)
                const far = Math.max(-9 * place.radius, Math.min(9 * place.radius, from - place.along)), count = 12, points = []
                for (let n = 0; n <= count; ++n) {
                    const along = place.along + far * n / count
                    const off = n % count === 0 ? 0 : (2 * root.hash(beat * 13 + n * 3.7 + index) - 1) * 0.55 * place.radius
                    points.push(root.down ? Qt.point(place.across + off, along) : Qt.point(along, place.across + off))
                }
                return points
            }
            anchors.fill: parent
            preferredRendererType: Shape.CurveRenderer
            opacity: root.lively * (0.45 + 0.55 * root.hash(beat))
            ShapePath {
                strokeColor: Qt.alpha(root.shine, 0.45)
                strokeWidth: Math.max(3, flash.place.radius * 0.24)
                fillColor: "transparent"
                joinStyle: ShapePath.RoundJoin
                PathPolyline { path: flash.line }
            }
            ShapePath {
                strokeColor: Qt.tint(root.shine, "#c0ffffff")
                strokeWidth: Math.max(1.2, flash.place.radius * 0.07)
                fillColor: "transparent"
                joinStyle: ShapePath.RoundJoin
                PathPolyline { path: flash.line }
            }
        }
    }

    Item {
        parent: root.over
        x: root.over === root ? 0 : root.x
        y: root.over === root ? 0 : root.y
        width: root.width
        height: root.height

        // A line of light that reads them as it runs over them.
        Repeater {
            model: root.lights.indexOf("scan") >= 0 ? root.course.homes.length : 0
            Item {
                id: scan
                required property int index
                readonly property var place: root.places[index] || ({ along: 0, across: 0, radius: 1 })
                x: root.down ? place.across : place.along
                y: root.down ? place.along : place.across
                rotation: root.down ? 90 : 0
                opacity: root.lively
                Item {
                    x: scan.place.radius * 1.25 * Math.sin(root.time * 6.5)
                    Glow { width: scan.place.radius * 0.8; height: Math.min(scan.place.radius * 2.7, 2.1 * Math.max(scan.place.radius, root.freeAt(scan.place.across))); x: -width / 2; y: -height / 2; strength: 0.7 }
                    Rectangle {
                        width: Math.max(1.5, scan.place.radius * 0.07)
                        height: scan.place.radius * 2.2
                        x: -width / 2
                        y: -height / 2
                        radius: width / 2
                        color: Qt.tint(root.shine, "#a0ffffff")
                    }
                }
            }
        }

        Repeater {
            id: marks
            model: root.markCount
            Item {
                id: mark
                property var own: null
                property real gone: 1
                readonly property var drawn: ButtonSlides.markOf(root.way.mark, root.way.leaf, index)
                readonly property var middle: own && root.way.round ? root.places[own.k] || null : null
                readonly property real round: own ? (own.turn + 420 * gone) * Math.PI / 180 : 0
                required property int index
                function fly(what) {
                    own = what
                    flight.duration = what.last
                    flight.restart()
                }
                visible: gone < 1 && own !== null
                x: !own ? 0 : middle ? (root.down ? middle.across : middle.along) + own.away * Math.cos(round) : own.x + own.dx * gone
                y: !own ? 0 : middle ? (root.down ? middle.along : middle.across) + own.away * Math.sin(round) : own.y + own.dy * gone + own.falls * gone * gone
                scale: !own ? 1 : own.size / 100 * (drawn.grows ? 0.55 + 0.9 * gone : drawn.twinkles ? Math.sin(Math.PI * Math.min(1, gone * 1.05)) : 1 - 0.3 * gone)
                rotation: !own ? 0 : drawn.along ? (root.down ? 90 : 0) + (root.heading < 0 ? 180 : 0) + (drawn.along === "way" ? Math.atan2(own.dy + 2 * own.falls * gone, own.dx) * 57.3 - (root.down ? 90 : 0) - (root.heading < 0 ? 180 : 0) : 0)
                    : drawn.still ? 0 : own.turn + own.turns * gone
                // (Gone before it is at the window's end.)
                opacity: visible ? Math.min(1, gone * 9) * (1 - gone * gone) * (drawn.faint || 1) * Math.max(0, Math.min(1, (root.freeAt(root.down ? x : y) - own.size / 2) / 8 + 0.5)) : 0
                NumberAnimation { id: flight; target: mark; property: "gone"; from: 0; to: 1 }

                Glow {
                    visible: mark.drawn.glow > 0
                    width: 100 * mark.drawn.glow
                    height: width
                    x: -width / 2
                    y: -height / 2
                    colour: mark.own ? mark.own.colour : "#ffffff"
                    strength: mark.drawn.path ? 0.6 : 0.9
                    hot: mark.drawn.hot || 0
                }
                Shape {
                    visible: Boolean(mark.drawn.path)
                    preferredRendererType: Shape.CurveRenderer
                    ShapePath {
                        strokeColor: mark.drawn.stroke && mark.own ? mark.own.colour : "transparent"
                        strokeWidth: mark.drawn.stroke || -1
                        capStyle: ShapePath.RoundCap
                        joinStyle: ShapePath.RoundJoin
                        fillColor: !mark.own || mark.drawn.stroke && !mark.drawn.filled ? "transparent"
                            : mark.drawn.filled ? Qt.alpha(mark.own.colour, mark.drawn.filled) : mark.own.colour
                        PathSvg { path: mark.drawn.path || "" }
                    }
                    // A leaf's vein, the light on a bubble.
                    ShapePath {
                        strokeColor: mark.drawn.over ? mark.drawn.overColour || "#d0ffffff" : "transparent"
                        strokeWidth: mark.drawn.overWide || 5
                        capStyle: ShapePath.RoundCap
                        fillColor: "transparent"
                        PathSvg { path: mark.drawn.over || "" }
                    }
                }
            }
        }
    }
}
