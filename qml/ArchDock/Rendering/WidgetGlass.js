.pragma library
// The glass a bar's clock, tray and other widgets stand on, so that they can
// be read on any look: what each kind of it is like, and how much of a veil
// it needs over what lies under it for its letters to be read.

// How strong each kind's veil is at least, how far it blurs what lies under
// it (in pixels at 40 pixels deep) and how strongly its rim bends that.
var kinds = {
    clear: { veil: 0.08, blur: 0.8, bend: 1 },
    frosted: { veil: 0.2, blur: 6, bend: 0.6 },
    tinted: { veil: 0.5, blur: 5, bend: 0.6 },
    dark: { veil: 0.62, blur: 5, bend: 0.5 },
    light: { veil: 0.66, blur: 6, bend: 0.5 },
    // A plate of the look's own colour let into it, its rim in the colour of
    // the look's lights, or of its metal.
    panel: { veil: 0.56, blur: 3, bend: 0.35 }
}
// Light letters are read well (4.5 to 1) on anything darker than this, and
// dark ones on anything brighter than that, from 0 black to 1 white.
var darkest = 0.54, brightest = 0.45

// What a bubble in a look's own manner has besides its outline and its rim, as
// the shader draws it (glass.frag: `mark`).
const marks = { none: 0, studs: 1, rivets: 2, ticks: 3, beads: 4, leaves: 5, rough: 6, water: 7, stars: 8, facets: 9,
                stripes: 10, embers: 11, frost: 12, panes: 13, parchment: 14 }

