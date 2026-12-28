.pragma library

// How much of a bar each panel decoration takes across it, and how large an
// icon stands inside it: so that a bar draws it as large as it has room for,
// with its icons in it, from the first picture on.

// The room a bar keeps at its sides (pixels).
const barMargin = 4

// By decoration, in half-widths of its band: how far all it draws reaches from
// its line into the screen and towards the screen's edge; half the largest
// icon that stands in the middle of the arch or step drawn for it (where it
// has room for the largest, on a look without them), and how far into the
// screen from the line that is; how far along the line that arch or step
// reaches from the icon's middle (0 for a look without them); and how deep the
// band is where the bar's widgets stand (DecorationJob.bandAcross). Measured by
// tests/tst_DecorationReach.qml, which says what to write here for a look that
// has changed.
const reaches = {
    "alien-pods-green": [1, 1, 0.98, 0, 0, 1.37],
    "alien-pods-white": [1, 1, 0.98, 0, 0, 1.37],
    "alien-pods-black": [1, 1, 0.98, 0, 0, 1.37],
    "alien-legend": [1, 1, 0.98, 0, 0, 1.3],
    "alien-area": [1, 1, 0.98, 0, 0, 1.46],
    "alien-talon": [1.64, 1, 0.94, 0.2, 0.8, 1.8],
    "alien-vents": [1, 1, 0.98, 0, 0, 1.52],
    "alien-core": [0.63, 0.63, 0.58, 0, 0, 1],
    "cyber-frame": [1.35, 1.02, 1.16, 0.18, 1.2, 1.8],
    "neon-grid": [0.84, 0.84, 0.78, 0, 0, 1.4],
    "mecha-plate": [1.03, 1, 0.98, 0, 0, 1.8],
    "holo-rail": [0.49, 0.49, 0.44, 0, 0, 0.7],
    "circuit-trace": [1.35, 1.35, 0.98, 0, 0, 1.8],
    "quantum-wave": [1.3, 1.3, 1.02, 0.08, 0, 1.82],
    "hex-hive": [1, 1, 0.98, 0, 0, 1.46],
    "plasma-conduit": [0.73, 0.73, 0.68, 0, 0, 1.2],
    "starship-console": [1.9, 0.75, 0.86, 0.13, 0, 1.55],
    "starship-bridge": [1.9, 0.75, 0.86, 0.13, 0, 1.55],
    "starship-alert": [1, 0.75, 0.86, 0.13, 0, 1.55],
    "starship-deck": [2.1, 0.6, 0.78, 0.2, 0, 1.4],
    "starship-hull": [1, 1, 0.98, 0, 0, 1.8],
    "starship-warp": [0.74, 0.74, 0.68, 0, 0, 1.2],
    "starship-saucer": [1.58, 1.55, 1.26, 0, 1.6, 1.8],
    "wizard-arches": [2.28, 1.69, 1.2, 0.63, 1.25, 1.8],
    "wizard-emerald": [2.28, 1.69, 1.2, 0.63, 1.25, 1.8],
    "wizard-scarlet": [2.13, 1.64, 1.44, 0.25, 1.4, 1.8],
    "wizard-sapphire": [2.28, 1.69, 1.2, 0.63, 1.25, 1.8],
    "spellbook": [1.36, 1.36, 0.98, 0, 0, 1.8],
    "magic-wand": [1.24, 1.22, 0.98, 0, 0, 0.58],
    "potion-glass": [1.27, 1.25, 0.98, 0, 0, 1.82],
    "starry-night": [1.63, 1, 1.16, 0.3, 1.5, 1.8],
    "runestone": [1.08, 1.08, 1.06, 0, 0, 1.96],
    "celtic-knot": [1.02, 1.02, 0.98, 0, 0, 1.8],
    "owl-feather": [1.18, 1.18, 0.98, 0, 0, 1.82],
    "dragon-scale": [1.35, 1, 0.98, 0, 0, 1.82],
    "gothic-cathedral": [2.13, 1.63, 1.44, 0.25, 1.4, 1.8],
    "art-deco": [1.93, 1.93, 1.26, 0, 1, 1.8],
    "steampunk-brass": [1.03, 1, 0.98, 0, 0, 1.8],
    "ocean-tide": [1.35, 1, 0.98, 0, 0, 1.82],
    "candy-pop": [1, 1, 0.98, 0, 0, 1.8],
    "bamboo-grove": [0.93, 0.9, 0.88, 0, 0, 1.6],
    "royal-crown": [1.98, 1.03, 1.06, 0.28, 1.1, 1.8],
    "castle-battlement": [1.55, 1, 0.98, 0, 0, 1.8],
    "elven-vine": [1.35, 1.35, 0.98, -0.04, 0, 1.81],
    "frost-crystal": [1.95, 1.4, 0.98, 0, 0, 1.86],
    "gilded-porcelain": [1.93, 1.47, 1.14, 0.4, 1.1, 1.8],
    "enchanted-moss": [1.45, 1.25, 1, 0, 0, 1.87],
    "serpent-coil": [1.47, 1.43, 1.06, 0.08, 0, 0.76],
    "agate-flow": [1.47, 1.3, 1.12, 0.12, 0, 1.86],
    "volcanic-rift": [1.35, 1.3, 0.98, 0.04, 0, 1.85],
    "moroccan-mosaic": [1.83, 1.43, 1.32, 0.2, 1.3, 1.8],
    "azure-palace": [1.27, 1, 1.12, 0.13, 1.5, 1.8],
    "starship-battle": [1, 1, 0.98, 0, 0, 1.8],
    "starship-deckplate": [1.03, 1, 0.98, 0, 0, 1.8],
    "obsidian-shard": [1.42, 1.42, 1.16, 0, 1.25, 1.8],
    "iridescent-shell": [1.02, 1, 0.98, 0, 0, 1.8],
    "golden-throne": [1.98, 1.03, 1.06, 0.28, 1.1, 1.8],
    "white-gold-halo": [1.02, 1.02, 0.98, 0, 0, 1.8],
    "rose-gold-bloom": [1.63, 1.3, 1.1, 0.15, 1.3, 1.8],
    "blue-gold-frost": [1.93, 1.4, 0.98, 0, 0, 1.88],
    "purple-gold-mystic": [2.18, 1.58, 1.2, 0.57, 1.25, 1.8],
    "black-gold-noir": [1.93, 1.93, 1.26, 0, 1, 1.8],
    "green-gold-leaf": [1.35, 1.35, 0.98, -0.04, 0, 1.81],
    "red-gold-ember": [1.3, 1, 1.14, 0.15, 1.2, 1.8],
    "grey-gold-frame": [1.3, 1, 1.14, 0.15, 1.2, 1.8],
    "silver-moon": [1.52, 1, 1.12, 0.25, 1.5, 1.8],
    "platinum-edge": [1.3, 1, 1.14, 0.15, 1.2, 1.8],
    "gold-leaf-scroll": [1.36, 1.36, 0.98, 0, 0, 1.8],
    "bright-gold-crown": [1.98, 1.03, 1.06, 0.28, 1.1, 1.8],
    "diamond-facet": [1.47, 1.47, 1.18, 0, 1.25, 1.8],
    "crystal-spire": [2.31, 1, 0.98, 0, 0, 1.8],
    "amethyst-geode": [1.38, 1.33, 1.02, 0.18, 1.5, 1.84],
    "sapphire-crown": [1.98, 1.03, 1.06, 0.28, 1.1, 1.8],
    "ruby-cathedral": [2.13, 1.63, 1.44, 0.25, 1.4, 1.8],
    "emerald-arches": [2.18, 1.58, 1.2, 0.57, 1.25, 1.8],
    "topaz-rays": [1.72, 1, 0.98, 0.04, 0, 1.85],
    "aquamarine-wave": [1.35, 1, 0.98, 0, 0, 1.82],
    "pink-tourmaline-bloom": [1.63, 1.3, 1.1, 0.15, 1.3, 1.8],
    "peridot-vine": [1.35, 1.35, 0.98, -0.04, 0, 1.81],
    "citrine-sun": [1.72, 1, 0.98, 0.04, 0, 1.85],
    "garnet-shard": [1.47, 1.47, 1.18, 0, 1.25, 1.8],
    "opal-dream": [1.47, 1.3, 1.12, 0.12, 0, 1.86],
    "chrysocolla-ripple": [1.35, 1, 0.98, 0, 0, 1.82],
    "carnelian-band": [1.02, 1, 0.98, 0, 0, 1.8],
    "honey-onyx-talon": [1.62, 1, 0.94, 0.2, 0.8, 1.8],
    "red-jasper-totem": [1, 1, 0.98, 0, 0, 1.8],
    "moss-agate-grove": [1.35, 1.35, 0.98, -0.04, 0, 1.81],
    "nero-portoro": [1.93, 1.93, 1.26, 0, 1, 1.8],
    "black-marble-cathedral": [2.13, 1.63, 1.44, 0.25, 1.4, 1.8],
    "white-marble-halo": [1.02, 1.02, 0.98, 0, 0, 1.8],
    "warp-nacelle": [0.97, 0.97, 0.94, 0, 0, 1.7],
    "plasma-blade-blue": [0.6, 0.6, 0.38, 0, 0, 1.2],
    "plasma-blade-green": [0.6, 0.6, 0.38, 0, 0, 1.2],
    "plasma-blade-red": [0.6, 0.6, 0.38, 0, 0, 1.2],
    "plasma-blade-violet": [0.6, 0.6, 0.38, 0, 0, 1.2],
    "twin-plasma-blade": [0.6, 0.6, 0.38, 0, 0, 1.2],
    "laser-gate": [1.45, 1.45, 0.88, 0, 0, 1.6],
    "plasma-arc": [0.8, 1.15, 0.88, 0, 0, 1.8],
    "force-field": [2.26, 2.26, 1.18, 0, 0, 1.8],
    "carina-nebula": [1.35, 1.1, 0.78, -0.12, 0, 1.15],
    "pillars-of-creation": [1.5, 1.1, 0.92, 0, 0, 1.34],
    "southern-ring-nebula": [1.35, 1.1, 0.78, -0.12, 0, 1.15],
    "tarantula-nebula": [1.32, 1.1, 0.9, 0, 0, 1.29],
    "deep-field": [1.35, 1.1, 0.78, -0.12, 0, 1.15],
    "alien-chassis-lunar": [1.05, 1.05, 1.04, 0, 0, 1.9],
    "alien-chassis-dark": [1.05, 1.05, 1.04, 0, 0, 1.9],
    "runic-stone": [1.07, 1.06, 0.94, -0.03, 0, 1.72],
    "twisted-vine": [1.56, 1.4, 0.88, 0, 0, 0.89],
    "grapevine": [1.95, 1.57, 0.46, 0.23, 0, 0.21],
    "jungle-liana": [0.8, 0.8, 0.94, 0, 0, 0.52],
    "oak-branch": [2.49, 2.51, 0.58, 0, 0, 0.86],
    "birch-branch": [2.15, 2.14, 0.54, 0.01, 0, 0.79],
    "plane-tree-branch": [2.06, 2.06, 0.58, -0.01, 0, 0.88],
    "driftwood": [0.83, 0.81, 0.64, -0.08, 0, 0.68],
    "mossy-trunk": [2.05, 2.69, 1.14, -0.01, 0, 2.01],
    "old-oak-trunk": [2.08, 2.81, 1.14, 0, 0, 2.09],
    "cedar-log": [1.08, 1.09, 1.02, 0.01, 0, 1.84],
    "cracked-pillar": [1.37, 1.38, 0.88, 0, 0, 1.57],
    "marble-column": [1.5, 1.5, 0.88, 0, 0, 1.6],
    "broken-concrete-beam": [0.99, 1, 0.94, -0.01, 0, 1.69],
    "river-pebbles": [1.28, 1.29, 0.98, 0, 0, 1.81],
    "starship-red-core": [1.59, 1.5, 0.98, 0, 0, 1.8],
    "starship-biomech": [1, 1, 0.94, 0, 0, 0.47],
    "starship-command-deck": [1.35, 1.1, 1.22, 0.13, 0, 2],
    "alien-invader-chrome": [1.32, 1.2, 0.98, 0, 0, 1.8],
    "alien-darkstar": [1.05, 1.05, 1.04, 0, 0, 1.9],
    "alien-hud": [1.05, 1.05, 1.04, 0, 0, 1.66],
    "alien-vortex": [1.3, 1.3, 0.84, 0, 0, 1.5],
    "alien-green-gauges": [1.15, 1.15, 0.98, 0, 0, 1.8],
    "starship-light-table": [1.15, 1.15, 1.14, 0, 0, 2.1],
    "starship-console-amber": [1.15, 1.15, 1.14, 0, 0, 2.1],
    "starship-tactical": [1.15, 1.15, 1.14, 0, 0, 2.1],
    "collective-hull": [1.16, 1.16, 1.14, 0, 0, 2.1],
    "raptor-hull": [3.29, 1.11, 1.02, 0.12, 0, 1],
    "star-cruiser-hull": [2.27, 1.06, 0.94, 0, 0, 1.09],
    "racing-broom": [1, 1.04, 0.4, 0, 0, 0.43],
    "knotted-wand": [0.56, 0.56, 0.42, 0, 0, 0.14],
    "floating-candles": [1.35, 1.2, 0.92, 0.02, 0, 1.59],
    "wizards-map": [1.14, 1.15, 1.1, 0, 0, 2.01],
    "crimson-gold-banner": [1.5, 1.29, 0.98, 0, 0, 1.8],
    "emerald-silver-banner": [1.5, 1.29, 0.98, 0, 0, 1.8],
    "sapphire-bronze-banner": [1.5, 1.29, 0.98, 0, 0, 1.8],
    "amber-black-banner": [1.5, 1.29, 0.98, 0, 0, 1.8],
    "gilded-grimoire": [1.35, 1.35, 1.14, 0, 0, 2.1],
    "starship-viewport": [1.9, 1.9, 1.74, 0, 0, 3.3],
    "yellow-gold-filigree": [1.01, 1, 0.9, 0, 0, 2],
    "polished-gold-tennis": [0.6, 0.6, 0.58, 0, 0, 1],
    "bright-gold-guilloche": [1, 1, 0.98, 0, 0, 1.8],
    "white-gold-tiara": [1.64, 0.8, 0.7, 0.16, 1, 1.8],
    "gold-leaf-byzantine": [0.46, 0.46, 0.78, 0, 0, 0.92],
    "rose-gold-torsade": [0.7, 0.7, 0.64, 0, 0, 1.12],
    "red-gold-cabochon": [0.92, 0.92, 0.9, 0, 0, 1.64],
    "green-gold-nouveau": [0.95, 0.95, 0.88, 0, 0, 1.9],
    "blue-gold-channel": [0.82, 0.82, 0.8, 0, 0, 1.44],
    "purple-gold-halo": [0.94, 0.94, 0.92, 0, 0, 1.68],
    "black-gold-deco": [0.92, 0.92, 0.9, 0, 0, 1.64],
    "grey-gold-engine-turned": [1, 1, 0.98, 0, 0, 1.8],
    "silver-bright-cut": [0.94, 0.94, 0.92, 0, 0, 1.68],
    "platinum-deco-baguettes": [0.82, 0.82, 0.8, 0, 0, 1.44],
    "copper-torc": [0.68, 0.68, 0.62, 0, 0, 1.08],
}

