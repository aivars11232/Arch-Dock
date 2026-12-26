.pragma library
.import "SymbolLooks.js" as Looks
// How a bar's clock, its Wi-Fi, sound and battery and its other widgets'
// letters are drawn. A style is a set of letters, digits and symbols of its
// own (fonts/), drawn as if they stood solid (symbol.frag) in the colours and
// the light it was made with, in those of another finish, in the panel's, or
// in the viewer's own. SymbolLooks.js lists them.

const groups = Looks.groups, catalogue = Looks.styles
// What the viewer chooses between, besides each style: "plain" leaves the
// widgets as Plasma draws them, "own" keeps their letters and only draws them
// solid, "panel" takes the style and the colours that go with the panel.
const others = [{ id: "plain", name: "None" }, { id: "own", name: "Your own font" }, { id: "panel", name: "Like the panel" }]
// A line of the styles' fonts is so many times as high as their letters are
// large, and those letters start at this far down a line and end at that.
const lineHeight = 1.3
// The style whose symbols letters of no style of their own go with.
const usualStyle = "flow"

function style(id) {
    for (const one of catalogue)
        if (one.id === id)
            return one
    return null
}
function fontFile(id) { return style(id) ? "fonts/" + id + ".ttf" : "" }
function familyOf(id) { const own = style(id); return own ? "Arch Dock " + own.name : "" }

// ---- Colours ---------------------------------------------------------------
function hex(colour) {
    return "#" + [colour.r, colour.g, colour.b].map(one => ("0" + Math.round(255 * Math.max(0, Math.min(1, one))).toString(16)).slice(-2)).join("")
}
function parsed(text) {
    const digits = /^#(?:[0-9a-f]{2})?([0-9a-f]{6})$/i.exec(String(text || ""))
    if (!digits) return null
    const value = parseInt(digits[1], 16)
    return { r: (value >> 16 & 255) / 255, g: (value >> 8 & 255) / 255, b: (value & 255) / 255 }
}
function mixed(one, other, part) {
    return { r: one.r + (other.r - one.r) * part, g: one.g + (other.g - one.g) * part, b: one.b + (other.b - one.b) * part }
}
const white = { r: 1, g: 1, b: 1 }, black = { r: 0.02, g: 0.03, b: 0.05 }
function shine(colour) {
    const part = one => one <= 0.04045 ? one / 12.92 : Math.pow((one + 0.055) / 1.055, 2.4)
    return 0.2126 * part(colour.r) + 0.7152 * part(colour.g) + 0.0722 * part(colour.b)
}
// How well one is read on the other: 1 not at all, 21 at best.
function contrast(one, other) {
    const a = shine(one), b = shine(other)
    return (Math.max(a, b) + 0.05) / (Math.min(a, b) + 0.05)
}
// The colour as near to this one as can be that is read so well on `ground`,
// lighter for light letters and darker for dark ones.
function readable(colour, ground, light, wanted) {
    if (!ground || contrast(colour, ground) >= wanted && (shine(colour) > shine(ground)) === light)
        return colour
    const towards = light ? white : black
    let least = 0, most = 1
    for (let step = 0; step < 8; ++step) {
        const middle = (least + most) / 2, tried = mixed(colour, towards, middle)
        if (contrast(tried, ground) >= wanted && (shine(tried) > shine(ground)) === light) most = middle
        else least = middle
    }
    return mixed(colour, towards, most)
}

