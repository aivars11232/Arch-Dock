.pragma library
.import "ContourFrames.js" as Frames
.import "DecorationCatalogue.js" as Catalogue
.import "PanelButtons.js" as Buttons

// A panel decoration as the scene the decoration lighting draws: every
// element in drawing order, each with its outline or stroke, its albedo (a
// colour, a gradient or a real material with its tint, relief and grain),
// the height profile its shape gives it (a cylinder for a round body, a dome
// for a pod, a tube for a cable or a twig, a bevelled plateau for a plate, a
// groove for a carving, folds for paper), how its surface answers light
// (metalness, roughness, a clear coat), whether it gives light (and into
// which group, so a group can pulse or blink on its own), and the viewer's
// colour choices. Geometry comes from ContourFrames.js, so a decoration fits
// every panel shape and faces into the screen on every edge.
//
// scene(decoration, path, halfWidth, slots, options) -> { hw, path, elements,
//     launcher, bounds, groups }
//   path: { points: [{x, y}], closed, outward }, in the panel's pixels;
//   halfWidth: half the plain band's width in pixels; slots: the icons'
//   places along the path (pixels of arc length); options: { choices,
//   step, phase }, `phase` the share (0 to 1) of the decoration's motion
//   loop to draw (motionLoop, motionFrames).
// choices: { light, lightFinish, main, mainFinish, palette, metal, material,
//   hue, saturation, brightness, thickness, relief }: every decoration can
//   change colour, and its body can be made of another material; empty means
//   as designed. `thickness` and `relief`: how many times as tall as designed
//   it stands, and how many times as deep its materials' relief and what is
//   carved into it are.

function paint(colour) {
    const c = String(colour || "#000000")
    if (/^#[0-9a-fA-F]{8}$/.test(c)) return { c: c.slice(0, 7), o: parseInt(c.slice(7, 9), 16) / 255 }
    return { c: c, o: 1 }
}

// Two colours multiplied, channel by channel.
function mix(a, b) {
    const pa = paint(a).c, pb = paint(b).c
    const channel = function(hex, k) { return parseInt(hex.slice(1 + 2 * k, 3 + 2 * k), 16) }
    let out = "#"
    for (let k = 0; k < 3; ++k) {
        const v = Math.round(channel(pa, k) * channel(pb, k) / 255).toString(16)
        out += v.length < 2 ? "0" + v : v
    }
    return out
}

function hexToHsl(hex) {
    const c = paint(hex).c
    const r = parseInt(c.slice(1, 3), 16) / 255, g = parseInt(c.slice(3, 5), 16) / 255, b = parseInt(c.slice(5, 7), 16) / 255
    const max = Math.max(r, g, b), min = Math.min(r, g, b), l = (max + min) / 2
    let h = 0, s = 0
    if (max !== min) {
        const d = max - min
        s = l > 0.5 ? d / (2 - max - min) : d / (max + min)
        h = max === r ? (g - b) / d + (g < b ? 6 : 0) : max === g ? (b - r) / d + 2 : (r - g) / d + 4
        h /= 6
    }
    return [h, s, l]
}

function hslToHex(h, s, l) {
    const f = function(n) {
        const k = (n + h * 12) % 12, a = s * Math.min(l, 1 - l)
        const v = Math.round(255 * (l - a * Math.max(-1, Math.min(k - 3, 9 - k, 1)))).toString(16)
        return v.length < 2 ? "0" + v : v
    }
    return "#" + f(0) + f(8) + f(4)
}

// Whether a colour is a white, a grey or black: next to nothing between its
// strongest and its weakest part. (Its HSL strength is high for any very pale
// tint, and its hue then means nothing.)
function colourless(hex) {
    const c = paint(hex).c
    const parts = [1, 3, 5].map(function(at) { return parseInt(c.slice(at, at + 2), 16) / 255 })
    return Math.max(...parts) - Math.min(...parts) < 0.06
}

// A light's colour moved to the chosen hue, keeping how bright it is; a
// white-hot or grey light stays as it is. A white, a grey or black has no hue
// to move to: the light loses its colour, as bright as the chosen one but no
// dimmer than it was made, as a dark blue gives a bright blue light too.
function recolourLight(hex, target) {
    if (!target || !hex) return hex
    const p = paint(hex)
    const hsl = hexToHsl(p.c)
    if (hsl[1] < 0.15 || hsl[2] > 0.96 || hsl[2] < 0.04) return hex
    const t = hexToHsl(target)
    const out = colourless(target) ? hslToHex(0, 0, Math.max(hsl[2], t[2]))
        : hslToHex(t[0], Math.min(1, Math.max(t[1], hsl[1] * 0.8)), hsl[2])
    if (p.o >= 1) return out
    const alpha = Math.round(p.o * 255).toString(16)
    return out + (alpha.length < 2 ? "0" + alpha : alpha)
}

// The same for a light wholly of the chosen colour: a pale one no paler than
// it, though neither so dark nor so pale that its colour is lost.
function wholeLight(hex, target) {
    const made = recolourLight(hex, target)
    if (colourless(target) || colourless(made)) return made
    const own = hexToHsl(made), most = Math.max(0.45, Math.min(0.65, hexToHsl(target)[2]))
    return hslToHex(own[0], own[1], Math.min(own[2], most)) + made.slice(7)
}

// The chosen main colour as hue (degrees), strength and brightness (HSV).
function mainColour(hex) {
    const c = paint(hex).c
    const r = parseInt(c.slice(1, 3), 16) / 255, g = parseInt(c.slice(3, 5), 16) / 255, b = parseInt(c.slice(5, 7), 16) / 255
    const max = Math.max(r, g, b), min = Math.min(r, g, b)
    return { hue: hexToHsl(c)[0] * 360, saturation: max > 0 ? (max - min) / max : 0, value: max }
}

// How light a colour is, 0 to 1.
function lightness(hex) {
    const c = paint(hex).c
    return (0.299 * parseInt(c.slice(1, 3), 16) + 0.587 * parseInt(c.slice(3, 5), 16) + 0.114 * parseInt(c.slice(5, 7), 16)) / 255
}
// A bar's buttons in the viewer's own colours (`pieces`, in the order of the
// elements' `owner`: `colour` for the button, `symbolColour` for what is on it
// and the light it gives). The button's metal rim stays metal: its colour is
// that of what its symbol lies on, everything else of it as much lighter or
// darker than that as it was made. One of nothing but metal is coloured whole.
// A picture is no symbol: it keeps the colours it has.
function givesLight(e) { return e.emissive > 0 || !!e.glow || !!e.lens || !!e.flame }
function takesSymbolColour(e) { return e.kind === "icon" ? e.icon !== "picture" : givesLight(e) }
function buttonPlates(own) {
    // (A gloss or a shadow drawn over it, half seen through, is none; what all
    // the rest lies on is, as a bubble.)
    const made = own.filter(function(e) { return e.kind !== "icon" && !givesLight(e) && !e.opens && !(e.albedo && e.albedo.alpha < 0.7)
        && !(e.opacity <= 0.7 && e !== own[0]) })
    const plain = made.filter(function(e) { return !(e.metal > 0.5) })
    return plain.length ? plain : made
}
// Whether these rings hold a point, one within another being a hole in it.
function holds(rings, x, y) {
    let inside = false
    for (const ring of rings || []) for (let i = 0, j = ring.length - 1; i < ring.length; j = i++)
        if ((ring[i][1] > y) !== (ring[j][1] > y)
                && x < (ring[j][0] - ring[i][0]) * (y - ring[i][1]) / (ring[j][1] - ring[i][1]) + ring[i][0]) inside = !inside
    return inside
}
// What of these elements lies under the middle of a button's icon, from the
// lowest up.
function underIcon(icon, elements) {
    const points = icon ? [].concat(...icon.rings) : []
    if (!points.length) return []
    const middle = [0, 1].map(function(k) {
        const all = points.map(function(p) { return p[k] })
        return (Math.min(...all) + Math.max(...all)) / 2 })
    return elements.filter(function(e) { return e !== icon && !e.opens && holds(e.rings, middle[0], middle[1]) })
}
// The one of a button's `plates` its symbol lies on, the uppermost there. (The
// claws that hold an orb are drawn after it.)
function buttonFace(own, plates) {
    const under = underIcon(own.find(function(e) { return e.kind === "icon" }), plates)
    return under.length ? under[under.length - 1] : plates[plates.length - 1]
}
function colourButtons(elements, pieces) {
    pieces.forEach(function(piece, k) {
        if (!piece.colour && !piece.symbolColour) return
        const own = elements.filter(function(e) { return e.owner === k })
        if (piece.symbolColour) for (const e of own.filter(takesSymbolColour)) {
            const chosen = paint(piece.symbolColour).c
            // (Not a panel's rainbow over it.)
            e.lightFinish = undefined
            // A flame is as bright as it burns, only its hue is another.
            if (e.flame) {
                e.glow = recolourLight(e.glow, chosen)
                if (!colourless(chosen)) e.flameHue = hexToHsl(chosen)[0] * 360
                continue
            }
            if (e.glow) e.glow = chosen
            if (e.lens) e.lens.colour = chosen
            e.albedo = { colour: chosen, alpha: e.albedo && e.albedo.alpha !== undefined ? e.albedo.alpha : 1 }
        }
        if (!piece.colour) return
        const chosen = mainColour(piece.colour)
        const coloured = buttonPlates(own)
        const light = function(e) { return e.albedo && e.albedo.colour ? lightness(e.albedo.colour) : null }
        const face = buttonFace(own, coloured), plain = coloured.map(light).filter(function(own) { return own !== null })
        const under = face && light(face) !== null ? light(face) : plain.pop()
        for (const e of coloured) {
            // One that was seen through shows the colour it was given.
            if (e.opacity < 0.9) e.opacity = 0.9
            // No finish or shift of the panel's goes over its own colour.
            e.finish = e.adjust = undefined
            const other = light(e), share = other === null || under === undefined ? 1 : Math.pow((other + 0.08) / (under + 0.08), 0.5)
            e.recolour = Object.assign({}, chosen, { value: Math.max(0, Math.min(1, chosen.value * Math.max(0.5, Math.min(1.5, share)))) })
        }
    })
}

// The colour of an element on average, as the viewer has it, each part 0 to 1:
// under a finish of all the rainbow's colours the one so far `along` the band
// (0 to 1), as DecorationLighting lays them.
function seenColour(e, along) {
    const parts = function(hex) {
        const c = paint(hex).c
        return [1, 3, 5].map(function(at) { return parseInt(c.slice(at, at + 2), 16) / 255 }) }
    const made = function(hue, saturation, value) {
        const l = value * (1 - saturation / 2)
        return parts(hslToHex(hue - Math.floor(hue), l > 0 && l < 1 ? (value - l) / Math.min(l, 1 - l) : 0, l)) }
    const own = e.albedo.texture ? Catalogue.textureColours[e.albedo.texture] || "#808080" : e.albedo.gradient ? e.albedo.gradient[0] : e.albedo.colour
    let seen = e.recolour ? made(e.recolour.hue / 360, e.recolour.saturation, e.recolour.value)
        : parts(e.albedo.texture && e.albedo.tint ? mix(own, e.albedo.tint) : own)
    if (e.adjust) {
        const c = mainColour(own)
        seen = made((c.hue + e.adjust.hue) / 360, Math.min(1, c.saturation * e.adjust.saturation), Math.min(1, c.value * e.adjust.brightness))
    }
    const at = along || 0, light = 0.3 * seen[0] + 0.59 * seen[1] + 0.11 * seen[2], level = Math.min(1, light * 1.25)
    const pale = function(from, most) { return Math.max(0, light - from) / (1 - from) * most }
    if (e.finish === "rainbow" || e.finish === "metallic-rainbow")
        return made(at * 1.1 + 0.06 * Math.sin(2 * Math.PI * at), 0.85, 1).map(function(v) {
            return e.finish === "rainbow" ? (v + (1 - v) * pale(0.8, 0.5)) * level : v * (0.55 + 0.45 * level) })
    if (e.lightFinish === "rainbow")
        return made(at * 1.1, 0.85, 1).map(function(v) { return v + (1 - v) * pale(0.85, 0.7) })
    return seen
}
// How bright a colour is to the eye, and how well two such can be told apart
// (1 not at all, 21 black on white).
function brightness(parts) {
    const line = parts.map(function(v) { return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) })
    return 0.2126 * line[0] + 0.7152 * line[1] + 0.0722 * line[2]
}
function contrast(a, b) { return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05) }
// A button's symbol is to be told from what it lies on, whatever colour or
// material the viewer has given that: where the look's own no longer is, it is
// dark on what is light and light on what is dark. (A light on a dark ground is
// seen in any case; a colour chosen for the symbol stays.)
function keepSymbolsSeen(elements, pieces, choices, path) {
    const panel = !!choices.main || !!choices.material || !!(choices.palette && choices.palette.length)
        || /rainbow$/.test(choices.mainFinish || "")
    const line = path.points, box = [Math.min, Math.max].map(function(most) {
        return ["x", "y"].map(function(k) { return line.reduce(function(so, p) { return most(so, p[k]) }, line[0][k]) }) })
    const wide = box[1][0] - box[0][0], high = box[1][1] - box[0][1], way = wide >= high ? 0 : 1
    pieces.forEach(function(piece, k) {
        const own = elements.filter(function(e) { return e.owner === k }), icon = own.find(function(e) { return e.kind === "icon" })
        if (piece.symbolColour || !icon || icon.icon !== "shape"
                || !(piece.colour || panel && own.some(function(e) { return e.bodyMaterial }))) return
        const reach = [].concat(...icon.rings).map(function(p) { return p[way] })
        const along = ((Math.min(...reach) + Math.max(...reach)) / 2 - box[0][way]) / Math.max(1, wide, high)
        const ground = underIcon(icon, own).reduce(function(under, e) {
            const over = seenColour(e, along), share = (e.opacity === undefined ? 1 : e.opacity) * (e.albedo.alpha === undefined ? 1 : e.albedo.alpha)
            return under ? under.map(function(v, at) { return v + (over[at] - v) * share }) : over }, null)
        if (!ground) return
        const under = brightness(ground), light = brightness([0.96, 0.95, 0.92]), dark = brightness([0.09, 0.075, 0.06])
        if (contrast(brightness(seenColour(icon, along)), under) >= 3 || icon.glow && under < 0.18) return
        const lighter = contrast(light, under) > contrast(dark, under)
        Object.assign(icon, { albedo: { colour: lighter ? "#f5f2eb" : "#17130f", alpha: 1 }, metal: 0, rough: 0.45, coat: 0,
                              emissive: lighter ? 0.45 : 0, glow: null, group: "", lightFinish: undefined })
    })
}