// The looks too thin for a bar's widgets that have a body as deep as those ask
// in a bar that holds some (`bar.full` of DecorationCatalogue): how far they
// reach then, each way, and how deep the band is where the widgets stand.
const fuller = {
    "racing-broom": [1.24, 1.28, 1.15],
    "knotted-wand": [0.92, 0.92, 0.94],
    "starship-biomech": [1, 1, 1.12],
}

// The looks whose icons hang beside them in a bar, each from a shoot of its own
// (PanelButtons.hangingIcons), in half-widths too: how far what is drawn
// reaches from its line into the screen, those shoots left out, and towards the
// screen's edge, where it lies; and how far its wood does where the icons hang
// and how deep it is for a bar's widgets.
const hanging = {
    "twisted-vine": [1.66, 0.85, 0.85, 1.02],
    "grapevine": [1.66, 0.76, 0.76, 0.82],
    "jungle-liana": [0.81, 0.81, 0.81, 0.98],
    "oak-branch": [1.34, 0.66, 0.66, 0.86],
    "birch-branch": [1.1, 0.57, 0.57, 0.77],
    "plane-tree-branch": [1.27, 0.62, 0.62, 0.85],
    "mossy-trunk": [1.56, 1.5, 1.21, 2],
    "old-oak-trunk": [1.63, 1.65, 1.28, 2.08],
    "enchanted-moss": [1.45, 1.25, 1.45, 1.87],
}
// How thick their wood is at the least, by the size of the icons that hang
// from it: one that carries them, not a twig.
const leastWood = 0.85

