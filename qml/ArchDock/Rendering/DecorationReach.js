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
// screen from the line that is; and how far along the line that arch or step
// reaches from the icon's middle (0 for a look without them). Measured by
// tests/tst_DecorationReach.qml, which says what to write here for a look that
// has changed.
const reaches = {
    "alien-pods-green": [1, 1, 0.98, 0, 0],
    "alien-pods-white": [1, 1, 0.98, 0, 0],
    "alien-pods-black": [1, 1, 0.98, 0, 0],
    "alien-legend": [1.14, 1.13, 0.98, 0, 0],
    "alien-area": [1, 1, 0.98, 0, 0],
    "alien-talon": [1.64, 1, 0.94, 0.2, 0.8],
    "alien-vents": [1, 1, 0.98, 0, 0],
    "alien-core": [0.63, 0.63, 0.58, 0, 0],
    "cyber-frame": [1.35, 1.02, 1.16, 0.18, 1.2],
    "neon-grid": [0.84, 0.84, 0.78, 0, 0],
    "mecha-plate": [1.03, 1, 0.98, 0, 0],
    "holo-rail": [0.49, 0.49, 0.44, 0, 0],
    "circuit-trace": [1.35, 1.35, 0.98, 0, 0],
    "quantum-wave": [1.3, 1.3, 1.02, 0.08, 0],
    "hex-hive": [1, 1, 0.98, 0, 0],
    "plasma-conduit": [0.73, 0.73, 0.68, 0, 0],
    "starship-console": [1.9, 0.75, 0.86, 0.13, 0],
    "starship-bridge": [1.9, 0.75, 0.86, 0.13, 0],
    "starship-alert": [1, 0.75, 0.86, 0.13, 0],
    "starship-deck": [2.1, 0.6, 0.78, 0.2, 0],
    "starship-hull": [1, 1, 0.98, 0, 0],
    "starship-warp": [0.74, 0.74, 0.68, 0, 0],
    "starship-saucer": [1.58, 1.55, 1.26, 0, 1.6],
    "wizard-arches": [2.28, 1.69, 1.2, 0.63, 1.25],
    "wizard-emerald": [2.28, 1.69, 1.2, 0.63, 1.25],
    "wizard-scarlet": [2.13, 1.64, 1.44, 0.25, 1.4],
    "wizard-sapphire": [2.28, 1.69, 1.2, 0.63, 1.25],
    "spellbook": [1.36, 1.36, 0.98, 0, 0],
    "magic-wand": [1.24, 1.22, 0.98, 0, 0],
    "potion-glass": [1.27, 1.25, 0.98, 0, 0],
    "starry-night": [1.63, 1, 1.16, 0.3, 1.5],
    "runestone": [1.08, 1.08, 1.06, 0, 0],
    "celtic-knot": [1.02, 1.02, 0.98, 0, 0],
    "owl-feather": [1.18, 1.18, 0.98, 0, 0],
    "dragon-scale": [1.35, 1, 0.98, 0, 0],
    "gothic-cathedral": [2.13, 1.63, 1.44, 0.25, 1.4],
    "art-deco": [1.93, 1.93, 1.26, 0, 1],
    "steampunk-brass": [1.03, 1, 0.98, 0, 0],
    "ocean-tide": [1.35, 1, 0.98, 0, 0],
    "candy-pop": [1, 1, 0.98, 0, 0],
    "bamboo-grove": [0.93, 0.9, 0.88, 0, 0],
    "royal-crown": [1.98, 1.03, 1.06, 0.28, 1.1],
    "castle-battlement": [1.55, 1, 0.98, 0, 0],
    "elven-vine": [1.35, 1.35, 0.98, -0.04, 0],
    "frost-crystal": [1.95, 1.4, 0.98, 0, 0],
    "gilded-porcelain": [1.93, 1.47, 1.14, 0.4, 1.1],
    "enchanted-moss": [1.45, 1.25, 1, 0, 0],
    "serpent-coil": [1.47, 1.43, 1.06, 0.08, 0],
    "agate-flow": [1.47, 1.3, 1.12, 0.12, 0],
    "volcanic-rift": [1.35, 1.3, 0.98, 0.04, 0],
    "moroccan-mosaic": [1.83, 1.43, 1.32, 0.2, 1.3],
    "azure-palace": [1.27, 1, 1.12, 0.13, 1.5],
    "starship-battle": [1, 1, 0.98, 0, 0],
    "starship-deckplate": [1.03, 1, 0.98, 0, 0],
    "obsidian-shard": [1.42, 1.42, 1.16, 0, 1.25],
    "iridescent-shell": [1.02, 1, 0.98, 0, 0],
    "golden-throne": [1.98, 1.03, 1.06, 0.28, 1.1],
    "white-gold-halo": [1.02, 1.02, 0.98, 0, 0],
    "rose-gold-bloom": [1.63, 1.3, 1.1, 0.15, 1.3],
    "blue-gold-frost": [1.93, 1.4, 0.98, 0, 0],
    "purple-gold-mystic": [2.18, 1.58, 1.2, 0.57, 1.25],
    "black-gold-noir": [1.93, 1.93, 1.26, 0, 1],
    "green-gold-leaf": [1.35, 1.35, 0.98, -0.04, 0],
    "red-gold-ember": [1.3, 1, 1.14, 0.15, 1.2],
    "grey-gold-frame": [1.3, 1, 1.14, 0.15, 1.2],
    "silver-moon": [1.52, 1, 1.12, 0.25, 1.5],
    "platinum-edge": [1.3, 1, 1.14, 0.15, 1.2],
    "gold-leaf-scroll": [1.36, 1.36, 0.98, 0, 0],
    "bright-gold-crown": [1.98, 1.03, 1.06, 0.28, 1.1],
    "diamond-facet": [1.47, 1.47, 1.18, 0, 1.25],
    "crystal-spire": [2.31, 1, 0.98, 0, 0],
    "amethyst-geode": [1.38, 1.33, 1.02, 0.18, 1.5],
    "sapphire-crown": [1.98, 1.03, 1.06, 0.28, 1.1],
    "ruby-cathedral": [2.13, 1.63, 1.44, 0.25, 1.4],
    "emerald-arches": [2.18, 1.58, 1.2, 0.57, 1.25],
    "topaz-rays": [1.72, 1, 0.98, 0.04, 0],
    "aquamarine-wave": [1.35, 1, 0.98, 0, 0],
    "pink-tourmaline-bloom": [1.63, 1.3, 1.1, 0.15, 1.3],
    "peridot-vine": [1.35, 1.35, 0.98, -0.04, 0],
    "citrine-sun": [1.72, 1, 0.98, 0.04, 0],
    "garnet-shard": [1.47, 1.47, 1.18, 0, 1.25],
    "opal-dream": [1.47, 1.3, 1.12, 0.12, 0],
    "chrysocolla-ripple": [1.35, 1, 0.98, 0, 0],
    "carnelian-band": [1.02, 1, 0.98, 0, 0],
    "honey-onyx-talon": [1.62, 1, 0.94, 0.2, 0.8],
    "red-jasper-totem": [1, 1, 0.98, 0, 0],
    "moss-agate-grove": [1.35, 1.35, 0.98, -0.04, 0],
    "nero-portoro": [1.93, 1.93, 1.26, 0, 1],
    "black-marble-cathedral": [2.13, 1.63, 1.44, 0.25, 1.4],
    "white-marble-halo": [1.02, 1.02, 0.98, 0, 0],
    "warp-nacelle": [0.97, 0.97, 0.94, 0, 0],
    "plasma-blade-blue": [0.6, 0.6, 0.38, 0, 0],
    "plasma-blade-green": [0.6, 0.6, 0.38, 0, 0],
    "plasma-blade-red": [0.6, 0.6, 0.38, 0, 0],
    "plasma-blade-violet": [0.6, 0.6, 0.38, 0, 0],
    "twin-plasma-blade": [0.6, 0.6, 0.38, 0, 0],
    "laser-gate": [1.45, 1.45, 0.88, 0, 0],
    "plasma-arc": [0.85, 1.17, 0.88, 0, 0],
    "force-field": [2.26, 2.26, 1.18, 0, 0],
    "carina-nebula": [1.35, 1.1, 0.78, -0.12, 0],
    "pillars-of-creation": [1.5, 1.1, 0.92, 0, 0],
    "southern-ring-nebula": [1.35, 1.1, 0.78, -0.12, 0],
    "tarantula-nebula": [1.32, 1.1, 0.9, 0, 0],
    "deep-field": [1.35, 1.1, 0.78, -0.12, 0],
    "alien-chassis-lunar": [1.05, 1.05, 1.04, 0, 0],
    "alien-chassis-dark": [1.05, 1.05, 1.04, 0, 0],
    "runic-stone": [1.07, 1.06, 0.94, -0.03, 0],
    "twisted-vine": [1.84, 1.69, 0.88, 0, 0],
    "grapevine": [1.95, 1.57, 0.46, 0.23, 0],
    "jungle-liana": [0.8, 0.8, 0.94, 0, 0],
    "oak-branch": [2.49, 2.51, 0.58, 0, 0],
    "birch-branch": [2.15, 2.14, 0.54, 0.01, 0],
    "plane-tree-branch": [2.06, 2.06, 0.58, -0.01, 0],
    "driftwood": [0.83, 0.81, 0.64, -0.08, 0],
    "mossy-trunk": [2.05, 2.69, 1.14, -0.01, 0],
    "old-oak-trunk": [2.08, 2.81, 1.14, 0, 0],
    "cedar-log": [1.08, 1.09, 1.02, 0.01, 0],
    "cracked-pillar": [1.37, 1.38, 0.88, 0, 0],
    "marble-column": [1.5, 1.5, 0.88, 0, 0],
    "broken-concrete-beam": [0.99, 1, 0.94, -0.01, 0],
    "river-pebbles": [1.28, 1.29, 0.98, 0, 0],
    "starship-red-core": [1.59, 1.5, 0.98, 0, 0],
    "starship-biomech": [1, 1, 0.94, 0, 0],
    "starship-command-deck": [1.35, 1.1, 1.22, 0.13, 0],
    "alien-invader-chrome": [1.32, 1.2, 0.98, 0, 0],
    "alien-darkstar": [1.05, 1.05, 1.04, 0, 0],
    "alien-hud": [1.05, 1.05, 1.04, 0, 0],
    "alien-vortex": [1.3, 1.09, 0.84, 0, 0],
    "alien-green-gauges": [1.15, 1.15, 0.98, 0, 0],
    "starship-light-table": [1.15, 1.15, 1.14, 0, 0],
    "starship-console-amber": [1.15, 1.15, 1.14, 0, 0],
    "starship-tactical": [1.15, 1.15, 1.14, 0, 0],
    "collective-hull": [1.16, 1.16, 1.14, 0, 0],
    "raptor-hull": [3.29, 1.11, 1.02, 0.12, 0],
    "star-cruiser-hull": [2.27, 1.06, 0.94, 0, 0],
    "racing-broom": [1, 1.04, 0.4, 0, 0],
    "knotted-wand": [0.56, 0.56, 0.42, 0, 0],
    "floating-candles": [1.35, 1.2, 0.92, 0.02, 0],
    "wizards-map": [1.14, 1.15, 1.1, 0, 0],
    "crimson-gold-banner": [1.14, 1.5, 0.98, 0, 0],
    "emerald-silver-banner": [1.14, 1.5, 0.98, 0, 0],
    "sapphire-bronze-banner": [1.14, 1.5, 0.98, 0, 0],
    "amber-black-banner": [1.14, 1.5, 0.98, 0, 0],
    "gilded-grimoire": [1.35, 1.35, 1.14, 0, 0],
    "starship-viewport": [1.9, 1.9, 1.74, 0, 0],
    "yellow-gold-filigree": [1.01, 1, 0.9, 0, 0],
    "polished-gold-tennis": [0.6, 0.6, 0.58, 0, 0],
    "bright-gold-guilloche": [1, 1, 0.98, 0, 0],
    "white-gold-tiara": [1.64, 1.12, 0.7, 0.16, 1],
    "gold-leaf-byzantine": [0.46, 0.46, 0.78, 0, 0],
    "rose-gold-torsade": [0.7, 0.7, 0.64, 0, 0],
    "red-gold-cabochon": [0.92, 0.92, 0.9, 0, 0],
    "green-gold-nouveau": [0.95, 0.95, 0.88, 0, 0],
    "blue-gold-channel": [0.82, 0.82, 0.8, 0, 0],
    "purple-gold-halo": [0.94, 0.94, 0.92, 0, 0],
    "black-gold-deco": [0.92, 0.92, 0.9, 0, 0],
    "grey-gold-engine-turned": [1, 1, 0.98, 0, 0],
    "silver-bright-cut": [0.94, 0.94, 0.92, 0, 0],
    "platinum-deco-baguettes": [0.82, 0.82, 0.8, 0, 0],
    "copper-torc": [0.68, 0.68, 0.62, 0, 0],
}

