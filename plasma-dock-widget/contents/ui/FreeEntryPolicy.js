.pragma library

// Small rules for panel entries in the applet: which entry ids are pinned
// URLs, when entries take input, what a free panel keeps showing when the
// backend is unavailable, and where in its row an icon let go lands.

const freeUrlPrefix = "free-url:";

function encodedUrl(appId) {
    if (typeof appId !== "string" || !appId.startsWith(freeUrlPrefix))
        return "";

    const value = appId.substring(freeUrlPrefix.length);
    return value.startsWith("file:/") ? value : "";
}

function interactionEnabled(plasmaEditMode) {
    return !Boolean(plasmaEditMode);
}

function keepEntriesOnServiceFailure(freeSurface) {
    return Boolean(freeSurface);
}

// A free panel whose content type includes running applications must follow
// the shared task model; a launcher-only free panel deliberately does not, so
// task churn cannot make it refetch.
function followsTaskModel(contentType) {
    const type = String(contentType || "").trim().toLowerCase();
    return type === "tasks" || type === "hybrid";
}

function entryFor(entries, appId) {
    const list = Array.isArray(entries) ? entries : [];
    for (let index = 0; index < list.length; ++index) {
        if (list[index] && list[index].appId === appId)
            return list[index];
    }
    return null;
}

// The panel-specific id an entry reorders and unpins by, or "" for a
// running-only entry that the panel does not own.
function panelEntryId(entries, appId) {
    const entry = entryFor(entries, appId);
    return entry && entry.panelEntryId ? String(entry.panelEntryId) : "";
}

// The address a click on a pinned address opens: the one the backend names (of
// an installed application the user changed, their own copy), else its own.
function openedUrl(entries, appId) {
    const entry = entryFor(entries, appId);
    const own = encodedUrl(appId);
    return own.length > 0 && entry && entry.openedUrl ? String(entry.openedUrl) : own;
}

// The application id window actions must target: a pinned desktop entry with
// a running instance carries it separately so the entry keeps its own identity.
function actionAppId(entries, appId) {
    const entry = entryFor(entries, appId);
    return entry && entry.runningAppId ? String(entry.runningAppId) : String(appId || "");
}

// Which icon each part of a bar's groups of icons starts with once `movedId` was
// let go beside `targetId`, in the part that one stands in: { <part>: <icon> } for
// those that change, "" for one left without icons. `parts` are the groups as
// the bar has them, { id, icons }, a part's id "<segment>~<icon>"; `beforeId` is
// the icon it goes before, "" for the last place, null where the row's order
// stays. (One out of the decoration's seat was in none of them.) Let go beside
// one of another segment it goes to the end of its own that is nearer.
function partHeads(parts, movedId, targetId, beforeId) {
    const from = parts.findIndex(part => (part.icons || []).includes(movedId));
    let to = parts.findIndex(part => (part.icons || []).includes(targetId));
    const segment = part => String(part.id).split("~")[0];
    if (beforeId !== null && from >= 0 && to >= 0 && segment(parts[from]) !== segment(parts[to]))
        to = parts.reduce((last, part, k) => segment(part) === segment(parts[from])
            && (beforeId === "" ? (part.icons || []).length > 0 : (part.icons || []).includes(beforeId)) ? k : last, -1);
    if (to < 0 || (beforeId === null && (from < 0 || from === to)) || (from >= 0 && segment(parts[from]) !== segment(parts[to])))
        return {};
    const heads = {};
    parts.forEach((part, k) => {
        if (!String(part.id).includes("~") || (k !== from && k !== to))
            return;
        const icons = part.icons.filter(icon => icon !== movedId);
        const at = beforeId === null ? (from < to ? 0 : icons.length) : icons.indexOf(beforeId);
        if (k === to)
            icons.splice(at < 0 ? icons.length : at, 0, movedId);
        if (icons[0] !== part.icons[0])
            heads[part.id] = icons.length ? icons[0] : "";
    });
    return heads;
}

// Where an icon let go at `point` goes: the id of the entry it lands before,
// "" for the last place, or null when the row stays as it is. `row` holds the
// panel's entries in their order,
//     { id, x, y, shown, seated, movable, segment },
// with the middle of each as drawn; the entry `targetId` is the nearest one
// shown. Which side of it the point lies on follows from its neighbours as
// drawn, so a row along a side edge, turned, curved or run from right to left
// comes out the same. On a `closed` path the last and the first entry are
// neighbours. An entry in the decoration's seat is not in the row, and an icon
// moves within its own segment, among the entries that can be moved. `bar` is a
// bar's row, { parts, way }: its groups of icons as `partHeads` has them, which
// may stand along it in any order, so that only those of the target's own tell
// the direction, and for one alone the way the bar's icons run.
function placeBefore(row, movedId, targetId, point, closed, bar) {
    const drawn = row.filter(entry => entry.shown && !entry.seated);
    const order = row.filter(entry => !entry.seated && entry.id !== movedId);
    const moved = row.find(entry => entry.id === movedId);
    const at = order.findIndex(entry => entry.id === targetId);
    const near = drawn.findIndex(entry => entry.id === targetId);
    if (!moved || !moved.movable || at < 0 || near < 0)
        return null;

    const target = drawn[near];
    const wraps = closed && drawn.length > 2;
    const part = entry => bar ? bar.parts.findIndex(group => (group.icons || []).includes(entry.id)) : 0;
    // The way from the target to the entry drawn `step` places on, shorter the
    // farther off that one stands: where a grid breaks into its next row, or
    // an open path's travel has carried the first icon round behind the last,
    // the neighbour at the target's side tells the row's direction. Nothing
    // past the row's ends.
    function way(step) {
        const drawnThere = drawn[wraps ? (near + step + drawn.length) % drawn.length : near + step];
        const other = drawnThere && part(drawnThere) === part(target) ? drawnThere : null;
        const x = other ? other.x - target.x : 0;
        const y = other ? other.y - target.y : 0;
        const square = x * x + y * y || 1;
        return { x: x / square, y: y / square };
    }
    const next = way(1);
    const previous = way(-1);
    let along = { x: next.x - previous.x, y: next.y - previous.y };
    if (bar && along.x === 0 && along.y === 0)
        along = bar.way;
    const past = (point.x - target.x) * along.x + (point.y - target.y) * along.y > 0;

    const place = past ? at + 1 : at;
    // The place it stands at already.
    if (!moved.seated && place === row.slice(0, row.indexOf(moved)).filter(entry => !entry.seated).length)
        return null;
    const beside = entry => entry !== undefined && entry.movable && entry.segment === moved.segment;
    return beside(order[place]) ? order[place].id : beside(order[place - 1]) ? "" : null;
}