// The looks whose ends are drawn out thin (a point, an antenna, a tendril): how
// far in from its start and from its end, in half-widths, the band is six
// tenths as wide as it is elsewhere, both ways from its line. A bar's first icon
// starts there and its last one ends there, not on what is thinner.
const tips = {
    "dragon-scale": [0.77, 1.58],
    "elven-vine": [1.83, 1.79],
    "green-gold-leaf": [1.83, 1.79],
    "peridot-vine": [1.83, 1.79],
    "moss-agate-grove": [1.83, 1.79],
    "starship-red-core": [1.64, 1.6],
    "starship-command-deck": [1.51, 1.47],
    "alien-invader-chrome": [1.83, 1.79],
    "alien-vortex": [2.4, 2.36],
    "alien-green-gauges": [1.85, 1.82],
    "raptor-hull": [3.19, 3.12],
    "star-cruiser-hull": [2.67, 0.4],
    "warp-nacelle": [0.23, 1.41],
    "serpent-coil": [0.23, 2.45],
}

// The share of the size set below which an icon is not made to fit: a branch,
// a wand or a blade of light is meant to be thinner than what stands on it.
const leastIconShare = 0.5
function thinner(own) { return Math.min(own[2] / 0.85, 2.4 * own[2] / (own[0] + own[1])) < leastIconShare }

