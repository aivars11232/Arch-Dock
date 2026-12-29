// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kde.plasma.core as PlasmaCore
import org.kde.plasma.extras as PlasmaExtras
import org.kde.plasma.plasmoid
import ArchDock.Rendering 1.0
import "TrayOrder.js" as TrayOrder

// An Arch Dock bar: the widgets it holds in a row along its screen edge (a
// column on a side edge). The bar host sizes the bar's window, as long as
// this row wants to be or as long as its settings say.
//
// How the bar is built, for anyone reading or changing it:
//
// - The dock (org.archdock.dock, Arch Dock's own widget) is not in the row.
//   It fills the whole bar underneath (`chassis`) and draws the bar's look
//   along it. Its icons stand in groups, one per segment of the dock's
//   layout; each group has a place in the row (`appletSlot` with a
//   `groupId`) as long as the group's icons, and the dock is told where each
//   place stands (`groupPlaces`) and draws that group's icons there. So
//   widgets and spacers stand between groups like on Plasma's panels.
// - Every Plasma widget has a place in the row too (`appletSlot` with a
//   `plasmaApplet`). A launcher first along the bar stands on the look's
//   start piece instead (`pieceSlots`, `startPiece`). On a blade's hilt the
//   launcher always does, wherever it is in the bar's order, and so do Plasma's
//   power widget and its user switcher (SessionButtons), next to each other as
//   the hilt's end. The system tray's hidden-icons button is moved onto the end
//   piece (`endCap`).
// - The order along the bar is the `Arrangement` setting (widget ids and
//   "group:<id>" tokens), then the bar's record order for anything it does
//   not name (`sequence`). Each place keeps the free room before it from
//   where it was dropped (`AppletGaps`); without a spacer widget the free
//   room lies after the last place (`tailSpacer`), as on Plasma's panels.
// - Dragging: a widget is dragged in and out of edit mode (a click stays
//   its own); a group is dragged in edit mode by the grip in its strip.
//   `planMove` works out where the moved place lands and `applyPlan` keeps
//   it. In edit mode each widget also has its remove and settings buttons
//   in the strip after it, and the bar's + outside the bar adds widgets.
// - A bar whose look starts at its other end (a blade of light with its hilt
//   there) runs from that end back (`flipped`): first, before and after are
//   all counted from where the bar starts (`along`, `nearEnd`), and only what
//   is drawn is turned to the bar's own coordinates (`drawnAt`).
ContainmentItem {
    id: root

    readonly property bool vertical: Plasmoid.formFactor === PlasmaCore.Types.Vertical
    // The widgets' applet ids in their order along the bar, as the bar host
    // writes it from the bar's record.
    readonly property var appletOrder: String(Plasmoid.configuration.AppletOrder || "")
        .split(";").filter(id => id.length > 0)
    property int arrivals: 0
    // The dock draws the bar's panel and says where inside it the widgets
    // stand: so far in from the bar's ends and from its long sides. The
    // widget at each end keeps that room there; the dock keeps the room it
    // asks for itself.
    property Item dockApplet: null
    property var dockPlasmaApplet: null
    // The dock's icons in groups (one per segment of the dock's layout), each
    // laid out along the bar among the widgets like one of them, so widgets
    // and spacers stand between them.
    readonly property var dockGroups: dockApplet && dockApplet.barGroups ? dockApplet.barGroups : []
    readonly property var groupIds: dockGroups.map(group => String(group.id))
    readonly property var groupLengths: {
        const lengths = {}
        for (const group of dockGroups)
            lengths[String(group.id)] = Math.max(0, Number(group.length || 0))
        return lengths
    }
    // The same with the icons as large as they are set.
    readonly property var groupWholes: {
        const lengths = {}
        for (const group of dockGroups)
            lengths[String(group.id)] = Math.max(0, Number(group.whole || group.length || 0))
        return lengths
    }
    onGroupIdsChanged: syncGroups()
    // A widget put between two icons of a group parts it: the group goes on
    // behind it under a name of its own, "<segment>~<the icon it starts with>"
    // (PanelScene.barCuts).
    readonly property var groupCuts: arrangement.filter(token => token.startsWith("group:") && token.includes("~"))
        .map(token => token.slice(6))
    Binding {
        when: root.dockApplet !== null
        target: root.dockApplet
        property: "barCuts"
        value: root.groupCuts
        restoreMode: Binding.RestoreNone
    }
    Binding {
        when: root.dockApplet !== null
        target: root.dockApplet
        property: "barLengthFit"
        value: root.iconFit
        restoreMode: Binding.RestoreNone
    }
    // The icons of each group as they stood last, and those the parts are to
    // start with once an icon that was dragged has its new place.
    property var iconsStood: ({})
    property var headsWanted: null
    // How they stand now.
    function iconsStand() {
        const stand = {}
        for (const group of dockGroups)
            stand[group.id] = group.icons || []
        return stand
    }
    // (A moment later: the dock works its groups out from what this sets.)
    onDockGroupsChanged: Qt.callLater(root.followIcons)
    // With the icon it started with gone from its segment, or put among those
    // before it (an application that was pinned), a part starts with the next
    // in it. One whose icon is gone and that has none left waits for it to come
    // back; one that has starts with it again once it is back where it was, as
    // when a profile without it was shown for a while.
    function followIcons() {
        const stand = iconsStand(), segment = part => String(part).split("~")[0]
        const within = (stood, part) => Object.keys(stood).filter(one => segment(one) === segment(part)).reduce((icons, one) => icons.concat(stood[one]), [])
        if (Object.values(stand).every(icons => !icons.length))
            return
        // What the dragged icon is to stand behind changes once it is there: one
        // out of the decoration's seat stands at its old place first.
        const behind = stood => {
            const icons = [].concat(...Object.values(stood)), at = icons.indexOf(headsWanted.before)
            if (headsWanted.before !== "")
                return at < 0 ? "" : String(icons[at - 1])
            const last = {}
            for (const part in stood)
                if (stood[part].length)
                    last[segment(part)] = stood[part][stood[part].length - 1]
            return JSON.stringify(last)
        }
        const heads = {}, dragged = headsWanted !== null && behind(headsWanted.stood) !== behind(stand)
        const away = dragged ? {} : root.headsAway()
        if (dragged) {
            Object.assign(heads, headsWanted.heads)
            headsWanted = null
        }
        for (const part of groupCuts) {
            const stood = iconsStood[part] || []
            if (part in heads)
                continue
            const now = within(stand, part), before = within(iconsStood, part)
            const next = part in stand ? stand[part][0] : stood.find(icon => now.includes(icon))
            if (part in away && now.includes(away[part])) {
                const back = now.slice(now.indexOf(away[part]), next === undefined ? now.length : now.indexOf(next))
                if (back.length && !back.some(icon => before.includes(icon)))
                    heads[part] = away[part]
                delete away[part]
                if (part in heads)
                    continue
            }
            if (!stood.length)
                continue
            if (!(part in stand)) {
                if (next !== undefined) {
                    heads[part] = next
                    if (!(part in away))
                        away[part] = decodeURIComponent(part.slice(part.indexOf("~") + 1))
                }
            } else if (!dragged && before.slice(0, before.indexOf(stood[0])).some(icon => now.indexOf(icon) > now.indexOf(stood[0]))) {
                heads[part] = stood.slice(1).find(icon => now.includes(icon)) || ""
                delete away[part]
            }
        }
        iconsStood = stand
        startParts(heads, away)
    }
    // The icons parts are to start with again, by the part that starts with
    // another meanwhile, as kept in the bar's settings ("<part>=<icon>").
    function headsAway() {
        const away = {}
        for (const one of String(Plasmoid.configuration.HeadsAway || "").split(";").filter(one => one.includes("="))) {
            // (The part that starts with that icon: its segment may go by
            // another name by now.)
            const part = one.slice(0, one.lastIndexOf("=")), start = part.slice(part.indexOf("~"))
            const cut = groupCuts.includes(part) ? part : groupCuts.find(other => other.slice(other.indexOf("~")) === start)
            away[cut || part] = decodeURIComponent(one.slice(one.lastIndexOf("=") + 1))
        }
        return away
    }
    // Lets parts start with other icons ({ <part>: <icon> }), "" for one that
    // has none any more and is let go. `away`: the icons they are to start with
    // again; what is arranged by hand forgets them.
    function startParts(heads, away = {}) {
        const named = place => {
            const part = place.slice(6)
            return !place.startsWith("group:") || !(part in heads) ? place
                : heads[part] === "" ? "" : "group:" + part.split("~")[0] + "~" + encodeURIComponent(heads[part])
        }
        const places = arrangement.map(named).filter((place, k, all) => place !== "" && all.indexOf(place) === k)
        const kept = Object.keys(away).map(part => [named("group:" + part), encodeURIComponent(away[part])])
            .filter(one => places.includes(one[0])).map(one => one[0].slice(6) + "=" + one[1]).join(";")
        const changed = kept !== String(Plasmoid.configuration.HeadsAway || "")
        if (changed)
            Plasmoid.configuration.HeadsAway = kept
        if (places.join(";") === arrangement.join(";")) {
            if (changed)
                Plasmoid.configuration.writeConfig()
            return
        }
        const gaps = String(Plasmoid.configuration.AppletGaps || "").split(";").filter(gap => gap.length > 0)
            .map(gap => [named(root.nameNow(gap.slice(0, gap.lastIndexOf(":")))), gap.slice(gap.lastIndexOf(":"))]).filter(gap => gap[0] !== "")
        Plasmoid.configuration.AppletGaps = gaps.map(gap => gap.join("")).join(";")
        Plasmoid.configuration.Arrangement = places.join(";")
        Plasmoid.configuration.writeConfig()
    }
    Connections {
        target: root.dockApplet
        ignoreUnknownSignals: true
        // An icon was dragged from one part to another; `ordered`: its place
        // among the icons is still to change, to the one before `before`, "" for
        // the last one.
        function onBarPartsStart(heads, ordered, before) {
            headsForgotten.stop()
            root.headsWanted = null
            if (!ordered) {
                root.startParts(heads)
                return
            }
            root.headsWanted = { heads: heads, before: before, stood: root.iconsStand() }
            headsForgotten.start()
        }
    }
    // Arch Dock may refuse the icon its new place.
    Timer {
        id: headsForgotten
        interval: 3000
        onTriggered: root.headsWanted = null
    }
    // The gap between the dock's icons, and the dock's own room before its
    // first icon: a group keeps them where it follows something, or is first.
    readonly property real iconGap: dockApplet && dockApplet.barIconGap !== undefined
        ? Number(dockApplet.barIconGap) : 0
    readonly property real groupLead: dockApplet && dockApplet.barGroupLead !== undefined
        ? Number(dockApplet.barGroupLead) : 0
    // Where along the bar each group stands (its first icon), for the dock
    // to draw its icons there; a group being dragged moves with the pointer.
    readonly property var groupPlaces: {
        const places = {}
        for (const child of row.children)
            if (child.group && child.visible)
                places[child.groupId] = (root.vertical ? child.y : child.x) + child.drawnShift
        return places
    }
    Binding {
        when: root.dockApplet !== null
        target: root.dockApplet
        property: "barSurfaceThickness"
        value: root.vertical ? root.width : root.height
        restoreMode: Binding.RestoreNone
    }
    // Handed to the dock a moment after they change: bound live, the dock's
    // layout would be asked for them while it is being worked out from them.
    onGroupPlacesChanged: Qt.callLater(root.pushGroupPlaces)
    onDockAppletChanged: {
        Qt.callLater(root.pushGroupPlaces)
        Qt.callLater(root.pushHoldsWidgets)
        root.queueWidgetPlaces()
    }
    function pushGroupPlaces() {
        if (root.dockApplet)
            root.dockApplet.barGroupPlaces = root.groupPlaces
    }
    // Where each widget stands, in the bar's own coordinates (the dock's too:
    // it fills the bar underneath), handed to the dock a moment after anything
    // of it changes: the dock draws an icon widget's icon there as one of its
    // own icons.
    function widgetPlaces() {
        const places = []
        for (const child of row.children) {
            if (!child.plasmaApplet || !child.applet || child.dying)
                continue
            const cap = root.pieceSlots.includes(child)
            if ((!child.visible || child.away) && !cap)
                continue
            // (Where it stands, wherever a blade's light has carried it: in the
            // row it fills its place, however much of it is in the hilt.)
            const item = child.applet
            const corner = cap ? item.mapToItem(root, 0, 0) : Qt.point(0, 0)
            const at = cap ? Qt.point(0, 0) : Qt.point(child.x + (root.vertical ? 0 : child.drawnShift), child.y + (root.vertical ? child.drawnShift : 0))
            const plugin = String(child.plasmaApplet.pluginName)
            places.push({ id: String(child.plasmaApplet.id), plugin: plugin,
                          rect: Qt.rect(at.x + corner.x, at.y + corner.y, item.width, item.height),
                          asks: child.preferredAlong,
                          icon: root.iconWidgetPlugins.includes(plugin) ? String(child.plasmaApplet.icon || "") : "",
                          title: String(child.plasmaApplet.title || ""),
                          cap: cap, piece: root.pieceSlots.indexOf(child), button: child.sessionWidget, buttonIcon: child.hiltIcon,
                          colour: cap ? child.pieceColour : "", symbolColour: cap ? child.pieceSymbolColour : "",
                          expanded: item.expanded === true,
                          hovered: cap && child.startPiece ? child.startPiece.hovered : child.hovered,
                          applet: child.plasmaApplet })
        }
        return places
    }
    function pushWidgetPlaces() {
        if (!root.dockApplet)
            return
        root.partTray()
        root.dockApplet.barWidgetPlaces = root.widgetPlaces()
        if (root.dockApplet.barGlassPlaces !== undefined)
            root.dockApplet.barGlassPlaces = root.glassPlaces()
    }
    function queueWidgetPlaces() { Qt.callLater(root.pushWidgetPlaces) }
    // The clock, the tray and the other widgets stand on bubbles of glass, the
    // dock drawing those under them (WidgetGlass): "together" one round all
    // that stand next to each other, but the tray, the notifications and the
    // tray's button for the icons it hides, each on its own (`alonePlugins`),
    // "one" round them too, "each" one for each, or "off". A
    // launcher's icon the dock draws, what shows nothing, and what fills the
    // bar's free room have none.
    readonly property string glass: dockApplet && dockApplet.barGlass !== undefined ? String(dockApplet.barGlass) : "off"
    readonly property bool glassed: ["one", "together", "each"].includes(glass)
    readonly property var spacerPlugins: ["org.kde.plasma.panelspacer", "org.kde.latte.spacer"]
    readonly property var glasslessPlugins: spacerPlugins.concat("org.kde.plasma.marginsseparator")
    readonly property string bellPlugin: "org.kde.plasma.notifications"
    readonly property var alonePlugins: ["org.kde.plasma.systemtray", bellPlugin]
    // What shows applications' own icons, which no style of symbols replaces.
    readonly property var appIconPlugins: ["org.kde.plasma.icon", "org.kde.plasma.quicklaunch"]
    // Whether what stands before and after has a bubble each.
    function glassParts(before, after) {
        const alone = slot => Boolean(slot && slot.plasmaApplet) && root.alonePlugins.includes(String(slot.plasmaApplet.pluginName))
        return root.glass === "each" || (root.glass !== "one" && (alone(before) || alone(after)))
    }
    // The tray's icons shown in the bar.
    function trayCells(item, depth = 0) {
        const cells = []
        for (const child of item && depth < 12 ? item.children : []) {
            if (!child.visible)
                continue
            if (typeof child.itemId === "string" && child.itemId.length > 0)
                cells.push({ item: child.parent instanceof Loader ? child.parent : child, itemId: child.itemId })
            else
                cells.push(...root.trayCells(child, depth + 1))
        }
        return cells.filter(cell => cell.item.width >= 1 && cell.item.height >= 1)
    }
    // Those in groups along the bar, one for each bubble: the bell and the arrow
    // for the hidden ones, where that is among them, have one each, unless one
    // bubble holds all. (Not one that stands in a column with others.) From
    // where to where each group is in the tray, before `partTray` moved them
    // apart, and how far each symbol stands from where Plasma has it, in the
    // order it was dragged to (TrayOrder).
    readonly property var trayAsked: String(Plasmoid.configuration.TrayOrder || "").split(";").filter(key => key.length > 0)
    onTrayAskedChanged: queueWidgetPlaces()
    function trayParts(slot) {
        const arrow = root.trayExpander && root.trayExpander.parent !== endCap && root.trayExpander.visible ? root.trayExpander : null
        const cells = root.trayCells(slot.applet).concat(arrow ? [{ item: arrow, itemId: "" }] : []).map(function(cell) {
            const item = cell.item, at = item.mapToItem(slot.applet, 0, 0), moved = root.trayShifts.find(one => one && one.cell === item)
            const x = at.x - (moved ? moved.x : 0), y = at.y - (moved ? moved.y : 0)
            return { item: item, itemId: cell.itemId, from: root.vertical ? y : x, across: root.vertical ? x : y,
                     to: (root.vertical ? y : x) + (root.vertical ? item.height : item.width) }
        }).sort((one, other) => one.from - other.from || one.across - other.across)
        const symbols = cells.filter(cell => cell.item !== arrow), keys = TrayOrder.keys(symbols.map(cell => cell.itemId))
        const order = TrayOrder.arranged(keys, root.trayDrag ? root.trayDrag.order : root.trayAsked)
        const placed = cells.map(function(place) {
            const key = place.item === arrow ? "" : order[symbols.indexOf(place)]
            const cell = place.item === arrow ? place : symbols[keys.indexOf(key)]
            return { item: cell.item, key: key, from: place.from, to: place.to, along: place.from - cell.from, across: place.across - cell.across,
                     middle: place.across + (root.vertical ? cell.item.width : cell.item.height) / 2,
                     alone: root.glass !== "one" && (cell.item === arrow || cell.itemId === root.bellPlugin) }
        })
        const parts = []
        let after = false
        for (const cell of placed) {
            const alone = cell.alone && !placed.some(other => other !== cell && other.from < cell.to - 1 && other.to > cell.from + 1)
            if (!parts.length || alone || after)
                parts.push({ from: cell.from, to: cell.to, cells: [] })
            const part = parts[parts.length - 1]
            part.to = Math.max(part.to, cell.to)
            part.cells.push(cell)
            after = alone
        }
        return parts
    }
    // Moves them apart, as far as two widgets on bubbles stand; the tray's place
    // in the row is so much longer (`trayPartRoom`).
    readonly property real trayPartGap: glassed ? 2 * glassRoom + glassBetween : 0
    property real trayPartRoom: 0
    property var trayShifts: []
    Component {
        id: trayShift
        Translate {
            property Item cell: null
            readonly property real cellAt: cell ? cell.x + cell.y : 0
            onCellAtChanged: root.queueWidgetPlaces()
        }
    }
    // Out of edit mode a symbol dragged along the tray goes to another place in
    // it, the others making room: which one, from where, how far the pointer
    // has it, and the order they have then. Drawn out of the tray's ends it
    // takes the whole tray with it (false: no longer a symbol's own way).
    property var trayDrag: null
    function takeTraySymbol(slot, point) {
        const at = root.mapToItem(slot.applet, point.x, point.y)
        const cells = root.trayParts(slot).reduce((all, part) => all.concat(part.cells), [])
        const taken = cells.find(cell => cell.key.length > 0 && cell.item.contains(slot.applet.mapToItem(cell.item, at.x, at.y)))
        if (!taken || cells.filter(cell => cell.key.length > 0).length < 2)
            return false
        const shift = root.trayShifts.find(one => one && one.cell === taken.item)
        const order = cells.filter(cell => cell.key.length > 0).map(cell => cell.key)
        root.trayDrag = { slot: slot, item: taken.item, key: taken.key, pressed: point, by: 0,
                          start: shift ? (root.vertical ? shift.y : shift.x) : 0, before: order, order: order }
        return true
    }
    function dragTraySymbol(point) {
        const drag = root.trayDrag, at = root.mapToItem(drag.slot.applet, point.x, point.y), along = root.vertical ? at.y : at.x, across = root.vertical ? at.x : at.y
        const places = []
        root.trayParts(drag.slot).forEach((part, k) => part.cells.forEach(cell => {
            if (cell.key.length > 0)
                places.push({ from: cell.from + k * root.trayPartGap, to: cell.to + k * root.trayPartGap, middle: cell.middle })
        }))
        const first = places[0], last = places[places.length - 1]
        if (!first || along < first.from - (first.to - first.from) || along > last.to + (last.to - last.from)) {
            root.trayDrag = null
            root.partTray()
            return false
        }
        // (It may stand in rows.)
        const away = place => Math.hypot(along - (place.from + place.to) / 2, across - place.middle)
        const nearest = places.reduce((best, place, k) => away(place) < away(places[best]) ? k : best, 0)
        root.trayDrag = Object.assign({}, drag, { by: root.vertical ? point.y - drag.pressed.y : point.x - drag.pressed.x, order: TrayOrder.moved(drag.order, drag.key, nearest) })
        root.pushWidgetPlaces()
        return true
    }
    function letTraySymbolGo() {
        const drag = root.trayDrag
        root.trayDrag = null
        if (drag.order.join(";") !== drag.before.join(";")) {
            Plasmoid.configuration.TrayOrder = TrayOrder.kept(drag.order, root.trayAsked).join(";")
            Plasmoid.configuration.writeConfig()
        }
        root.queueWidgetPlaces()
    }
    // The tray makes its icons anew when a notification comes or one is hidden:
    // the new ones are moved too, once each has loaded.
    property Item trayHolder: null
    Connections {
        target: root.trayHolder
        function onVisibleChildrenChanged() {
            root.queueWidgetPlaces()
            trayMade.tries = 0
            trayMade.restart()
        }
    }
    Timer {
        id: trayMade
        property int tries: 0
        interval: 100
        onTriggered: {
            root.queueWidgetPlaces()
            if (++tries < 20 && root.trayHolder && Array.from(root.trayHolder.children).some(child => child instanceof Loader && child.visible && !child.item))
                restart()
        }
    }
    function partTray() {
        const slot = root.traySlot, parts = slot && slot.applet ? root.trayParts(slot) : []
        const shifts = root.trayShifts.filter(one => one && one.cell)
        const set = function(shift, along, across) {
            shift.x = root.vertical ? across : along
            shift.y = root.vertical ? along : across
        }
        for (const shift of shifts)
            if (!parts.some(part => part.cells.some(cell => cell.item === shift.cell)))
                set(shift, 0, 0)
        parts.forEach(function(part, k) {
            for (const cell of part.cells) {
                const item = cell.item, held = root.trayDrag !== null && root.trayDrag.item === item
                const along = held ? root.trayDrag.start + root.trayDrag.by : cell.along + k * root.trayPartGap
                let shift = shifts.find(one => one.cell === item)
                if (!shift && (along !== 0 || cell.across !== 0)) {
                    shift = trayShift.createObject(item, { cell: item })
                    item.transform = [shift]
                    shifts.push(shift)
                }
                if (shift)
                    set(shift, along, cell.across)
            }
        })
        root.trayShifts = shifts
        const first = parts.length ? parts[0].cells.map(cell => cell.item).find(item => item !== root.trayExpander) : null
        if (first)
            root.trayHolder = first.parent
        root.trayPartRoom = Math.max(0, parts.length - 1) * root.trayPartGap
    }
    // The room in it before its first widget and after its last, between two
    // of them, and round a widget across the bar.
    readonly property real glassRoom: glassed ? Number(dockApplet.barGlassRoom || 0) : 0
    readonly property real glassBetween: 4
    // (Where the look has hardly more room across than the widgets take, only
    // as far as its band reaches.)
    readonly property real glassAcross: Math.min(3, glassSide + (widgetRoom.air === undefined ? 3 : Number(widgetRoom.air)))
    // How far inside the look a widget on glass stands, the glass itself a
    // little less, but never lower than it can be read; and how deep that
    // glass is.
    readonly property real glassSide: {
        const room = (vertical ? width : height) - Number(widgetRoom.sideStart || 0) - Number(widgetRoom.sideEnd || 0)
        return Math.max(0, Math.min(5, (room - Number(widgetRoom.least || (vertical ? 40 : 24))) / 2))
    }
    readonly property real glassDeep: (vertical ? width : height) - Number(widgetRoom.sideStart || 0) - Number(widgetRoom.sideEnd || 0)
        - 2 * glassSide + 2 * glassAcross
    onGlassChanged: queueWidgetPlaces()
    onGlassRoomChanged: queueWidgetPlaces()
    // How their letters and symbols are drawn, null as Plasma does, and on what.
    readonly property var symbols: dockApplet && dockApplet.barSymbols ? dockApplet.barSymbols : null
    readonly property var symbolGround: dockApplet && dockApplet.barSymbolGround ? dockApplet.barSymbolGround : null
    // The least room between two in the row for the glass of either.
    function glassGap(before, after) {
        const own = before && before.glassed, next = after && after.glassed
        if (own && next)
            return root.glassParts(before, after) ? 2 * root.glassRoom + root.glassBetween : 0
        return own || next ? root.glassRoom + (before && !before.spacer && !after.spacer ? root.glassBetween : 0) : 0
    }
    // The least free room each in the row keeps before it, in the row's order.
    // A widget between two of a group's icons stands as far from the one before
    // it as from the one after it, which keeps an icon gap (`leadOf`).
    // `gaps`: the free room before each. That before a widget that asks to be
    // hidden (`away`) counts toward the least of the next one seen.
    function leastRoom(slots, k, gaps) {
        const slot = slots[k], segment = own => own.token.split("~")[0]
        let seen = k - 1, counted = 0
        while (seen >= 0 && slots[seen].away)
            counted += gaps[seen--]
        if (seen < 0 || slot.away)
            return 0
        const before = slots[seen]
        const amongIcons = before.group && !slot.group && !slot.spacer
            && slots.slice(k + 1).some(next => next.group && segment(next) === segment(before))
        return Math.max(0, root.glassGap(before, slot) + (amongIcons ? root.iconGap : 0) - counted)
    }
    // Whether what is in the row stands as on a bar that runs from its end back:
    // the row is laid out a moment after the bar was turned round.
    function rowStandsBack() {
        const shown = Array.from(row.children).filter(child => child.visible && child.inRow !== undefined)
            .sort((one, other) => one.inRow - other.inRow).map(child => root.vertical ? child.y : child.x)
        return shown.length > 1 && shown[shown.length - 1] < shown[0] ? !root.flipped : root.flipped
    }
    // Where the bubbles lie, in the bar's own coordinates, and whether they lie
    // there for a bar that runs `back`. Those of widgets as near each other as
    // that there is no room for two are one.
    function glassPlaces() {
        const laidBack = root.rowStandsBack()
        const bubbles = []
        const add = function(from, to, near, far, apart) {
            const last = bubbles[bubbles.length - 1]
            const own = { from: from - root.glassRoom, to: to + root.glassRoom, near: near, far: far, back: laidBack }
            if (last && !apart && own.from - last.to < root.glassBetween + root.editStrip) {
                last.to = Math.max(last.to, own.to)
                last.near = Math.min(last.near, near)
                last.far = Math.max(last.far, far)
            } else
                bubbles.push(own)
        }
        const stands = Array.from(row.children).filter(child => child.glassed && child.visible && !child.dying)
            .map(child => ({ slot: child, from: (root.vertical ? child.y : child.x) + child.drawnShift }))
            .sort((one, other) => one.from - other.from)
        let before = null
        for (const one of stands) {
            const slot = one.slot, long = root.vertical ? slot.height : slot.width
            const near = root.vertical ? slot.x : slot.y, deep = root.vertical ? slot.width : slot.height
            const parts = slot === root.traySlot ? root.trayParts(slot) : []
            if (parts.length > 1)
                parts.forEach((part, k) => add(one.from + part.from + k * root.trayPartGap, one.from + part.to + k * root.trayPartGap,
                                               near - root.glassAcross, near + deep + root.glassAcross, true))
            else if (long >= 1 && deep >= 1)
                add(one.from, one.from + long, near - root.glassAcross, near + deep + root.glassAcross,
                    root.glassParts(before, slot))
            before = slot
        }
        // The tray's button for the icons it hides, on the panel's end, in the
        // middle of a bubble of its own.
        if (root.glassed && root.trayExpander && root.trayExpander.parent === endCap && root.trayExpander.visible && endCap.width > 0) {
            const middle = (root.vertical ? endCap.y : endCap.x) + endCap.width / 2
            const across = (root.vertical ? endCap.x : endCap.y) + endCap.width / 2
            const half = root.glassDeep / 2
            bubbles.push({ from: middle - half, to: middle + half, near: across - half, far: across + half, back: root.flipped })
        }
        return bubbles.map(one => root.vertical
            ? { x: one.near, y: one.from, width: one.far - one.near, height: one.to - one.from, back: one.back }
            : { x: one.from, y: one.near, width: one.to - one.from, height: one.far - one.near, back: one.back })
    }
    // A bar that rests collapsed opens where the pointer touches it and stays
    // open while the pointer is on any part of it or one of its widgets is
    // open: the dock, under the widgets, feels neither on its own.
    readonly property bool wantsEdgePointer: dockApplet !== null && dockApplet.barOpensToPointer === true
    readonly property bool pointerOnBar: parent !== null && parent.pointerOnBar === true
    // Asked of the windows, not of the widgets: one shown whole in the bar (a
    // spacer, the tray) calls itself expanded all the time.
    readonly property bool widgetOpen: parent !== null && parent.popupOpen === true
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barPointerInside !== undefined
        target: root.dockApplet
        property: "barPointerInside"
        value: root.pointerOnBar
    }
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barWidgetOpen !== undefined
        target: root.dockApplet
        property: "barWidgetOpen"
        value: root.widgetOpen
    }
    // The window of the buttons' colours keeps the bar shown as a popup does,
    // but it is one to be left open beside Panel Studio.
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barSettingsOpen !== undefined
        target: root.dockApplet
        property: "barSettingsOpen"
        value: buttonSettings.item !== null && buttonSettings.item.visible
    }
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barWidgetMoving !== undefined
        target: root.dockApplet
        property: "barWidgetMoving"
        value: root.movingSlot !== null
    }
    // How the buttons on the panel move (ButtonPictures), what the viewer has
    // chosen for them, none while Arch Dock's movements are switched off (Panel
    // Studio; Plasma's own animation speed changes nothing here); and which of
    // them the pointer is on, and which is pressed.
    readonly property var buttonMovement: ({ hover: String(Plasmoid.configuration.ButtonHover ?? ""),
                                             click: String(Plasmoid.configuration.ButtonClick ?? "press"),
                                             opening: String(Plasmoid.configuration.ButtonOpening ?? ""),
                                             speed: Number(Plasmoid.configuration.ButtonSpeed) || 1 })
    readonly property var rowLook: dockApplet && dockApplet.barRowLook ? dockApplet.barRowLook : { glass: ({}), choices: ({}) }
    readonly property bool movementsOff: Boolean((launcherPlace && launcherPlace.look || rowLook).still)
    readonly property real buttonPace: movementsOff ? 0 : 200 / buttonMovement.speed
    readonly property var buttonMotion: Object.assign({ pace: buttonPace }, buttonMovement)
    readonly property int pointedPiece: editing ? -1 : pieceSlots.findIndex(slot => slot.startPiece !== null && slot.startPiece.hovered)
    readonly property int pressedPiece: editing ? -1 : pieceSlots.findIndex(slot => slot.startPiece !== null && slot.startPiece.pressed)
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barButtonMotion !== undefined
        target: root.dockApplet
        property: "barButtonMotion"
        value: root.buttonMotion
    }
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barButtonPointed !== undefined
        target: root.dockApplet
        property: "barButtonPointed"
        value: root.pointedPiece
    }
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barButtonPressed !== undefined
        target: root.dockApplet
        property: "barButtonPressed"
        value: root.pressedPiece
    }
    // What came out of one of them, whose scroll grows with it.
    readonly property int openedPiece: pieceSlots.findIndex(slot => slot.session && slot.session.drawn)
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barButtonsOut !== undefined
        target: root.dockApplet
        property: "barButtonsOut"
        value: root.openedPiece >= 0 ? root.pieceSlots[root.openedPiece].session.drawn : null
    }
    Binding {
        when: root.dockApplet !== null && root.dockApplet.barButtonOpened !== undefined
        target: root.dockApplet
        property: "barButtonOpened"
        value: root.openedPiece
    }
    onPieceSlotsChanged: {
        for (const child of row.children)
            if (child.plasmaApplet)
                root.seat(child)
        queueWidgetPlaces()
    }
    onWidthChanged: queueWidgetPlaces()
    onHeightChanged: queueWidgetPlaces()
    // The widgets and the dock's groups of icons in their order along the
    // bar: as arranged by dragging, then the bar's record for the rest (the
    // dock's groups in the dock's place there).
    readonly property var arrangedAs: String(Plasmoid.configuration.Arrangement || "")
        .split(";").filter(token => token.length > 0)
    readonly property var arrangement: arrangedAs.map(token => nameNow(token)).filter(token => token !== "")
    // One plain row of icons is called "main"; once it has a neighbour or a look
    // of its own it goes by its segment's name, and back. What was arranged
    // under the other name goes on under the one it has now, and before what a
    // segment that is gone left behind.
    readonly property string segmentWas: {
        const segments = dockApplet && dockApplet.barSegments ? dockApplet.barSegments : []
        const named = arrangedAs.filter(token => token.startsWith("group:")).map(token => token.slice(6).split("~")[0])
        const own = String(dockApplet && dockApplet.barRowSegment || "")
        if (segments.length === 1 && own !== "" && own !== String(segments[0]) && named.includes(own))
            return own
        if (segments.length === 0 || named.includes(String(segments[0])))
            return ""
        return named.includes("main") && !segments.includes("main") ? "main" : named.find(name => !segments.includes(name)) || ""
    }
    // ("": the place of a segment that is gone and was called what the row is now.)
    function nameNow(token) {
        const name = token.startsWith("group:") ? token.slice(6).split("~")[0] : ""
        if (name === "" || segmentWas === "")
            return token
        const now = String(dockApplet.barSegments[0])
        return name === segmentWas ? "group:" + now + token.slice(6 + name.length) : name === now ? "" : token
    }
    readonly property var sequence: {
        const tokens = arrangement.slice()
        const dockId = dockPlasmaApplet ? String(dockPlasmaApplet.id) : ""
        for (const id of appletOrder) {
            if (id === dockId) {
                for (const group of groupIds)
                    if (!tokens.includes("group:" + group))
                        tokens.push("group:" + group)
            } else if (!tokens.includes(id))
                tokens.push(id)
        }
        return tokens
    }
    // The free room each widget or group keeps before it, so it stands where
    // it was dropped along the bar. Room kept before anything was arranged
    // was measured another way and is let go.
    readonly property var appletGaps: {
        const gaps = {}
        if (arrangement.length === 0)
            return gaps
        // The pixels stand after the last ":": a group's token has one of
        // its own.
        for (const entry of String(Plasmoid.configuration.AppletGaps || "").split(";")) {
            const colon = entry.lastIndexOf(":")
            const room = Number(entry.slice(colon + 1)), place = colon > 0 ? nameNow(entry.slice(0, colon)) : ""
            if (place !== "" && room > 0)
                gaps[place] = room
        }
        return gaps
    }
    readonly property var widgetRoom: {
        const own = dockApplet && dockApplet.barWidgetRoom ? dockApplet.barWidgetRoom
            : ({ start: 0, end: 0, sideStart: 0, sideEnd: 0 })
        if (!wandParts || pieceSlots.length === 0)
            return own
        const side = Number(launcherPlace.places[0]) > barLong / 2 ? "end" : "start"
        return Object.assign({}, own, { [side]: Math.max(Number(own[side] || 0),
            4 + wandButton + (pieceSlots.length - 1) * (wandButton + 38) + 6) })
    }
    // The panel's ends: its start is the bar's application menu and its end
    // the system tray's button for the icons it hides (^), in any look.
    readonly property var endCaps: dockApplet && dockApplet.barEndCaps ? dockApplet.barEndCaps
        : ({ start: 0, end: 0 })
    // Whether it holds a widget that stands inside its look, and how deep the
    // bar has to be for that (0: as deep as it was set): the bar host makes it
    // so.
    readonly property bool holdsWidgets: Array.from(row.children).some(child => child.standsInLook === true && child.visible && !child.dying)
    // (Told to the dock a moment later: its answer decides which widgets stand
    // on the look's start piece, and those do not count here.)
    onHoldsWidgetsChanged: Qt.callLater(root.pushHoldsWidgets)
    // Whether it holds anything but the dock: its launcher, power button and
    // spacers too.
    readonly property bool holdsOthers: Array.from(row.children).some(child => Boolean(child.plasmaApplet) && !child.dying)
    onHoldsOthersChanged: Qt.callLater(root.pushHoldsWidgets)
    function pushHoldsWidgets() {
        if (!root.dockApplet || root.dockApplet.barHasWidgets === undefined)
            return
        root.dockApplet.barHasWidgets = root.holdsWidgets
        root.dockApplet.barHasOthers = root.holdsOthers
    }
    readonly property real wantedThickness: dockApplet && dockApplet.barThicknessWanted !== undefined
        ? Math.max(0, Number(dockApplet.barThicknessWanted)) : 0
    readonly property real widerBy: dockApplet && dockApplet.barBodyWidth !== undefined ? Number(dockApplet.barBodyWidth) : 1
    // How far past the bar's inner side the dock's stands, holograms and
    // grown or moving icons reach, and where they show there, in the bar's
    // own coordinates: the bar's window reaches that far (the bar's view).
    readonly property real wantedReach: dockApplet && dockApplet.barReach !== undefined
        ? Math.max(0, Number(dockApplet.barReach)) : 0
    // How far its glow reaches past the bar's outer side, toward the screen's
    // edge: a bar standing off that edge has its window reach that far too.
    readonly property real wantedEdgeReach: dockApplet && dockApplet.barEdgeReach !== undefined
        ? Math.max(0, Number(dockApplet.barEdgeReach)) : 0
    // How far it reaches past the bar's ends.
    readonly property real wantedEndReach: dockApplet && dockApplet.barEndReach !== undefined
        ? Math.max(0, Number(dockApplet.barEndReach)) : 0
    // (Its launcher and power button too, where the look has them hang there.)
    readonly property var shownPastRects: {
        const own = dockApplet && dockApplet.barShownRects ? dockApplet.barShownRects : [], place = launcherPlace
        if (!(wantedReach > 0) || !place || !place.handle || place.conjures)
            return own
        return own.concat(pieceSlots.map((slot, index) => {
            const size = pieceSize(index), aside = ((vertical ? width : height) - size) / 2 + Number(place.across || 0)
            const from = pieceMiddle(index) - size / 2
            return vertical ? Qt.rect(aside, from, size, size) : Qt.rect(from, aside, size, size)
        }))
    }
    readonly property var launcherPlugins: ["org.kde.plasma.kickoff", "org.kde.plasma.kicker",
        "org.kde.plasma.kickerdash"]
    // Widgets that show only their icon on a panel, as Plasma's launchers do:
    // the dock draws that icon as one of its own (its tile, 3D icons,
    // holograms), the widget staying under it, unseen, for its clicks and
    // its menu.
    readonly property var iconWidgetPlugins: launcherPlugins
    // Those that stand on a blade's hilt, as a launcher does: Plasma's power
    // widget (lock, log out, shut down) and its user switcher. Nothing else
    // stands there.
    readonly property var sessionPlugins: ["org.kde.plasma.lock_logout", "org.kde.plasma.userswitcher"]
    function isLauncher(slot) {
        return root.buttonKind(slot) === 0
    }
    // Which of a hilt's buttons a widget may be, 0 the launcher; -1 none of them.
    function buttonKind(slot) {
        const plugin = String(slot && slot.plasmaApplet ? slot.plasmaApplet.pluginName : "")
        return [root.launcherPlugins].concat(root.sessionPlugins.map(one => [one])).findIndex(kind => kind.includes(plugin))
    }
    function slotWith(plugins) {
        let found = null
        for (const child of row.children)
            if (child.plasmaApplet && plugins.includes(String(child.plasmaApplet.pluginName))
                    && (!found || child.place < found.place))
                found = child
        return found
    }
    // What stands on the look's start piece, the first at the bar's start: a
    // launcher first in the bar's order that takes any room, which moved
    // further along the bar is one of its widgets; and on a blade's hilt the
    // first launcher, power widget and user switcher there are, in their order
    // along the bar and wherever in it they are.
    readonly property var pieceSlots: {
        const shown = []
        for (const child of row.children)
            if (child.token && !child.takesNoRoom)
                shown.push(child)
        shown.sort((a, b) => a.place - b.place)
        if (!bladeHilt)
            return endCaps.start > 0 && isLauncher(shown[0]) ? [shown[0]] : []
        const kinds = shown.map(slot => buttonKind(slot))
        return shown.filter((slot, k) => kinds[k] >= 0 && kinds.indexOf(kinds[k]) === k)
    }
    // On a blade of light they are pieces of the hilt, as large as that is
    // thick ({ places, size, look } along the bar, null in any other look): in
    // the place of the hilt's end piece at the bar's start, or in the middle of
    // a hilt farther on, and then no room is kept for them at the bar's start.
    // Any other decoration has places for them too, made in its own way
    // (PanelButtons), at one end, in the middle or one at each end (`both`).
    readonly property var launcherPlace: dockApplet && dockApplet.barLauncherPlace ? dockApplet.barLauncherPlace : null
    readonly property bool bladeHilt: launcherPlace !== null
    // The middle of one of them along the bar, as it is drawn. The dock makes
    // the hilt longer for another one a moment later.
    function pieceMiddle(index) {
        const places = root.launcherPlace.places
        const at = Number(places[Math.max(0, Math.min(index, places.length - 1))])
        if (!wandParts)
            return at
        // Next to each other from the bar's end on, each with room for its
        // edit buttons.
        const far = 4 + wandButton / 2 + index * (wandButton + 38)
        return at > barLong / 2 ? barLong - far : far
    }
    // How large one of them is there: at a look's two ends they may differ.
    function pieceSize(index) {
        const own = root.launcherPlace.look && root.launcherPlace.look.stand ? root.launcherPlace.look.stand[index] : null
        return Number(own && own.size > 0 ? own.size : root.launcherPlace.size)
    }
    // What is behind a wand's light is seen while the bar is edited, small;
    // the bar keeps room for it then (`widgetRoom`).
    readonly property bool wandParts: wand && editing
    readonly property real wandButton: 28
    // A wand's light is one button for all that stands there. Pressed, it makes
    // them past it, and what comes out of one of those (the power widget's own
    // buttons) after them. With one of them alone the light is that itself.
    readonly property bool wand: bladeHilt && launcherPlace.conjures === true
    readonly property bool conjures: wand && !editing && pieceSlots.length > 1
    // The one whose own buttons are out.
    property var conjuredFrom: null
    readonly property var conjuredButtons: {
        const slots = conjures ? pieceSlots : [], from = slots.includes(conjuredFrom) ? conjuredFrom : null
        const made = slots.map(slot => ({ key: slot.token, title: String(slot.plasmaApplet.title || ""), text: "",
                                          icon: slot.session ? slot.hiltIcon : String(slot.plasmaApplet.icon || ""),
                                          launcher: !slot.session, opens: Boolean(slot.session && slot.session.folds),
                                          own: slot.session ? Boolean(slot.session.own[slot.pieceKey]) : slot.ownLauncherIcon,
                                          colour: slot.pieceColour, symbolColour: slot.pieceSymbolColour }))
        return made.concat((from && from.session ? from.session.buttons : [])
            .map(button => Object.assign({}, button, { key: from.token + " " + button.key })))
    }
    readonly property int mostConjured: pieceSlots.reduce((most, slot) =>
        Math.max(most, slot.session && slot.session.folds ? slot.session.buttons.length : 0), 0) + pieceSlots.length
    onConjuresChanged: if (!conjures && conjurer.item) conjurer.item.closeNow()
    function conjuredSlot(key) { return pieceSlots.find(slot => slot.token === key.split(" ")[0]) }
    function toggleConjured() {
        if (conjurer.item && conjurer.item.open) {
            conjurer.item.close()
            return
        }
        conjurer.active = true
        conjurer.item.show()
    }
    function pressConjured(key) {
        const slot = conjuredSlot(key), own = key.split(" ")[1]
        if (!slot)
            return
        if (own)
            slot.session.press(own)
        else if (slot.session && slot.session.folds)
            conjuredFrom = slot
        else if (slot.session && slot.session.powerWidget)
            slot.session.press(String((slot.session.buttons[0] || ({})).key))
        else {
            conjuredMenu.applet = slot.plasmaApplet
            conjuredMenu.restart()
        }
    }
    // An application menu closes again when the keyboard goes to another
    // window, as it does when the buttons are gone: it opens after that.
    Timer {
        id: conjuredMenu
        property var applet: null
        interval: 120
        onTriggered: if (applet) applet.activated()
    }
    Loader {
        id: conjurer
        active: false
        source: "HiltButtons.qml"
        onLoaded: {
            item.handle = Qt.binding(() => root.pieceSlots.length ? root.pieceSlots[0].startPiece : null)
            item.edge = Qt.binding(() => Plasmoid.location)
            item.look = Qt.binding(() => root.launcherPlace ? root.launcherPlace.look : null)
            item.buttons = Qt.binding(() => root.conjuredButtons)
            item.most = Qt.binding(() => root.mostConjured)
            item.motion = Qt.binding(() => root.buttonMotion)
        }
        Connections {
            target: conjurer.item
            function onVisibleChanged() { if (!conjurer.item.visible) root.conjuredFrom = null }
            function onPressed(key) { root.pressConjured(key) }
            function onIconWanted(key, title) {
                const slot = root.conjuredSlot(key)
                if (slot)
                    slot.chooseIcon(key.split(" ")[1] || slot.pieceKey)
            }
            function onIconDropped(key) {
                const slot = root.conjuredSlot(key)
                if (slot)
                    slot.dropIcon(key.split(" ")[1] || slot.pieceKey)
            }
            function onSettingsWanted() { root.showButtonSettings() }
        }
    }
    // Every button drawn on the panel, with those that come out of the power
    // widget's, for the window that has their colours, their order and how they
    // move: from the bar's start on, as they are seen there.
    readonly property var seenPieces: {
        const places = launcherPlace ? launcherPlace.places : []
        const at = slot => Number(places[Math.min(pieceSlots.indexOf(slot), places.length - 1)]) || 0
        return pieceSlots.slice().sort((a, b) => at(a) - at(b) || pieceSlots.indexOf(a) - pieceSlots.indexOf(b))
    }
    readonly property var buttonRows: {
        const rows = []
        for (const slot of seenPieces) {
            const session = slot.session
            rows.push({ token: slot.token, key: slot.pieceKey, title: String(slot.plasmaApplet.title || ""),
                        icon: session ? slot.hiltIcon : String(slot.plasmaApplet.icon || ""), launcher: !session, sub: false,
                        own: session ? Boolean(session.own[slot.pieceKey]) : slot.ownLauncherIcon,
                        colour: slot.pieceColour, symbolColour: slot.pieceSymbolColour })
            if (session && session.folds)
                for (const button of session.buttons)
                    rows.push(Object.assign({}, button, { token: slot.token, launcher: false, sub: true }))
        }
        return rows
    }
    function showButtonSettings() {
        buttonSettings.active = true
        buttonSettings.item.show()
        buttonSettings.item.raise()
        buttonSettings.item.requestActivate()
    }
    Loader {
        id: buttonSettings
        active: false
        source: "ButtonSettings.qml"
        onLoaded: {
            item.rows = Qt.binding(() => root.bladeHilt ? root.buttonRows : [])
            item.look = Qt.binding(() => root.launcherPlace ? root.launcherPlace.look : null)
            item.movement = Qt.binding(() => root.buttonMovement)
            item.comesOut = Qt.binding(() => (root.wand && root.pieceSlots.length > 1) || root.buttonRows.some(row => row.sub))
            item.pace = Qt.binding(() => root.buttonPace)
        }
        Connections {
            target: buttonSettings.item
            function onVisibleChanged() {
                if (!buttonSettings.item.visible)
                    Qt.callLater(() => buttonSettings.active = false)
            }
            function slotOf(line) { return root.pieceSlots.find(slot => slot.token === line.token) }
            function onColoured(line, colour, symbolColour) {
                const slot = slotOf(line)
                if (slot)
                    slot.colourButton(line.key, colour, symbolColour)
            }
            function onMoved(line, by) {
                const slot = slotOf(line)
                if (slot && line.sub)
                    slot.session.moveButton(line.key, by)
                else if (slot)
                    root.movePiece(slot, by)
            }
            function onIconWanted(line) {
                const slot = slotOf(line)
                if (slot)
                    slot.chooseIcon(line.key)
            }
            function onIconDropped(line) {
                const slot = slotOf(line)
                if (slot)
                    slot.dropIcon(line.key)
            }
            function onMovementChosen(kind, value) {
                Plasmoid.configuration[{ hover: "ButtonHover", click: "ButtonClick", opening: "ButtonOpening", speed: "ButtonSpeed" }[kind]] = value
                Plasmoid.configuration.writeConfig()
            }
        }
    }
    readonly property bool launcherAtStart: pieceSlots.length > 0 && endCaps.start > 0
    // The bar runs from its end back to its start (a bottom bar from right to
    // left): a blade's hilt is there, and the hilt is where a bar starts.
    readonly property bool flipped: dockApplet !== null && dockApplet.barRunsBack === true
    readonly property real barLong: vertical ? height : width
    // How far along the bar from where it starts: a point of it, and an item's
    // side nearer the start.
    function along(point) {
        const at = root.vertical ? point.y : point.x
        return root.flipped ? root.barLong - at : at
    }
    function nearEnd(item) {
        const at = root.vertical ? item.y : item.x
        return root.flipped ? root.barLong - at - (root.vertical ? item.height : item.width) : at
    }
    // Where something `length` long that stands so far along is drawn.
    function drawnAt(along, length) { return root.flipped ? root.barLong - along - length : along }
    // Edit mode: the strip after a widget that holds its buttons.
    readonly property real stripLong: 22
    readonly property real editStrip: editing ? stripLong : 0
    // Icons and widgets stand on a blade's light, not on the hilt at the bar's
    // start (`hiltSpan`, as it is drawn; `hiltEnd`): the first of them starts
    // after it. Only what is a piece of the hilt itself (`pieceSlots`) stands
    // on it.
    readonly property var hiltSpan: dockApplet && dockApplet.barHiltSpan ? dockApplet.barHiltSpan : null
    // (`hiltEndSpan`: what stands at the look's other end, which the room kept
    // there, `widgetRoom`, is as long as.)
    readonly property var hiltEndSpan: dockApplet && dockApplet.barHiltEndSpan ? dockApplet.barHiltEndSpan : null
    readonly property real hiltEnd: hiltSpan && (flipped || Number(hiltSpan[0]) <= 0)
        ? Number(hiltSpan[1]) - Math.max(0, Number(hiltSpan[0])) : 0
    // Where what stands at `from` along the bar, `length` long, is: moved by
    // `shift` along it and showing as much as `seen`, as a blade's light
    // carries it into its hilt and out again; in the hilt as much of its start
    // as `tuck` is cut off (below zero: of its end). What stands on one bubble
    // of glass goes with that, as one.
    readonly property var stillRide: ({ shift: 0, seen: 1, tuck: 0 })
    function lightRide(from, length, onGlass) {
        if (!dockApplet || typeof dockApplet.barRide !== "function") return stillRide
        const middle = from + length / 2
        const start = place => root.vertical ? place.y : place.x, long = place => root.vertical ? place.height : place.width
        const bubble = onGlass ? (dockApplet.barGlassPlaces || []).find(place => start(place) <= middle && middle <= start(place) + long(place)) : undefined
        if (!bubble) return dockApplet.barRide(from, length)
        const ride = dockApplet.barRide(start(bubble), long(bubble))
        const shift = ride.shift - (ride.over ? 2 * (middle - start(bubble) - long(bubble) / 2) : 0), tuck = ButtonSlides.tucked(ride.cut, from + shift, length)
        return { shift: shift, seen: Math.abs(tuck) < length ? ride.seen : 0, tuck: tuck }
    }
    // How far in from the bar's "Start" or "End" the panel is as wide as it is
    // elsewhere, for a widget; for icons, where the arch each has is whole.
    function clearOf(slot, end) {
        return slot.spacer ? 0 : Number(root.widgetRoom[(slot.group ? "icon" : "clear") + end] || 0)
    }
    // The fixed room before a widget or group: at the bar's start if it is
    // first (clear of the panel's end and the menu on it; for a group of
    // icons at least the dock's own room before its first icon, so the dock
    // starts at the bar's start and its look ends on the bar's end), and one
    // icon gap before a group that follows something, as Plasma's task
    // manager starts one gap after the application menu.
    // `before`: where what stands before it ends.
    function leadOf(slot, first, capHeld, before) {
        const room = root.widgetRoom
        let lead = first ? Math.max(Number(room.start || 0), root.clearOf(slot, "Start"), capHeld ? Number(root.endCaps.start || 0) + root.editStrip : 0) : 0
        if (slot.group && first && !capHeld)
            lead = Math.max(lead, root.groupLead)
        if (slot.group && (!first || capHeld))
            lead += root.iconGap
        if (first)
            lead += root.glassGap(null, slot)
        // Past a hilt at the bar's start, all but a spacer, which shows nothing
        // and may lie on it.
        if (root.hiltEnd > 0 && !slot.spacer)
            lead = Math.max(lead, root.hiltEnd + root.iconGap + (slot.glassed ? root.glassRoom : 0) - before)
        return lead
    }
    // The layout gives each in the row whole pixels, with the room round it.
    function wholeRoom(length) {
        return Math.ceil(length - 0.001)
    }
    // The room kept after what stands last on the bar: inside the panel the
    // dock draws. The tray's button on the panel's end keeps its room there,
    // and so does the dock before its first icon where that is the bar's left
    // or top end (as in `leadOf`).
    function roomAfter(slot, last) {
        const round = slot.glassed ? root.glassRoom : 0
        // On glass of its own, that button needs the room for it too.
        const cap = !(root.trayCapRoom > 0) ? 0 : root.glassed && !slot.spacer
            ? Math.max(round > 0 ? 0 : root.trayCapRoom, root.trayCapMiddle + root.glassDeep / 2 + root.glassBetween + round) : root.trayCapRoom
        return !last ? 0 : Math.max(Number(root.widgetRoom.end || 0) + round, root.clearOf(slot, "End") + round, cap,
                                    slot.group && root.flipped ? root.groupLead : 0)
    }
    // The room along the bar that what stands in the row needs, by token:
    // `lead` before it, with the free room `gap` in it, and `pastHilt`, the
    // length a spacer that fills needs to reach past a hilt at the bar's
    // start, so that what follows it stands on the light, wherever the spacer
    // ends (spacers of a set length right after it count toward it). Worked
    // out in one go along the bar: did each ask the ones before it, a new
    // order would leave some with old answers.
    readonly property var rowRoom: rowLaid.room
    // That, how long the row is with it (`long`), and how long it is at least
    // (`least`): each widget as short as it can be, all free room gone, the
    // icons as large as they are set.
    readonly property var rowLaid: {
        const all = []
        for (const child of row.children)
            if (child.token && !child.takesNoRoom)
                all.push(child)
        all.sort((a, b) => a.place - b.place)
        // The free room each keeps before it from where it was dropped. What
        // stands on the look leaves its own to the next in the row, which
        // would else move up across the bar (but for the bar's first).
        const shown = [], saved = [], left = {}
        let carried = 0, waiting = []
        for (const slot of all) {
            const own = Number(root.appletGaps[slot.token] || 0)
            if (root.pieceSlots.includes(slot)) {
                if (shown.length > 0) {
                    carried += own
                    waiting.push(slot.token)
                }
                continue
            }
            // A spacer that fills takes the room beside it, so none is kept there.
            const beside = slot.filler || (shown.length > 0 && shown[shown.length - 1].filler)
            shown.push(slot)
            saved.push(beside ? 0 : own + carried)
            for (const token of beside ? [] : waiting)
                left[token] = { gap: 0, saved: 0, lead: 0, pastHilt: 0 }
            carried = 0
            waiting = []
        }
        const gaps = saved.slice()
        // The free room before one holds the glass round it too.
        const least = k => root.leastRoom(shown, k, gaps)
        const first = shown.findIndex(slot => !slot.away)
        const laid = function() {
            const room = Object.assign({}, left)
            // (The fixed room before one that is seen counts from the last seen;
            // one that asks to be hidden needs none.)
            let before = 0, seenEnd = 0, shortest = 0
            shown.forEach((slot, k) => {
                const fixed = slot.away ? 0 : root.leadOf(slot, k === first, root.launcherAtStart, seenEnd)
                const lead = fixed + Math.max(gaps[k], least(k))
                let pastHilt = 0
                const next = slot.filler && root.hiltEnd > 0 ? shown.findIndex((other, at) => at > k && !other.spacer && !other.away) : -1
                if (next > k) {
                    pastHilt = root.hiltEnd + root.iconGap - before - lead - slot.trail
                    for (let between = k + 1; between < next; ++between)
                        if (!shown[between].filler)
                            pastHilt -= gaps[between] + shown[between].wholeAlong + shown[between].trail
                    pastHilt = Math.max(0, pastHilt)
                }
                room[slot.token] = { gap: gaps[k], saved: saved[k], lead: lead, pastHilt: pastHilt }
                before += root.wholeRoom(lead + Math.max(slot.wholeAlong, pastHilt) + slot.trail)
                shortest += root.wholeRoom(fixed + least(k) + Math.max(slot.group ? slot.wholeAlong : slot.fillsAlong ? slot.ownAlong : slot.minimumAlong, pastHilt) + slot.trail)
                if (!slot.away)
                    seenEnd = before
            })
            return { room: room, long: before, least: shortest }
        }
        // Free room gives way, the last first, before anything on the bar is
        // pushed past its end: another look may need more room there, and a
        // widget may have grown. (The strips of edit mode count for nothing: it
        // keeps the same room in and out of it. Only where the bar cannot grow by
        // them and the +, the room gives way to those too.)
        let done = laid()
        const strips = shown.reduce((sum, slot) => sum + slot.editRoom, root.launcherAtStart ? root.editStrip : 0)
        const past = () => Math.max(root.mostLong > 0 ? done.long - strips - root.mostLong : 0,
                                    root.roomLong > 0 ? done.long + root.addSpotLong - root.roomLong : 0)
        for (let k = shown.length - 1; k >= 0 && past() > 0; --k)
            if (gaps[k] > least(k)) {
                gaps[k] = Math.max(least(k), gaps[k] - Math.ceil(past()))
                done = laid()
            }
        return done
    }
    // The free room each keeps before it as the bar stands now, by token, to go
    // on from when something is moved. What was saved before a spacer that
    // fills came beside it is not kept, and once something was moved it does
    // not come back when that goes.
    function keptGaps() {
        const kept = Object.assign({}, root.appletGaps)
        for (const token in root.rowRoom)
            kept[token] = root.rowRoom[token].gap
        return kept
    }
    // The same with what gave way for want of room, which comes back as soon as
    // there is room again: the bar is shorter while the widget window stands
    // beside it, and a look may need more room for a time.
    function savedGaps() {
        const kept = Object.assign({}, root.appletGaps)
        for (const token in root.rowRoom)
            kept[token] = root.rowRoom[token].saved
        return kept
    }
    // The free room each has of its own, also what stands on the look, which has
    // left it to the next in the row only for that time (`rowRoom`): none beside
    // a spacer that fills.
    function ownGaps() {
        const own = Object.assign({}, root.appletGaps)
        let before = null
        for (const slot of Array.from(row.children).filter(child => child.token && !child.takesNoRoom)
                                                   .sort((a, b) => a.place - b.place)) {
            if (slot.filler || (before && before.filler))
                own[slot.token] = 0
            before = slot
        }
        return own
    }
    // Such free room as it is among those that are seen, in that `order`: what a
    // widget that asks to be hidden has before it is the next one's.
    function seenGaps(gaps, order) {
        const seen = Object.assign({}, gaps)
        let over = 0
        for (const slot of order) {
            const own = Number(gaps[slot.token] || 0) + over
            seen[slot.token] = slot.away ? 0 : own
            over = slot.away ? own : 0
        }
        return seen
    }
    // How much gave way, before each (`own`, by token) and in all, and where the
    // row ends that it did so for.
    function heldBack() {
        const own = {}
        let held = 0
        for (const token in root.rowRoom) {
            own[token] = root.rowRoom[token].saved - root.rowRoom[token].gap
            held += own[token]
        }
        const last = root.drawnSpans(null).filter(span => !span.slot.away).pop()
        return { room: held, own: own,
                 end: Math.min(last ? last.end + root.roomAfter(last.slot, true) : 0, root.barLong - root.addSpotLong) }
    }
    // How long the bar may be for the free room on it (the bar host sets it in
    // the bar's view; 0: not known).
    property real mostLong: 0
    // How long it can be there at all, beside the other bars (from the bar
    // host too; 0: not known). What is still longer than that with the free room
    // gone and the widgets as short as they can be has its icons drawn smaller,
    // as an edge panel has: else the last ones, and the widgets behind them,
    // would stand past the screen's edge.
    property real roomLong: 0
    // What is left of that beside the row at its least.
    readonly property real roomSpare: roomLong > 0 ? roomLong - addSpotLong - rowLaid.least : Infinity
    readonly property real iconFitAsked: {
        const groups = Array.from(row.children).filter(child => child.group && !child.takesNoRoom)
        const icons = groups.reduce((sum, child) => sum + child.wholeAlong, 0)
        // (The row gives each group whole pixels.)
        return icons > 0 && roomSpare < 0 ? Math.max(0.05, 1 - (groups.length - roomSpare) / icons) : 1
    }
    property real iconFit: 1
    // Taken a moment later: the dock's own room and the gaps in the row, which
    // it is worked out from, follow the icons' size. It grows only by what can
    // be seen (3 px along the bar) and by more than each place's rounding to
    // whole pixels can give back, so that the two never go to and fro; to as
    // large as set, where there is that much room to spare.
    onIconFitAskedChanged: Qt.callLater(root.takeIconFit)
    onRoomSpareChanged: Qt.callLater(root.takeIconFit)
    onGroupWholesChanged: Qt.callLater(root.takeIconFit)
    function takeIconFit() {
        const icons = Object.values(root.groupWholes).reduce((sum, length) => sum + length, 0)
        const longer = (root.iconFitAsked - root.iconFit) * icons
        const seen = 3 + Array.from(row.children).filter(child => child.token && !child.takesNoRoom).length
        if (!(icons > 0) || longer < -0.1 || longer > seen || (longer > 0 && root.roomSpare > seen))
            root.iconFit = root.iconFitAsked
    }
    // How much shorter than with its icons as large as they are set the row is
    // drawn: the bar goes on asking for that length.
    readonly property real iconsShort: {
        let short = 0
        for (const child of row.children)
            if (child.group && !child.takesNoRoom)
                short += Math.max(0, child.wholeAlong - child.groupLength)
        return short
    }
    // How much longer than the bar has to be what fills its free room asks for
    // (a list of tasks): a bar as long as what it holds gives it that.
    readonly property real fillsAsk: {
        let ask = 0
        for (const child of row.children)
            if (child.token && !child.takesNoRoom && !root.pieceSlots.includes(child) && child.fillsAlong)
                ask += Math.max(0, child.asksAlong - child.preferredAlong)
        return ask
    }
    // How long what fills the bar's free room is drawn, by token: each in
    // proportion to what it asks for, so flexible spacers all the same
    // length and a list of tasks beside one nearly all the room; but none
    // shorter than it needs or longer than it may be. (Left to the layout,
    // one with room kept before it would take nearly all.) Each gets whole
    // pixels with the room round it, as the layout draws.
    readonly property var fillLengths: {
        let open = []
        let rest = Math.max(0, root.vertical ? row.height - row.implicitHeight : row.width - row.implicitWidth)
        for (const child of row.children) {
            if (!child.token || child.takesNoRoom || root.pieceSlots.includes(child) || !child.fillsAlong)
                continue
            const round = child.lead + child.trail
            const least = root.wholeRoom(round + child.preferredAlong) - round
            open.push({ token: child.token, place: child.place, round: round, share: Math.max(1, child.asksAlong),
                        least: least, most: Math.max(least, Math.floor(round + child.maximumAlong) - round) })
            rest += least
        }
        open.sort((a, b) => a.place - b.place)
        const lengths = {}
        while (open.length > 0) {
            const one = rest / open.reduce((sum, fill) => sum + fill.share, 0)
            const own = fill => Math.max(fill.least, Math.min(fill.most, fill.share * one))
            const over = open.reduce((sum, fill) => sum + own(fill), 0) - rest
            // Those that cannot be so short, or else so long, keep what they
            // can be; the others share the rest anew.
            const held = Math.abs(over) < 0.01 ? []
                : open.filter(fill => over > 0 ? own(fill) > fill.share * one : own(fill) < fill.share * one)
            if (held.length === 0) {
                let from = 0
                for (const fill of open) {
                    const to = from + fill.round + own(fill)
                    lengths[fill.token] = Math.round(to) - Math.round(from) - fill.round
                    from = to
                }
                break
            }
            for (const fill of held) {
                lengths[fill.token] = own(fill)
                rest -= own(fill)
            }
            open = open.filter(fill => !held.includes(fill))
        }
        return lengths
    }
    // A spacer widget takes the bar's free room; without one it lies after
    // the last widget, as on Plasma's panels.
    readonly property bool hasSpacer: {
        for (const child of row.children)
            if (child.token && child.visible && child.fillsAlong)
                return true
        return false
    }
    readonly property Item traySlot: slotWith(["org.kde.plasma.systemtray"])
    // The first and last widgets along the row; what stands on the look's
    // start piece is out of it, and what takes no room there is no end of it.
    // (The last to be seen: that one keeps the room at the bar's end.)
    function endSlot(last) {
        let found = null
        for (const child of row.children)
            if (child.place !== undefined && !child.takesNoRoom && !(last && child.away) && !pieceSlots.includes(child)
                    && (!found || (last ? child.place > found.place : child.place < found.place)))
                found = child
        return found
    }
    readonly property Item firstSlot: endSlot(false)
    readonly property Item lastSlot: endSlot(true)
    // The widgets' text and symbols: light on a dark panel and dark on a
    // light one, as Plasma's own panels are drawn, in the desktop colour
    // scheme's own light and dark (its complementary colours, the ones
    // Plasma puts on dark panels). On one half as light as white both read as
    // well: below that the light ones do better.
    readonly property real panelLightness: dockApplet && dockApplet.barSurfaceLightness !== undefined
        ? Number(dockApplet.barSurfaceLightness) : -1
    readonly property bool panelDark: panelLightness >= 0 && panelLightness < 0.5
    Item {
        id: complementary
        Kirigami.Theme.colorSet: Kirigami.Theme.Complementary
        Kirigami.Theme.inherit: false
    }
    readonly property color lightInk: complementary.Kirigami.Theme.textColor
    readonly property color lightInkOff: complementary.Kirigami.Theme.disabledTextColor
    readonly property color darkInk: complementary.Kirigami.Theme.backgroundColor
    readonly property color darkInkOff: Qt.tint(darkInk, "#80808080")
    Kirigami.Theme.inherit: false
    Kirigami.Theme.textColor: panelDark ? lightInk : darkInk
    Kirigami.Theme.disabledTextColor: panelDark ? lightInkOff : darkInkOff
    // On glass, as its veil needs them (WidgetGlass.js).
    readonly property string glassInk: glassed ? String(dockApplet.barGlassInk || "light") : ""

    // Edit mode: a button in a widget's strip, its remove (✕) or settings.
    component EditButton: Rectangle {
        id: button
        property alias iconName: buttonIcon.source
        signal clicked()
        z: 1001
        width: 18
        height: 18
        radius: 9
        Kirigami.Icon {
            id: buttonIcon
            anchors.fill: parent
            anchors.margins: 3
            isMask: true
            color: "white"
        }
        MouseArea {
            anchors.fill: parent
            onClicked: button.clicked()
        }
    }

    implicitWidth: row.implicitWidth + (vertical ? 0 : iconsShort)
    implicitHeight: row.implicitHeight + (vertical ? iconsShort : 0)

    // The dock draws the bar's look along the whole bar and as deep as it,
    // under the widgets (declared before the row, which stacks above it; a
    // place below zero would take it out of the pointer's reach); its icons
    // stand in the groups laid out in the row.
    Item {
        id: chassis
        anchors.fill: parent
    }

    // What the pointer takes hold of a blade's hilt by, or of the ends of any
    // other look that hold the launcher and the power button, over the dock's
    // drawing and under the bar's widgets.
    Repeater {
        model: 2
        Item {
            id: hiltGrip
            required property int index
            objectName: index ? "hilt-grip-end" : "hilt-grip"
            readonly property var span: index ? root.hiltEndSpan : root.hiltSpan
            visible: root.hiltSlides && span !== null
            readonly property real from: span ? Number(span[0]) : 0
            readonly property real length: span ? Math.max(0, Number(span[1]) - from) : 0
            x: root.vertical ? 0 : from
            y: root.vertical ? from : 0
            width: root.vertical ? root.width : length
            height: root.vertical ? length : root.height
            // The arrows that say it can be slid. It takes no press, and the
            // dock under it still feels the pointer.
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.NoButton
                cursorShape: root.vertical ? Qt.SizeVerCursor : Qt.SizeHorCursor
            }
            DragHandler {
                target: null
                acceptedButtons: Qt.LeftButton
                grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.CanTakeOverFromHandlersOfDifferentType
                function point(scene) { return root.mapFromItem(null, scene.x, scene.y) }
                onActiveChanged: {
                    if (active)
                        root.takeHilt(point(centroid.scenePressPosition))
                    else if (root.slidingHilt)
                        root.letHiltGo()
                }
                onCentroidChanged: {
                    if (active && root.slidingHilt)
                        root.slideHilt(point(centroid.scenePosition))
                }
            }
        }
    }

    GridLayout {
        id: row
        anchors.fill: parent
        flow: root.vertical ? GridLayout.TopToBottom : GridLayout.LeftToRight
        rowSpacing: 0
        columnSpacing: 0

        Item {
            id: tailSpacer
            visible: !root.hasSpacer
            readonly property int inRow: root.flipped ? 1 : 9998
            Layout.column: root.vertical ? 0 : inRow
            Layout.row: root.vertical ? inRow : 0
            Layout.fillWidth: true
            Layout.fillHeight: true
        }

        // Edit mode: the place of the bar's + after its widgets, when its
        // window has no room for it outside the bar.
        Item {
            id: addSpot
            visible: root.addSpotLong > 0
            readonly property int inRow: root.flipped ? 0 : 9999
            Layout.column: root.vertical ? 0 : inRow
            Layout.row: root.vertical ? inRow : 0
            Layout.preferredWidth: root.vertical ? -1 : root.addSpotLong
            Layout.preferredHeight: root.vertical ? root.addSpotLong : -1
            Layout.fillWidth: root.vertical
            Layout.fillHeight: !root.vertical
        }
    }

    // Edit mode: + outside the bar, past its end (past its start where the
    // edge has no room after it), opens what Plasma's panels offer with
    // their Add New: a spacer or a margins separator at the bar's end
    // (Plasma's widget window lists neither), or the bar's widget window,
    // whose widgets are dragged onto the bar.
    readonly property real roomOutsideBefore: parent && parent.editRoomBefore !== undefined ? Number(parent.editRoomBefore) : 0
    readonly property real roomOutsideAfter: parent && parent.editRoomAfter !== undefined ? Number(parent.editRoomAfter) : 0
    readonly property bool addOutside: roomOutsideBefore > 0 || roomOutsideAfter > 0
    readonly property real addSpotLong: editing && !addOutside ? 32 : 0
    Rectangle {
        id: addButton
        z: 1003
        visible: root.editing
        width: 24
        height: 24
        radius: 12
        readonly property real along: root.roomOutsideAfter > 0
            ? (root.vertical ? root.height : root.width) + (root.roomOutsideAfter - width) / 2
            : root.roomOutsideBefore > 0 ? -(root.roomOutsideBefore + width) / 2
            : (root.vertical ? addSpot.y + (addSpot.height - height) / 2 : addSpot.x + (addSpot.width - width) / 2) - pieces
        // Before the launcher or the power button that stands at that end.
        readonly property real pieces: !root.flipped && root.addSpotLong > 0
            && root.pieceSlots.some((slot, k) => root.bladeHilt && root.pieceMiddle(k) > root.barLong - Number(root.widgetRoom.end || 0))
            ? Number(root.widgetRoom.end) : 0
        x: root.vertical ? (root.width - width) / 2 : along
        y: root.vertical ? along : (root.height - height) / 2
        color: Kirigami.Theme.positiveTextColor
        Kirigami.Icon {
            anchors.fill: parent
            anchors.margins: 4
            source: "list-add"
            isMask: true
            color: "white"
        }
        MouseArea {
            anchors.fill: parent
            onClicked: addMenu.status === PlasmaExtras.Menu.Open ? addMenu.close() : addMenu.openRelative()
        }
    }
    PlasmaExtras.Menu {
        id: addMenu
        visualParent: addButton
        placement: Plasmoid.location === PlasmaCore.Types.TopEdge ? PlasmaExtras.Menu.BottomPosedRightAlignedPopup
            : Plasmoid.location === PlasmaCore.Types.LeftEdge ? PlasmaExtras.Menu.RightPosedBottomAlignedPopup
            : Plasmoid.location === PlasmaCore.Types.RightEdge ? PlasmaExtras.Menu.LeftPosedBottomAlignedPopup
            : PlasmaExtras.Menu.TopPosedRightAlignedPopup
        PlasmaExtras.MenuItem {
            text: qsTr("Spacer")
            icon: "distribute-horizontal-x"
            onClicked: root.addAtEnd("org.kde.plasma.panelspacer")
        }
        PlasmaExtras.MenuItem {
            text: qsTr("Margins Separator")
            icon: "distribute-horizontal-margin"
            onClicked: root.addAtEnd("org.kde.plasma.marginsseparator")
        }
        PlasmaExtras.MenuItem {
            text: qsTr("Widgets…")
            icon: "view-group-symbolic"
            onClicked: root.toggleWidgetWindow()
        }
    }
    function addAtEnd(plugin) {
        if (Plasmoid.corona && typeof Plasmoid.corona.dropWidget === "function")
            Plasmoid.corona.dropWidget(Plasmoid, plugin, root.appletOrder.length)
    }

    // The viewer takes hold of a blade's hilt and slides it along the bar, on
    // the desktop as it is (PanelScene.holdHilt): on the hilt itself, on what
    // stands in it, and where a spacer lies over it.
    readonly property bool hiltSlides: !editing && (hiltSpan !== null || hiltEndSpan !== null) && dockApplet.barHiltSlides === true
    property bool slidingHilt: false
    property real hiltPressedAt: 0
    // Whether a press at `point` took hold of it.
    function takeHilt(point) {
        const at = root.vertical ? point.y : point.x
        const lies = span => span !== null && at >= Number(span[0]) && at <= Number(span[1])
        slidingHilt = hiltSlides && (lies(hiltSpan) || lies(hiltEndSpan))
        if (slidingHilt) {
            hiltPressedAt = at
            dockApplet.holdBarHilt(lies(hiltEndSpan))
            if (conjurer.item)
                conjurer.item.closeNow()
        }
        return slidingHilt
    }
    function slideHilt(point) {
        if (dockApplet)
            dockApplet.slideBarHilt((root.vertical ? point.y : point.x) - hiltPressedAt)
    }
    function letHiltGo() {
        slidingHilt = false
        if (dockApplet)
            dockApplet.dropBarHilt()
    }
    // The look's end pieces are the bar's application menu and the system
    // tray's button for the icons it hides (^): each stands in the middle of
    // its piece, half as large as the bar is deep, the menu with its own
    // icon, the tray's button the tray's own. On a blade's hilt the menu is
    // that piece itself, and the power widget the next (`launcherPlace`).
    readonly property real capButton: Math.round(Math.min(root.vertical ? root.width : root.height,
        Math.max(endCaps.start, endCaps.end)) / 2)
    // The tray's button is no higher than the band there, and its middle no
    // farther out than that is as high as it is elsewhere (`clearEnd`). How far
    // in from the bar's end it stands, and how much room it takes there.
    readonly property real trayCapButton: Math.min(capButton, (root.vertical ? root.width : root.height)
        - Number(widgetRoom.sideStart || 0) - Number(widgetRoom.sideEnd || 0))
    // (Its glass's round end is as wide there: a little farther in, clear of an
    // end that comes to a point.)
    readonly property real trayCapMiddle: Math.max(Number(endCaps.end || 0) / 2,
        Number(widgetRoom.clearEnd || 0) > 0 ? Number(widgetRoom.clearEnd) + (glassed
            ? Math.round(0.2 * trayCapButton + Number(dockApplet.barGlassCorner || 0) * Math.max(0, glassDeep / 2 - 0.2 * trayCapButton)) : 0) : 0)
    readonly property real trayCapRoom: !trayOnCap ? 0
        : Math.max(Number(endCaps.end), trayCapMiddle + trayCapButton / 2)
    Item {
        id: endCap
        visible: root.trayOnCap
        // Inside the look's band, which may stand beside the bar's middle and
        // come to a point at the bar's end.
        readonly property real aside: root.widgetRoom.clearEnd === undefined ? 0
            : (Number(root.widgetRoom.sideStart || 0) - Number(root.widgetRoom.sideEnd || 0)) / 2
        readonly property real along: root.drawnAt(root.barLong - root.trayCapMiddle - width / 2, width)
        width: root.trayCapButton
        height: width
        x: root.vertical ? (root.width - width) / 2 + aside : along
        y: root.vertical ? along : (root.height - height) / 2 + aside
        readonly property var ride: root.lightRide(root.vertical ? y : x, width, root.glassed)
        opacity: ride.seen
        clip: ride.tuck !== 0
        transform: Translate {
            x: root.vertical ? 0 : endCap.ride.shift + endCap.ride.tuck
            y: root.vertical ? endCap.ride.shift + endCap.ride.tuck : 0
        }
        enabled: opacity > 0
        readonly property bool drawnLight: root.glassed ? root.glassInk === "light" : root.panelDark
        Kirigami.Theme.inherit: false
        Kirigami.Theme.textColor: drawnLight ? root.lightInk : root.darkInk
        Kirigami.Theme.disabledTextColor: drawnLight ? root.lightInkOff : root.darkInkOff
        onXChanged: root.queueWidgetPlaces()
        onYChanged: root.queueWidgetPlaces()
        SymbolDresser {
            widget: root.trayExpander && root.trayExpander.parent === endCap ? root.trayExpander : null
            dress: root.symbols
            onLight: !endCap.drawnLight
            ground: root.symbolGround
        }
        // The button on it follows its size, and the tray's icons'.
        onWidthChanged: root.resizeTrayExpander()
    }
    Connections {
        target: root.trayExpander
        ignoreUnknownSignals: true
        function onIconSizeChanged() { root.resizeTrayExpander() }
        function onVisibleChanged() { root.queueWidgetPlaces() }
    }
    // Plasma turns that button's arrow round while its popup is open. In a bar
    // it always points into the screen, where the popup opens: the arrow Plasma
    // shows closed stays as it is, and the one it shows open is left out.
    readonly property var trayArrows: trayExpander
        ? Array.from(trayExpander.children).filter(child => child instanceof Kirigami.Icon) : []
    Binding {
        target: root.trayArrows.length === 2 ? root.trayArrows[0] : null
        property: "rotation"
        value: 0
    }
    Binding {
        target: root.trayArrows.length === 2 ? root.trayArrows[0] : null
        property: "opacity"
        value: 1
    }
    Binding {
        target: root.trayArrows.length === 2 ? root.trayArrows[1] : null
        property: "visible"
        value: false
    }
    // Among the tray's icons it is as large as on the panel's end.
    Binding {
        target: root.trayArrows.length === 2 ? root.trayArrows[0] : null
        property: "scale"
        value: target === null || root.trayOnCap ? 1
            : Math.min(1, (root.vertical ? root.width : root.height) / 2 / Math.max(1, target.width, target.height))
    }
    // With its popup open it has no label: Plasma's "Close popup" beside the
    // arrow looks like a button of its own. (The arrow Plasma shows open says
    // when that is; any window of the bar's, the label too, counts as open.)
    Binding {
        target: root.trayArrows.length === 2 ? root.trayExpander : null
        property: "active"
        value: !(root.trayArrows.length === 2 && root.trayArrows[1].opacity > 0)
    }
    function resizeTrayExpander() {
        if (root.trayOnCap && endCap.width > 0)
            root.seatTrayExpander()
    }
    function seat(slot) {
        const item = slot.applet
        if (!item)
            return
        item.parent = slot.startPiece && root.pieceSlots.includes(slot) ? slot.startPiece : slot
        item.anchors.fill = item.parent
    }
    // Plasma's system tray draws its button as an ExpanderArrow among its
    // icons; it is moved onto the end piece and back. The tray builds it
    // after it loads, so it is looked for a few times.
    property Item trayExpander: null
    property Item trayExpanderHome: null
    function findExpander(item) {
        for (const child of item ? item.children : []) {
            if (String(child).includes("ExpanderArrow"))
                return child
            const found = findExpander(child)
            if (found)
                return found
        }
        return null
    }
    function seatTrayExpander() {
        if (!trayExpander)
            return
        const onCap = root.trayApplet !== null && root.trayOnCap
        trayExpander.anchors.centerIn = undefined
        trayExpander.anchors.horizontalCenterOffset = 0
        trayExpander.anchors.verticalCenterOffset = 0
        trayExpander.parent = onCap ? endCap : trayExpanderHome
        if (onCap) {
            // As large as the tray's own icons, in the middle of the end.
            const size = Math.min(endCap.width, Number(trayExpander.iconSize || endCap.width))
            trayExpander.width = size
            trayExpander.height = size
            trayExpander.anchors.centerIn = endCap
            trayExpander.anchors.horizontalCenterOffset = Qt.binding(() => endCap && !root.vertical ? -endCap.ride.tuck : 0)
            trayExpander.anchors.verticalCenterOffset = Qt.binding(() => endCap && root.vertical ? -endCap.ride.tuck : 0)
        }
        root.queueWidgetPlaces()
    }
    readonly property Item trayApplet: traySlot ? traySlot.applet : null
    // Whether the bar has its end free for that button; where the power button
    // or the launcher has it, it stays among the tray's icons.
    // (Nor does it leave the one bubble round all.)
    readonly property bool trayOnCap: trayApplet !== null && endCaps.end > 0 && glass !== "one"
    onTrayOnCapChanged: seatTrayExpander()
    onTrayAppletChanged: {
        if (trayExpander && trayApplet === null) {
            seatTrayExpander()
            trayExpander = null
        }
        trayPopup = null
        expanderSearch.tries = 0
        expanderSearch.running = trayApplet !== null && (trayExpander === null || trayPopup === null)
    }
    // The system tray opens its icons' popups and its hidden icons in one
    // window of its own, not through the bar's widget container. While the
    // bar's window reaches past the bar (its dock's stands or holograms hang
    // there), Plasma would open it past all the window takes the pointer in,
    // beyond what hangs past the bar; it is then placed against the bar
    // itself, as the bar's other widgets' popups are (CompactApplet.qml).
    property var trayPopup: null
    function findTrayPopup(item, depth) {
        if (!item || depth > 4)
            return null
        for (const child of item.data || []) {
            if (child && child.objectName === "popupWindow" && child.visualParent !== undefined)
                return child
        }
        for (const child of item.children || []) {
            const found = findTrayPopup(child, depth + 1)
            if (found)
                return found
        }
        return null
    }
    Item {
        id: trayAnchor
        visible: false
        readonly property Item along: root.trayApplet
        x: root.vertical || !along ? 0 : along.Kirigami.ScenePosition.x - root.Kirigami.ScenePosition.x
        y: !root.vertical || !along ? 0 : along.Kirigami.ScenePosition.y - root.Kirigami.ScenePosition.y
        width: root.vertical ? root.width : (along ? along.width : 0)
        height: root.vertical ? (along ? along.height : 0) : root.height
    }
    Binding {
        target: root.trayPopup
        property: "floating"
        value: true
        when: root.trayPopup !== null && root.wantedReach > 0
        restoreMode: Binding.RestoreBindingOrValue
    }
    Binding {
        target: root.trayPopup
        property: "visualParent"
        value: trayAnchor
        when: root.trayPopup !== null && root.wantedReach > 0
        restoreMode: Binding.RestoreBindingOrValue
    }
    Timer {
        id: expanderSearch
        property int tries: 0
        interval: 500
        repeat: true
        onTriggered: {
            if (!root.trayPopup)
                root.trayPopup = root.findTrayPopup(root.trayApplet, 0)
            const found = root.trayExpander ? null : root.findExpander(root.trayApplet)
            if (found) {
                root.trayExpander = found
                root.trayExpanderHome = found.parent
                root.seatTrayExpander()
            }
            if (root.trayExpander && root.trayPopup) {
                running = false
            } else if (++tries >= 10) {
                running = false
                if (!root.trayExpander)
                    console.warn("Arch Dock bar: the system tray's button for its hidden icons was not found")
                if (!root.trayPopup)
                    console.warn("Arch Dock bar: the system tray's popup was not found")
            }
        }
    }

    // A widget's place in the bar: as long along the bar as the widget asks,
    // and as thick across it as the panel's inside whatever the widget's own
    // minimum there, as a Plasma panel holds its widgets. A group of the
    // dock's icons has a place of its own the same way.
    Component {
        id: appletSlot

        Item {
            id: slot

            property var plasmaApplet: null
            property Item applet: null
            // (Not what stands on the hilt itself: its place in the row is an
            // empty one.)
            readonly property var ride: root.pieceSlots.includes(slot) ? root.stillRide
                : root.lightRide(root.vertical ? y : x, root.vertical ? height : width, glassed)
            opacity: ride.seen
            // What of it is in a hilt already is cut off: the place moves on so
            // far, and the widget in it back.
            clip: ride.tuck !== 0
            Binding {
                target: slot.applet
                property: root.vertical ? "anchors.topMargin" : "anchors.leftMargin"
                value: -slot.ride.tuck
                when: slot.applet !== null
            }
            Binding {
                target: slot.applet
                property: root.vertical ? "anchors.bottomMargin" : "anchors.rightMargin"
                value: slot.ride.tuck + slot.partRoom
                when: slot.applet !== null
            }
            // The tray's groups of icons stand apart on their bubbles.
            readonly property real partRoom: root.traySlot === slot ? root.trayPartRoom : 0
            // Where the light is not yet, nothing is there to click: the
            // click goes to the dock under it.
            enabled: ride.seen > 0
            // A group of the dock's icons: the dock draws them in this place
            // along the bar; the place itself shows nothing.
            property string groupId: ""
            readonly property bool group: groupId.length > 0
            readonly property real groupLength: group ? Number(root.groupLengths[groupId] || 0) : 0
            property bool dying: false
            // A group with no icons, and a place about to go, take no room.
            readonly property bool takesNoRoom: dying || (group && !(groupLength > 0))
            // A widget that asks to be hidden keeps its place in the row and
            // the free room before it, and is 0 long there: what stands round
            // it moves by its length only, and the bar keeps its depth.
            readonly property bool away: root.asksToHide(plasmaApplet)
            // Over a blade's hilt, dark metal (in a bar with no free room for it
            // anywhere), a widget is drawn light.
            readonly property bool onHilt: !group && root.hiltSpan !== null && !(root.launcherPlace && root.launcherPlace.plain)
                && (root.vertical ? y + height / 2 : x + width / 2) > Number(root.hiltSpan[0])
                && (root.vertical ? y + height / 2 : x + width / 2) < Number(root.hiltSpan[1])
            // On a bubble of glass, as that has it.
            readonly property bool standsInLook: plasmaApplet !== null && !iconDrawnByDock && !asksToFill
                && !root.glasslessPlugins.includes(String(plasmaApplet.pluginName)) && !root.pieceSlots.includes(slot)
            readonly property bool glassed: root.glassed && standsInLook && !away
            onGlassedChanged: root.queueWidgetPlaces()
            readonly property bool drawnLight: glassed ? root.glassInk === "light" : onHilt || root.panelDark
            // Its letters and symbols in the style chosen for them.
            SymbolDresser {
                widget: slot.plasmaApplet !== null && !slot.iconDrawnByDock && !root.pieceSlots.includes(slot)
                    && !root.glasslessPlugins.includes(String(slot.plasmaApplet.pluginName))
                    && !root.appIconPlugins.includes(String(slot.plasmaApplet.pluginName)) ? slot.folded ? foldedButton : slot.applet : null
                dress: root.symbols
                onLight: !slot.drawnLight
                ground: slot.onHilt && !slot.glassed ? null : root.symbolGround
            }
            Kirigami.Theme.inherit: false
            Kirigami.Theme.textColor: drawnLight ? root.lightInk : root.darkInk
            Kirigami.Theme.disabledTextColor: drawnLight ? root.lightInkOff : root.darkInkOff
            // What the bar's arrangement names it by.
            readonly property string token: group ? "group:" + groupId : plasmaApplet ? String(plasmaApplet.id) : ""
            // An icon widget's icon is drawn by the dock (`widgetPlaces`); the
            // widget itself stays here, unseen, taking its clicks and its menu.
            readonly property bool iconDrawnByDock: plasmaApplet !== null && applet !== null
                && root.iconWidgetPlugins.includes(String(plasmaApplet.pluginName))
                && root.dockApplet !== null && root.dockApplet.barDrawsWidgetIcons === true
            // The power widget and the user switcher: on a blade's hilt their
            // one button is drawn as a part of that, the widget unseen.
            readonly property bool sessionWidget: plasmaApplet !== null
                && root.sessionPlugins.includes(String(plasmaApplet.pluginName))
            readonly property var session: sessionButtons.item
            readonly property string hiltIcon: session ? session.hiltIcon : ""
            // In the row the power widget is one button too, as long
            // along the bar as the bar is deep, up to a large icon's size. What
            // comes out of it is drawn as the dock says (PanelScene.barRowLook).
            readonly property bool folded: session !== null && session.folds && !root.pieceSlots.includes(slot)
            // On glass its bubble is as long as it is deep.
            readonly property real foldedSize: Math.min(across, Kirigami.Units.iconSizes.large)
            readonly property real foldedAlong: glassed ? Math.max(foldedSize / 2, root.glassDeep - 2 * root.glassRoom) : foldedSize
            // Those that come out of it on glass are as large as its own bubble.
            readonly property var foldedLook: Object.assign({}, root.rowLook, root.rowLook.glass
                ? { halfWidth: root.glassDeep / 2, size: root.glassDeep } : { halfWidth: foldedSize * 0.4, size: foldedSize * 0.8 })
            onHiltIconChanged: root.queueWidgetPlaces()
            // The colours chosen for the buttons drawn for it on the panel, by
            // name, and those of the one that stands there.
            readonly property bool drawnAsPiece: plasmaApplet !== null && (sessionWidget || root.isLauncher(slot))
            property var ownColours: ({})
            onDrawnAsPieceChanged: {
                readColours()
                if (drawnAsPiece && !Array.from(plasmaApplet.contextualActions).includes(buttonSettingsAction))
                    plasmaApplet.contextualActions.push(buttonSettingsAction)
            }
            function readColours() {
                ownColours = drawnAsPiece && typeof Plasmoid.corona.buttonColours === "function"
                    ? Plasmoid.corona.buttonColours(plasmaApplet) : ({})
            }
            function colourButton(key, colour, symbolColour) {
                Plasmoid.corona.setButtonColours(plasmaApplet, key, colour, symbolColour)
                readColours()
            }
            readonly property string pieceKey: !session ? "launcher" : session.folds ? "open"
                : session.buttons.length ? String(session.buttons[0].key) : "open"
            readonly property string pieceColour: String((ownColours[pieceKey] || ({})).button || "")
            readonly property string pieceSymbolColour: String((ownColours[pieceKey] || ({})).symbol || "")
            // The icon of one of them: the application menu's is a setting of
            // its widget's own.
            readonly property var launcherSettings: drawnAsPiece && !sessionWidget ? plasmaApplet.configuration : null
            readonly property string launcherIcon: launcherSettings ? String(launcherSettings.iconDefault || "start-here-kde-symbolic") : ""
            readonly property bool ownLauncherIcon: Boolean(launcherSettings) && (launcherSettings.useCustomButtonImage === true
                || String(launcherSettings.icon || launcherIcon) !== launcherIcon)
            function setLauncherIcon(icon) {
                launcherSettings.icon = icon
                if (launcherSettings.useCustomButtonImage !== undefined)
                    launcherSettings.useCustomButtonImage = false
                launcherSettings.writeConfig()
            }
            function chooseIcon(key) {
                if (session)
                    session.chooseIcon(key)
                else
                    launcherChooser.choose()
            }
            function dropIcon(key) {
                if (session)
                    session.setIcon(key, "")
                else
                    setLauncherIcon(launcherIcon)
            }
            Loader {
                id: launcherChooser
                function choose() {
                    // A new one each time: it says nothing of the icon it said last.
                    active = false
                    active = true
                    item.open()
                }
                active: false
                source: "IconChooser.qml"
                Connections {
                    target: launcherChooser.item
                    function onChosen(icon) { slot.setLauncherIcon(icon) }
                }
            }
            onPieceColourChanged: root.queueWidgetPlaces()
            onPieceSymbolColourChanged: root.queueWidgetPlaces()
            PlasmaCore.Action {
                id: buttonSettingsAction
                text: qsTr("Colours, Order and Movement of the Buttons…")
                icon.name: "color-management"
                visible: root.bladeHilt && root.pieceSlots.includes(slot)
                onTriggered: root.showButtonSettings()
            }
            Loader {
                id: sessionButtons
                active: slot.sessionWidget && slot.applet !== null
                sourceComponent: SessionButtons {
                    plasmaApplet: slot.plasmaApplet
                    applet: slot.applet
                    corona: Plasmoid.corona
                    onHilt: root.bladeHilt && root.pieceSlots.includes(slot)
                    still: !root.editing && !root.slidingHilt
                    handle: onHilt ? slot.startPiece : slot
                    edge: Plasmoid.location
                    look: !onHilt ? slot.foldedLook : root.launcherPlace ? root.launcherPlace.look : null
                    piece: Math.max(0, root.pieceSlots.indexOf(slot))
                    colours: slot.ownColours
                    motion: root.buttonMotion
                    onSettingsWanted: root.showButtonSettings()
                }
            }
            Binding {
                when: slot.applet !== null
                target: slot.applet
                property: "opacity"
                // Nor is the full block a spacer draws in edit mode: it would
                // hide a hilt under it. The bar marks the spacer itself.
                value: slot.iconDrawnByDock || slot.folded || (slot.sessionWidget && root.pieceSlots.includes(slot))
                    || (slot.spacer && root.editing) ? 0 : 1
                restoreMode: Binding.RestoreBindingOrValue
            }
            PlasmaCore.ToolTipArea {
                id: foldedButton
                objectName: "folded-button"
                z: 1
                anchors.fill: parent
                visible: slot.folded
                active: visible && !slot.session.open
                mainText: slot.session ? slot.session.title : ""
                location: Plasmoid.location
                Accessible.role: Accessible.Button
                Accessible.name: mainText
                Accessible.onPressAction: slot.session.toggle()
                Kirigami.Icon {
                    anchors.centerIn: parent
                    // (As large as the tray's own arrow.)
                    width: Math.round(slot.foldedSize * 0.7)
                    height: width
                    source: slot.hiltIcon
                    active: foldedArea.containsMouse
                    color: Kirigami.Theme.textColor
                }
                MouseArea {
                    id: foldedArea
                    anchors.fill: parent
                    // (Its whole bubble.)
                    anchors.margins: slot.glassed ? -root.glassRoom : 0
                    enabled: !root.editing
                    hoverEnabled: true
                    // (Drawn before it is pressed.)
                    onEntered: slot.session.prepare()
                    onClicked: slot.session.toggle()
                }
            }
            // Where it stands on the look's start piece (`pieceSlots`), over the
            // row.
            readonly property Item startPiece: pieceLoader.item
            Loader {
                id: pieceLoader
                parent: root
                // A button of one piece of a hilt lies over the next one.
                // The first is what is pressed of those behind a wand's light.
                z: root.movingSlot === slot ? 10 : root.editing || root.conjures ? 3 - root.pieceSlots.indexOf(slot) : 0
                active: slot.sessionWidget || root.isLauncher(slot)
                sourceComponent: Item {
                    id: piece
                    readonly property int index: root.pieceSlots.indexOf(slot)
                    readonly property alias hovered: pieceHover.hovered
                    readonly property alias pressed: piecePress.active
                    visible: index >= 0
                    readonly property real along: Math.max(0, root.bladeHilt ? root.pieceMiddle(index) - width / 2
                        : root.drawnAt((root.endCaps.start - width) / 2, width))
                    width: root.wandParts ? root.wandButton
                        : root.bladeHilt ? Math.round(root.pieceSize(index)) : root.capButton
                    height: width
                    // (A look may have it a little off the bar's middle.)
                    readonly property real across: root.bladeHilt ? Number(root.launcherPlace.across || 0) : 0
                    x: root.vertical ? (root.width - width) / 2 + across : along
                    y: root.vertical ? along : (root.height - height) / 2 + across
                    // Gone with a closed bar like every widget; on a
                    // blade's hilt, which stays, it stays, and is held
                    // all the while that is slid.
                    opacity: root.bladeHilt && (!root.launcherPlace.handle || root.slidingHilt) ? 1 : root.lightRide(root.vertical ? y : x, width, false).seen
                    enabled: opacity > 0
                    transform: Translate {
                        x: root.vertical ? 0 : slot.drawnShift
                        y: root.vertical ? slot.drawnShift : 0
                    }
                    HoverHandler {
                        id: pieceHover
                        onHoveredChanged: root.queueWidgetPlaces()
                    }
                    // Only watched: the press is the button's own.
                    PointHandler {
                        id: piecePress
                        acceptedButtons: Qt.LeftButton
                    }
                    onXChanged: root.queueWidgetPlaces()
                    onYChanged: root.queueWidgetPlaces()
                    onWidthChanged: root.queueWidgetPlaces()
                    onHeightChanged: root.queueWidgetPlaces()
                    // Out of edit mode the menu is dragged like any widget
                    // too, its click staying its own. On a blade's hilt it is
                    // a part of that, and slides it.
                    DragHandler {
                        target: null
                        enabled: !root.editing
                        acceptedButtons: Qt.LeftButton
                        grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.CanTakeOverFromHandlersOfDifferentType
                        function point(scene) { return root.mapFromItem(null, scene.x, scene.y) }
                        onActiveChanged: {
                            if (active && root.takeHilt(point(centroid.scenePressPosition)))
                                return
                            if (active)
                                root.beginMove(slot, point(centroid.scenePressPosition))
                            else if (root.slidingHilt)
                                root.letHiltGo()
                            else
                                root.endMove(slot, point(centroid.scenePosition))
                        }
                        onCentroidChanged: {
                            if (active && root.slidingHilt)
                                root.slideHilt(point(centroid.scenePosition))
                            else if (active)
                                root.dragMove(slot, point(centroid.scenePosition))
                        }
                    }
                    // The power widget's one button on a blade's hilt, which
                    // its others come out of (SessionButtons).
                    PlasmaCore.ToolTipArea {
                        id: hiltButton
                        readonly property var session: slot.session
                        anchors.fill: parent
                        z: 1
                        visible: session !== null && session.folds
                        active: visible && !session.open
                        mainText: session ? session.title : ""
                        location: Plasmoid.location
                        readonly property bool pointed: pieceHover.hovered
                        onPointedChanged: if (pointed && visible) session.prepare()
                        Accessible.role: Accessible.Button
                        Accessible.name: mainText
                        Accessible.onPressAction: session.toggle()
                        // (A TapHandler misses the first click after a
                        // right-click's menu.)
                        MouseArea {
                            anchors.fill: parent
                            enabled: !root.editing
                            onClicked: hiltButton.session.toggle()
                        }
                    }
                    // A wand's light, which it makes them all by.
                    PlasmaCore.ToolTipArea {
                        anchors.fill: parent
                        z: 2
                        visible: root.conjures && piece.index === 0
                        active: visible && !(conjurer.item && conjurer.item.open)
                        mainText: root.conjuredButtons.map(button => button.title).join(", ")
                        subText: qsTr("Click the light to bring them out")
                        location: Plasmoid.location
                        // Drawn before it is pressed.
                        readonly property bool pointed: pieceHover.hovered
                        onPointedChanged: if (pointed && visible) conjurer.active = true
                        Accessible.role: Accessible.Button
                        Accessible.name: mainText
                        Accessible.onPressAction: root.toggleConjured()
                        MouseArea {
                            anchors.fill: parent
                            onClicked: root.toggleConjured()
                        }
                    }
                    // While the bar is edited each of those is seen, a dark orb
                    // as the light makes them.
                    Rectangle {
                        anchors.fill: parent
                        visible: root.wandParts
                        radius: width / 2
                        color: "#1c1730"
                        border.color: "#ffe6a8"
                        Kirigami.Icon {
                            anchors.centerIn: parent
                            width: Math.round(parent.width * 0.6)
                            height: width
                            source: slot.session ? slot.hiltIcon : slot.plasmaApplet ? slot.plasmaApplet.icon : ""
                            // (A picture of the viewer's own as it is.)
                            isMask: !/^(\/|file:)/.test(String(source))
                            color: "#fffdf2"
                        }
                    }
                    // Edit mode: the menu is dragged along the bar like any
                    // widget, and the pieces of a hilt to each other's places.
                    MouseArea {
                        anchors.fill: parent
                        z: 1000
                        enabled: root.editing
                        acceptedButtons: Qt.LeftButton
                        cursorShape: enabled ? Qt.SizeAllCursor : Qt.ArrowCursor
                        onPressed: function(mouse) { root.beginMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                        onPositionChanged: function(mouse) { root.dragMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                        onReleased: function(mouse) { root.endMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                        onCanceled: root.cancelMove()
                    }
                    // Its settings and remove buttons then, right after it:
                    // past the panel's end piece, or between two round pieces
                    // of a hilt; right before one at the bar's end.
                    readonly property real strip: {
                        const at = root.nearEnd(piece), after = at + 1.05 * width - 9
                        return root.drawnAt(!root.bladeHilt ? root.endCaps.start + 2
                            : after + 18 > root.barLong ? at - 0.05 * width - 9 : after, 18) - (root.vertical ? y : x)
                    }
                    EditButton {
                        visible: root.editing && slot.settingsAction !== null && slot.settingsAction.enabled
                        x: root.vertical ? piece.width / 2 + 2 : piece.strip
                        y: root.vertical ? piece.strip : piece.height / 2 + 2
                        color: Kirigami.Theme.highlightColor
                        iconName: "configure"
                        onClicked: slot.settingsAction.trigger()
                    }
                    EditButton {
                        visible: root.editing
                        x: root.vertical ? piece.width / 2 - 20 : piece.strip
                        y: root.vertical ? piece.strip : piece.height / 2 - 20
                        color: Kirigami.Theme.negativeTextColor
                        iconName: "window-close"
                        onClicked: root.removeSlot(slot)
                    }
                }
            }
            readonly property bool hovered: slotHover.hovered
            // A group's place stands over the icons the dock draws under it,
            // and an item that feels the pointer keeps it from what lies
            // under it: the icons would not be pointed at.
            HoverHandler { id: slotHover; enabled: !slot.group }
            onHoveredChanged: root.queueWidgetPlaces()
            onXChanged: root.queueWidgetPlaces()
            onYChanged: root.queueWidgetPlaces()
            onWidthChanged: root.queueWidgetPlaces()
            onHeightChanged: root.queueWidgetPlaces()
            onDragShiftChanged: root.queueWidgetPlaces()
            Connections {
                target: slot.plasmaApplet
                ignoreUnknownSignals: true
                function onIconChanged() { root.queueWidgetPlaces() }
                function onTitleChanged() { root.queueWidgetPlaces() }
            }
            Connections {
                target: slot.applet
                ignoreUnknownSignals: true
                function onExpandedChanged() { root.queueWidgetPlaces() }
            }
            Component.onCompleted: root.queueWidgetPlaces()
            Component.onDestruction: root.queueWidgetPlaces()
            z: root.movingSlot === slot || spacerAsked >= 0 ? 10 : 0
            // Edit mode: a widget is dragged along the bar, following the
            // pointer as on Plasma's panels, and stands where it is let go;
            // its own menu (the right button) stays.
            property real dragShift: 0
            readonly property real drawnShift: root.flipped ? -dragShift : dragShift
            transform: Translate {
                x: root.vertical ? 0 : slot.drawnShift + slot.ride.shift + slot.ride.tuck
                y: root.vertical ? slot.drawnShift + slot.ride.shift + slot.ride.tuck : 0
            }
            // Where a button of its strip, 18 pixels long, stands: after it.
            function strip(own) { return root.flipped ? -20 : own + 2 }
            MouseArea {
                anchors.fill: parent
                z: 1000
                enabled: root.editing && !slot.group
                acceptedButtons: Qt.LeftButton
                cursorShape: enabled ? Qt.SizeAllCursor : Qt.ArrowCursor
                onPressed: function(mouse) { root.beginMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                onPositionChanged: function(mouse) { root.dragMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                onReleased: function(mouse) { root.endMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                onCanceled: root.cancelMove()
            }
            // Out of edit mode a widget is dragged to a new place too: a
            // click stays the widget's own, and once the pointer moves the
            // bar takes the drag over from it. A spacer shows nothing to
            // drag: a hilt lying under it is what is slid there.
            DragHandler {
                target: null
                enabled: !root.editing && !slot.group
                acceptedButtons: Qt.LeftButton
                grabPermissions: PointerHandler.CanTakeOverFromItems | PointerHandler.CanTakeOverFromHandlersOfDifferentType
                function point(scene) { return root.mapFromItem(null, scene.x, scene.y) }
                onActiveChanged: {
                    if (active && slot.spacer && root.takeHilt(point(centroid.scenePressPosition)))
                        return
                    if (active && slot === root.traySlot && root.takeTraySymbol(slot, point(centroid.scenePressPosition)))
                        return
                    if (active)
                        root.beginMove(slot, point(centroid.scenePressPosition))
                    else if (root.slidingHilt)
                        root.letHiltGo()
                    else if (root.trayDrag)
                        root.letTraySymbolGo()
                    else
                        root.endMove(slot, point(centroid.scenePosition))
                }
                onCentroidChanged: {
                    if (active && root.slidingHilt)
                        root.slideHilt(point(centroid.scenePosition))
                    else if (active && root.trayDrag) {
                        if (!root.dragTraySymbol(point(centroid.scenePosition)))
                            root.beginMove(slot, point(centroid.scenePressPosition))
                    } else if (active)
                        root.dragMove(slot, point(centroid.scenePosition))
                }
            }
            // Edit mode: a group of icons is dragged along the bar by the grip
            // in its strip, its icons keeping the pointer for themselves.
            Rectangle {
                z: 1001
                visible: root.editing && slot.group
                width: 18
                height: 18
                radius: 9
                x: root.vertical ? parent.width / 2 - 9 : slot.strip(parent.width)
                y: root.vertical ? slot.strip(parent.height) : parent.height / 2 - 9
                color: Kirigami.Theme.highlightColor
                Kirigami.Icon {
                    anchors.fill: parent
                    anchors.margins: 3
                    source: "transform-move"
                    isMask: true
                    color: "white"
                }
                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.SizeAllCursor
                    onPressed: function(mouse) { root.beginMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                    onPositionChanged: function(mouse) { root.dragMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                    onReleased: function(mouse) { root.endMove(slot, mapToItem(root, mouse.x, mouse.y)) }
                    onCanceled: root.cancelMove()
                }
            }
            // Edit mode: a spacer shows where it is, and its end is dragged to
            // give it its own size (it then stops filling the bar), as on
            // Plasma's own panels.
            readonly property bool spacer: plasmaApplet !== null && root.spacerPlugins.includes(String(plasmaApplet.pluginName))
            // (Shown while it is dragged and set when it is let go: a bar as long
            // as what it holds would move away under the pointer meanwhile.)
            property real spacerAsked: -1
            readonly property real spacerPast: spacerAsked < 0 ? 0 : spacerAsked - (root.vertical ? height : width)
            Rectangle {
                x: !root.vertical && root.flipped ? -slot.spacerPast : 0
                y: root.vertical && root.flipped ? -slot.spacerPast : 0
                width: parent.width + (root.vertical ? 0 : slot.spacerPast)
                height: parent.height + (root.vertical ? slot.spacerPast : 0)
                z: 999
                visible: root.editing && slot.spacer
                color: Qt.alpha(Kirigami.Theme.highlightColor, 0.25)
                border.color: Kirigami.Theme.highlightColor
                border.width: 1
                radius: 3
            }
            MouseArea {
                z: 1002
                visible: root.editing && slot.spacer
                width: root.vertical ? parent.width : 10
                height: root.vertical ? 10 : parent.height
                x: root.vertical ? 0 : root.flipped ? -slot.spacerPast : parent.width - width + slot.spacerPast
                y: !root.vertical ? 0 : root.flipped ? -slot.spacerPast : parent.height - height + slot.spacerPast
                cursorShape: root.vertical ? Qt.SizeVerCursor : Qt.SizeHorCursor
                property real startAlong: 0
                property real startLength: 0
                onPressed: function(mouse) {
                    startAlong = root.along(mapToItem(root, mouse.x, mouse.y))
                    startLength = root.vertical ? slot.height : slot.width
                }
                onPositionChanged: function(mouse) {
                    slot.spacerAsked = Math.max(4, Math.round(startLength + root.along(mapToItem(root, mouse.x, mouse.y)) - startAlong))
                }
                onCanceled: slot.spacerAsked = -1
                onReleased: {
                    const settings = slot.plasmaApplet.configuration, length = slot.spacerAsked
                    slot.spacerAsked = -1
                    if (length < 0)
                        return
                    if (slot.plasmaApplet.pluginName === "org.kde.latte.spacer") {
                        settings.lengthType = 0 // in pixels
                        settings.lengthPixels = length
                    } else {
                        settings.expanding = false
                        settings.length = length
                    }
                }
                Rectangle {
                    anchors.centerIn: parent
                    width: root.vertical ? parent.width * 0.6 : 4
                    height: root.vertical ? 4 : parent.height * 0.6
                    radius: 2
                    color: Kirigami.Theme.highlightColor
                }
            }
            // Edit mode: opens the widget's own settings (a clock's format,
            // a launcher's icon), as its menu would.
            readonly property QtObject settingsAction: plasmaApplet ? plasmaApplet.internalAction("configure") : null
            // In the widget's strip, below its remove button (beside it on a
            // side bar).
            EditButton {
                visible: root.editing && !slot.group && slot.settingsAction !== null && slot.settingsAction.enabled
                x: root.vertical ? parent.width / 2 + 2 : slot.strip(parent.width)
                y: root.vertical ? slot.strip(parent.height) : parent.height / 2 + 2
                color: Kirigami.Theme.highlightColor
                iconName: "configure"
                onClicked: slot.settingsAction.trigger()
            }
            // Edit mode: takes the widget out of the bar. In the widget's
            // strip, above its settings button (before it on a side bar).
            EditButton {
                visible: root.editing && !slot.group
                x: root.vertical ? parent.width / 2 - 20 : slot.strip(parent.width)
                y: root.vertical ? slot.strip(parent.height) : parent.height / 2 - 20
                color: Kirigami.Theme.negativeTextColor
                iconName: "window-close"
                onClicked: root.removeSlot(slot)
            }
            // Its place along the bar: where the bar's arrangement puts it,
            // else after everything the arrangement names, in the order
            // they came.
            property int arrival: 0
            readonly property int place: {
                const index = root.sequence.indexOf(slot.token)
                return index >= 0 ? index : root.sequence.length + arrival
            }
            readonly property int inRow: root.flipped ? 9997 - place : place + 2
            Layout.column: root.vertical ? 0 : inRow
            Layout.row: root.vertical ? inRow : 0
            // What stands on the look's start piece is out of the row, and so
            // is a group with no icons.
            visible: !takesNoRoom && !root.pieceSlots.includes(slot)
            onVisibleChanged: {
                root.seat(slot)
                root.queueWidgetPlaces()
            }
            // Something stands before it: a widget or group, or the menu on
            // the look's start.
            readonly property bool widgetBefore: root.firstSlot !== slot || root.launcherAtStart
            // Inside the panel the dock draws: clear of its ends (a group of
            // icons too: its place is as long as its icons, with no padding
            // of the dock's own), and a widget clear of its sides.
            readonly property var room: root.widgetRoom
            readonly property real roomAfter: root.roomAfter(slot, root.lastSlot === slot)
            readonly property real roomSideStart: group ? 0 : Number(room.sideStart || 0) + (glassed ? root.glassSide : 0)
            readonly property real roomSideEnd: group ? 0 : Number(room.sideEnd || 0) + (glassed ? root.glassSide : 0)
            // Edit mode: a strip beside each widget (after it along the
            // bar) holds its buttons, so they never cover the widget.
            readonly property real editRoom: root.editStrip
            // Before it, and for a spacer that fills the length it needs to
            // reach past a hilt.
            readonly property var needs: root.rowRoom[token] || null
            readonly property real lead: needs ? needs.lead : 0
            readonly property real pastHilt: needs ? needs.pastHilt : 0
            readonly property real trail: editRoom + roomAfter
            readonly property real marginStart: root.flipped ? trail : lead
            readonly property real marginEnd: root.flipped ? lead : trail
            Layout.leftMargin: root.vertical ? roomSideStart : marginStart
            Layout.rightMargin: root.vertical ? roomSideEnd : marginEnd
            Layout.topMargin: root.vertical ? marginStart : roomSideStart
            Layout.bottomMargin: root.vertical ? marginEnd : roomSideEnd
            readonly property var hints: applet ? applet.Layout : null
            // As on Plasma's panels, a widget that asks for no length of its
            // own has at least a square of the bar's depth: a launcher sizes
            // itself from the room its icon has, and given none it would
            // never show, whatever icon it is set to.
            readonly property real across: Math.max(0, (root.vertical ? row.width : row.height) - roomSideStart - roomSideEnd)
            readonly property real minimumAlong: {
                if (group)
                    return groupLength
                if (!hints || away)
                    return 0
                if (folded)
                    return foldedAlong
                const minimum = root.vertical ? hints.minimumHeight : hints.minimumWidth
                return fillsAlong ? preferredAlong : (minimum > 0 ? minimum : across) + partRoom
            }
            readonly property real preferredAlong: Math.max(ownAlong, pastHilt)
            // The same with the icons as large as they are set.
            readonly property real wholeAlong: group ? Number(root.groupWholes[groupId] || 0) : ownAlong
            // The length it asks for by itself.
            readonly property real ownAlong: {
                if (group)
                    return groupLength
                if (!hints || away)
                    return 0
                if (folded)
                    return foldedAlong
                const preferred = root.vertical ? hints.preferredHeight : hints.preferredWidth
                const own = root.vertical ? applet.implicitHeight : applet.implicitWidth
                const minimum = root.vertical ? hints.minimumHeight : hints.minimumWidth
                // A widget that fills (a flexible spacer) takes the room the
                // bar has, as on Plasma's panels: it never makes the bar longer.
                if (fillsAlong)
                    return Math.max(0, minimum)
                return Math.max(minimumAlong, (preferred > 0 ? preferred : own) + partRoom)
            }
            // What it asks for where there is room: a widget that fills has a
            // length it would like beside the least it needs, but a spacer.
            readonly property real asksAlong: {
                const asked = !fillsAlong || spacer || folded ? 0
                    : root.vertical ? hints.preferredHeight : hints.preferredWidth
                return asked > 0 ? Math.max(ownAlong, Math.min(maximumAlong, asked + partRoom)) : ownAlong
            }
            readonly property real maximumAlong: group ? groupLength : away ? 0 : !hints ? Infinity : folded ? foldedAlong
                : (root.vertical ? hints.maximumHeight : hints.maximumWidth) + partRoom
            readonly property bool asksToFill: !group && hints !== null
                && (root.vertical ? hints.fillHeight : hints.fillWidth)
            readonly property bool fillsAlong: asksToFill && !away
            readonly property bool filler: spacer && fillsAlong
            readonly property real longest: !fillsAlong ? maximumAlong
                : Math.max(preferredAlong, Number(root.fillLengths[token] || 0))

            Layout.minimumWidth: root.vertical ? 0 : minimumAlong
            Layout.preferredWidth: root.vertical ? -1 : preferredAlong
            Layout.maximumWidth: root.vertical ? Infinity : longest
            Layout.fillWidth: root.vertical || fillsAlong
            Layout.minimumHeight: root.vertical ? minimumAlong : 0
            Layout.preferredHeight: root.vertical ? preferredAlong : -1
            Layout.maximumHeight: root.vertical ? longest : Infinity
            Layout.fillHeight: !root.vertical || fillsAlong
        }
    }

    function slotOf(applet) {
        for (const child of row.children)
            if (child.plasmaApplet === applet)
                return child
        return null
    }

    // One place in the row for each of the dock's groups of icons.
    function syncGroups() {
        for (const child of row.children)
            if (child.group && !child.dying && !root.groupIds.includes(child.groupId)) {
                child.dying = true
                child.destroy()
            }
        for (const id of root.groupIds) {
            let found = false
            for (const child of row.children)
                if (child.group && !child.dying && child.groupId === id)
                    found = true
            if (!found)
                appletSlot.createObject(row, { groupId: id, arrival: root.arrivals++ })
        }
    }

    // Plasma opens the menu of the first widget it finds under the pointer
    // (ContainmentItem::mousePressEvent), and the dock, made first, lies under
    // the whole bar: it is not there where another widget stands, in the row or
    // as a button on the panel. (Where a blade's light has not reached one yet,
    // nothing but the dock is.)
    QtObject {
        id: dockMask
        function contains(point: point): bool {
            for (const child of row.children) {
                const stands = root.pieceSlots.includes(child) && child.startPiece ? child.startPiece : child
                const item = stands.enabled ? child.applet : null
                if (item && item.visible && item.contains(item.mapFromItem(chassis, point.x, point.y)))
                    return false
            }
            return chassis.contains(point)
        }
    }

    // As on Plasma's panels: a widget may ask to be hidden (a global menu beside
    // a window without a menu); while the bar is edited it is seen.
    function asksToHide(applet) {
        return Boolean(applet) && applet.status === PlasmaCore.Types.HiddenStatus && !root.editing
    }
    function place(applet) {
        const item = root.itemFor(applet)
        if (!item || root.slotOf(applet))
            return
        if (applet.pluginName === "org.archdock.dock") {
            item.parent = chassis
            item.anchors.fill = chassis
            item.containmentMask = dockMask
            item.visible = true
            root.dockPlasmaApplet = applet
            root.dockApplet = item
            return
        }
        const slot = appletSlot.createObject(row, {
            plasmaApplet: applet,
            applet: item,
            arrival: root.arrivals++
        })
        item.parent = slot
        item.anchors.fill = slot
        item.visible = Qt.binding(() => !root.asksToHide(applet))
        root.seat(slot)
        if (root.droppedAt && String(applet.pluginName) === root.droppedAt.plugin) {
            dropForgotten.stop()
            droppedSettle.restart()
        }
    }

    // The bar's widget window: Plasma's own widget explorer, opened for this
    // bar by its + or its menu's Add Widgets. Arch Dock keeps the bars clear
    // of it while it shows.
    function toggleWidgetWindow() {
        if (widgetWindow.item) {
            widgetWindow.item.close()
            return
        }
        if (!Plasmoid.corona || typeof Plasmoid.corona.widgetExplorerUrl !== "function")
            return
        widgetWindow.setSource(Qt.resolvedUrl("WidgetWindow.qml"), {
            containment: Plasmoid,
            explorerUrl: Plasmoid.corona.widgetExplorerUrl(),
            barWindow: root.Window.window,
            screenHeight: Screen.height
        })
    }
    Loader {
        id: widgetWindow
        readonly property rect area: item && item.shown
            ? Qt.rect(Screen.virtualX, Screen.virtualY, item.shownWidth, Screen.height) : Qt.rect(0, 0, 0, 0)
        onAreaChanged: {
            if (Plasmoid.corona && typeof Plasmoid.corona.setWidgetWindow === "function")
                Plasmoid.corona.setWidgetWindow(Plasmoid, area)
        }
        Connections {
            target: widgetWindow.item
            function onClosed() { Qt.callLater(() => widgetWindow.source = "") }
        }
    }

    Connections {
        target: Plasmoid
        function onShowAddWidgetsInterface(pos) {
            if (!widgetWindow.item)
                root.toggleWidgetWindow()
        }
        function onAppletAdded(applet, geometry) { root.place(applet) }
        function onAppletRemoved(applet) {
            if (applet === root.dockPlasmaApplet) {
                root.dockApplet = null
                root.dockPlasmaApplet = null
                return
            }
            const slot = root.slotOf(applet)
            if (!slot)
                return
            // What is dragged with it ends here: nothing tells of it later.
            if (root.trayDrag && root.trayDrag.slot === slot)
                root.trayDrag = null
            if (root.slidingHilt)
                root.letHiltGo()
            slot.destroy()
        }
    }
    Connections {
        target: Plasmoid.corona
        ignoreUnknownSignals: true
        function onWidgetSettingsReturned(applet) {
            const slot = root.slotOf(applet)
            if (!slot)
                return
            slot.readColours()
            if (slot.session)
                slot.session.readIcons()
        }
    }
    Component.onCompleted: {
        for (const applet of Plasmoid.applets)
            root.place(applet)
    }

    // Edit mode, the bars' own, entered and left from a bar's menu: the bar
    // is outlined, its widgets are dragged along it, and a widget dragged
    // from Plasma's widget window is dropped onto it.
    readonly property bool editing: Plasmoid.corona ? Plasmoid.corona.editMode : false
    // Where a group of icons (`span`: where it stands) parts for `moving` with
    // the pointer over it: between the two of them nearest the pointer, unless
    // an end of the group is nearer.
    function borderUnder(moving, span, pointer) {
        const group = !span || !span.slot.group || (moving && moving.group) || root.dockGroups.length > 15 ? undefined
            : root.dockGroups.find(group => "group:" + group.id === span.slot.token)
        if (!group)
            return null
        const long = Number(group.length)
        let best = null, away = Math.min(Math.abs(pointer - span.start), Math.abs(span.start + long - pointer))
        for (const border of group.borders || []) {
            const at = span.start + border.at
            if (Math.abs(pointer - at) < away) {
                best = { at: at, part: "group:" + border.part, of: span.slot.token }
                away = Math.abs(pointer - at)
            }
        }
        return best
    }
    // Where a widget dropped at `point` goes: how many of the bar's widgets
    // stand before it, and where along the bar the line between them is.
    function dropPlace(point) {
        const along = root.along(point)
        const spans = []
        for (const child of row.children) {
            const onPiece = root.pieceSlots.includes(child)
            // (The pieces of a hilt are out of the row.)
            if (!child.token || (onPiece ? root.bladeHilt : !child.visible || child.away))
                continue
            if (onPiece) {
                spans.push({ slot: child, start: -Infinity, end: root.nearEnd(child.startPiece) + child.startPiece.width })
                continue
            }
            const start = root.nearEnd(child)
            spans.push({ slot: child, start: start, end: start + (root.vertical ? child.height : child.width) })
        }
        spans.sort((a, b) => a.start - b.start)
        let index = 0
        while (index < spans.length && (spans[index].start + spans[index].end) / 2 < along)
            ++index
        const before = index > 0 ? spans[index - 1].end : root.hiltEnd
        const after = index < spans.length ? spans[index].start : root.barLong
        // The place in the bar's record: the record's order is not the
        // drawn one (the application menu is drawn on the start cap
        // wherever it stands, and the dock's groups stand for the dock), so
        // it is the record's place of the widget drawn next, or the
        // record's end.
        let next = -1
        for (let k = index; k < spans.length && next < 0; ++k)
            if (spans[k].slot.plasmaApplet)
                next = root.appletOrder.indexOf(String(spans[k].slot.plasmaApplet.id))
        const border = root.borderUnder(null, spans.find(span => along >= span.start && along < span.end), along)
        return { index: next >= 0 ? next : root.appletOrder.length,
                 at: border ? border.at : index === 0 && spans.length > 0 && isFinite(spans[0].start)
                     ? spans[0].start : index === spans.length ? before : (before + after) / 2 }
    }

    // How far in from the bar's ends its widgets stand: clear of the menu
    // and the tray's button on the panel's ends, and of the bar's +.
    readonly property real alongStart: Math.max(Number(widgetRoom.start || 0),
        launcherAtStart ? Number(endCaps.start || 0) + editStrip : 0)
    readonly property real alongEnd: barLong - addSpotLong
        - Math.max(Number(widgetRoom.end || 0), trayCapRoom)
    // The bar's widgets and groups of icons but `moving` where they stand
    // along it, each with its edit strip.
    function drawnSpans(moving) {
        const spans = []
        for (const child of row.children) {
            if (!child.token || child === moving || root.pieceSlots.includes(child) || !child.visible)
                continue
            const start = root.nearEnd(child)
            const length = (root.vertical ? child.height : child.width) + child.editRoom
            spans.push({ slot: child, start: start, end: start + length })
        }
        // (One that asks to be hidden may start where the next one does.)
        return spans.sort((a, b) => a.start - b.start || a.slot.place - b.slot.place)
    }
    // The same as they stood before `arrived` came, when `were` was kept: they
    // have made room for it since. With another one come too, as they are.
    function spansBefore(arrived, were) {
        const spans = root.drawnSpans(arrived)
        const before = spans.map(span => were.find(old => old.token === span.slot.token))
        if (before.includes(undefined))
            return spans
        return spans.map((span, k) => ({ slot: span.slot, start: before[k].start, end: before[k].end }))
            .sort((a, b) => a.start - b.start || a.slot.place - b.slot.place)
    }
    // Where a widget moved `shift` along the bar lands, the pointer at
    // `pointer`. On free room it stands just there and every other widget
    // stays where it is. Over another widget or the dock's icons it goes
    // next to that one, before or after it by the half the pointer is over,
    // as on Plasma's panels. Where it does not fit, it goes in between and
    // the others make room.
    property Item movingSlot: null
    property var movePlan: null
    // Also when the widget is taken off the bar while it is dragged.
    onMovingSlotChanged: {
        if (!movingSlot)
            movePlan = null
    }
    property real pressedAt: 0
    function beginMove(slot, point) {
        slot.dragShift = 0
        root.pressedAt = root.along(point)
        root.movingSlot = slot
        root.movePlan = null
    }
    function dragMove(slot, point) {
        if (root.movingSlot !== slot)
            return
        slot.dragShift = root.along(point) - root.pressedAt
        root.movePlan = root.planMove(slot, slot.dragShift, root.along(point))
    }
    function endMove(slot, point) {
        if (root.movingSlot !== slot)
            return
        const shift = root.along(point) - root.pressedAt
        root.cancelMove()
        if (Math.abs(shift) >= Qt.styleHints.startDragDistance)
            root.applyPlan(slot, root.planMove(slot, shift, root.along(point)))
    }
    function cancelMove() {
        if (root.movingSlot)
            root.movingSlot.dragShift = 0
        root.movingSlot = null
    }
    // Arch Dock may refuse to take a widget out, so it keeps its place in the
    // arrangement; the name of a widget that is gone draws nothing there.
    function removeSlot(slot) {
        if (!slot || !slot.plasmaApplet || !Plasmoid.corona || typeof Plasmoid.corona.removeWidget !== "function")
            return
        Plasmoid.corona.removeWidget(Plasmoid, slot.plasmaApplet)
    }
    // `spans`: where the others stand, if not where they are drawn now, and
    // `held`: what gave way then.
    function planMove(moving, shift, pointer, spans = root.drawnSpans(moving), held = root.heldBack()) {
        const onPiece = root.pieceSlots.includes(moving)
        if (onPiece && root.bladeHilt)
            return root.planPiece(moving, pointer, spans)
        const capHeld = root.launcherAtStart && !onPiece
        // A widget that asks to be hidden is in nobody's way: all that is seen is
        // planned as if it were not there, with its free room the next one's
        // (`seenGaps`; what one behind them all gave way is no one else's).
        const others = spans.filter(span => !span.slot.away), savedOwn = root.savedGaps()
        const order = spans.map(span => span.slot).concat(onPiece ? [] : [moving]).sort((a, b) => a.place - b.place)
        // (Hidden ones at the row's start would stand past the fixed room there,
        // which the first one seen has.)
        spans = spans.map(span => {
            const own = order.slice(0, order.indexOf(span.slot) + 1).every(slot => slot.away) ? root.leadOf(span.slot, true, capHeld, 0) : 0
            return { slot: span.slot, start: span.start + own, end: span.end + own }
        })
        const now = root.seenGaps(root.keptGaps(), order), kept = Object.assign({}, now)
        const saved = root.seenGaps(savedOwn, order), heldOwn = root.seenGaps(held.own, order)
        const heldRoom = order.reduce((room, slot) => room + (heldOwn[slot.token] || 0), 0)
        kept[moving.token] = 0
        // Everything's free room, by token, from where it all stands along the
        // bar: what is left past the fixed room there, and none beside a
        // spacer that fills. It is kept in whole pixels, reckoned from where
        // the row will then draw what comes before; what already stands there
        // with the room it keeps, keeps that.
        const freeRooms = function(sequence, capHeld) {
            const rooms = {}, seen = sequence.filter(span => !span.slot.away), slots = seen.map(span => span.slot)
            let before = 0
            seen.forEach((span, k) => {
                const slot = span.slot, at = sequence.indexOf(span)
                const length = span.end - span.start + root.roomAfter(slot, k === seen.length - 1)
                const lead = root.leadOf(slot, k === 0, capHeld, before)
                // On a flipped bar what a widget leaves of its last pixel lies
                // before it.
                const drawn = own => before + own + (root.flipped ? root.wholeRoom(own + length) - own - length : 0)
                const beside = slot.filler || (at > 0 && sequence[at - 1].slot.filler)
                // (The glass round either takes some of it.)
                const least = root.leastRoom(slots, k, [])
                let room = beside ? 0 : kept[slot.token] || 0
                if (!beside && Math.abs(drawn(lead + Math.max(room, least)) - span.start) > 0.5)
                    room = drawn(lead + least) > span.start - 0.5 ? 0 : Math.round(span.start - drawn(lead))
                rooms[slot.token] = room
                before = beside ? root.wholeRoom(span.end) : before + root.wholeRoom(lead + Math.max(room, least) + length)
            })
            return rooms
        }
        // What gave way for want of room is not lost: with something still at the
        // bar's end it is added to the last free room on the bar, but for what
        // each behind that gave way itself. As much gives way again at once, the
        // last first, so all stand where they were put, and it comes back on a
        // longer bar. Where nothing moved, all stays as saved.
        const withHeld = function(rooms, sequence) {
            const last = sequence[sequence.length - 1]
            if (!(heldRoom > 0) || !last || last.end < held.end - root.roomAfter(last.slot, true) - 1)
                return rooms
            const stays = sequence.every((span, k) => (rooms[span.slot.token] || 0) === (now[span.slot.token] || 0)
                && (k === 0 || sequence[k - 1].slot.place < span.slot.place))
            // (The glass's own room, which none gives up, is not free.)
            const slots = sequence.map(span => span.slot)
            const free = sequence.filter((span, k) => rooms[span.slot.token] > root.leastRoom(slots, k, [])).pop()
            if (free && !stays) {
                let rest = heldRoom
                const from = sequence.indexOf(free) + 1
                sequence.slice(from).forEach((span, k) => {
                    const own = span.slot === moving ? 0 : heldOwn[span.slot.token] || 0
                    // (With the glass round either, which that room holds.)
                    rooms[span.slot.token] = own > 0 ? own + root.glassGap(sequence[from + k - 1].slot, span.slot) : 0
                    rest -= own
                })
                rooms[free.slot.token] += rest
            } else
                for (const span of sequence)
                    rooms[span.slot.token] = span.slot === moving && !stays ? 0 : saved[span.slot.token] || 0
            return rooms
        }
        // One that asks to be hidden keeps its free room behind what it stands
        // behind, or else its place on the bar; right against one that is moved it
        // goes along. The next one seen gives it that much of its own
        // (`withPieces`).
        const freeRoom = function(sequence, capHeld) {
            const rooms = withHeld(freeRooms(sequence, capHeld), sequence.filter(span => !span.slot.away))
            let end = sequence.length > 0 && sequence[0].slot.away ? Math.max(root.alongStart, root.leadOf(sequence[0].slot, true, capHeld, 0)) : root.alongStart
            sequence.forEach((span, k) => {
                const slot = span.slot, before = k > 0 ? sequence[k - 1] : null
                if (!slot.away) {
                    end = span.end
                    return
                }
                let room = Number(savedOwn[slot.token] || 0)
                if ((before ? before.slot : undefined) !== order[order.indexOf(slot) - 1])
                    room = Math.round(span.start - end)
                else if (before && before.slot === moving && room > 0)
                    room -= Math.round(before.start - root.nearEnd(moving))
                rooms[slot.token] = Math.max(0, room)
                end += rooms[slot.token]
            })
            return rooms
        }
        // Where the others make room, each keeps what it has of its own.
        const asSaved = root.ownGaps()
        asSaved[moving.token] = 0
        // A group of icons keeps an icon gap before it (`leadOf`), and either
        // the glass round it.
        const roomBetween = (one, next) => (next.group ? root.iconGap : 0) + root.glassGap(one, next)
        // A launcher that comes first stands on the look's start piece
        // (`pieceSlots`), wherever before the others it was dropped, but where
        // one stands there already or a blade's hilt has its own. Dropped on
        // free room it leaves the others where they stand; dropped on one of
        // them it is taken away from among them.
        const atStartIfFirst = slot => root.isLauncher(slot) && !root.bladeHilt && !capHeld && Number(root.endCaps.start || 0) > 0
        const startsBar = atStartIfFirst(moving)
        const atStart = function(onFreeRoom) {
            const stay = onFreeRoom && !onPiece
            return { free: false, sequence: [moving].concat(spans.map(span => span.slot)), stay: stay, starts: moving.token,
                     gaps: stay ? freeRoom(spans, true) : asSaved, at: Number(root.endCaps.start) / 2 }
        }
        // The menu on the start piece takes its own length once it stands
        // among the widgets.
        const size = (onPiece ? moving.preferredAlong : root.vertical ? moving.height : moving.width) + moving.editRoom
        // Where it would stand as the bar's first, past a hilt there.
        const low = Math.max(root.alongStart, root.leadOf(moving, true, capHeld, 0))
        const high = root.barLong - root.addSpotLong - root.roomAfter(moving, true)
        const fits = start => start >= low - 0.5 && start + size <= high + 0.5
            && !others.some(span => start < span.end + roomBetween(span.slot, moving) - 0.5
                && start + size > span.start - roomBetween(moving, span.slot) + 0.5)
        const under = spans.find(span => pointer >= span.start && pointer < span.end)
        const border = root.borderUnder(moving, under, pointer)
        if (border) {
            const parted = spans.map(span => span.slot)
            parted.splice(spans.indexOf(under) + 1, 0, moving)
            return { free: false, sequence: parted, gaps: asSaved, at: border.at, parts: border }
        }
        let start = root.nearEnd(onPiece ? moving.startPiece : moving) + shift
        if (under) {
            start = pointer < (under.start + under.end) / 2 ? under.start - roomBetween(moving, under.slot) - size
                : under.end + roomBetween(under.slot, moving)
        } else {
            let before = low, after = high
            for (const span of others) {
                if (span.end <= pointer)
                    before = Math.max(before, span.end + roomBetween(span.slot, moving))
                else if (span.start >= pointer)
                    after = Math.min(after, span.start - roomBetween(moving, span.slot))
            }
            start = Math.max(before, Math.min(after - size, start))
        }
        if (fits(start)) {
            // Everything's free room from where they all stand. (What asks to be
            // hidden stays on its side of the moved one till that is past it.)
            const index = spans.findIndex(span => (span.slot.away && span.slot.place < moving.place ? start + size - 1 : start) < span.start)
            const sequence = spans.slice()
            sequence.splice(index < 0 ? spans.length : index, 0, { slot: moving, start: start, end: start + size })
            const first = sequence.find(span => !span.slot.away) || sequence[0]
            if (startsBar && first.slot === moving)
                return atStart(true)
            // A launcher left first by the move goes to the start piece.
            const leaves = atStartIfFirst(first.slot)
            const inRow = leaves ? sequence.filter(span => span !== first) : sequence
            const gaps = freeRoom(inRow, leaves || capHeld)
            return { free: true, sequence: sequence.map(span => span.slot), stay: true, starts: leaves ? first.slot.token : "",
                     gaps: gaps, at: start, length: size - moving.editRoom }
        }
        const into = function(all) {
            const index = all.findIndex(span => pointer < (span.start + span.end) / 2)
            const sequence = all.map(span => span.slot)
            sequence.splice(index < 0 ? all.length : index, 0, moving)
            return sequence
        }
        const index = into(others).indexOf(moving)
        if (startsBar && index === 0)
            return atStart(false)
        return { free: false, sequence: into(spans), gaps: asSaved,
                 at: index < others.length ? others[index].start
                     : others.length > 0 ? others[others.length - 1].end : root.alongStart }
    }
    // A piece of a blade's hilt is moved to the place of another, or not at
    // all: they stay on it, in the places they have between them in the bar's
    // order.
    function planPiece(moving, pointer, spans) {
        const pieces = root.pieceSlots.slice(), from = pieces.indexOf(moving)
        const middles = pieces.map((slot, k) => root.along(Qt.point(root.pieceMiddle(k), root.pieceMiddle(k))))
        const to = middles.findIndex((middle, k) => Math.abs(pointer - middle) <= root.pieceSize(k) / 2)
        if (to < 0 || to === from)
            return null
        const half = root.pieceSize(to) / 2
        const at = middles[to] + (middles[to] > middles[from] ? half : -half)
        // One at each end: they change ends.
        if (root.atOtherEnds(from, to))
            return { changeEnds: true, free: false, sequence: [], at: at }
        const sequence = root.pieceOrder(moving, to, spans.map(span => span.slot))
        return { free: false, sequence: sequence, gaps: root.pieceGaps(sequence), at: at }
    }
    // Whether two of them stand at the look's two ends: the launcher at one,
    // and at the other the power button and the user switcher.
    function atOtherEnds(one, other) {
        return root.launcherPlace.both === true && root.isLauncher(root.pieceSlots[one]) !== root.isLauncher(root.pieceSlots[other])
    }
    // The bar's order with one of them moved to the place of another; `others`:
    // what stands along the bar beside them.
    function pieceOrder(moving, to, others) {
        const pieces = root.pieceSlots.filter(slot => slot !== moving)
        pieces.splice(to, 0, moving)
        return root.pieceSlots.concat(others).sort((a, b) => a.place - b.place)
            .map(slot => root.pieceSlots.includes(slot) ? pieces.shift() : slot)
    }
    // The free room with the bar in that order: what one of them had before it
    // stays where it is, for the one that stands there now.
    function pieceGaps(sequence) {
        const gaps = root.ownGaps(), were = root.pieceSlots.map(slot => gaps[slot.token])
        sequence.filter(slot => root.pieceSlots.includes(slot)).forEach((slot, k) => gaps[slot.token] = were[k])
        return gaps
    }
    // The same from the window that has their order: `by` so many places on, or
    // back, as they are seen.
    function movePiece(slot, by) {
        const to = pieceSlots.indexOf(seenPieces[seenPieces.indexOf(slot) + by])
        if (to < 0 || by === 0 || !pieceSlots.includes(slot))
            return
        if (launcherPlace && root.atOtherEnds(pieceSlots.indexOf(slot), to)) {
            applyPlan(slot, { changeEnds: true })
            return
        }
        const others = Array.from(row.children).filter(child => child.token && !child.takesNoRoom && child.visible
                                                                && !pieceSlots.includes(child))
        const sequence = pieceOrder(slot, to, others)
        applyPlan(slot, { sequence: sequence, gaps: root.pieceGaps(sequence) })
    }
    // The bar's whole order once a widget is moved, and everything's free room
    // there: with the buttons the look has a place for, which the plan knows
    // nothing of, and the groups without icons just now.
    // Such a button is a place in the free room of the row, some way past the
    // one it stands behind, and keeps that: the moved one is put before or
    // behind it, never on it, and the free room there is shared between them, so
    // that all in the row stand where the plan has them and the button, once the
    // look goes, where it stood. One right against the moved one goes with it,
    // where that passes none of them and none ends the bar.
    function withPieces(moving, plan, arrived) {
        // (Those that ask to be hidden take their places at the end.)
        const hidden = plan.sequence.filter(slot => slot.away), planned = plan.sequence.filter(slot => !slot.away).map(slot => slot.token)
        const slots = plan.sequence.concat(root.pieceSlots), inPlace = slots.filter((slot, k) => slots.indexOf(slot) === k).sort((a, b) => a.place - b.place)
        const slotOf = token => slots.find(slot => slot.token === token)
        const fills = token => Boolean(token) && slotOf(token).filler === true
        const own = root.ownGaps(), gaps = Object.assign({}, plan.gaps), seenOwn = root.seenGaps(own, inPlace)
        const saved = root.seenGaps(root.savedGaps(), inPlace.filter(slot => !root.pieceSlots.includes(slot)))
        const room = (from, token) => Number(from[token] || 0)
        const long = slot => root.wholeRoom(slot.ownAlong) + (slot.group ? root.iconGap : 0)
        // What stands before all in the row stays first.
        const pieces = root.pieceSlots.filter(slot => !planned.includes(slot.token)).map(slot => slot.token)
        const first = pieces.filter(token => !(root.firstSlot && root.firstSlot.place < slotOf(token).place))
        const before = root.sequence.filter(token => (planned.includes(token) || pieces.includes(token)) && !first.includes(token)
                                                     && (token !== moving.token || !arrived))
        const inRow = before.filter(token => planned.includes(token) && !root.pieceSlots.includes(slotOf(token)))
        const rowOf = tokens => tokens.filter(token => inRow.includes(token) || hidden.some(slot => slot.token === token))
        const headed = Boolean(root.firstSlot && root.firstSlot.away)
        // Where each of the others stood: behind which one that stays, how far past
        // it (a spacer that fills leaves no free room beside it), and whether the
        // moved one was between.
        const stood = []
        let behind = "", far = 0, met = false, free = 0
        for (const token of before) {
            if (token === moving.token) {
                // (With edit mode's strip after it.)
                if (plan.stay)
                    far = inRow.includes(token) ? room(saved, token) + long(moving) + moving.editRoom : far + room(seenOwn, token)
                met = true
                free = far
            } else if (planned.includes(token)) {
                behind = token
                far = 0
                met = false
            } else {
                const at = root.sequence.indexOf(token)
                if (!fills(rowOf(root.sequence.slice(0, at)).pop()) && !fills(rowOf(root.sequence.slice(at))[0]))
                    far += room(seenOwn, token)
                stood.push({ token: token, behind: behind, far: far, met: met, against: met && plan.stay && far === free })
            }
        }
        // Those that end the bar: with no room behind them for the moved one, which
        // goes before them. (Edit mode's strip after each and its + count: a bar
        // filled there is as full without them.)
        const all = slots.filter((slot, k) => slots.indexOf(slot) === k && (slot !== moving || !arrived))
        const filled = all.reduce((sum, slot) => sum + room(root.appletGaps, slot.token) + long(slot) + root.stripLong,
                                  Number(root.widgetRoom.start || 0) + Number(root.widgetRoom.end || 0) + 2 * root.stripLong)
        let full = !plan.stay || !(root.mostLong > 0) || all.some(slot => slot.filler) || filled + long(moving) > root.mostLong
        for (let k = stood.length - 1; k >= 0 && full && before.indexOf(stood[k].token) > before.indexOf(inRow[inRow.length - 1]); --k) {
            stood[k].ends = true
            full = room(own, stood[k].token) === 0
        }
        // Where the moved one stands now, between two that stay: before those it has
        // not passed, and behind the others. Put on one's place, it stands before it
        // if it did, else behind it.
        const place = planned.indexOf(moving.token), next = place > 0 ? planned[place - 1] : ""
        const start = plan.stay ? room(gaps, moving.token) : 0, end = start + (plan.stay ? long(moving) + (arrived ? 0 : moving.editRoom) : 0)
        const there = place < 0 ? [] : stood.filter(one => one.behind === next)
        const isBefore = one => (next !== "" || headed) && !one.ends && (one.far <= start ? plan.stay || !one.met : one.far < end && !one.met)
        const goAlong = there.every(one => one.against ? !one.ends : isBefore(one) !== one.met)
        for (const one of there.filter(one => goAlong && one.against || !isBefore(one))) {
            one.behind = moving.token
            one.far = goAlong && one.against ? 0 : Math.max(0, one.far - end)
        }
        const tokens = first.slice()
        for (const token of first)
            if (!(token in gaps))
                gaps[token] = room(plan.stay ? seenOwn : own, token)
        for (const token of [""].concat(planned)) {
            if (token)
                tokens.push(token)
            // (Before the first in the row, nothing is left to the next, `rowRoom`.)
            const after = planned[planned.indexOf(token) + 1], leads = token ? token === plan.starts : !headed
            const behind = token ? plan.sequence[plan.sequence.indexOf(slotOf(token)) + 1] : null
            const filled = fills(token) && !(behind && behind.away)
            let used = 0
            for (const one of stood.filter(one => one.behind === token)) {
                tokens.push(one.token)
                if (!plan.stay || filled || fills(after)) {
                    gaps[one.token] = room(own, one.token)
                    if (after && after !== moving.token)
                        gaps[after] = room(own, after)
                    continue
                }
                gaps[one.token] = leads ? 0 : Math.min(Math.max(0, one.far - used), after ? room(gaps, after) : Infinity)
                used += gaps[one.token]
                if (after)
                    gaps[after] = room(gaps, after) - gaps[one.token]
            }
        }
        // The look's button stays that beside another widget of its kind, which
        // comes behind it: with the buttons between them it goes before that one,
        // and what stood behind it stays where it is.
        for (const piece of root.bladeHilt ? root.pieceSlots : []) {
            const at = tokens.indexOf(piece.token), kind = root.buttonKind(piece)
            const other = tokens.findIndex((token, k) => k < at && slotOf(token) && root.buttonKind(slotOf(token)) === kind)
            if (other < 0)
                continue
            const along = tokens.slice(other, at + 1).filter(token => root.pieceSlots.includes(slotOf(token)))
            for (const token of along) {
                const after = tokens.slice(tokens.indexOf(token) + 1).find(next => planned.includes(next) && !along.includes(next))
                if (after)
                    gaps[after] = room(gaps, after) + room(gaps, token)
                gaps[token] = 0
            }
            tokens.splice(0, tokens.length, ...tokens.slice(0, other), ...along, ...tokens.slice(other).filter(token => !along.includes(token)))
        }
        // One that asks to be hidden comes behind what it is planned behind, among
        // the buttons there as before, with its free room out of the next one's.
        for (const slot of hidden) {
            const behind = plan.sequence[plan.sequence.indexOf(slot) - 1], was = token => root.sequence.indexOf(token)
            let to = behind ? tokens.indexOf(behind.token) + 1 : first.length
            while (to < tokens.length && !planned.includes(tokens[to]) && was(tokens[to]) < was(slot.token))
                ++to
            const next = tokens[to]
            if (plan.stay && next && !fills(next)) {
                gaps[slot.token] = Math.min(room(gaps, slot.token), room(gaps, next))
                gaps[next] = room(gaps, next) - gaps[slot.token]
            }
            tokens.splice(to, 0, slot.token)
        }
        // A group without icons keeps its free room and its place behind what it
        // stood behind, or else before what it stood in front of; the moved one, and
        // buttons that changed places, only count where nothing was passed.
        const order = before.filter(token => planned.includes(token))
        const passed = arrived || order.join(";") !== planned.filter(token => order.includes(token)).join(";")
        const others = root.sequence.filter(token => !passed || (token !== moving.token
                                                                 && !(planned.includes(token) && root.pieceSlots.includes(slotOf(token)))))
        for (const token of root.sequence) {
            if (tokens.includes(token))
                continue
            const at = others.indexOf(token), after = others.slice(0, at).reverse().find(other => tokens.includes(other))
            const ahead = others.slice(at).find(other => tokens.includes(other))
            gaps[token] = room(root.appletGaps, token)
            tokens.splice(after ? tokens.indexOf(after) + 1 : ahead ? tokens.indexOf(ahead) : tokens.length, 0, token)
        }
        return { tokens: tokens, gaps: gaps }
    }
    // The places along the bar with a group parted for the moved widget
    // (`borderUnder`), and with parts of one that have nothing left between
    // them, and no free room, as one again. Those it was taken out from between
    // close up; what is behind them stays where it is, if all else did.
    function withParts(tokens, gaps, moving, border, stay) {
        const parts = root.dockGroups.map(group => "group:" + group.id)
        const stands = token => parts.includes(token) || token === moving.token
            || Array.from(row.children).some(slot => slot.token === token && !slot.takesNoRoom && !root.pieceSlots.includes(slot))
        const stood = root.sequence.filter(stands), from = stood.indexOf(moving.token)
        let places = tokens
        if (border) {
            places = tokens.filter(token => token !== border.part)
            places.splice(places.indexOf(moving.token) + 1, 0, border.part)
            parts.splice(parts.indexOf(border.of) + 1, 0, border.part)
            gaps[border.part] = 0
        }
        let last = "", left = 0
        return places.filter(token => {
            if (!stands(token))
                return true
            const free = Number(gaps[token] || 0)
            const joins = token.includes("~") && last !== "" && parts.indexOf(last) === parts.indexOf(token) - 1
                && last.split("~")[0] === token.split("~")[0]
                && (!(free > 0) || (from > 0 && stood[from - 1] === last && stood[from + 1] === token))
            if (joins) {
                parts.splice(parts.indexOf(token), 1)
                left += stay ? free : 0
            } else {
                if (left > 0)
                    gaps[token] = free + left
                left = 0
                last = token
            }
            return !joins
        })
    }
    // Keeps where a moved widget or group landed: the arrangement along the
    // bar, everything's free room, and the order in the bar's record, which has
    // all in one row, the dock once: where its first icons stand. The settings
    // window shows that order, and arranges the bar by it. How the bar stood
    // before goes with a move: Arch Dock may refuse it.
    // `arrived`: it has just come to the bar.
    function applyPlan(moving, plan, arrived) {
        if (!plan)
            return
        if (plan.changeEnds) {
            dockApplet.changeBarEnds()
            return
        }
        const placed = root.withPieces(moving, plan, arrived), gaps = placed.gaps
        const tokens = root.withParts(placed.tokens, gaps, moving, plan.parts, plan.stay)
        const entries = []
        for (const token of tokens)
            if (Number(gaps[token] || 0) > 0)
                entries.push(token + ":" + Math.round(gaps[token]))
        // (What passed nothing changes no order Arch Dock could refuse, though the
        // record may be behind and moves are asked for: it stays where it was put.)
        const passed = root.sequence.join(";") !== tokens.join(";")
        const placesBefore = passed ? String(Plasmoid.configuration.Arrangement || "") : tokens.join(";")
        const gapsBefore = passed ? String(Plasmoid.configuration.AppletGaps || "") : entries.join(";")
        Plasmoid.configuration.Arrangement = tokens.join(";")
        Plasmoid.configuration.AppletGaps = entries.join(";")
        const awayBefore = String(Plasmoid.configuration.HeadsAway || "")
        if (passed)
            Plasmoid.configuration.HeadsAway = ""
        Plasmoid.configuration.writeConfig()
        if (!Plasmoid.corona || typeof Plasmoid.corona.moveWidget !== "function")
            return
        const dock = root.dockPlasmaApplet ? String(root.dockPlasmaApplet.id) : ""
        const groups = tokens.filter(token => token.startsWith("group:")), moved = moving.group ? dock : moving.token
        const icons = groups.find(token => plan.sequence.some(slot => slot.token === token)) || groups[0]
        let order = root.appletOrder.map(id => String(id))
        const wanted = tokens.map(token => token === icons ? dock : token).filter(token => order.includes(token))
        // As many as can stay in the record stay there; the rest is moved, the last
        // along the bar first: what one stands before is there already.
        const worth = stays => stays.length - (stays.includes(moved) ? 0.5 : 0), rows = []
        let kept = []
        for (const token of wanted) {
            let stays = []
            for (const other of rows)
                if (order.indexOf(other[other.length - 1]) < order.indexOf(token) && worth(other) > worth(stays))
                    stays = other
            rows.push(stays.concat(token))
            if (worth(rows[rows.length - 1]) > worth(kept))
                kept = rows[rows.length - 1]
        }
        for (const token of wanted.slice().reverse()) {
            const applet = kept.includes(token) ? null : Array.from(Plasmoid.applets).find(applet => String(applet.id) === token)
            if (!applet)
                continue
            const rest = order.filter(other => other !== token), next = wanted[wanted.indexOf(token) + 1]
            const index = next ? rest.indexOf(next) : rest.length
            Plasmoid.corona.moveWidget(Plasmoid, applet, index, placesBefore, gapsBefore, awayBefore)
            rest.splice(index, 0, token)
            order = rest
        }
    }
    // A widget dropped from Plasma's widget window stands where it was let
    // go, once Arch Dock has added it to the bar.
    property var droppedAt: null
    // Arch Dock may refuse the widget, which the bar is not told: a place
    // nothing came for in good time is let go, or the next widget of the
    // same kind would take it.
    Timer {
        id: dropForgotten
        interval: 10000
        onTriggered: root.droppedAt = null
    }
    Timer {
        id: droppedSettle
        interval: 600
        onTriggered: {
            const drop = root.droppedAt
            root.droppedAt = null
            let slot = null
            for (const child of row.children)
                if (drop && child.plasmaApplet && child.arrival >= drop.arrivals && !root.pieceSlots.includes(child)
                        && String(child.plasmaApplet.pluginName) === drop.plugin)
                    slot = child
            if (!slot)
                return
            const length = root.vertical ? slot.height : slot.width
            root.applyPlan(slot, root.planMove(slot, drop.along - length / 2 - root.nearEnd(slot), drop.along,
                                               root.spansBefore(slot, drop.spans), drop.held), true)
        }
    }

    Rectangle {
        anchors.fill: parent
        z: 1000
        visible: root.editing || widgetDrop.containsDrag
        enabled: false
        radius: 4
        color: Qt.alpha(Kirigami.Theme.highlightColor, widgetDrop.containsDrag ? 0.2 : 0.08)
        border.color: Kirigami.Theme.highlightColor
        border.width: 2
    }
    // Where a widget goes: a line between two widgets, or, on free room,
    // the place it will stand in.
    readonly property bool landsFree: movePlan !== null && movePlan.free
    Rectangle {
        z: 1001
        visible: widgetDrop.containsDrag || (root.movePlan !== null && !root.movePlan.free)
        enabled: false
        color: Kirigami.Theme.highlightColor
        readonly property real at: root.drawnAt(root.movePlan !== null ? root.movePlan.at : widgetDrop.lineAt, 0)
        width: root.vertical ? root.width - 8 : 3
        height: root.vertical ? 3 : root.height - 8
        x: root.vertical ? 4 : at - width / 2
        y: root.vertical ? at - height / 2 : 4
    }
    Rectangle {
        z: 1001
        visible: root.landsFree
        enabled: false
        radius: 3
        color: Qt.alpha(Kirigami.Theme.highlightColor, 0.18)
        border.color: Kirigami.Theme.highlightColor
        border.width: 1
        readonly property real at: root.landsFree ? root.drawnAt(root.movePlan.at, root.movePlan.length) : 0
        x: root.vertical ? 4 : at
        y: root.vertical ? at : 4
        width: root.vertical ? root.width - 8 : root.landsFree ? root.movePlan.length : 0
        height: root.vertical ? (root.landsFree ? root.movePlan.length : 0) : root.height - 8
    }
    DropArea {
        id: widgetDrop
        anchors.fill: parent
        z: 1002
        keys: ["text/x-plasmoidservicename"]
        property real lineAt: 0
        onEntered: function(drag) { lineAt = root.dropPlace(Qt.point(drag.x, drag.y)).at }
        onPositionChanged: function(drag) { lineAt = root.dropPlace(Qt.point(drag.x, drag.y)).at }
        onDropped: function(drop) {
            const plugin = String(drop.getDataAsString("text/x-plasmoidservicename") || "").trim()
            if (!plugin.length || !Plasmoid.corona || typeof Plasmoid.corona.dropWidget !== "function")
                return
            // Beside a button of its kind it is no button itself, wherever it is let go:
            // on a bar nothing was moved on yet the order is named first, and what
            // comes then is the last in it until it is placed.
            const kind = root.buttonKind({ plasmaApplet: { pluginName: plugin } })
            if (root.bladeHilt && root.arrangement.length === 0 && root.pieceSlots.some(slot => root.buttonKind(slot) === kind)) {
                Plasmoid.configuration.AppletGaps = ""
                Plasmoid.configuration.Arrangement = root.sequence.join(";")
                Plasmoid.configuration.writeConfig()
            }
            const spans = root.drawnSpans(null).map(span => ({ token: span.slot.token, start: span.start, end: span.end }))
            root.droppedAt = { plugin: plugin, along: root.along(Qt.point(drop.x, drop.y)), arrivals: root.arrivals, spans: spans,
                               held: root.heldBack() }
            dropForgotten.restart()
            Plasmoid.corona.dropWidget(Plasmoid, plugin, root.dropPlace(Qt.point(drop.x, drop.y)).index)
            drop.acceptProposedAction()
        }
    }
}