// How far a decoration's halo and its shadow reach past it, in half-widths.
const haloReach = 1.4
// The metals a trim can be swapped for.
const METALS = ["polished-gold", "bright-gold", "yellow-gold", "gold-leaf", "white-gold", "rose-gold", "red-gold",
                "silver", "brushed-platinum", "polished-copper"]
function isMetal(id) { return METALS.indexOf(String(id || "")) >= 0 }

// What stands on a hilt in a bar - its application launcher, the button of
// Plasma's power widget - are round pieces of it, each shaped as its icon in
// one of these ways (IconPicture's hiltPieceOf and launcherPieceOf): the icon
// "whole", its "shape" in the hilt's metal, or a picture cut "round" (a face)
// is the piece itself; any other lies on a plate, "light" or "dark", or as a
// light "symbol" on a dark one.
const PIECES = ["whole", "shape", "round"]
function isPiece(kind) { return PIECES.indexOf(kind) >= 0 }
const pieceGap = 0.16
// How large they are, in half-widths: as on a band made for the icons (`icon`:
// how large those are), however much wider than that this one is; those coming
// out of another as large as it (`hiltRadius`).
function pieceSize(decoration, choices) {
    const place = decoration && decoration.hilt ? decoration.hilt.launcher : null, size = place ? Number(place.size) : 0
    const own = choices && choices.hiltRadius > 0 ? 2 * choices.hiltRadius : choices && choices.icon > 0 ? size * choices.icon / 1.7 : size
    return own > 0.999 * size ? size : own
}
// From the middle of one to the next one's, in half-widths.
function pieceStep(decoration, choices) {
    const size = pieceSize(decoration, choices)
    return size > 0 ? size + pieceGap : 0
}
// The parts that make piece `k`, `share` times as large as the decoration has
// them, with the icon that counts to, `away` along the band from where it has
// its launcher, and the neck joining two.
function pieceParts(decoration, k, piece, place, away, share) {
    // One that is its icon itself is laid on a plate to be given a colour, a
    // picture so large that a ring of that is seen round it.
    const own = String(piece.kind || "light"), kind = !piece.colour || !isPiece(own) ? own : own === "shape" ? "symbol" : "dark"
    const framed = kind === "dark" && isPiece(own)
    return decoration.contour.parts.filter(function(part) {
        return part.launcher === (isPiece(kind) ? "whole" : "plate")
    }).map(function(part) {
        const picture = part.kind === "icon", size = Number(part.w) * (framed && picture ? 1.2 : 1) * share
        return Object.assign({}, part, place, { s: (Number((place || part).s) || 0) + away, piece: k, pieceKind: framed && picture ? own : kind },
                             framed && picture || share < 1 ? { w: size, h: size } : ({}), own === "round" && picture ? { r: size / 2 } : ({}))
    })
}
function neck(at, s) {
    return { kind: "box", at: at, s: s, w: pieceGap + 0.2, h: 0.46, r: 0.05, material: { id: "brushed-platinum" },
             shade: "cylinder", z: "front" }
}

// Where a decoration has the one at its hilt's end.
function endPiece(decoration) {
    return Number(decoration.contour.parts.find(function(part) { return typeof part.launcher === "string" }).s)
}
// The decoration with those on its hilt (`choices.hiltPieces`, {icon, kind}
// each, from where the bar starts on): the hilt is longer by a step for each
// past the first, past its end at the band's start, or both ways from its
// middle. Where each stands is told as the launcher's place is (`pieces`).
function withPieces(decoration, choices) {
    const pieces = choices && choices.hiltPieces || []
    const hilt = decoration ? decoration.hilt : null, place = hilt ? hilt.launcher : null
    if (!hilt) return Buttons.put(decoration, choices)
    if (!pieces.length || !place) return decoration
    // (On a wider band they are smaller, and the hilt shorter by that much.)
    const size = pieceSize(decoration, choices), share = size / Number(place.size), less = Number(place.size) - size
    const step = pieceStep(decoration, choices), middle = hilt.at === "middle"
    const row = (pieces.length - 1) * step, longer = row - less, near = middle ? -row / 2 : less / 2 - row
    const parts = []
    let placed = false
    for (const part of decoration.contour.parts) {
        if (part.launcher === false) continue
        if (typeof part.launcher !== "string") {
            const s = Number(part.s) || 0
            // What holds a piece at the hilt's end goes no farther than its middle.
            const past = !middle && less > 0 && part.launcher === true ? endPiece(decoration) + less / 2 - (s - Number(part.w) / 2) : 0
            parts.push(past > 0 ? Object.assign({}, part, { s: s + past / 2, w: Number(part.w) - past })
                : !middle || part.at !== "middle" || longer === 0 ? part
                : s !== 0 ? Object.assign({}, part, { s: s + (s > 0 ? longer : -longer) / 2 })
                : Object.assign({}, part, { w: Number(part.w) + longer }))
            continue
        }
        if (placed) continue
        placed = true
        pieces.forEach(function(piece, k) {
            const away = near + k * step
            if (k > 0 && !middle) parts.push(neck(part.at, (Number(part.s) || 0) + away - step / 2))
            for (const own of pieceParts(decoration, k, piece, null, away, share)) parts.push(own)
        })
    }
    return Object.assign({}, decoration, {
        room: decoration.room && !middle ? [decoration.room[0] + longer].concat(decoration.room.slice(1)) : decoration.room,
        hilt: Object.assign({}, hilt, { mouth: hilt.mouth + (middle ? longer / 2 : 0),
            cap: hilt.cap > 0 ? hilt.cap + longer : hilt.cap,
            launcher: Object.assign({}, place, { size: size, pieces: pieces.map(function(piece, k) {
                return Number(place.at) + k * step - (middle ? row / 2 : less / 2) }) }) }),
        contour: Object.assign({}, decoration.contour, { parts: parts })
    })
}
// The parts of a hilt nothing stands on.
function partsFor(decoration) {
    const parts = decoration && decoration.contour && decoration.contour.parts
    if (!parts || parts.some(function(part) { return part.piece !== undefined })
            || !parts.some(function(part) { return part.launcher !== undefined })) return decoration
    return Object.assign({}, decoration, { contour: Object.assign({}, decoration.contour, {
        parts: parts.filter(function(part) { return !part.launcher }) }) })
}

// The buttons that come out of the one on a hilt (Plasma's power widget has
// several), alone: `choices.hiltButtons`, as `hiltPieces` are, the first next
// to the hilt's, along a path starting at the middle of the hilt's.
function buttonsOut(decoration, choices) {
    const buttons = choices && choices.hiltButtons || [], step = pieceStep(decoration, choices)
    if (decoration && !decoration.hilt) return Buttons.comingOut(decoration, choices)
    if (!buttons.length || !(step > 0)) return decoration
    const parts = [], share = pieceSize(decoration, choices) / Number(decoration.hilt.launcher.size)
    buttons.forEach(function(button, k) {
        if (!choices.hiltApart) parts.push(neck("start", (k + 0.5) * step))
        for (const own of pieceParts(decoration, k, button, { at: "start", s: 0 }, (k + 1) * step, share)) parts.push(own)
    })
    return { id: decoration.id,
             contour: { outer: { base: 0.4 }, inner: { base: 0.4 }, body: { fill: "none" }, parts: parts,
                        colours: decoration.contour.colours } }
}
// How far apart the middles of those are, in half-widths, `radius` large and
// one over another (`down`) or side by side; and whether a wand makes them.
function buttonStep(decoration, radius, down) {
    return decoration && !decoration.hilt ? Buttons.outStep(decoration, radius, down) : pieceStep(decoration, { hiltRadius: radius })
}
// Where a bar's launcher and its power button stand on a decoration that is no
// blade (`hold` as PanelButtons.placesFor has it): { at, conjures, far }; null for
// a blade and for none.
function buttonsOn(decoration, hold) {
    const pieces = [{ kind: "symbol", button: false }, { kind: "symbol", button: true }]
    const hilt = decoration && !decoration.hilt ? Buttons.put(decoration, { hiltPieces: pieces, hiltHold: hold }).hilt : null
    return hilt ? { at: hilt.at, conjures: hilt.conjures === true, far: hilt.far === true } : null
}
// The same on a skin along a bar (its theme's `slice` and `region` for what
// stands on it), as the hilt of a decoration that has them.
function buttonsOnSkin(skin, slice, region, choices) {
    const half = Number(slice.sourceRect.height) / 2, start = Number(region.rect.x) - Number(slice.sourceRect.x || 0)
    return Buttons.onSkin(skin, Number(slice.fixedStart || 0) / half, start / half, choices)
}
// The same on a panel's own band, with no decoration.
function buttonsOnBand(size, gap, choices) { return Buttons.onBand(size, gap, choices) }
// How far past a bar the buttons on a decoration reach into the screen, in
// half-widths of its band; `room`: how far the bar does.
function buttonsPastBar(decoration, choices, out, room) {
    return decoration && !decoration.hilt ? Buttons.pastBar(decoration, Object.assign({}, choices, { out: out, room: { out: room } })) : 0
}
// The scroll over the buttons on a decoration, grown with those that come out of
// one (PanelButtons.scrollOut), in half-widths of its band; null for none.
function buttonScroll(decoration, scroll) { return decoration && !decoration.hilt ? Buttons.scrollOut(decoration, scroll) : null }
function conjuresButtons(decoration) { return Buttons.conjures(decoration) }
// What a decoration (or a skin), with the viewer's choices for it, gives its
// buttons itself: the surfaces of what a symbol lies on and of the symbol,
// for DecorationBaker.colourOf to tell their colours; null for no decoration.
function buttonSurfaces(id, choices) {
    const own = Object.assign({}, choices, { hiltButtons: [{ kind: "symbol", button: true }], hiltPieces: null, hiltRadius: 0.9, down: true })
    const decoration = hiltAsAsked(buttonsOut(Catalogue.decoration(String(id || "")) || null, own), own)
    if (!decoration) return null
    const made = scene(decoration, { points: [{ x: 0, y: 0 }, { x: 0, y: -80 }], closed: false }, 24, [], { choices: own }).elements
        .filter(function(e) { return e.owner === 0 })
    const surface = function(e) {
        if (!e || !e.albedo) return null
        return { albedo: e.albedo.gradient ? { colour: e.albedo.gradient[0] } : e.albedo, recolour: e.recolour, adjust: e.adjust }
    }
    return { button: surface(buttonFace(made, buttonPlates(made))), symbol: surface(made.filter(function(e) { return e.kind === "icon" }).pop()) }
}
// Where a bar's buttons are drawn (PanelButtons.put) on the path a decoration
// was laid on, which lies on `asked`, the bar's own: each in the bar's order
// as { at, away, x, y, size }, `away` along the bar from that end of it, or
// from the hilt's place in its middle; the scroll over them that grows with
// those that come out (`scroll`, as `put` has it, in half-widths, or null); and
// how far in from each end (`hold`) they reach. In pixels. Null for none. (`cutBy`: how far in from the bar's ends the
// path was to start and end. One too short for that starts sooner, and a bar
// that held no more room than there is so would never be long enough.)
function buttonPlaces(decoration, laid, asked, halfWidth, cutBy) {
    const hilt = decoration ? decoration.hilt : null, points = laid && laid.points || []
    if (!hilt || !hilt.handle || laid.closed === true || points.length < 2) return null
    const first = points[0], last = points[points.length - 1], ends = asked.points
    const total = Math.hypot(last.x - first.x, last.y - first.y)
    if (!(total > 0)) return null
    const dx = (last.x - first.x) / total, dy = (last.y - first.y) / total
    const cut = { start: Math.hypot(first.x - ends[0].x, first.y - ends[0].y),
                  end: Math.hypot(last.x - ends[ends.length - 1].x, last.y - ends[ends.length - 1].y) }
    return {
        pieces: hilt.pieces.map(function(piece) {
            const s = piece.s * halfWidth, along = piece.at === "start" ? s : total - s
            return { at: piece.at, s: piece.s, away: s + cut[piece.at], size: piece.size * halfWidth,
                     x: first.x + dx * along + piece.aside * halfWidth, y: first.y + dy * along + piece.drop * halfWidth }
        }),
        scroll: hilt.scroll || null,
        hold: { start: hilt.hold.start !== null ? hilt.hold.start * halfWidth + (cutBy || cut).start : 0,
                end: hilt.hold.end !== null ? hilt.hold.end * halfWidth + (cutBy || cut).end : 0 }
    }
}

// The hull there that grows into the heads on it (PanelButtons.hullAtRest),
// null for any other look.
function hullOf(decoration, laid, asked, halfWidth) {
    if (!decoration.contour || !decoration.contour.neck || laid.closed === true) return null
    const points = laid.points, start = asked.points[0], end = asked.points[asked.points.length - 1], last = points[points.length - 1]
    const far = function(p) { return Math.hypot(p.x - start.x, p.y - start.y) }
    return Buttons.hullAtRest(decoration.contour, halfWidth, far(points[0]), far(last), 0, far(end))
}

// The decoration as it is drawn along a bar (`bar`, none for any other panel:
// { full: whether it holds something that stands inside the look or hangs from
// it, widgets or its icons; icon, away: how
// large the icons are that hang beside it, and how far their middles are from
// its line, 0 where they stand on it, in pixels; wider: how many times as wide
// as usual the band is made; rise: how far from its line they were on the usual
// one, in halves of an icon's size }). `hung`: those icons, in
// half-widths of the band (`places`: how far apart they hang, the room each has
// before it), once that is known, for PanelButtons to grow their shoots.
function alongBar(decoration, bar, halfWidth, slots) {
    if (!decoration || !bar) return decoration
    const own = decoration.bar || ({}), hangs = bar.away > 0 && halfWidth > 0, radius = hangs ? bar.icon / 2 / halfWidth : 0
    const contour = Object.assign({}, decoration.contour, own.contour, bar.full ? own.full : null)
    // (No tendril of a vine's is where an icon hangs.)
    const places = (slots || []).slice().sort(function(a, b) { return a - b })
    if (hangs && contour.lines) contour.lines = contour.lines.map(function(line) {
        return line.kind === "tendrils" ? Object.assign({}, line, { avoid: 2 * radius }) : line })
    return Object.assign({}, decoration, { contour: contour, wider: bar.wider || 1, hung: !hangs ? undefined : { radius: radius, away: bar.away / halfWidth, rise: bar.rise,
        rooms: places.map(function(at, k) { return k > 0 ? Math.max(0, (at - places[k - 1]) / halfWidth - 2 * radius) : 2 * radius }) } })
}