// How deep a bar has to be for a decoration along it to have `holds` pixels of
// room across its band for the bar's widgets (0 for none), and room beside it
// for icons `icon` pixels large where they hang (`edge`: the screen's the bar is
// on); 0 for one that asks for nothing: thinner than what stands on it, or not
// known here.
function barDepth(id, holds, icon, edge) {
    return depthFor(id, bandFor(id, holds, icon), holds, icon, edge)
}
// Half how wide its band is then.
function bandFor(id, holds, icon) {
    const own = reaches[id], hung = hanging[id], room = hung ? hung[3] : fuller[id] ? fuller[id][2] : own && !thinner(own) ? own[5] : 0
    return Math.max(holds > 0 && room > 0 ? holds / room : 0, hung ? leastWood * icon / (hung[1] + hung[2]) : 0)
}

// How deep it has to be for a band `half` wide each way from its line.
function depthFor(id, half, holds, icon, edge) {
    const own = holds > 0 && fuller[id] || reaches[id], hung = hanging[id]
    if (!own || !(half > 0)) return 0
    return Math.ceil(hung ? Math.max((hung[1] + hung[2]) * half + (1 + airUnder(edge)) * icon, (hung[0] + hung[1]) * half)
                          : (own[0] + own[1]) * half) + 2 * barMargin
}
// How it lies on a bar set to `set` pixels that grows, up to `most` (0: it does
// not), for what it holds (barFit).
function usualFit(id, icon, set, holds, edge, most) {
    return barFit(id, icon, Math.max(set, Math.min(barDepth(id, holds, icon, edge), most)), holds, edge)
}