// 0 to 1, as bright as a colour given as { r, g, b } looks.
function brightness(colour) {
    return 0.2126 * colour.r + 0.7152 * colour.g + 0.0722 * colour.b
}
function mixed(one, other, part) {
    return { r: one.r + (other.r - one.r) * part, g: one.g + (other.g - one.g) * part, b: one.b + (other.b - one.b) * part }
}
// The least of a veil as bright as `veil` that brings what is as bright as
// `under` to `wanted`; 1 where none can.
function needed(under, veil, wanted) {
    const part = Math.abs(veil - under) < 0.001 ? 1 : (wanted - under) / (veil - under)
    return Math.max(0, Math.min(1, part))
}
// `choices`: { kind, clearness (0.5: as each kind is made), colour (r, g, b,
// or null), text ("auto", "light", "dark"), look (what it is on,
// as `outline` takes it, or null), lamp (the colour of the look's trim or its
// lights, `lampOf`, or null) }. `under`: what lies under the
// glass, { low, mean, high } from 0 to 1 and its `colour`; null while that is
// not known. Answers { light: whether the letters are light, veil: { r, g, b,
// a }, blur, bend, rim: the colour of its edge as { r, g, b, a: how much of it
// is in that colour }, glow: how far that shines, mark and trim: what else it
// has (`marks`) and in which colour }.
function made(choices, under) {
    const name = kinds[choices.kind] ? choices.kind : "frosted", kind = kinds[name]
    const tone = under || { low: 0.2, mean: 0.3, high: 0.4, colour: { r: 0.3, g: 0.3, b: 0.3 } }
    const tint = name === "tinted" ? choices.colour || tone.colour : name === "panel" ? tone.colour : null
    const light = choices.text === "light" || (choices.text !== "dark"
        && (name === "dark" || (name !== "light" && (tint ? 0.5 * brightness(tint) + 0.5 * tone.mean : tone.mean) < 0.5)))
    const black = { r: 0.03, g: 0.04, b: 0.06 }, white = { r: 1, g: 1, b: 1 }
    // How light a veil light letters can have over it, or how dark a one dark
    // letters: more of either would hide them.
    const most = light ? (tone.high < brightest - 0.03 ? needed(tone.high, 1, brightest - 0.03) : 0)
                       : (tone.low > darkest + 0.04 ? needed(tone.low, brightness(black), darkest + 0.04) : 0)
    let colour, veil = kind.veil
    if (name === "dark" || name === "light") {
        colour = name === "dark" ? black : white
        if (light === (name === "light") && most >= 0.08)
            veil = Math.min(veil, most)
        else if (light === (name === "light"))
            colour = light ? black : white
    } else if (tint) {
        // As much of the tint as its letters allow.
        const wanted = name === "panel" ? (light ? Math.min(0.2, 0.55 * tone.mean) : 0.8) : light ? brightest - 0.07 : darkest + 0.1
        const own = brightness(tint)
        colour = light ? (own > wanted ? mixed(tint, black, needed(own, brightness(black), wanted)) : tint)
                       : (own < wanted ? mixed(tint, white, needed(own, 1, wanted)) : tint)
    } else if (light && most >= 0.08) {
        // On a dark look a light veil shows the bubble, as far as light
        // letters stay clear on it.
        colour = white
        veil = Math.min(veil, most)
    } else {
        colour = light ? black : white
    }
    const own = brightness(colour)
    if (light && own < brightest && tone.high > brightest)
        veil = Math.max(veil, needed(tone.high, own, brightest))
    else if (!light && own > darkest && tone.low < darkest)
        veil = Math.max(veil, needed(tone.low, own, darkest))
    // The viewer's own: less to see through it, or more.
    const clear = Math.max(0, Math.min(1, choices.clearness === undefined ? 0.5 : Number(choices.clearness)))
    veil = clear < 0.5 ? veil + (0.97 - veil) * (0.5 - clear) * 2 : veil * (1 - 0.9 * (clear - 0.5) * 2)
    // However thick it is made, it stays clear of its letters' own light.
    if (clear <= 0.5) {
        const bound = light ? (brightest - tone.high * (1 - veil)) / veil : (darkest - tone.low * (1 - veil)) / veil
        const is = brightness(colour), dim = brightness(black)
        if (light && is > bound)
            colour = mixed(colour, black, needed(is, dim, Math.max(dim, bound)))
        else if (!light && is < bound)
            colour = mixed(colour, white, needed(is, 1, Math.min(1, bound)))
    }
    const rim = name !== "panel" ? { r: 1, g: 1, b: 1, a: 0 } : Object.assign({ a: 1 }, choices.lamp || shining(tone.colour))
    return { light: light, veil: { r: colour.r, g: colour.g, b: colour.b, a: veil }, blur: kind.blur, bend: kind.bend,
             rim: rim, glow: name === "panel" && choices.lamp && choices.lamp.shines ? 1 : 0,
             mark: name === "panel" ? marks[markOf(choices.look)] : 0, trim: trimOf(choices.look, rim) }
}
// What its leaves, studs and embers are coloured like: a plant's own green,
// fire, or as the rim.
function trimOf(look, rim) {
    const mark = markOf(look), family = look ? String(look.family) : ""
    if (mark === "leaves" && !["precious", "jewellery"].includes(family)) return { r: 0.47, g: 0.66, b: 0.27 }
    if (mark === "embers") return { r: 1, g: 0.55, b: 0.2 }
    return { r: rim.r, g: rim.g, b: rim.b }
}
// A colour as bright as the light catches it on an edge.
function shining(colour) {
    const most = Math.max(colour.r, colour.g, colour.b, 0.05)
    return mixed({ r: colour.r / most, g: colour.g / most, b: colour.b / most }, { r: 1, g: 1, b: 1 }, 0.3)
}
// The colour of a decoration's trim or lights, { r, g, b, shines: whether it is
// light }, or null where it has none that would be seen as a line; `chosen` by
// the viewer in the place of it ("#rrggbb", or "").
const lit = ["alien", "sci-fi", "starship", "starship-hull", "starship-front", "starship-console", "starship-inside", "energy", "galactic", "magic", "runes"]
function lampOf(decoration, chosen) {
    if (!decoration) return null
    const colours = (decoration.contour || ({})).colours || ({})
    for (const text of [chosen, colours.light, colours.accent]) {
        const hex = /^#([0-9a-f]{6})$/i.exec(String(text || ""))
        if (!hex) continue
        const value = parseInt(hex[1], 16)
        const own = { r: (value >> 16 & 255) / 255, g: (value >> 8 & 255) / 255, b: (value & 255) / 255 }
        const most = Math.max(own.r, own.g, own.b), least = Math.min(own.r, own.g, own.b)
        if (text === chosen || (most > 0.4 && (most - least) / most > 0.12))
            return Object.assign(own, { shines: lit.includes(String(decoration.family)) })
    }
    return null
}
// The outline of a bubble `deep` across its shorter side: which form it has (0
// round corners, 1 cut ones, 2 ends that run to a point in two sweeps, 3
// corners with a round bite taken out) and how large its corners are. "panel":
// as the ends of the look are ({ family, ends }: a decoration's own, null for
// any other).
function outline(shape, deep, look) {
    let name = shape
    if (shape === "panel") name = !look ? "round" : lookShape(look)
    switch (name) {
    case "square": return { form: 0, corner: Math.min(3, deep / 2) }
    case "rounded": return { form: 0, corner: Math.min(deep / 2, Math.max(4, deep * 0.26)) }
    case "cut": return { form: 1, corner: deep * 0.3 }
    case "hexagon": return { form: 1, corner: deep * 0.46 }
    case "lancet": return { form: 2, corner: deep * 0.78 }
    case "scooped": return { form: 3, corner: Math.max(4, deep * 0.24) }
    }
    return { form: 0, corner: deep / 2 }
}
// By the kinds of looks, and by the look where one of them has its own.
const marksOfFamily = {
    alien: "ticks", "sci-fi": "ticks", starship: "ticks", "starship-console": "ticks", "starship-front": "rivets", "starship-hull": "rivets",
    "starship-inside": "rivets", magic: "studs", precious: "studs", gem: "facets", galactic: "stars", runes: "rough", vines: "leaves",
    branches: "leaves", trunks: "leaves", stone: "rough", "wizard-tools": "stars", "wizard-hall": "embers", "wizard-houses": "beads", jewellery: "beads"
}
const marksOfLook = {
    "obsidian-shard": "facets", "iridescent-shell": "none", "quantum-wave": "stars", spellbook: "parchment", "magic-wand": "stars",
    "potion-glass": "water", "starry-night": "stars", runestone: "rough", "celtic-knot": "beads", "owl-feather": "none", "dragon-scale": "embers",
    "gothic-cathedral": "panes", "frost-crystal": "frost", "gilded-porcelain": "beads", "enchanted-moss": "leaves", "art-deco": "facets",
    "steampunk-brass": "rivets", "ocean-tide": "water", "candy-pop": "stripes", "bamboo-grove": "leaves", "royal-crown": "studs",
    "castle-battlement": "rough", "elven-vine": "leaves", "agate-flow": "none", "volcanic-rift": "embers", "moroccan-mosaic": "panes",
    "azure-palace": "beads", "rose-gold-bloom": "leaves", "green-gold-leaf": "leaves", "red-gold-ember": "embers", "blue-gold-frost": "frost",
    "black-gold-noir": "facets", "nero-portoro": "facets", "silver-moon": "stars", "platinum-edge": "facets", "grey-gold-frame": "facets",
    "gold-leaf-scroll": "beads", "ruby-cathedral": "panes", "black-marble-cathedral": "panes", "sapphire-crown": "studs", "emerald-arches": "studs",
    "aquamarine-wave": "water", "chrysocolla-ripple": "water", "opal-dream": "stars", "pink-tourmaline-bloom": "leaves", "peridot-vine": "leaves",
    "moss-agate-grove": "leaves", "red-jasper-totem": "rough", "white-marble-halo": "beads", "laser-gate": "ticks", driftwood: "rough",
    "river-pebbles": "water", "marble-column": "beads", "racing-broom": "beads", "gilded-grimoire": "parchment", "wizards-map": "parchment",
    "polished-gold-tennis": "facets", "blue-gold-channel": "facets", "platinum-deco-baguettes": "facets", "black-gold-deco": "facets",
    "green-gold-nouveau": "leaves"
}
function markOf(look) {
    const own = look && look.own ? look.own : null
    return !look ? "none" : marksOfLook[own ? String(own.id) : ""] || marksOfFamily[String(look.family)] || "none"
}
function lookShape(look) {
    const family = String(look.family || ""), ends = String(look.ends || "")
    const built = ["alien", "sci-fi", "starship", "starship-hull", "starship-front", "starship-console", "starship-inside"].includes(family)
    const mark = markOf(look)
    if (mark === "facets") return "cut"
    if (mark === "parchment") return "scooped"
    if (mark === "panes") return "lancet"
    if (mark === "leaves" || mark === "rough") return "rounded"
    if (mark === "beads" || mark === "water" || mark === "stripes") return ends === "square" ? "scooped" : "round"
    if (ends === "point") return built ? "hexagon" : "lancet"
    if (ends === "chamfer") return "cut"
    if (["wizard-houses", "wizard-hall", "wizard-tools"].includes(family) && ends === "square") return "scooped"
    if (ends === "square" && ["magic", "precious", "exotic", "jewellery"].includes(family)) return "scooped"
    if (family === "energy" || ends === "pill") return "round"
    return ends === "square" && built ? "square" : "rounded"
}
// How far from its end a bubble `deep` across is as wide as `across`.
function endRoom(made, deep, across) {
    const half = deep / 2, wanted = Math.min(half, across / 2), corner = Math.min(deep, made.corner)
    if (made.form === 1) return Math.max(0, corner - half + wanted)
    if (made.form === 3) return Math.sqrt(Math.max(0, corner * corner - (half - wanted) * (half - wanted)))
    // Two sweeps of a circle that meet in its point, or a quarter of one.
    const arc = made.form === 2 ? (corner * corner + half * half) / (2 * half) : corner, up = wanted + arc - half
    return up <= 0 ? 0 : Math.max(0, corner - Math.sqrt(Math.max(0, arc * arc - up * up)))
}
// How much farther out its corners lie than a round end's would, as a share of
// half its depth.
function cornerPast(made) {
    return made.form === 2 ? 0 : made.form === 1 ? 0.45 : made.form === 3 ? 0.7 : 1
}