// ---- Like the panel --------------------------------------------------------
// Which style goes with a decoration: by the kind it is of, and by itself
// where it has one of its own.
const stylesOfFamily = {
    alien: "hunter", "sci-fi": "circuit", starship: "hull", "starship-hull": "hull", "starship-front": "hull", "starship-inside": "hull",
    "starship-console": "segment", energy: "neon", galactic: "orbit", magic: "editorial", exotic: "flare", precious: "velvet", gem: "prism",
    jewellery: "deco", runes: "chisel", vines: "ribbon", branches: "brush", trunks: "slab", stone: "chisel",
    "wizard-tools": "fable", "wizard-hall": "fable", "wizard-houses": "scribe"
}
const stylesOfLook = {
    "alien-pods-green": "orbit", "alien-pods-white": "orbit", "alien-pods-black": "orbit", "alien-legend": "orbit", "alien-core": "circuit",
    "alien-vortex": "orbit", "alien-green-gauges": "circuit", "alien-hud": "segment", "alien-chassis-lunar": "orbit",
    "neon-grid": "neon", "mecha-plate": "trap", "holo-rail": "orbit", "quantum-wave": "liquid", "hex-hive": "prism", "plasma-conduit": "neon",
    "starship-console": "tower", "starship-bridge": "tower", "starship-alert": "tower", "starship-deck": "tower", "starship-warp": "wide",
    "starship-saucer": "wide", "starship-biomech": "hunter", "starship-light-table": "mono", "starship-console-amber": "ticker",
    "starship-battle": "trap", "collective-hull": "matrix", "raptor-hull": "hunter", "star-cruiser-hull": "wide",
    spellbook: "fable", "magic-wand": "fable", "potion-glass": "liquid", runestone: "chisel", "celtic-knot": "scribe", "owl-feather": "brush",
    "dragon-scale": "chisel", "gothic-cathedral": "scribe", "wizard-arches": "flare", "wizard-emerald": "velvet", "wizard-scarlet": "fable",
    "wizard-sapphire": "editorial", "art-deco": "deco", "steampunk-brass": "slab", "ocean-tide": "liquid", "candy-pop": "balloon",
    "bamboo-grove": "brush", "royal-crown": "velvet", "castle-battlement": "slab", "elven-vine": "ribbon", "frost-crystal": "prism",
    "gilded-porcelain": "velvet", "enchanted-moss": "flow", "serpent-coil": "hunter", "agate-flow": "flow", "volcanic-rift": "chisel",
    "moroccan-mosaic": "deco", "azure-palace": "flare", "obsidian-shard": "prism", "iridescent-shell": "flow",
    "laser-gate": "segment", "plasma-arc": "liquid", "force-field": "orbit",
    "golden-throne": "velvet", "white-gold-halo": "editorial", "rose-gold-bloom": "ribbon", "blue-gold-frost": "prism", "purple-gold-mystic": "fable",
    "black-gold-noir": "deco", "green-gold-leaf": "flare", "red-gold-ember": "chisel", "grey-gold-frame": "deco", "silver-moon": "editorial",
    "platinum-edge": "tower", "gold-leaf-scroll": "editorial", "bright-gold-crown": "velvet", "nero-portoro": "deco",
    "black-marble-cathedral": "scribe", "white-marble-halo": "editorial", "ruby-cathedral": "scribe", "opal-dream": "flow",
    "aquamarine-wave": "liquid", "chrysocolla-ripple": "liquid", "pink-tourmaline-bloom": "ribbon", "peridot-vine": "ribbon",
    "red-jasper-totem": "chisel", "moss-agate-grove": "flare", "carnelian-band": "slab", "citrine-sun": "flare", "topaz-rays": "deco",
    "carina-nebula": "orbit", "deep-field": "duo", "southern-ring-nebula": "wide",
    "birch-branch": "marker", "cedar-log": "slab", "mossy-trunk": "flow", "broken-concrete-beam": "trap", "river-pebbles": "balloon",
    "marble-column": "editorial", driftwood: "brush", "racing-broom": "scribe", "wizards-map": "scribe", "gilded-grimoire": "fable",
    "yellow-gold-filigree": "velvet", "white-gold-tiara": "editorial", "gold-leaf-byzantine": "flare", "rose-gold-torsade": "ribbon",
    "red-gold-cabochon": "chisel", "green-gold-nouveau": "ribbon", "purple-gold-halo": "velvet", "copper-torc": "slab"
}
// By what a panel without a decoration is made of.
const stylesOfMaterial = {
    river: "liquid", magma: "chisel", plasma: "neon", glass: "duo", crystal: "prism", neon: "neon", aurora: "flow", lightning: "circuit",
    metallic: "hull", futuristic: "orbit", organic: "flare", lime: "trap", platform: "wide", plate: "hull", "floating-glass": "tower", pedestal: "slab"
}
// The looks whose lines are light, and those whose trim is a polished metal.
const lit = ["alien", "sci-fi", "starship", "starship-hull", "starship-front", "starship-console", "starship-inside", "energy", "galactic", "runes"]
const metal = ["precious", "jewellery"]
const golden = ["wizard-arches", "wizard-sapphire", "celtic-knot", "art-deco", "steampunk-brass", "royal-crown", "gilded-porcelain", "moroccan-mosaic",
                "white-marble-halo", "nero-portoro", "gilded-grimoire", "racing-broom", "mecha-plate"]