// A decoration held by its outer side (`heldAtEdge` in the catalogue: a
// banner's pole), as it is drawn along a screen's edge: that side lies at the
// edge and the other one, its fringe, hangs into the screen. Any other look,
// and one on a free panel, stays as it is.
function atEdge(decoration, onEdge) {
    if (!decoration || !decoration.heldAtEdge || !onEdge) return decoration
    const other = { outer: "inner", inner: "outer" }, contour = decoration.contour
    const exchanged = function(list, key) {
        return (list || []).map(function(one) {
            return other[one[key]] ? Object.assign({}, one, { [key]: other[one[key]] }) : one })
    }
    return Object.assign({}, decoration, { contour: Object.assign({}, contour, {
        outer: contour.inner, inner: contour.outer,
        layers: exchanged(contour.layers, "side"), lines: exchanged(contour.lines, "side"), parts: exchanged(contour.parts, "on") }) })
}

// From where a decoration is lit along a screen's edge ({ x, y }: from the
// left 1 or the right -1, from above 1 or below -1), null as anywhere else.
// The bright streak down a tube of black gloss (`streakAtEdge` in the
// catalogue) lies on the side the light comes from: at the edge.
function lightAtEdge(decoration, outward) {
    if (!decoration || !decoration.streakAtEdge || !outward) return null
    return { x: outward.x < 0 ? -1 : 1, y: outward.y < 0 ? -1 : 1 }
}

// The decoration as its hilt is asked for.
function hiltAsAsked(decoration, choices) { return turned(withPieces(decoration, choices), choices) }

// The decoration with its hilt at the panel's other end (`choices.hiltEnd`
// "end"): a blade of light designed coming out of a hilt at its start, its
// parts and ends in each other's place. Any other decoration, one with its
// hilt in the middle or a bar's buttons on it (`handle`) too, is the same
// either way round.
function turned(decoration, choices) {
    const hilt = decoration ? decoration.hilt : null
    if (!hilt || hilt.handle || hilt.at !== "start" || !choices || choices.hiltEnd !== "end") return decoration
    const contour = decoration.contour, ends = contour.ends || ({})
    const other = { start: "end", end: "start" }
    return Object.assign({}, decoration, {
        room: (decoration.room || []).slice().reverse(),
        hilt: Object.assign({}, hilt, { at: "end" }),
        contour: Object.assign({}, contour, {
            ends: Object.assign({}, ends, { start: ends.end, end: ends.start }),
            parts: (contour.parts || []).map(function(part) {
                return other[part.at] ? Object.assign({}, part, { at: other[part.at] }) : part })
        })
    })
}

// The decoration with the viewer's palette, metal and body material applied
// to its data.
function withChoices(decoration, choices) {
    decoration = partsFor(decoration)
    if (!choices) return decoration
    if (choices.material && Catalogue.material(choices.material) && decoration.material)
        decoration = Object.assign({}, decoration, { material: { id: String(choices.material) } })
    const contour = JSON.parse(JSON.stringify(decoration.contour))
    if (choices.palette && choices.palette.length) {
        if (contour.segments && contour.segments.colours) contour.segments.colours = choices.palette.slice()
        for (const line of contour.lines || []) if (line.colours && line.colours.length > 2) line.colours = choices.palette.slice()
        // (A bar's button in one of those colours.)
        for (const part of contour.parts || []) if (part.material && part.material.swatch >= 0)
            part.material.tint = choices.palette[part.material.swatch % choices.palette.length]
    }
    const swapMetal = function(spec) {
        return spec && spec.id && isMetal(spec.id) && choices.metal ? Object.assign({}, spec, { id: choices.metal }) : spec
    }
    if (choices.metal) {
        for (const part of contour.parts || []) {
            part.material = swapMetal(part.material)
            // A symbol laid in the metal of a trim is of the same.
            if (part.symbol && isMetal(part.symbol.metal)) Object.assign(part.symbol, Buttons.inlay({ id: choices.metal }))
        }
        for (const layer of contour.layers || []) layer.material = swapMetal(layer.material)
    }
    // A body material chosen on purpose stays what it is; the metal choice
    // is for the trims.
    return Object.assign({}, decoration, { contour: contour,
                                           material: choices.material ? decoration.material : swapMetal(decoration.material) })
}

// The material pictures kept with see-through edges, as PNG.
const PNG_PICTURES = ["log-end", "log-end-pale", "leaf-oak", "leaf-round", "leaf-plane", "leaf-vine", "leaf-ivy"]

// What a stand wears to look like a panel wearing this decoration (a stand
// whose look is Same as the panel): the body's material picture (a file in
// the materials folder, empty for a body without one), its tint, metal and
// roughness, and the colour of the decoration's lights for the stand's
// glow, all as the viewer's choices make them.
function standFinish(id, choices) {
    const entry = Catalogue.decoration(String(id || ""))
    if (!entry) return null
    const chosen = choices || ({})
    const decoration = withChoices(entry, chosen)
    const colours = (decoration.contour || {}).colours || {}
    const spec = decoration.material || null
    const material = spec && spec.id ? Catalogue.material(spec.id) : null
    const texture = material && material.texture ? String(material.texture) : ""
    const main = typeof chosen.main === "string" && chosen.main.length ? chosen.main : ""
    return {
        texture: texture.length ? "deco-" + texture + (PNG_PICTURES.indexOf(texture) >= 0 ? ".png" : ".jpg") : "",
        tint: main || (spec && spec.tint) || (material && material.tint)
            || (texture.length ? "#ffffff" : String(colours.body || "#808080")),
        metal: material ? Number(material.metal || 0) : 0,
        rough: material && material.rough !== undefined ? Number(material.rough) : 0.6,
        light: typeof chosen.light === "string" && chosen.light.length ? chosen.light : String(colours.light || "")
    }
}

function round1(v) { return Math.round(v * 10) / 10 }
// An outline's own points, close together, are kept finer: a tenth of a pixel
// off, one turns the way of a smooth curve, and what is polished shows it.
function round2(v) { return Math.round(v * 100) / 100 }

// The places along the path closest to the given points (icon centres), as
// arc lengths.
function slotsOnPath(path, centres) {
    const points = (path && path.points) || []
    const closed = path && path.closed === true
    const list = closed && points.length > 1 ? points.concat([points[0]]) : points
    const at = [0]
    for (let i = 1; i < list.length; ++i)
        at.push(at[i - 1] + Math.hypot(list[i].x - list[i - 1].x, list[i].y - list[i - 1].y))
    const result = []
    for (const c of centres || []) {
        let best = Infinity, place = 0
        for (let i = 1; i < list.length; ++i) {
            const a = list[i - 1], b = list[i]
            const dx = b.x - a.x, dy = b.y - a.y, len2 = dx * dx + dy * dy
            const u = len2 > 0 ? Math.max(0, Math.min(1, ((c.x - a.x) * dx + (c.y - a.y) * dy) / len2)) : 0
            const px = a.x + dx * u, py = a.y + dy * u
            const d = Math.hypot(c.x - px, c.y - py)
            if (d < best) { best = d; place = at[i - 1] + (at[i] - at[i - 1]) * u }
        }
        result.push(place)
    }
    return result
}

// Which animation group an element's light belongs to. Stars come in two
// groups that twinkle out of step.
function lightGroup(kind, index, blinking) {
    if (kind === "stars") return index % 2 === 0 ? "stars" : "starsB"
    if (kind === "lightning") return "arcs"
    if (blinking && ["chips", "windows", "widgets", "slats", "dots", "segment"].indexOf(kind) >= 0)
        return index % 2 === 0 ? "blinkA" : "blinkB"
    return "lights"
}

// The kinds of animation that move a decoration's shape or picture, drawn
// as a loop of frames; the others (pulse, flicker, twinkle, blink, crackle)
// brighten and dim its lights as they are.
var MOTIONS = ["waves", "drift", "flow", "sway", "walk", "spin", "cycle"]
// The footprints a walk sets down before it starts again at the first.
var STRIDES = 6

// How long one turn of a moving kind takes as designed (seconds).
function motionSeconds(animation) {
    if (animation.kind === "walk") return Math.max(0.1, Number(animation.period) || 0.45) * STRIDES
    if (animation.speed !== undefined) return 1 / Math.max(0.01, Number(animation.speed) || 0.01)
    return Math.max(0.1, Number(animation.period) || 4)
}

function movingKinds(decoration) {
    return ((decoration && decoration.animation) || []).filter(function(a) { return MOTIONS.indexOf(a.kind) >= 0 })
}

// One loop of a decoration's motion (seconds; 0 when nothing moves): every
// moving kind turns once in it, so the loop meets itself; its length is
// the kinds' own lengths averaged.
function motionLoop(decoration) {
    const kinds = movingKinds(decoration)
    if (!kinds.length) return 0
    let total = 0
    for (const a of kinds) total += motionSeconds(a)
    return Math.round(total / kinds.length * 100) / 100
}

// The frames a loop is drawn in: twelve, twice as many for spinning arcs,
// which move farther from frame to frame, and up to three times as many for a
// line of light that runs on in waves: it is seen twice where it moves
// farther aside than it is wide.
function motionFrames(decoration) {
    const kinds = movingKinds(decoration)
    if (!kinds.length) return 0
    const moves = function(kind) { return kinds.some(function(a) { return a.kind === kind }) }
    let times = moves("spin") ? 2 : 1
    if (moves("flow")) for (const line of decoration.contour && decoration.contour.lines || []) {
        if (line.kind !== "wave") continue
        const period = Number(line.period) || 3, steep = 2 * Math.PI * (Number(line.amp) || 0.3) / period
        times = Math.max(times, Math.min(3, Math.ceil(period / 12 * steep / Math.hypot(1, steep) / (Number(line.width) || 0.08))))
    }
    return 12 * times
}

// Each moving kind's angle at `phase` (0 to 1 through the loop), for the
// decoration engine (ContourFrames.flatDecoration's `motion`).
function motionAt(decoration, phase) {
    const kinds = movingKinds(decoration)
    if (!kinds.length || phase === undefined || phase === null || !isFinite(Number(phase))) return null
    const angle = 2 * Math.PI * (Number(phase) - Math.floor(Number(phase)))
    const motion = ({ strides: STRIDES })
    for (const a of kinds) {
        motion[a.kind] = angle
        if (a.kind === "sway") {
            motion.swayAmount = Math.max(0, Number(a.amount) || 0.1)
            motion.swayMode = a.mode === "float" ? "float" : "swing"
        }
    }
    return motion
}

// The kinds of animation that brighten and dim a decoration's lights as they
// are (the rest move it, and are drawn in its frames).
var LIGHT_KINDS = ["pulse", "flicker", "twinkle", "blink", "crackle"]
function lightAnimations(decoration) {
    const list = decoration && decoration.animation ? decoration.animation : []
    return list.filter(function(a) { return LIGHT_KINDS.indexOf(a.kind) >= 0 })
}

// The groups of lights each of them brightens and dims.
var LIT_GROUPS = { pulse: ["lights", "blinkA", "blinkB"], flicker: ["lights"], twinkle: ["stars", "starsB"],
                   blink: ["blinkA", "blinkB"], crackle: ["arcs"] }
function reaches(animation, group) { return (LIT_GROUPS[animation.kind] || []).indexOf(group) >= 0 }

// Whether light animations reach any of these groups.
function lightsReached(animations, groups) {
    for (const animation of animations || [])
        for (let k = 0; k < groups.length; ++k)
            if (reaches(animation, groups[k])) return true
    return false
}

// The groups a worked-out scene's lights are drawn in, as the lighting makes
// their pictures: lights in no group go with "lights", but on a flat panel
// (not a `solid`) one that gives no halo either is part of the still picture.
function lightGroups(worked, solid) {
    const groups = worked.plasma ? ["lights"] : []
    for (const e of worked.elements) {
        const group = e.group || (e.glow || (solid && e.emissive > 0) ? "lights" : "")
        if (group && groups.indexOf(group) < 0) groups.push(group)
    }
    return groups
}

// Whether a decoration's animation shows on a panel, with the viewer's
// choices: its motion, which a 3D panel (`solid`) does not draw, or a light
// that brightens and dims.
function animationShows(decoration, choices, solid) {
    if (!solid && movingKinds(decoration).length > 0) return true
    const animations = lightAnimations(decoration)
    return animations.length > 0
        && lightsReached(animations, lightGroups(sampleScene(decoration, { choices: choices, solids: solid }), solid))
}

// Whether stands wearing a piece of a decoration (StandPiece2D,
// StandDecoration3D), whose lights follow the panel's, have a light its
// animation reaches: a frame's brackets run in from the piece's ends, where a
// closed panel has none. What lies past the widest stand is not seen.
function standsLit(decoration, choices, solid) {
    const half = 24
    const piece = scene((solid && standPiece(decoration)) || decoration,
                        { points: [{ x: -2.5 * half, y: 0 }, { x: 2.5 * half, y: 0 }], closed: false,
                          outward: { x: 0, y: 1 } }, half, [], { step: 4, choices: choices, solids: solid })
    const across = function(e) {
        if (e.type === "dot") return [e.centre[0] - e.radius, e.centre[0] + e.radius]
        return (e.type === "fill" ? e.rings.reduce(function(all, ring) { return all.concat(ring) }, []) : e.points)
            .map(function(p) { return p[0] })
    }
    piece.elements = piece.elements.filter(function(e) {
        const xs = across(e)
        return Math.min.apply(null, xs) < half && Math.max.apply(null, xs) > -half
    })
    return lightsReached(lightAnimations(decoration), lightGroups(piece, solid))
}

// Smooth noise in [0, 1] at `t`, the same every time.
function noise(t, seed) {
    const hash = function(n) {
        const x = Math.sin(n * 127.1 + seed * 311.7) * 43758.5453
        return x - Math.floor(x)
    }
    const i = Math.floor(t), f = t - i
    const w = f * f * (3 - 2 * f)
    return hash(i) * (1 - w) + hash(i + 1) * w
}