// How far the icons hang from the wood, by their own size: under it (a bar at
// the top) by the length of what they hang by, beside and over it clear of it.
function airUnder(edge) { return edge === "top" ? 0.26 : 0.08 }

// A look the icons hang beside, along a bar as barFit has it: it lies along the
// screen's edge, as thick as they and the bar's widgets ask, and they hang on
// its other side as large as was set (`hung`). Where the bar has no room for
// both, both are smaller.
function hangingFit(id, icon, thick, holds, edge, half) {
    const own = hanging[id], out = own[0], inward = own[1], deep = inward + own[2]
    const room = thick - 2 * barMargin, tall = 1 + airUnder(edge), asked = half > 0 ? half : bandFor(id, holds, icon)
    const share = Math.min(1, room / (deep * asked + tall * icon))
    const wide = Math.max(4, Math.min(asked * share, room / (out + inward)))
    const held = Math.max(6, Math.floor(Math.min(icon * share, (room - deep * wide) / tall)))
    const toEdge = Math.round(room / 2 - inward * wide), halfWidth = Math.min(wide, (room / 2 - toEdge) / inward)
    return { halfWidth: halfWidth, toEdge: toEdge, icon: held, bay: 0, thin: false, hung: true,
             iconToEdge: toEdge - Math.round(own[2] * halfWidth + (tall - 0.5) * held) }
}

