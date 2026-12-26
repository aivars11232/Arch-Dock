// The row of a bar without its windows: the functions of the bar's own main.qml
// (plasma-bar-containment/contents/ui/main.qml), run on made-up widgets laid
// out as its GridLayout lays them out. PanelWindowCapabilityTest evaluates this
// file and calls check() with that source; it answers with what went wrong.
(function(source) {
    const body = name => source.match(new RegExp("\\n    function " + name + "\\(([^\\n]*)\\) \\{\\n([\\s\\S]*?)\\n    \\}\\n"))
        || source.match(new RegExp("\\n    function " + name + "\\(([^\\n]*)\\) \\{(.*)\\}\\n"))
    const worked = name => source.match(new RegExp("\\n    readonly property var " + name + ": \\{\\n([\\s\\S]*?)\\n    \\}\\n"))[1]
    const names = ["clearOf", "leadOf", "wholeRoom", "roomAfter", "keptGaps", "savedGaps", "heldBack", "pieceGaps", "drawnSpans",
                   "spansBefore", "planMove", "pieceOrder", "applyPlan", "nearEnd"]

    // `widgets`: { token, ownAlong, group, piece, launcher }; a piece is one the
    // look has a place for, while `look` is on.
    function bar(length, arrangement, gaps, widgets) {
        const kept = { Arrangement: arrangement, AppletGaps: gaps, writeConfig: function() {} }
        const row = { children: [] }, Qt = { point: (x, y) => ({ x: x, y: y }) }
        const root = { look: false, barLong: length, mostLong: length, vertical: false, flipped: false, endCaps: { start: 0, end: 0 },
                       iconGap: 8, groupLead: 0, hiltEnd: 0, launcherAtStart: false, editStrip: 0, trayCapRoom: 0, addSpotLong: 0,
                       alongStart: 0, bladeHilt: true, launcherPlace: { both: false }, widgetRoom: { start: 0, end: 0 }, appletOrder: [] }
        const Plasmoid = { configuration: kept, corona: { moveWidget: function(own, applet, index) {
            root.appletOrder = root.appletOrder.filter(id => id !== String(applet.id))
            root.appletOrder.splice(index, 0, String(applet.id))
        } } }
        const get = (name, value) => Object.defineProperty(root, name, { get: value })
        get("sequence", () => {
            const tokens = kept.Arrangement.split(";").filter(token => token)
            return tokens.concat(row.children.map(slot => slot.token).filter(token => !tokens.includes(token)))
        })
        get("arrangement", () => kept.Arrangement.split(";").filter(token => token))
        get("appletGaps", () => {
            const own = {}
            for (const entry of kept.AppletGaps.split(";").filter(entry => entry))
                own[entry.slice(0, entry.lastIndexOf(":"))] = Number(entry.slice(entry.lastIndexOf(":") + 1))
            return own
        })
        const inOrder = slots => slots.sort((a, b) => a.place - b.place)
        get("pieceSlots", () => root.look ? inOrder(row.children.filter(slot => slot.piece)) : [])
        root.inRow = () => inOrder(row.children.filter(slot => !root.pieceSlots.includes(slot)))
        get("firstSlot", () => root.inRow()[0])
        for (const name of names)
            root[name] = new Function("root", "row", "Plasmoid", "Qt", "return function(" + body(name)[1] + ") {" + body(name)[2] + "\n}")(root, row, Plasmoid, Qt)
        const room = new Function("root", "row", worked("rowRoom"))
        get("rowRoom", () => room(root, row))
        root.isLauncher = slot => !!(slot && slot.launcher)
        root.kept = kept
        root.slot = token => row.children.find(slot => slot.token === token)
        root.add = function(widget) {
            const slot = Object.assign({ trail: 0, editRoom: 0, group: false, spacer: false, filler: false, takesNoRoom: false, visible: true,
                                         plasmaApplet: widget.group ? null : { id: Number(widget.token) } }, widget)
            Object.defineProperty(slot, "place", { get: () => root.sequence.indexOf(slot.token) })
            row.children.push(slot)
            if (!slot.group)
                root.appletOrder.push(slot.token)
            return slot
        }
        // Lays them out: `from` is where each starts along the bar, `end` where
        // the row does.
        root.lay = function() {
            for (const slot of row.children) {
                slot.visible = !root.pieceSlots.includes(slot)
                slot.editRoom = slot.trail = root.editStrip
                slot.preferredAlong = slot.width = slot.ownAlong
                slot.height = 0
            }
            const shown = root.inRow()
            if (shown.length)
                shown[shown.length - 1].trail += root.roomAfter(shown[shown.length - 1], true)
            const rooms = root.rowRoom
            root.end = 0
            for (const slot of shown) {
                const lead = rooms[slot.token].lead, takes = root.wholeRoom(lead + slot.width + slot.trail)
                slot.from = root.end + lead + (root.flipped ? takes - lead - slot.width - slot.trail : 0)
                slot.x = root.flipped ? root.barLong - slot.from - slot.width : slot.from
                root.end += takes
            }
            return shown.map(slot => slot.token + "@" + Math.round(slot.from)).join(" ")
        }
        root.resize = function(length) { root.barLong = root.mostLong = length; return root.lay() }
        root.plan = function(slot, shift) { return root.planMove(slot, shift, slot.from + slot.width / 2 + shift) }
        root.state = () => root.lay() + " (" + kept.Arrangement + ", " + kept.AppletGaps + ", " + root.appletOrder.join(" ") + ")"
        for (const widget of widgets)
            root.add(widget)
        root.lay()
        return root
    }

    // The same rows each time.
    let seed = 11
    const any = function(count) { seed = (seed * 1103515 + 12345) % 2147483647; return Math.floor(seed / 97) % count }
    // Two to six widgets, some with free room before them, the last with all that
    // is left: it stands at the end of the bar.
    function full() {
        const widgets = [], count = 2 + any(5)
        for (let id = 1; id <= count; ++id) {
            const kind = any(4), long = 30 + any(200) + any(10) / 10
            if (kind === 0 && !widgets.some(widget => widget.launcher))
                widgets.push({ token: String(id), ownAlong: 44, piece: true, launcher: true })
            else if (kind === 1 && !widgets.some(widget => widget.piece && !widget.launcher))
                widgets.push({ token: String(id), ownAlong: 60, piece: true })
            else
                widgets.push(kind === 2 ? { token: "group:" + id, ownAlong: long, group: true } : { token: String(id), ownAlong: long })
        }
        const made = bar(1920, widgets.map(widget => widget.token).join(";"), "", widgets), gaps = {}
        made.flipped = any(3) === 0
        const save = () => { made.kept.AppletGaps = made.sequence.filter(token => gaps[token]).map(token => token + ":" + gaps[token]).join(";"); made.lay() }
        for (const widget of widgets.slice(1, -1))
            if (any(3) === 0)
                gaps[widget.token] = 1 + any(200)
        save()
        gaps[widgets[count - 1].token] = 1920 - made.end
        save()
        return made
    }
    return function(rounds) {
        const wrong = [], tried = {}
        const say = function(what, made, before) { if (wrong.length < 12) wrong.push(what + ": " + before + " -> " + made.state()) }
        const atEnd = made => made.end > made.barLong - 1.01
        // After a move on a bar that was short for a time each of the others is
        // back where it stood, or still where it was shown then.
        const strays = (row, one, long, shown) => row.filter((slot, k) => slot !== one && Math.abs(slot.from - long[k]) > 1.01
                                                                          && Math.abs(slot.from - shown[k]) > 1.01).map(slot => slot.token)
        for (let round = 0; round < rounds; ++round) {
            const made = full(), before = made.state(), order = made.kept.Arrangement, kind = round % 6
            const row = made.inRow(), long = row.map(slot => slot.from), last = row[row.length - 1], short = 1920 - 150 - any(400)
            const one = row[any(row.length)]
            tried[kind] = (tried[kind] || 0) + 1
            if (kind === 0) {
                // Let go where it began, also on a bar that is short for a time.
                made.resize(any(2) ? short : 1920)
                made.applyPlan(one, made.plan(one, 0))
                made.resize(1920)
                if (made.state() !== before)
                    say("moved by nothing", made, before)
            } else if (kind === 1) {
                // Moved on a bar that is short for a time: all stand where they were
                // shown, and what is at the end is so again on the long bar.
                made.resize(short)
                const from = row.map(slot => slot.from), shift = any(1200) - 600, plan = made.plan(one, shift)
                made.applyPlan(one, plan)
                made.lay()
                if (plan.free && row.some((slot, k) => Math.abs(slot.from - (slot === one ? plan.at : from[k])) > 1.01))
                    say("not where it was shown, by " + shift, made, before)
                const still = atEnd(made)
                made.resize(1920)
                if (plan.free && still && !atEnd(made))
                    say("no longer at the end, " + one.token + " by " + shift, made, before)
                if (plan.free && strays(row, one, long, from).length)
                    say("not back: " + strays(row, one, long, from) + ", " + one.token + " by " + shift, made, before)
            } else if (kind === 2) {
                // One let go from the widget window, beside which the bar is short,
                // and which closes before or after that has its place.
                made.resize(short)
                const from = row.map(slot => slot.from)
                const spans = made.drawnSpans(null).map(span => ({ token: span.slot.token, start: span.start, end: span.end }))
                const held = made.heldBack(), come = made.add({ token: "99", ownAlong: 30 + any(150) }), at = any(short)
                made.resize(any(2) ? short : 1920)
                const plan = made.planMove(come, at - come.width / 2 - made.nearEnd(come), at, made.spansBefore(come, spans), held)
                made.applyPlan(come, plan, true)
                made.resize(1920)
                if (plan.free && !atEnd(made))
                    say("no longer at the end, one of " + come.width + " came at " + at, made, before)
                // (Let go behind the last one, it stands at the end itself.)
                if (plan.free && plan.sequence.indexOf(come) < row.length && strays(row, null, long, from).length)
                    say("not back: " + strays(row, null, long, from) + ", one of " + come.width + " came at " + at, made, before)
            } else if (kind === 3) {
                // A look with places for some of them put on, one moved a little, the
                // look taken off: the same order, and the free room before a power
                // button at the end is still there. (Also on a bar nothing was
                // ever moved on, which has no order of its own.)
                if (any(3) === 0)
                    made.kept.Arrangement = ""
                made.look = true
                made.widgetRoom = { start: any(50), end: any(50) }
                made.lay()
                const shown = made.inRow()
                if (!shown.length)
                    continue
                const moved = shown[any(shown.length)], shift = any(60) - 30, plan = made.plan(moved, shift)
                made.applyPlan(moved, plan)
                made.look = false
                made.widgetRoom = { start: 0, end: 0 }
                made.lay()
                if (plan.free && made.kept.Arrangement !== order)
                    say("another order, " + moved.token + " by " + shift, made, before)
                if (plan.free && last.piece && last.from + last.width < 1918)
                    say("the end left, " + moved.token + " by " + shift, made, before)
            } else if (kind === 4) {
                // The same, one moved far or come from the widget window: it stands
                // where it was shown, and the power button is at the end again.
                made.look = true
                made.lay()
                const shown = made.inRow(), comes = any(2) === 0, at = any(1920)
                if (!shown.length)
                    continue
                const spans = made.drawnSpans(null).map(span => ({ token: span.slot.token, start: span.start, end: span.end }))
                const moved = comes ? made.add({ token: "99", ownAlong: 30 + any(150) }) : shown[any(shown.length)]
                made.lay()
                const plan = comes ? made.planMove(moved, at - moved.width / 2 - made.nearEnd(moved), at, made.spansBefore(moved, spans))
                                   : made.planMove(moved, at - moved.width / 2 - moved.from, at)
                made.applyPlan(moved, plan, comes)
                made.lay()
                if (plan.free && Math.abs(moved.from - plan.at) > 1.01)
                    say("not where it was shown, " + moved.token + " to " + at, made, before)
                made.look = false
                made.lay()
                // (Icons that come first in the row on the look keep no gap there.)
                if (last.piece && plan.free && last.from + last.width < 1918 - (moved.group ? made.iconGap : 0))
                    say("the end left, " + moved.token + " to " + at, made, before)
            } else {
                // More room at the look's end and strips beside each, for the time of
                // edit mode only.
                made.widgetRoom = { start: 0, end: 104 }
                made.editStrip = 22
                made.lay()
                const plan = made.plan(row[0], any(200)), stays = plan.sequence[plan.sequence.length - 1] === last
                made.applyPlan(row[0], plan)
                made.widgetRoom = { start: 0, end: 0 }
                made.editStrip = 0
                made.lay()
                if (plan.free && stays && !atEnd(made))
                    say("edit mode's room is kept", made, before)
            }
        }
        // The launcher, with free room before it, and the power button change places
        // on the look: the clock behind them stands still.
        const swapped = bar(1920, "1;2;3;4", "1:600", [{ token: "1", ownAlong: 50, piece: true, launcher: true }, { token: "2", ownAlong: 200 },
                                                       { token: "3", ownAlong: 50, piece: true }, { token: "4", ownAlong: 100 }])
        swapped.look = true
        const before = swapped.state(), clock = swapped.slot("4").from
        const sequence = swapped.pieceOrder(swapped.slot("1"), 1, [swapped.slot("2"), swapped.slot("4")])
        swapped.applyPlan(swapped.slot("1"), { sequence: sequence, gaps: swapped.pieceGaps(sequence) })
        swapped.lay()
        if (swapped.slot("4").from !== clock || swapped.kept.Arrangement !== "3;2;1;4")
            say("two buttons changed places", swapped, before)
        return wrong.join("\n")
    }
})