// How bright a light that chases along a decoration is where it has come to
// `angle` of its turn, `flow` where on the way the lit thing stands.
function chasing(flow, angle) {
    const wave = 0.5 + 0.5 * Math.cos(flow - angle)
    return 0.3 + 0.7 * wave * wave * wave
}
// How bright a group of lights (DecorationLighting's groups: "lights",
// "stars", "starsB", "blinkA", "blinkB", "arcs") is `time` seconds in, under
// the decoration's light animations (lightAnimations); 1 as lit.
function lightLevel(animations, group, time) {
    let level = 1
    for (const a of animations || []) {
        if (!reaches(a, group)) continue
        const period = Math.max(0.03, Number(a.period) || 1)
        const amount = Math.max(0, Math.min(1, Number(a.amount === undefined ? 0.3 : a.amount)))
        const turn = 2 * Math.PI * time / period
        if (a.kind === "pulse")
            level *= 1 - amount * (0.5 - 0.5 * Math.cos(turn))
        else if (a.kind === "flicker")
            level *= 1 - amount * noise(time / period, 3)
        else if (a.kind === "twinkle")
            level *= 1 - amount * (0.5 + 0.5 * Math.sin(turn + (group === "starsB" ? Math.PI : 0)))
        else if (a.kind === "blink") {
            const on = Math.max(-1, Math.min(1, 3 * Math.sin(turn + (group === "blinkB" ? Math.PI : 0))))
            level *= 0.12 + 0.88 * (0.5 + 0.5 * on)
        } else if (a.kind === "crackle")
            level *= noise(time / period, 7) > 0.42 ? 1 : 0.18
    }
    return level
}

// A colour's hue turned on by `share` of the colour wheel, its strength,
// lightness and opacity kept.
function turnHue(hex, share) {
    if (!hex) return hex
    const p = paint(hex)
    const hsl = hexToHsl(p.c)
    if (hsl[1] < 0.15) return hex
    const out = hslToHex(((hsl[0] + share) % 1 + 1) % 1, hsl[1], hsl[2])
    if (p.o >= 1) return out
    const alpha = Math.round(p.o * 255).toString(16)
    return out + (alpha.length < 2 ? "0" + alpha : alpha)
}

