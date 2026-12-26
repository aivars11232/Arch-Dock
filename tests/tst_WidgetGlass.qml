import QtQuick
import QtTest
import ArchDock.Rendering 1.0

// The glass a bar's clock, tray and other widgets stand on: letters can be
// read on every kind of it over anything, the viewer can have it clearer or
// thicker, and in the panel's own manner it is made as each look is.
TestCase {
    id: test
    name: "WidgetGlass"

    function hue(value) {
        const colour = Qt.hsla(value, 0.8, 0.5, 1)
        return { r: colour.r, g: colour.g, b: colour.b }
    }
    // A look as the panel tells the glass of it.
    function lookOf(own) {
        const ends = own.contour ? own.contour.ends || ({}) : ({})
        return { family: own.family, ends: String(ends.kind || (ends.start || ({})).kind || ""), own: own }
    }
    // What a bubble's middle is like on the darkest and the brightest of what
    // lies under it.
    function seen(glass, tone) {
        const own = WidgetGlassRules.brightness(glass.veil), part = glass.veil.a
        return { low: tone.low + (own - tone.low) * part, high: tone.high + (own - tone.high) * part }
    }

    function test_lettersCanBeRead_data() {
        return ["clear", "frosted", "tinted", "dark", "light", "panel"].map(function(kind) { return { tag: kind } })
    }
    function test_lettersCanBeRead(data) {
        const wrong = []
        for (const text of ["auto", "light", "dark"]) for (const clearness of [0, 0.25, 0.5]) for (let mean = 0; mean <= 1.001; mean += 0.1)
            for (const spread of [0, 0.15, 0.4]) for (const tint of [null, hue(0), hue(0.15), hue(0.6)]) {
                const tone = { low: Math.max(0, mean - spread), mean: mean, high: Math.min(1, mean + spread), colour: hue(mean) }
                const glass = WidgetGlassRules.made({ kind: data.tag, clearness: clearness, colour: tint, text: text, look: null, lamp: null }, tone)
                const middle = seen(glass, tone), says = [text, clearness, mean.toFixed(1), spread, tint ? "tint" : "", JSON.stringify(middle)].join(" ")
                if (text !== "auto" && glass.light !== (text === "light")) wrong.push("letters " + says)
                if (!(glass.veil.a >= 0 && glass.veil.a <= 1)) wrong.push("veil " + says)
                if (glass.light ? middle.high > WidgetGlassRules.brightest + 0.01 : middle.low < WidgetGlassRules.darkest - 0.01) wrong.push(says)
            }
        verify(wrong.length === 0, wrong.length + " cannot be read: " + wrong.slice(0, 4).join("; "))
    }

    // More see-through the farther the viewer moves it.
    function test_clearnessClears() {
        const tone = { low: 0.2, mean: 0.3, high: 0.4, colour: hue(0.6) }
        for (const kind of Object.keys(WidgetGlassRules.kinds)) {
            let last = 1
            for (const clearness of [0, 0.25, 0.5, 0.75, 1]) {
                const veil = WidgetGlassRules.made({ kind: kind, clearness: clearness, text: "auto" }, tone).veil.a
                verify(veil < last, kind + " " + clearness + ": " + veil + " after " + last)
                last = veil
            }
        }
        // Before anything is known of what lies under it, too.
        verify(WidgetGlassRules.made({ kind: "frosted" }, null).veil.a > 0)
    }

    // The corners fit the bubble, whatever its shape and however thin it is.
    function test_cornersFit() {
        for (const shape of ["round", "rounded", "square", "cut", "panel"]) for (const deep of [4, 12, 24, 37, 60, 120])
            for (const own of [null].concat(DecorationCatalogue.decorations)) {
                const look = own ? lookOf(own) : null
                const outline = WidgetGlassRules.outline(shape, deep, look), says = shape + " " + deep + " " + (own ? own.id : "")
                verify([0, 1, 2, 3].includes(outline.form), says)
                verify(outline.corner > 0 && outline.corner <= deep, says)
                verify(outline.form !== 0 || outline.corner <= deep / 2 + 0.01, says)
                if (shape !== "panel") break
            }
    }

    // How far in from its end it is wide enough for a line of letters: none of
    // that line stands out of a point or a round corner.
    function test_roomAtItsEnd() {
        const round = { form: 0, corner: 20 }
        fuzzyCompare(WidgetGlassRules.endRoom(round, 40, 32), 8, 0.01)
        fuzzyCompare(WidgetGlassRules.endRoom({ form: 1, corner: 18 }, 40, 32), 14, 0.01)
        compare(WidgetGlassRules.endRoom({ form: 0, corner: 5 }, 40, 28), 0)
        for (const form of [0, 1, 2, 3]) for (const corner of [6, 12, 20]) {
            const made = { form: form, corner: corner }
            fuzzyCompare(WidgetGlassRules.endRoom(made, 40, 40), corner, 0.01, form + " " + corner)
            let last = 0
            for (const across of [4, 16, 24, 32, 38]) {
                const room = WidgetGlassRules.endRoom(made, 40, across)
                verify(room >= last && room <= corner, form + " " + corner + " " + across + ": " + room)
                last = room
            }
        }
    }

    // In the panel's manner: every look has what its bubble shows besides its
    // rim, and looks of different kinds differ.
    function test_everyLookHasItsBubble() {
        const seenMarks = {}, tone = { low: 0.2, mean: 0.3, high: 0.4, colour: hue(0.1) }
        for (const own of DecorationCatalogue.decorations) {
            const glass = WidgetGlassRules.made({ kind: "panel", look: lookOf(own), lamp: WidgetGlassRules.lampOf(own, "") }, tone)
            verify(Number.isInteger(glass.mark) && glass.mark >= 0 && glass.mark <= 14, own.id + ": " + glass.mark)
            verify(glass.rim.a === 1 && glass.trim.r >= 0, own.id)
            seenMarks[glass.mark] = true
        }
        verify(Object.keys(seenMarks).length >= 12, Object.keys(seenMarks).join(" "))
        // Only this kind has them.
        compare(WidgetGlassRules.made({ kind: "frosted", look: { family: "gem", ends: "", own: null } }, tone).mark, 0)
    }
    // Each table row is a look there is.
    function test_marksNameLooksThereAre() {
        const ids = DecorationCatalogue.decorations.map(function(own) { return own.id })
        compare(Object.keys(WidgetGlassRules.marksOfLook).filter(function(id) { return !ids.includes(id) }).join(", "), "")
        compare(Object.keys(WidgetGlassRules.marksOfLook).filter(function(id) { return WidgetGlassRules.marks[WidgetGlassRules.marksOfLook[id]] === undefined }).join(", "), "")
    }
}
