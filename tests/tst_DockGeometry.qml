import QtQuick 2.15
import QtTest 1.3
import ArchDock.Rendering 1.0
import "../qml/ArchDock/Rendering/PlatformGeometry.js" as PlatformGeometry

TestCase {
    name: "DockGeometry"

    function test_segmentGeometryKeepsIndependentBounds() {
        const definitions = [
            { id: "second", order: 1, padding: 20, spacing: 14 },
            { id: "first", order: 0, padding: 4, spacing: 2 }
        ]
        const entries = [{ segmentId: "first" }, { segmentId: "second" }, { segmentId: "second" }]
        for (const vertical of [false, true]) {
            const layout = vertical ? "vertical" : "horizontal"
            const result = LayoutEngine.segmentGeometry(definitions, entries,
                layout, 40, 8, 1, 12, vertical, 0, "upright", "canonical", "bottom")
            compare(result.segments[0].id, "first")
            compare(result.segments[1].id, "second")
            compare(result.entries[0].segmentId, "first")
            compare(result.entries[1].segmentId, "second")
            const axis = vertical ? "y" : "x"
            const extent = vertical ? "height" : "width"
            compare(result.segments[0][extent], 48)
            compare(result.segments[1][extent], 134)
            compare(result.segments[1][axis], 56)
            compare(result.geometry[extent], 190)
            compare(result.entries[2].position[axis] - result.entries[1].position[axis], 54)
            for (const entry of result.entries) {
                verify(entry.x >= entry.panelBounds.x)
                verify(entry.y >= entry.panelBounds.y)
                verify(entry.x + 40 <= entry.panelBounds.x + entry.panelBounds.width)
                verify(entry.y + 40 <= entry.panelBounds.y + entry.panelBounds.height)
            }
        }
    }

    // A bar gives a segment that holds no icon no place among its widgets: it
    // has no length in the bar's scene either, wherever it comes among the
    // segments and however deep it would be. Elsewhere, and in a bar whose
    // segments are all empty, it keeps one icon's room.
    function test_aBarsEmptySegmentHasNoLength() {
        const main = { id: "main", order: 1 }
        const entries = [{ segmentId: "main" }, { segmentId: "main" }, { segmentId: "main" }]
        for (const vertical of [false, true]) {
            const axis = vertical ? "y" : "x", along = vertical ? "height" : "width"
            const lay = function(definitions, list, places) {
                return LayoutEngine.segmentGeometry(definitions, list, vertical ? "vertical" : "horizontal", 48, 8, 1, 20,
                                                    vertical, 0, "upright", "canonical", "bottom", places)
            }
            const alone = lay([main], entries, { main: 30 })
            compare(alone.geometry[along], 200)
            for (const order of [0, 2]) {
                const tag = (vertical ? "vertical" : "horizontal") + ", order " + order
                const split = lay([main, { id: "added", order: order, padding: 60 }], entries, { main: 30 })
                compare(split.geometry.width, alone.geometry.width, tag)
                compare(split.geometry.height, alone.geometry.height, tag)
                compare(JSON.stringify(split.entries), JSON.stringify(alone.entries), tag)
                compare(split.segments.length, 2, tag)
                const added = split.segments.filter(function(run) { return run.id === "added" })[0]
                compare(added.indices.length, 0, tag)
                compare(added[along], 0, tag)
            }
            const added = { id: "added", order: 2 }
            compare(lay([main, added], entries, {}).geometry[along], 296, "a row of its own")
            compare(lay([main, added], entries).segments[1][axis], 208)
            compare(lay([main, added], [], { main: 0 }).segments[0][along], 88, "a bar with no icon at all")
        }
    }

    // An entry that stands elsewhere has no place in its segment: the row is
    // laid out as it is without that entry, and the others keep their numbers.
    function test_segmentGeometryLeavesOutAnEntryStandingElsewhere() {
        const definitions = [{ id: "first", order: 0, padding: 4 }, { id: "second", order: 1, padding: 20 }]
        const entries = ["first", "first", "second"].map(function(id) { return { segmentId: id } })
        const lay = function(list, hilt, skip) {
            return LayoutEngine.segmentGeometry(definitions, list, "horizontal", 40, 8, 1, 12, false, 0,
                                                "upright", "canonical", "bottom", undefined, undefined, hilt, skip)
        }
        for (const hilt of [null, { room: 120, segment: "" }, { room: 120, segment: "second" }]) {
            for (let skip = 0; skip < 3; ++skip) {
                const whole = lay(entries, hilt, skip)
                const without = lay(entries.filter(function(entry, index) { return index !== skip }), hilt)
                compare(whole.geometry.width, without.geometry.width)
                compare(whole.hiltAt, without.hiltAt)
                verify(whole.entries[skip] === undefined)
                for (let index = 0; index < 3; ++index) {
                    if (index === skip) continue
                    compare(whole.entries[index].x, without.entries[index > skip ? index - 1 : index].x)
                }
                compare(whole.segments[1].indices.length, skip === 2 ? 0 : 1)
            }
            compare(JSON.stringify(lay(entries, hilt, -1)), JSON.stringify(lay(entries, hilt)))
        }
    }

    // A hilt in the middle of the row keeps its room free of icons: as many
    // places on either side, all inside the panel, and no change without one.
    function test_aHiltPartsTheRow() {
        const size = 52, hilt = 190
        const lay = function(layout, count, room, travel) {
            const box = LayoutEngine.metrics(layout, count, size, 8, 1, layout === "arc" ? 400 : layout === "star" ? 190 : 150, 1, 12, layout === "vertical", 0, 6, undefined, room)
            const geometry = Object.assign({}, box, travel === undefined ? {} : { travel: travel })
            const middles = []
            for (let k = 0; k < count; ++k) {
                const entry = LayoutEngine.entryGeometry(layout, k, count, geometry, 0, 6, "upright", "canonical", "")
                verify(entry.x >= -0.5 && entry.y >= -0.5 && entry.x + size <= box.width + 0.5
                       && entry.y + size <= box.height + 0.5, layout + " " + count + ": icon " + k + " is inside")
                middles.push({ x: entry.x + size / 2, y: entry.y + size / 2 })
            }
            return { box: box, middles: middles }
        }
        for (const layout of ["horizontal", "vertical", "diagonal", "ribbon", "ring", "arc"]) {
            for (const count of [1, 2, 3, 4, 7]) {
                compare(JSON.stringify(lay(layout, count, 0)), JSON.stringify(lay(layout, count, undefined)),
                        layout + " " + count + ": no hilt, no change")
                const tag = layout + " " + count
                const parted = lay(layout, count, hilt)
                if (layout === "ring") {
                    // A closed path's hilt is where it starts.
                    const centre = { x: parted.box.width / 2, y: parted.box.height / 2 }
                    const start = lay(layout, count, 0).middles[0]
                    const from = Math.atan2(start.y - centre.y, start.x - centre.x)
                    for (const at of parted.middles) {
                        let turn = Math.abs(Math.atan2(at.y - centre.y, at.x - centre.x) - from)
                        turn = Math.min(turn, 2 * Math.PI - turn)
                        verify(turn * parted.box.radius >= hilt / 2 - 0.5, tag + ": clear of the hilt")
                    }
                    continue
                }
                const middle = { x: parted.box.width / 2, y: parted.box.height / 2 }
                let before = 0
                for (const at of parted.middles) {
                    const away = layout === "vertical" ? at.y - middle.y : at.x - middle.x
                    // An arc's hilt is measured along the arc, a diagonal's along its slope.
                    const share = layout === "arc" ? 0.85 : layout === "diagonal" ? 0.78 / Math.hypot(0.78, 0.34) : 1
                    verify(Math.abs(away) >= hilt / 2 * share - 0.5, tag + ": clear of the hilt, " + away)
                    if (away < 0) ++before
                }
                compare(before, Math.ceil(count / 2), tag + ": as many on one side as on the other")
            }
        }
        // A star's hilt stands on the point its outline starts at.
        for (const count of [2, 8, 12, 16]) {
            compare(JSON.stringify(lay("star", count, 0)), JSON.stringify(lay("star", count, undefined)))
            const parted = lay("star", count, hilt)
            const tip = LayoutEngine.surface("star", parted.box, 0, 6).points[0]
            for (const at of parted.middles)
                verify(Math.hypot(at.x - tip.x, at.y - tip.y) >= hilt / 2 - 0.5, "star " + count + ": clear of the hilt")
        }
        // Travelled by a whole slot, the icons stand in each other's places.
        const places = function(travel) {
            return lay("ring", 4, hilt, travel).middles.map(function(at) {
                return Math.round(at.x) + "," + Math.round(at.y) }).sort().join(" ")
        }
        compare(places(1), places(0))
    }

    // Beside a hilt an open path's icons close up until they touch before any
    // is hidden, and none stands on the hilt, on a path too short for it either.
    function test_iconsBesideAHiltCloseUpBeforeAnyIsHidden() {
        const half = 2.1 * 52 / 1.7, hilt = 2 * half + 52 + 8
        const shown = function(layout, radius, count) {
            const box = LayoutEngine.metrics(layout, count, 52, 8, 1, radius, 1, 18, false, 0, 6, undefined, hilt)
            const track = LayoutEngine.pathSweeps[layout].sweep * Math.PI / 180 * radius, places = []
            for (let k = 0; k < count; ++k) {
                const entry = LayoutEngine.entryGeometry(layout, k, count, box, 0, 6, "upright", "canonical", "")
                if (entry.onTrack && entry.trackVisibility === 1) places.push(entry.pathProgress * track)
            }
            places.forEach(function(at, k) {
                const tag = layout + " " + radius + ", " + count + " icons: " + k
                verify(Math.abs(at - track / 2) >= Math.min(hilt, track) / 2 - 0.01, tag + " is off the hilt")
                verify(k === 0 || at - places[k - 1] >= 52 - 0.01, tag + " is beside the last")
            })
            compare(LayoutEngine.pathWindow(layout, count, box).windowed, places.length < count)
            return places.length
        }
        for (const row of [["fan", 150, 4], ["arc", 150, 4], ["semicircle", 150, 6], ["radial", 150, 12], ["fan", 60, 2]]) {
            for (let count = 1; count <= row[2] + 4; ++count)
                compare(shown(row[0], row[1], count), Math.min(count, row[2]), row[0] + " " + row[1] + ", " + count + " icons")
        }
    }

    // A row turned by a layout angle turns about its middle: it stays in its
    // box and on the line drawn under it, whatever the layout.
    function test_aTurnedRowStaysInItsBox() {
        const size = 52, count = 9
        for (const layout of ["horizontal", "vertical", "diagonal", "ribbon", "horizontal-curve", "vertical-curve",
                              "grid", "floating", "arc", "semicircle", "fan"]) {
            const plain = LayoutEngine.metrics(layout, count, size, 8, 1, 190, 2, 18, false, 0, 6)
            for (const angle of [30, 45, 90, -120, 180]) {
                const box = LayoutEngine.metrics(layout, count, size, 8, 1, 190, 2, 18, false, angle, 6)
                const cos = Math.cos(angle * Math.PI / 180), sin = Math.sin(angle * Math.PI / 180)
                for (let k = 0; k < count; ++k) {
                    const tag = layout + " turned by " + angle + ": " + k
                    const at = LayoutEngine.entryGeometry(layout, k, count, plain, 0, 6, "upright", "canonical", "")
                    const place = LayoutEngine.entryGeometry(layout, k, count, box, angle, 6, "upright", "canonical", "")
                    const x = at.x + size / 2 - plain.width / 2, y = at.y + size / 2 - plain.height / 2
                    // (The box is a whole number of pixels.)
                    fuzzyCompare(place.x + size / 2 - box.width / 2, x * cos - y * sin, 1, tag)
                    fuzzyCompare(place.y + size / 2 - box.height / 2, x * sin + y * cos, 1, tag)
                    verify(place.x >= -1 && place.y >= -1 && place.x + size <= box.width + 1
                           && place.y + size <= box.height + 1, tag + " is inside")
                }
                const line = LayoutEngine.surface(layout, plain, 0, 6).points
                const turned = LayoutEngine.surface(layout, box, angle, 6).points
                compare(turned.length, line.length)
                for (const k of [0, line.length - 1]) {
                    const x = line[k].x - plain.width / 2, y = line[k].y - plain.height / 2
                    fuzzyCompare(turned[k].x - box.width / 2, x * cos - y * sin, 1, layout + ": the line turned by " + angle)
                    fuzzyCompare(turned[k].y - box.height / 2, x * sin + y * cos, 1, layout + ": the line turned by " + angle)
                }
            }
        }
    }

    // A vertical curve too short for its row, with a hilt in it or without,
    // grows with its icons; with room enough it is as high as it is wide.
    function test_aFullVerticalCurveKeepsTheHiltClear() {
        const size = 52, hilt = 190
        const lay = function(count, room) {
            const box = LayoutEngine.metrics("vertical-curve", count, size, 8, 1, 190, 1, 12, false, 0, 6, undefined, room)
            const middles = []
            for (let k = 0; k < count; ++k)
                middles.push(LayoutEngine.entryGeometry("vertical-curve", k, count, box, 0, 6, "upright", "canonical", "").y + size / 2)
            return { box: box, middles: middles }
        }
        for (const count of [2, 4, 5, 6, 9, 12]) {
            const parted = lay(count, hilt)
            const plain = lay(count, 0)
            compare(plain.box.height, Math.max(plain.box.width, count * 60 - 8 + 24), count + " icons without a hilt")
            for (let k = 1; k < count; ++k)
                verify(plain.middles[k] - plain.middles[k - 1] >= 60 - 0.5, count + " icons without a hilt: " + k + " is beside the last")
            verify(plain.middles[count - 1] <= plain.box.height - 12 - size / 2 + 0.5, count + " icons without a hilt are inside")
            compare(parted.box.height > parted.box.width, count > 4, count + " icons")
            for (let k = 0; k < count; ++k) {
                verify(Math.abs(parted.middles[k] - parted.box.height / 2) >= hilt / 2 - 0.6, count + " icons: " + k + " is clear")
                verify(k === 0 || parted.middles[k] - parted.middles[k - 1] >= size, count + " icons: " + k + " is beside the last")
            }
            verify(parted.middles[0] >= 12 + size / 2 - 0.5
                   && parted.middles[count - 1] <= parted.box.height - 12 - size / 2 + 0.5, count + " icons are inside")
            // Turned by a layout angle as well.
            for (const angle of [30, 45, 90, -120, 180]) {
                const box = LayoutEngine.metrics("vertical-curve", count, size, 8, 1, 190, 1, 12, false, angle, 6, undefined, hilt)
                for (let k = 0; k < count; ++k) {
                    const place = LayoutEngine.entryGeometry("vertical-curve", k, count, box, angle, 6, "upright", "canonical", "")
                    const tag = count + " icons turned by " + angle + ": " + k
                    verify(Math.hypot(place.x + size / 2 - box.width / 2, place.y + size / 2 - box.height / 2)
                           >= hilt / 2 - 0.6, tag + " is clear")
                    verify(place.x >= -0.5 && place.y >= -0.5 && place.x + size <= box.width + 0.5
                           && place.y + size <= box.height + 0.5, tag + " is inside")
                }
            }
        }
    }

    // A Möbius strip's hilt lies where its loops cross. The icons beside it
    // stand off it on a full strip too, the others of their loop closing up,
    // and nothing moves where there is room, or no hilt.
    function test_aFullMobiusStripKeepsTheHiltClear() {
        const size = 52, half = 64, hilt = 2 * half + size + 8
        const lay = function(count, radius, room, travel) {
            const box = LayoutEngine.metrics("mobius", count, size, 8, 1, radius, 1, 12, false, 0, 6, undefined, room)
            const geometry = Object.assign({}, box, { travel: travel || 0 }), places = []
            for (let k = 0; k < count; ++k)
                places.push(LayoutEngine.entryGeometry("mobius", k, count, geometry, 0, 6, "upright", "canonical", "").pathProgress)
            return places
        }
        const perRadius = LayoutEngine.mobiusLength() * LayoutEngine.mobiusReach
        for (let count = 6; count <= 14; ++count) {
            // The smallest radius a panel with so many icons takes.
            const radius = Math.ceil((count + 2) * (size + 16) / (0.95 * perRadius)), line = perRadius * radius
            const places = lay(count, radius, hilt)
            for (let k = 0; k < count; ++k) {
                const off = Math.min(places[k], 1 - places[k]) * line
                verify(off >= half + size / 2, count + " icons: " + k + " is " + off + " from the hilt's middle")
                verify(k === 0 || (places[k] - places[k - 1]) * line >= size - 0.01, count + " icons: " + k + " is beside the last")
            }
            const slots = function(list) {
                return list.map(function(at) { return Math.round(at * 1e6) }).sort().join(" ") }
            compare(slots(lay(count, radius, hilt, 1)), slots(places), count + " icons, a slot on")
            compare(JSON.stringify(lay(count, radius, 0)), JSON.stringify(lay(count, radius, undefined)))
            compare(JSON.stringify(lay(count, 2 * radius, hilt)), JSON.stringify(lay(count, 2 * radius, 0)),
                    count + " icons with room")
        }
    }

    // A spiral is as long as its icons need, so it shows every one of them at
    // every layout scale, however the length and the icons' size round.
    function test_aSpiralShowsEveryIconAtEveryScale() {
        const missing = []
        for (const size of [16, 32, 52, 72]) {
            for (let step = 10; step <= 50; ++step) {
                const scale = step * 0.05
                for (let count = 2; count <= 20; ++count) {
                    const geometry = LayoutEngine.metrics("spiral", count, size, 8, scale, 150, 1, 12, false, 0, 6)
                    const window = LayoutEngine.pathWindow("spiral", count, geometry)
                    const last = LayoutEngine.entryGeometry("spiral", count - 1, count, geometry, 0, 6, "upright", "canonical", "")
                    if (window.windowed || window.capacity !== count || !last.onTrack || last.trackVisibility !== 1)
                        missing.push(count + " icons of " + size + " at " + scale.toFixed(2))
                }
            }
        }
        compare(missing.join(", "), "")
    }

    // However many times a spiral goes round, its line is as fine as a
    // ring's, whose pieces turn by 5 degrees (a little more near its middle,
    // where it winds outwards fastest).
    function test_aSpiralsLineIsAsFineAsARings() {
        for (const count of [1, 2, 6, 16, 40]) {
            const points = LayoutEngine.surface("spiral", LayoutEngine.metrics("spiral", count, 52, 8, 1, 150, 1, 12, false, 0, 6), 0, 6).points
            let sharpest = 0
            for (let i = 1; i < points.length - 1; ++i) {
                const before = Math.atan2(points[i].y - points[i - 1].y, points[i].x - points[i - 1].x)
                const after = Math.atan2(points[i + 1].y - points[i].y, points[i + 1].x - points[i].x)
                sharpest = Math.max(sharpest, Math.abs(Math.atan2(Math.sin(after - before), Math.cos(after - before))))
            }
            verify(sharpest * 180 / Math.PI <= 6, count + " icons: " + sharpest * 180 / Math.PI)
        }
    }

    // A spiral grows until its two nearest icons stand an icon apart, moving
    // along it too; one with room enough keeps the radius it is set to.
    function test_aFullSpiralGrowsWithItsIcons() {
        for (const size of [32, 52]) {
            for (const scale of [0.5, 1]) {
                for (const count of [1, 2, 8, 11, 12, 16, 20, 30]) {
                    const box = LayoutEngine.metrics("spiral", count, size, 8, scale, 150, 1, 12, false, 0, 6)
                    const icon = size * scale, tag = count + " icons of " + size + " at " + scale
                    for (const travel of [0, 0.5]) {
                        const geometry = Object.assign({}, box, { travel: travel }), middles = []
                        for (let k = 0; k < count; ++k) {
                            const entry = LayoutEngine.entryGeometry("spiral", k, count, geometry, 0, 6, "upright", "canonical", "")
                            if (entry.onTrack) middles.push({ x: entry.x + icon / 2, y: entry.y + icon / 2 })
                            verify(!entry.onTrack || (entry.x >= -0.5 && entry.y >= -0.5 && entry.x + icon <= box.width + 0.5
                                                      && entry.y + icon <= box.height + 0.5), tag + ": icon " + k + " is inside")
                        }
                        let nearest = Infinity
                        for (let a = 0; a < middles.length; ++a)
                            for (let b = a + 1; b < middles.length; ++b)
                                nearest = Math.min(nearest, Math.hypot(middles[a].x - middles[b].x, middles[a].y - middles[b].y))
                        verify(nearest >= icon - 0.01, tag + ": " + nearest + " px apart")
                        if (box.radius > 150 * scale && travel === 0)
                            fuzzyCompare(nearest, icon, 0.01, tag + ": no larger than it needs")
                    }
                    if (count <= 11) compare(box.radius, 150 * scale, tag)
                    if (size === 52 && count >= 12) verify(box.radius > 150 * scale, tag)
                    compare(box.width, Math.ceil(2 * box.radius + icon + 24), tag)
                }
            }
        }
    }

    // A grid is as high as the rows its icons fill, however many are set.
    function test_aGridIsAsHighAsItsFilledRows() {
        for (const layout of ["grid", "floating"]) {
            for (const row of [[1, 2, 1], [4, 3, 2], [5, 4, 3], [6, 4, 3], [6, 8, 6], [3, 8, 3], [6, 2, 2], [9, 3, 3], [0, 2, 1]]) {
                const count = row[0], tag = layout + ", " + count + " icons, " + row[1] + " rows"
                const box = LayoutEngine.metrics(layout, count, 52, 8, 1, 150, row[1], 18, false, 0, 6)
                compare(box.height, row[2] * 60 - 8 + 36, tag)
                // Where a Floating panel's icons stand before they are shifted
                // a little out of line.
                const places = Object.assign({}, box, { layout: "grid" })
                let lowest = 0
                for (let k = 0; k < count; ++k) {
                    const entry = LayoutEngine.entryGeometry("grid", k, count, places, 0, 6, "upright", "canonical", "")
                    verify(entry.x >= 18 && entry.x + 52 <= box.width - 18, tag + ": " + k)
                    lowest = Math.max(lowest, entry.y + 52)
                }
                if (count > 0) compare(lowest, box.height - 18, tag + ": no empty row below")
            }
        }
    }

    // In a row of segments the hilt parts the one named, or the one the row's
    // middle lies in, and the row says where it is.
    function test_aHiltPartsOneSegment() {
        const segments = [{ id: "one", order: 0, padding: 4, spacing: 2 }, { id: "two", order: 1, padding: 4, spacing: 2 }]
        const entries = [{ segmentId: "one" }, { segmentId: "two" }, { segmentId: "two" }, { segmentId: "two" }]
        for (const vertical of [false, true]) {
            const axis = vertical ? "y" : "x"
            const split = function(hilt) {
                return LayoutEngine.segmentGeometry(segments, entries, vertical ? "vertical" : "horizontal", 40, 8, 1, 12,
                    vertical, 0, "upright", "canonical", "bottom", {}, undefined, hilt)
            }
            const plain = split(null)
            compare(plain.hiltAt, -1)
            compare(JSON.stringify(split({ room: 0, segment: "" })), JSON.stringify(plain))
            for (const named of ["", "one", "two"]) {
                const parted = split({ room: 160, segment: named })
                verify(parted.hiltAt > 0, named)
                for (const entry of parted.entries)
                    verify(Math.abs(entry[axis] + 20 - parted.hiltAt) >= 79.5, "'" + named + "': clear of the hilt")
                const run = parted.segments[named === "one" ? 0 : 1]
                const from = run[axis], to = from + (vertical ? run.height : run.width)
                verify(parted.hiltAt > from && parted.hiltAt < to, "'" + named + "': in its segment")
            }
            // Slid out of the middle it stands after so many of a segment's
            // icons, or of the whole row's.
            for (const slid of [{ segment: "two", before: 1, gap: 1 }, { segment: "two", before: 2, gap: 2 },
                                { segment: "", before: 2, gap: 1 }, { segment: "", before: 3, gap: 2 },
                                { segment: "", before: 1, gap: 1 }]) {
                const tag = JSON.stringify(slid)
                const parted = split({ room: 160, segment: slid.segment, before: slid.before })
                const last = parted.entries[slid.gap][axis] + 20, next = parted.entries[slid.gap + 1][axis] + 20
                fuzzy(next - last, 160, tag)
                fuzzy(parted.hiltAt, (last + next) / 2, tag + ": half way between them")
                const middle = split({ room: 160, segment: "two" }).geometry
                compare(vertical ? parted.geometry.height : parted.geometry.width,
                        (vertical ? middle.height : middle.width) - 42, tag + ": no place left empty")
            }
        }
    }

    // A row with a hilt slid out of its middle: so many entries before it, the
    // rest after it, and as long wherever it stands.
    function test_aRowPartedRoundASlidHilt() {
        const row = function(count, before) {
            const box = LayoutEngine.metrics("horizontal", count, 40, 8, 1, 0, 1, 12, false, 0, 6, undefined, 200, before)
            return { box: box, at: Array.from({ length: count }, function(unused, index) {
                return LayoutEngine.entryGeometry("horizontal", index, count, box, 0, 6, "upright", "canonical", "bottom").x + 20 }) }
        }
        for (const count of [2, 5, 8]) {
            for (let before = 1; before < count; ++before) {
                const tag = count + " icons, " + before + " before it"
                const made = row(count, before)
                for (let index = 1; index < count; ++index)
                    fuzzy(made.at[index] - made.at[index - 1], index === before ? 200 : 48, tag + ": " + index)
                fuzzy(made.at[0] - 20, 12, tag)
                fuzzy(made.box.width - made.at[count - 1] - 20, 12, tag + ": the row ends with its last icon")
            }
        }
        compare(row(8, 4).box.width, row(8, -1).box.width, "in the middle it is the same row")
        compare(row(8, 4).at, row(8, -1).at)
    }

    // A row that runs back: its first segment and first icon at the end, each
    // segment's own icons too, and where a bar places the segments the places
    // say which stands where.
    function test_segmentsRunningBack() {
        const segments = [{ id: "one", order: 0 }, { id: "two", order: 1 }]
        const entries = [{ segmentId: "one" }, { segmentId: "one" }, { segmentId: "two" }, { segmentId: "two" }, { segmentId: "two" }]
        const laid = function(vertical, places, back) {
            const made = LayoutEngine.segmentGeometry(segments, entries, vertical ? "vertical" : "horizontal", 40, 8, 1, 12,
                vertical, 0, "upright", "canonical", vertical ? "left" : "bottom", places || {}, undefined, null, -1, back)
            return { long: vertical ? made.geometry.height : made.geometry.width,
                     runs: made.segments.map(function(run) { return run.id }),
                     at: made.entries.map(function(entry) { return vertical ? entry.y : entry.x }) }
        }
        for (const vertical of [false, true]) {
            const row = laid(vertical), back = laid(vertical, null, true)
            compare(row.runs, ["one", "two"])
            compare(back.runs, ["two", "one"])
            compare(back.long, row.long)
            row.at.forEach(function(at, index) { fuzzy(back.at[index], row.long - at - 40, "icon " + index) })
            // The first segment is told to stand after the second.
            const placed = laid(vertical, { one: 300, two: 20 }, true)
            compare(placed.runs, ["two", "one"])
            fuzzy(placed.at[4], 12, "the second segment's last icon comes first")
            fuzzy(placed.at[2] - placed.at[4], 96)
            fuzzy(placed.at[1] - placed.at[4], 280)
            fuzzy(placed.at[0] - placed.at[1], 48)
        }
    }

    // However many segments, they stand in their order, on a bar that runs back
    // in the opposite one; those a bar has given no place follow the others so.
    function test_manySegmentsKeepTheirOrder() {
        for (let count = 2; count <= 16; ++count) {
            const segments = Array.from({ length: count }, (_, index) => ({ id: "s" + index, order: index }))
            const entries = segments.map(segment => ({ segmentId: segment.id })), listed = segments.map(segment => segment.id)
            const runs = (places, back) => LayoutEngine.segmentGeometry(segments, entries, "horizontal", 40, 8, 1, 12, false, 0,
                "upright", "canonical", "bottom", places, undefined, null, -1, back).segments.map(run => run.id)
            compare(runs({}), listed)
            compare(runs(undefined), listed)
            compare(runs({}, true), listed.slice().reverse())
            const last = listed[count - 1]
            compare(runs({ [last]: 20 }), [last].concat(listed.slice(0, -1)))
        }
    }

    // Places are never smaller than 16 px, unless the caller names a smaller
    // smallest one: an edge panel's row, drawn to fit its panel.
    function test_theSmallestPlaceIsTheCallers() {
        const at = function(scale, smallest) {
            return LayoutEngine.metrics("horizontal", 10, 40, 8, scale, 0, 1, 12, false, 0, 6, smallest)
        }
        compare(at(0.2).iconSize, 16)
        compare(at(0.2, undefined).iconSize, 16)
        fuzzy(at(0.2, 1).iconSize, 8, "a smaller place")
        compare(at(0.2, 1).width, Math.ceil(10 * 8 + 9 * 1.6 + 24))
        compare(at(1, 1).iconSize, 40, "at full size nothing changes")
        compare(at(0.2, NaN).iconSize, 16)
        const segments = [{ id: "one", order: 0, padding: 4, spacing: 2 }, { id: "two", order: 1, padding: 4, spacing: 2 }]
        const entries = [{ segmentId: "one" }, { segmentId: "two" }, { segmentId: "two" }]
        const split = function(smallest) {
            return LayoutEngine.segmentGeometry(segments, entries, "horizontal", 40, 8, 0.2, 12, false, 0,
                                                "upright", "canonical", "bottom", {}, smallest)
        }
        compare(split().segments[1].geometry.iconSize, 16)
        compare(split().geometry.iconSize, 16)
        fuzzy(split(1).segments[1].geometry.iconSize, 8, "a segment's smaller place")
        fuzzy(split(1).geometry.iconSize, 8, "the row's smaller place")
        verify(split(1).geometry.width < split().geometry.width)
    }

    function test_folderExpansionBoundsAndFallback() {
        for (const layout of ["fan", "grid", "arc", "ring"]) {
            for (const count of [0, 1, 8, 48]) {
                const value = LayoutEngine.expansionGeometry(layout, count, 48, 8, 120, 6)
                compare(value.count, count)
                compare(value.layout, layout)
                verify(!value.fallbackApplied)
                compare(JSON.stringify(value), JSON.stringify(
                    LayoutEngine.expansionGeometry(layout, count, 48, 8, 120, 6)))
                for (const point of value.entries)
                    verifyPointInside(point, value, layout + "/" + count)
            }
        }
        const invalid = LayoutEngine.expansionGeometry("legacy", Infinity, NaN, -5, Infinity, 0)
        compare(invalid.layout, "fan")
        verify(invalid.fallbackApplied)
        compare(invalid.fallbackReason, "unsupported-folder-layout")
        verify(isFinite(invalid.width) && isFinite(invalid.height))
        const bounded = LayoutEngine.expansionGeometry("grid", 500, 999, 999, -5, NaN)
        compare(bounded.count, 48)
        compare(bounded.iconSize, 128)
        for (const point of bounded.entries)
            verifyPointInside(point, bounded, "bounded")
        compare(JSON.stringify(LayoutEngine.expansionOffset("ring", 2, 8, 48, 8, 120, 3)),
                JSON.stringify(LayoutEngine.expansionOffset("circular", 2, 8, 48, 8, 120, 3)))
    }

    function test_folderNamesAndDensePagesFitOneScrollingAxis() {
        for (const layout of ["fan", "grid"]) {
            for (const maximumWidth of [160, 620]) {
                const value = LayoutEngine.expansionGeometry(layout, 48, 56, 12, 140, 7,
                    { maximumWidth: maximumWidth, labelWidth: 112, labelHeight: 36 })
                verify(value.width <= maximumWidth)
                compare(value.iconSize, 56, "glyphs retain their full size")
                verify(value.height > 420)
                for (const point of value.entries) {
                    verify(point.x >= 0 && point.x + value.cellWidth <= value.width)
                    verify(point.y >= 0 && point.y + value.cellHeight <= value.height)
                }
                if (layout === "fan") {
                    for (let i = 1; i < value.entries.length; ++i)
                        verify(value.entries[i].y - value.entries[i - 1].y >= value.cellHeight)
                }
            }
        }
    }

    function geometry(layout, count, angle) {
        return LayoutEngine.metrics(
            layout, count, 40, 8, 1, 120, 2, 12, false,
            angle === undefined ? 0 : angle, 6)
    }

    function livePosition(layout, index, count, value, angle, orientation) {
        return LayoutEngine.position(
            layout, index, count, value, angle || 0, 6,
            orientation || "upright", "live")
    }

    function runtimePosition(layout, index, count, value, angle, orientation) {
        return LayoutEngine.position(
            layout, index, count, value, angle || 0, 6,
            orientation || "upright", "runtime")
    }

    function fuzzy(actual, expected, message) {
        verify(Math.abs(actual - expected) <= 0.0001,
               message + ": actual=" + actual + " expected=" + expected)
    }

    function verifyPointInside(point, value, message) {
        fuzzy(Math.max(0, point.x), point.x, message + " x lower bound")
        fuzzy(Math.max(0, point.y), point.y, message + " y lower bound")
        verify(point.x + value.iconSize <= value.width + 0.0001,
               message + " x upper bound")
        verify(point.y + value.iconSize <= value.height + 0.0001,
               message + " y upper bound")
    }

    function test_supportedLayoutsAreDeterministicAndBounded() {
        const layouts = [
            "horizontal", "vertical", "ring", "arc", "polygon", "fan",
            "spiral"
        ]
        for (const layout of layouts) {
            for (const count of [0, 1, 6]) {
                const value = geometry(layout, count)
                compare(JSON.stringify(geometry(layout, count)),
                        JSON.stringify(value), layout + " deterministic metrics")
                verify(value.width >= value.iconSize)
                verify(value.height >= value.iconSize)
                for (let index = 0; index < count; ++index) {
                    const point = livePosition(layout, index, count, value)
                    compare(JSON.stringify(
                                livePosition(layout, index, count, value)),
                            JSON.stringify(point),
                            layout + " deterministic position")
                    verifyPointInside(point, value,
                                      layout + "[" + index + "/" + count + "]")
                }
            }
        }
    }

    function test_frozenLegacyCompatibilityProfiles() {
        const polygon = LayoutEngine.metrics(
            "polygon", 4, 40, 8, 1, 120, 2, 12, false, 0, 4)
        compare(polygon.width, 304)
        compare(polygon.height, 304)

        const liveUpright = LayoutEngine.position(
            "polygon", 0, 4, polygon, 0, 4, "upright", "live")
        const liveTangent = LayoutEngine.position(
            "polygon", 0, 4, polygon, 0, 4, "tangent", "live")
        const runtimeTangent = LayoutEngine.position(
            "polygon", 0, 4, polygon, 0, 4, "tangent", "runtime")
        const runtimeRadial = LayoutEngine.position(
            "polygon", 0, 4, polygon, 0, 4, "radial", "runtime")
        compare(Math.round(liveUpright.x), 132)
        compare(Math.round(liveUpright.y), 12)
        // The settings truth contract: Panel Studio offers Icon path orientation on free panels,
        // whose applet uses the live profile, so a chosen orientation turns the
        // icon there too. It used to be ignored. Upright stays upright.
        compare(liveUpright.rotation, 0)
        compare(Math.round(liveTangent.rotation), 45)
        compare(Math.round(runtimeTangent.rotation), 45)
        compare(Math.round(runtimeRadial.rotation), -90)

        const arc = geometry("arc", 6)
        const liveArc = livePosition("arc", 2, 6, arc)
        const runtimeArc = runtimePosition("arc", 2, 6, arc)
        fuzzy(runtimeArc.y - liveArc.y, -arc.iconSize * 0.06,
              "legacy runtime arc offset")

        const fan = geometry("fan", 6)
        const liveFan = livePosition("fan", 2, 6, fan)
        const runtimeFan = runtimePosition("fan", 2, 6, fan)
        fuzzy(runtimeFan.y - liveFan.y, fan.iconSize * 0.10,
              "legacy runtime fan offset")

        const singleFan = geometry("fan", 1, 17)
        compare(runtimePosition(
                    "fan", 0, 1, singleFan, 17, "tangent").rotation, 17)
        // The live profile honours the orientation.
        compare(livePosition(
                    "fan", 0, 1, singleFan, 17, "tangent").rotation, 17)
    }

    function test_linearClosedAndSingleEntryBoundaries() {
        const horizontal = geometry("horizontal", 3)
        const horizontalFirst = livePosition(
            "horizontal", 0, 3, horizontal)
        const horizontalLast = livePosition(
            "horizontal", 2, 3, horizontal)
        compare(horizontalFirst.x, horizontal.padding)
        compare(horizontalFirst.y, horizontal.padding)
        compare(horizontalLast.x,
                horizontal.padding
                + 2 * (horizontal.iconSize + horizontal.spacing))

        const vertical = geometry("vertical", 3)
        const verticalFirst = livePosition("vertical", 0, 3, vertical)
        const verticalLast = livePosition("vertical", 2, 3, vertical)
        compare(verticalFirst.x, vertical.padding)
        compare(verticalFirst.y, vertical.padding)
        compare(verticalLast.y,
                vertical.padding + 2 * (vertical.iconSize + vertical.spacing))

        const ring = geometry("ring", 1)
        const only = livePosition("ring", 0, 1, ring)
        fuzzy(only.x + ring.iconSize / 2, ring.width / 2,
              "single ring entry x")
        fuzzy(only.y, ring.padding, "single ring entry y")

        const zero = geometry("horizontal", 0)
        const emptyResult = LayoutEngine.entryGeometry(
            "horizontal", 0, 0, zero, 0, 6, "upright", "canonical")
        compare(emptyResult.pathProgress, 0.5)
        verifyPointInside(emptyResult.position, zero, "zero-entry safe result")
    }

    function test_outputContractIsComplete() {
        const value = geometry("polygon", 4)
        const result = LayoutEngine.entryGeometry(
            "polygon", 1, 4, value, 0, 4, "tangent", "canonical")
        const repeated = LayoutEngine.entryGeometry(
            "polygon", 1, 4, value, 0, 4, "tangent", "canonical")
        compare(JSON.stringify(repeated), JSON.stringify(result))
        compare(result.position.x, result.x)
        compare(result.position.y, result.y)
        verify(isFinite(result.tangentAngle))
        fuzzy(Math.sqrt(result.outwardNormal.x * result.outwardNormal.x
                        + result.outwardNormal.y * result.outwardNormal.y),
              1, "normalized outward normal")
        verify(isFinite(result.outwardNormal.angle))
        compare(result.depthOrder,
                result.position.y + value.iconSize / 2)
        compare(result.scaleFactor, 1)
        compare(result.pathProgress, 0.25)
        compare(result.panelBounds.x, 0)
        compare(result.panelBounds.y, 0)
        compare(result.panelBounds.width, value.width)
        compare(result.panelBounds.height, value.height)
        compare(result.bounds.width, value.width)
        compare(result.safeInputRegion.width, value.width)
        compare(result.entryBounds.x, result.position.x)
        compare(result.entryBounds.y, result.position.y)
        compare(result.position3D, null)
        compare(result.orientation3D, null)
    }

    function test_surfaceAndThemeCompatibilityContract() {
        const hexagon = LayoutEngine.surface(
            "hexagon", geometry("hexagon", 6), 0, 6)
        compare(hexagon.closed, true)
        compare(hexagon.points.length, 6)

        const arc = LayoutEngine.surface("arc", geometry("arc", 6), 0, 6)
        compare(arc.closed, false)
        verify(arc.points.length > 20)

        const glass = LayoutEngine.themeStyle("glass", "", 52)
        const floating = LayoutEngine.themeStyle("floating-glass", "", 52)
        const plate = LayoutEngine.themeStyle("plate", "", 52)
        const pedestal = LayoutEngine.themeStyle("pedestal", "", 52)
        verify(glass.trackVisible)
        verify(floating.trackVisible)
        // Plate and Pedestal now draw solid textured bodies.
        verify(plate.trackVisible && plate.depth > 0)
        verify(pedestal.trackVisible && pedestal.depth > plate.depth)
        verify(glass.stroke !== floating.stroke)
        verify(glass.lineWidth !== plate.lineWidth)
        compare(LayoutEngine.themeStyle(
                    "glass", "#123456", 52).stroke, "#123456")
    }

    readonly property var pathLayouts: [
        "horizontal", "vertical", "diagonal", "circular", "ring", "ellipse",
        "radial", "polygon", "triangle", "square", "pentagon", "hexagon",
        "octagon", "star", "arc", "semicircle", "fan", "spiral", "ribbon",
        "horizontal-curve", "vertical-curve", "grid", "floating", "mobius"
    ]

    function collectNonFinite(value, path, problems) {
        if (value === null || value === undefined)
            return
        if (typeof value === "number") {
            if (!isFinite(value))
                problems.push(path)
            return
        }
        if (typeof value === "object") {
            for (const key of Object.keys(value))
                collectNonFinite(value[key], path + "." + key, problems)
        }
    }

    // No layout, entry count or hostile numeric input may
    // yield a non-finite coordinate, a zero-sized panel, a normal that is not
    // a unit vector, or an entry outside its unrotated panel.
    function test_degenerateInputsNeverProduceNonFiniteGeometry_data() {
        const hostile = [
            { tag: "nan", iconSize: NaN, spacing: NaN, scale: NaN, radius: NaN,
              rows: NaN, padding: NaN, angle: NaN, sides: NaN, inside: true },
            { tag: "infinite", iconSize: 40, spacing: 8, scale: 1,
              radius: Infinity, rows: 2, padding: 12, angle: Infinity, sides: 6,
              inside: true },
            { tag: "zero-negative", iconSize: 0, spacing: -4, scale: 0,
              radius: -50, rows: 0, padding: -3, angle: 0, sides: 1,
              inside: true },
            { tag: "huge-rotated", iconSize: 4096, spacing: 500, scale: 2.5,
              radius: 1e6, rows: 99, padding: 240, angle: 1e6, sides: 99,
              inside: false },
            { tag: "strings", iconSize: "48", spacing: undefined, scale: "x",
              radius: "150", rows: "2", padding: null, angle: "12", sides: "6",
              inside: false }
        ]
        const rows = []
        for (const layout of pathLayouts) {
            for (const count of [0, 1, 7, 24]) {
                for (const inputs of hostile) {
                    const row = Object.assign({}, inputs)
                    row.tag = layout + "/" + count + "/" + inputs.tag
                    row.layout = layout
                    row.count = count
                    rows.push(row)
                }
            }
        }
        return rows
    }

    function test_degenerateInputsNeverProduceNonFiniteGeometry(data) {
        const value = LayoutEngine.metrics(
            data.layout, data.count, data.iconSize, data.spacing, data.scale,
            data.radius, data.rows, data.padding, false, data.angle, data.sides)
        const problems = []
        collectNonFinite(value, "metrics", problems)
        compare(problems.join(","), "", "metrics carry a non-finite value")
        verify(value.width >= 1 && value.height >= 1, "panel has a size")
        verify(value.iconSize >= 16, "icon size floor")

        const surface = LayoutEngine.surface(
            data.layout, value, data.angle, data.sides)
        collectNonFinite(surface.points, "surface", problems)
        compare(problems.join(","), "", "surface carries a non-finite point")
        verify(surface.points.length >= 3, "surface has a path")

        for (let index = 0; index < Math.max(1, data.count); ++index) {
            const result = LayoutEngine.entryGeometry(
                data.layout, index, data.count, value, data.angle, data.sides,
                "upright", "canonical")
            collectNonFinite(result, "entry[" + index + "]", problems)
            compare(problems.join(","), "", "entry carries a non-finite value")
            verify(result.pathProgress >= 0 && result.pathProgress <= 1,
                   "progress stays in [0, 1]")
            fuzzy(Math.hypot(result.outwardNormal.x, result.outwardNormal.y), 1,
                  "outward normal is a unit vector")
            compare(result.rotation, 0, "upright entry has no rotation")
            if (data.inside)
                verifyPointInside(result.position, value,
                                  data.layout + "[" + index + "]")
        }
    }

    // Entry order follows index, positions are distinct, open and closed
    // paths advance in one direction, and the same input always yields the
    // same output.
    function test_entryOrderAndPathDirectionAreDeterministic_data() {
        return [
            { tag: "ring", layout: "ring", monotonic: true },
            { tag: "arc", layout: "arc", monotonic: true },
            { tag: "semicircle", layout: "semicircle", monotonic: true },
            { tag: "fan", layout: "fan", monotonic: true },
            { tag: "spiral", layout: "spiral", monotonic: true },
            { tag: "polygon", layout: "polygon", monotonic: false },
            { tag: "star", layout: "star", monotonic: false },
            { tag: "mobius", layout: "mobius", monotonic: false }
        ]
    }

    // A Möbius panel: its icons stand on the band's middle line (the surface
    // drawn under them), half on each loop, none where the loops cross, a
    // pitch apart; flat, the band is the ∞ drawn as one unbroken track;
    // turning carries the icons on round, through the crossing.
    function test_mobiusPanelHoldsItsIconsOnBothLoops() {
        const count = 8
        const value = geometry("mobius", count)
        const surface = LayoutEngine.surface("mobius", value, 0, 6)
        verify(surface.closed)
        verify(surface.widths === undefined && surface.over === undefined, "one track like a ring's")
        const half = surface.points.length / 2
        fuzzy(Math.hypot(surface.points[0].x - surface.points[half].x,
                         surface.points[0].y - surface.points[half].y), 0, "the loops cross in the middle")
        const centre = { x: value.width / 2, y: value.height / 2 }
        const nearestOnBand = function(point) {
            let best = Infinity
            for (const sample of surface.points)
                best = Math.min(best, Math.hypot(sample.x - point.x, sample.y - point.y))
            return best
        }
        const places = []
        for (let index = 0; index < count; ++index) {
            const result = LayoutEngine.entryGeometry("mobius", index, count, value, 0, 6, "upright", "canonical")
            const middle = { x: result.x + value.iconSize / 2, y: result.y + value.iconSize / 2 }
            verify(nearestOnBand(middle) < 2, "icon " + index + " on the band")
            verifyPointInside(result.position, value, "mobius[" + index + "]")
            places.push(middle)
        }
        compare(places.filter(function(point) { return point.x > centre.x }).length, count / 2, "half on each loop")
        const pitch = value.iconSize + value.spacing
        for (const point of places)
            verify(Math.hypot(point.x - centre.x, point.y - centre.y) > pitch * 0.7, "clear of the crossing")
        for (let a = 0; a < places.length; ++a)
            for (let b = a + 1; b < places.length; ++b)
                verify(Math.hypot(places[a].x - places[b].x, places[a].y - places[b].y) >= pitch - 0.5,
                       "icons " + a + " and " + b + " keep apart")
        // Half a slot on, each icon is on its way to the next place.
        const moving = Object.assign({}, value, { travel: 0.5 })
        const between = LayoutEngine.entryGeometry("mobius", 0, count, moving, 0, 6, "upright", "canonical")
        const middle = { x: between.x + value.iconSize / 2, y: between.y + value.iconSize / 2 }
        verify(nearestOnBand(middle) < 2, "still on the band")
        verify(Math.hypot(middle.x - places[0].x, middle.y - places[0].y) > 1, "moved on")
        // The band has one face: a lap on, an icon is back at its place on what
        // looks like the other side; the loop brings it back to its own.
        const face = function(travel) {
            return LayoutEngine.entryGeometry("mobius", 0, count, Object.assign({}, value, { travel: travel }),
                                              0, 6, "upright", "canonical").surfaceProgress
        }
        const loop = LayoutEngine.pathWindow("mobius", count, value).loop
        fuzzy(face(count), face(0) + 1, "a lap on")
        fuzzy(face(loop), face(0), "a whole loop on")
        compare(loop, 2 * count)
    }

    function test_entryOrderAndPathDirectionAreDeterministic(data) {
        const count = 6
        const value = geometry(data.layout, count)
        let previousProgress = -1
        let previousAngle = -Infinity
        const seen = []
        for (let index = 0; index < count; ++index) {
            const result = LayoutEngine.entryGeometry(
                data.layout, index, count, value, 0, 6, "upright", "canonical")
            verify(result.pathProgress > previousProgress,
                   data.layout + " progress increases with index")
            previousProgress = result.pathProgress
            const key = result.x.toFixed(3) + "," + result.y.toFixed(3)
            verify(!seen.includes(key), data.layout + " positions are distinct")
            seen.push(key)
            if (data.monotonic) {
                verify(result.outwardNormal.angle > previousAngle,
                       data.layout + " advances in one direction")
                previousAngle = result.outwardNormal.angle
            }
            const again = LayoutEngine.entryGeometry(
                data.layout, index, count, value, 0, 6, "upright", "canonical")
            compare(JSON.stringify(again), JSON.stringify(result))
        }
    }

    // Upright means upright for the canonical and live scenes even on paths
    // that carry a decorative tilt; tangent follows the path exactly.
    function test_configuredUprightIconsHaveNoRotation_data() {
        return [
            { tag: "ring", layout: "ring" },
            { tag: "arc", layout: "arc" },
            { tag: "fan", layout: "fan" },
            { tag: "spiral", layout: "spiral" },
            { tag: "ribbon", layout: "ribbon" },
            { tag: "floating", layout: "floating" },
            { tag: "ellipse", layout: "ellipse" }
        ]
    }

    function test_configuredUprightIconsHaveNoRotation(data) {
        const count = 5
        const value = geometry(data.layout, count, 23)
        for (let index = 0; index < count; ++index) {
            for (const profile of ["canonical", "live"]) {
                const upright = LayoutEngine.entryGeometry(
                    data.layout, index, count, value, 23, 6, "upright", profile)
                compare(upright.rotation, 0,
                        data.layout + "/" + profile + " upright rotation")
            }
            for (const profile of ["canonical", "live"]) {
                const tangent = LayoutEngine.entryGeometry(
                    data.layout, index, count, value, 23, 6, "tangent", profile)
                fuzzy(tangent.rotation, tangent.tangentAngle,
                      data.layout + "/" + profile + " tangent follows the path")
            }
        }
    }

    // The entry path and the surface drawn under it come from one sweep table,
    // so the first and last entries sit exactly on the surface's end points.
    function test_openPathsShareOneSweepWithTheirSurface_data() {
        return [
            { tag: "arc", layout: "arc" },
            { tag: "semicircle", layout: "semicircle" },
            { tag: "fan", layout: "fan" }
        ]
    }

    function test_openPathsShareOneSweepWithTheirSurface(data) {
        const count = 7
        const value = geometry(data.layout, count)
        const surface = LayoutEngine.surface(data.layout, value, 0, 6)
        const first = LayoutEngine.entryGeometry(
            data.layout, 0, count, value, 0, 6, "upright", "canonical")
        const last = LayoutEngine.entryGeometry(
            data.layout, count - 1, count, value, 0, 6, "upright", "canonical")
        const startPoint = surface.points[0]
        const endPoint = surface.points[surface.points.length - 1]
        fuzzy(first.x + value.iconSize / 2, startPoint.x, data.layout + " start x")
        fuzzy(first.y + value.iconSize / 2, startPoint.y, data.layout + " start y")
        fuzzy(last.x + value.iconSize / 2, endPoint.x, data.layout + " end x")
        fuzzy(last.y + value.iconSize / 2, endPoint.y, data.layout + " end y")
    }

    // ---- Baked 2.5D anchor tracks -------------------------------------

    function ringTrack(overrides) {
        const result = {
            id: "ring-track",
            shape: "ellipse",
            center: { x: 600, y: 300 },
            radiusX: 450,
            radiusY: 160,
            startDegrees: 0,
            sweepDegrees: 360,
            sides: 8,
            depth: { farScale: 0.6, nearScale: 1.0, occlusionDepth: 0.5 },
            tilt: { minimumDegrees: -12, maximumDegrees: 12, defaultDegrees: 0 }
        }
        const additions = overrides || ({})
        for (const key of Object.keys(additions))
            result[key] = additions[key]
        return result
    }

    function trackMetrics(track, count, radius, tilt) {
        return LayoutEngine.trackMetrics(
            track, 1200, 600, count, 48, 10,
            radius === undefined ? 450 : radius, tilt)
    }

    // Criterion: depth scale and order are deterministic, and an icon's size
    // follows how far down the perspective path it sits.
    function test_trackDepthScaleAndOrderAreDeterministic() {
        const track = ringTrack()
        const count = 8
        const metrics = trackMetrics(track, count)
        let previousDepth = -1
        const first = LayoutEngine.trackEntryGeometry(
            track, 0, count, metrics, 0, "upright")
        compare(first.depth, 0, "the first entry sits at the far edge")
        fuzzy(first.scaleFactor, 0.6, "far entries take the declared far scale")

        for (let index = 0; index < count; ++index) {
            const entry = LayoutEngine.trackEntryGeometry(
                track, index, count, metrics, 0, "upright")
            const repeat = LayoutEngine.trackEntryGeometry(
                track, index, count, metrics, 0, "upright")
            compare(entry.depth, repeat.depth, "depth is repeatable")
            compare(entry.x, repeat.x, "position is repeatable")
            verify(entry.depth >= 0 && entry.depth <= 1, "depth stays normalized")
            verify(entry.scaleFactor >= 0.6 - 0.0001
                   && entry.scaleFactor <= 1 + 0.0001,
                   "scale stays inside the declared range")
            compare(entry.depthOrder, entry.depth, "depth drives draw order")
            compare(entry.inFront, entry.depth >= 0.5,
                    "occlusion depth decides which side an entry passes")
            compare(entry.rotation, 0, "an upright entry has no rotation")
            if (index <= count / 2)
                verify(entry.depth >= previousDepth, "depth advances downwards")
            previousDepth = entry.depth
        }

        const nearest = LayoutEngine.trackEntryGeometry(
            track, count / 2, count, metrics, 0, "upright")
        compare(nearest.depth, 1, "the opposite entry sits at the near edge")
        fuzzy(nearest.scaleFactor, 1, "near entries take the declared near scale")
        verify(nearest.entryBounds.width > first.entryBounds.width,
               "a near icon is drawn larger than a far one")
    }

    // Criterion: every entry and the platform fit inside the reported box, at
    // several radii and entry counts.
    function test_trackSceneBoxContainsPlatformAndEveryEntry_data() {
        const rows = []
        for (const count of [0, 1, 3, 12, 24]) {
            for (const radius of [120, 450, 900]) {
                rows.push({ tag: count + "@" + radius,
                            count: count, radius: radius })
            }
        }
        return rows
    }

    function test_trackSceneBoxContainsPlatformAndEveryEntry(data) {
        const track = ringTrack()
        const metrics = trackMetrics(track, data.count, data.radius)
        verify(metrics.width >= 1 && metrics.height >= 1, "the box has a size")
        verify(metrics.platform.x >= -0.0001
               && metrics.platform.y >= -0.0001
               && metrics.platform.x + metrics.platform.width
                   <= metrics.width + 0.0001
               && metrics.platform.y + metrics.platform.height
                   <= metrics.height + 0.0001,
               "the drawn platform fits the box")
        for (let index = 0; index < data.count; ++index) {
            const entry = LayoutEngine.trackEntryGeometry(
                track, index, data.count, metrics, 0, "upright")
            const bounds = entry.entryBounds
            verify(bounds.x >= -0.0001 && bounds.y >= -0.0001
                   && bounds.x + bounds.width <= metrics.width + 0.0001
                   && bounds.y + bounds.height <= metrics.height + 0.0001,
                   "entry " + index + " fits the box")
        }
    }

    // Criterion: hostile inputs never produce non-finite geometry.
    function test_trackDegenerateInputsStayFinite_data() {
        return [
            { tag: "nan", track: { shape: "ellipse", center: { x: NaN, y: NaN },
                                   radiusX: NaN, radiusY: NaN,
                                   startDegrees: NaN, sweepDegrees: NaN,
                                   sides: NaN,
                                   depth: { farScale: NaN, nearScale: NaN,
                                            occlusionDepth: NaN } },
              count: 5, radius: NaN },
            { tag: "infinite", track: { shape: "arc", center: { x: 0, y: 0 },
                                        radiusX: Infinity, radiusY: Infinity,
                                        startDegrees: Infinity,
                                        sweepDegrees: Infinity, sides: 8,
                                        depth: { farScale: 0.5, nearScale: 1,
                                                 occlusionDepth: 0.5 } },
              count: 3, radius: Infinity },
            { tag: "zero-negative", track: { shape: "polygon",
                                             center: { x: -10, y: -10 },
                                             radiusX: 0, radiusY: -5,
                                             startDegrees: 0, sweepDegrees: 0,
                                             sides: 1,
                                             depth: { farScale: -1,
                                                      nearScale: -2,
                                                      occlusionDepth: -3 } },
              count: 4, radius: -50 },
            { tag: "strings", track: { shape: "wobble", center: { x: "600", y: "300" },
                                       radiusX: "450", radiusY: "160",
                                       startDegrees: "x", sweepDegrees: "y",
                                       sides: "8",
                                       depth: { farScale: "a", nearScale: "b",
                                                occlusionDepth: "c" } },
              count: 6, radius: "450" },
            { tag: "empty", track: {}, count: 2, radius: 300 }
        ]
    }

    function test_trackDegenerateInputsStayFinite(data) {
        const metrics = trackMetrics(data.track, data.count, data.radius)
        const problems = []
        collectNonFinite(metrics, "metrics", problems)
        compare(problems.join(","), "", "metrics carry a non-finite value")
        verify(metrics.width >= 1 && metrics.height >= 1, "the box has a size")
        for (let index = 0; index < data.count; ++index) {
            const entry = LayoutEngine.trackEntryGeometry(
                data.track, index, data.count, metrics, 0, "upright")
            collectNonFinite(entry, "entry[" + index + "]", problems)
            compare(problems.join(","), "", "entry carries a non-finite value")
            verify(entry.pathProgress >= 0 && entry.pathProgress <= 1,
                   "progress stays in [0, 1]")
            fuzzy(Math.hypot(entry.outwardNormal.x, entry.outwardNormal.y), 1,
                  "outward normal is a unit vector")
            verify(entry.scaleFactor > 0, "scale stays positive")
        }
    }

    // Criterion: a closed track turns with the scene; an open one does not,
    // because sweeping an arc would carry entries off the drawn platform.
    function test_closedTracksRotateAndOpenTracksDoNot() {
        const ring = ringTrack()
        verify(LayoutEngine.trackSupportsRotation(ring), "a ring turns")
        verify(LayoutEngine.trackSupportsRotation(
                   ringTrack({ shape: "polygon" })), "a polygon turns")
        verify(!LayoutEngine.trackSupportsRotation(
                   ringTrack({ shape: "arc", sweepDegrees: 140 })),
               "an arc does not turn")

        const metrics = trackMetrics(ring, 6)
        const resting = LayoutEngine.trackEntryGeometry(
            ring, 0, 6, metrics, 0, "upright")
        const turned = LayoutEngine.trackEntryGeometry(
            ring, 0, 6, metrics, 90, "upright")
        verify(Math.abs(turned.x - resting.x) > 1, "a turned ring moves")
        const full = LayoutEngine.trackEntryGeometry(
            ring, 0, 6, metrics, 360, "upright")
        fuzzy(full.x, resting.x, "a full turn returns to the start")

        const arc = ringTrack({ shape: "arc", sweepDegrees: 140 })
        const arcMetrics = trackMetrics(arc, 6)
        const arcResting = LayoutEngine.trackEntryGeometry(
            arc, 0, 6, arcMetrics, 0, "upright")
        const arcTurned = LayoutEngine.trackEntryGeometry(
            arc, 0, 6, arcMetrics, 90, "upright")
        compare(arcTurned.x, arcResting.x, "an open track ignores rotation")
    }

    // Criterion: tilt is bounded by the theme and moves the platform and the
    // track together, so icons keep sitting on the artwork.
    function test_tiltIsClampedAndMovesPlatformWithTrack() {
        const track = ringTrack()
        const level = trackMetrics(track, 6, 450, 0)
        const tilted = trackMetrics(track, 6, 450, 12)
        const beyond = trackMetrics(track, 6, 450, 900)
        const flat = trackMetrics(track, 6, 450, -900)

        verify(tilted.tiltFactor > level.tiltFactor, "a positive tilt opens up")
        compare(beyond.tiltFactor, tilted.tiltFactor,
                "a tilt beyond the declared maximum is clamped to it")
        verify(flat.tiltFactor < level.tiltFactor,
               "a negative tilt flattens within the declared minimum")
        verify(flat.tiltFactor > 0, "a clamped tilt stays usable")

        fuzzy(tilted.radiusY / level.radiusY, tilted.tiltFactor,
              "the track radius takes the tilt factor")
        fuzzy(tilted.platform.height / level.platform.height,
              tilted.tiltFactor, "the platform takes the same tilt factor")
        compare(tilted.radiusX, level.radiusX, "tilt leaves the width alone")

        const untiltable = ringTrack({ tilt: undefined })
        compare(trackMetrics(untiltable, 6, 450, 30).tiltFactor, 1,
                "a theme that declares no tilt does not tilt")
    }

    // Criterion: the logical order the accessibility tree walks is the entry
    // order, whatever the depth order draws first.
    function test_logicalOrderIsIndependentOfDepthOrder() {
        const track = ringTrack()
        const count = 8
        const metrics = trackMetrics(track, count)
        const progress = []
        for (let index = 0; index < count; ++index) {
            const entry = LayoutEngine.trackEntryGeometry(
                track, index, count, metrics, 0, "upright")
            progress.push(entry.pathProgress)
        }
        for (let index = 1; index < progress.length; ++index) {
            verify(progress[index] > progress[index - 1],
                   "entry " + index + " follows its predecessor on the path")
        }
    }

    // ---- Tracks, spacing and overcrowded curves ------------------------

    // The Blue Ring platform as shipped: artwork 1200 x 600, track radius
    // 446 x 163. A panel draws it at radius 300 with icon 52 and padding 18.
    function platformRingTrack() {
        return ringTrack({
            radiusX: 446, radiusY: 163,
            depth: { farScale: 0.62, nearScale: 1.0, occlusionDepth: 0.62 },
            tilt: { minimumDegrees: -10, maximumDegrees: 10, defaultDegrees: 0 }
        })
    }

    function entryCentre(entry) {
        return { x: entry.entryBounds.x + entry.entryBounds.width / 2,
                 y: entry.entryBounds.y + entry.entryBounds.height / 2 }
    }

    // Criterion: an entry stands on the track the platform is drawn for. The
    // scene box offset is applied once, whatever padding the panel has.
    function test_trackEntriesStandOnThePlatformTrack_data() {
        return [
            { tag: "ring-300-padding-18", padding: 18, radius: 300, count: 6 },
            { tag: "no-padding", padding: 0, radius: 300, count: 6 },
            { tag: "enlarged-padding-40", padding: 40, radius: 520, count: 9 }
        ]
    }

    function test_trackEntriesStandOnThePlatformTrack(data) {
        const track = platformRingTrack()
        const metrics = LayoutEngine.trackMetrics(
            track, 1200, 600, data.count, 52, data.padding, data.radius)
        const scale = data.radius / 446
        fuzzy(metrics.center.x - metrics.platform.x, 600 * scale,
              "the track centre sits on the artwork's own centre in x")
        fuzzy(metrics.center.y - metrics.platform.y, 300 * scale,
              "the track centre sits on the artwork's own centre in y")
        for (let index = 0; index < data.count; ++index) {
            const entry = LayoutEngine.trackEntryGeometry(
                track, index, data.count, metrics, 0, "upright")
            const centre = entryCentre(entry)
            const radians = (index / data.count * 360 - 90) * Math.PI / 180
            fuzzy(centre.x, metrics.center.x + Math.cos(radians) * metrics.radiusX,
                  "entry " + index + " x is on the platform track")
            fuzzy(centre.y, metrics.center.y + Math.sin(radians) * metrics.radiusY,
                  "entry " + index + " y is on the platform track")
            fuzzy(entry.x + metrics.iconSize / 2, centre.x,
                  "entry " + index + " logical and drawn centres agree in x")
            fuzzy(entry.y + metrics.iconSize / 2, centre.y,
                  "entry " + index + " logical and drawn centres agree in y")
        }
    }

    function curveStep(layout, count, spacing, index) {
        const value = LayoutEngine.metrics(
            layout, count, 52, spacing, 1, 300, 2, 18, false, 0, 6)
        const first = LayoutEngine.entryGeometry(
            layout, index, count, value, 0, 6, "upright", "live")
        const second = LayoutEngine.entryGeometry(
            layout, index + 1, count, value, 0, 6, "upright", "live")
        return second.pathProgress - first.pathProgress
    }

    // Criterion: the canonical spacing control regulates separation along a
    // curved track. At its default or above the entries keep the even spread
    // every curved layout has always had; below it they close up about the
    // middle of the track, down to touching at zero.
    function test_spacingRegulatesSeparationAlongCurvedTracks_data() {
        return [
            { tag: "ring", layout: "ring", closed: true,
              length: 2 * Math.PI * 300 },
            { tag: "circular", layout: "circular", closed: true,
              length: 2 * Math.PI * 300 },
            { tag: "octagon", layout: "octagon", closed: true,
              length: 8 * 2 * 300 * Math.sin(Math.PI / 8) },
            { tag: "semicircle", layout: "semicircle", closed: false,
              length: Math.PI * 300 },
            { tag: "arc", layout: "arc", closed: false,
              length: 130 * Math.PI / 180 * 300 },
            { tag: "fan", layout: "fan", closed: false,
              length: 116 * Math.PI / 180 * 300 }
        ]
    }

    function test_spacingRegulatesSeparationAlongCurvedTracks(data) {
        const count = 6
        const spans = data.closed ? count : count - 1
        const evenPitch = data.length / spans
        for (const spacing of [8, 10, 48]) {
            fuzzy(curveStep(data.layout, count, spacing, 2), 1 / spans,
                  "spacing " + spacing + " keeps the even spread")
        }
        let previous = -1
        for (const spacing of [0, 2, 4, 6, 8]) {
            const pitch = curveStep(data.layout, count, spacing, 2) * data.length
            verify(pitch > previous, "separation grows at spacing " + spacing)
            previous = pitch
            fuzzy(pitch, 52 + (evenPitch - 52) * spacing / 8,
                  "spacing " + spacing + " scales the even gap")
        }
        fuzzy(curveStep(data.layout, count, 0, 2) * data.length, 52,
              "zero spacing leaves the icons touching, never overlapping")

        // The group closes up about the middle of the track, in order.
        const tight = LayoutEngine.metrics(
            data.layout, count, 52, 2, 1, 300, 2, 18, false, 0, 6)
        const evenLast = data.closed ? (count - 1) / count : 1
        const first = LayoutEngine.entryGeometry(
            data.layout, 0, count, tight, 0, 6, "upright", "live")
        const last = LayoutEngine.entryGeometry(
            data.layout, count - 1, count, tight, 0, 6, "upright", "live")
        verify(first.pathProgress > 0 && last.pathProgress < evenLast,
               "both ends move towards the middle of the track")
        fuzzy((first.pathProgress - 0.5) / (0 - 0.5),
              (last.pathProgress - 0.5) / (evenLast - 0.5),
              "both ends contract by the same factor")
        verify(first.onTrack !== false && last.onTrack !== false,
               "a track that holds its entries hides none of them")
    }

    // The same rule on a baked track: the icons close up towards the near
    // side of the platform, which is where a ring's front is.
    function test_spacingRegulatesBakedTracks() {
        const track = platformRingTrack()
        const count = 6
        function placed(placement) {
            const metrics = LayoutEngine.trackMetrics(
                track, 1200, 600, count, 52, 18, 300, undefined, false,
                placement)
            const result = []
            for (let index = 0; index < count; ++index) {
                result.push(LayoutEngine.trackEntryGeometry(
                    track, index, count, metrics, 0, "upright"))
            }
            return result
        }
        const legacy = placed(undefined)
        const even = placed({ spacing: 10, spacingReference: 8 })
        const tight = placed({ spacing: 2, spacingReference: 8 })
        const touching = placed({ spacing: 0, spacingReference: 8 })
        for (let index = 0; index < count; ++index) {
            fuzzy(even[index].pathProgress, legacy[index].pathProgress,
                  "entry " + index + " keeps the even spread at the default")
            fuzzy(even[index].x, legacy[index].x,
                  "entry " + index + " keeps its position at the default")
            verify(tight[index].depth >= 0 && tight[index].depth <= 1,
                   "depth stays normalized")
            verify(tight[index].onTrack !== false, "a ring hides no entry")
        }
        const length = 2 * Math.PI * 300
        fuzzy((touching[3].pathProgress - touching[2].pathProgress) * length,
              52, "zero spacing touches on the platform's own circle")
        verify(tight[3].pathProgress - tight[2].pathProgress
               < even[3].pathProgress - even[2].pathProgress,
               "a smaller spacing brings neighbours together")
        fuzzy(tight[3].pathProgress, 0.5, "the entry at the front stays there")
        verify(tight[0].depth > even[0].depth,
               "the far entry comes towards the front")
    }

    // Criterion: an open curve that cannot hold its entries side by side
    // keeps them icon + spacing apart and shows `capacity` of them, centred.
    // Travel moves every entry one slot per step round a loop longer than the
    // curve: an entry leaving one end comes back at the other.
    function test_overcrowdedOpenCurvesWrapAround_data() {
        return [
            { tag: "semicircle", layout: "semicircle", sweep: 180 },
            { tag: "arc", layout: "arc", sweep: 130 },
            { tag: "fan", layout: "fan", sweep: 116 }
        ]
    }

    function test_overcrowdedOpenCurvesWrapAround(data) {
        const radius = 150
        const icon = 52
        const spacing = 8
        const count = 14
        const length = data.sweep * Math.PI / 180 * radius
        const capacity = Math.floor(length / (icon + spacing)) + 1
        const margin = (length - (capacity - 1) * (icon + spacing)) / 2
        function value(entries) {
            return LayoutEngine.metrics(data.layout, entries, icon, spacing, 1,
                                        radius, 2, 18, false, 0, 6)
        }
        function placed(travel, entries) {
            const total = entries === undefined ? count : entries
            const geometry = value(total)
            geometry.travel = travel
            const result = []
            for (let index = 0; index < total; ++index) {
                result.push(LayoutEngine.entryGeometry(
                    data.layout, index, total, geometry, 0, 6, "upright",
                    "live"))
            }
            return result
        }

        const window = LayoutEngine.pathWindow(data.layout, count, value(count))
        compare(window.travels, true)
        compare(window.windowed, true, "fourteen icons do not fit")
        compare(window.capacity, capacity)
        compare(window.loop, count, "every entry takes a slot of the loop")

        for (const travel of [0, -3, capacity - count, 2, count, 2 * count + 1]) {
            const entries = placed(travel)
            let visible = 0
            for (let index = 0; index < count; ++index) {
                const slot = ((index + travel) % count + count) % count
                const inside = slot < capacity
                compare(entries[index].onTrack, inside,
                        "entry " + index + " at travel " + travel)
                compare(entries[index].trackVisibility, inside ? 1 : 0)
                if (!inside)
                    continue
                ++visible
                fuzzy(entries[index].pathProgress * length,
                      margin + slot * (icon + spacing),
                      "entry " + index + " stands in slot " + slot)
            }
            compare(visible, capacity)
        }

        // One step moves every entry one slot along: the order is stable.
        const before = placed(0)
        const after = placed(1)
        for (let index = 0; index + 1 < capacity; ++index) {
            fuzzy(after[index].pathProgress, before[index + 1].pathProgress,
                  "entry " + index + " takes its neighbour's slot")
        }
        compare(after[capacity - 1].onTrack, false, "the last one leaves the end")
        compare(after[count - 1].onTrack, true, "and one comes back at the start")
        fuzzy(after[count - 1].pathProgress, before[0].pathProgress,
              "into the first slot")

        // Half a slot on, the leaving entry fades just past the end and the
        // arriving one just before the start; neither takes input.
        const between = placed(0.5)
        compare(between[capacity - 1].onTrack, false)
        fuzzy(between[capacity - 1].trackVisibility, 0.5, "half faded out")
        verify(between[capacity - 1].pathProgress > before[capacity - 1].pathProgress)
        compare(between[count - 1].onTrack, false)
        fuzzy(between[count - 1].trackVisibility, 0.5, "half faded in")
        verify(between[count - 1].pathProgress < before[0].pathProgress)

        // A curve that holds its entries is still a loop, one slot longer
        // than it: the last entry leaves past the end and comes back first.
        const few = value(5)
        const fits = LayoutEngine.pathWindow(data.layout, 5, few)
        compare(fits.windowed, false)
        compare(fits.capacity, 5)
        compare(fits.loop, 6, "the loop wraps even when all entries fit")
        compare(placed(0, 5)[0].pathProgress, 0)
        compare(placed(0, 5)[4].pathProgress, 1)
        compare(placed(1, 5)[4].onTrack, false, "one step hides the last entry")
        compare(placed(1, 5)[4].trackVisibility, 0)
        compare(placed(2, 5)[4].onTrack, true, "the next brings it back")
        fuzzy(placed(2, 5)[4].pathProgress, 0, "at the start")
        compare(placed(6, 5)[2].pathProgress, placed(0, 5)[2].pathProgress,
                "a whole loop brings every entry back")

        // A closed ring is never windowed; its loop is its entries.
        const ring = LayoutEngine.pathWindow(
                    "ring", 40, LayoutEngine.metrics(
                        "ring", 40, icon, spacing, 1, radius, 2, 18, false,
                        0, 6))
        compare(ring.windowed, false)
        compare(ring.loop, 40)
    }

    // Criterion: on a closed track an entry's progress is ((index + travel)
    // mod count) / count along the real outline - the circle, the ellipse,
    // the polygon's edges, the star's points - never a circle standing in for
    // a polygon.
    function test_closedTracksCarryEntriesRound_data() {
        return [
            { tag: "circular", layout: "circular" },
            { tag: "ellipse", layout: "ellipse" },
            { tag: "hexagon", layout: "hexagon" },
            { tag: "triangle", layout: "triangle" },
            { tag: "square", layout: "square" },
            { tag: "star", layout: "star" }
        ]
    }

    function test_closedTracksCarryEntriesRound(data) {
        const count = 6
        const geometry = LayoutEngine.metrics(data.layout, count, 40, 8, 1, 120,
                                              2, 12, false, 0, 6)
        const outline = LayoutEngine.surface(data.layout, geometry, 0, 6)
        function at(travel, index) {
            return LayoutEngine.entryGeometry(
                data.layout, index, count, Object.assign({}, geometry, { travel: travel }),
                0, 6, "upright", "canonical")
        }
        function centre(entry) {
            return Qt.point(entry.position.x + 20, entry.position.y + 20)
        }
        function outlineDistance(point) {
            let best = Infinity
            const points = outline.points
            for (let index = 0; index < points.length; ++index) {
                const a = points[index]
                const b = points[(index + 1) % points.length]
                const dx = b.x - a.x
                const dy = b.y - a.y
                const share = Math.max(0, Math.min(1, ((point.x - a.x) * dx + (point.y - a.y) * dy)
                                                    / Math.max(1e-9, dx * dx + dy * dy)))
                best = Math.min(best, Math.hypot(point.x - a.x - share * dx,
                                                 point.y - a.y - share * dy))
            }
            return best
        }
        compare(LayoutEngine.pathWindow(data.layout, count, geometry).loop, count)
        for (const travel of [0, 0.25, 0.5, 1, 2.75, -1, -4.5, 13]) {
            for (let index = 0; index < count; ++index) {
                const entry = at(travel, index)
                const expected = ((index + travel) % count + count) % count / count
                fuzzy(entry.pathProgress, expected,
                      data.tag + " entry " + index + " at travel " + travel)
                compare(entry.onTrack, true, "a closed track hides no entry")
                verify(outlineDistance(centre(entry)) < 0.75,
                       data.tag + " entry " + index + " is on the drawn outline at travel " + travel)
            }
        }
        // One slot is the neighbour's place, and a whole loop is no change.
        for (let index = 0; index < count; ++index) {
            fuzzy(at(1, index).x, at(0, (index + 1) % count).x, "one slot on")
            fuzzy(at(1, index).y, at(0, (index + 1) % count).y, "one slot on")
            fuzzy(at(count, index).x, at(0, index).x, "a whole loop")
            fuzzy(at(count, index).y, at(0, index).y, "a whole loop")
        }
        // Half way along a straight edge an entry is inside the circle a
        // polygon stands on; a circle stand-in would keep it on that circle.
        if (["hexagon", "triangle", "square", "star"].includes(data.layout)) {
            const half = centre(at(0.5, 0))
            const middle = Qt.point(geometry.width / 2, geometry.height / 2)
            verify(Math.hypot(half.x - middle.x, half.y - middle.y) < geometry.radius - 5,
                   data.tag + " travels along its edges, not a circle")
        }
    }

    // An ellipse holds its outline's length in slots of an icon and a 16 px
    // gap, as PanelIconCapacity counts them (PanelContentTransactionTest has
    // the same numbers). Full, its icons stand that far apart everywhere, less
    // the bend of the outline between two of them, and stay clear of each
    // other on their way round.
    function test_fullEllipseKeepsItsIconsApart_data() {
        const rows = []
        for (const row of [[100, 32, 10], [100, 52, 7], [100, 96, 4], [150, 32, 16], [150, 52, 11], [150, 96, 6],
                           [250, 32, 26], [250, 52, 18], [250, 96, 11], [400, 32, 42], [400, 52, 30], [400, 96, 18]])
            rows.push({ tag: "radius-" + row[0] + "-icon-" + row[1], radius: row[0], icon: row[1], room: row[2] })
        return rows
    }

    function test_fullEllipseKeepsItsIconsApart(data) {
        const slot = data.icon + 16
        const box = LayoutEngine.metrics("ellipse", data.room, data.icon, 8, 1, data.radius, 1, 12, false, 0, 6)
        const track = LayoutEngine.curvedTrack("ellipse", box, 6)
        compare(track.closed, true)
        compare(Math.floor(track.length / slot + 1e-9), data.room, "as many as the panel's limit")
        function nearest(travel) {
            const at = []
            for (let index = 0; index < data.room; ++index)
                at.push(LayoutEngine.entryGeometry("ellipse", index, data.room, Object.assign({}, box, { travel: travel }),
                                                   0, 6, "upright", "canonical"))
            let least = Infinity
            for (let a = 0; a < at.length; ++a)
                for (let b = 0; b < a; ++b)
                    least = Math.min(least, Math.hypot(at[a].x - at[b].x, at[a].y - at[b].y))
            return least
        }
        verify(nearest(0) >= slot - 2, "neighbours " + nearest(0) + " apart, " + slot + " wanted")
        for (const travel of [0.25, 0.5, 0.75])
            verify(nearest(travel) >= data.icon, "they overlap at travel " + travel + ": " + nearest(travel))
        // The first icon stands at the top and the row runs clockwise.
        const first = LayoutEngine.entryGeometry("ellipse", 0, data.room, box, 0, 6, "upright", "canonical")
        const second = LayoutEngine.entryGeometry("ellipse", 1, data.room, box, 0, 6, "upright", "canonical")
        fuzzy(first.x + data.icon / 2, box.width / 2, "the first icon's x")
        fuzzy(first.y + data.icon / 2, box.height / 2 - data.radius * 0.62, "the first icon's y")
        verify(second.x > first.x, "clockwise")
    }

    // Icons closed up leave a gap in a closed track: one that travels goes
    // over it too, from the last slot to the first, and never jumps.
    function test_closedUpEntriesTravelOverTheGap() {
        const count = 6, radius = 190
        const longest = 2 * Math.PI * radius / 20
        for (const layout of ["ring", "ellipse", "hexagon"]) {
            for (const spacing of [0, 2, 8]) {
                const tag = layout + " spacing " + spacing
                const box = LayoutEngine.metrics(layout, count, 52, spacing, 1, radius, 1, 12, false, 0, 6)
                const at = function(index, travel) {
                    return LayoutEngine.entryGeometry(layout, index, count, Object.assign({}, box, { travel: travel }),
                                                      0, 6, "upright", "canonical")
                }
                let before = at(0, 0)
                for (let step = 1; step <= count * 20; ++step) {
                    const now = at(0, step / 20)
                    verify(Math.hypot(now.x - before.x, now.y - before.y) <= longest, tag + " at travel " + step / 20)
                    before = now
                }
                for (let index = 0; index < count; ++index) {
                    fuzzy(at(index, 1).x, at((index + 1) % count, 0).x, tag + ": one slot on")
                    fuzzy(at(index, 1).y, at((index + 1) % count, 0).y, tag + ": one slot on")
                }
            }
        }
    }

    // Criterion: a theme's own track carries its entries the same way: a
    // closed one round, an open one through a loop one slot longer than it.
    // Rotation of an open track stays ignored.
    function test_bakedTracksTravel() {
        const ring = ringTrack()
        const metrics = trackMetrics(ring, 6)
        compare(metrics.loop, 6)
        for (let index = 0; index < 6; ++index) {
            const moved = LayoutEngine.trackEntryGeometry(
                ring, index, 6, metrics, 0, "upright", undefined, 1)
            const neighbour = LayoutEngine.trackEntryGeometry(
                ring, (index + 1) % 6, 6, metrics, 0, "upright", undefined, 0)
            fuzzy(moved.x, neighbour.x, "a ring entry takes its neighbour's place")
            fuzzy(moved.y, neighbour.y, "a ring entry takes its neighbour's place")
            fuzzy(moved.depth, neighbour.depth, "and its depth")
        }
        const arc = ringTrack({ shape: "arc", sweepDegrees: 140 })
        const arcMetrics = trackMetrics(arc, 6)
        compare(arcMetrics.loop, 7, "an open track's loop is one slot longer")
        const first = LayoutEngine.trackEntryGeometry(arc, 0, 6, arcMetrics, 0, "upright", undefined, 0)
        const leaving = LayoutEngine.trackEntryGeometry(arc, 5, 6, arcMetrics, 0, "upright", undefined, 1)
        compare(leaving.onTrack, false, "the last entry leaves the end")
        compare(leaving.trackVisibility, 0)
        const back = LayoutEngine.trackEntryGeometry(arc, 5, 6, arcMetrics, 0, "upright", undefined, 2)
        compare(back.onTrack, true, "and comes back at the start")
        fuzzy(back.x, first.x, "where the first entry stood")
        fuzzy(back.y, first.y, "where the first entry stood")
        // The box was measured for the whole journey: travel never resizes it.
        for (const travel of [0, 0.5, 1, 3.5]) {
            for (let index = 0; index < 6; ++index) {
                const entry = LayoutEngine.trackEntryGeometry(
                    arc, index, 6, arcMetrics, 0, "upright", undefined, travel)
                if (entry.trackVisibility <= 0)
                    continue
                verify(entry.entryBounds.x >= -0.5 && entry.entryBounds.y >= -0.5
                       && entry.entryBounds.x + entry.entryBounds.width <= arcMetrics.width + 0.5
                       && entry.entryBounds.y + entry.entryBounds.height <= arcMetrics.height + 0.5,
                       "entry " + index + " at travel " + travel + " stays inside the box")
            }
        }
    }

    // Criterion: compact Fan and Arc folder contents sit on an exact half
    // circle and larger folders move along it. The reference folder holds 43
    // children; a named cell is 108 wide.
    function test_folderContentsFollowAnExactHalfCircle_data() {
        const rows = []
        for (const layout of ["arc", "fan"]) {
            rows.push({ tag: layout + "/names", layout: layout,
                        labelWidth: 108, labelHeight: 36.65625, capacity: 4 })
            rows.push({ tag: layout + "/icons", layout: layout,
                        labelWidth: 0, labelHeight: 0, capacity: 8 })
        }
        return rows
    }

    function folderPath(layout, count, labelWidth, labelHeight, height) {
        return LayoutEngine.expansionGeometry(layout, count, 48, 6, 140, 7, {
            maximumWidth: 620, maximumHeight: height === undefined ? 400 : height,
            labelWidth: labelWidth, labelHeight: labelHeight, compactPath: true
        })
    }

    function test_folderContentsFollowAnExactHalfCircle(data) {
        const count = 43
        const value = folderPath(data.layout, count, data.labelWidth,
                                 data.labelHeight)
        verify(value.followsPath)
        fuzzy(value.pathRadiusX, 140, "the nominal radius is kept")
        fuzzy(value.pathRadiusY, 140, "a circle, not an ellipse, when it fits")
        const path = LayoutEngine.expansionPath(value, value.height)
        compare(path.windowed, true)
        compare(path.capacity, data.capacity)
        compare(path.maximumOffset, count - data.capacity)
        fuzzy(path.step * (path.capacity - 1), Math.PI,
              "the entries on the path span exactly 180 degrees")

        const centre = { x: value.cellWidth / 2,
                         y: path.radiusY + value.cellHeight / 2 }
        for (const offset of [0, 1, 7.5, count - data.capacity]) {
            const whole = Math.abs(offset - Math.round(offset)) < 0.0001
            let onPath = 0
            let previousAngle = -Infinity
            for (let index = 0; index < count; ++index) {
                const point = LayoutEngine.expansionPathPoint(
                    value, path, index, offset)
                if (point.visibility <= 0)
                    continue
                const x = point.x + value.cellWidth / 2 - centre.x
                const y = point.y + value.cellHeight / 2 - centre.y
                fuzzy(Math.hypot(x, y), 140,
                      "entry " + index + " is on the circle at offset " + offset)
                if (!point.onPath)
                    continue
                ++onPath
                verify(x >= -0.0001, "entry " + index + " is on the half circle")
                verify(point.x >= -0.0001
                       && point.x + value.cellWidth <= value.width + 0.0001,
                       "entry " + index + " fits the popup width")
                verify(point.y >= -0.0001
                       && point.y + value.cellHeight <= value.height + 0.0001,
                       "entry " + index + " fits the popup height")
                const angle = Math.atan2(y, x)
                verify(angle > previousAngle,
                       "entry " + index + " follows its predecessor on the path")
                previousAngle = angle
            }
            compare(onPath, whole ? data.capacity : data.capacity - 1,
                    "entries on the path at offset " + offset)
        }

        // At rest the first and last entries on the path stand on the two
        // ends of the diameter: a half circle, with no straight run.
        const top = LayoutEngine.expansionPathPoint(value, path, 5, 5)
        const bottom = LayoutEngine.expansionPathPoint(
            value, path, 5 + data.capacity - 1, 5)
        fuzzy(top.x, 0, "the first entry is on the diameter")
        fuzzy(top.y, 0, "the first entry is at the top end")
        fuzzy(bottom.x, 0, "the last entry is on the diameter")
        fuzzy(bottom.y, 2 * path.radiusY, "the last entry is at the bottom end")
        // Stable order: one step moves every entry one slot along the curve.
        for (let index = 6; index < 5 + data.capacity; ++index) {
            const moved = LayoutEngine.expansionPathPoint(value, path, index, 6)
            const former = LayoutEngine.expansionPathPoint(
                value, path, index - 1, 5)
            fuzzy(moved.x, former.x, "entry " + index + " takes the next slot x")
            fuzzy(moved.y, former.y, "entry " + index + " takes the next slot y")
        }
        // An entry beyond either end is not on the path and cannot be hit.
        compare(LayoutEngine.expansionPathPoint(value, path, 4, 5).onPath, false)
        compare(LayoutEngine.expansionPathPoint(
                    value, path, 5 + data.capacity, 5).onPath, false)
    }

    // A folder that fits shrinks its circle instead of leaving gaps, and a
    // popup with too little room becomes a half ellipse, never a straight run.
    function test_folderHalfCircleFitsSmallFoldersAndShortPopups() {
        const single = folderPath("arc", 1, 108, 36.65625)
        compare(single.width, single.cellWidth)
        compare(single.height, Math.ceil(single.cellHeight))
        const point = LayoutEngine.expansionPathPoint(
            single, LayoutEngine.expansionPath(single, single.height), 0, 0)
        fuzzy(point.x, 0, "a single child needs no curve")
        fuzzy(point.y, 0, "a single child needs no curve")

        for (const count of [2, 3, 4]) {
            const value = folderPath("arc", count, 108, 36.65625)
            const path = LayoutEngine.expansionPath(value, value.height)
            compare(path.windowed, false, count + " named children fit")
            verify(value.pathRadiusX <= 140 && value.pathRadiusX >= 48 * 1.2)
            const first = LayoutEngine.expansionPathPoint(value, path, 0, 0)
            const last = LayoutEngine.expansionPathPoint(
                value, path, count - 1, 0)
            fuzzy(first.x, 0, "the first child is on the diameter")
            fuzzy(first.y, 0, "the first child is at the top end")
            fuzzy(last.x, 0, "the last child is on the diameter")
            fuzzy(last.y, 2 * path.radiusY, "the last child is at the bottom end")
            for (let index = 0; index < count; ++index) {
                const child = LayoutEngine.expansionPathPoint(
                    value, path, index, 0)
                compare(child.onPath, true)
                verify(child.x >= -0.0001
                       && child.x + value.cellWidth <= value.width + 0.0001)
            }
        }

        // Only 200 pixels of height: the vertical radius gives way.
        const value = folderPath("fan", 43, 108, 36.65625)
        const squeezed = LayoutEngine.expansionPath(value, 200)
        fuzzy(squeezed.radiusY, (200 - value.cellHeight) / 2,
              "the vertical radius follows the room")
        fuzzy(squeezed.radiusX, 140, "the horizontal radius is kept")
        verify(squeezed.capacity >= 2)
        fuzzy(squeezed.step * (squeezed.capacity - 1), Math.PI,
              "a half ellipse still spans exactly 180 degrees")
        for (let index = 0; index < squeezed.capacity; ++index) {
            const child = LayoutEngine.expansionPathPoint(
                value, squeezed, index, 0)
            compare(child.onPath, true)
            verify(child.y >= -0.0001
                   && child.y + value.cellHeight <= 200 + 0.0001,
                   "child " + index + " stays inside the short popup")
        }
    }

    // A folder opens on the side of the clicked icon that faces away from
    // the dock. `anchor` is where the icon stands: on the edge nearest it.
    function test_folderContentsOpenAwayFromTheFolder_data() {
        const rows = []
        for (const side of ["right", "left", "top", "bottom"])
            for (const layout of ["fan", "arc", "grid", "ring"])
                rows.push({ tag: side + "/" + layout, side: side, layout: layout })
        return rows
    }

    function test_folderContentsOpenAwayFromTheFolder(data) {
        const value = LayoutEngine.expansionGeometry(data.layout, 6, 48, 6, 140, 3, {
            maximumWidth: 620, maximumHeight: 400, labelWidth: 108,
            labelHeight: 36.65625, compactPath: true, side: data.side })
        compare(value.side, data.side)
        const vertical = data.side === "top" || data.side === "bottom"
        // Unit vector away from the folder, and the near edge's coordinate.
        const out = { right: [1, 0], left: [-1, 0], top: [0, -1], bottom: [0, 1] }[data.side]
        const near = { right: 0, left: value.width, top: value.height, bottom: 0 }[data.side]
        fuzzy(vertical ? value.anchor.y : value.anchor.x, near, "the folder stands on the near edge")
        const centres = []
        if (value.followsPath) {
            const path = LayoutEngine.expansionPath(value, value.height)
            for (let index = 0; index < path.capacity; ++index) {
                const point = LayoutEngine.expansionPathPoint(value, path, index, 0)
                centres.push({ x: point.x + value.cellWidth / 2, y: point.y + value.cellHeight / 2,
                               left: point.x, top: point.y })
            }
        } else {
            for (const point of value.entries)
                centres.push({ x: point.x + value.cellWidth / 2, y: point.y + value.cellHeight / 2,
                               left: point.x, top: point.y })
        }
        const depth = c => (c.x - value.anchor.x) * out[0] + (c.y - value.anchor.y) * out[1]
        for (const c of centres) {
            verify(c.left >= -0.001 && c.left + value.cellWidth <= value.width + 0.001
                   && c.top >= -0.001 && c.top + value.cellHeight <= value.height + 0.001,
                   "every child fits the popup")
            verify(depth(c) > 0, data.tag + ": no child stands behind the folder")
        }
        if (value.followsPath) {
            // Both ends of the half circle stand beside the folder, on the
            // near edge's cells; the middle child is the farthest out.
            const first = centres[0], last = centres[centres.length - 1]
            fuzzy(depth(first), depth(last), "the ends share the near edge")
            const middle = centres[Math.floor((centres.length - 1) / 2)]
            verify(depth(middle) > depth(first) + 100, data.tag + ": the curve bulges outward")
        }
        if (data.layout === "ring") {
            // It starts beside the folder.
            const distance = c => Math.hypot(c.x - value.anchor.x, c.y - value.anchor.y)
            const nearest = centres.reduce((best, c, index) =>
                distance(c) < distance(centres[best]) ? index : best, 0)
            compare(nearest, 0, data.tag + ": the first child is the nearest")
        }
        // Leaning along "across", the folder's anchor moves to that side's
        // start so the contents grow toward the lean.
        const leaning = LayoutEngine.expansionGeometry(data.layout, 6, 48, 6, 140, 3, {
            maximumWidth: 620, maximumHeight: 400, labelWidth: 108, labelHeight: 36.65625,
            compactPath: true, side: data.side, lean: 0.7 })
        const across = a => vertical ? a.x : a.y
        verify(across(leaning.anchor) < across(value.anchor) - 10, data.tag + ": the lean moves the folder's anchor")
    }

    // "Along the dock": children stand on the traced curve a pitch apart,
    // centred on the folder; an overcrowded folder moves along it.
    function test_folderTrackFollowsTheTracedCurve() {
        function curve(radiusX, radiusY, count) {
            const samples = []
            for (let k = 0; k < count; ++k) {
                const a = -Math.PI / 3 + 2 * Math.PI / 3 * k / (count - 1)
                samples.push({ x: 300 + radiusX * Math.cos(a), y: 200 + radiusY * Math.sin(a),
                               scale: 1 + k / (count - 1) })
            }
            return samples
        }
        const circle = LayoutEngine.folderTrackLayout(curve(200, 200, 181), 5, 70, 0)
        compare(circle.capacity, 5)
        verify(!circle.windowed)
        fuzzy(circle.entries[2].x, 500, "the middle child stands straight out from the folder")
        fuzzy(circle.entries[2].y, 200, "the middle child stands straight out from the folder")
        fuzzy(circle.entries[2].scale, 1.5, "the curve's perspective carries over")
        for (let index = 0; index < 5; ++index) {
            const entry = circle.entries[index]
            verify(Math.abs(Math.hypot(entry.x - 300, entry.y - 200) - 200) < 0.2, "child " + index + " is on the curve")
            verify(entry.onTrack && entry.visibility === 1)
            if (index > 0) {
                const turn = Math.atan2(entry.y - 200, entry.x - 300)
                    - Math.atan2(circle.entries[index - 1].y - 200, circle.entries[index - 1].x - 300)
                verify(Math.abs(turn * 200 - 70) < 0.5, "neighbours are a pitch apart along the curve")
            }
        }
        const tilted = LayoutEngine.folderTrackLayout(curve(200, 100, 181), 4, 60, 0)
        for (const entry of tilted.entries)
            verify(Math.abs(Math.pow((entry.x - 300) / 200, 2) + Math.pow((entry.y - 200) / 100, 2) - 1) < 0.01,
                   "a tilted track's children stand on its ellipse")

        // Two thirds of a circle of radius 200 holds six children 70 apart.
        // Moved three places back, the fourth to ninth children stand on it.
        const crowded = LayoutEngine.folderTrackLayout(curve(200, 200, 181), 20, 70, -3)
        compare(crowded.capacity, 6)
        verify(crowded.windowed)
        compare(crowded.maximumOffset, 14)
        compare(crowded.entries[2].onTrack, false)
        compare(crowded.entries[2].visibility, 0)
        verify(crowded.entries[3].onTrack && crowded.entries[8].onTrack)
        compare(crowded.entries[9].onTrack, false)
        // The travel no longer stops
        // at the last child; the folder's children come round, so the last
        // one stands in the first place one step on from rest.
        const end = LayoutEngine.folderTrackLayout(curve(200, 200, 181), 20, 70, -14)
        compare(end.entries[19].onTrack, true, "the last child reaches the end of the curve")
        const round = LayoutEngine.folderTrackLayout(curve(200, 200, 181), 20, 70, 1)
        compare(round.entries[19].onTrack, true, "and comes round to the first place")
        const rest = LayoutEngine.folderTrackLayout(curve(200, 200, 181), 20, 70, 0)
        fuzzy(round.entries[19].x, rest.entries[0].x, "the last child stands where the first did")
        fuzzy(round.entries[19].y, rest.entries[0].y, "the last child stands where the first did")
        compare(LayoutEngine.folderTrackLayout([], 5, 70, 0).entries.length, 0)
        compare(LayoutEngine.folderTrackLayout(curve(200, 200, 181), 0, 70, 0).entries.length, 0)
        // A star is curved too: its folders open along the curve round the
        // dock; a straight row and a spiral are not.
        verify(LayoutEngine.curvedLayout("ring") && LayoutEngine.curvedLayout("arc")
               && LayoutEngine.curvedLayout("hexagon") && LayoutEngine.curvedLayout("star")
               && !LayoutEngine.curvedLayout("horizontal") && !LayoutEngine.curvedLayout("spiral"))
    }

    // A ring folder with a second circle round it: the children fill the
    // ring, then the circle, each spread evenly round its own; travel moves
    // them on round both, and past what both hold the rest come in where
    // the ring starts.
    function test_ringFolderFillsItsSecondCircle() {
        function circle(radius) {
            const points = []
            for (let k = 0; k < 96; ++k)
                points.push({ x: 400 + radius * Math.cos(2 * Math.PI * k / 96),
                              y: 300 + radius * Math.sin(2 * Math.PI * k / 96), scale: 1 })
            return points
        }
        const radiusOf = entry => Math.hypot(entry.x - 400, entry.y - 300)
        // Ten children 60 apart round a circle of 100, twenty round 200.
        const twenty = LayoutEngine.folderTrackLayout(circle(100), 20, 60, 0,
                                                      { closed: true, rings: [circle(200)] })
        compare(twenty.rings, 2)
        compare(twenty.capacity, 20)
        verify(!twenty.windowed, "both circles hold the folder")
        for (let index = 0; index < 20; ++index) {
            const entry = twenty.entries[index]
            verify(entry.onTrack && entry.visibility === 1, "child " + index + " shows")
            verify(Math.abs(radiusOf(entry) - (index < 10 ? 100 : 200)) < 1, "child " + index + " is on its circle")
        }
        // Spread evenly round the outer circle: neighbours a tenth of it apart.
        const turn = (a, b) => Math.abs(Math.atan2(b.y - 300, b.x - 400) - Math.atan2(a.y - 300, a.x - 400))
        const step = turn(twenty.entries[10], twenty.entries[11])
        fuzzyCompare(Math.min(step, 2 * Math.PI - step), 2 * Math.PI / 10, 0.02)
        // Half a step on: the inner ring's last child crosses straight over
        // to where the second circle starts.
        const half = LayoutEngine.folderTrackLayout(circle(100), 20, 60, 0.5,
                                                    { closed: true, rings: [circle(200)] })
        const crossing = radiusOf(half.entries[9])
        verify(crossing > 100 && crossing < 200, "between the circles: " + crossing)
        // Forty: thirty at once, the others coming round.
        const forty = LayoutEngine.folderTrackLayout(circle(100), 40, 60, 0,
                                                     { closed: true, rings: [circle(200)] })
        compare(forty.capacity, 30)
        verify(forty.windowed)
        compare(forty.maximumOffset, 10)
        for (let index = 30; index < 40; ++index)
            compare(forty.entries[index].visibility, 0, "child " + index + " waits")
        // A ring without a second circle is laid out as before.
        compare(LayoutEngine.folderTrackLayout(circle(100), 20, 60, 0, { closed: true }).capacity, 10)
    }

    function test_folderWithoutASideKeepsItsFrame() {
        const options = { maximumWidth: 620, maximumHeight: 400, labelWidth: 108,
                          labelHeight: 36.65625, compactPath: true }
        for (const layout of ["fan", "grid", "arc", "ring"]) {
            const before = LayoutEngine.expansionGeometry(layout, 9, 48, 6, 140, 3, options)
            const right = LayoutEngine.expansionGeometry(layout, 9, 48, 6, 140, 3,
                Object.assign({ side: "right" }, options))
            if (layout === "fan" || layout === "arc" || layout === "grid")
                compare(JSON.stringify(right.entries), JSON.stringify(before.entries),
                        layout + ": opening to the right is the original frame")
            compare(before.side, "right")
        }
    }

    // An edge panel's or a bar's ring opens in its popup as a free panel's
    // small ring: the same circles, from the point nearest the folder,
    // clockwise, small enough to fit the popup, every child whole in it.
    function test_edgeRingIsTheFreePanelsSmallRing_data() {
        const rows = []
        for (const side of ["top", "bottom", "left", "right"]) {
            for (const count of [2, 3, 4, 5, 6])
                rows.push({ tag: side + "/" + count, side: side, count: count, named: true })
            rows.push({ tag: side + "/12-icons", side: side, count: 12, named: false })
        }
        return rows
    }
    function test_edgeRingIsTheFreePanelsSmallRing(data) {
        const labelWidth = data.named ? 108 : 0, labelHeight = data.named ? 36.65625 : 0
        const value = LayoutEngine.expansionGeometry("ring", data.count, 48, 6, 140, 4, {
            maximumWidth: 620, maximumHeight: 400, labelWidth: labelWidth,
            labelHeight: labelHeight, compactPath: true, side: data.side })
        const out = { top: { x: 0, y: -1 }, bottom: { x: 0, y: 1 },
                      left: { x: -1, y: 0 }, right: { x: 1, y: 0 } }[data.side]
        const free = LayoutEngine.folderShape("ring", {
            folder: { x: 0, y: 0 }, outward: out, fromEdge: true, iconSize: 48,
            cellWidth: data.named ? 108 : 48, cellHeight: 48 + labelHeight, gap: 6,
            count: data.count, ringSize: "small", obstacles: [],
            screen: { x: -5000, y: -5000, width: 10000, height: 10000 } })
        compare(free.turn, 0, "the free ring opens straight out")
        compare(free.fewer, 0, "the free ring is at its largest")
        const laid = LayoutEngine.folderTrackLayout(free.samples, data.count, free.pitch, 0, {
            closed: true, capacity: free.capacity, rings: free.rings || [],
            ringLimits: free.ringCapacities || [] })
        verify(value.width <= 620 && value.height <= 400,
               data.tag + ": fits the popup, " + value.width + "x" + value.height)
        verify(value.ring, data.tag + ": a ring's circles")
        fuzzyCompare(value.ring.radius, free.radius, 0.01)
        fuzzyCompare(value.ring.outerRadius, free.outerRadius || 0, 0.01)
        compare(value.ring.slots, laid.capacity)
        for (let index = 0; index < data.count; ++index) {
            const entry = value.entries[index]
            verify(entry.onPath === true && entry.visibility === 1, data.tag + ": child " + index + " is shown")
            verify(entry.x >= -0.001 && entry.x + value.cellWidth <= value.width + 0.001
                   && entry.y >= -0.001 && entry.y + value.cellHeight <= value.height + 0.001,
                   data.tag + ": child " + index + " lies whole in the popup")
            // Its icon's middle about the circles' centre, as on the free ring.
            fuzzyCompare(entry.x + value.cellWidth / 2 - value.ring.centre.x,
                         laid.entries[index].x - free.centre.x, 0.5)
            fuzzyCompare(entry.y + 24 - value.ring.centre.y,
                         laid.entries[index].y - free.centre.y, 0.5)
        }
        if (data.named) {
            // The folder stands on the near edge; the first child is beside it.
            const vertical = data.side === "top" || data.side === "bottom"
            const near = { right: 0, left: value.width, top: value.height, bottom: 0 }[data.side]
            fuzzyCompare(vertical ? value.anchor.y : value.anchor.x, near, 0.001)
            const distance = e => Math.hypot(e.x + value.cellWidth / 2 - value.anchor.x,
                                             e.y + value.cellHeight / 2 - value.anchor.y)
            const nearest = value.entries.reduce((best, e, index) =>
                distance(e) < distance(value.entries[best]) ? index : best, 0)
            compare(nearest, 0, data.tag + ": the first child stands beside the folder")
        }
    }

    // A ring keeps to its popup's room: more named children than its one
    // circle holds come round it, a second circle only where it fits, and
    // very large children give way to the room.
    function test_edgeRingKeepsToItsPopupsRoom() {
        const named = { labelWidth: 108, labelHeight: 36.65625, compactPath: true }
        function ring(count, size, extra) {
            return LayoutEngine.expansionGeometry("ring", count, size, 6, 140, 4,
                Object.assign({ maximumWidth: 620, maximumHeight: 400, side: "top" }, extra || {}))
        }
        function inside(value) {
            for (const entry of value.entries)
                verify(entry.x >= -0.001 && entry.x + value.cellWidth <= value.width + 0.001
                       && entry.y >= -0.001 && entry.y + value.cellHeight <= value.height + 0.001,
                       "every cell lies in the popup")
        }
        const twelve = ring(12, 48, named)
        compare(twelve.ring.outerRadius, 0, "no second circle fits with names")
        compare(twelve.ring.rings.length, 0)
        compare(twelve.ring.slots, 6)
        compare(twelve.ring.maximumOffset, 6)
        fuzzyCompare(twelve.ring.radius, Math.hypot(108, 84.65625) + 6, 0.01)
        for (let index = 0; index < 12; ++index) {
            compare(twelve.entries[index].onPath, index < 6, "child " + index + " on the ring at rest")
            compare(twelve.entries[index].visibility, index < 6 ? 1 : 0)
        }
        inside(twelve)
        const roomy = ring(12, 48, Object.assign({}, named, { maximumWidth: 2000, maximumHeight: 2000 }))
        compare(roomy.ring.rings.length, 1, "with room, a second circle round the first")
        compare(roomy.ring.slots, 12)
        fuzzyCompare(roomy.ring.outerRadius - roomy.ring.radius, Math.hypot((108 + 48) / 2, 84.65625) + 6, 0.01)
        const lower = ring(6, 48, Object.assign({}, named, { roomHeight: 360 }))
        verify(lower.height <= 360, "a lower room: " + lower.height)
        compare(lower.ring.slots, 4)
        compare(lower.ring.maximumOffset, 2)
        inside(lower)
        // Huge children (128 pixels): one is one cell, as before.
        const one = ring(1, 128, named)
        compare(one.width, 128)
        compare(one.height, Math.ceil(128 + 36.65625))
        const two = ring(2, 128, named)
        verify(two.height <= 400, "two huge children fit: " + two.height)
        compare(two.ring.slots, 2)
        verify(two.entries[0].onPath && two.entries[1].onPath)
        fuzzyCompare(two.entries[0].y + two.cellHeight, two.height, 1)
        fuzzyCompare(two.entries[0].x + two.cellWidth / 2, two.width / 2, 1)
        inside(two)
        const four = ring(4, 128, named)
        verify(four.width <= 620 && four.height <= 400, "four huge children: " + four.width + "x" + four.height)
        compare(four.ring.slots, 2)
        compare(four.ring.maximumOffset, 2)
        inside(four)
        const bare = ring(4, 128, { compactPath: true, roomHeight: 375 })
        verify(bare.height <= 375, "huge icons alone: " + bare.height)
        compare(bare.ring.slots, 4)
        inside(bare)
    }

    // An edge panel's or a bar's Fan opens Fan opening wide, centred on the
    // way out, as a free panel's Fan does: the same radius, pitch and number
    // of children at once, its ends out of the near edge, a lone child
    // straight out.
    function edgeFanSides() {
        return { top: { x: 0, y: -1 }, bottom: { x: 0, y: 1 },
                 left: { x: -1, y: 0 }, right: { x: 1, y: 0 } }
    }
    // A child's arc point (the middle of its cell's near edge) and the fan's
    // apex (the folder's point on the popup's near edge).
    function edgeFanPoints(value, path) {
        const side = value.side
        const apex = side === "top" ? { x: value.anchor.x, y: value.height }
            : side === "bottom" ? { x: value.anchor.x, y: 0 }
            : side === "right" ? { x: 0, y: value.anchor.y } : { x: value.width, y: value.anchor.y }
        const points = []
        for (let index = 0; index < path.capacity; ++index) {
            const cell = LayoutEngine.expansionPathPoint(value, path, index, 0)
            const w = value.cellWidth, h = value.cellHeight
            const point = side === "top" ? { x: cell.x + w / 2, y: cell.y + h }
                : side === "bottom" ? { x: cell.x + w / 2, y: cell.y }
                : side === "right" ? { x: cell.x, y: cell.y + h / 2 } : { x: cell.x + w, y: cell.y + h / 2 }
            const out = edgeFanSides()[side]
            point.depth = (point.x - apex.x) * out.x + (point.y - apex.y) * out.y
            point.angle = Math.atan2((point.x - apex.x) * -out.y + (point.y - apex.y) * out.x, point.depth)
            point.cell = cell
            points.push(point)
        }
        return { apex: apex, points: points }
    }
    function test_edgeFanIsTheFreePanelsFan_data() {
        const rows = []
        for (const side of ["top", "bottom", "left", "right"])
            for (const opening of [40, 90, 160])
                for (const named of [true, false])
                    for (const count of [1, 3, 24])
                        rows.push({ tag: side + "/" + opening + "/" + (named ? "named" : "icons") + "/" + count,
                                    side: side, opening: opening, named: named, count: count })
        return rows
    }
    function test_edgeFanIsTheFreePanelsFan(data) {
        const value = LayoutEngine.expansionGeometry("fan", data.count, 48, 6, 140, 7, {
            maximumWidth: 1880, maximumHeight: 1040, labelWidth: data.named ? 108 : 0,
            labelHeight: data.named ? 34 : 0, compactPath: true, side: data.side, fanOpening: data.opening })
        const path = LayoutEngine.expansionPath(value, value.height)
        const free = LayoutEngine.folderShape("fan", {
            folder: { x: 2000, y: 2000 }, outward: edgeFanSides()[data.side], iconSize: 48,
            cellWidth: value.cellWidth, cellHeight: value.cellHeight, gap: 6, count: data.count,
            fanOpening: data.opening, screen: { x: 0, y: 0, width: 4000, height: 4000 } })
        const freeLayout = LayoutEngine.folderTrackLayout(free.samples, data.count, free.pitch, 0,
                                                          { capacity: free.capacity })
        const opening = data.opening * Math.PI / 180
        compare(value.pathRadiusX, value.pathRadiusY, "a circle")
        fuzzyCompare(path.radiusX, free.radius, 0.01)
        fuzzyCompare(value.pathPitch, free.pitch, 1e-9)
        compare(path.capacity, Math.min(data.count, freeLayout.capacity), "as many at once as the free Fan")
        const fan = edgeFanPoints(value, path)
        const radius = path.radiusX
        for (let index = 0; index < fan.points.length; ++index) {
            const point = fan.points[index]
            fuzzyCompare(Math.hypot(point.x - fan.apex.x, point.y - fan.apex.y), radius, 0.01)
            if (index > 0)
                fuzzyCompare(Math.abs(point.angle - fan.points[index - 1].angle), value.pathPitch / radius, 1e-6)
            verify(point.cell.x >= -0.001 && point.cell.x + value.cellWidth <= value.width + 0.001
                   && point.cell.y >= -0.001 && point.cell.y + value.cellHeight <= value.height + 0.001,
                   data.tag + ": child " + index + " fits the popup")
        }
        const first = fan.points[0], last = fan.points[fan.points.length - 1]
        fuzzyCompare(first.angle, -last.angle, 1e-9)
        verify((path.capacity - 1) * path.step <= opening + 1e-9, data.tag + ": no wider than Fan opening")
        if (data.count === 24)
            verify((path.capacity - 1) * path.step >= opening - path.step, data.tag + ": fills Fan opening")
        if (data.count === 1) {
            fuzzyCompare(first.depth, radius, 0.01)
            verify(first.depth > 40, data.tag + ": a lone child stands straight out")
        } else {
            verify(first.depth >= radius * Math.cos(opening / 2) - 0.01 && first.depth > 20,
                   data.tag + ": the ends stand out of the near edge, " + first.depth)
        }
    }
    // Its ends keep clear of the dock's icons drawn past their cells: the fan
    // grows only as far as that needs, and where its popup stops it, its
    // spread narrows instead. Without Fan opening it is the half circle.
    function test_edgeFanKeepsClearOfTheDock_data() {
        const rows = [
            { tag: "few-clear", side: "top", count: 3, clearance: 30, height: 1040 },
            { tag: "few-grown", side: "top", count: 3, clearance: 40, height: 1040 },
            { tag: "capped-left", side: "left", count: 24, clearance: 60, height: 300 },
            { tag: "capped-top", side: "top", count: 24, clearance: 60, height: 200 },
            { tag: "no-opening", side: "top", count: 24, clearance: 60, height: 1040, opening: 0 }
        ]
        for (const side of ["top", "bottom", "left", "right"])
            rows.push({ tag: "many-" + side, side: side, count: 24, clearance: 60, height: 1040 })
        return rows
    }
    function test_edgeFanKeepsClearOfTheDock(data) {
        const opening = data.opening === undefined ? 160 : data.opening
        const value = LayoutEngine.expansionGeometry("fan", data.count, 48, 6, 140, 7, {
            maximumWidth: 1880, maximumHeight: data.height, compactPath: true, side: data.side,
            fanOpening: opening, fanClearance: data.clearance })
        const path = LayoutEngine.expansionPath(value, value.height)
        const fan = edgeFanPoints(value, path)
        const ends = Math.min(fan.points[0].depth, fan.points[fan.points.length - 1].depth)
        const half = (path.capacity - 1) * path.step / 2
        if (opening === 0) {
            fuzzyCompare((path.capacity - 1) * path.step, Math.PI, 1e-6)
            verify(Math.abs(LayoutEngine.expansionPathPoint(value, path, 0, 0).y
                            + value.cellHeight - value.height) < 0.01, "the half circle's ends lie on the near edge")
            return
        }
        if (data.tag === "few-clear") {
            fuzzyCompare(path.radiusX, 62, 0.01)
            verify(ends >= 30, "already clear: " + ends)
        } else if (data.tag === "few-grown") {
            verify(path.radiusX > 62 && path.radiusX <= 80, "grown a little: " + path.radiusX)
            verify(ends >= 40, "clear: " + ends)
        } else if (data.tag === "capped-left") {
            fuzzyCompare(path.radiusX, (300 - 48) / 2 / Math.sin(80 * Math.PI / 180), 0.01)
            verify(half < 80 * Math.PI / 180 && ends >= 60 - 0.01, "narrowed to stay clear: " + ends)
        } else if (data.tag === "capped-top") {
            // A popup 200 pixels high holds a radius of 200 less a cell.
            fuzzyCompare(path.radiusX, 200 - 48, 0.01)
            verify(half < 80 * Math.PI / 180 && ends >= 60 - 0.01, "narrowed to stay clear: " + ends)
        } else {
            verify(ends >= 60, data.tag + ": clear of the dock, " + ends)
            verify(path.radiusX > 133 && path.radiusX < 60 / Math.cos(80 * Math.PI / 180),
                   data.tag + ": grown only as far as needed, " + path.radiusX)
            for (const point of fan.points)
                verify(point.cell.x >= -0.001 && point.cell.x + value.cellWidth <= value.width + 0.001
                       && point.cell.y >= -0.001 && point.cell.y + value.cellHeight <= value.height + 0.001,
                       data.tag + ": every child fits")
        }
    }

    // An edge panel's or a bar's popup stands its children on Folder item
    // stands, as a free panel's opening does: each cell holds the icon risen
    // over its stand and the stand below and across it. Without stands
    // nothing changes.
    // A side panel's Fan stays on its folder when its view is shorter than the
    // popup's (the line naming the selected child with names off, the notice
    // of a long folder): it is sized to the view, and a still shorter view
    // shrinks it about the folder.
    function test_edgeFanStaysOnItsFolderInAShortView() {
        for (const side of ["left", "right"]) {
            for (const size of [96, 128]) {
                const value = LayoutEngine.expansionGeometry("fan", 5, size, 6, 140, 7, {
                    maximumWidth: 620, maximumHeight: 400, roomHeight: 373, compactPath: true,
                    side: side, fanOpening: 90 })
                const tag = side + "/" + size
                verify(value.height <= 373, tag + ": sized to the view, " + value.height)
                for (const view of [value.height, value.height - 30]) {
                    const path = LayoutEngine.expansionPath(value, view)
                    fuzzyCompare(path.acrossCentre + value.cellHeight / 2, value.anchor.y, 0.01)
                    for (let index = 0; index < path.capacity; ++index) {
                        const point = LayoutEngine.expansionPathPoint(value, path, index, 0)
                        verify(point.y >= -0.01 && point.y + value.cellHeight <= view + 0.01,
                               tag + "/" + view + ": child " + index + " fits the view")
                    }
                }
            }
        }
    }

    function test_folderExpansionCellsHoldTheirStands() {
        const base = { maximumWidth: 640, maximumHeight: 420, labelWidth: 108, labelHeight: 40, compactPath: true }
        for (const side of ["top", "left"]) {
            for (const layout of ["fan", "grid", "arc", "ring"]) {
                for (const count of [1, 8, 48]) {
                    const tag = side + "/" + layout + "/" + count
                    const plain = LayoutEngine.expansionGeometry(layout, count, 48, 6, 140, 7,
                        Object.assign({ side: side }, base))
                    const none = LayoutEngine.expansionGeometry(layout, count, 48, 6, 140, 7,
                        Object.assign({ side: side, standAbove: 0, standBelow: 0, standWidth: 0 }, base))
                    compare(JSON.stringify(none), JSON.stringify(plain), tag + ": no stands, no change")
                    const stood = LayoutEngine.expansionGeometry(layout, count, 48, 6, 140, 7,
                        Object.assign({ side: side, standAbove: 22, standBelow: 12, standWidth: 130 }, base))
                    compare(stood.cellHeight, 48 + 22 + 12 + 40, tag + ": the cell holds the stand")
                    compare(stood.cellWidth, 130, tag + ": as wide as the stand")
                    if (layout === "grid" || layout === "ring") {
                        for (const entry of stood.entries)
                            verify(entry.x >= -0.001 && entry.x + stood.cellWidth <= stood.width + 0.001
                                   && entry.y >= -0.001 && entry.y + stood.cellHeight <= stood.height + 0.001,
                                   tag + ": every cell lies in the popup")
                    }
                    if (layout === "grid" && count > 1) {
                        const rows = Array.from(new Set(stood.entries.map(e => e.y))).sort((a, b) => a - b)
                        for (let index = 1; index < rows.length; ++index)
                            verify(rows[index] - rows[index - 1] >= stood.cellHeight + 6 - 0.001,
                                   tag + ": rows a cell and a gap apart")
                    }
                    const narrow = LayoutEngine.expansionGeometry(layout, count, 48, 6, 140, 7,
                        Object.assign({ side: side, standAbove: 22, standBelow: 12, standWidth: 60 }, base))
                    compare(narrow.cellWidth, 108, tag + ": a narrower stand keeps the name's width")
                }
            }
        }
        // Rings of named children on stands still fit their popup, a step
        // smaller where they must.
        const stands = [
            { settings: { pedestalShape: "disc" }, most: 6 },
            { settings: { pedestalShape: "cube", pedestalLift: 0.5 }, most: 5 }
        ]
        for (const stand of stands) {
            const layout = PlatformGeometry.pedestalLayout(stand.settings, 48)
            verify(layout.drawn, JSON.stringify(stand.settings))
            for (const side of ["top", "bottom", "left", "right"]) {
                for (let count = 2; count <= stand.most; ++count) {
                    const value = LayoutEngine.expansionGeometry("ring", count, 48, 6, 140, 4, {
                        maximumWidth: 620, maximumHeight: 400, labelWidth: 108, labelHeight: 36.65625,
                        compactPath: true, side: side, standAbove: layout.above,
                        standBelow: layout.below + 2, standWidth: layout.width })
                    verify(value.width <= 620 && value.height <= 400,
                           stand.settings.pedestalShape + "/" + side + "/" + count + ": the ring fits, "
                           + value.width + "x" + value.height)
                }
            }
        }
    }

    function test_compatibilityUtilitiesRemainAvailable() {
        const value = geometry("horizontal", 3)
        compare(LayoutEngine.nearestIndex(
                    "horizontal", 3, value, 0,
                    value.padding + value.iconSize + value.spacing
                    + value.iconSize / 2,
                    value.padding + value.iconSize / 2,
                    6, "upright", "runtime"), 1)

        const offset = LayoutEngine.anchorOffset(
            "bottom-right", 500, 420,
            LayoutEngine.metrics(
                "polygon", 4, 40, 8, 1, 120, 2, 12, false, 0, 4))
        compare(offset.x, 196)
        compare(offset.y, 116)

        const expansion = LayoutEngine.expansionOffset(
            "horizontal", 2, 5, 40, 8, 120, 2)
        compare(expansion.x, 0)
        compare(expansion.y, 0)
    }
}