// The style for a panel: `worn` { family, own: its decoration } or null, and
// the name of its material.
function styleLike(worn, material) {
    const own = worn && worn.own ? String(worn.own.id) : ""
    return stylesOfLook[own] || (worn ? stylesOfFamily[String(worn.family)] : "") || stylesOfMaterial[String(material || "")] || usualStyle
}
// Colours and light like the panel's: of its lamps or its trim (`lamp`, as
// WidgetGlass.lampOf answers it, or null), else of the panel itself (`tone`).
function lookLike(worn, material, lamp, tone) {
    const own = worn && worn.own ? String(worn.own.id) : "", family = worn ? String(worn.family) : ""
    const bright = colour => {
        const most = Math.max(colour.r, colour.g, colour.b, 0.05)
        return { r: colour.r / most, g: colour.g / most, b: colour.b / most }
    }
    const main = bright(lamp || (tone ? mixed(tone, white, 0.12) : white))
    const spread = Math.max(main.r, main.g, main.b) - Math.min(main.r, main.g, main.b)
    // One that is all but grey stays so; any other keeps enough of its colour
    // to be seen as that.
    const deep = spread < 0.12 ? mixed(main, { r: 0.62, g: 0.7, b: 0.82 }, 0.35) : main
    const shines = lit.includes(family) || ["plasma", "neon", "lightning", "aurora", "magma", "futuristic"].includes(String(material || ""))
    const made = {
        upper: hex(mixed(deep, white, shines ? 0.72 : 0.8)), lower: hex(shines ? mixed(deep, white, 0.1) : mixed(deep, black, 0.06)),
        onLight: [hex(mixed(deep, black, 0.42)), hex(mixed(deep, black, 0.78))], faint: 0.28
    }
    if (shines)
        return Object.assign(made, { glow: 0.42, back: 0.4, shine: 0.45, light: { glow: 0 } })
    if (metal.includes(family) || golden.includes(own))
        return Object.assign(made, { metal: 0.6, rim: 1, shade: 0.65, bevel: 1.05, light: { metal: 0.45 } })
    if (family === "gem" || material === "crystal")
        return Object.assign(made, { clear: 0.22, film: 0.16, back: 0.7, rim: 1.15, shine: 0.7, light: { clear: 0, film: 0.1 } })
    if (["river", "glass", "floating-glass"].includes(String(material || "")) || stylesOfLook[own] === "liquid")
        return Object.assign(made, { back: 0.7, shine: 0.8, metal: 0.25, bevel: 1.2 })
    if (["branches", "vines", "trunks", "stone"].includes(family))
        return Object.assign(made, { shine: 0.12, rim: 0.75, shade: 0.7, bevel: 1.25, back: 0.15 })
    return Object.assign(made, { back: 0.35 })
}