// The share of the size set below which an icon is not made to fit: a branch,
// a wand or a blade of light is meant to be thinner than what stands on it.
const leastIconShare = 0.5

// A decoration along a bar `thick` pixels deep that was set to have icons
// `icon` pixels large: half how wide its band is drawn (`halfWidth`), how far
// its line stands from the bar's middle towards the screen's edge (`toEdge`:
// one that rises farther into the screen is drawn larger so), how large its
// icons are (`icon`), how far from the bar's middle towards that edge they
// stand (`iconToEdge`), and how much farther in from the band's end the first
// of them starts for its arch or step to be whole (`bay`). Whole pixels, but
// for the half-width. Null for a decoration not known here.
function barFit(id, icon, thick) {
    const own = reaches[id]
    if (!own || !(icon > 0) || !(thick > 2 * barMargin)) return null
    const asked = Math.max(6, icon / 1.7), room = thick / 2 - barMargin, out = own[0], inward = own[1]
    const wide = Math.min(asked, 2 * room / (out + inward))
    const toEdge = Math.round(Math.max(0, wide * out - room) - Math.max(0, wide * inward - room))
    const halfWidth = Math.max(4, Math.min(wide, (room + toEdge) / out, (room - toEdge) / inward))
    const thin = Math.min(own[2] / 0.85, 2.4 * own[2] / (out + inward)) < leastIconShare
    const held = thin ? icon : Math.min(icon, Math.floor(2 * own[2] * halfWidth))
    const bay = own[4] > 0 ? Math.max(0, Math.ceil(own[4] * halfWidth - held / 2)) : 0
    return { halfWidth: halfWidth, toEdge: toEdge, icon: held, iconToEdge: toEdge - (thin ? 0 : Math.round(own[3] * halfWidth)), bay: bay }
}