function scene(decoration, path, halfWidth, slots, options) {
    const settings = options || ({})
    const choices = settings.choices || ({})
    decoration = withChoices(decoration, choices)
    const hw = halfWidth
    const animations = decoration.animation || []
    const blinking = animations.some(function(a) { return a.kind === "blink" })
    const motion = motionAt(decoration, settings.phase)
    const d = Frames.flatDecoration(decoration.contour, path, hw, slots,
                                    { step: settings.step || Math.max(1, hw / 16), motion: motion })
    const rings = function(list) {
        return list.map(function(ring) { return ring.map(function(p) { return [round2(p.x), round2(p.y)] }) })
    }
    const albedoOf = function(spec, fallback, extraTint) {
        if (spec && (spec.body || spec === true)) {
            extraTint = extraTint || spec.tint
            spec = decoration.material
        }
        if (spec && spec.id) {
            const m = Catalogue.material(spec.id)
            if (m) {
                let tint = spec.tint || m.tint || null
                if (extraTint) tint = tint ? mix(tint, extraTint) : paint(extraTint).c
                return { texture: m.texture, tint: tint, relief: spec.relief !== undefined ? spec.relief : m.relief,
                         strip: !!m.strip, fit: !!spec.fit, cut: spec.cut === true ? true : undefined, grain: !decoration.classic && m.grain === "vertical",
                         frieze: m.grain === "along" ? true : undefined,
                         scale: decoration.classic ? 1 : (spec.scale || m.scale || 1),
                         surface: { metal: m.metal || 0, rough: m.rough === undefined ? 0.55 : m.rough, coat: m.coat || 0 } }
            }
        }
        const p = paint(fallback)
        return { colour: p.c, alpha: p.o, surface: { metal: 0, rough: 0.45, coat: 0 } }
    }
    const elements = []
    const body = d.body || ({})
    // The limbs a trunk's end divides into are of one piece with it: drawn as
    // one shape, their outlines all going the same way round. (Made solid, each
    // is a tube of its own.)
    const limbs = settings.solids === true ? [] : d.parts.filter(function(part) { return part.ofBody })
    const sameWay = function(ring) {
        let area = 0
        for (let k = 0; k < ring.length; ++k) {
            const p = ring[k], q = ring[(k + 1) % ring.length]
            area += p[0] * q[1] - q[0] * p[1]
        }
        return area < 0 ? ring.slice().reverse() : ring
    }
    const segmentColours = (decoration.contour.segments || {}).colours || []
    // The body: a round one is a cylinder across, chrome a polished one, any
    // other a bevelled slab; a soft one (a nebula) fades at its edges.
    // A net of light needs its pane to stand in a 3D scene: its lines alone
    // are too thin for a solid.
    const pane = settings.solids === true && hasNet(decoration)
    if (body.fill !== "none")
        d.shapes.forEach(function(s, index) {
            const albedo = albedoOf(decoration.material, s.colour,
                                    segmentColours.length ? segmentColours[index % segmentColours.length] : null)
            const surface = albedo.surface
            const space = !!albedo.strip
            const segment = blinking && segmentColours.length > 2
            elements.push({ type: "fill", role: "body", rings: rings(s.rings), evenodd: true, albedo: albedo,
                            beyond: s.beyond && s.beyond.length ? rings(s.beyond) : undefined,
                            emissive: space ? 0.6 : segment ? 0.25 : 0,
                            group: space ? "" : segment ? lightGroup("segment", index, true) : "",
                            // (A cloud, fading out all round, has no edge to shine.)
                            profile: decoration.folds ? "folds" : body.round ? "cylinder" : body.feather > 0 ? "flat" : "bevel",
                            period: decoration.folds ? decoration.folds.period : undefined,
                            height: decoration.folds ? decoration.folds.height : body.round ? 0.55 : 0.32,
                            bevel: decoration.folds ? 0.06 : 0.22,
                            metal: surface.metal,
                            rough: body.round === "chrome" && surface.metal > 0.5 ? Math.min(surface.rough, 0.16) : surface.rough,
                            coat: body.coat !== null && body.coat !== undefined ? body.coat
                                : body.round === "chrome" || albedo.strip || surface.coat ? 1 : 0,
                            opacity: pane || body.opacity === undefined ? 1 : body.opacity, feather: (body.feather || 0) * hw,
                            glow: body.glow ? paint(body.glow).c : null })
            if (body.gleam !== undefined && body.gleam !== 1) elements[elements.length - 1].gleam = body.gleam
            if (limbs.length && index === d.shapes.length - 1) {
                const whole = elements[elements.length - 1]
                whole.rings = [].concat.apply(whole.rings, limbs.map(function(part) { return rings(part.rings) })).map(sameWay)
                whole.evenodd = false
                whole.limbs = true
            }
            // A round body that grew (a trunk, a branch, a wand), not a
            // polished band: made solid, it is round all the way round.
            if (body.round === true && !decoration.laid) {
                elements[elements.length - 1].solid = "round"
                if (settings.solids === true && s.across) elements[elements.length - 1].across = rings(s.across)
            }
        })
    // A part, strip or line lit in a light tent keeps that (only where it is
    // asked for, so the designs as they were stay as they were).
    const shining = function(element, gleam) {
        if (typeof gleam === "number" && gleam !== 1) element.gleam = gleam
        return element
    }
    const partElementPlain = function(part, index) {
        // An opening through what lies under it.
        if (part.opens) return { type: "fill", role: "part", rings: rings(part.rings), opens: true }
        // The application launcher's icon as a part of the decoration, solid
        // and lit like the rest of it: in its own colours, polished; a
        // symbol, which has none, made of the metal round it, or light on
        // its dark plate.
        if (part.kind === "icon") {
            // A button's symbol is of what its look has it in.
            if (part.symbol) {
                const made = part.symbol.material ? albedoOf(part.symbol.material, part.symbol.fill) : albedoOf(null, part.symbol.fill)
                const lit = part.symbol.glow ? paint(part.symbol.glow).c : null
                return { type: "fill", role: "part", kind: "icon", rings: rings(part.rings), icon: "shape", albedo: made,
                         profile: "bevel", height: 0.16, bevel: 0.08, stack: true, metal: made.surface.metal,
                         rough: made.surface.rough, coat: made.surface.coat || 0, piece: part.piece, opacity: 1, covers: true,
                         emissive: lit ? 0.85 : part.symbol.shine || 0, glow: lit, glowGain: 0.7, group: lit ? lightGroup("icon", index, false) : "" }
            }
            const symbol = part.pieceKind === "symbol" || part.pieceKind === "shape", plate = !isPiece(part.pieceKind)
            // (A picture is solid, however see-through the body is.)
            const albedo = plate || !symbol ? { colour: "#eef3fa", alpha: 1 } : albedoOf(part.material, part.fill)
            const metal = symbol && !plate ? albedo.surface : { metal: 0.12, rough: 0.3, coat: 0.6 }
            // A picture gives light of its own, so its colours are those it has
            // on the desktop and not the darker ones of a lit thing. As a button
            // on a plate it lies flat there, its fine lines kept from its edge.
            const flat = plate || part.button === true
            return { type: "fill", role: "part", kind: "icon", rings: rings(part.rings), icon: symbol ? "shape" : "picture",
                     albedo: albedo, profile: "bevel", height: flat ? 0.12 : 0.3, bevel: flat ? 0.06 : 0.2,
                     lift: plate ? undefined : 0.25, stack: plate, metal: metal.metal, rough: metal.rough, coat: metal.coat,
                     piece: part.piece, fills: part.pieceKind === "round" ? true : undefined,
                     opacity: 1, emissive: symbol ? 0 : part.dark ? 0.5 : 0.24, covers: true }
        }
        if (part.launcher === "plate")
            part = Object.assign({}, part, { fill: part.pieceKind === "light" ? "#dfe5ee" : "#16191f" })
        if (part.sheen) {
            const p = paint(part.fill)
            return { type: "fill", role: "part", rings: rings(part.rings), albedo: { colour: p.c, alpha: p.o },
                     profile: "flat", height: 0, stack: true, metal: 0, rough: 0.1, opacity: part.opacity, emissive: 0.6,
                     sheen: true, group: "" }
        }
        const bodyMaterial = !!part.material && (part.material === true || part.material.body === true)
        const albedo = part.material ? albedoOf(part.material, part.fill)
            : part.gradient ? { gradient: [paint(part.gradient.inner).c, paint(part.gradient.outer).c],
                                centre: [part.centre.x, part.centre.y], radius: part.radius,
                                surface: { metal: 0, rough: 0.3, coat: 0 } }
            : albedoOf(null, part.fill)
        const round = ["ellipse", "dome", "capsule", "lens"].indexOf(part.kind) >= 0 || part.kind === "ring" && part.shade === "dome"
        const tube = part.kind === "branch" || part.shade === "cylinder"
        const turned = settings.solids === true && choices.shape === "round" && !!part.axis
        const light = !!part.glow || part.kind === "lens" || part.kind === "flame"
        let metal = albedo.surface.metal, rough = albedo.surface.rough, coat = albedo.surface.coat || 0
        if (part.shade === "chrome") {
            if (metal > 0.5) rough = Math.min(rough, 0.14)
            else coat = 1
        }
        const root = part.grown > 0 && part.spines && part.spines.length ? part.spines[0][0] : null
        // (A branch's twigs lie over it where they come out.)
        return { type: "fill", role: "part", kind: part.kind, rings: rings(part.rings), evenodd: part.kind !== "branch", albedo: albedo,
                 grown: root ? { at: [round1(root.x), round1(root.y)], reach: part.grown } : undefined,
                 spines: (part.spines || []).map(function(spine) {
                     return spine.map(function(p) { return [round1(p.x), round1(p.y), round1(p.width)] }) }),
                 profile: part.kind === "flame" ? "flat" : part.hollow ? "groove" : turned ? "lathe" : round ? "dome" : tube ? "tube" : "bevel",
                 height: part.hollow ? Math.min(0.5, 0.45 * Math.min(part.size.width, part.size.height) / hw) : turned ? part.size.height / 2 / hw
                     : (part.kind === "lens" ? 0.5 : round ? 0.55 : tube ? 0.45 : 0.22) * (part.rises || 1),
                 bevel: 0.1 * (part.rises || 1),
                 stack: true, metal: metal, rough: rough, coat: coat, opacity: part.opacity,
                 emissive: part.kind === "lens" ? 0.95 : part.kind === "flame" ? 1 : light ? 0.85 : 0,
                 group: light ? lightGroup(part.kind, index, false) : "",
                 glow: part.glow ? paint(part.glow).c : part.kind === "lens" ? paint(part.colour).c : null,
                 lens: part.kind === "lens" ? { colour: paint(part.colour).c, centre: [round1(part.centre.x), round1(part.centre.y)],
                                                radius: part.radius } : null,
                 flame: part.kind === "flame", glowGain: part.gain || (part.kind === "flame" ? 3.0 : part.kind === "star" ? 3.5 : 1),
                 bodyMaterial: bodyMaterial, solid: tube ? "round" : undefined,
                 // In a blade seen round it is turned on a lathe, each part of
                 // it as high as it is thick, wherever it lies on another. (A
                 // part with a height of its own lies level at that.)
                 axis: turned ? part.axis.map(function(p) { return [round1(p.x), round1(p.y)] }) : undefined,
                 lift: turned ? 0 : part.lift,
                 covers: part.covers === true ? true : undefined,
                 // A light resting dim, lit up under the pointer.
                 lit: part.dim !== undefined ? Math.max(0, Math.min(1, Number(part.dim) || 0)) : undefined }
    }
    const partElement = function(part, index) {
        const made = shining(partElementPlain(part, index), part.gleam)
        // Which of a bar's buttons it is a part of (a leaf beside one is not).
        if (part.piece !== undefined && !part.twig) made.owner = part.piece
        if (part.moves !== undefined) made.moves = part.moves
        return made
    }
    // A cut stone seen from above, as a jeweller's render draws one, in its
    // colour (or its material's): a round brilliant (a dark girdle, eight
    // crown facets in alternating light and shade round an octagonal
    // table, eight star facets at the table's edge), a step cut - square
    // (princess) or long (baguette) - as frames of facets lit from the top
    // left, or a cabochon, a polished dome glowing from within; sparks of
    // the stone's fire and a white glint that twinkles; and, round it, a
    // halo of small diamonds where it has one.
    const gemElements = function(part, index) {
        const spec = part.material && part.material.id ? Catalogue.material(part.material.id) : null
        const base = paint(part.colour && part.colour !== decoration.contour.colours.light ? part.colour
                           : spec && spec.tint ? spec.tint : "#f3f8ff").c
        const hsl = hexToHsl(base)
        // A colourless stone (a diamond, rock crystal) by how much colour
        // it has, not its saturation, which is high for any very pale tint;
        // its facets are greys with only a breath of its tint.
        const channel = function(k) { return parseInt(base.slice(1 + 2 * k, 3 + 2 * k), 16) / 255 }
        const chroma = Math.max(channel(0), channel(1), channel(2)) - Math.min(channel(0), channel(1), channel(2))
        const pale = chroma < 0.2
        const tint = pale ? 0.12 : 1
        const tone = function(lightness, strength) {
            return hslToHex(hsl[0], Math.min(1, hsl[1] * strength) * tint, Math.max(0, Math.min(1, lightness)))
        }
        const shade = function(paleLevel, factor, plus, most) {
            return tone(pale ? paleLevel : Math.min(most, hsl[2] * factor + plus), 1.05)
        }
        const cx = part.centre.x, cy = part.centre.y, r = part.radius
        // The stone's own frame: along the band and out from it.
        const nx = part.normal ? part.normal.x : 0, ny = part.normal ? part.normal.y : -1
        const local = function(u, v) { return [cx - ny * u + nx * v, cy + nx * u + ny * v] }
        const polygon = function(list) { return [list.map(function(p) { return [round1(p[0]), round1(p[1])] })] }
        const at = function(angle, radius) { return [cx + Math.cos(angle) * radius, cy + Math.sin(angle) * radius] }
        const facet = function(rings, colour, emissive, group) {
            return { type: "fill", role: "part", kind: "gem", rings: rings, albedo: { colour: colour, alpha: 1 },
                     profile: "flat", height: 0.04, stack: true, metal: 0, rough: 0.04, coat: 1, opacity: part.opacity,
                     emissive: emissive || 0, group: group || "", glow: null }
        }
        const glint = function(x, y, size, colour, gain) {
            return { type: "dot", role: "part", kind: "gem", centre: [round1(x), round1(y)], radius: size,
                     albedo: { colour: colour, alpha: 1 }, profile: "flat", height: 0, stack: true, metal: 0, rough: 0.1,
                     emissive: 0.95, glow: colour, glowGain: gain || 1, group: lightGroup("stars", index, false) }
        }
        const out = []
        const fire = ["#ff6a5a", "#ffd25a", "#5affb4", "#5ac8ff"]
        const cut = part.cut || "brilliant"
        if (cut === "princess" || cut === "baguette") {
            const hu = Math.max(1, (part.size ? part.size.width : 2 * r) / 2), hv = Math.max(1, (part.size ? part.size.height : 2 * r) / 2)
            const rect = function(scale) {
                return [local(-hu * scale, hv * scale), local(hu * scale, hv * scale), local(hu * scale, -hv * scale), local(-hu * scale, -hv * scale)]
            }
            out.push(Object.assign(facet(polygon(rect(1)), shade(0.42, 0.45, 0, 1), 0.1), { profile: "bevel", height: 0.2, bevel: 0.3 }))
            // Two frames of steps, the light falling the other way on the
            // inner one, then the table.
            const frames = [[1, 0.74, [0.95, 0.8, 0.6, 0.72]], [0.74, 0.5, [0.62, 0.74, 0.94, 0.82]]]
            for (const frame of frames) {
                const a = rect(frame[0]), b = rect(frame[1])
                for (let k = 0; k < 4; ++k) {
                    const level = frame[2][k]
                    out.push(facet(polygon([a[k], a[(k + 1) % 4], b[(k + 1) % 4], b[k]]),
                                   shade(level, level * 0.9, 0.04, 0.72), level > 0.8 ? 0.45 : 0.2))
                }
            }
            out.push(facet(polygon(rect(0.5)), shade(0.85, 1.0, 0.02, 0.62), 0.3))
            const g = local(-hu * 0.3, hv * 0.3)
            out.push(glint(g[0], g[1], Math.max(0.7, Math.min(hu, hv) * 0.22), "#ffffff", 2.2))
            const f = local(hu * 0.45, -hv * 0.4)
            out.push(glint(f[0], f[1], Math.max(0.6, Math.min(hu, hv) * 0.12), fire[index % fire.length], 1))
        } else if (cut === "cabochon") {
            const hu = Math.max(1, (part.size ? part.size.width : 2 * r) / 2), hv = Math.max(1, (part.size ? part.size.height : 2 * r) / 2)
            const ring = function(scale, du, dv) {
                const list = []
                for (let k = 0; k < 40; ++k) {
                    const a = 2 * Math.PI * k / 40
                    list.push(local(du + Math.cos(a) * hu * scale, dv + Math.sin(a) * hv * scale))
                }
                return list
            }
            out.push(Object.assign(facet(polygon(ring(1, 0, 0)), shade(0.55, 0.62, 0, 1), 0.12),
                                   { profile: "dome", height: 0.45, rough: 0.03 }))
            out.push(Object.assign(facet(polygon(ring(0.58, hu * 0.12, -hv * 0.14)), shade(0.8, 1.15, 0.05, 0.7), 0.35),
                                   { feather: Math.max(1, Math.min(hu, hv) * 0.35), stack: true }))
            const g = local(-hu * 0.32, hv * 0.38)
            out.push(glint(g[0], g[1], Math.max(0.7, Math.min(hu, hv) * 0.2), "#ffffff", 1.6))
        } else {
            const girdle = []
            for (let k = 0; k < 32; ++k) girdle.push(at(2 * Math.PI * k / 32, r))
            out.push(Object.assign(facet(polygon(girdle), tone(pale ? 0.42 : hsl[2] * 0.42, 1), 0.1),
                                   { profile: "dome", height: 0.3, rough: 0.06 }))
            const table = 0.56 * r, turn = Math.PI / 8
            for (let k = 0; k < 8; ++k) {
                const a0 = 2 * Math.PI * k / 8 + turn, a1 = a0 + Math.PI / 4
                const light = k % 2 === 0
                out.push(facet(polygon([at(a0, table), at(a0, r * 0.97), at((a0 + a1) / 2, r * 0.97), at(a1, r * 0.97), at(a1, table)]),
                               light ? tone(pale ? 0.93 : Math.min(0.66, hsl[2] * 1.12 + 0.04), 1.1) : tone(pale ? 0.66 : hsl[2] * 0.62, 1),
                               light ? 0.45 : 0.15))
            }
            const tableRing = []
            for (let k = 0; k < 8; ++k) tableRing.push(at(2 * Math.PI * k / 8 + turn, table))
            out.push(facet(polygon(tableRing), tone(pale ? 0.86 : Math.min(0.6, hsl[2] * 1.02), 1.05), 0.3))
            for (let k = 0; k < 8; ++k) {
                const a = 2 * Math.PI * k / 8 + turn + Math.PI / 8
                out.push(facet(polygon([at(a - Math.PI / 8, table), at(a, table * 1.32), at(a + Math.PI / 8, table)]),
                               tone(pale ? 0.97 : Math.min(0.74, hsl[2] * 1.25 + 0.06), 1), 0.5))
            }
            // The stone's fire: sparks of the spectrum (a dark stone, onyx or
            // marcasite, has none), and its glint.
            for (let k = 0; k < (pale || hsl[2] > 0.3 ? 2 : 0); ++k) {
                const a = 0.7 + k * 2.4 + index * 1.3
                const colour = fire[(index + k) % fire.length]
                out.push(Object.assign(glint(cx + Math.cos(a) * r * 0.66, cy + Math.sin(a) * r * 0.66, Math.max(0.6, r * 0.09), colour, 1),
                                       { emissive: 0.9, group: lightGroup("stars", index + k, false) }))
            }
            out.push(glint(cx - r * 0.28, cy - r * 0.3, Math.max(0.7, r * 0.13), "#ffffff", 2.2))
        }
        // A halo: small diamonds all round the stone.
        if (part.halo > 0) {
            const reach = Math.max(r, part.size ? Math.max(part.size.width, part.size.height) / 2 : r)
            const small = Math.max(1.2, reach * 0.2)
            for (let k = 0; k < part.halo; ++k) {
                const a = 2 * Math.PI * k / part.halo
                const c = [cx + Math.cos(a) * (reach + small * 1.15), cy + Math.sin(a) * (reach + small * 1.15)]
                const disc = []
                for (let j = 0; j < 12; ++j) disc.push([c[0] + Math.cos(2 * Math.PI * j / 12) * small, c[1] + Math.sin(2 * Math.PI * j / 12) * small])
                out.push(Object.assign(facet(polygon(disc), "#7f858d", 0.1), { profile: "dome", height: 0.25 }))
                const tableDisc = []
                for (let j = 0; j < 8; ++j) tableDisc.push([c[0] + Math.cos(2 * Math.PI * j / 8 + 0.4) * small * 0.55, c[1] + Math.sin(2 * Math.PI * j / 8 + 0.4) * small * 0.55])
                out.push(facet(polygon(tableDisc), "#e9edf2", 0.45))
                if (k % 2 === 0) out.push(Object.assign(glint(c[0] - small * 0.3, c[1] - small * 0.3, Math.max(0.5, small * 0.25), "#ffffff", 1.4),
                                                        { group: lightGroup("stars", index + k, false) }))
            }
        }
        return out
    }
    const inkOutline = function(part) {
        if (!part.ink || !part.stroke) return []
        return [{ type: "stroke", role: "line", points: part.rings[0].map(function(p) { return [round1(p.x), round1(p.y)] }),
                  closed: true, width: Math.max(0.7, part.strokeWidth), cap: "round", ink: true,
                  strength: paint(part.stroke).o, albedo: { colour: paint(part.stroke).c, alpha: 1 } }]
    }
    // Parts behind the band first, then the body over them.
    d.parts.forEach(function(part, index) {
        if (part.z === "front" || limbs.indexOf(part) >= 0) return
        if (part.kind === "gem") { for (const e of gemElements(part, index)) elements.push(e) }
        else elements.push(partElement(part, index))
    })
    if (elements.length && d.parts.some(function(p) { return p.z !== "front" })) {
        const bodies = elements.filter(function(e) { return e.role === "body" })
        for (const b of bodies) elements.splice(elements.indexOf(b), 1)
        for (const b of bodies) elements.push(b)
    }
    const layerElementPlain = function(layer) {
        if (layer.ink) {
            const p = paint(layer.fill)
            return { type: "fill", role: "layer", rings: rings(layer.rings), ink: true, strength: p.o * layer.opacity,
                     albedo: { colour: p.c, alpha: 1 } }
        }
        const albedo = layer.material ? albedoOf(layer.material, layer.fill) : albedoOf(null, layer.fill)
        if (layer.window)
            return { type: "fill", role: "layer", rings: rings(layer.rings), albedo: Object.assign({}, albedo, { relief: 0 }),
                     profile: "groove", height: 0.22, stack: false, metal: 0, rough: 0.04, coat: 1, emissive: 0.7,
                     opacity: layer.opacity, group: "", along: layer.along }
        if (layer.recess)
            return { type: "fill", role: "layer", rings: rings(layer.rings), albedo: albedo, profile: "groove", height: 0.14,
                     stack: true, metal: albedo.surface.metal, rough: albedo.surface.rough, opacity: layer.opacity }
        const light = !!layer.glow
        return { type: "fill", role: "layer", rings: rings(layer.rings), albedo: albedo,
                 profile: light ? "flat" : "bevel", height: light ? 0.02 : 0.12, bevel: 0.05,
                 stack: true, metal: albedo.surface.metal, rough: layer.gloss ? 0.06 : albedo.surface.rough,
                 coat: layer.gloss ? 1 : albedo.surface.coat || 0,
                 opacity: layer.opacity, emissive: light ? 0.9 : 0, group: light ? "lights" : "",
                 glow: layer.glow ? paint(layer.glow).c : null, along: layer.along }
    }
    const layerElement = function(layer) {
        const element = shining(layerElementPlain(layer), layer.gleam)
        if (layer.plasma > 0 && element.glow) {
            element.plasma = layer.plasma
            if (settings.solids === true && layer.across) element.across = rings(layer.across)
        }
        // (A field of light fades out: no edge of it is seen.)
        if (layer.feather > 0) element.feather = layer.feather * hw
        return element
    }
    for (const layer of d.layers) if (layer.z !== "over") elements.push(layerElement(layer))
    // Lines: lights glow, carvings are grooves, drawn things stand up a
    // little, ink soaks into paper.
    const carved = ["cracks", "panels"]
    const inked = ["plan", "footprints"]
    const raisedDetail = ["greebles", "plates"]
    const tubes = ["plait", "twigs", "bristles", "tendrils", "fringe", "scrolls"]
    const counters = ({})
    for (const l of d.lines) {
        const p = paint(l.colour)
        const index = counters[l.kind] = (counters[l.kind] || 0) + 1
        // An engraved line is cut into the surface: never a light.
        const lit = !l.engrave && carved.indexOf(l.kind) < 0 && raisedDetail.indexOf(l.kind) < 0 && tubes.indexOf(l.kind) < 0
            && l.kind !== "dotgrid"
        const base = shining({ role: "line", kind: l.kind, stack: true, opacity: (l.opacity === undefined ? 1 : l.opacity) * p.o,
                               along: l.along, clip: l.clip === true ? true : undefined }, l.gleam)
        if (l.moves !== undefined) base.moves = l.moves
        // Light running over the panel leaves the panel under it as it is.
        if (motion && motion.flow !== undefined && l.kind === "wave") base.streams = true
        if (l.dots) {
            for (let k = 0; k < l.points.length; ++k) {
                const pt = l.points[k]
                if (pt.gone) continue
                const r = Math.max(0.8, l.width) * (l.sizes ? l.sizes[k] : 1) * (l.plain ? 1 : 1.1)
                const glowing = !(l.kind === "dots" || l.plain)
                // Studs are metal unless they say otherwise (pearls, enamel
                // beads); a bead that is not metal is glossy.
                const beadMetal = l.metal !== undefined ? l.metal : l.kind === "dots" ? 0.8 : 0
                const pearl = l.kind === "dots" && beadMetal < 0.5
                elements.push(Object.assign({}, base, pearl ? { coat: 1 } : {}, {
                    type: "dot", centre: [round1(pt.x), round1(pt.y)], radius: r, albedo: { colour: p.c, alpha: 1 },
                    profile: l.kind === "dots" ? "dome" : "flat", height: 0.1, metal: beadMetal,
                    rough: pearl ? 0.18 : 0.3,
                    emissive: glowing ? 0.9 : 0, glow: glowing ? p.c : null, glowGain: l.kind === "stars" ? 2.6 : 1,
                    group: glowing ? lightGroup(l.kind, k, blinking) : "" }))
            }
            continue
        }
        if (l.points.length < 2) continue
        const pts = l.points.map(function(pt) { return [round2(pt.x), round2(pt.y)] })
        if (inked.indexOf(l.kind) >= 0) {
            elements.push(Object.assign({}, base, l.fill
                ? { type: "fill", rings: [pts], ink: true, strength: p.o * (l.opacity === undefined ? 1 : l.opacity),
                    albedo: { colour: p.c, alpha: 1 }, step: l.step }
                : { type: "stroke", points: pts, closed: !!l.closed, width: Math.max(0.7, l.width), cap: l.cap || "round", ink: true,
                    dash: l.dash ? l.dash.map(function(v) { return v * hw }) : null, strength: p.o, albedo: { colour: p.c, alpha: 1 } }))
            continue
        }
        if (l.fill && (l.raised || l.recess)) {
            // Machinery: clamps, louvres and fins stand up, openings are cut in.
            const albedo = l.material ? albedoOf(l.material, l.colour) : { colour: p.c, alpha: 1, surface: { metal: 0.7, rough: 0.35, coat: 0 } }
            elements.push(Object.assign({}, base, { type: "fill", rings: [pts], albedo: albedo,
                profile: l.recess ? "groove" : "bevel", height: l.recess ? 0.16 : 0.12, bevel: 0.03,
                metal: albedo.surface.metal, rough: albedo.surface.rough }))
            continue
        }
        if (l.fill) {
            const glowing = !!(l.glow || l.kind === "chips" || l.kind === "windows" || l.kind === "widgets")
            elements.push(Object.assign({}, base, { type: "fill", rings: [pts], albedo: { colour: p.c, alpha: 1 },
                profile: raisedDetail.indexOf(l.kind) >= 0 ? "bevel" : "flat", height: raisedDetail.indexOf(l.kind) >= 0 ? 0.1 : 0,
                bevel: 0.04, metal: 0, rough: 0.5, overlay: raisedDetail.indexOf(l.kind) >= 0 || l.kind === "panels",
                emissive: glowing ? 0.9 : 0, glow: glowing ? p.c : null,
                group: glowing ? lightGroup(l.kind, index, blinking) : "" }))
            continue
        }
        const stroke = Object.assign({}, base, { type: "stroke", points: pts, closed: !!l.closed, width: Math.max(0.6, l.width),
            cap: l.cap || "round", dash: l.dash ? l.dash.map(function(v) { return v * hw }) : null, taper: !!l.taper, fade: l.fade,
            albedo: l.material ? albedoOf(l.material, l.colour) : { colour: p.c, alpha: 1, surface: { metal: 0, rough: 0.4, coat: 0 } } })
        if (l.pipe) {
            const albedo = l.material ? albedoOf(l.material, l.colour) : { colour: p.c, alpha: 1, surface: { metal: 0.85, rough: 0.3, coat: 0 } }
            elements.push(Object.assign({}, stroke, { albedo: albedo, profile: "tube", height: 0.3,
                                                      metal: albedo.surface.metal, rough: albedo.surface.rough }))
            continue
        }
        if (tubes.indexOf(l.kind) >= 0 && !l.engrave) {
            if (l.outline) {
                const o = paint(l.outline)
                elements.push(Object.assign({}, stroke, { width: l.width + 2 * (l.outlineWidth || 1), albedo: { colour: o.c, alpha: 1 },
                    profile: "tube", height: 0.3, metal: 0, rough: 0.6, cap: "butt" }))
            }
            const surface = stroke.albedo.surface || { metal: 0, rough: 0.5 }
            elements.push(Object.assign({}, stroke, { profile: "tube", height: l.kind === "plait" ? 0.35 : 0.2,
                metal: l.kind === "fringe" ? 0.6 : surface.metal, rough: l.kind === "fringe" ? 0.35 : surface.rough,
                lift: l.kind === "fringe" ? 0.3 : undefined, noshadow: l.kind === "fringe" }))
        } else if (carved.indexOf(l.kind) >= 0 || (!lit && l.kind !== "dotgrid")) {
            elements.push(Object.assign({}, stroke, { profile: "groove", height: 0.08, metal: 0, rough: 0.8 }))
        } else {
            const glows = !(l.kind === "ticks" || l.kind === "dotgrid" || (l.kind === "widgets" && !l.glow))
            elements.push(Object.assign({}, stroke, { profile: "flat", height: 0, metal: 0, rough: 0.4, emissive: 0.9,
                glow: glows ? p.c : null, glowGain: l.halo, group: lightGroup(l.kind, index, blinking) }))
        }
    }
    for (const layer of d.layers) if (layer.z === "over") elements.push(layerElement(layer))
    // Made solid, a round body that grew (a trunk) is a tube of its own: the
    // sawn end drawn on it is its cut end's face instead.
    // A knot hole's lip is made with its hole, of the trunk's own bark.
    const roundSolid = settings.solids === true && body.round === true && !decoration.laid, lips = []
    d.parts.forEach(function(part, index) {
        if (part.z !== "front") return
        if (roundSolid && part.kind === "ellipse" && !part.glow && part.material) return
        if (roundSolid && part.kind === "ring" && part.shade === "dome") {
            lips.push(rings(part.rings)[0])
            return
        }
        if (part.ink) { for (const e of inkOutline(part)) elements.push(e) }
        else if (part.kind === "gem") { for (const e of gemElements(part, index)) elements.push(e) }
        else elements.push(partElement(part, index))
    })
    // The viewer's colours: lights to the chosen hue, the body to the chosen
    // colour (its grain kept), a picture's hue, strength and brightness, and
    // the finishes (chameleon, iridescent, rainbow, metallic rainbow).
    const burning = settings.solids === true && decoration.lightsTakeColour === true
    const recoloured = burning ? wholeLight : recolourLight
    for (const element of elements) {
        const lit = element.emissive > 0 || element.glow || element.lens || element.flame
        const picture = element.albedo && element.albedo.strip
        if (choices.light && lit && !picture) {
            if (element.glow) element.glow = recoloured(element.glow, choices.light)
            if (element.lens) element.lens.colour = recoloured(element.lens.colour, choices.light)
            if (element.albedo && element.albedo.colour) element.albedo.colour = recoloured(element.albedo.colour, choices.light)
            if (element.albedo && element.albedo.gradient)
                element.albedo.gradient = element.albedo.gradient.map(function(c) { return recoloured(c, choices.light) })
            // A flame keeps its own hue under a colour that has none.
            if (element.flame && !colourless(choices.light)) element.flameHue = hexToHsl(choices.light)[0] * 360
        }
        if (choices.main && (element.role === "body" || element.bodyMaterial) && !picture)
            element.recolour = mainColour(choices.main)
        if (choices.mainFinish && choices.mainFinish !== "solid" && (element.role === "body" || element.bodyMaterial) && !picture)
            element.finish = choices.mainFinish
        // (An icon's picture has light of its own, and its own colours.)
        if (choices.lightFinish && choices.lightFinish !== "solid" && lit && !picture && element.icon !== "picture")
            element.lightFinish = choices.lightFinish
        if (picture && (choices.hue || choices.saturation !== undefined || choices.brightness !== undefined))
            element.adjust = { hue: choices.hue || 0, saturation: choices.saturation === undefined ? 1 : choices.saturation,
                               brightness: choices.brightness === undefined ? 1 : choices.brightness }
    }
    const buttons = choices.hiltPieces || choices.hiltButtons || []
    colourButtons(elements, buttons)
    keepSymbolsSeen(elements, buttons, choices, path)
    // Moving lights and pictures: the colours cycling round the wheel, the
    // picture drifting along the band and back, light chasing along strips
    // and lines (a wave or a plait already flows by its shape).
    if (motion) {
        const flowing = ["wave", "plait"]
        const chases = Math.max(1, d.length / (10 * hw))
        for (const element of elements) {
            const lit = element.emissive > 0 || element.glow || element.lens || element.flame
            const picture = element.albedo && element.albedo.strip
            // (Not a button's: those that come out of it stand still, in its colour.)
            if (motion.cycle !== undefined && lit && !picture && element.owner === undefined) {
                const share = motion.cycle / (2 * Math.PI)
                if (element.glow) element.glow = turnHue(element.glow, share)
                if (element.lens) element.lens.colour = turnHue(element.lens.colour, share)
                if (element.albedo && element.albedo.colour) element.albedo.colour = turnHue(element.albedo.colour, share)
                if (element.albedo && element.albedo.gradient)
                    element.albedo.gradient = element.albedo.gradient.map(function(c) { return turnHue(c, share) })
                if (element.flame) element.flameHue = ((element.flameHue === undefined ? 30 : element.flameHue) + 360 * share) % 360
            }
            if (motion.drift !== undefined && picture)
                element.albedo = Object.assign({}, element.albedo, { shift: round1(hw * 1.2 * (1 - Math.cos(motion.drift)) / 2) })
            if (motion.flow !== undefined && lit && !picture && element.along !== undefined && flowing.indexOf(element.kind) < 0) {
                element.flow = 2 * Math.PI * chases * element.along
                element.lit = chasing(element.flow, motion.flow)
            }
        }
    }
    // What the decoration covers: its elements, their halo and the shadow
    // it casts, in the panel's pixels.
    const bounds = boxOf(elements, hw * haloReach)
    const groups = []
    for (const e of elements) if (e.group && groups.indexOf(e.group) < 0) groups.push(e.group)
    // (A picture lies along the path as its points tell, however close they are.)
    const exact = function(value) { return Math.round(value * 1e5) / 1e5 }
    const result = { hw: hw, path: { points: (path.points || []).map(function(p) { return [exact(p.x), exact(p.y)] }), closed: path.closed === true },
                     elements: elements, launcher: d.launcher, bounds: bounds, groups: groups }
    // (Told only where they are not as designed.)
    for (const depth of ["thickness", "relief"])
        if (choices[depth] !== undefined && Number(choices[depth]) !== 1) result[depth] = Number(choices[depth])
    if (settings.solids === true) {
        // A picture of what gives its own light (a nebula, a deep field)
        // keeps its own colours in a 3D scene: a third of its colour its own
        // light, so its shaded side keeps them too, the rest lit by the
        // scene, which shows its shape, with no lacquer over it.
        for (const e of elements)
            if (e.albedo && e.albedo.strip) {
                e.ownLight = 0.35
                e.emissive = 0
                e.coat = 0
            }
        // Lines of nearly white light, one over another: no brighter in a 3D
        // scene than on a flat panel, or they burn white.
        if (decoration.lightsAsDrawn === true) result.lightsAsDrawn = true
        // Beams that burn white there are seen in a colour chosen for them.
        if (burning && (choices.light && !colourless(choices.light) || choices.lightFinish === "rainbow"))
            result.lightsKeepColour = true
        // A soft body (one that fades at its edges, a nebula's) has no
        // straight wall round it: its edge is rounded.
        result.roundEdges = (body.feather || 0) > 0
        // What the band wears runs on down the solid's walls. With an
        // ornament in the band's middle (a gem, a crest, a gauge) it turns
        // back halfway down, or half an ornament would show at their foot.
        result.wallsTurnBack = (decoration.contour.parts || []).some(function(p) {
            return (p.at === "between" || p.at === "icons") && !p.on
        }) || (decoration.contour.lines || []).some(function(line) { return line.kind === "widgets" })
        // A blade of plasma is no solid thing with a lamp in it: in a 3D scene
        // it is a round column of glowing gas (PlasmaColumn): its middle line
        // with the radius at each point, the gas's own colour (its outermost
        // layer's) and that of its hottest threads (the innermost's).
        const gas = elements.filter(function(e) { return e.plasma })
        if (gas.length) {
            result.plasma = { colour: gas[0].albedo.colour, core: gas[gas.length - 1].albedo.colour,
                              finish: gas[0].lightFinish || "",
                              lines: gas.filter(function(e) { return e.plasma === gas[0].plasma })
                                        .reduce(function(lines, e) { return lines.concat(centreLines(e.across || e.rings)) }, []) }
            for (const line of result.plasma.lines) {
                // A layer's strip goes round a closed panel as one that ends
                // where it began.
                const points = line.points, first = points[0], last = points[points.length - 1]
                if (points.length < 4 || path.closed !== true || Math.hypot(first[0] - last[0], first[1] - last[1]) > hw * 0.2)
                    continue
                points.pop()
                line.closed = true
            }
            // A hilt in the middle is solid metal: the gas ends a little way
            // inside its mouths, or it would run through the hilt and shine
            // over it. (A stand's piece of the decoration has no hilt.)
            const hilt = decoration.hilt
            if (hilt && hilt.at === "middle" && (decoration.contour.parts || []).some(function(part) {
                return String(part.at || "middle") === "middle" && part.shade === "cylinder" })) {
                const lay = Frames.ribbon(path)
                const middle = lay.point(path.closed === true ? 0
                    : path.middleAt >= 0 ? Math.min(lay.length, path.middleAt) : lay.length / 2, 0)
                const inside = Math.max(0, (Number(hilt.mouth) || 0) - 0.45) * hw
                result.plasma.lines = result.plasma.lines.reduce(function(lines, line) {
                    return lines.concat(clearOfHilt(line, middle, inside)) }, [])
            }
        }
        // For a 3D scene, what is round all the way round (a trunk, its
        // branches) is made a tube of its own: its centre line with the
        // radius at each point and what it is made of; the rest stays
        // elements, for the decoration's solid.
        const tubes = []
        const startPart = (decoration.contour.parts || []).find(function(p) { return p.at === "start" && p.material && p.material.fit })
        const cap = startPart ? albedoOf(startPart.material, startPart.fill) : null
        result.elements = elements.filter(function(e) {
            if (e.plasma) return false
            if (e.solid !== "round") return true
            const looks = { albedo: e.albedo, recolour: e.recolour, adjust: e.adjust, finish: e.finish,
                            metal: e.metal, rough: e.rough, coat: e.coat }
            if (e.role === "body") {
                for (const line of centreLines(e.across || e.rings))
                    tubes.push(Object.assign({ points: line.points, closed: line.closed, body: true, cap: cap }, looks))
            } else {
                // Drawn by its outline alone (a hilt, a column's shaft, a
                // hull's arm) it has no centre line to sweep a tube along.
                if (!(e.spines || []).length) return true
                for (const spine of e.spines)
                    tubes.push(Object.assign({ points: spine.map(function(p) { return [p[0], p[1], round1(p[2] / 2)] }),
                                               closed: false, body: false }, looks))
            }
            return false
        })
        result.tubes = tubes
        // Nothing but plasma (a ring has no hilt): its surface maps would be
        // empty ones as large as the panel.
        if (result.plasma && !result.elements.length)
            result.bounds = { x: bounds.x, y: bounds.y, width: 8, height: 8 }
        // What is drawn on a round trunk in plain colours (a birch's dark
        // marks) lies on its bark, as marks on it, not lights; a knot hole is
        // `hollow` and has its `lip`, and what is a dome (a mushroom)
        // `stands` out of it. Its cracks are the bark's own there: cut into
        // the flat ground they would be inside the trunk, but for their ends,
        // which stuck out at its sides.
        if (roundSolid) {
            const marks = []
            result.elements = result.elements.filter(function(e) {
                if (e.role === "line" && e.kind === "cracks") return false
                const mark = e.type === "fill" && (e.role === "line" || e.role === "part")
                    && e.albedo && e.albedo.colour && !e.albedo.texture
                if (mark) marks.push({ rings: e.rings, colour: e.albedo.colour, hollow: e.profile === "groove" && e.role === "part" || undefined,
                                       stands: e.kind === "dome" || undefined })
                return !mark
            })
            const middle = function(ring) { return ring.reduce(function(sum, p) { return [sum[0] + p[0] / ring.length, sum[1] + p[1] / ring.length] }, [0, 0]) }
            for (const mark of marks) {
                if (!mark.hollow) continue
                const at = middle(mark.rings[0]), off = function(lip) { const to = middle(lip); return Math.hypot(to[0] - at[0], to[1] - at[1]) }
                mark.lip = lips.reduce(function(best, lip) { return !best || off(lip) < off(best) ? lip : best }, null) || undefined
            }
            result.tubeMarks = marks
        }
    }
    return result
}