// ---- What the viewer chose -------------------------------------------------
// `choices`: { style, finish, colour, strength }; `panel`: { worn, material,
// lamp, tone }. Answers { id: the style, family: its letters' ("" for the
// widget's own), symbols: the family of its symbols, look, strength }; null
// for widgets as Plasma draws them.
function dress(choices, panel) {
    const chosen = String(choices.style || "plain"), like = panel || {}
    const id = chosen === "panel" ? styleLike(like.worn, like.material) : chosen
    const own = style(id)
    if (!own && id !== "own")
        return null
    const finish = String(choices.finish || "own"), colour = parsed(choices.colour)
    let look = own ? own.look : Looks.finishes.porcelain
    if (finish === "panel" || (finish === "own" && chosen === "panel"))
        look = lookLike(like.worn, like.material, like.lamp, like.tone)
    else if (finish === "custom" && colour)
        // Its letters in the viewer's colour, lit as the style is.
        look = Object.assign({}, look, { many: null, keep: false, upper: hex(mixed(colour, white, 0.5)), lower: hex(mixed(colour, black, 0.08)),
                                         onLight: [hex(mixed(colour, black, 0.12)), hex(mixed(colour, black, 0.55))], shadowColour: "",
                                         light: Object.assign({}, look.light || {}, { many: null }) })
    else if (Looks.finishes[finish])
        look = Looks.finishes[finish]
    return { id: own ? own.id : "own", family: own ? familyOf(own.id) : "", symbols: familyOf(own ? own.id : usualStyle), look: look,
             strength: choices.strength === undefined ? 0.5 : Math.max(0, Math.min(1, Number(choices.strength))) }
}
// One symbol's (or, "", the letters') colours and lights as the shader takes
// them, on something light or dark: `ground` { r, g, b }, where it is known,
// so that they can be read there.
function worn(dressed, symbol, onLight, ground) {
    const own = Object.assign({}, Looks.usual, dressed.look, onLight ? dressed.look.light || {} : {})
    let pair = onLight && !own.keep ? own.onLight : [own.upper, own.lower]
    if (symbol && own.many)
        pair = own.many[symbol] || own.many[symbol.split("-")[0]] || pair
    const upper = readable(parsed(pair[0]), ground, !onLight, onLight ? 3.4 : 5), lower = readable(parsed(pair[1]), ground, !onLight, onLight ? 5 : 3.4)
    // 0.5: as it was made; less is flatter.
    const much = 0.08 + 1.84 * dressed.strength, within = (value, most) => Math.min(most, value * much)
    return {
        upper: hex(upper), lower: hex(lower), bevel: own.bevel * (0.6 + 0.4 * much), rim: within(own.rim, 1.6), shade: within(own.shade, 1.1),
        back: within(own.back, 1), shine: within(own.shine, 1), sharp: own.sharp, metal: Math.min(1, own.metal * Math.min(1.25, much)),
        clear: own.clear * Math.min(1, much), film: Math.min(0.8, own.film * much), drop: own.drop, faint: own.faint,
        shadow: within(own.shadow, 0.85), shadowColour: own.shadowColour || hex(mixed({ r: 0, g: 0, b: 0 }, lower, onLight ? 0.3 : 0.14)),
        glow: within(own.glow, 0.95), glowColour: hex(mixed(lower, upper, 0.25))
    }
}

