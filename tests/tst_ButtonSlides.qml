import QtQuick
import QtQuick.Window
import QtTest
import ArchDock.Rendering 1.0
import ArchDock.Decorations 1.0

// A panel's launcher and power button, or a blade's hilt, on their way along
// it: every look has three ways of its own, what moves starts and comes to rest
// where it is drawn standing, and nothing of it is cut off on the way.
TestCase {
    id: test
    name: "ButtonSlides"
    when: windowShown
    width: 200
    height: 200

    readonly property var both: [{ kind: "symbol", icon: "start-here-kde", button: false }, { kind: "symbol", icon: "system-shutdown", button: true }]

    function test_everyLookHasThreeOfItsOwn() {
        const wrong = [], used = ({})
        for (const own of DecorationCatalogue.decorations) {
            const three = ButtonSlides.slidesOf(own.id)
            if (three.length !== 3 || new Set(three.map(way => way.id)).size !== 3) wrong.push(own.id + ": " + three.map(way => way.id))
            compare(three.map(way => way.place), ["first", "second", "third"])
            for (const way of three) {
                used[way.id] = true
                if (!way.name) wrong.push(own.id + " names none")
            }
            // None the viewer has asked for: the first.
            compare(ButtonSlides.slideOf(own.id, "", "").id, three[0].id)
        }
        for (const id of ["", "sci-fi-chassis-blue", "nothing-of-this-name"])
            compare(ButtonSlides.slidesOf("", DecorationCatalogue.skin(id)).length, 3)
        // Under a theme's skin it is the skin that slides, whatever look is
        // still chosen for afterwards.
        const skin = DecorationCatalogue.skin("sci-fi-chassis-blue")
        verify(skin)
        compare(ButtonSlides.slidesOf("oak-branch", skin), ButtonSlides.slidesOf("", skin))
        compare(ButtonSlides.slideOf("oak-branch", "second", "", skin).id, ButtonSlides.slideOf("", "second", "", skin).id)
        for (const id in ButtonSlides.ways) if (!used[id]) wrong.push(id + " is no look's")
        verify(wrong.length === 0, wrong.join("; "))
    }

    // What each is put together from is there.
    function test_everyWayCanBeDrawn() {
        const bodies = ["wave", "ripple", "bulge", "sag", "press", "steps", "slabs"], lights = ["streak", "halo", "rings", "run", "scan", "beam", "arc"]
        const wrong = []
        for (const own of DecorationCatalogue.decorations) for (const place of ["first", "second", "third"]) {
            const way = ButtonSlides.slideOf(own.id, place, ""), says = own.id + " " + way.id + ": "
            if (way.body && !(bodies.includes(way.body) && way.amp !== 0 && way.wide > 0)) wrong.push(says + way.body)
            for (const light of way.lights || []) if (!lights.includes(light)) wrong.push(says + light)
            if (way.mark) {
                const mark = ButtonSlides.markOf(way.mark, way.leaf, 0)
                if (!(way.each > 0 && way.large > 0) || !(mark.path || mark.glow)) wrong.push(says + way.mark)
                if (way.mark !== "dust" && mark === ButtonSlides.markOf("dust")) wrong.push(says + "no such mark: " + way.mark)
            }
            for (const colour of way.tints.concat(way.light)) if (!/^#[0-9a-fA-F]{6,8}$/.test(colour)) wrong.push(says + colour)
            // Something of it is seen.
            if (!way.body && !way.mark && !(way.lights || []).length && !way.blade
                && !["roll", "swing", "lean", "hop", "rise", "step", "small", "fade", "shake", "flip", "sway", "spins", "blinks", "spring", "trough"].some(key => way[key] !== undefined))
                wrong.push(says + "nothing")
        }
        verify(wrong.length === 0, wrong.length + ": " + wrong.slice(0, 8).join("; "))
        // The colour of the panel's light as the viewer has it.
        compare(ButtonSlides.slideOf("cyber-frame", "second", "#12ab34").light, "#12ab34")
    }

    function rowsOf(bend, each) {
        const rows = []
        compare(bend.length % each, 0)
        for (let k = 0; k < bend.length; k += each) rows.push(bend.slice(k, k + each))
        return rows
    }
    // The panel gives way under them and is whole: no part of its picture lies
    // over another, none is cut off, and its ends stay where they are.
    function test_theBandStaysWholeAndInside() {
        const wrong = []
        for (const id in ButtonSlides.ways) {
            const way = ButtonSlides.ways[id]
            if (!way.body) continue
            for (const free of [1.02, 1.3, 2.5]) for (const time of [0, 0.31, 0.77, 1.9]) for (const most of [0.2, 1]) {
                const half = 24, state = { places: [300, 340], most: most, time: time, half: half, line: 40, out: -1, near: 0, far: 80, first: 10, last: 900,
                                           reach: 1.4 * half, room: { out: 1.4 * half * free, in: 1.4 * half * free } }
                const rows = rowsOf(ButtonSlides.bandBent(way, state), 12), says = id + " " + free + " " + time + " " + most + ": "
                compare(rows[0].slice(0, 2), [10, 10])
                compare(rows[rows.length - 1].slice(0, 2), [900, 900])
                for (let k = 0; k < rows.length; ++k) {
                    // Where the look's own edges come to; the picture's borders
                    // stay, and its shadow ends nowhere before them.
                    const row = rows[k], top = row[5], foot = row[9]
                    if (row[3] > 0 || row[11] < 80 || row[3] > top || row[11] < foot || top >= row[7] || foot <= row[7]) wrong.push(says + "its shadow is cut at " + row[0])
                    if (top < 40 - state.room.out - 0.6 || foot > 40 + state.room.in + 0.6) wrong.push(says + "cut off at " + row[0] + ": " + top.toFixed(1) + " " + foot.toFixed(1))
                    if (k > 0 && row[0] < rows[k - 1][0]) wrong.push(says + "goes back at " + row[0])
                    if (k > 0 && way.body !== "slabs" && row[1] < rows[k - 1][1] - 0.05) wrong.push(says + "folds at " + row[0])
                }
            }
        }
        verify(wrong.length === 0, wrong.length + ": " + wrong.slice(0, 5).join("; "))
    }

    // A single blade starts as it is drawn and ends as it is drawn the other
    // way round, whichever end it was made for.
    function test_aBladeTurnsRound() {
        for (const id of ["turn", "ignite", "along"]) for (const from of [0, 1]) {
            const way = ButtonSlides.ways[id], first = 10, last = 910, hilt = 120, facing = from ? -1 : 1
            const made = { mouth: from ? last - hilt : first + hilt, facing: facing, tip: 28, hilt: hilt, grip: 70, share: from }
            const state = { near: 0, line: 40, far: 80, first: 0, last: 920, half: 24 }
            const shown = (share, turned) => rowsOf(ButtonSlides.bladeBent(ButtonSlides.bladeOn(way, share, hilt, first, last, turned), made, hilt, first, last, state), 8)
            for (const row of shown(from, from)) verify(Math.abs(row[0] - row[1]) < 0.01, id + " moved at home: " + row)
            // (The picture's own ends may be told of once more, first and last.)
            const other = shown(1 - from, 1 - from).filter((row, k, all) => k > 0 && k < all.length - 1 || row[1] !== all[k ? k - 1 : 1][1])
            verify(other.length > 5)
            for (const row of other) verify(Math.abs(920 - row[0] - row[1]) < 0.01, id + " is not turned round: " + row)
            for (const share of [0.1, 0.3, 0.5, 0.62, 0.9]) for (const turned of [0, 0.2, 0.3, 0.5, 0.7, 0.8, 1]) {
                const on = ButtonSlides.bladeOn(way, share, hilt, first, last, turned)
                verify(on.light >= 0 && on.light <= 1 && on.middle >= first + hilt / 2 - 0.01 && on.middle <= last - hilt / 2 + 0.01)
                for (const row of shown(share, turned)) {
                    verify(row.every(value => isFinite(value)), id + " " + share)
                    verify(row[1] >= first - 40 && row[1] <= last + 40, id + " " + share + " is out of the panel: " + row)
                }
                // Wherever it is, it is seen as it is made but for the moment it turns.
                verify(Math.abs(on.facing) >= 0.3)
                if (turned <= 0.3 || turned >= 0.7) compare(Math.abs(on.facing), 1)
            }
        }
    }
    // While the buttons on it change places they are in front of each other: the
    // grip reaches them on both sides then too, and never lies over the middle.
    function test_theHiltStaysWhole() {
        const first = 10, last = 910, hilt = 220, grip = 120, size = 46, from = 25, wrong = []
        for (const id of ["ignite", "along"]) for (const facing of [1, -1]) {
            const made = { mouth: facing > 0 ? first + hilt : last - hilt, facing: facing, tip: 28, hilt: hilt, grip: grip }
            const state = { near: 0, line: 40, far: 80, first: 0, last: 920, half: 24, passing: { from: from, size: size } }
            for (const share of [0.3, 0.5, 0.64]) for (let turned = 0; turned <= 1.0001; turned += 0.02) {
                const on = ButtonSlides.bladeOn(ButtonSlides.ways[id], share, hilt, first, last, turned, false)
                const rows = rowsOf(ButtonSlides.bladeBent(on, made, hilt, first, last, state), 8)
                const middle = on.middle + grip * (on.parted - 0.5), outer = from * Math.abs(on.turn) + size / 2
                const ends = rows.filter(row => Math.abs(row[0] - (made.mouth - facing * grip)) < 0.01).map(row => row[1])
                const said = id + " " + facing + " " + share + " " + turned.toFixed(2) + ": " + ends.map(end => (end - middle).toFixed(1)) + " beside " + outer.toFixed(1)
                if (ends.length !== 2) wrong.push(said)
                else if (middle - outer - ends[0] > 2.1 || ends[1] - middle - outer > 2.1) wrong.push("a hole " + said)
                else if (middle - ends[0] < size / 4 || ends[1] - middle < size / 4) wrong.push("over the buttons " + said)
                for (let k = 1; k < rows.length; ++k) if (rows[k][1] < rows[k - 1][1] - 0.01) wrong.push("folds " + said)
            }
        }
        verify(wrong.length === 0, wrong.length + ": " + wrong.slice(0, 4).join("; "))
    }
    // What stands on a blade's light goes with it: it keeps its distance to the
    // tip, goes into the hilt where that reaches it, and never lies on it.
    function test_theLightCarriesWhatStandsOnIt() {
        const first = 10, last = 910, hilt = 120, size = 40, travel = last - first - hilt
        const on = (id, share, turned, back) => ButtonSlides.bladeOn(ButtonSlides.ways[id], share, hilt, first, last, turned, back)
        const places = [160, 300, 480, 700, 885], mirrored = along => first + last - along
        for (const id of ["turn", "ignite", "along"]) {
            // At home everything is in its place, at either end.
            for (const along of places) {
                compare(ButtonSlides.rideOn(on(id, 0, 0, false), along, size), { shift: 0, share: 1, over: false }, id + " " + along)
                compare(ButtonSlides.rideOn(on(id, 1, 1, true), mirrored(along), size), { shift: 0, share: 1, over: false }, id + " " + along)
            }
            // What stands on the hilt itself goes along on it.
            fuzzyCompare(ButtonSlides.rideOn(on(id, 0.3, 0, false), 60, size).shift, 0.3 * travel, 1e-6)
            compare(ButtonSlides.rideOn(on(id, 0.3, 0, false), 60, size).share, 1)
            for (const back of [false, true]) for (let share = 0; share <= 1.0001; share += 0.02) for (const turned of [0, 0.1, 0.2, 0.3, 0.5, 0.7, 0.8, 0.9, 1]) {
                if (id !== "along" && back !== turned >= 0.5) continue
                const blade = on(id, share, turned, back)
                for (const place of places) {
                    const along = back ? mirrored(place) : place, own = ButtonSlides.rideOn(blade, along, size), at = along + own.shift
                    const said = id + " " + back + " " + share.toFixed(2) + " " + turned + " " + place + ": "
                    verify(own.share >= 0 && own.share <= 1 && isFinite(at), said)
                    if (own.share <= 0) continue
                    // (The hilt is as long as it is made whenever light is out.)
                    verify(Math.abs(at - blade.middle) >= hilt / 2 + own.share * size / 2 - 0.5, said + "on the hilt at " + at)
                    verify(at >= first && at <= last, said + "out of the panel at " + at)
                    if (!blade.both) verify((back ? blade.middle - at : at - blade.middle) > 0, said + "behind the hilt")
                }
            }
            // As it turns round nothing is seen, but on the one lit on both sides.
            if (id !== "along") for (const back of [false, true]) for (const place of places) compare(ButtonSlides.rideOn(on(id, 0.5, 0.5, back), back ? mirrored(place) : place, size).share, 0)
        }
        // Drawn in, they go with the tip, as far as that.
        const half = ButtonSlides.bladeOn(ButtonSlides.ways.turn, 0.2, hilt, first, last, 0.15, false), light = 0.8 * travel
        fuzzyCompare(ButtonSlides.rideOn(half, 885, size).shift, -light * (1 - half.light), 1e-6)
        verify(half.light > 0 && half.light < 1)
        // Off and on again takes them in as soon as it is slid.
        compare(ButtonSlides.rideOn(on("ignite", 0.2, 0, false), 885, size).share, 0)
        // Along its light each is there, before the hilt or behind it, all the way.
        for (let share = 0; share <= 1; share += 0.01)
            verify(places.filter(place => ButtonSlides.rideOn(on("along", share, 0, false), place, size).share > 0.99).length >= 3, "at " + share)
    }
    // A bubble of glass keeps its size on its way into the hilt and out: it is cut
    // off at the hilt's mouth, moves on without a jump and is never seen past it.
    function test_aBubbleGoesInLikeADrawer() {
        const first = 10, last = 910, hilt = 120, travel = last - first - hilt
        const on = (id, share, turned, back) => ButtonSlides.bladeOn(ButtonSlides.ways[id], share, hilt, first, last, turned, back)
        const seenPart = function(blade, along, size) {
            const own = ButtonSlides.rideOn(blade, along, size, true), from = along - size / 2 + own.shift, tuck = ButtonSlides.tucked(own.cut, from, size)
            verify(isFinite(own.shift) && isFinite(tuck) && Math.abs(tuck) <= size && own.seen >= 0 && own.seen <= 1)
            const some = own.seen > 0 && Math.abs(tuck) < size - 0.01
            return { from: from + Math.max(0, tuck), to: from + size + Math.min(0, tuck), some: some, long: some ? size - Math.abs(tuck) : 0, seen: own.seen, over: own.over }
        }
        for (const size of [36, 130, 260]) for (const id of ["turn", "ignite", "along"]) for (const back of [false, true]) {
            const place = back ? 40 + size / 2 : 880 - size / 2, home = seenPart(on(id, back ? 1 : 0, back ? 1 : 0, back), place, size)
            verify(home.some && Math.abs(home.long - size) < 1e-6 && Math.abs(home.from - place + size / 2) < 1e-6, id + " is moved at home")
            let before = null
            for (let k = 0; k <= 400; ++k) {
                const share = back ? 1 - k / 400 : k / 400, turned = id === "along" ? 0 : back ? Math.max(0.5, 1 - k / 200) : Math.min(0.499, k / 200)
                const blade = on(id, share, turned, back), own = seenPart(blade, place, size), said = [id, size, back, share.toFixed(3)].join(" ") + ": "
                if (own.some) {
                    verify(own.to <= blade.middle - hilt / 2 + 0.01 || own.from >= blade.middle + hilt / 2 - 0.01, said + "on the hilt " + JSON.stringify(own))
                    verify(own.from >= first - 0.01 && own.to <= last + 0.01, said + "out of the panel")
                    if (!own.over) compare(own.seen, 1)
                }
                // (Its other side is another way in: nothing shows on both.)
                if (before && before.over === own.over) verify(Math.abs(own.long - before.long) < 0.3 * size + 12 || own.over, said + "jumps from " + before.long + " to " + own.long)
                before = own
            }
            if (id !== "along") verify(!before.some, id + " is still seen")
        }
        compare(ButtonSlides.tucked(null, 5, 10), 0)
        compare(ButtonSlides.tucked({ at: 10, way: 1 }, 4, 20), 6)
        compare(ButtonSlides.tucked({ at: 10, way: -1 }, 4, 20), -14)
        compare(ButtonSlides.tucked({ at: 100, way: 1 }, 4, 20), 20)
    }
    // The picture is drawn by a net with a strip for each two of its columns.
    // Where that jumps from the one light to the other nothing is drawn, also
    // of a picture that is smaller than what the columns are told for, and past
    // the light's tip is what the picture has past it.
    DecorationLayer { id: netted; bendRows: 3 }
    function test_nothingIsDrawnWhereThePictureJumps_data() {
        return [{ tag: "start", facing: 1, back: false, grip: 70 }, { tag: "end", facing: -1, back: false, grip: 70 }, { tag: "end, turned", facing: -1, back: true, grip: 70 },
                { tag: "no buttons", facing: 1, back: false, grip: 120 }, { tag: "nothing but buttons", facing: -1, back: false, grip: 0 }]
    }
    function test_nothingIsDrawnWhereThePictureJumps(data) {
        const first = 10, last = 910, hilt = 120, width = 920, made = { mouth: data.facing > 0 ? first + hilt : last - hilt, facing: data.facing, tip: 28, grip: data.grip }
        const state = { near: 0, line: 40, far: 80, first: 0, last: width, half: 24 }
        for (const place of [Qt.rect(0, 0, width, 80), Qt.rect(4, 6, width - 9, 60), Qt.rect(-6, 0, width + 12, 80)]) for (const share of [0.02, 0.3, 0.6, 0.98]) {
            const on = ButtonSlides.bladeOn(ButtonSlides.ways.along, share, hilt, first, last, share > 0.5 ? 1 : 0, data.back)
            netted.bend = ButtonSlides.bladeBent(on, made, hilt, first, last, state)
            const knots = netted.net(place), lines = 5, strips = []
            compare(knots.length, (netted.bend.length / 8 + 1) * 2 * lines * 4)
            for (let k = 0; k < knots.length; k += 2 * lines * 4) strips.push({ from: knots[k], to: knots[k + lines * 4], u: knots[k + 2], v: knots[k + lines * 4 + 2] })
            const drawn = strips.filter(strip => Math.abs(strip.to - strip.from) > 1e-6), said = data.tag + " " + share + " " + place + " " + JSON.stringify(drawn)
            for (const strip of drawn) {
                verify(strip.u >= -1e-9 && strip.u <= 1 + 1e-9 && strip.v >= -1e-9 && strip.v <= 1 + 1e-9, said)
                // Never all of the picture, hilt and light, in one strip.
                const reach = [strip.u, strip.v].map(at => place.x + at * place.width).sort((a, b) => a - b)
                verify(!(reach[0] < made.mouth - 1 && reach[1] > made.mouth + 1), "over the mouth: " + said)
            }
            // At either end of the panel the light ends as it does in the picture.
            const at = where => drawn.filter(strip => Math.min(strip.from, strip.to) < where - 0.01 && Math.max(strip.from, strip.to) > where + 0.01)
                .map(strip => place.x + (strip.u + (where - strip.from) / (strip.to - strip.from) * (strip.v - strip.u)) * place.width)
            const tip = data.facing > 0 ? last : first
            for (const inside of [-3, 6, 20]) for (const where of [first + inside, last - inside]) {
                if (Math.abs(where - on.middle) < hilt / 2 + 30) continue
                const from = at(where)
                verify(from.length === 1 && Math.abs(Math.abs(from[0] - tip) - Math.abs(inside)) < 0.01, where + ": " + from + " " + said)
            }
        }
    }
    // On two of its ways it is as a twin blade's meanwhile: open at either end,
    // with its buttons round its middle, and never narrower or shorter than it
    // is. It comes to that and back again without a jump.
    function test_aHiltIsATwinBladesMeanwhile_data() {
        const rows = []
        for (const id of ["along", "ignite"]) for (const end of [0, 1]) rows.push({ tag: id + (end ? " from the end" : " from the start"), id: id, end: end })
        return rows
    }
    function test_aHiltIsATwinBladesMeanwhile(data) {
        const first = 10, last = 890, hilt = 160, grip = 80, size = 40, travel = last - first - hilt
        const mirrored = along => data.end ? first + last - along : along, homes = [30, 70].map(at => ({ along: mirrored(at), across: 40, size: size, to: first + last - mirrored(at) }))
        const blade = (share, end) => ({ mouth: mirrored(first + hilt), facing: data.end ? -1 : 1, tip: 28, hilt: hilt, grip: grip, share: share, end: end })
        const course = share => ({ homes: homes, share: Math.abs(share - data.end) })
        const slide = createTemporaryObject(slideComponent, test, { slide: Object.assign({ light: "#80c0ff", tints: ["#ffffff"] }, ButtonSlides.ways[data.id]), held: true,
                                                                    course: course(data.end), blade: blade(data.end, data.end) })
        const seen = () => [0, 1].map(k => homes[k].along + slide.standing(k).x), was = { at: seen(), middle: slide.bladeNow.middle }
        for (let k = 0; k <= 400; ++k) {
            const share = data.end ? 1 - k / 400 : k / 400, end = share > 0.5 ? 1 : 0, said = data.tag + " " + share + ": "
            slide.blade = blade(share, end)
            slide.course = course(share)
            slide.step(1 / 60)
            const on = slide.bladeNow, at = seen(), from = on.middle - hilt / 2
            compare(Math.abs(on.facing), 1)
            for (const which of [0, 1]) {
                verify(at[which] >= from + size / 2 - 0.01 && at[which] <= from + hilt - size / 2 + 0.01, said + "off the hilt at " + at[which])
                verify(Math.abs(at[which] - was.at[which] - (on.middle - was.middle)) < 5, said + "jumps from " + was.at[which] + " to " + at[which])
                verify(slide.standing(which).scale > 0.65 && slide.standing(which).opacity > 0.49, said + JSON.stringify(slide.standing(which)))
            }
            was.at = at
            was.middle = on.middle
            if (Math.min(share, 1 - share) * travel < hilt / 2) continue
            fuzzyCompare((at[0] + at[1]) / 2, on.middle, 0.01)
            // Its mouth, and the light where there is some, at both ends.
            const rows = rowsOf(slide.bend, 8), mouths = rows.filter(row => Math.abs(row[0] - slide.blade.mouth) < 0.01).map(row => row[1])
            fuzzyCompare(mouths[0], from, 0.01)
            fuzzyCompare(mouths[mouths.length - 1], from + hilt, 0.01)
            const grips = rows.filter(row => (slide.blade.mouth - row[0]) * slide.blade.facing > 0.01 && (slide.blade.mouth - row[0]) * slide.blade.facing < grip - 0.01).map(row => row[1])
            compare(grips.length, 4)
            for (const k of [0, 1]) fuzzyCompare(grips[k] - from, from + hilt - grips[3 - k], 0.01)
        }
        // There it is as it was drawn, the other way round.
        for (const which of [0, 1]) fuzzyCompare(seen()[which], homes[which].to, 0.01)
    }
    // It turns round once it is over the middle, in a moment, however slowly it
    // is slid, and is seen the other way round from half that time on.
    function test_aBladeTurnsInAMoment() {
        const on = (share, end) => ({ mouth: 130, facing: 1, tip: 28, hilt: 120, grip: 70, share: share, end: end })
        const slide = createTemporaryObject(slideComponent, test, { slide: Object.assign({ light: "#80c0ff", tints: ["#ffffff"] }, ButtonSlides.ways.turn), held: true,
                                                                    course: { homes: [{ along: 70, across: 40, size: 43, to: 830 }], share: 0 }, blade: on(0, 0) })
        compare(slide.turned, 0)
        const go = function(share, end) {
            slide.blade = on(share, end)
            slide.course = { homes: [{ along: 70, across: 40, size: 43, to: 830 }], share: share }
            slide.step(1 / 60)
        }
        for (let k = 1; k <= 49; ++k) {
            go(k / 100, 0)
            compare(Math.abs(slide.bladeNow.facing), 1)
            verify(!slide.rowTurned)
        }
        let steps = 0
        while (slide.turned < 1 && steps < 100) {
            go(0.52, 1)
            ++steps
        }
        verify(steps >= 30 && steps <= 40, "in " + steps + " frames")
        verify(slide.rowTurned)
        compare(slide.bladeNow.light, 1)
        // With light on both sides the row turns round once the hilt is there.
        slide.slide = Object.assign({ light: "#80c0ff", tints: ["#ffffff"] }, ButtonSlides.ways.along)
        for (const share of [0.9, 0.6, 0.4, 0.1]) {
            for (let k = 0; k < 40; ++k) go(share, 1)
            verify(slide.rowTurned, "at " + share)
        }
        go(0, 0)
        verify(!slide.rowTurned)
        slide.slide = Object.assign({ light: "#80c0ff", tints: ["#ffffff"] }, ButtonSlides.ways.turn)
        for (let k = 0; k < 60; ++k) go(1, 1)
        // Shown by a setting it turns half way there, not at once.
        go(0, 1)
        for (let k = 0; k < 60; ++k) go(0, 1)
        compare(slide.turned, 0)
    }

    Component {
        id: slideComponent
        ButtonSlide {
            width: 900
            height: 80
            line: 40
            first: 10
            last: 890
            half: 24
            reach: 30
            room: ({ out: 34, in: 34 })
        }
    }
    // They go as the hand goes, however often the same homes are told on the way.
    function test_theyGoWithTheHand() {
        const slide = createTemporaryObject(slideComponent, test, { slide: Object.assign({ light: "#80c0ff", tints: ["#ffffff"] }, ButtonSlides.ways.scan), held: true })
        const told = function(share) { return { homes: [{ along: 50, across: 40, size: 52, to: 850 }, { along: 850, across: 40, size: 52, to: 50 }], share: share } }
        slide.course = told(0)
        for (let k = 1; k <= 40; ++k) {
            for (const part of [0.3, 0.7, 1]) slide.course = told((k - 1 + part) / 40)
            slide.step(1 / 60)
            fuzzyCompare(slide.places[0].along, 50 + 800 * k / 40, 0.5, "at " + k)
        }
        // Drawn anew a little off from there they go to it, and do not jump.
        const other = told(1)
        other.homes[0].to = 830
        slide.course = other
        fuzzyCompare(slide.places[0].along, 850, 0.5)
        for (let k = 0; k < 40; ++k) slide.step(1 / 60)
        fuzzyCompare(slide.places[0].along, 830, 0.5)
    }
    // On their way they stay round, and are seen in whatever light they go.
    function test_theyStayRoundAndSeen() {
        const wrong = []
        for (const id of Object.keys(ButtonSlides.ways)) {
            const way = Object.assign({ id: id, light: "#80c0ff", tints: ["#ffffff"], leaf: "oak" }, ButtonSlides.ways[id])
            const slide = createTemporaryObject(slideComponent, test, { slide: way, held: false })
            let faint = 0
            for (let k = 0; k <= 40; ++k) {
                slide.course = { homes: [{ along: 50, across: 40, size: 52, to: 850 }], share: k / 40 }
                slide.step(1 / 60)
                const own = slide.stands[0]
                if (!way.blinks && !way.flip && Math.abs(own.wide - own.high) > 0.001) wrong.push(id + " is flattened")
                if ((way.lights || []).indexOf("beam") >= 0 && own.opacity < 0.5) ++faint
            }
            if (faint > 0) wrong.push(id + " is not seen in its light")
            slide.destroy()
        }
        compare(wrong.join("; "), "")
    }
    // Each leaves from its place and comes to its place, upright and whole, and
    // on the way it is inside the panel.
    function test_theyComeToRestWhereTheyStand_data() {
        return Object.keys(ButtonSlides.ways).map(id => ({ tag: id }))
    }
    function test_theyComeToRestWhereTheyStand(data) {
        const homes = [{ along: 50, across: 40, size: 52, to: 850 }, { along: 850, across: 40, size: 52, to: 50 }]
        const way = Object.assign({ id: data.tag, light: "#80c0ff", tints: ["#ffffff"], leaf: "oak" }, ButtonSlides.ways[data.tag])
        const slide = createTemporaryObject(slideComponent, test, { slide: way, held: true, course: { homes: homes, share: 0 } })
        for (const down of [false, true]) {
            slide.down = down
            slide.outward = down ? { x: 1, y: 0 } : { x: 0, y: -1 }
            for (const share of [0, 1]) {
                slide.course = { homes: homes, share: share }
                slide.swung = 0
                slide.swift = 0
                slide.step(0)
                for (const k of [0, 1]) {
                    const own = slide.standing(k), moved = share * (homes[k].to - homes[k].along)
                    fuzzyCompare(down ? own.y : own.x, moved, 0.01)
                    fuzzyCompare(down ? own.x : own.y, 0, 0.01)
                    fuzzyCompare(own.scale * own.wide, 1, 0.001)
                    fuzzyCompare(own.scale * own.high, 1, 0.001)
                    fuzzyCompare(own.opacity, 1, 0.001)
                    fuzzyCompare(Math.cos(own.turn * Math.PI / 180), 1, 0.0001)
                }
                compare(slide.lively, 0)
            }
            slide.swift = 1
            for (let share = 0.04; share < 1; share += 0.08) {
                slide.course = { homes: homes, share: share }
                slide.time += 0.07
                slide.step(0)
                for (const place of slide.places) {
                    const far = Math.abs(place.across - 40) + place.radius * place.stand.scale * (place.stand.high * place.stand.wide < 1.01 ? 1 : 1.2)
                    verify(far <= 35.5, data.tag + " is cut off at " + share.toFixed(2) + ": " + far)
                    verify(place.stand.opacity >= 0 && place.stand.opacity <= 1)
                }
            }
        }
    }

    Component {
        id: lookComponent
        PanelDecoration2D { }
    }
    function bar(id, extra, more) {
        const icon = 40, thick = 84, fit = DecorationReach.barFit(id, icon, thick, 0, "bottom"), mid = thick / 2 + fit.toEdge, centres = []
        for (let k = 0; k < 5; ++k) centres.push({ x: 330 + 60 * k, y: mid })
        return createTemporaryObject(lookComponent, test, Object.assign({ decoration: id, edge: "bottom", animated: false, iconCentres: centres, hiltShare: 0,
            geometry: { width: 900, height: thick, iconSize: fit.icon, bandIcon: fit.halfWidth * 1.7 }, barWindow: { x: 0, y: 0, width: 900, height: thick, toEdge: fit.toEdge },
            choices: Object.assign({ hiltPieces: both }, extra) }, more))
    }
    function drawn(item) {
        tryVerify(function() { return item.rendererReady && !item.baker.busy && !item.baker.refining }, 60000)
        return item
    }

    // The hull grows into its heads wherever they are: at home as it is drawn
    // there, at its other end as it is drawn for that.
    function test_theHullGoesWithItsHeads_data() {
        return [{ tag: "both", hold: "both" }, { tag: "together", hold: "together" }]
    }
    function test_theHullGoesWithItsHeads(data) {
        const start = drawn(bar("raptor-hull", { hiltHold: data.hold })), end = drawn(bar("raptor-hull", { hiltHold: data.hold, hiltEnd: "end" }))
        const here = (item, own) => Object.assign({}, own, { from: item.slideLine.first + own.from, to: item.slideLine.first + own.to,
                                                             first: item.slideLine.first, last: item.slideLine.last })
        verify(start.baker.buttons.hull && end.baker.buttons.hull)
        const hull = here(start, start.baker.buttons.hull), other = here(end, end.baker.buttons.hull)
        verify(!start.baker.buttons.turned && end.baker.buttons.turned)
        const half = start.baker.drawnHalfWidth, homes = start.slideCourse.homes, travel = Math.abs(homes[0].to - homes[0].along)
        const at = share => rowsOf(ButtonSlides.headsBent(ButtonSlides.ways.hullwave, hull, {
            places: homes.map(home => home.along + share * (home.to - home.along)), left: share * travel, missing: (1 - share) * travel, half: half, line: 42, out: -1,
            first: hull.first, last: hull.last }), 16)
        for (const row of at(0.0001)) for (const k of [0, 2, 4, 6, 8, 10, 12, 14]) verify(Math.abs(row[k] - row[k + 1]) < 0.5, "moved at home: " + row)
        // Its edges there are the other one's.
        const edge = (own, along, side) => {
            const next = own.at.findIndex(place => place >= along - own.from), f = (along - own.from - own.at[next - 1]) / (own.at[next] - own.at[next - 1])
            return own.now[next - 1][side] * (1 - f) + own.now[next][side] * f
        }
        // They are told often enough where its round ends are steep.
        for (let k = 1; k < hull.at.length; ++k)
            verify(Math.abs(hull.now[k].outer - hull.now[k - 1].outer) < 0.25 * hull.neck.high, "a step in its edge at " + hull.at[k])
        for (const row of at(0.9999)) {
            if (row[1] < other.from + 4 || row[1] > other.to - 4) continue
            verify(Math.abs((42 - row[9]) / half - edge(other, row[1], "away") - edge(other, row[1], "outer")) < 0.12, "its outer edge at " + row[1])
            verify(Math.abs((row[13] - 42) / half + edge(other, row[1], "away") - edge(other, row[1], "inner")) < 0.12, "its inner edge at " + row[1])
        }
        for (const share of [0.2, 0.5, 0.8]) {
            const rows = at(share)
            for (let k = 1; k < rows.length; ++k) verify(rows[k][1] >= rows[k - 1][1] - 0.01, "folds at " + share)
            // From the top of the picture down.
            for (const row of rows) for (const k of [2, 4, 6, 8, 10, 12]) verify(row[k] <= row[k + 2] + 0.01 && row[k + 1] <= row[k + 3] + 0.01, "folded across: " + row)
            // An end without a head comes to its point, and its shadow with it.
            for (const row of [rows[0], rows[rows.length - 1]]) verify(Math.abs(row[7] - row[15]) < 0.5, "a flared tip: " + row)
            // The third head in its middle is not carried along: the hull rises
            // in front of it.
            let risen = 0
            for (const row of rows) if (Math.abs(row[0] - hull.from - hull.crest.at) < hull.crest.wide - 1) {
                verify(Math.abs(row[4] - row[5]) < 0.01, "carried along: " + row)
                risen = Math.max(risen, row[8] - row[9])
            }
            if (share === 0.5) verify(risen > 0.4 * half, "the hull does not rise there: " + risen)
        }
    }

    // On its way the panel's pictures are bent and its buttons are where they
    // are said to be; at rest nothing of it is left and nothing runs.
    function test_onItsWayAndAtRest() {
        const item = drawn(bar("oak-branch", ({}), { slideWay: "third" }))
        const layer = findChild(item, "panel-decoration-base"), loader = findChild(item, "panel-decoration-slide")
        verify(!item.slideOn && !loader.item)
        compare(layer.bend.length, 0)
        item.hiltHeld = true
        item.hiltShare = 0.5
        tryVerify(function() { return loader.item && loader.item.lively > 0.9 })
        compare(loader.item.way.id, ButtonSlides.slidesOf("oak-branch")[2].id)
        verify(layer.bend.length > 0)
        compare(item.slidePlaces.length, 2)
        const home = item.slideCourse.homes[0], middle = (home.along + home.to) / 2 + item.baker.bounds.x
        verify(Math.abs(item.slidePlaces[0].along - middle) < home.size, item.slidePlaces[0].along + " is not half way, " + middle)
        item.hiltHeld = false
        item.hiltShare = 0
        tryCompare(item, "slideOn", false, 10000)
        verify(!loader.item)
        compare(layer.bend.length, 0)
        compare(item.slidePlaces.length, 0)
    }

    // A single blade's hilt held a hair's breadth from the panel's other end:
    // what stands on its light goes on with it until the row has turned round.
    function test_heldJustShortOfTheEnd() {
        const item = drawn(bar("plasma-blade-blue", ({}), { slideWay: "third" }))
        const loader = findChild(item, "panel-decoration-slide")
        item.hiltHeld = true
        for (const share of [0.3, 0.8, 0.997]) {
            item.hiltShare = share
            tryVerify(function() { return loader.item && loader.item.bladeNow !== null })
            wait(250)
            compare(item.slidePlaces.length, 1, "at " + share)
            compare(item.slideTurned, 0)
        }
        item.hiltShare = 1
        tryCompare(item, "slideTurned", 1)
        tryVerify(function() { return item.slidePlaces.length === 0 }, 3000)
        // And back the same way.
        item.hiltShare = 0.003
        wait(500)
        compare(item.slidePlaces.length, 1)
        compare(item.slideTurned, 1)
    }

    // However often the pointer tells how far they are, a hull is bent once a
    // frame.
    function test_aHullIsBentOnceAFrame() {
        const item = drawn(bar("raptor-hull", { hiltHold: "both" })), loader = findChild(item, "panel-decoration-slide")
        item.hiltHeld = true
        item.hiltShare = 0.4
        tryVerify(function() { return loader.item && loader.item.lively > 0.9 })
        let times = 0
        loader.item.bendChanged.connect(function() { ++times })
        for (let k = 1; k <= 20; ++k) item.hiltShare = 0.4 + k / 200
        compare(times, 0)
        tryVerify(function() { return times > 0 })
        const home = item.slideCourse.homes[0], at = home.along + 0.5 * (home.to - home.along)
        tryVerify(function() { return Math.abs(loader.item.places[0].along - at) < 1 }, 2000, "they come to where it says")
    }

    // Made anew for the other end while they are on the way there, they go on
    // as if nothing had happened.
    function test_madeAnewOnTheWay_data() {
        return [{ tag: "one at each end", id: "wizard-emerald", hold: "" }, { tag: "side by side", id: "raptor-hull", hold: "together" }]
    }
    function test_madeAnewOnTheWay(data) {
        const item = drawn(bar(data.id, { hiltHold: data.hold }))
        item.hiltHeld = true
        item.hiltShare = 0.6
        tryVerify(function() { return item.slidePlaces.length === 2 })
        wait(300)
        const seen = item.slidePlaces.map(place => place.along)
        item.choices = { hiltPieces: both, hiltHold: data.hold, hiltEnd: "end" }
        tryCompare(item, "madeShare", 1, 60000)
        for (const k of [0, 1]) verify(Math.abs(item.slidePlaces[k].along - seen[k]) < 6, k + " jumped from " + seen[k] + " to " + item.slidePlaces[k].along)
    }

    // The viewer who wants nothing to move sees nothing move.
    function test_withReducedMotion() {
        const item = drawn(bar("oak-branch", ({}), { reducedMotion: true }))
        item.hiltHeld = true
        item.hiltShare = 0.5
        wait(100)
        verify(!item.slideOn)
        compare(item.slidePlaces.length, 0)
    }
}