// The box a scene's elements lie in, and `reach` round it, in whole pixels.
function boxOf(elements, reach) {
    let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity
    const extend = function(x, y, r) {
        x0 = Math.min(x0, x - r); y0 = Math.min(y0, y - r); x1 = Math.max(x1, x + r); y1 = Math.max(y1, y + r)
    }
    for (const e of elements) {
        if (e.type === "fill") for (const ring of e.rings) for (const p of ring) extend(p[0], p[1], 0)
        else if (e.type === "stroke") for (const p of e.points) extend(p[0], p[1], e.width)
        else extend(e.centre[0], e.centre[1], e.radius)
    }
    if (!isFinite(x0)) return { x: 0, y: 0, width: 0, height: 0 }
    return { x: Math.floor(x0 - reach), y: Math.floor(y0 - reach),
             width: Math.ceil(x1 - x0 + 2 * reach), height: Math.ceil(y1 - y0 + 2 * reach) }
}
// How far elements reach from a point along the level and the upright line
// through it: { left, right, up, down }.
function rimsOf(elements, x, y) {
    const rims = { left: 0, right: 0, up: 0, down: 0 }
    const reach = function(past, before, after) {
        if (past < 0) rims[before] = Math.max(rims[before], -past)
        else rims[after] = Math.max(rims[after], past)
    }
    const meets = function(a, b) {
        if ((a[1] - y) * (b[1] - y) <= 0 && a[1] !== b[1]) reach(a[0] + (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) - x, "left", "right")
        if ((a[0] - x) * (b[0] - x) <= 0 && a[0] !== b[0]) reach(a[1] + (b[1] - a[1]) * (x - a[0]) / (b[0] - a[0]) - y, "up", "down")
    }
    for (const e of elements)
        if (e.type === "fill" && !e.opens) for (const ring of e.rings) ring.forEach(function(p, k) { meets(p, ring[(k + 1) % ring.length]) })
    return rims
}
// A scene with a bar's buttons each apart, for a picture of its own that lies
// whole over what it stands on, whatever that is, and moves under the pointer:
// { elements, apart }, what is left and one { elements,
// bounds, box, x, y, rims, flow } for each button, in their order: the box it
// fills, its symbol's middle, how far from that its edge is (rimsOf) and where a
// light that chases along the panel passes it (`chasing`; none: not there). (A hole a button makes in what is under it stays there.)
function buttonsApart(made) {
    const own = function(e) { return e.owner !== undefined ? e.owner : e.moves }
    const numbers = []
    for (const e of made.elements) if (own(e) !== undefined && numbers.indexOf(own(e)) < 0) numbers.push(own(e))
    return {
        elements: made.elements.filter(function(e) { return own(e) === undefined || e.opens }),
        apart: numbers.sort(function(a, b) { return a - b }).map(function(k) {
            const elements = made.elements.filter(function(e) { return own(e) === k })
            const symbol = elements.filter(function(e) { return e.kind === "icon" })
            const middle = boxOf(symbol.length ? symbol : elements, 0)
            const x = middle.x + middle.width / 2, y = middle.y + middle.height / 2
            return { elements: elements, bounds: boxOf(elements, made.hw * haloReach), box: boxOf(elements, 0),
                     x: x, y: y, rims: rimsOf(elements, x, y), signs: elements.some(takesSymbolColour),
                     flow: (elements.find(function(e) { return e.flow !== undefined }) || ({})).flow }
        })
    }
}