// ---- The symbols -----------------------------------------------------------
const codes = name => {
    const at = Looks.symbols.indexOf(name)
    return at < 0 ? { front: "", faint: "" } : { front: String.fromCharCode(0xe000 + at), faint: String.fromCharCode(0xe100 + at) }
}
// So many of `most` for a number of a hundred or a word in an icon's name.
function amount(name, most) {
    const digits = /(?:^|-)(\d{1,3})(?:-|$)/.exec(name)
    if (digits) return Math.max(0, Math.min(most, Math.ceil(Number(digits[1]) * most / 100 - 0.001)))
    const words = [["excellent", 1], ["full", 1], ["high", 1], ["good", 0.75], ["ok", 0.5], ["medium", 0.5], ["low", 0.25], ["weak", 0.25],
                   ["caution", 0.12], ["empty", 0], ["none", 0]]
    for (const [word, part] of words)
        if (name.split("-").includes(word))
            return Math.round(most * part)
    return -1
}
// A network that is in reach and not connected yet.
const waits = /-(available|acquiring)(-|$)/
// The symbol an icon shows, by the name it goes under in the icon themes, ""
// for one that no style has.
const symbolsOf = [
    [/^network-(wireless|unavailable)/, name => /hotspot/.test(name) ? "hotspot" : /bluetooth/.test(name) ? "bluetooth"
        : /-(off|disconnected|disabled|unavailable)|network-unavailable/.test(name) ? "wifi-off"
        : "wifi-" + (waits.test(name) ? 0 : amount(name, 4) < 0 ? 4 : amount(name, 4))],
    [/^network-(wired|offline|connect|disconnect)/, name => /unavailable|disconnect|offline|-off/.test(name) || waits.test(name) ? "wired-off" : "wired"],
    [/^(network-flightmode|airplane-mode)/, name => /-off/.test(name) ? "wifi-off" : "flight"],
    [/^network-(mobile|cellular)/, name => "mobile-" + (waits.test(name) || /-(off|unavailable)/.test(name) ? 0 : amount(name, 4) < 0 ? 4 : amount(name, 4))],
    [/^network-vpn/, () => "vpn"],
    [/bluetooth/, name => /(activated|active|connected|paired)/.test(name) && !/(inactive|disconnected)/.test(name) ? "bluetooth-on" : /(inactive|disabled|-off|disconnected)/.test(name) ? "bluetooth-off" : "bluetooth"],
    [/^(audio-volume|audio-ready|player-volume)/, name => /mute/.test(name) ? "volume-0" : "volume-" + Math.max(1, amount(name, 3) < 0 ? 3 : amount(name, 3))],
    [/^(audio-input-mic|microphone|mic-)/, name => /(mute|-off|disabled)/.test(name) ? "mic-off" : "mic"],
    [/^audio-head/, () => "headphones"],
    [/^battery/, name => {
        const level = amount(name, 10)
        return /missing|unavailable/.test(name) ? "battery-none" : level < 0 ? (/^battery(-charging)?$/.test(name) ? (/charging/.test(name) ? "charging-10" : "battery-10") : "")
            : (/charging|charged/.test(name) && !/discharging/.test(name) ? "charging-" : "battery-") + level
    }],
    [/^(notification|preferences-desktop-notification)/, name => /(disabled|dnd|-off|silent)/.test(name) ? "bell-off" : /(-active|-new|unread)/.test(name) ? "bell-on" : "bell"],
    [/^(klipper|edit-paste|clipboard)/, () => "clipboard"],
    [/^(video-display-brightness|display-brightness|brightness)/, () => "brightness"],
    [/^(redshift|night-light|nightlight)/, name => /(-off|-day)/.test(name) ? "sun" : "night"],
    [/^(device-notifier|drive-|media-removable|media-flash|media-eject)/, () => "drive"],
    [/^media-playback-(playing|start)/, () => "play"],
    [/^media-playback-(paused?|stopped)/, () => "pause"],
    [/^(emblem-music|media-album|audio-x-generic|multimedia-player)/, () => "note"],
    [/^(kdeconnect|phone|smartphone)/, () => "phone"],
    [/^(printer|document-print)/, () => "printer"],
    [/^(update-|software-update|system-software-update|plasmadiscover)/, () => "update"],
    // (Which lock is on, a virtual keyboard or a touchpad switched off, and a
    // camera that is not filming are told by Plasma's own icons, which stay.)
    [/^(input-keyboard(?!-virtual-)|keyboard)/, () => "keyboard"],
    [/^input-touchpad(?!-off)/, () => "touchpad"],
    [/^(arrow|go|pan)-up$/, () => "up"], [/^(arrow|go|pan)-down$/, () => "down"],
    [/^(arrow|go|pan)-(left|previous)$|^go-previous$/, () => "left"], [/^(arrow|go|pan)-(right|next)$|^go-next$/, () => "right"],
    [/^camera(?!-(off|ready))/, () => "camera"],
    [/^(system-lock-screen|object-locked|lock)$/, () => "lock"],
    [/^(security-|firewall)/, () => "shield"],
    [/^system-shutdown$/, () => "power"], [/^(system-reboot|view-refresh)$/, () => "restart"], [/^system-log-out$/, () => "leave"],
    [/^(system-switch-user|system-users)$/, () => "user"], [/^system-suspend$/, () => "sleep"], [/^system-(suspend-)?hibernate$/, () => "hibernate"],
    [/^(dialog-information|help-about|documentinfo)$/, () => "info"],
    [/^(dialog-warning|emblem-warning|emblem-important|data-warning)$/, () => "warning"],
    [/^weather-/, name => /storm/.test(name) ? "storm" : /(snow|hail|sleet)/.test(name) ? "snow" : /(rain|shower|drizzle)/.test(name) ? "rain"
        : /(fog|mist|haze)/.test(name) ? "fog" : /(few-clouds|clouds)(-day)?$/.test(name) && !/night|many/.test(name) ? "sun-cloud" : /(cloud|overcast|wind)/.test(name) ? "cloud"
        : /night/.test(name) ? "moon" : /clear/.test(name) ? "sun" : ""],
    [/^(view-calendar|office-calendar|calendar)/, () => "calendar"],
    [/^(search|edit-find|system-search|plasma-search)$/, () => "search"],
    [/^(configure|settings-configure)$/, () => "settings"],
    [/^(mail-|internet-mail)/, () => "mail"]
]
// (A connection that does not reach the internet has a mark on Plasma's icon,
// which stays.)
const limited = /^network-.*-limited(-symbolic|-locked)*(\.svgz?)?$/
function plainName(source) { return typeof source === "string" ? source.replace(/^.*\//, "").replace(/\.svgz?$/, "").replace(/(-symbolic|-locked)+$/, "") : "" }
function symbolFor(source) {
    const name = plainName(source)
    if (limited.test(name)) return ""
    for (const [like, told] of symbolsOf)
        if (name.length > 0 && like.test(name))
            return told(name)
    return ""
}
// Whether an icon is a plain sign in its text's colour, not a picture in
// colours of its own.
function isSign(source, mask) { return mask || (typeof source === "string" && /-symbolic(\.svgz?)?$/.test(source)) }

// Whether a text draws signs with a font of its own, by letters that stand for
// nothing in any other or by the font's name; and whether there are coloured
// pictures in it.
function holdsSigns(text, font) { return /[\ue000-\uf8ff]|[\udb80-\udbff]/.test(String(text)) || /icon|symbol|awesome/i.test(String(font)) }
function holdsPictures(text) {
    return /[\ud83c-\ud83e]|\ufe0f|[\u231a\u231b\u23e9-\u23ec\u23f0\u23f3\u25fd\u25fe\u2614\u2615\u2648-\u2653\u267f\u2693\u26a1\u26aa\u26ab\u26bd\u26be\u26c4\u26c5\u26ce\u26d4\u26ea\u26f2\u26f3\u26f5\u26fa\u26fd\u2705\u270a\u270b\u2728\u274c\u274e\u2753-\u2755\u2757\u2795-\u2797\u27b0\u27bf\u2b1b\u2b1c\u2b50\u2b55]/.test(String(text))
}

// How fine a picture of letters is made that are drawn solid from it: some
// times as fine as the screen, for their edges are read from it.
function fineness(width, height, density) {
    const times = 3 * Math.max(1, density), most = Math.min(times, 2048 / Math.max(1, width), 1024 / Math.max(1, height))
    return Qt.size(Math.max(1, Math.ceil(width * most)), Math.max(1, Math.ceil(height * most)))
}
