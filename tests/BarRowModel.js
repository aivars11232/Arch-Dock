// The row of a bar without its windows: the functions of the bar's own main.qml
// (plasma-bar-containment/contents/ui/main.qml), run on made-up widgets laid
// out as its GridLayout lays them out. PanelWindowCapabilityTest evaluates this
// file and calls check() with that source and TrayOrder.js's; it answers with
// what went wrong.
(function(source, trayOrder) {
    const TrayOrder = new Function(trayOrder.replace(".pragma library", "") + "\nreturn { keys, arranged, moved, kept }")()
    const body = name => source.match(new RegExp("\\n    function " + name + "\\(([^\\n]*)\\) \\{\\n([\\s\\S]*?)\\n    \\}\\n"))
        || source.match(new RegExp("\\n    function " + name + "\\(([^\\n]*)\\) \\{(.*)\\}\\n"))
    const worked = name => source.match(new RegExp("\\n    readonly property (?:var|real) " + name + ": \\{\\n([\\s\\S]*?)\\n    \\}\\n"))[1]
    const names = ["clearOf", "leadOf", "wholeRoom", "roomAfter", "keptGaps", "savedGaps", "ownGaps", "heldBack", "pieceGaps", "drawnSpans",
                   "spansBefore", "planMove", "pieceOrder", "withPieces", "applyPlan", "nearEnd", "glassGap", "leastRoom", "glassParts",
                   "borderUnder", "withParts", "seenGaps", "takeIconFit"]
    // The bubbles of glass its widgets stand on: "off", "one", "together" or "each".
    let glass = "off"

    // `widgets`: { token, ownAlong, group, piece, launcher, takesNoRoom, away }; a piece
    // is one the look has a place for, while `look` is on, of the launchers only
    // the first there is.
    function bar(length, arrangement, gaps, widgets) {
        const kept = { Arrangement: arrangement, AppletGaps: gaps, writeConfig: function() {} }
        const row = { children: [] }, Qt = { point: (x, y) => ({ x: x, y: y }) }
        const root = { look: false, barLong: length, mostLong: length, vertical: false, flipped: false, endCaps: { start: 0, end: 0 },
                       iconGap: 8, groupLead: 0, hiltEnd: 0, launcherAtStart: false, editStrip: 0, stripLong: 22, trayCapRoom: 0, addSpotLong: 0,
                       alongStart: 0, bladeHilt: true, launcherPlace: { both: false }, widgetRoom: { start: 0, end: 0 }, appletOrder: [],
                       dockPlasmaApplet: { id: 900 }, moves: 0, glass: glass, alonePlugins: ["org.kde.plasma.systemtray", "org.kde.plasma.notifications"],
                       glassRoom: glass === "off" ? 0 : 8, glassBetween: 4, glassDeep: 32, trayCapMiddle: 0 }
        const Plasmoid = { configuration: kept, applets: [root.dockPlasmaApplet], corona: { moveWidget: function(own, applet, index, places, gaps, away) {
            ++root.moves
            root.takenBack = places + " " + gaps
            root.appletOrder = root.appletOrder.filter(id => id !== String(applet.id))
            root.appletOrder.splice(index, 0, String(applet.id))
        } } }
        const get = (name, value) => Object.defineProperty(root, name, { get: value })
        // The dock's one group of icons, parted as the arrangement has it: icons 40
        // long with 8 between them.
        root.icons = []
        get("dockGroups", () => {
            const parts = [{ id: "main", icons: [] }]
            for (const icon of root.icons) {
                if (root.arrangement.includes("group:main~" + icon))
                    parts.push({ id: "main~" + icon, icons: [] })
                parts[parts.length - 1].icons.push(icon)
            }
            return parts.map(part => Object.assign(part, { length: Math.max(0, part.icons.length * 48 - 8),
                borders: part.icons.slice(1).map((icon, k) => ({ at: k * 48 + 44, part: "main~" + icon })) }))
        })
        root.partIcons = function() {
            const parts = root.dockGroups.filter(part => part.icons.length)
            row.children = row.children.filter(slot => !slot.group)
            for (const part of parts)
                root.add({ token: "group:" + part.id, ownAlong: part.length, group: true })
            return root.lay()
        }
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
        root.buttonKind = slot => slot.launcher ? 0 : slot.piece ? Number(slot.token) : -1
        get("pieceSlots", () => {
            const shown = inOrder(row.children.filter(slot => !slot.takesNoRoom))
            if (root.look && !root.bladeHilt)
                return root.isLauncher(shown[0]) ? [shown[0]] : []
            return shown.filter((slot, k) => root.look && root.buttonKind(slot) >= 0
                                             && k === shown.findIndex(other => root.buttonKind(other) === root.buttonKind(slot)))
        })
        root.inRow = () => inOrder(row.children.filter(slot => !slot.takesNoRoom && !root.pieceSlots.includes(slot)))
        get("firstSlot", () => root.inRow()[0])
        for (const name of names)
            root[name] = new Function("root", "row", "Plasmoid", "Qt", "return function(" + body(name)[1] + ") {" + body(name)[2] + "\n}")(root, row, Plasmoid, Qt)
        const laid = new Function("root", "row", worked("rowLaid"))
        get("rowLaid", () => laid(root, row))
        get("rowRoom", () => root.rowLaid.room)
        // Its groups of icons drawn as small as they have to be (`whole`: how long
        // one is with its icons as large as they are set), and the dock's gap and
        // its room before them with them.
        const asked = new Function("row", "roomSpare", worked("iconFitAsked"))
        const spare = new Function("roomLong", "addSpotLong", "rowLaid", "return " + source.match(/\n    readonly property real roomSpare: (.*)\n/)[1])
        Object.assign(root, { roomLong: 0, iconFit: 1 })
        get("roomSpare", () => spare(root.roomLong, root.addSpotLong, root.rowLaid))
        get("iconFitAsked", () => asked(row, root.roomSpare))
        get("groupWholes", () => row.children.filter(slot => slot.group).reduce((wholes, slot) => Object.assign(wholes, { [slot.token]: slot.wholeAlong }), {}))
        root.settle = function(room) {
            root.roomLong = room
            root.lay()
            for (let turn = 1; turn < 60; ++turn) {
                const fit = root.iconFit
                root.takeIconFit()
                for (const slot of row.children.filter(slot => slot.whole))
                    slot.ownAlong = slot.whole * root.iconFit
                root.iconGap = 8 * root.iconFit
                root.groupLead = 20 * root.iconFit
                root.lay()
                if (root.iconFit === fit)
                    return turn
            }
            return Infinity
        }
        // (`putBetween`: something was put between two others that came from or
        // to behind one that is hidden with free room of its own; `headed`: on a
        // look, with one that is hidden as the row's first, behind which a button
        // stays where it is.)
        const apply = root.applyPlan, behindHidden = function(slot) {
            const before = root.inRow().slice(0, Math.max(0, root.inRow().indexOf(slot))), last = before.filter(other => !other.away).pop()
            return before.slice(before.indexOf(last) + 1).some(other => root.appletGaps[other.token] > 0)
        }
        root.applyPlan = function(slot, plan, arrived) {
            const from = behindHidden(slot)
            apply(slot, plan, arrived)
            root.putBetween = Boolean(plan && !plan.free) && (from || behindHidden(slot))
            root.headed = root.headed || root.look && root.firstSlot.away
        }
        root.isLauncher = slot => !!(slot && slot.launcher)
        root.kept = kept
        root.slot = token => row.children.find(slot => slot.token === token)
        root.add = function(widget) {
            const slot = Object.assign({ get wholeAlong() { return this.whole || this.ownAlong }, get minimumAlong() { return this.least || this.ownAlong }, trail: 0, editRoom: 0, group: false, spacer: false, filler: false, takesNoRoom: false, away: false, visible: true,
                                         glassed: glass !== "off" && !widget.group && !widget.piece,
                                         plasmaApplet: widget.group ? null : { id: Number(widget.token) } }, widget)
            Object.defineProperty(slot, "place", { get: () => root.sequence.indexOf(slot.token) })
            row.children.push(slot)
            if (slot.plasmaApplet)
                Plasmoid.applets.push(slot.plasmaApplet)
            const id = slot.group ? "900" : slot.token
            if (!root.appletOrder.includes(id))
                root.appletOrder.push(id)
            return slot
        }
        // Lays them out: `from` is where each starts along the bar, `end` where
        // the row does.
        root.lay = function() {
            for (const slot of row.children) {
                slot.visible = !slot.takesNoRoom && !root.pieceSlots.includes(slot)
                slot.editRoom = slot.trail = root.editStrip
                slot.preferredAlong = slot.width = slot.ownAlong
                slot.height = 0
            }
            const shown = root.inRow(), last = shown.filter(slot => !slot.away).pop()
            if (last)
                last.trail += root.roomAfter(last, true)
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
        // A widget asks to be hidden, and to be seen again.
        root.hide = function(token, away) {
            const slot = root.slot(token)
            slot.long = slot.long || slot.ownAlong
            slot.glass = slot.glass === undefined ? slot.glassed : slot.glass
            slot.away = away
            slot.ownAlong = away ? 0 : slot.long
            slot.glassed = slot.glass && !away
            return root.lay()
        }
        root.remove = function(token) {
            row.children.splice(row.children.indexOf(root.slot(token)), 1)
            root.appletOrder = root.appletOrder.filter(id => id !== token)
            kept.Arrangement = kept.Arrangement.split(";").filter(other => other !== token).join(";")
            root.lay()
        }
        root.resize = function(length) { root.barLong = root.mostLong = root.roomLong = length; return root.lay() }
        root.plan = function(slot, shift) { return root.planMove(slot, shift, slot.from + slot.width / 2 + shift) }
        root.state = () => root.lay() + " (" + kept.Arrangement + ", " + kept.AppletGaps + ", " + root.appletOrder.join(" ") + ")"
        for (const widget of widgets)
            root.add(widget)
        root.lay()
        return root
    }

    // The same rows each time.
    let seed = 11, hidden = 7
    const any = function(count) { seed = (seed * 1103515 + 12345) % 2147483647; return Math.floor(seed / 97) % count }
    // Two to six widgets, some with free room before them, the last with all that
    // is left: it stands at the end of the bar.
    // (`mayHide`: edit mode shows all.)
    function full(mayHide) {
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
        made.roomLong = 1920
        made.flipped = any(3) === 0
        const save = () => { made.kept.AppletGaps = made.sequence.filter(token => gaps[token]).map(token => token + ":" + gaps[token]).join(";"); made.lay() }
        for (const widget of widgets.slice(1, -1))
            if (any(3) === 0)
                gaps[widget.token] = 1 + any(200)
        save()
        // In some rows one of the widgets, or two, ask to be hidden.
        hidden = (hidden * 48271) % 2147483647
        const plain = widgets.slice(0, -1).filter(widget => !widget.group && !widget.piece)
        if (mayHide && widgets.length > 2 && plain.length > 0 && hidden % 3 === 0)
            for (const widget of widgets.length > 3 && hidden % 2 === 0 ? plain.slice(0, 2) : [plain[hidden % plain.length]])
                made.hide(widget.token, true)
        // (Twice: that room holds the glass round it too.)
        for (let k = 0; k < 2; ++k) {
            gaps[widgets[count - 1].token] = (gaps[widgets[count - 1].token] || 0) + 1920 - made.end
            save()
        }
        // `without`: the same bar with none that is hidden there, and what each had
        // before it as the next one's. (Not where that is a button, which has it
        // for itself only while a look has a place for it.)
        const away = widget => made.slot(widget.token).away, own = {}, rest = widgets.filter(widget => !away(widget)).map(widget => Object.assign({}, widget))
        let over = 0
        for (const widget of widgets) {
            own[widget.token] = (gaps[widget.token] || 0) + over
            over = away(widget) ? own[widget.token] : 0
        }
        if (rest.length < widgets.length && !widgets.some((widget, k) => widget.piece && k > 0 && away(widgets[k - 1]))) {
            made.without = bar(1920, rest.map(widget => widget.token).join(";"), rest.filter(widget => own[widget.token])
                .map(widget => widget.token + ":" + own[widget.token]).join(";"), rest)
            made.without.flipped = made.flipped
            made.without.roomLong = 1920
            // (What of the last one's is that.)
            made.without.notItsOwn = own[widgets[count - 1].token] - (gaps[widgets[count - 1].token] || 0)
            made.without.lay()
        }
        return made
    }
    // The bar's record goes along: its widgets in the order they have on the bar,
    // and the dock (900) where its first icons stand.
    const recorded = made => made.appletOrder.join(";") === made.sequence
        .map(token => token === (made.inRow().find(slot => slot.group) || {}).token ? "900" : token)
        .filter(token => made.appletOrder.includes(token)).join(";")
    // (With glass, what happens on one look: the room it takes is not told apart
    // from the free room it lies in, and with the look off that is a little less.)
    return function(rounds, bubbles) {
        glass = bubbles || "off"
        const wrong = [], tried = {}
        let compared = 0
        const say = function(what, made, before) { if (wrong.length < 12) wrong.push(what + ": " + before + " -> " + made.state()) }
        const atEnd = made => made.end > made.barLong - 1.01
        // After a move on a bar that was short for a time each of the others is
        // back where it stood, or still where it was shown then.
        const strays = (row, one, long, shown) => row.filter((slot, k) => slot !== one && Math.abs(slot.from - long[k]) > 1.01
                                                                          && Math.abs(slot.from - shown[k]) > 1.01).map(slot => slot.token)
        // Two gaps give way on a short bar, the one before the clock whole: a
        // small move of the first widget takes neither's room for the other.
        const two = bar(5000, "1;group:2;3;4", "group:2:200;3:100", [{ token: "1", ownAlong: 100 }, { token: "group:2", ownAlong: 300, group: true },
                                                                     { token: "3", ownAlong: 100 }, { token: "4", ownAlong: 60 }])
        const whole = two.resize(two.end), stood = two.slot("group:2").from
        two.resize(two.end - 150)
        two.applyPlan(two.slot("1"), two.plan(two.slot("1"), 20))
        two.resize(two.end + 150)
        if (Math.abs(two.slot("group:2").from - stood) > 1.01 || !atEnd(two))
            say("a gap's room went to another", two, whole)
        // Twenty icons, a clock that may be shorter and a power button, for which a
        // side of 1080 px is too short: the free room goes first, the clock is as
        // short as it can be, then the icons are drawn smaller, by no more than
        // they have to be. With room again all is as it was.
        const crowded = bar(3000, "group:1;2;3", "3:100", [{ token: "group:1", ownAlong: 1192, whole: 1192, group: true },
                                                           { token: "2", ownAlong: 190, least: 60 }, { token: "3", ownAlong: 44 }])
        for (const room of [3000, 1400, 1080, 700, 1090, 3000]) {
            crowded.barLong = crowded.mostLong = room
            const turns = crowded.settle(room), stood = crowded.state()
            crowded.slot("2").ownAlong = 60
            crowded.lay()
            const over = crowded.end - room, fit = crowded.iconFit
            crowded.slot("2").ownAlong = 190
            crowded.lay()
            if (turns > 20 || over > 0.01 || (room > 1390 ? fit !== 1 : fit > 0.95 || over < -8) || (room === 3000 && crowded.slot("3").from < 1400))
                say("a full bar with room for " + room + ", drawn at " + fit + " in " + turns + ", past it by " + over, crowded, stood)
        }
        // The strips of edit mode, and its + where the bar has no room for that
        // outside, take no icon its size where the bar has as much free room; on a
        // fuller one the icons make room for the rest of them. The last widget
        // stays on the bar, and at its end when edit mode is over, also once one
        // was moved in between.
        for (const [icons, spot, moves] of [].concat(...[3, 10, 24, 26].map(icons => [[icons, 0, 0], [icons, 32, 0], [icons, 32, 1]]))) {
            const kept = 1920 - icons * 60 - 228, edited = bar(1920, "group:1;2;3;4;5", "4:" + kept, [
                { token: "group:1", ownAlong: icons * 60 - 12, whole: icons * 60 - 12, group: true }, { token: "2", ownAlong: 40 },
                { token: "3", ownAlong: 40 }, { token: "4", ownAlong: 80 }, { token: "5", ownAlong: 60 }])
            edited.settle(1920)
            const usual = edited.iconFit, stood = edited.slot("5").from
            edited.editStrip = 22
            edited.addSpotLong = spot
            const turns = edited.settle(1920), fit = edited.iconFit, over = edited.end + spot - 1920
            if (moves)
                edited.applyPlan(edited.slot("2"), edited.plan(edited.slot("2"), 12))
            edited.editStrip = edited.addSpotLong = 0
            edited.settle(1920)
            if (usual !== 1 || turns > 20 || edited.iconFit !== 1 || over > 0.01 || Math.abs(edited.slot("5").from - stood) > 1.01 || (icons < 26 ? fit !== 1 : fit < 0.9))
                say("edit mode draws " + icons + " icons at " + fit + " in " + turns + ", past the bar by " + over, edited, usual)
        }
        // Icons parted by widgets, on bars of many lengths they are too long for:
        // their size comes to rest, and with room to spare is as set.
        for (const [parts, more] of [[[7, 7, 6], 1], [[5, 5, 5, 5], 0], [[1, 1, 1], 6], [[2, 9, 1, 4, 3], 3]]) {
            const own = [].concat(...parts.map((icons, k) => [{ token: "group:" + k, ownAlong: icons * 60 - 12, whole: icons * 60 - 12, group: true }]
                .concat(k + 1 < parts.length || more > 0 ? [{ token: String(20 + k), ownAlong: 40 }] : [])))
            for (let k = 1; k < more; ++k)
                own.push({ token: String(40 + k), ownAlong: 40 })
            const many = bar(3000, own.map(widget => widget.token).join(";"), "", own), long = many.settle(3000) && many.end
            for (let room = Math.round(long * 0.5); room < long + 40; room += 7) {
                many.barLong = many.mostLong = room
                const turns = many.settle(room), over = many.end - room
                if (turns > 20 || (many.iconFit > 0.05 && over > 0.01) || (room > long + 20 && many.iconFit !== 1))
                    say(parts.join("+") + " icons with room for " + room + ", drawn at " + many.iconFit + " in " + turns + ", past it by " + over, many, "")
            }
        }
        const seen = made => made.inRow().filter(slot => !slot.away), places = made => seen(made).map(slot => slot.token + "@" + Math.round(slot.from)).join(" ")
        const play = function(kind, made) {
            const before = made.state(), order = made.kept.Arrangement, stood = places(made)
            const row = made.inRow().filter(slot => !slot.away), long = row.map(slot => slot.from), last = row[row.length - 1], short = 1920 - 150 - any(400)
            const one = row[any(row.length)]
            tried[kind] = (tried[kind] || 0) + 1
            if (kind === 0) {
                // Let go where it began, also on a bar that is short for a time.
                made.resize(any(2) ? short : 1920)
                made.applyPlan(one, made.plan(one, 0))
                made.resize(1920)
                if (glass === "off" ? made.state() !== before : made.lay() && places(made) !== stood)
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
                const shown = made.inRow().filter(slot => !slot.away)
                if (!shown.length)
                    return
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
                const shown = made.inRow().filter(slot => !slot.away), comes = any(2) === 0, at = any(1920)
                if (!shown.length)
                    return
                const spans = made.drawnSpans(null).map(span => ({ token: span.slot.token, start: span.start, end: span.end }))
                const held = made.heldBack(), moved = comes ? made.add({ token: "99", ownAlong: 30 + any(150) }) : shown[any(shown.length)]
                made.lay()
                const plan = comes ? made.planMove(moved, at - moved.width / 2 - made.nearEnd(moved), at, made.spansBefore(moved, spans), held)
                                   : made.planMove(moved, at - moved.width / 2 - moved.from, at)
                made.applyPlan(moved, plan, comes)
                made.lay()
                if (plan.free && Math.abs(moved.from - plan.at) > 1.01)
                    say("not where it was shown, " + moved.token + " to " + at, made, before)
                made.look = false
                made.lay()
                // (Icons that come first in the row on the look keep no gap there.)
                if (last.piece && plan.free && last.from + last.width < 1918 - (row.some(slot => slot.group) ? made.iconGap : 0))
                    say("the end left, " + moved.token + " to " + at, made, before)
            } else if (kind === 5) {
                // On a look the last one of the row is moved away from the others,
                // and back again: each button before it stands where it did, and so
                // does one behind it on a bar that is not full, once it is back,
                // but for one with free room before it that it was put on.
                if (any(2) === 0) {
                    made.kept.AppletGaps = made.kept.AppletGaps.split(";").filter(entry => !entry.startsWith(last.token + ":"))
                        .concat(made.notItsOwn > 0 ? last.token + ":" + made.notItsOwn : []).join(";")
                    made.lay()
                }
                const was = made.state(), from = row.map(slot => slot.from), open = made.end < 1500, gaps = made.appletGaps, stands = made.sequence
                const wear = function(on) {
                    made.look = on
                    made.widgetRoom = on ? room : { start: 0, end: 0 }
                    made.lay()
                }
                const room = { start: any(50), end: any(110) }
                wear(true)
                const shown = made.inRow().filter(slot => !slot.away)
                if (!shown.length)
                    return
                const moved = shown[shown.length - 1], shift = any(400), pushed = []
                for (const step of [shift, -shift]) {
                    const plan = made.plan(moved, step)
                    if (!plan.free)
                        break
                    made.applyPlan(moved, plan)
                    wear(false)
                    const gone = row.filter((slot, k) => slot.piece && Math.abs(slot.from - from[k]) > 1.51)
                    const off = gone.filter(slot => (row.indexOf(slot) < row.indexOf(moved) || step < 0 && open && !pushed.includes(slot))
                                                    && Math.abs(slot.from - from[row.indexOf(slot)]) > 1.51 + (moved.group ? made.iconGap : 0))
                    if (step >= 0)
                        pushed.push(...gone.filter(slot => stands.slice(stands.indexOf(moved.token) + 1, stands.indexOf(slot.token) + 1)
                                                               .some(token => made.appletGaps[token] > 0 || gaps[token] > 0)))
                    if (off.length)
                        say("a button elsewhere, " + moved.token + " by " + step, made, was)
                    wear(true)
                }
            } else if (kind === 6) {
                // The last one before the power button at the bar's end is moved on a
                // look that keeps more room there than the button is long, also
                // beside the widget window: without it the button ends the bar.
                // (Some of the free room at the end is before that last one.)
                if (!last.piece || row.length < 2)
                    return
                const ends = row[row.length - 2].token, rooms = Object.assign({}, made.appletGaps), rest = any((rooms[last.token] || 0) + 1)
                rooms[ends] = (rooms[ends] || 0) + rest
                rooms[last.token] -= rest
                made.kept.AppletGaps = made.sequence.filter(token => rooms[token] > 0).map(token => token + ":" + rooms[token]).join(";")
                made.look = true
                made.widgetRoom = { start: 0, end: any(110) }
                made.resize(any(2) ? short : 1920)
                const shown = made.inRow().filter(slot => !slot.away)
                if (!shown.length)
                    return
                const moved = shown[shown.length - 1], shift = 100 - any(400), plan = made.plan(moved, shift)
                made.applyPlan(moved, plan)
                made.look = false
                made.widgetRoom = { start: 0, end: 0 }
                made.resize(1920)
                // (Icons that come first in the row on the look keep no gap there.)
                if (plan.free && last.from + last.width < 1918 - (row.some(slot => slot.group) ? made.iconGap : 0))
                    say("the end left with room there, " + moved.token + " by " + shift, made, before)
            } else if (kind === 7) {
                // A bar arranged in edit mode, full or with room to spare, one moved
                // or come on a look, also one with narrower ends: it stands where it
                // was shown, the others stand still, and with the look off each
                // button stands where it did, but for one it was put on or that
                // stood right against it. One at the bar's end is there again.
                const ends = 28 * any(2), wide = any(3) === 0, strip = 22 * any(2), rooms = {}
                made.widgetRoom = { start: ends, end: ends }
                const order = made.sequence, spare = wide ? 22 * row.length + 32 : 400 + any(900)
                for (const token of order.slice(1))
                    if (any(3) === 0)
                        rooms[token] = 1 + any(150)
                const save = () => { made.kept.AppletGaps = order.filter(token => rooms[token] > 0).map(token => token + ":" + rooms[token]).join(";"); made.lay() }
                made.kept.Arrangement = order.join(";")
                save()
                rooms[last.token] = (rooms[last.token] || 0) + Math.max(0, Math.floor(1920 - spare - made.end))
                save()
                const was = made.state(), from = row.map(slot => slot.from), gaps = made.appletGaps
                made.look = true
                made.widgetRoom = { start: any(60), end: any(110) }
                made.editStrip = strip
                made.lay()
                const shown = made.inRow().filter(slot => !slot.away), comes = any(3) === 0
                if (!shown.length)
                    return
                const spans = made.drawnSpans(null).map(span => ({ token: span.slot.token, start: span.start, end: span.end }))
                const held = made.heldBack(), moved = comes ? made.add({ token: "99", ownAlong: 30 + any(150) }) : shown[any(shown.length)]
                const stood = shown.map(slot => slot.from), at = any(1920), index = row.indexOf(moved)
                made.lay()
                const plan = comes ? made.planMove(moved, at - moved.width / 2 - made.nearEnd(moved), at, made.spansBefore(moved, spans), held)
                                   : made.planMove(moved, at - moved.width / 2 - moved.from, at)
                made.applyPlan(moved, plan, comes)
                made.lay()
                if (!plan.free)
                    return
                if (Math.abs(moved.from - plan.at) > 1.01)
                    say("room to spare: not where it was shown, " + moved.token + " to " + at, made, was)
                if (shown.some((slot, k) => slot !== moved && Math.abs(slot.from - stood[k]) > 1.01))
                    say("room to spare: the others moved, " + moved.token + " to " + at, made, was)
                made.look = false
                made.widgetRoom = { start: ends, end: ends }
                made.editStrip = 0
                made.lay()
                if (wide && last.piece && last.from + last.width < 1920 - spare - ends - 1.5 - (row.some(slot => slot.group) ? made.iconGap : 0))
                    say("arranged in edit mode: the end left, " + moved.token + " to " + at, made, was)
                // (Only buttons before it, it is among the bar's first, which have a
                // rule of their own. In edit mode a strip goes with the moved one.)
                const loose = 1.51 + (row.some(slot => slot.group) ? made.iconGap : 0), now = made.inRow().filter(slot => !slot.away)
                const against = (one, other) => Math.abs(one.from + one.width - other.from) <= loose
                const toMoved = function(slot) {
                    const next = now[now.indexOf(slot) + 1]
                    return Boolean(next) && against(slot, next) && (next === moved || next.piece && toMoved(next))
                }
                const strayed = row.filter((slot, k) => slot.piece && Math.abs(slot.from - from[k]) > loose + strip
                    && [row, now].every(all => all.slice(0, all.indexOf(slot)).some(other => !other.piece))
                    && !against(now[now.indexOf(slot) - 1], slot) && !toMoved(slot))
                if (!wide && strayed.length)
                    say("room to spare: a button elsewhere, " + strayed.map(slot => slot.token) + " for " + moved.token + " to " + at, made, was)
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
            if (!recorded(made))
                say("the record has another order", made, before)
        }
        // What is seen stands where it would if none were hidden there.
        const alike = (one, other) => seen(one).length === seen(other).length
            && seen(one).every((slot, k) => slot.token === seen(other)[k].token && Math.abs(slot.from - seen(other)[k].from) < 1.51)
        // Plays one round on a bar and, where one or two hide on it, the same
        // on that bar without them.
        const both = function(kind, made) {
            const before = made.state(), least = made.without && alike(made, made.without), from = seed
            play(kind, made)
            // (Put between others, one leaves the free room that is not its own.)
            if (!made.without || made.putBetween || made.headed)
                return
            ++compared
            const next = seed
            seed = from
            play(kind, made.without)
            seed = next
            if (!least || !alike(made, made.without))
                say((least ? "one that is hidden is in the way, kind " + kind : "one that is hidden takes room") + ", without it "
                    + made.without.state() + " and with it", made, before)
        }
        for (let round = 0; round < rounds; ++round) {
            const kind = glass === "off" ? round % 9 : [0, 1, 2, 8][round % 4]
            both(kind, full(kind < 7))
        }
        // The same moves on a look that has a hilt at the bar's start, and room
        // before its widgets, some of them clear of the panel's end; now and then
        // a spacer comes first.
        for (let round = 0; round < rounds / 4; ++round) {
            const made = full(true), hilt = any(3) ? 30 + any(90) : 0, clear = any(2) * any(90), start = any(50)
            const lead = made.inRow()[0], empty = any(3) === 0 && !lead.away && !lead.group && !lead.piece
            for (const one of made.without ? [made, made.without] : [made]) {
                one.hiltEnd = hilt
                one.widgetRoom = { start: start, end: 0, clearStart: clear }
                one.alongStart = start
                if (empty)
                    Object.assign(one.slot(lead.token), { spacer: true, glassed: false })
                one.lay()
                // (Without glass round it, that leaves the bar's end free.)
                const last = one.inRow().pop().token, gaps = one.appletGaps
                gaps[last] = (gaps[last] || 0) + Math.max(0, 1920 - one.end)
                one.kept.AppletGaps = one.sequence.filter(token => gaps[token]).map(token => token + ":" + gaps[token]).join(";")
                one.lay()
            }
            both(round % 3, made)
        }
        // (What follows is told in places without glass.)
        if (glass !== "off")
            return wrong.join("\n")
        // A spacer put between two icons parts them there, wherever the group is,
        // on a bar that runs back too. Put between two others it leaves those whole,
        // and so it does taken to free room, where it alone moves.
        for (const flipped of [false, true]) {
            const made = bar(1920, "", "", [{ token: "1", ownAlong: 100 }, { token: "group:main", ownAlong: 376, group: true }, { token: "2", ownAlong: 60 }])
            made.flipped = flipped
            made.icons = "abcdefgh".split("")
            made.partIcons()
            const spacer = () => made.slot("2")
            const to = function(at) {
                const plan = made.planMove(spacer(), at - 30 - spacer().from, at)
                made.applyPlan(spacer(), plan)
                made.partIcons()
                return plan
            }
            const expect = function(what, arranged) {
                if (made.kept.Arrangement !== arranged || !recorded(made))
                    say(what + (flipped ? ", running back" : ""), made, arranged)
            }
            const start = made.slot("group:main").from, third = start + 3 * 48 - 4
            const plan = to(third + 9)
            if (plan.free || Math.abs(plan.at - third) > 1.01)
                say("no line between the icons", made, String(plan.at))
            expect("not between the icons", "1;group:main;2;group:main~d")
            // (As far from the icons before it as from those after it.)
            if (Math.abs(spacer().from - (made.slot("group:main").from + 3 * 48)) > 1.01 || Math.abs(made.slot("group:main~d").from - spacer().from - 68) > 1.01)
                say("the icons did not part round it", made, String(start))
            // Another widget moved then does not make that gap free room of its own.
            const other = made.slot("1"), gone = made.planMove(other, 1400, other.from + other.width / 2 + 1400)
            if (gone.gaps && Number(gone.gaps["2"] || 0) !== 0)
                say("the gap was taken for free room", made, JSON.stringify(gone.gaps))
            // Over a group's end it goes beside that, as ever.
            to(made.slot("group:main").from + 5)
            expect("beside the icons", "1;2;group:main")
            to(made.slot("group:main").from + 6 * 48 - 4)
            to(made.slot("group:main").from + 2 * 48 - 4)
            const second = made.kept.Arrangement
            expect("between two others", "1;group:main;2;group:main~c")
            to(1500)
            expect("back in the row", "1;group:main;2")
            if (Math.abs(spacer().from - 1470) > 1.01 || made.slot("group:main").ownAlong !== 376)
                say("not taken out", made, second)
        }
        // The clock at the bar's end taken past what a launcher in mid-bar stands
        // behind: that stays there.
        const middle = bar(1920, "1;2;3", "1:300;3:1070", [{ token: "1", ownAlong: 300 }, { token: "2", ownAlong: 50, piece: true, launcher: true },
                                                           { token: "3", ownAlong: 200 }])
        const first = middle.state()
        middle.look = true
        middle.lay()
        for (const to of [20, 1720]) {
            const clock = middle.slot("3")
            middle.applyPlan(clock, middle.plan(clock, to - clock.from))
            middle.lay()
            middle.look = false
            middle.lay()
            if (Math.abs(middle.slot("2").from - 600) > 1.01 || to === 1720 && middle.kept.Arrangement !== "1;2;3")
                say("the launcher went along, clock to " + to, middle, first)
            middle.look = true
            middle.lay()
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
        // What stood where with the look off, one moved or come on a look, stands
        // there afterwards, in the order it had: `stand` names it.
        const stays = function(what, arrangement, gaps, widgets, stand, step) {
            const made = bar(1920, arrangement, gaps, widgets), was = made.state(), from = {}
            for (const token of stand)
                from[token] = made.slot(token).from
            made.look = true
            made.lay()
            step(made)
            made.look = false
            made.lay()
            const order = made.sequence.filter(token => stand.includes(token)).join(";")
            if (order !== stand.join(";") || !recorded(made) || stand.some(token => Math.abs(made.slot(token).from - from[token]) > 1.01))
                say(what, made, was)
        }
        const group = { token: "group:t", ownAlong: 400, group: true }, power = { token: "4", ownAlong: 50, piece: true }
        const launcher = { token: "2", ownAlong: 44, piece: true, launcher: true }, time = { token: "3", ownAlong: 120 }
        const go = (made, token, by) => { made.applyPlan(made.slot(token), made.plan(made.slot(token), by)); made.lay() }
        // The clock taken past the two buttons behind it.
        for (const by of [100, 169, 171, 300, 700])
            stays("two buttons changed places, clock by " + by, "2;group:t;3;5;4", "4:50",
                 [launcher, group, time, { token: "5", ownAlong: 50, piece: true }, power], ["2"], made => {
                     go(made, "3", by)
                     if (made.pieceSlots.map(slot => slot.token).join(";") !== "2;5;4")
                         say("two buttons changed places on the look, clock by " + by, made, "2;group:t;3;5;4")
                 })
        // One dropped far behind a button that stands against the clock, with
        // another button at the bar's end.
        const comes = function(made, widget, at) {
            const held = made.heldBack(), spans = made.drawnSpans(null).map(span => ({ token: span.slot.token, start: span.start, end: span.end }))
            const come = made.add(widget)
            made.lay()
            made.applyPlan(come, made.planMove(come, at - come.width / 2 - made.nearEnd(come), at, made.spansBefore(come, spans), held), true)
            made.lay()
        }
        stays("a button went to the bar's end", "group:t;3;5;4", "4:1292", [group, time, { token: "5", ownAlong: 50, piece: true }, power], ["3", "5"],
             made => comes(made, { token: "99", ownAlong: 100 }, 1300))
        // The clock taken back past a launcher in mid-bar: the power button that
        // stood against it stays too.
        stays("a button went along with one that passed another", "group:t;2;3;4;6", "2:300;3:200;6:100",
             [group, launcher, time, power, { token: "6", ownAlong: 100 }], ["2", "4", "6"], made => go(made, "3", -480))
        // A spacer that fills put beside a button's free room and taken away again.
        stays("free room twice", "group:t;4;3", "4:300", [group, power, time], ["group:t", "4", "3"], made => {
            comes(made, { token: "9", ownAlong: 900, spacer: true, filler: true }, 740)
            const row = made.sequence.join(";")
            if (row !== "group:t;9;4;3" && row !== "group:t;4;9;3")
                say("the spacer elsewhere", made, "group:t;4;3")
            made.remove("9")
        })
        stays("past a button beside a spacer that fills", "group:t;9;2;3", "2:300",
             [group, { token: "9", ownAlong: 20, spacer: true, filler: true }, launcher, time], ["group:t", "9"], made => {
                 go(made, "3", 12)
                 if (made.sequence.join(";") !== "group:t;9;2;3")
                     say("past a button beside a spacer that fills", made, "group:t;9;2;3")
             })
        // The launcher and the power button in mid-bar change places: the free room
        // before the one stays there for the other.
        stays("free room behind a button", "2;group:t;4;3", "4:300", [Object.assign({}, launcher, { ownAlong: 50 }), group, power, time], ["group:t", "3"], made => {
            const sequence = made.pieceOrder(made.slot("2"), 1, [made.slot("group:t"), made.slot("3")])
            made.applyPlan(made.slot("2"), { sequence: sequence, gaps: made.pieceGaps(sequence) })
            if (made.kept.AppletGaps !== "2:300")
                say("free room behind a button", made, "2;group:t;4;3")
        })
        // One button to the place `to` of another, as the window with their order does it.
        const change = function(made, token, to) {
            const sequence = made.pieceOrder(made.slot(token), to, made.inRow())
            made.applyPlan(made.slot(token), { sequence: sequence, gaps: made.pieceGaps(sequence) })
            made.lay()
        }
        // A widget that asks to be hidden (a global menu beside a window without a
        // menu) keeps its place and the free room before it: what stands behind it
        // moves by its length only, also when it was moved itself meanwhile, and
        // the free room of a neighbour stays saved beside a spacer that fills.
        {
            const menu = { token: "2", ownAlong: 300 }, clock = { token: "3", ownAlong: 100 }, note = { token: "5", ownAlong: 80 }
            const icons = { token: "group:t", ownAlong: 400, group: true }, fill = { token: "4", ownAlong: 0, spacer: true, filler: true }
            const own = glass === "off" ? 0 : NaN
            const made = bar(1920, "group:t;2;3", "2:150;3:150", [icons, menu, clock]), seen = made.slot("3").from
            made.hide("2", true)
            if (Math.abs(seen - made.slot("3").from - 300) > (own === 0 ? 1.01 : 30))
                say("a menu hides", made, "the clock at " + seen)
            const at = made.slot("3").from
            go(made, "3", 100)
            if (Math.abs(made.slot("3").from - at - 100) > 1.01)
                say("the clock moved while the menu is hidden", made, "from " + at)
            made.hide("2", false)
            if (Math.abs(made.slot("3").from - seen - 100) > (own === 0 ? 1.01 : 30) || made.sequence.join(";") !== "group:t;2;3")
                say("the menu is back", made, "the clock at " + (seen + 100))
            const beside = bar(1920, "group:t;4;2;3;5", "3:60", [icons, fill, menu, clock, note])
            beside.hide("2", true)
            go(beside, "5", -90)
            if (!beside.kept.AppletGaps.includes("3:60"))
                say("free room behind a hidden menu beside a spacer", beside, "3:60")
            // Something let go in the free room before it, or moved a little where
            // both stand together, leaves it on its side and where it was; and one
            // that is moved right against it does not leave it behind.
            const dropped = bar(1920, "group:t;2;3", "2:800;3:300", [icons, menu, clock]), place = dropped.slot("2").from, far = dropped.slot("3").from
            dropped.hide("2", true)
            const held = dropped.heldBack(), spans = dropped.drawnSpans(null).map(span => ({ token: span.slot.token, start: span.start, end: span.end }))
            const come = dropped.add({ token: "99", ownAlong: 100 })
            dropped.lay()
            const plan = dropped.planMove(come, 700 - come.from, 750, dropped.spansBefore(come, spans), held)
            dropped.applyPlan(come, plan, true)
            dropped.hide("2", false)
            if (dropped.sequence.join(";") !== "group:t;99;2;3" || Math.abs(come.from - plan.at) > 1.01
                    || Math.abs(dropped.slot("2").from - place) > (own === 0 ? 1.01 : 30) || Math.abs(dropped.slot("3").from - far) > (own === 0 ? 1.01 : 30))
                say("one let go before a hidden menu", dropped, "the menu at " + place + ", the clock at " + far)
            const nudged = bar(1920, "group:t;2;3", "2:150", [icons, menu, clock])
            nudged.hide("2", true)
            go(nudged, "3", -6)
            if (nudged.sequence.join(";") !== "group:t;2;3")
                say("a clock moved a little beside a hidden menu", nudged, "group:t;2;3")
            const along = bar(1920, "3;2;group:t", "3:100;group:t:300", [clock, menu, icons])
            along.hide("2", true)
            go(along, "3", 90)
            go(along, "3", -90)
            if (along.kept.AppletGaps !== "3:100;group:t:300")
                say("a clock moved and back beside a hidden menu", along, "3:100;group:t:300")
            // Moved a little before a menu with free room of its own, one leaves it
            // where it is; what that gave way at the bar's end goes to no one else.
            const near = bar(1920, "3;2;group:t", "2:150;group:t:300", [clock, menu, icons]), before = near.slot("2").from
            near.hide("2", true)
            go(near, "3", 60)
            near.hide("2", false)
            if (Math.abs(near.slot("2").from - before) > 1.01)
                say("a clock moved toward a hidden menu", near, "the menu at " + before)
            const behind = bar(1920, "group:t;3;5;2", "3:200;5:100;2:300", [icons, clock, note, menu])
            behind.hide("2", true)
            behind.resize(880)
            go(behind, "3", 30)
            behind.resize(1920)
            if (behind.kept.AppletGaps !== "3:230;5:70;2:300")
                say("the room of a hidden menu went to another", behind, "3:230;5:70;2:300")
            // Past a hilt too, and with a button of a look behind it beside a spacer
            // that fills: both have their free room as before.
            const hilt = bar(1920, "2;3", "2:50", [menu, clock])
            hilt.hide("2", true)
            hilt.hiltEnd = 100
            hilt.lay()
            const hold = hilt.slot("3").from
            go(hilt, "3", 40)
            if (hold !== 158 || hilt.slot("3").from !== 198)
                say("a hidden menu before a hilt's end", hilt, "from " + hold)
            // As the first in the row there, or behind a spacer, it does not move the
            // icons, however often something else is moved, and it comes back where
            // it was when the one before it went elsewhere.
            const past = function(order, gaps, room, widgets, icon) {
                const made = bar(1920, order, gaps, widgets)
                made.hide("2", true)
                made.hiltEnd = room.hilt
                made.widgetRoom = Object.assign({ end: 0 }, room)
                made.alongStart = room.start
                made.lay()
                for (const by of [0, 10, -10, 10])
                    go(made, "3", by)
                if (Math.abs(made.slot("group:t").from - icon) > (own === 0 ? 1.01 : 20))
                    say("icons behind a hidden menu past a hilt", made, "at " + icon)
            }
            past("2;group:t;3", "3:600", { start: 24, hilt: 60 }, [menu, icons, clock], 68)
            past("9;2;group:t;3", "2:20;3:600", { start: 0, hilt: 100 }, [{ token: "9", ownAlong: 30, spacer: true, glassed: false }, menu, icons, clock], 128)
            for (const room of [{ start: 24, hilt: 60 }, { start: 24, hilt: 0, clearStart: 60 }]) {
                const stands = [false, true].map(function(away) {
                    const made = bar(1920, "3;2;group:t", "2:100;group:t:80", [clock, menu, icons])
                    made.hiltEnd = room.hilt
                    made.widgetRoom = Object.assign({ end: 0 }, room)
                    made.alongStart = room.start
                    made.hide("2", away)
                    go(made, "3", 1500)
                    made.hide("2", false)
                    return made.slot("2").from
                })
                if (Math.abs(stands[0] - stands[1]) > (own === 0 ? 1.01 : 30))
                    say("one before a hidden menu went elsewhere", hilt, stands.join(" and "))
            }
            // One put on the free room before it there stands before it when it
            // comes back, and it where it was.
            for (const room of [{ start: 24, hilt: 100 }, { start: 46, hilt: 0 }])
                for (const to of [room.start ? 120 : 110, 170]) {
                    const ends = [false, true].map(function(away) {
                        const made = bar(1920, "2;3;group:t", "2:285;3:200", [Object.assign({}, menu, { ownAlong: 100 }), Object.assign({}, clock, { ownAlong: 60 }), icons])
                        made.hiltEnd = room.hilt
                        made.widgetRoom = Object.assign({ end: 0 }, room)
                        made.alongStart = room.start
                        made.hide("2", away)
                        go(made, "3", to - made.slot("3").from)
                        made.hide("2", false)
                        return made.sequence.join(";") + " " + Math.round(made.slot("2").from) + " " + Math.round(made.slot("3").from)
                    })
                    if (own === 0 ? ends[0] !== ends[1] : ends[0].split(" ")[0] !== ends[1].split(" ")[0])
                        say("one put before a hidden first menu", hilt, ends.join(" and "))
                }
            const alone = bar(1920, "2", "", [menu])
            alone.hide("2", true)
            go(alone, "2", 300)
            if (alone.kept.Arrangement !== "2")
                say("a hidden menu alone on a bar", alone, "2")
            const between = bar(1920, "group:t;9;2;4;3;5", "4:50;3:60", [icons, { token: "9", ownAlong: 300, spacer: true, filler: true }, menu, { token: "4", ownAlong: 50, piece: true }, clock, note])
            between.look = true
            between.hide("2", true)
            go(between, "5", 40)
            if (between.kept.AppletGaps !== "4:50;3:60;5:40")
                say("a button behind a hidden menu beside a spacer", between, "4:50;3:60;5:40")
            between.kept.AppletGaps = "4:50;3:300"
            between.lay()
            go(between, "5", -350)
            if (between.kept.Arrangement + " " + between.kept.AppletGaps !== "group:t;9;2;4;5;3 4:50;5:50;3:170")
                say("one put behind that button", between, "group:t;9;2;4;5;3 4:50;5:50;3:170")
            // The first and the last to be seen have the room at the bar's ends.
            const ends = bar(1920, "2;3;5", "", [menu, clock, note])
            ends.widgetRoom = { start: 40, end: 30 }
            const first = ends.lay().split(" ")[0].slice(2)
            ends.hide("2", true)
            if (ends.slot("3").from !== Number(first))
                say("the first widget hides", ends, "at " + first)
            ends.hide("2", false)
            const end = ends.end
            ends.hide("5", true)
            if (Math.abs(end - ends.end - 80) > (own === 0 ? 1.01 : 30))
                say("the last widget hides", ends, "the row " + end + " long")
        }
        // A group without icons, behind a button that goes elsewhere, stays.
        const none = { token: "group:e", ownAlong: 0, group: true, takesNoRoom: true }, first1 = { token: "1", ownAlong: 44, launcher: true }
        const user = { token: "5", ownAlong: 50, piece: true }
        const goes = function(what, widgets, step, wanted, look) {
            const made = bar(1920, widgets.map(widget => widget.token).join(";"), "", widgets)
            made.look = true
            made.bladeHilt = look !== "end piece"
            made.lay()
            step(made)
            if (made.kept.Arrangement !== wanted || !recorded(made))
                say(what, made, widgets.map(widget => widget.token).join(";"))
            return made
        }
        goes("an empty group behind a button", [first1, none, time, group, power], made => change(made, "1", 1), "4;group:e;3;group:t;1")
        goes("an empty group behind one of three", [first1, none, time, power, group, user], made => change(made, "5", 0), "5;group:e;3;1;group:t;4")
        goes("an empty group behind the start piece", [first1, none, time, group, power], made => made.applyPlan(made.slot("1"),
             { free: true, stay: true, starts: "", sequence: ["3", "group:t", "4", "1"].map(token => made.slot(token)), gaps: { "1": 800 } }),
             "group:e;3;group:t;4;1", "end piece")
        // The bar's record is put right by whatever is moved, with no more moves than
        // that takes: where it had the dock elsewhere than the bar its icons, where
        // the icons are what is moved, and whichever of two buttons is moved past them.
        const told = function(what, tokens, record, look, step, moves) {
            const all = [group, first1, time, { token: "6", ownAlong: 100 }, power]
            const made = bar(1920, tokens.join(";"), "", tokens.map(token => all.find(widget => widget.token === token)))
            made.appletOrder = record
            made.look = look
            made.lay()
            step(made)
            // What passed nothing stays when Arch Dock refuses the move.
            const kept = made.takenBack === made.kept.Arrangement + " " + made.kept.AppletGaps
            if (!recorded(made) || made.moves !== moves || kept !== (made.kept.Arrangement === tokens.join(";")))
                say(what + " (" + made.moves + " moves)", made, tokens.join(";") + " " + record.join(" "))
        }
        told("a record with the dock elsewhere", ["3", "group:t", "6"], ["900", "3", "6"], false, made => go(made, "6", 300), 1)
        told("the icons moved", ["group:t", "3", "6"], ["900", "3", "6"], false, made => go(made, "group:t", 600), 1)
        told("a widget moved past the icons", ["group:t", "3", "6"], ["900", "3", "6"], false, made => go(made, "3", -350), 1)
        for (const [token, to] of [["1", 1], ["4", 0]])
            told("buttons round the icons", ["1", "group:t", "4"], ["1", "900", "4"], true, made => change(made, token, to), 2)
        // Two launchers on a bar: the one that is the look's button stays that,
        // whichever is moved, and the row keeps its order.
        const other = { token: "2", ownAlong: 44, launcher: true }, buttons = made => made.pieceSlots.map(slot => slot.token).join(";")
        const still = function(what, made, wanted, places) {
            if (buttons(made) !== wanted || Object.keys(places).some(token => Math.abs(made.slot(token).from - places[token]) > 1.01))
                say(what + ", buttons " + buttons(made), made, wanted + " " + JSON.stringify(places))
        }
        still("two launchers, a button moved", goes("two launchers, a button moved", [first1, group, other, time, power],
              made => change(made, "1", 1), "4;group:t;1;2;3"), "4;1", { "group:t": 0, "2": 400, "3": 444 })
        still("two launchers and three buttons", goes("two launchers and three buttons", [first1, other, user, time, power],
              made => change(made, "1", 2), "5;4;1;2;3"), "5;4;1", { "2": 0, "3": 44 })
        for (const at of [538, 5]) {
            const made = bar(1920, "group:t;1;3;2;4", "1:300;2:300;4:500", [group, first1, time, other, power])
            made.look = true
            made.lay()
            const plan = made.plan(made.slot("2"), at - made.slot("2").from - 22)
            made.applyPlan(made.slot("2"), plan)
            made.lay()
            if (!recorded(made) || buttons(made) !== "1;4" || Math.abs(made.slot("2").from - plan.at) > 1.01)
                say("the other launcher moved to " + at + ", " + plan.at + " meant, buttons " + buttons(made), made, "group:t;1;3;2;4")
        }
        // Bubbles are told with the way the row stands, which turns round a
        // moment after the bar does; the tray's button turns round with that.
        {
            const child = (inRow, x, glassed) => ({ inRow: inRow, x: x, y: 8, width: 60, height: 24, drawnShift: 0, visible: true, glassed: glassed, dying: false })
            const row = { children: [] }, endCap = { x: 960, y: 4, width: 32 }
            const root = { vertical: false, flipped: false, glassed: true, glass: "together", glassRoom: 8, glassBetween: 4, glassAcross: 3, glassDeep: 30, editStrip: 0,
                           alonePlugins: ["org.kde.plasma.systemtray", "bell"], bellPlugin: "bell", trayExpander: { parent: endCap, visible: true },
                           trayShifts: [], trayPartGap: 20, trayAsked: [], trayDrag: null, queueWidgetPlaces: () => {} }
            const Plasmoid = { configuration: { writeConfig: () => { Plasmoid.written = Plasmoid.configuration.TrayOrder } } }
            const trayShift = { createObject: (item, own) => Object.assign({ x: 0, y: 0 }, own) }
            root.pushWidgetPlaces = () => root.partTray()
            for (const name of ["rowStandsBack", "glassPlaces", "glassParts", "trayCells", "trayParts", "partTray", "along",
                                "takeTraySymbol", "dragTraySymbol", "letTraySymbolGo"])
                root[name] = new Function("root", "row", "endCap", "Loader", "TrayOrder", "Plasmoid", "trayShift",
                    "return function(" + body(name)[1] + ") {" + body(name)[2] + "\n}")(root, row, endCap, function() {}, TrayOrder, Plasmoid, trayShift)
            const told = () => root.glassPlaces().map(own => own.x + "+" + own.width + (own.back ? " back" : "")).join(", ")
            const seen = function(what, children, flipped, trayAt, wanted) {
                row.children = children
                root.flipped = flipped
                endCap.x = trayAt
                if (told() !== wanted) wrong.push(what + ": " + told() + " instead of " + wanted)
            }
            seen("bubbles", [child(2, 0, false), child(3, 700, true), child(4, 770, true)], false, 960, "692+146, 961+30")
            seen("bubbles, just turned", [child(9997, 0, false), child(9996, 700, true), child(9995, 770, true)], true, 8, "692+146, 9+30 back")
            seen("bubbles, turned", [child(9997, 940, false), child(9996, 240, true), child(9995, 170, true)], true, 8, "162+146 back, 9+30 back")
            seen("the only widget", [child(3, 700, true)], false, 960, "692+76, 961+30")
            seen("next to the tray's button", [child(3, 890, true)], false, 960, "882+76, 961+30")
            // The tray and the notifications have their own, wherever they stand;
            // the bell among the tray's icons too: last, first and between them,
            // moved already or not. Each icon has as much room on either side.
            const named = (own, plugin) => Object.assign(own, { plasmaApplet: { pluginName: plugin } })
            const icon = (name, x, y, own) => Object.assign({ visible: true, itemId: name, width: 40, height: 24, children: [],
                                                              mapToItem: () => ({ x: x, y: y || 0 }) }, own || {})
            const tray = function(x, icons, wide) {
                const own = Object.assign(named(child(5, x, true), "org.kde.plasma.systemtray"), { width: wide })
                own.applet = { children: [{ visible: true, children: [] }, { visible: true, children: icons }] }
                root.traySlot = own
                return own
            }
            seen("the tray", [child(3, 600, true), child(4, 664, true), tray(740, [icon("a", 0), icon("b", 40), icon("c", 80)], 120)],
                 false, 960, "592+140, 732+136, 961+30")
            root.traySlot = null
            seen("notifications", [child(3, 600, true), named(child(4, 680, true), "bell")], false, 960, "592+76, 672+76, 961+30")
            seen("the bell last", [tray(740, [icon("a", 0), icon("b", 40), icon("bell", 80)], 140)], false, 960, "732+96, 832+56, 961+30")
            seen("the bell first", [tray(740, [icon("bell", 0), icon("b", 40), icon("c", 80)], 140)], false, 960, "732+56, 792+96, 961+30")
            const three = [icon("a", 0), icon("bell", 60), icon("c", 120), icon("gone", 40, 0, { visible: false })]
            root.trayShifts = [{ cell: three[1], x: 20, y: 0 }, null, { cell: three[2], x: 40, y: 0 }]
            seen("the bell between, moved already", [tray(740, three, 160)], false, 960, "732+56, 792+56, 852+56, 961+30")
            root.trayShifts = []
            seen("two rows", [tray(740, [icon("a", 0), icon("b", 0, 24), icon("bell", 40), icon("c", 40, 24)], 80)], false, 960, "732+96, 961+30")
            // On a look with no end piece free the arrow stays there too.
            root.trayExpander = icon("", 80, 0, { parent: row })
            seen("the arrow among the icons", [tray(740, [icon("a", 0), icon("b", 40)], 140)], false, 960, "732+96, 832+56")
            seen("the arrow next to the bell", [tray(740, [icon("a", 0), icon("bell", 40)], 160)], false, 960, "732+56, 792+56, 852+56")
            seen("the arrow after two rows", [tray(740, [icon("a", 0), icon("b", 0, 24), icon("c", 40)], 140)], false, 960, "732+96, 832+56")
            root.trayExpander.visible = false
            seen("no hidden icons", [tray(740, [icon("a", 0), icon("b", 40), icon("c", 80)], 120)], false, 960, "732+136")
            // One bubble round all: the clock, the bell and the tray with its arrow.
            root.glass = "one"
            root.trayExpander.visible = true
            seen("one bubble", [child(3, 600, true), named(child(4, 664, true), "bell"), tray(728, [icon("a", 0), icon("bell", 40)], 120)],
                 false, 960, "592+264")
            // A symbol of the tray is dragged along it: it follows the pointer, the
            // others make room, and the arrow stays the last.
            const four = [icon("a", 0), icon("b", 40), icon("b", 80), icon("c", 120)]
            root.trayExpander = icon("", 160, 0, { parent: row })
            const held = tray(0, four, 200)
            held.applet.mapToItem = (own, x) => ({ x: x - own.mapToItem().x, y: 5 })
            for (const own of four.concat(root.trayExpander)) {
                own.contains = point => point.x >= 0 && point.x < 40
                const at = own.mapToItem()
                own.mapToItem = () => ({ x: at.x + (root.trayShifts.find(one => one.cell === own) || { x: 0 }).x, y: at.y })
            }
            const standing = () => four.concat(root.trayExpander).map(own => own.mapToItem().x).join(" ")
            root.mapToItem = (item, x, y) => ({ x: x, y: y })
            const is = function(what, got, meant) { if (String(got) !== meant) wrong.push(what + ": " + got + " instead of " + meant) }
            is("the arrow is no symbol to drag", root.takeTraySymbol(held, { x: 170, y: 5 }), "false")
            is("a symbol taken", root.takeTraySymbol(held, { x: 10, y: 5 }), "true")
            root.dragTraySymbol({ x: 95, y: 5 })
            is("on its way", standing(), "85 0 40 120 160")
            root.letTraySymbolGo()
            is("the order it is let go in", Plasmoid.written, "b;b#2;a;c")
            root.trayAsked = Plasmoid.configuration.TrayOrder.split(";")
            root.partTray()
            is("let go", standing(), "80 0 40 120 160")
            // On a bar that runs from its end back it follows the pointer too.
            root.trayAsked = []
            root.flipped = true
            root.partTray()
            root.takeTraySymbol(held, { x: 10, y: 5 })
            root.dragTraySymbol({ x: 95, y: 5 })
            is("on its way, running back", standing(), "85 0 40 120 160")
            root.trayDrag = null
            root.flipped = false
            root.trayAsked = Plasmoid.configuration.TrayOrder.split(";")
            root.partTray()
            // One that has been moved is taken where it stands, and dragged back.
            root.takeTraySymbol(held, { x: 90, y: 5 })
            root.dragTraySymbol({ x: 4, y: 5 })
            root.letTraySymbolGo()
            is("dragged back", Plasmoid.configuration.TrayOrder, "a;b;b#2;c")
            // Let go where it was, nothing is written down.
            root.trayAsked = []
            Plasmoid.configuration.TrayOrder = ""
            root.partTray()
            root.takeTraySymbol(held, { x: 50, y: 5 })
            root.dragTraySymbol({ x: 56, y: 5 })
            root.letTraySymbolGo()
            root.partTray()
            is("let go where it was", standing() + Plasmoid.configuration.TrayOrder, "0 40 80 120 160")
            root.trayAsked = ["b", "b#2", "a", "c"]
            root.partTray()
            // Out of the tray's ends it is no longer the symbol that moves.
            root.takeTraySymbol(held, { x: 90, y: 5 })
            is("drawn out", root.dragTraySymbol({ x: 260, y: 5 }) + " " + root.trayDrag, "false null")
            is("nothing changed by that", standing(), "80 0 40 120 160")
            // In two rows it goes to the place it is let go on, not to the one
            // over that.
            root.trayExpander = icon("", 80, 0, { parent: row })
            root.trayShifts = []
            root.trayAsked = []
            const rows = [icon("a", 0), icon("b", 0, 24), icon("c", 40), icon("d", 40, 24)], two = tray(0, rows, 120)
            two.applet.mapToItem = (own, x, y) => ({ x: x - own.mapToItem().x, y: y - own.mapToItem().y })
            for (const own of rows.concat(root.trayExpander)) {
                own.contains = point => point.x >= 0 && point.x < 40 && point.y >= 0 && point.y < 24
                const at = own.mapToItem(), shift = () => root.trayShifts.find(one => one.cell === own) || { x: 0, y: 0 }
                own.mapToItem = () => ({ x: at.x + shift().x, y: at.y + shift().y })
            }
            const dropped = function(from, to) {
                Plasmoid.configuration.TrayOrder = ""
                root.partTray()
                root.takeTraySymbol(two, from)
                root.dragTraySymbol(to)
                root.letTraySymbolGo()
                return Plasmoid.configuration.TrayOrder
            }
            is("nudged in the second row", dropped({ x: 10, y: 34 }, { x: 14, y: 34 }), "")
            is("down to the second row", dropped({ x: 10, y: 10 }, { x: 12, y: 36 }), "b;a;c;d")
            is("one not shown keeps its place", TrayOrder.kept(["c", "a"], ["a", "x", "b", "c", "y"]), "c,y,a,x,b")
            is("one that is new stays where Plasma has it", TrayOrder.arranged(["a", "new", "b"], ["b", "gone", "a"]), "b,new,a")
        }
        // Which icon each part of a group starts with as the icons change by
        // themselves: the widget between two icons stays between those.
        {
            // (`wanted`: dragged before that icon; `between`: how they stand on the way there.)
            const follow = function(before, after, cuts, wanted, given, between) {
                const root = { iconsStood: {}, headsWanted: null, groupCuts: cuts, headsAway: () => ({}), startParts: heads => { root.heads = heads } }
                root.iconsStand = new Function("root", "with (root) { return function() {" + body("iconsStand")[2] + "\n} }")(root)
                const run = new Function("root", "with (root) { return function() {" + body("followIcons")[2] + "\n} }")(root)
                for (const stood of between ? [before, between, after] : [before, after]) {
                    root.dockGroups = Object.keys(stood).map(id => ({ id: id, icons: stood[id] }))
                    root.heads = {}
                    if (stood === (between || after) && wanted !== undefined) root.headsWanted = { heads: given || {}, before: wanted, stood: before }
                    run()
                    if (stood === between && root.headsWanted === null) wrong.push("a dragged icon taken for at its place before it was")
                }
                return JSON.stringify(root.heads)
            }
            const meant = function(what, got, right) { if (got !== right) wrong.push(what + ": " + got + " instead of " + right) }
            // The dock says that an icon was dragged: how all stood then is kept.
            {
                const root = { headsWanted: null, dockGroups: [{ id: "m", icons: ["p"] }, { id: "m~x", icons: ["x", "y"] }] }
                root.iconsStand = new Function("root", "with (root) { return function() {" + body("iconsStand")[2] + "\n} }")(root)
                const said = source.match(/\n        function onBarPartsStart\(([^\n]*)\) \{\n([\s\S]*?)\n        \}\n/)
                new Function("root", "headsForgotten", "return function(" + said[1] + ") {" + said[2] + "\n}")(root, { stop: () => {}, start: () => {} })({ "m~x": "y" }, true, "p")
                meant("an icon dragged", JSON.stringify(root.headsWanted), '{"heads":{"m~x":"y"},"before":"p","stood":{"m":["p"],"m~x":["x","y"]}}')
            }
            meant("an icon that is gone", follow({ m: ["p"], "m~x": ["x", "y"] }, { m: ["p", "y"] }, ["m~x"]), '{"m~x":"y"}')
            meant("pinned into another segment", follow({ l: ["p"], r: ["w"], "r~x": ["x", "y", "z"] }, { l: ["p", "x"], r: ["w", "y", "z"] }, ["r~x"]), '{"r~x":"y"}')
            meant("pinned, put before one that stood before it", follow({ m: ["p", "w"], "m~x": ["x", "y"] }, { m: ["p"], "m~x": ["x", "w", "y"] }, ["m~x"]), '{"m~x":"y"}')
            meant("pinned, and the only one there", follow({ m: ["p", "w"], "m~x": ["x"] }, { m: ["p"], "m~x": ["x", "w"] }, ["m~x"]), '{"m~x":""}')
            meant("the same by hand", follow({ m: ["p", "w"], "m~x": ["x", "y"] }, { m: ["p"], "m~x": ["x", "w", "y"] }, ["m~x"], "y"), "{}")
            meant("to the last place by hand", follow({ m: ["p", "w"], "m~x": ["x", "y"] }, { m: ["p"], "m~x": ["x", "y", "w"] }, ["m~x"], ""), "{}")
            meant("out of the seat, past where it stood", follow({ m: ["a"], "m~b": ["b", "c"] }, { m: ["a", "s"], "m~b": ["b", "c"] }, ["m~b"], "b", { "m~b": "s" },
                { m: ["a"], "m~b": ["b", "c", "s"] }), '{"m~b":"s"}')
            meant("out of the seat to the last place", follow({ m: ["a"], "m~b": ["b", "c"] }, { m: ["a"], "m~b": ["b", "c", "s"] }, ["m~b"], "", {},
                { m: ["a", "s"], "m~b": ["b", "c"] }), "{}")
            meant("one more before it", follow({ m: ["p"], "m~x": ["x", "y"] }, { m: ["p", "n"], "m~x": ["x", "y"] }, ["m~x"]), "{}")
            meant("gone with none left", follow({ m: ["p"], "m~x": ["x"] }, { m: ["p"] }, ["m~x"]), "{}")
            // Back where it was, as when a profile without it was shown for a
            // while, it is the one its part starts with again; `moved`: by hand
            // meanwhile. The icons of each step, "|" where the widgets stand.
            const through = function(steps, moved) {
                const settings = { Arrangement: "group:m;9;group:m~c", AppletGaps: "", writeConfig: () => {} }, seen = []
                const root = { iconsStood: {}, headsWanted: null, nameNow: token => token }
                Object.defineProperty(root, "arrangement", { get: () => settings.Arrangement.split(";") })
                Object.defineProperty(root, "groupCuts", { get: () => root.arrangement.filter(token => token.includes("~")).map(token => token.slice(6)) })
                for (const name of ["followIcons", "headsAway", "startParts", "iconsStand"])
                    root[name] = new Function("root", "Plasmoid", "with (root) { return function(" + body(name)[1] + ") {" + body(name)[2] + "\n} }")(root, { configuration: settings })
                const lay = function(icons) {
                    const groups = [{ id: "m", icons: [] }]
                    for (const icon of icons) {
                        if (root.groupCuts.includes("m~" + icon)) groups.push({ id: "m~" + icon, icons: [] })
                        groups[groups.length - 1].icons.push(icon)
                    }
                    root.dockGroups = groups
                }
                for (const [k, icons] of steps.entries()) {
                    if (k === moved) root.startParts({})
                    // (The dock tells its groups again once a part has another name.)
                    for (let again = 0; again < 2; ++again) {
                        lay(icons)
                        root.followIcons()
                    }
                    lay(icons)
                    seen.push(root.dockGroups.map(group => group.icons.join("")).join("|"))
                }
                return seen.join(" ") + (settings.HeadsAway ? " " + settings.HeadsAway : "")
            }
            meant("away and back", through(["abcd", "abd", "abcd"]), "ab|cd ab|d ab|cd")
            meant("away still", through(["abcd", "abd"]), "ab|cd ab|d m~d=c")
            meant("two away, and back", through(["abcde", "abde", "abe", "abcde"]), "ab|cde ab|de ab|e ab|cde")
            meant("all of them away and back", through(["abcd", "ab", "abcd"]), "ab|cd ab ab|cd")
            meant("back elsewhere", through(["abcd", "abd", "abdc", "abcd"]), "ab|cd ab|d ab|dc abc|d")
            meant("back in front of others", through(["abcd", "abd", "cabd"]), "ab|cd ab|d cab|d")
            meant("arranged by hand meanwhile", through(["abcd", "abd", "abcd"], 2), "ab|cd ab|d abc|d")
        }
        // One plain row is called "main", and its segment's own name once it has
        // a neighbour: what was arranged goes on under the name it has now.
        {
            const now = function(kept, segments, own) {
                const root = { arrangedAs: kept.split(";"), dockApplet: segments ? { barSegments: segments, barRowSegment: own } : null }
                root.segmentWas = new Function("root", "with (root) {" + source.match(/\n    readonly property string segmentWas: \{\n([\s\S]*?)\n    \}\n/)[1] + "\n}")(root)
                root.nameNow = new Function("root", "with (root) { return function(token) {" + body("nameNow")[2] + "\n} }")(root)
                return new Function("root", "with (root) { return " + source.match(/\n    readonly property var arrangement: (.*)\n/)[1] + " }")(root).join(";")
            }
            // (Never a function called "as": to Qt's JavaScript that is a word of its own,
            // which takes the line for a part of the one before it.)
            const arranged = function(what, before, segments, right, own) { const got = now(before, segments, own); if (got !== right) wrong.push(what + ": " + got + " instead of " + right) }
            const row = "group:main;12;group:main~firefox;7"
            arranged("a second segment beside one that is not main", row, ["segment-1", "segment-2"], "group:segment-1;12;group:segment-1~firefox;7")
            arranged("a look of its own", row, ["segment-1"], "group:segment-1;12;group:segment-1~firefox;7")
            arranged("one plain row again", "group:segment-1;12;group:segment-1~firefox;7", ["main"], row)
            arranged("a second segment beside main", row, ["main", "segment-1"], row)
            arranged("the first of two taken away", "group:main;7;group:segment-1", ["segment-1", "segment-2"], "group:main;7;group:segment-1")
            arranged("before the dock is there", row, null, row)
            // One of two taken away: the row stays at its own place.
            arranged("the one called main taken away", "group:main;12;group:segment-1", ["main"], "12;group:main", "segment-1")
            arranged("the first taken away", "group:a;12;group:b;group:b~x", ["main"], "group:a;12;group:main;group:main~x", "b")
            arranged("the second taken away", "group:a;12;group:b", ["main"], "group:main;12;group:b", "a")
            arranged("the first taken away, with a look of its own", "group:a;12;group:b", ["b"], "group:a;12;group:b", "b")
            arranged("a look of its own, a place left behind before it", "group:a;12;group:main", ["b"], "group:a;12;group:b", "b")
            // The icon a part is to start with again, its segment renamed meanwhile.
            const away = function(cuts, kept) {
                return JSON.stringify(new Function("root", "Plasmoid", "with (root) {" + body("headsAway")[2] + "\n}")({ groupCuts: cuts }, { configuration: { HeadsAway: kept } }))
            }
            if (away(["s~c", "s~e"], "main~c=b;s~e=d;gone~x=y") !== '{"s~c":"b","s~e":"d","gone~x":"y"}')
                wrong.push("a part that is to start with another icon: " + away(["s~c", "s~e"], "main~c=b;s~e=d;gone~x=y"))
        }
        // A group without icons that comes first stays first.
        const empty = bar(1920, "group:e;3;6", "6:200", [time, { token: "6", ownAlong: 100 }])
        go(empty, "3", 15)
        if (empty.kept.Arrangement !== "group:e;3;6")
            say("an empty group elsewhere", empty, "group:e;3;6")
        return wrong.join("\n")
    }
})