// The decoration as a stand wears a piece of it: without the round things
// that stand on the band in one place (a hilt and the launcher on it, a
// column's shaft, a broom's body), which are no part of its surface. Null
// when it has none.
function withoutRoundParts(decoration) {
    const contour = decoration && decoration.contour
    const round = function(part) { return part.shade === "cylinder" || part.launcher !== undefined }
    if (!contour || !(contour.parts || []).some(round)) return null
    return Object.assign({}, decoration, { contour: Object.assign({}, contour, {
        parts: contour.parts.filter(function(part) { return !round(part) }) }) })
}

// The piece of the decoration a stand wears in a 3D scene: without its round
// parts. A round trunk itself lies on the stand (`laid`), not as a tube of its
// own that the stand's surface has no part of, and bare: a cap or a knot hole
// is in one place on the panel. Null when it is worn whole.
function standPiece(decoration) {
    const contour = decoration && decoration.contour
    if (!contour || !contour.body || contour.body.round !== true) return withoutRoundParts(decoration)
    const parts = (contour.parts || []).filter(function(part) { return ["start", "end", "both", "at"].indexOf(part.at) < 0 })
    return Object.assign({}, decoration, { laid: true, contour: Object.assign({}, contour, { parts: parts }) })
}

// Whether the icons of a panel laid out so can stand clear of a hilt in the
// middle of its line: a spiral, a grid and a floating panel have no path
// that parts round it.
function partsRoundHilt(layout) {
    return ["spiral", "grid", "floating"].indexOf(String(layout || "")) < 0
}

// Which way a panel with two ends runs, laid out so and turned by `angle`
// degrees (as LayoutEngine.surface draws it): `down` from top to bottom rather
// than from left to right, or with `back` the other way round.
function lineEnds(layout, vertical, angle) {
    const downward = ["vertical", "vertical-curve", "radial"].indexOf(layout) >= 0 || (layout === "adaptive" && vertical)
    const way = ((downward ? 90 : layout === "diagonal" ? 24 : 0) + Number(angle || 0)) * Math.PI / 180
    const x = Math.cos(way), y = Math.sin(way), down = Math.abs(y) > Math.abs(x) + 0.01
    return { down: down, back: (down ? y : x) < 0 }
}

// The decoration as a flat panel laid out so wears it, where that is not
// whole (null: whole): without a hilt that would lie under its icons.
function wornOn(decoration, layout) {
    const hilt = decoration ? decoration.hilt : null
    return hilt && hilt.at === "middle" && !partsRoundHilt(layout) ? withoutRoundParts(decoration) : null
}

// A band's centre line and its half width at each point, from its outline
// as the decoration engine draws it: a closed band's outer and inner edges
// (its two rings), an open one's outer edge and inner edge going back (one
// ring), point for point across the band.
function centreLines(bandRings) {
    const lines = []
    const across = function(outer, inner, closed) {
        const count = Math.min(outer.length, inner.length)
        const points = []
        for (let k = 0; k < count; ++k) {
            const a = outer[k], b = inner[k]
            points.push([round1((a[0] + b[0]) / 2), round1((a[1] + b[1]) / 2),
                         round1(Math.hypot(a[0] - b[0], a[1] - b[1]) / 2)])
        }
        if (points.length > 1) lines.push({ points: points, closed: closed })
    }
    if (bandRings.length >= 2) across(bandRings[0], bandRings[1].slice().reverse(), true)
    else if (bandRings.length === 1) {
        const ring = bandRings[0], half = Math.floor(ring.length / 2)
        across(ring.slice(0, half), ring.slice(half).reverse(), false)
    }
    return lines
}

// A centre line (centreLines) without the stretch that lies nearer than
// `reach` along it to `middle`: the two lines left of one with ends, or the
// one with ends left of a closed one. A line that comes nowhere near stays
// as it is.
function clearOfHilt(line, middle, reach) {
    const points = line.points
    if (!points.some(function(p) { return Math.hypot(p[0] - middle.x, p[1] - middle.y) < reach })) return [line]
    const at = slotsOnPath({ points: points.map(function(p) { return { x: p[0], y: p[1] } }), closed: line.closed },
                           [middle])[0]
    // A closed line is followed twice round, so that what is left of it can
    // run on over its first point.
    const list = line.closed ? points.concat(points, [points[0]]) : points
    const along = [0]
    for (let k = 1; k < list.length; ++k)
        along.push(along[k - 1] + Math.hypot(list[k][0] - list[k - 1][0], list[k][1] - list[k - 1][1]))
    const piece = function(from, to) {
        const kept = []
        for (let k = 1; k < list.length; ++k) {
            const start = along[k - 1], end = along[k]
            if (!(end > start) || end <= from || start >= to) continue
            const place = function(s) {
                const u = (s - start) / (end - start)
                return list[k - 1].map(function(v, axis) { return round1(v + (list[k][axis] - v) * u) })
            }
            if (!kept.length) kept.push(place(Math.max(start, from)))
            kept.push(place(Math.min(end, to)))
        }
        return { points: kept, closed: false }
    }
    const length = along[line.closed ? points.length : along.length - 1]
    return (line.closed ? [piece(at + reach, at + length - reach)] : [piece(0, at - reach), piece(at + reach, length)])
        .filter(function(part) { return part.points.length > 2 })
}

// How thick a panel Plasma holds along an edge has to be for a decoration
// that reaches `out` pixels from the icons' line toward the screen's middle
// and `inward` toward its edge, with `margin` left at each side: a launcher
// seat, spires or a crown rise past the band. 0 where that is less than a
// tenth more than the thickness `set`: nothing is asked then.
function edgeThickness(out, inward, margin, set) {
    const wanted = out + inward + 2 * margin
    return wanted > set * 1.1 ? Math.ceil(wanted) : 0
}

// How far the icons' line then stands from the middle of a panel `thickness`
// thick, toward the screen's edge (below 0: away from it), so that a
// decoration rising farther one way has the room there. Only in a panel
// thick enough for all of it: in a thinner one, until it has grown, the line
// stays in the middle.
function edgeRowShift(out, inward, margin, thickness) {
    if (out + inward + 2 * margin > thickness + 1) return 0
    const half = thickness / 2 - margin
    return Math.max(0, out - half) - Math.max(0, inward - half)
}

// The blades of light a decoration's hilt lets out along an edge panel's
// straight line: for each, where it leaves the hilt (x, y), which way it runs
// (dx, dy, of length 1) and how long it is to its tip (pixels). None for a
// decoration with no hilt, or on a path that bends or goes round.
function blades(decoration, path, halfWidth) {
    const hilt = decoration ? decoration.hilt : null
    const points = path && path.points || []
    if (!hilt || hilt.handle || !path.outward || path.closed === true || points.length < 2) return []
    const first = points[0], last = points[points.length - 1]
    const total = Math.hypot(last.x - first.x, last.y - first.y)
    if (!(total > 0)) return []
    const dx = (last.x - first.x) / total, dy = (last.y - first.y) / total
    const middle = hilt.at === "middle"
    const mouth = (Number(hilt.mouth) || 0) * halfWidth
    const centre = !middle ? 0 : path.middleAt >= 0 ? Math.min(total, path.middleAt) : total / 2
    // The tip is rounded past the line's end.
    const tip = 0.6 * halfWidth
    if (hilt.at === "end") {
        const long = total - mouth + tip
        return long > 0 ? [{ x: last.x - dx * mouth, y: last.y - dy * mouth, dx: -dx, dy: -dy, length: long }] : []
    }
    const ahead = total - centre - mouth + tip, behind = centre - mouth + tip
    if (!(ahead > 0) || (middle && !(behind > 0))) return []
    const out = [{ x: first.x + dx * (centre + mouth), y: first.y + dy * (centre + mouth), dx: dx, dy: dy, length: ahead }]
    if (middle)
        out.push({ x: first.x + dx * (centre - mouth), y: first.y + dy * (centre - mouth), dx: -dx, dy: -dy, length: behind })
    return out
}

// The place nearest the middle of `room` ({ from, to, half }), or nearest the
// place wanted there (`wanted`), where something reaching `half` to either
// side stands clear of every span in `taken`
// ([from, to] each) and inside the room, or -1. It keeps the place it has
// (`present`) while that is free and about as good, so that a clock growing
// by a digit does not move it.
function freePlace(taken, room, present) {
    const low = room.from + room.half, high = room.to - room.half
    if (high < low) return -1
    const spans = (taken || []).map(function(span) { return [Number(span[0]) - room.half, Number(span[1]) + room.half] })
    const free = function(at) {
        return at >= low - 0.5 && at <= high + 0.5
            && !spans.some(function(span) { return at > span[0] + 0.5 && at < span[1] - 0.5 })
    }
    const middle = room.wanted >= 0 ? Math.max(low, Math.min(high, room.wanted)) : (room.from + room.to) / 2
    let best = -1
    for (const at of [middle, low, high].concat(...spans))
        if (free(at) && (best < 0 || Math.abs(at - middle) < Math.abs(best - middle))) best = at
    if (best >= 0 && present >= 0 && free(present) && Math.abs(present - best) < room.half / 2) return present
    return best
}

