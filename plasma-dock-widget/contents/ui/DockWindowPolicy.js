.pragma library

// Which window the dock is drawn in, and how a free panel's place is set.

// Stands, holograms, icons grown, swollen or hopping past the panel, and a
// glow reach past a panel, which would cut them. In a Plasma edge panel that
// is always shown the dock is drawn in Arch Dock's own see-through window
// over the panel; Plasma hides an auto-hiding panel through the compositor,
// unseen by its widgets, so such a panel draws its dock in itself. A panel
// switched off (Visible) is hidden by Plasma the same way, and Plasma keeps a
// panel shown while that window over it shows, so a switched-off panel draws
// its dock in itself too and goes with it; switched on again, it is drawn in
// the window again. Until Arch Dock has answered, a panel counts as switched
// on, as it counts as always shown. An Arch Dock bar never uses that window:
// the bar's own window reaches past the bar instead (barReachWanted).
function overlayWanted(inPlasmaPanel, reachesPast, visibilityMode, visible) {
    return Boolean(inPlasmaPanel) && Boolean(reachesPast)
        && String(visibilityMode || "always") === "always"
        && visible !== false;
}

// A bar's dock fills the bar under the bar's widgets, so a second window over
// it took the clicks of one or the other. Every bar whose dock reaches past it
// reaches past itself in its own window, made that much deeper, whether it
// hides at times or not.
// Whether a point, in the dock's own coordinates, is on the dock: inside its
// box or, while the panel is open, over what it shows past the panel (an
// icon over its stand, a hanging hologram: `shownRects`, in the same
// coordinates), so pointing at those is not leaving the panel.
function pointOnDock(point, width, height, shownRects, open) {
    const x = Number(point && point.x), y = Number(point && point.y)
    if (x >= 0 && y >= 0 && x < Number(width) && y < Number(height))
        return true
    if (!open)
        return false
    for (const rect of shownRects || []) {
        if (rect && x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height)
            return true
    }
    return false
}

// How far along its edge KWin shows a panel's window from where Qt has it,
// in whole pixels: `state` is what Arch Dock answered about the window
// (nativePanelHostState), `asked` the place Qt had then. As before while the
// answer does not tell (a panel growing just now).
function alongShift(state, asked, edge, before) {
    const axis = edge === "left" || edge === "right" ? "y" : "x"
    if (!state || state.available !== true || state[axis] === undefined || !asked || asked[axis] === undefined)
        return Number(before) || 0
    const shift = Math.round(Number(state[axis]) - Number(asked[axis]))
    return isFinite(shift) ? shift : Number(before) || 0
}

// Whether something `length` long standing at `from` along a bar is for the
// most part on `span` ([from, to], null for none).
function onSpan(span, from, length) {
    if (!span || !(length > 0)) return false
    const middle = Number(from) + length / 2
    return middle > Number(span[0]) && middle < Number(span[1])
}

function barReachWanted(inBar, reachesPast) {
    return Boolean(inBar) && Boolean(reachesPast);
}

// How far a glow drawn over `glow` (its box, in the scene's coordinates, the
// scene standing at `sceneX`, `sceneY` in the dock) reaches out of the dock
// on the side at the screen's edge.
function glowPastEdgeSide(edge, glow, sceneX, sceneY, width, height) {
    if (!glow || !(glow.width > 0 && glow.height > 0))
        return 0;
    const left = Number(sceneX) + glow.x, top = Number(sceneY) + glow.y;
    const past = edge === "top" ? -top : edge === "left" ? -left
        : edge === "right" ? left + glow.width - Number(width) : top + glow.height - Number(height);
    return Math.max(0, past);
}

// How far a glow drawn over `glow` reaches past the ends of the bar, which
// runs from `start` to `end` along the scene: at the end it reaches further.
function glowPastEnds(vertical, glow, start, end) {
    if (!glow || !(glow.width > 0 && glow.height > 0))
        return 0;
    const from = vertical ? glow.y : glow.x;
    const to = from + (vertical ? glow.height : glow.width);
    return Math.max(0, Number(start) - from, to - Number(end));
}

// How far an icon reaches past its panel's inner side when grown by the
// magnification, swollen by its animation and moved by its hop, in pixels:
// the panel's thickness centred on the icons' row. `cell` is an icon's cell
// across the panel. The room is the same on both sides, so it is the same
// on every edge. A panel without a thickness yet counts as reached past.
function iconReachPast(thickness, cell, magnification, scale, shift) {
    const grown = Math.max(1, Number(magnification) || 1);
    const half = grown * ((Number(cell) || 0) / 2 * Math.max(1, Number(scale) || 1)
                          + Math.max(0, Number(shift) || 0));
    return Math.max(0, half - Math.max(0, Number(thickness) || 0) / 2);
}

// Where a free panel's widget goes in Plasma's widget area, for a place asked
// for on the screen: Plasma reports a widget's place on the screen, and its
// widget area starts below a top panel and beside a side one (origin, where
// the widget area's top left lies on the screen, wherever Plasma put it: on a
// right-to-left desktop it is not after a left panel). The widget is kept
// inside the area, as Plasma keeps its widgets out of its panels' room. A
// command from an older Arch Dock carries no space: its numbers were already
// in the widget area.
function freeTarget(requested, origin, space) {
    const x = Number(requested && requested.x) || 0;
    const y = Number(requested && requested.y) || 0;
    if (String(space || "") !== "screen")
        return { x: x, y: y };
    return { x: Math.max(0, x - (Number(origin && origin.x) || 0)),
             y: Math.max(0, y - (Number(origin && origin.y) || 0)) };
}