// A decoration along a bar `thick` pixels deep that was set to have icons
// `icon` pixels large and has to hold widgets that ask for `holds` pixels
// across (0 for none): half how wide its band is drawn (`halfWidth`), how far
// its line stands from the bar's middle towards the screen's edge (`toEdge`:
// one that rises farther into the screen is drawn larger so), how large its
// icons are (`icon`), how far from the bar's middle towards that edge they
// stand (`iconToEdge`), and how much farther in from the band's end the first
// of them starts for its arch or step to be whole (`bay`). Whole pixels, but
// for the half-width. `thin`: thinner than what stands on it, by its nature.
// `hung`: they hang beside it (hangingFit; `edge`: the screen's the bar is on).
// `half`: half how wide the band is to be instead.
// Null for a decoration not known here.
function barFit(id, icon, thick, holds, edge, half) {
    const own = reaches[id], drawn = holds > 0 && fuller[id] || own
    if (!own || !(icon > 0) || !(thick > 2 * barMargin)) return null
    if (hanging[id]) return hangingFit(id, icon, thick, holds, edge, half)
    const asked = half > 0 ? half : Math.max(6, icon / 1.7, bandFor(id, holds, icon)), room = thick / 2 - barMargin, out = drawn[0], inward = drawn[1]
    const wide = Math.min(asked, 2 * room / (out + inward))
    const toEdge = Math.round(Math.max(0, wide * out - room) - Math.max(0, wide * inward - room))
    const halfWidth = Math.max(4, Math.min(wide, (room + toEdge) / out, (room - toEdge) / inward))
    const thin = thinner(own)
    const held = thin ? icon : Math.min(icon, Math.floor(2 * own[2] * halfWidth))
    const bay = own[4] > 0 ? Math.max(0, Math.ceil(own[4] * halfWidth - held / 2)) : 0
    return { halfWidth: halfWidth, toEdge: toEdge, icon: held, iconToEdge: toEdge - (thin ? 0 : Math.round(own[3] * halfWidth)), bay: bay, thin: thin }
}