// Where a decoration's hilt lies on an open path (PanelDecoration2D's and
// 3D's), to be taken hold of and slid: the middles of its two ends (`from`,
// `to`), half its thickness (`across`), and the path's own two ends (`first`,
// `last`), all in the path's pixels. Null for a decoration with none, and on a
// path that goes round, along which it has nowhere to go. `ends`: how far
// (half-widths) the band is drawn on past the path's ends (DecorationJob).
function hiltOnPath(decoration, path, halfWidth, ends) {
    const hilt = decoration ? decoration.hilt : null
    const points = path && path.points || []
    if (!hilt || path.closed === true || points.length < 2) return null
    const first = points[0], last = points[points.length - 1]
    const way = function(from, to) {
        const length = Math.hypot(to.x - from.x, to.y - from.y) || 1
        return { x: (to.x - from.x) / length, y: (to.y - from.y) / length }
    }
    const place = function(point, along, by) { return { x: point.x + along.x * by, y: point.y + along.y * by } }
    const lies = function(from, to) { return { from: from, to: to, across: halfWidth, first: first, last: last } }
    if (hilt.at !== "middle") {
        const end = hilt.at === "end", room = Number((decoration.room || [])[end ? 1 : 0]) || 0
        const out = end ? way(points[points.length - 2], last) : way(points[1], first)
        const past = (Number(ends) || 0) * halfWidth
        if (endsMeet(points, past, halfWidth)) return null
        const start = place(end ? last : first, out, past)
        return lies(place(start, out, room * halfWidth), start)
    }
    const total = pathLength(points)
    let left = path.middleAt >= 0 ? Math.min(total, path.middleAt) : total / 2
    for (let k = 1; k < points.length; ++k) {
        const step = Math.hypot(points[k].x - points[k - 1].x, points[k].y - points[k - 1].y)
        if (left > step && k < points.length - 1) { left -= step; continue }
        const along = way(points[k - 1], points[k]), middle = place(points[k - 1], along, left)
        const mouth = (Number(hilt.mouth) || 0) * halfWidth
        return lies(place(middle, along, -mouth), place(middle, along, mouth))
    }
    return null
}
// Whether an open path's two ends meet once it is run on past both by `past`
// (an arc nearly round): the band is joined there and goes round as one. Those
// of a spiral do not, however near and whichever way they face: they lie on
// different turns, side by side.
function endsMeet(points, past, halfWidth) {
    if (!(past > 0) || points.length < 3) return false
    const first = points[0], last = points[points.length - 1]
    const gapX = last.x - first.x, gapY = last.y - first.y
    const second = points[1], before = points[points.length - 2]
    const setsOff = awayFrom(first, second), arrives = awayFrom(before, last), room = Math.max(0, Number(halfWidth) || 0)
    // (An arc turns the rest of the way evenly: as far to the one side at the
    // one end as to the other side at the other.)
    const aside = ((setsOff.x + arrives.x) * gapY - (setsOff.y + arrives.y) * gapX) / 2
    return Math.abs(aside) <= room
        && (first.x - second.x) * gapX + (first.y - second.y) * gapY > 0
        && (last.x - before.x) * -gapX + (last.y - before.y) * -gapY > 0
        && Math.hypot(gapX, gapY) < 2 * past + room
        && Math.abs(turnedAlong(points)) < 1.9 * Math.PI
}
// How far a path turns from its first point to its last: a full circle and more
// where it winds round itself, as a spiral does.
function turnedAlong(points) {
    let turned = 0
    for (let k = 1; k + 1 < points.length; ++k) {
        const from = awayFrom(points[k - 1], points[k]), to = awayFrom(points[k], points[k + 1])
        turned += Math.atan2(from.x * to.y - from.y * to.x, from.x * to.x + from.y * to.y)
    }
    return turned
}
// Which way it is from one point to another.
function awayFrom(from, to) {
    const long = Math.hypot(to.x - from.x, to.y - from.y) || 1
    return { x: (to.x - from.x) / long, y: (to.y - from.y) / long }
}
function pathLength(points) {
    let total = 0
    for (let k = 1; k < points.length; ++k)
        total += Math.hypot(points[k].x - points[k - 1].x, points[k].y - points[k - 1].y)
    return total
}
// How far along a row's path a hilt slid out of its middle stands: half way
// between the icons either side of it, `before` of them before it. -1 with it
// in the middle.
function hiltAmongIcons(path, centres, before) {
    if (!(before > 0) || !centres || before >= centres.length) return -1
    const places = slotsOnPath(path, [centres[before - 1], centres[before]])
    return (places[0] + places[1]) / 2
}

// Where a hilt slid by hand stands in a bar full of icons and widgets: `at`
// along it is wanted, `groups` are its groups of icons ({ id, from, to,
// count, slot } each) and `widgets` its widgets ([from, to] each) as they
// stand now, `size` an icon's length, `room` what the hilt keeps free between
// the middles of its two neighbours, `half` what it needs to either side,
// `length` the bar's, `parts` whether the bar has the room for its icons to
// part. `now` is what this said last ({ group, before, at, left, full }).
//
// Over a group it stands in one of its gaps, the group parted (`group`,
// `before` of its icons before it); past the group's last icon the group
// closes up (`left`: which and where, so that the same place does not part it
// again) and the hilt stands on free room nearest the place wanted, beside
// the widgets it is slid against. Where there is none near, icons and widgets
// fill the bar and it stays in the nearest gap (`full`), until it is wanted a
// good way from there. Under widgets it stands only in a bar with no room for
// it anywhere.
function hiltPlaceOnBar(at, groups, widgets, size, room, half, length, parts, now) {
    const first = function(group) { return group.from + size / 2 }
    const last = function(group) { return group.to - size / 2 }
    const gapNear = function(group) {
        const before = Math.max(1, Math.min(group.count - 1,
            Math.round((at - first(group) - room / 2) / group.slot) + 1))
        return { before: before, at: first(group) + room / 2 + (before - 1) * group.slot }
    }
    const parted = function(group, full) {
        const gap = group.count > 1 ? gapNear(group) : { before: -1, at: first(group) + room / 2 }
        return { group: group.id, before: gap.before, at: gap.at, full: full }
    }
    const over = function(group) { return parts && group.count > 1 && at > first(group) && at < last(group) }
    const nearest = groups.reduce(function(best, group) {
        const away = Math.max(0, first(group) - at, at - last(group))
        return !best || away < best.away ? { group: group, away: away } : best
    }, null)
    const own = now && now.group ? groups.find(function(group) { return group.id === now.group }) : null
    // Parting makes a bar that fits what it holds longer, by the whole room
    // round one icon, and the place wanted, a share of that length, moves on.
    const held = own ? Math.max(2 * half, own.count === 1 ? room : 0) + 1 : 0
    const full = now && now.full >= 0 && Math.abs(at - now.full) < held ? now.full : -1
    if (own && over(own)) return parted(own, -1)
    if (own && full >= 0) return parted(nearest.group, full)
    // It closes up first; everything after it moves back.
    if (own) return { group: "", before: -1, at: at, left: { group: own.id, at: at }, full: -1 }
    const left = now && now.left && now.left.at === at ? now.left : null
    const under = groups.find(function(group) { return over(group) && !(left && left.group === group.id) })
    if (under) return parted(under, -1)
    const icons = groups.map(function(group) { return [group.from, group.to] })
    const wanted = { from: 0, to: length, half: half, wanted: at }
    const gap = nearest ? Math.max(2 * half + size, Math.abs(gapNear(nearest.group).at - at)) : Infinity
    const clear = freePlace(icons.concat(widgets || []), wanted, -1)
    const near = clear >= 0 && (!parts || Math.abs(clear - at) <= gap)
    const free = near ? clear : parts && nearest ? -1 : freePlace(icons, wanted, -1)
    if (free >= 0) return { group: "", before: -1, at: free, left: left, full: -1 }
    return nearest ? parted(nearest.group, at) : { group: "", before: -1, at: at, left: null, full: -1 }
}

// Where an icon `size` large whose place is at x, y is while the blades are
// out only `share` of their length: how far it is moved, and how large it is
// drawn (0 to 1). A blade comes out of its hilt whole, tip first, and the
// icons ride on it, growing as they leave the hilt; one that stands over the
// hilt itself comes with the light, or is there all the time (`stays`). A bar's
// widget keeps its size (`whole`): it is cut off at the hilt's mouth instead,
// `cut` ({ at, way }: seen on the side `way` of it).
function bladeRide(blades, share, x, y, size, stays, whole) {
    const still = { x: 0, y: 0, share: 1 }
    if (!(share < 1) || !blades || !blades.length) return still
    let own = null, along = 0
    for (const blade of blades) {
        const away = (x - blade.x) * blade.dx + (y - blade.y) * blade.dy
        if (away > along) { own = blade; along = away }
    }
    const grown = function(value) { const v = Math.max(0, Math.min(1, value)); return v * v * (3 - 2 * v) }
    if (!own) return stays ? still : { x: 0, y: 0, share: grown(share * 3) }
    const drawn = own.length * (1 - Math.max(0, share)), back = Math.min(along + (whole ? size / 2 : 0), drawn), way = own.dx + own.dy < 0 ? -1 : 1
    if (whole) return { x: -own.dx * back, y: -own.dy * back, share: along - back > -size / 2 ? 1 : 0,
                        cut: { at: (Math.abs(own.dx) > Math.abs(own.dy) ? own.x : own.y) - way * Math.max(0, size / 2 - along), way: way } }
    return { x: -own.dx * back, y: -own.dy * back, share: grown((along - back) / Math.max(1, Math.min(size, along))) }
}

// Whether a decoration is a blade of plasma: a strip of glowing gas, which in
// a 3D scene Panels > Glow makes brighter.
function hasPlasma(decoration) {
    return (((decoration || {}).contour || {}).layers || []).some(function(layer) {
        return layer.plasma === true && String(layer.glow || "").length > 0
    })
}

// A decoration worked out on a straight row of icons, to tell what it has.
function sampleScene(decoration, options) {
    const sample = []
    for (let k = 0; k <= 40; ++k) sample.push({ x: 40 + k * 20, y: 100 })
    return scene(decoration, { points: sample, closed: false, outward: { x: 0, y: -1 } }, 24,
                 [80, 200, 320, 440, 560, 680, 800], Object.assign({ step: 4 }, options || ({})))
}

// The decorations whose relief is seen to change, by its material or by what is
// carved into it; the materials that have as much of their own; and the
// decorations a thicker body does not show on, light alone or all but flat
// (decoration-lighting-test measures them all).
const reliefSeen = [
    "alien-pods-green", "alien-pods-white", "alien-pods-black", "alien-area", "alien-vents", "alien-core",
    "cyber-frame", "mecha-plate", "quantum-wave", "hex-hive", "spellbook", "owl-feather", "steampunk-brass",
    "bamboo-grove", "castle-battlement", "frost-crystal", "gilded-porcelain", "enchanted-moss", "azure-palace",
    "iridescent-shell", "gold-leaf-scroll", "plasma-arc", "alien-chassis-lunar", "alien-chassis-dark",
    "twisted-vine", "grapevine", "jungle-liana", "oak-branch", "driftwood", "mossy-trunk", "old-oak-trunk",
    "cedar-log", "cracked-pillar", "river-pebbles", "star-cruiser-hull", "crimson-gold-banner",
    "sapphire-bronze-banner", "gilded-grimoire", "starship-viewport", "bright-gold-guilloche",
    "gold-leaf-byzantine", "rose-gold-torsade", "red-gold-cabochon", "purple-gold-halo", "grey-gold-engine-turned",
    "silver-bright-cut", "platinum-deco-baguettes", "copper-torc",
]
const reliefMaterials = [
    "gold-leaf", "polished-copper", "diamond", "blue-agate", "honey-onyx", "green-ice", "castle-stone",
    "dark-honeycomb", "white-honeycomb", "diamond-plate", "corrugated-steel", "carbon-weave", "iridescent-shell",
    "bamboo", "parchment", "velvet", "moss", "gilded-porcelain", "azure-tiles", "oak-bark", "grey-bark",
    "mossy-bark", "birch-bark", "cedar-bark", "brown-bark", "straw", "old-straw", "hemp-rope", "worn-red-paint",
    "blue-travertine", "old-plaster", "river-pebbles", "gravel",
]
const thicknessUnseen = [
    "neon-grid", "force-field", "carina-nebula", "pillars-of-creation", "southern-ring-nebula", "tarantula-nebula",
    "deep-field", "alien-hud", "starship-tactical", "floating-candles",
    "plasma-blade-blue", "plasma-blade-green", "plasma-blade-red", "plasma-blade-violet", "twin-plasma-blade",
]
// Whether a decoration's relief and the thickness of its body are seen as they
// change, with the material its body was made of instead, if any.
function depthControls(decoration, material) {
    if (!decoration) return ({ relief: false, thickness: false })
    const other = material && decoration.material && Catalogue.material(material)
    return { relief: other ? reliefMaterials.indexOf(String(material)) >= 0 : reliefSeen.indexOf(decoration.id) >= 0,
             thickness: thicknessUnseen.indexOf(decoration.id) < 0 }
}

// Whether a decoration's body is seen in a 3D scene: one that covers less than
// half is no solid there, but for the pane a net of light stands on.
function hasNet(decoration) {
    return ((decoration.contour || {}).lines || []).some(function(line) { return line.kind === "hexgrid" })
}
function bodyStands(decoration) {
    return !(((decoration.contour || {}).body || {}).opacity < 0.5) || hasNet(decoration)
}

// The colour settings that fit a decoration, on a flat panel or a 3D one
// (`solid`): light colour, main colour, palette, picture colours, metal; each
// with what the decoration is as designed.
function colourControls(decoration, solid) {
    if (!decoration) return ({})
    const s = sampleScene(decoration)
    const result = ({})
    const lightColours = ({})
    let pictures = false, mains = false, metals = false
    for (const e of s.elements) {
        const picture = e.albedo && e.albedo.strip
        if (picture) pictures = true
        if ((e.role === "body" && !(solid === true && !bodyStands(decoration)) || e.bodyMaterial) && !picture) mains = true
        if ((e.emissive > 0 || e.glow || e.lens || e.flame) && !picture) {
            const colour = e.lens ? e.lens.colour : e.glow || (e.albedo && e.albedo.colour)
            if (colour) {
                const hsl = hexToHsl(colour)
                if (hsl[1] >= 0.15 && hsl[2] < 0.96) lightColours[paint(colour).c] = (lightColours[paint(colour).c] || 0) + 1
            }
        }
    }
    const walk = function(value) {
        if (Array.isArray(value)) { for (const v of value) walk(v) }
        else if (value && typeof value === "object") {
            if (typeof value.id === "string" && isMetal(value.id)) metals = true
            for (const key in value) walk(value[key])
        }
    }
    walk(decoration)
    const lights = Object.keys(lightColours).sort(function(a, b) { return lightColours[b] - lightColours[a] })
    if (lights.length) result.light = { colour: solid === true && decoration.lightsTakeColour === true ? "#ffffff" : lights[0] }
    if (mains) result.main = { colour: String(((decoration.contour || {}).colours || {}).body || "#808080") }
    const palette = ((decoration.contour || {}).segments || {}).colours
        || ((decoration.contour || {}).lines || []).reduce(function(found, l) {
            return found || (l.colours && l.colours.length > 2 ? l.colours : null) }, null)
    if (palette && palette.length > 2) result.palette = { colours: palette.slice() }
    if (pictures) result.picture = ({})
    if (metals) result.metal = ({})
    if (hasPlasma(decoration)) result.plasma = true
    // A body made of a material can be made of another.
    if (decoration.material && decoration.material.id && ((decoration.contour || {}).body || {}).fill !== "none")
        result.material = { id: String(decoration.material.id) }
    return result
}