// Plasma's desktop makes a widget larger as it asks for more, but only one it
// holds a place for: one it had no room for, for all it asked at one moment,
// stays as it stands, and Plasma follows it no more, also when it then asks
// for less. Such a free panel is made as large as it needs and placed again,
// as Plasma does for the widgets it holds; Plasma follows it from then on.
// container is the desktop's own item holding the widget, layout its desktop.
// Returns whether the panel was placed again.
function takeDesktopRoom(container, layout, width, height) {
    if (!container || !layout || container.editMode
            || typeof layout.itemIsManaged !== "function" || typeof layout.positionItem !== "function"
            || (container.width >= width && container.height >= height)
            || layout.itemIsManaged(container))
        return false;
    container.width = Math.max(container.width, width);
    container.height = Math.max(container.height, height);
    layout.positionItem(container);
    return true;
}

// Whether the dock holds its Plasma panel shown: while Panel Studio edits it
// (the backend says so), the panel switched on and Arch Dock running.
function holdsPanelShown(inPlasmaPanel, studioEditing, visible, backendUp) {
    return Boolean(inPlasmaPanel) && studioEditing === true && visible !== false && backendUp === true;
}

// Whether Plasma is editing the panel the dock stands in: Plasma's edit
// mode, or the panel's own settings open (Plasma opens them inside its edit
// mode; they count alone too, should they ever open so).
function plasmaEditing(editMode, panelSettingsOpen) {
    return editMode === true || panelSettingsOpen === true;
}

// Whether the dock holds its Plasma panel's own drops off: always while it
// stands in a Plasma panel, but in Plasma's edit mode and panel settings.
function holdsPanelDropsOff(inPlasmaPanel, plasmaEditing) {
    return Boolean(inPlasmaPanel) && !plasmaEditing;
}

// Plasma's panel switch for drops: the nearest item above `item` that has
// it (appletRequestsInhibitDnD), or null.
function panelDropSwitch(item) {
    for (let parent = item ? item.parent : null; parent; parent = parent.parent) {
        if (parent.appletRequestsInhibitDnD !== undefined)
            return parent;
    }
    return null;
}

// Moves the hold from `held` to `wanted` (either may be null).
function holdDropSwitch(held, wanted) {
    if (held && held !== wanted)
        held.appletRequestsInhibitDnD = false;
    if (wanted)
        wanted.appletRequestsInhibitDnD = true;
}

// How far a row `overhang` longer than its panel is moved from the panel's
// middle, so that it stays where it stands while the panel grows: a panel
// grows away from the corner it stands at (`alignment`; a side panel's start
// is its lower corner), and to both sides alike in the middle.
function growthShift(overhang, vertical, alignment) {
    if (!(overhang > 0) || (alignment !== "start" && alignment !== "end"))
        return 0;
    return (alignment === "start") !== vertical ? overhang / 2 : -overhang / 2;
}

// Panel Studio's Length for the Plasma panel the dock stands in, under
// Plasma's own names, as Arch Dock keeps it (panelLengthChoice in
// PanelEdgeSize.h): "fit" (Fit content), "fill" (Fill) or "fixed" (Custom);
// "" outside a Plasma panel. The Fit content switch decides fitting, and
// until Arch Dock has answered a panel fits its content.
function plasmaLengthChoice(inPlasmaPanel, dynamic, lengthMode) {
    if (!inPlasmaPanel)
        return "";
    if (dynamic !== false)
        return "fit";
    return String(lengthMode || "").trim().toLowerCase() === "fill" ? "fill" : "fixed";
}

// What Plasma keeps free round the dock across the panel (its look's margins,
// the same at every thickness but the smallest): how much thicker the panel
// is than the dock in it. Between a new thickness and the dock's new size
// the difference says nothing; no margins are that large.
function plasmaMargin(panelThickness, dockAcross) {
    const margin = Number(panelThickness) - Number(dockAcross);
    return dockAcross > 0 && margin > 0 && margin <= 48 ? margin : 0;
}

// How thick the dock asks its Plasma panel to be: what its decoration wants
// (PanelScene.thicknessWanted) with Plasma's margins round it; 0 for no more
// than the thickness set, -1 while it is not known.
function thicknessAsked(known, wanted, margin) {
    if (!known || !(wanted >= 0))
        return -1;
    return wanted > 0 ? Math.ceil(wanted + Math.max(0, margin)) : 0;
}

// How long the dock asks its Plasma panel to be along the edge (its
// preferred length there), or -1 to ask nothing. Set to a length (Custom),
// Plasma holds the panel between the length set and the room Arch Dock
// gives it, as long as its widgets ask: the dock asks for its whole look at
// full size (`natural`), held to the screen's side, so the panel grows with
// its icons and they keep their size. Fitting its content it asks the same,
// also while its row is drawn smaller to fit the whole edge. Until it knows
// that, it asks for its look as drawn (`drawn`), as it does at Fill, where
// the panel runs the whole edge anyway.
function edgeLengthAsked(choice, drawn, natural, side) {
    if (choice === "fill")
        return drawn;
    if (choice !== "fixed" && choice !== "fit")
        return -1;
    if (!(natural > 0))
        return drawn;
    return side > 0 ? Math.min(natural, side) : natural;
}
