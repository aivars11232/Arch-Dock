.pragma library
.import "DecorationCatalogue.js" as Catalogue
.import "PanelButtons.js" as Buttons

// What happens on a panel while its launcher and power button, or a blade's
// hilt, are slid along it (renderers/ButtonSlide.qml): three ways for every
// look, each out of that look's own world. A way is put together from
//   body: how the panel gives way under them, `amp` half-widths of its band
//         high and `wide` half-widths to either side: "wave" rises under them,
//         "ripple" runs away from them, "bulge" makes the band thicker, "sag"
//         lets it down, "press" pushes it aside along itself, "steps" lifts it
//         piece by piece (`period`), "slabs" shakes pieces of it loose;
//   the buttons' own movement: `roll` (as a wheel on its way), `swing` (hanging,
//         degrees), `lean` (into its way, degrees), `hop` and `hopLong` (radii
//         high, and from one to the next), `rise` (one arc from end to end,
//         radii), `step` (radii at a time),
//         `small`, `fade` (as faint as that, flickering), `shake` (radii),
//         `flip` (turned over like a page), `sway` (floating), `spins` (whole
//         turns on the way), `spring` (past its place and back);
//   marks: what it leaves behind, a `mark` every `each` radii, `fall` (1 down
//         the screen, -1 up it, 0 neither), `round` it instead, `large` (radii),
//         `tint`: the light's, the accent's, the panel's or an own colour;
//   lights: "streak", "halo", "rings", "run" (away along the panel), "scan",
//         "beam", "arc";
//   pace: how fast it goes to its place when let go of (1: as most do).
const ways = {
    // ---- Machines, screens and ships
    "glitch": { name: "Glitch", body: "slabs", amp: 0.2, wide: 3.4, shake: 0.09, fade: 0.55, mark: "pixel", each: 0.9, fall: 0, large: 0.13, tint: "light" },
    "scan": { name: "Scan line", lights: ["scan"], fade: 0.72 },
    "data": { name: "Data stream", lights: ["streak"], mark: "pixel", each: 0.32, fall: 0, large: 0.12, tint: "light" },
    "grid": { name: "Along the grid", body: "steps", amp: 0.12, wide: 3, period: 1.2, step: 1.2, lights: ["rings"] },
    "signal": { name: "Signal", lights: ["run", "halo"], mark: "pixel", each: 0.8, fall: 0, large: 0.1, tint: "accent" },
    "short": { name: "Short circuit", lights: ["arc"], shake: 0.05, mark: "spark", each: 0.7, fall: 1, large: 0.16, tint: "light" },
    "pulse": { name: "Energy pulse", body: "ripple", amp: 0.06, wide: 1.5, lights: ["rings", "halo"] },
    "overload": { name: "Overload", body: "ripple", amp: 0.1, wide: 1.1, lights: ["arc", "halo"], mark: "spark", each: 0.6, fall: 1, large: 0.15, tint: "light" },
    "plasma": { name: "Plasma flow", body: "bulge", amp: 0.16, wide: 1.9, lights: ["streak", "halo"] },
    "neon": { name: "Neon trail", lights: ["streak", "halo"] },
    "flicker": { name: "Flickering tube", fade: 0.2, lights: ["halo"] },
    "beam": { name: "Transporter", fade: 0.62, lights: ["beam"], mark: "glint", each: 0.5, fall: -1, large: 0.16, tint: "light" },
    "warp": { name: "Warp jump", lights: ["streak"], mark: "line", each: 0.55, fall: 0, large: 0.7, tint: "light", pace: 1.5 },
    "thrusters": { name: "Thrusters", lean: 5, lights: ["streak"], mark: "ember", each: 0.34, fall: 0, large: 0.2, tint: "light" },
    "hyperspace": { name: "Hyperspace", mark: "line", each: 0.24, fall: 0, large: 1.1, tint: "#e8f2ff", pace: 1.6 },
    "tractor": { name: "Tractor beam", rise: 0.22, lights: ["beam", "rings"] },
    "assimilate": { name: "Assimilate", body: "steps", amp: 0.2, wide: 3.4, period: 0.8, lights: ["halo"], mark: "pixel", each: 0.7, fall: 0, large: 0.12, tint: "light" },
    "gravity": { name: "Gravity well", body: "press", amp: 0.5, wide: 2.4, small: 0.92, mark: "dust", each: 0.5, round: true, large: 0.1, tint: "light" },
    "phase": { name: "Phase shift", body: "ripple", amp: 0.08, wide: 1, fade: 0.25, lights: ["halo"] },
    "hologram": { name: "Hologram", fade: 0.4, lights: ["scan", "halo"] },
    "radar": { name: "Radar ping", lights: ["rings"] },
    "keys": { name: "Key by key", body: "steps", amp: -0.12, wide: 1.6, period: 1.05, step: 1.05, lights: ["halo"] },
    "alert": { name: "Red alert", lights: ["rings", "halo"], fade: 0.7 },
    "pistons": { name: "Pistons", body: "steps", amp: 0.2, wide: 2.6, period: 1.44, step: 1.44, mark: "puff", each: 1.4, fall: -1, large: 0.3, tint: "#c9d0d6" },
    "sparks": { name: "Sparks", mark: "spark", each: 0.26, fall: 1, large: 0.17, tint: "#ffd27a", shake: 0.03 },
    "stomp": { name: "Heavy steps", body: "sag", amp: 0.1, wide: 1.6, hop: 0.16, hopLong: 2.4, mark: "dust", each: 0.7, fall: 1, large: 0.13, tint: "#8d8f92", pace: 0.8 },
    "magnet": { name: "Magnet", body: "press", amp: 0.24, wide: 2, spring: true, pace: 1.3 },
    "spin": { name: "Spin up", roll: true, mark: "puff", each: 1.1, fall: -1, large: 0.26, tint: "light" },
    "exhaust": { name: "Exhaust", mark: "puff", each: 0.42, fall: -1, large: 0.36, tint: "light" },
    "orbit": { name: "Orbit", rise: 0.3, lights: ["halo"], mark: "star", each: 0.6, round: true, large: 0.14, tint: "light" },
    "quantum": { name: "Quantum wave", body: "wave", amp: 0.3, wide: 1.3, lights: ["halo"] },
    "tunnel": { name: "Quantum tunnel", fade: 0.55, lights: ["beam"] },
    "sweep": { name: "Needle sweep", swing: 20, lights: ["rings"] },
    "nerve": { name: "Nerve signal", body: "bulge", amp: 0.12, wide: 1.2, lights: ["run"] },
    "whirl": { name: "Whirlpool", roll: true, body: "wave", amp: 0.12, wide: 1.8, mark: "spark", each: 0.5, round: true, large: 0.13, tint: "light" },
    "horizon": { name: "Event horizon", body: "press", amp: 0.62, wide: 2.2, small: 0.84, lights: ["rings"] },
    "hullwave": { name: "Hull wave", trough: 0.16, body: "wave", amp: 0.24, wide: 2 },
    "hullplates": { name: "Rising plates", trough: 0, plates: 0.95, body: "steps", amp: 0.2, wide: 2.6, period: 0.95, mark: "spark", each: 1.2, fall: 1, large: 0.12, tint: "#ffb066" },
    "hullstrike": { name: "Strike", trough: 0.06, body: "wave", amp: 0.12, wide: 2, lean: 5, lights: ["streak"], pace: 1.6 },
    // ---- Alive, and not from here
    "slime": { name: "Slime", body: "bulge", amp: 0.24, wide: 1.6, mark: "drop", each: 1, fall: 1, large: 0.17, tint: "light" },
    "spores": { name: "Spores", sway: 0.1, mark: "bubble", each: 0.5, fall: -1, large: 0.14, tint: "light" },
    "heartbeat": { name: "Heartbeat", body: "bulge", amp: 0.16, wide: 1.5, beats: true, lights: ["rings"] },
    "honey": { name: "Dripping honey", body: "bulge", amp: 0.18, wide: 1.8, mark: "drop", each: 0.8, fall: 1, large: 0.2, tint: "#ffb21e", pace: 0.75 },
    "swarm": { name: "Swarm", sway: 0.12, mark: "bee", each: 0.4, round: true, large: 0.15, tint: "#ffc531" },
    "crawl": { name: "Crawl", hop: 0.13, hopLong: 1.1, lean: 7, body: "steps", amp: 0.08, wide: 2, period: 0.7 },
    "strike": { name: "Strike", lean: 9, lights: ["streak"], pace: 1.7 },
    "slither": { name: "Slither", body: "wave", amp: 0.24, wide: 2.1, lean: 6 },
    "swallow": { name: "Swallow", body: "bulge", amp: 0.34, wide: 1.25, small: 0.86 },
    "breath": { name: "Dragon's breath", lights: ["halo"], mark: "ember", each: 0.24, fall: -1, large: 0.24, tint: "#ff7a24" },
    "scales": { name: "Rippling scales", body: "steps", amp: 0.24, wide: 3.6, period: 0.72, lights: ["run"] },
    "swoop": { name: "Swoop", rise: 0.75, lean: 12 },
    // ---- Magic
    "spell": { name: "Spell", lights: ["halo"], mark: "star", each: 0.22, fall: 1, large: 0.19, tint: "light" },
    "flick": { name: "Swish and flick", rise: 0.4, swing: 24, lights: ["streak"], mark: "star", each: 0.9, fall: 1, large: 0.15, tint: "light" },
    "vanish": { name: "Vanish", fade: 0.5, lights: ["halo"], mark: "star", each: 0.3, fall: -1, large: 0.17, tint: "light" },
    "bubbles": { name: "Bubbles", mark: "bubble", each: 0.3, fall: -1, large: 0.2, tint: "light", sway: 0.06 },
    "slosh": { name: "Slosh", body: "wave", amp: 0.14, wide: 2.4, swing: 14 },
    "smoke": { name: "Potion smoke", mark: "puff", each: 0.32, fall: -1, large: 0.4, tint: "light" },
    "moonrise": { name: "Moonrise", rise: 0.7, lights: ["halo"], pace: 0.8 },
    "shooting": { name: "Shooting star", lights: ["streak"], mark: "star", each: 0.34, fall: 1, large: 0.16, tint: "light", pace: 1.4 },
    "stardust": { name: "Stardust", mark: "glint", each: 0.2, fall: 1, large: 0.15, tint: "light" },
    "runes": { name: "Glowing runes", lights: ["halo"], mark: "rune", each: 0.95, fall: 0, large: 0.34, tint: "light" },
    "boulder": { name: "Heavy stone", shake: 0.035, body: "sag", amp: 0.07, wide: 1.7, mark: "dust", each: 0.26, fall: 1, large: 0.13, tint: "panel", pace: 0.7 },
    "runelight": { name: "Rune light", lights: ["run", "halo"], mark: "rune", each: 1.6, fall: 0, large: 0.28, tint: "light" },
    "thread": { name: "Woven thread", body: "wave", amp: 0.16, wide: 1.1, lights: ["streak"] },
    "flight": { name: "Flight", rise: 0.8, sway: 0.14, lean: 8 },
    "feathers": { name: "Feathers", sway: 0.08, mark: "feather", each: 0.85, fall: 1, large: 0.36, tint: "accent" },
    "blink": { name: "Blink", blinks: true, lights: ["halo"] },
    "takeoff": { name: "Take off", rise: 0.95, lean: 14, mark: "straw", each: 0.5, fall: 1, large: 0.32, tint: "#c79a4a", pace: 1.2 },
    "loop": { name: "Looping", rise: 0.7, spins: 1 },
    "straw": { name: "Flying straw", mark: "straw", each: 0.26, fall: 1, large: 0.34, tint: "#d2a552", lean: 6 },
    "float": { name: "Floating", sway: 0.2, lights: ["halo"], pace: 0.8 },
    "flames": { name: "Trail of flame", lights: ["halo"], mark: "ember", each: 0.26, fall: -1, large: 0.2, tint: "#ffa63c" },
    "wax": { name: "Melting wax", body: "bulge", amp: 0.14, wide: 1.5, mark: "drop", each: 0.75, fall: 1, large: 0.18, tint: "#f6e9c8", pace: 0.75 },
    "stained": { name: "Stained light", lights: ["halo"], mark: "glint", each: 0.3, fall: 1, large: 0.2, tint: "glass" },
    "procession": { name: "Procession", hop: 0.07, hopLong: 1.9, step: 1.9, pace: 0.75 },
    "banner": { name: "Banner in the wind", body: "wave", amp: 0.2, wide: 2.6, swing: 7 },
    "gallop": { name: "Gallop", hop: 0.34, hopLong: 2.6, lean: 9, mark: "dust", each: 0.8, fall: 1, large: 0.12, tint: "#b49a72" },
    "fanfare": { name: "Fanfare", mark: "confetti", each: 0.26, fall: 1, large: 0.15, tint: "metal", hop: 0.08, hopLong: 1.8 },
    "page": { name: "Turning pages", flip: 2.6, mark: "page", each: 0.75, fall: -1, large: 0.34, tint: "#efdfb6" },
    "ink": { name: "Trail of ink", mark: "drop", each: 0.26, fall: 1, large: 0.16, tint: "#1a1420" },
    "paper": { name: "Rustling paper", body: "ripple", amp: 0.15, wide: 1.4, swing: 9, mark: "page", each: 1.5, fall: 1, large: 0.26, tint: "#dcc9a0" },
    // ---- Water, wood, stone and weather
    "surf": { name: "Surf", body: "wave", amp: 0.3, wide: 2.2, lean: 10, mark: "drop", each: 0.5, fall: 1, large: 0.15, tint: "#bfeaf7" },
    "dive": { name: "Dive", rise: -0.35, body: "ripple", amp: 0.12, wide: 1.4, mark: "bubble", each: 0.4, fall: -1, large: 0.16, tint: "#d6f4fb" },
    "ripples": { name: "Ripples", body: "ripple", amp: 0.16, wide: 1.5, lights: ["rings"] },
    "skip": { name: "Skipping stone", hop: 0.5, hopLong: 3.4, body: "ripple", amp: 0.09, wide: 1.4, mark: "drop", each: 0.8, fall: 1, large: 0.14, tint: "#cfe6ee" },
    "swing": { name: "Swing", swing: 28, hop: 0.5, hopLong: 3.4 },
    "leaves": { name: "Falling leaves", swing: 8, mark: "leaf", each: 0.62, fall: 1, large: 0.3, tint: "leaf" },
    "sap": { name: "Rising sap", body: "bulge", amp: 0.2, wide: 1.3, small: 0.88, lights: ["halo"] },
    "vine": { name: "Growing vine", body: "wave", amp: 0.14, wide: 1.3, swing: 10, mark: "leaf", each: 1.5, fall: 1, large: 0.24, tint: "leaf" },
    "blossom": { name: "Blossom", mark: "petal", each: 0.42, fall: 1, large: 0.22, tint: "#ffd3e2", swing: 6 },
    "bend": { name: "Bending cane", body: "sag", amp: 0.16, wide: 3, spring: true },
    "tap": { name: "Knock on wood", hop: 0.14, hopLong: 1.5, step: 1.5 },
    "log": { name: "Rolling log", roll: true, mark: "dust", each: 0.9, fall: 1, large: 0.11, tint: "#a87c4c" },
    "slice": { name: "Rolling along the wood", roll: true, mark: "leaf", each: 2.6, fall: 1, large: 0.26, tint: "leaf" },
    "sawdust": { name: "Sawdust", shake: 0.02, mark: "dust", each: 0.16, fall: 1, large: 0.11, tint: "#d9b57c" },
    "fireflies": { name: "Fireflies", mark: "ember", each: 0.5, round: true, large: 0.13, tint: "#d8ff6a", sway: 0.06 },
    "ice": { name: "Gliding on ice", spring: true, lights: ["streak"], mark: "glint", each: 0.7, fall: 0, large: 0.14, tint: "#f2fcff", pace: 1.2 },
    "snow": { name: "Snowfall", mark: "flake", each: 0.36, fall: 1, large: 0.22, tint: "#ffffff" },
    "frost": { name: "Frost", lights: ["rings", "halo"], mark: "flake", each: 0.9, fall: 0, large: 0.18, tint: "#dff6ff" },
    "lava": { name: "Lava flow", body: "bulge", amp: 0.2, wide: 2, lights: ["halo", "streak"], pace: 0.75 },
    "embers": { name: "Embers", mark: "ember", each: 0.2, fall: -1, large: 0.17, tint: "#ff8a2c", lights: ["halo"] },
    "eruption": { name: "Eruption", hop: 0.45, hopLong: 3, body: "ripple", amp: 0.1, wide: 1.2, mark: "ember", each: 0.22, fall: 1, large: 0.2, tint: "#ff6a1a" },
    "stoneflow": { name: "Flowing stone", body: "wave", amp: 0.1, wide: 3, pace: 0.75 },
    "tiles": { name: "Tile by tile", body: "steps", amp: 0.18, wide: 2.8, period: 0.95 },
    "shatter": { name: "Shatter", shake: 0.05, mark: "shard", each: 0.36, fall: 1, large: 0.2, tint: "panel" },
    "crumble": { name: "Crumble", shake: 0.03, body: "slabs", amp: 0.05, wide: 1.8, mark: "shard", each: 0.5, fall: 1, large: 0.16, tint: "panel" },
    "marbledust": { name: "Marble dust", mark: "dust", each: 0.2, fall: 1, large: 0.12, tint: "#f1ede4" },
    "sandstorm": { name: "Sand", mark: "dust", each: 0.13, fall: 1, large: 0.09, tint: "#e6c88a", lean: 4 },
    // ---- Gold, gems and play
    "roll": { name: "Rolling", roll: true },
    "coin": { name: "Rolling coin", roll: true, mark: "glint", each: 1.1, fall: 1, large: 0.17, tint: "metal" },
    "gleam": { name: "Gleam", lights: ["streak"], mark: "glint", each: 0.8, fall: 0, large: 0.2, tint: "#ffffff" },
    "sparkle": { name: "Sparkle", mark: "glint", each: 0.24, fall: 1, large: 0.2, tint: "light" },
    "pendant": { name: "Pendant", swing: 24, mark: "glint", each: 1, fall: 1, large: 0.16, tint: "light" },
    "molten": { name: "Molten metal", body: "bulge", amp: 0.17, wide: 1.6, lights: ["halo"], mark: "drop", each: 1.2, fall: 1, large: 0.16, tint: "metal", pace: 0.8 },
    "goldrain": { name: "Golden rain", mark: "confetti", each: 0.2, fall: 1, large: 0.13, tint: "#f4c64c" },
    "sunrise": { name: "Sunrise", rise: 0.7, lights: ["halo"], pace: 0.8 },
    "rays": { name: "Sun rays", lights: ["rings", "halo"] },
    "cogs": { name: "Cogwheel", roll: true, step: 0.5 },
    "steam": { name: "Steam", mark: "puff", each: 0.3, fall: -1, large: 0.42, tint: "#f0ece4" },
    "clockwork": { name: "Clockwork", step: 0.9, swing: 9, mark: "spark", each: 2, fall: 1, large: 0.1, tint: "#ffd27a" },
    "bounce": { name: "Bouncing", hop: 0.62, hopLong: 3, spring: true },
    "sweets": { name: "Sprinkles", mark: "confetti", each: 0.2, fall: 1, large: 0.14, tint: "sweets" },
    "teacup": { name: "Spinning cup", roll: true, sway: 0.05 },
    "comet": { name: "Comet", lights: ["streak", "halo"], mark: "star", each: 0.26, fall: 0, large: 0.13, tint: "light", pace: 1.3 },
    // ---- Light
    "lightning": { name: "Lightning", lights: ["arc", "halo"] },
    "charge": { name: "Charging up", lights: ["rings", "halo"], shake: 0.03 },
    "shield": { name: "Shield ripple", body: "ripple", amp: 0.14, wide: 1.3, lights: ["rings"] },
    "turn": { name: "Turning round", blade: "turn" },
    "ignite": { name: "Off and on again", blade: "ignite", lights: ["halo"] },
    "along": { name: "Along its light", blade: "along", mark: "spark", each: 0.5, fall: 1, large: 0.18, tint: "light" },
    "surge": { name: "Surge", lights: ["run", "halo"] },
    "clash": { name: "Clash of sparks", mark: "spark", each: 0.2, fall: 1, large: 0.2, tint: "light" },
    "flare": { name: "Flare", lights: ["halo", "rings"] },
}

// The three of a look: its own, or what its buttons are made as has.
const own = {
    // Alien craft
    "alien-pods-green": ["slime", "spores", "heartbeat"], "alien-pods-white": ["phase", "spores", "heartbeat"], "alien-pods-black": ["slime", "horizon", "heartbeat"],
    "hex-hive": ["honey", "swarm", "tiles"], "alien-legend": ["crawl", "slither", "strike"], "alien-talon": ["strike", "crawl", "slime"],
    "alien-area": ["tractor", "phase", "pulse"], "alien-hud": ["scan", "radar", "hologram"], "alien-vents": ["spin", "exhaust", "sweep"],
    "alien-core": ["overload", "plasma", "pulse"], "alien-darkstar": ["gravity", "horizon", "embers"], "alien-vortex": ["whirl", "horizon", "quantum"],
    "alien-green-gauges": ["sweep", "radar", "overload"], "alien-invader-chrome": ["warp", "tractor", "nerve"],
    "alien-chassis-lunar": ["pistons", "gravity", "scan"], "alien-chassis-dark": ["pistons", "sparks", "pulse"], "obsidian-shard": ["shatter", "gleam", "phase"],
    // Machines and screens
    "cyber-frame": ["glitch", "scan", "data"], "neon-grid": ["neon", "grid", "flicker"], "mecha-plate": ["pistons", "sparks", "stomp"],
    "circuit-trace": ["signal", "short", "data"], "quantum-wave": ["quantum", "tunnel", "orbit"], "plasma-conduit": ["plasma", "overload", "pulse"],
    "holo-rail": ["hologram", "scan", "magnet"], "iridescent-shell": ["gleam", "stoneflow", "bubbles"], "collective-hull": ["assimilate", "tractor", "scan"],
    // Starships
    "raptor-hull": ["hullwave", "hullplates", "hullstrike"],
    "starship-console": ["keys", "beam", "scan"], "starship-bridge": ["beam", "keys", "radar"], "starship-alert": ["alert", "keys", "beam"], "starship-deck": ["keys", "scan", "beam"],
    "starship-hull": ["warp", "beam", "thrusters"], "starship-warp": ["warp", "hyperspace", "plasma"], "starship-saucer": ["beam", "warp", "orbit"], "starship-battle": ["thrusters", "sparks", "shield"],
    "starship-deckplate": ["stomp", "sparks", "pistons"], "warp-nacelle": ["warp", "plasma", "thrusters"], "star-cruiser-hull": ["hyperspace", "thrusters", "beam"],
    "starship-viewport": ["hyperspace", "beam", "comet"], "starship-red-core": ["overload", "alert", "pulse"], "starship-biomech": ["nerve", "slither", "heartbeat"],
    "starship-command-deck": ["alert", "radar", "warp"], "starship-light-table": ["scan", "keys", "data"], "starship-console-amber": ["data", "flicker", "keys"], "starship-tactical": ["radar", "scan", "strike"],
    // Energy
    "laser-gate": ["short", "scan", "neon"], "plasma-arc": ["lightning", "charge", "sparks"], "force-field": ["shield", "phase", "charge"],
    "plasma-blade-blue": ["turn", "ignite", "along"], "plasma-blade-green": ["turn", "ignite", "along"], "plasma-blade-red": ["turn", "ignite", "along"], "plasma-blade-violet": ["turn", "ignite", "along"],
    "twin-plasma-blade": ["surge", "clash", "flare"],
    // Magic
    "dragon-scale": ["breath", "scales", "swoop"], "wizard-arches": ["spell", "stained", "procession"], "gothic-cathedral": ["stained", "flames", "procession"],
    "ruby-cathedral": ["stained", "embers", "procession"], "black-marble-cathedral": ["flames", "gleam", "procession"], "emerald-arches": ["stained", "leaves", "spell"],
    "wizard-emerald": ["spell", "smoke", "banner"], "wizard-scarlet": ["spell", "flames", "banner"], "wizard-sapphire": ["spell", "stardust", "banner"],
    "spellbook": ["page", "spell", "ink"], "gilded-grimoire": ["page", "runes", "goldrain"], "wizards-map": ["ink", "paper", "runes"],
    "magic-wand": ["spell", "flick", "vanish"], "knotted-wand": ["flick", "stardust", "leaves"], "racing-broom": ["takeoff", "straw", "loop"],
    "potion-glass": ["bubbles", "slosh", "smoke"], "starry-night": ["shooting", "moonrise", "stardust"], "silver-moon": ["moonrise", "stardust", "gleam"],
    "runestone": ["runes", "boulder", "runelight"], "runic-stone": ["runelight", "boulder", "runes"], "red-jasper-totem": ["boulder", "runes", "embers"],
    "celtic-knot": ["thread", "gleam", "leaves"], "owl-feather": ["flight", "feathers", "blink"], "enchanted-moss": ["fireflies", "swing", "leaves"],
    "frost-crystal": ["snow", "ice", "frost"], "crystal-spire": ["frost", "ice", "sparkle"], "gilded-porcelain": ["teacup", "blossom", "goldrain"],
    "serpent-coil": ["slither", "swallow", "strike"], "floating-candles": ["float", "flames", "wax"],
    "crimson-gold-banner": ["banner", "gallop", "fanfare"], "emerald-silver-banner": ["banner", "slither", "fanfare"],
    "sapphire-bronze-banner": ["banner", "flight", "fanfare"], "amber-black-banner": ["banner", "goldrain", "fanfare"],
    // Style
    "art-deco": ["rays", "sunrise", "goldrain"], "steampunk-brass": ["cogs", "steam", "clockwork"], "ocean-tide": ["surf", "bubbles", "dive"], "candy-pop": ["bounce", "sweets", "roll"],
    "bamboo-grove": ["bend", "tap", "leaves"], "castle-battlement": ["stomp", "gallop", "banner"], "royal-crown": ["procession", "goldrain", "sparkle"],
    // Trees and vines
    "elven-vine": ["vine", "fireflies", "swing"], "peridot-vine": ["vine", "sparkle", "swing"], "moss-agate-grove": ["leaves", "swing", "sap"],
    "twisted-vine": ["swing", "slice", "leaves"], "grapevine": ["leaves", "swing", "slice"], "jungle-liana": ["swing", "leaves", "fireflies"],
    "oak-branch": ["slice", "leaves", "sap"], "birch-branch": ["leaves", "slice", "sap"], "plane-tree-branch": ["slice", "blossom", "leaves"],
    "mossy-trunk": ["fireflies", "slice", "sap"], "old-oak-trunk": ["slice", "leaves", "sap"], "cedar-log": ["log", "sawdust", "sap"], "driftwood": ["log", "surf", "sandstorm"],
    // Stone
    "agate-flow": ["stoneflow", "gleam", "roll"], "carnelian-band": ["stoneflow", "embers", "gleam"], "opal-dream": ["gleam", "stoneflow", "sparkle"], "chrysocolla-ripple": ["ripples", "stoneflow", "gleam"],
    "volcanic-rift": ["lava", "embers", "eruption"], "moroccan-mosaic": ["tiles", "sandstorm", "gleam"], "azure-palace": ["tiles", "ripples", "gleam"], "river-pebbles": ["skip", "roll", "ripples"],
    "cracked-pillar": ["crumble", "boulder", "marbledust"], "broken-concrete-beam": ["crumble", "boulder", "sparks"], "marble-column": ["marbledust", "roll", "gleam"],
    "white-marble-halo": ["marbledust", "gleam", "roll"], "nero-portoro": ["gleam", "goldrain", "roll"],
    // Gold and stones
    "honey-onyx-talon": ["honey", "strike", "crawl"], "copper-torc": ["coin", "molten", "gleam"], "garnet-shard": ["shatter", "sparkle", "embers"],
    "golden-throne": ["procession", "goldrain", "molten"], "bright-gold-crown": ["goldrain", "procession", "gleam"], "sapphire-crown": ["sparkle", "procession", "frost"],
    "citrine-sun": ["sunrise", "rays", "sparkle"], "topaz-rays": ["rays", "sparkle", "sunrise"], "aquamarine-wave": ["surf", "bubbles", "sparkle"],
    "diamond-facet": ["sparkle", "gleam", "pendant"], "amethyst-geode": ["sparkle", "shatter", "gleam"], "pink-tourmaline-bloom": ["blossom", "sparkle", "pendant"],
    "white-gold-halo": ["coin", "sparkle", "gleam"], "rose-gold-bloom": ["blossom", "coin", "gleam"], "blue-gold-frost": ["frost", "coin", "gleam"], "black-gold-noir": ["gleam", "coin", "smoke"],
    "red-gold-ember": ["embers", "molten", "coin"], "green-gold-leaf": ["leaves", "coin", "vine"], "gold-leaf-scroll": ["goldrain", "coin", "vine"], "purple-gold-mystic": ["spell", "coin", "smoke"],
    "rose-gold-torsade": ["thread", "pendant", "gleam"], "red-gold-cabochon": ["embers", "pendant", "gleam"], "green-gold-nouveau": ["vine", "pendant", "gleam"],
    "carina-nebula": ["comet", "orbit", "smoke"], "pillars-of-creation": ["stardust", "comet", "gravity"], "southern-ring-nebula": ["rays", "orbit", "comet"], "tarantula-nebula": ["comet", "stardust", "horizon"], "deep-field": ["orbit", "shooting", "gravity"]
}
const natures = {
    jewel: ["sparkle", "pendant", "gleam"], coin: ["coin", "molten", "gleam"], planet: ["orbit", "comet", "gravity"], window: ["stained", "flames", "procession"], crest: ["banner", "gallop", "fanfare"],
    port: ["warp", "beam", "thrusters"], hatch: ["magnet", "gleam", "pulse"], frame: ["scan", "data", "pulse"], hung: ["slice", "leaves", "sap"]
}

const places = ["first", "second", "third"]
// The three ways of a look, [{ id, name }] in the order of their places; of a
// complete theme's skin (`skin`), worn in place of a look, and of a look not
// known here, those of its buttons.
function slidesOf(id, skin) {
    const list = (!skin && own[id]) || natures[natureOf(skin || Catalogue.decoration(id))] || natures.port
    return list.map(function(each, k) { return { id: each, name: ways[each].name, place: places[k] } })
}
function natureOf(decoration) {
    const look = decoration ? Buttons.lookOf(decoration) : null
    return look ? look.nature : "port"
}

const leafColours = { oak: "#7ba03a", round: "#6c9a3c", plane: "#8fae3e", vine: "#d0a52c", ivy: "#4f8443" }
const metalColours = { "silver": "#e8edf2", "brushed-platinum": "#dfe5ea", "polished-copper": "#e2915f", "black-metal": "#aab2ba" }
const glassColours = ["#ff5a6e", "#ffd25a", "#5ab4ff", "#7be08c", "#c08cff"], sweetColours = ["#ff6fa5", "#ffe16b", "#6fd6ff", "#9be36f", "#c79bff", "#ffffff"]

// The way chosen (`place`: "first", "second" or "third") with its colours:
// `light` the panel's own as it is now. (`tints`: what each mark takes one of;
// `hangs`: they hang on shoots, and on their way they are down on the wood.)
function slideOf(id, place, light, skin) {
    const list = slidesOf(id, skin), chosen = list[Math.max(0, places.indexOf(String(place)))]
    const way = Object.assign({ id: chosen.id }, ways[chosen.id]), decoration = skin || Catalogue.decoration(id)
    const look = decoration ? Buttons.lookOf(decoration) : null, colours = decoration && decoration.contour ? decoration.contour.colours || ({}) : ({})
    const shine = light || look && look.glow || colours.light || "#ffffff"
    const trim = look ? metalColours[look.trim && look.trim.id] || "#ffd36a" : "#ffd36a"
    const tint = way.tint === "light" ? [shine] : way.tint === "accent" ? [look && look.accent || shine] : way.tint === "metal" ? [trim]
        : way.tint === "leaf" ? [leafColours[look && look.leaf] || "#6f9d3f"] : way.tint === "glass" ? look && look.glass || glassColours : way.tint === "sweets" ? sweetColours
        : way.tint === "panel" ? [decoration && decoration.material && decoration.material.tint || visible(colours.body)] : [way.tint || shine]
    return Object.assign(way, { light: shine, tints: tint, leaf: look && look.leaf || "round", hangs: !!(look && look.grows) })
}
// A panel's body colour, light enough for a chip of it to be seen flying.
function visible(colour) {
    const hex = /^#[0-9a-fA-F]{6}/.test(String(colour)) ? String(colour) : "#8a8f96", parts = [1, 3, 5].map(function(k) { return parseInt(hex.slice(k, k + 2), 16) })
    const most = Math.max.apply(null, parts), lift = Math.max(0, 120 - most)
    return "#" + parts.map(function(v) { return Math.min(255, Math.round(v + lift)).toString(16).padStart(2, "0") }).join("")
}

// ---- The marks -----------------------------------------------------------

// Each drawn about its middle, 100 across: `path` filled, or drawn with a
// `stroke` that wide, with a lighter line `over` it; `glow`, a soft round light
// that much larger, `hot` white in its middle. One that `grows` spreads out like
// smoke, one that `twinkles` comes and goes, one lying `along` the panel or its
// "way" does not turn.
const round = "M-50 0A50 50 0 1 1 50 0A50 50 0 1 1 -50 0Z"
const drawnMarks = {
    pixel: { path: "M-50 -50H50V50H-50Z", still: true, twinkles: true },
    spark: { path: "M-50 0L10 -11L50 0L10 11Z", glow: 0.7, hot: 1, along: "way" },
    line: { path: "M-50 0L36 -2.4L50 0L36 2.4Z", along: "panel" },
    ember: { glow: 1.5, hot: 0.75 },
    glint: { path: "M0 -50Q7 -7 50 0Q7 7 0 50Q-7 7 -50 0Q-7 -7 0 -50Z", glow: 0.8, hot: 1, twinkles: true, still: true },
    star: { path: "M0 -50L13 -17L48 -15L21 7L30 41L0 22L-30 41L-21 7L-48 -15L-13 -17Z", glow: 1.2, twinkles: true },
    dust: { path: round, faint: 0.8 },
    drop: { path: "M0 -50C9 -20 32 -4 32 18A32 32 0 1 1 -32 18C-32 -4 -9 -20 0 -50Z", over: "M-16 20A17 17 0 0 0 -4 35", overWide: 7, still: true },
    bubble: { path: round, stroke: 6, filled: 0.16, over: "M-30 -14A34 34 0 0 1 -10 -32", overWide: 9, still: true },
    puff: { glow: 1.6, grows: true, faint: 0.5 },
    feather: { path: "M0 50L-2 31C-27 17 -25 -23 3 -50C24 -25 23 15 3 31Z", over: "M0 46C-3 14 -2 -18 3 -44", overWide: 3 },
    straw: { path: "M-50 -5L50 -3L50 3L-50 5Z" },
    petal: { path: "M0 50C-42 18 -36 -34 -9 -46L0 -34L9 -46C36 -34 42 18 0 50Z", over: "M0 38C-3 14 -2 -4 0 -22", overWide: 3, overColour: "#60ffffff" },
    flake: { path: "M0 -50V50M-43 -25L43 25M-43 25L43 -25M-12 -42L0 -30L12 -42M-12 42L0 30L12 42M-42 -8L-26 -15L-30 -32M42 8L26 15L30 32M-42 8L-26 15L-30 32M42 -8L26 -15L30 -32", stroke: 7 },
    shard: { path: "M-28 -50L42 -18L18 46L-46 16Z", over: "M-28 -50L4 2L18 46", overWide: 4, overColour: "#50ffffff" },
    confetti: { path: "M-50 -26H50V26H-50Z", over: "M-44 -20H44", overWide: 8, overColour: "#70ffffff" },
    page: { path: "M-36 -50H36V50H-36Z", over: "M-24 -30H24M-24 -12H24M-24 6H24M-24 24H10", overWide: 4, overColour: "#b07a5a34" },
    bee: { path: "M-50 0A50 34 0 1 1 50 0A50 34 0 1 1 -50 0Z", over: "M-14 -30V30M14 -30V30", overWide: 13, overColour: "#1d1408", still: true }
}
const runeMarks = ["M-20 -46V46M-20 -40L22 -14L-20 8", "M0 -46V46M-26 -20L0 -46L26 -20", "M-24 -46V46M24 -46V46M-24 -14L24 14", "M-20 46V-46L24 -18L-20 6L24 46"]
const leafMarks = {
    round: { path: "M0 -50C36 -28 34 22 0 38C-34 22 -36 -28 0 -50Z", over: "M0 50V-34M0 14L16 0M0 14L-16 0M0 -6L13 -18M0 -6L-13 -18" },
    oak: { path: "M0 -50C12 -50 16 -40 12 -32C26 -34 32 -20 19 -13C36 -12 37 4 20 8C32 14 25 29 6 26L0 34L-6 26C-25 29 -32 14 -20 8C-37 4 -36 -12 -19 -13C-32 -20 -26 -34 -12 -32C-16 -40 -12 -50 0 -50Z", over: "M0 50V-38" },
    plane: { path: "M0 -50L10 -24L30 -34L26 -12L48 -8L32 8L36 24L10 22L0 34L-10 22L-36 24L-32 8L-48 -8L-26 -12L-30 -34L-10 -24Z", over: "M0 50V-34M0 20L28 -4M0 20L-28 -4" }
}
leafMarks.vine = leafMarks.plane
leafMarks.ivy = { path: "M0 -50L16 -20L46 -16L32 10L30 28L0 26L-30 28L-32 10L-46 -16L-16 -20Z", over: "M0 50V-36M0 18L26 -6M0 18L-26 -6" }
// The mark a way leaves: `leaf`, of which tree; `index`, which one of them.
function markOf(kind, leaf, index) {
    if (kind === "rune") return { path: runeMarks[index % runeMarks.length], stroke: 9, glow: 1.3, still: true }
    if (kind === "leaf") return Object.assign({ overWide: 3.4, overColour: "#66ffffc8" }, leafMarks[leaf] || leafMarks.round)
    return drawnMarks[kind] || drawnMarks.dust
}

// ---- How the panel gives way ---------------------------------------------

function clamp(value, least, most) { return Math.max(least, Math.min(most, value)) }
// 0 to 1, starting and stopping gently.
function eased(f) { const v = clamp(f, 0, 1); return v * v * v * (v * (v * 6 - 15) + 10) }
function hash(n) { const v = Math.sin(n * 127.1 + 11.7) * 43758.5453; return v - Math.floor(v) }

// How the panel's picture is bent (DecorationLayer.bend): one row on the band's
// line, one along each edge of the look and one along each border of the picture. `state`: { places: where the
// buttons are along it; most: how much they are on their way, 0 to 1; time, in
// seconds; half: the band's half-width; line: where its line lies across, out:
// 1 or -1, which way the screen is from there; near, far: the picture's borders
// across, and first, last along it; room: { out, in }, how far it may move
// either way, and reach, how far the look does }, all in pixels. A look with no
// room to rise is a little thinner while it moves, and rises to its own height.
function bandBent(way, state) {
    const half = state.half, list = [], amp = way.amp * state.most, wide = way.wide || 2, out = state.out
    const asks = Math.abs(amp) * (way.body === "bulge" ? state.reach : way.body === "press" ? 0 : half)
    const thin = clamp((Math.min(state.room.out, state.room.in) - asks) / Math.max(1, state.reach), 0.6, 1)
    const beat = way.beats ? 0.35 + 0.65 * Math.pow(Math.max(0, Math.sin(state.time * 9)), 3) : 1
    const at = function(x, piece) {
        let shift = 0, scale = 1, along = 0
        for (const place of state.places) {
            const d = (x - place) / half, far = Math.exp(-(d / wide) * (d / wide))
            if (way.body === "wave") shift += amp * Math.cos(Math.PI * d / wide) * Math.exp(-d * d / (1.7 * wide * wide))
            else if (way.body === "sag") shift -= amp * far
            else if (way.body === "ripple") shift += amp * Math.sin(2 * Math.PI * Math.abs(d) / wide - state.time * 11) * Math.min(1, Math.abs(d)) * Math.exp(-Math.abs(d) / (1.5 * wide))
            else if (way.body === "bulge") scale += amp * beat * (far - 0.3 * Math.exp(-Math.pow((Math.abs(d) - 1.9 * wide) / (0.6 * wide), 2)))
            else if (way.body === "press") along += amp * d * far
            else if (way.body === "steps") shift += amp * Math.pow(Math.max(0, 1 - Math.abs((piece - place) / half) / wide), 2)
            else if (way.body === "slabs") {
                const turn = Math.floor(state.time * 14), own = Math.round(piece * 7.3)
                shift += amp * (hash(own + turn * 31) * 2 - 1) * far
                along += amp * 1.6 * (hash(own + turn * 57 + 9) * 2 - 1) * far
            }
        }
        // (No farther for two side by side than for one.)
        const most = Math.abs(amp)
        shift = clamp(shift, -most, most)
        scale = clamp(scale, 1 - most, 1 + most)
        return { shift: shift * half * out, scale: scale * (1 + (thin - 1) * Math.min(1, state.most * 3)), along: along * half }
    }
    // The look's own edges and its line are moved, and the picture's borders stay:
    // its shadow gives way with it and is nowhere cut.
    const above = Math.max(state.near + 1, state.line - state.reach), below = Math.min(state.far - 1, state.line + state.reach)
    const add = function(x, piece) {
        const to = at(x, piece), moved = [above, state.line, below].map(t => state.line + (t - state.line) * to.scale + to.shift)
        list.push(x, x + to.along, state.near, Math.min(state.near, moved[0]), above, moved[0], state.line, moved[1], below, moved[2], state.far, Math.max(state.far, moved[2]))
    }
    const still = function(x) { list.push(x, x); for (const t of [state.near, above, state.line, below, state.far]) list.push(t, t) }
    still(state.first)
    if (way.body === "steps" || way.body === "slabs") {
        // (Each piece whole: the net is cut where two of them meet.)
        const count = Math.max(1, Math.round((state.last - state.first) / ((way.period || 0.7) * half))), edges = [state.first]
        for (let k = 1; k < count; ++k)
            edges.push(state.first + (k + (way.body === "slabs" ? 0.6 * (hash(k) - 0.5) : 0)) * (state.last - state.first) / count)
        edges.push(state.last)
        for (let k = 0; k + 1 < edges.length; ++k) {
            const middle = (edges[k] + edges[k + 1]) / 2
            add(edges[k], middle)
            add(edges[k + 1] - 0.01, middle)
        }
    } else {
        const count = Math.max(2, Math.ceil((state.last - state.first) / Math.max(3, half / 4)))
        for (let k = 1; k < count; ++k) add(state.first + k * (state.last - state.first) / count, 0)
    }
    still(state.last)
    return list
}

// The picture of a hull (`hull`, PanelButtons.hullAtRest) bent (DecorationLayer.bend,
// five rows: how far its shadow reaches, its edges and its line; seven with a
// `crest` on its middle, which it rises in front of and does not carry along)
// with its heads at `state.places`, `state.left` pixels
// from where they stand at rest and `state.missing` from where they do at its
// other end. In front of and behind each the hull is a little lower (`trough`);
// with `plates` it rises a plate at a time.
function headsBent(way, hull, state) {
    const half = state.half, line = state.line, out = state.out, neck = hull.neck, high = neck.high, falls = neck.falls, near = 2.4 * high * half
    const home = 1 - eased(state.left / near), there = 1 - eased(state.missing / near), free = Math.max(0, 1 - home - there), total = home + there + free
    // How much of it is as it is at rest, as at its other end, and on its way.
    const his = home / total, others = there / total, own = free / total
    // Where its ends are now.
    const from = his * hull.from + others * (hull.first + hull.last - hull.to) + own * (hull.first + hull.back)
    const to = his * hull.to + others * (hull.first + hull.last - hull.from) + own * (hull.last - hull.back)
    const places = state.places, length = hull.to - hull.from, final = hull.at.length - 1, list = []
    const plate = way.plates > 0 ? way.plates * half : 0, trough = way.trough || 0, crest = hull.crest, over = 3 * half
    for (let k = 0; k <= final; ++k) {
        const at = hull.at[k], now = hull.now[k], none = hull.none[k], other = hull.now[final - k], x = from + at / length * (to - from)
        // How much of a head is here, and of the trough round one.
        const seen = plate > 0 ? x + own * ((Math.floor((x - from) / plate) + 0.5) * plate + from - x) : x
        let clear = 1, dip = 0
        for (let p = 0; p < places.length; ++p) {
            const d = Math.abs(seen - places[p]) / half - 0.35 * high, past = (d - 1.15 * falls) / (0.7 * falls)
            if (d < falls) clear *= 1 - eased(1 - d / falls)
            if (past > -4 && past < 4) dip = Math.max(dip, Math.exp(-past * past))
        }
        const up = 1 - clear
        // How much of the crest is here, its shadow with it: nothing gives way under that.
        const still = crest ? 1 - eased((Math.abs(at - crest.at) - crest.wide - 0.35 * half) / (0.5 * half)) : 0
        const away = his * now.away + others * other.away + own * neck.drop * up
        let outer = now.outer, inner = now.inner, outerShade = now.outerShade, innerShade = now.innerShade
        // (What an end without a head has past it stays as it is.)
        if (!(at <= 0 && hull.bare.start || at >= length && hull.bare.end)) {
            const lower = 1 - trough * dip * free * (1 - still), level = lower * clear, rise = high * up
            outer = his * now.outer + others * other.outer + own * (rise + none.outer * level)
            inner = his * now.inner + others * other.inner + own * (rise + none.inner * level)
            outerShade = his * now.outerShade + others * other.outerShade + own * ((high + none.outerShade - none.outer) * up + (none.outerShade - none.outer * (1 - lower)) * clear)
            innerShade = his * now.innerShade + others * other.innerShade + own * ((high + none.innerShade - none.inner) * up + (none.innerShade - none.inner * (1 - lower)) * clear)
        }
        const unit = out * half, dark = line + (now.away + now.outerShade) * unit, edge = line + (away + outer) * unit
        const rows = [line + (now.away - now.innerShade) * unit, line + (away - innerShade) * unit, line + (now.away - now.inner) * unit, line + (away - inner) * unit,
                      line + now.away * unit, line + away * unit, line + (now.away + now.outer) * unit, edge, dark, line + (away + outerShade) * unit]
        if (crest) {
            // The hull has no shadow on the crest it rises in front of.
            const wide = out * (rows[9] - edge), risen = out * (edge - rows[6])
            rows[9] -= out * wide * still * clamp(risen / Math.max(1, wide), 0, 1)
            const begin = dark + still * out * Math.max(0, out * (rows[9] - dark))
            rows.push(begin, rows[9], begin + out * over, rows[9] + out * over)
        }
        list.push(hull.from + at, x)
        // (From the top of the picture down, or from its left.)
        if (out > 0) for (let n = 0; n < rows.length; ++n) list.push(rows[n])
        else for (let n = rows.length - 2; n >= 0; n -= 2) list.push(rows[n], rows[n + 1])
    }
    return list
}

// A single blade of light with its hilt on the way from one end of its panel to
// the other (`share`, 0 at the start, 1 at the end): where the hilt's middle is,
// how it faces, 1 with its light towards the panel's end, -1 towards its start,
// less while it turns round, and how much of the light is out. `hilt`: how long
// it is; `first`, `last`: the panel's ends. `turned`: how far it has turned
// round, 0 to 1. That takes a moment, wherever the hilt is then (turnTime): the
// light goes in, the hilt turns, and the light comes out the other way. Any
// other time the hilt is seen as it is made; turning it is never narrower than
// it is thick.
// One that goes along its light has that on both sides (`both`), and one that
// goes off and on again has none on its way. Neither turns: they are as a twin
// blade's meanwhile (`twin`), open at either end and with their buttons in the
// middle. `parted`: how much of the grip is on their side towards the panel's
// start by then, none at the start, a half on its way and all of it at the end;
// `turn`: how far those are on their way past each other, 1 to -1; `lit`: how
// much of the light is out on either side. `back`: what stands on the light
// stands there as with the hilt at the panel's end, from there back.
const turnTime = 0.6
function lightTurning(turned) { return turned < 0.3 ? 1 - eased(turned / 0.3) : turned > 0.7 ? eased((turned - 0.7) / 0.3) : 0 }
function bladeOn(way, share, hilt, first, last, turned, back) {
    const u = clamp(share, 0, 1), open = lightTurning(turned), both = way.blade === "along", twin = way.blade !== "turn", c = Math.cos(Math.PI * clamp((turned - 0.3) / 0.4, 0, 1))
    const travel = last - first - hilt, near = Math.min(u, 1 - u) * travel, half = 0.5 * eased(near / Math.max(1, Math.min(0.5 * hilt, 0.5 * travel)))
    const light = both ? 1 : way.blade === "ignite" ? Math.min(open, 1 - eased(Math.min(u, 1 - u) / 0.14)) : open
    return { middle: first + hilt / 2 + u * travel, parted: u < 0.5 ? half : 1 - half, turn: c, twin: twin, both: both,
             facing: (c < 0 ? -1 : 1) * (twin ? 1 : Math.max(0.3, Math.abs(c))), light: light, lit: [both || c < 0 ? light : 0, both || c >= 0 ? light : 0],
             hilt: hilt, first: first, last: last, back: back === true }
}
// What stands on that light goes with it: how far something `length` long that
// has its place at `along` is moved, and how large it is seen (0 to 1). It keeps
// its distance to the light's tip, and goes into the hilt where that reaches it.
// With light on both sides it comes out again behind the hilt, as far from that
// as it stands at the panel's other end and the other way round (`over`), as
// it does there. What stands on the hilt itself goes along on it.
// A widget, or a bubble of glass with all that is on it, keeps its size (`whole`):
// it goes into the hilt like a drawer, `cut` off at its mouth ({ at, way }, seen
// on the side `way` of it), and shows itself as much as `seen` behind it.
function rideOn(on, along, length, whole) {
    const way = on.back ? -1 : 1, travel = on.last - on.first - on.hilt, own = on.back ? on.last - on.hilt : on.first + on.hilt
    const away = way * (along - own), gone = way * (on.middle - own) + on.hilt / 2
    if (away <= 0) return whole ? { shift: way * gone, share: 1, over: false, seen: 1, cut: null } : { shift: way * gone, share: 1, over: false }
    const root = own + way * gone, seen = (from, rest) => eased(from / Math.max(1, Math.min(0.6 * length, rest)))
    const ahead = away - gone - (1 - on.light) * (travel - gone)
    if (whole) {
        // (Behind the hilt there has to be light for all of it first.)
        const near = Math.max(1, Math.min(length, away)), free = travel - away, out = Math.min(length / 2, 0.9 * free)
        const behind = clamp((-ahead - out) / Math.max(1, Math.min(length, free - out)), 0, 1)
        if (on.both && ahead <= 0) return { shift: root - way * (on.hilt + away) - along, share: behind > 0 ? 1 : 0, over: true, seen: eased(behind), cut: null }
        // (Where it comes out again it has to be all in half way.)
        const place = on.both && ahead < near ? ahead * (1 + length / 2 / near) - length / 2 : Math.max(ahead, -length / 2), shown = place > -length / 2 ? 1 : 0
        return { shift: root + way * place - along, share: shown, over: false, seen: shown, cut: { at: root - way * Math.max(0, length / 2 - away), way: way } }
    }
    if (on.both && ahead <= 0) return { shift: root - way * (on.hilt + away) - along, share: seen(-ahead, travel - away), over: true }
    return { shift: root + way * Math.max(0, ahead) - along, share: seen(ahead, away), over: false }
}
// How much of something `length` long that is at `from` now is cut off by that:
// of its start, or below zero of its end.
function tucked(cut, from, length) {
    return !cut ? 0 : cut.way > 0 ? clamp(cut.at - from, 0, length) : -clamp(from + length - cut.at, 0, length)
}
// Of two that pass each other the one goes behind the other, that much smaller.
const behind = 0.34
// The blade's picture bent to that. `made`: { mouth, facing, tip, grip }: where
// its light comes out of the hilt in the picture and which way it goes, how long
// its round tip is, which keeps its shape, and how much of the hilt, from there
// on, is before its buttons (all of it with none). `state.passing`: how far the
// outermost button is from the middle of them, and how large they are across.
// While they change places they are in front of each other there: more of the
// grip shows on either side of them then, so that the hilt stays whole.
function twinBent(on, made, hilt, first, last, state) {
    const list = [], f = made.facing, end = f > 0 ? last : first, fore = f > 0 ? state.last : state.first, back = f > 0 ? state.first : state.last
    const add = function(x, to) { list.push(x, to); for (const t of [state.near, state.line, state.far]) list.push(t, t) }
    const grip = clamp(made.grip, 0, hilt), held = (hilt - grip) / 2, from = on.middle - hilt / 2, to = on.middle + hilt / 2
    const inHilt = s => made.mouth - f * s, left = grip * on.parted, right = grip - left, whole = Math.abs(end - made.mouth), tip = Math.min(made.tip, whole / 2)
    const rows = []
    // The light on one side of the hilt, from its tip to there or the other way.
    const light = function(tipAt, root) {
        const way = tipAt < root ? 1 : -1, long = Math.abs(root - tipAt), kept = Math.min(tip, long)
        const own = [[fore, tipAt - way * (long > 1 ? Math.abs(fore - end) : 0)], [end, tipAt], [made.mouth + f * (whole - tip), tipAt + way * kept], [made.mouth, root]]
        rows.push(...(root === from ? own : own.reverse()))
    }
    // The grip ends beside the buttons as it is made, however much of it is on
    // that side: what is left out is out of its middle.
    const tail = part => Math.min(part, 0.1 * grip), passing = state.passing || { from: 0, size: 0 }, close = 1 - Math.abs(on.turn)
    const more = Math.min(0.9 * held, close * passing.from + (passing.from > 0 ? behind * eased(close) * passing.size / 2 : 0))
    const shown = part => part + more * Math.min(1, part / Math.max(1, 0.25 * grip))
    // (At either end of the panel the hilt ends there as it is made.)
    if (on.parted > 1e-6) {
        light(from - on.lit[0] * (from - first), from)
        const long = shown(left), kept = tail(long)
        rows.push([inHilt(Math.min(long, grip) - kept), from + long - kept], [inHilt(grip - kept), from + long - kept], [inHilt(grip), from + long])
    } else {
        rows.push([back, from - Math.abs(back - inHilt(hilt))], [inHilt(hilt), from])
    }
    rows.push([inHilt(grip + held), from + left + held])
    if (on.parted < 1 - 1e-6) {
        const long = shown(right), kept = tail(long)
        rows.push([inHilt(grip), to - long], [inHilt(grip - kept), to - long + kept], [inHilt(Math.min(long, grip) - kept), to - long + kept])
        light(to + on.lit[1] * (last - to), to)
    } else {
        rows.push([inHilt(hilt), to], [back, to + Math.abs(back - inHilt(hilt))])
    }
    // (A net is told of the picture's own two ends first and last.)
    if (rows[0][0] !== state.first) rows.unshift([state.first, rows[0][1]])
    if (rows[rows.length - 1][0] !== state.last) rows.push([state.last, rows[rows.length - 1][1]])
    for (const row of rows) add(row[0], row[1])
    return list
}
function bladeBent(on, made, hilt, first, last, state) {
    if (on.twin) return twinBent(on, made, hilt, first, last, state)
    const list = [], centre = made.mouth - made.facing * hilt / 2, turned = on.facing * made.facing, end = made.facing > 0 ? last : first
    const add = function(x, to) { list.push(x, to); for (const t of [state.near, state.line, state.far]) list.push(t, t) }
    const mouth = on.middle + hilt / 2 * on.facing, way = on.facing < 0 ? -1 : 1, whole = Math.abs(end - made.mouth)
    const long = Math.max(0, on.light * Math.abs((way > 0 ? last : first) - mouth)), tip = Math.min(made.tip, whole / 2), kept = Math.min(tip, long)
    // (What is past the hilt's own end, a pommel's shadow, goes with it.)
    const back = made.facing > 0 ? state.first : state.last, fore = made.facing > 0 ? state.last : state.first
    const rows = [[back, on.middle + (back - centre) * turned]]
    for (const f of [0, 0.25, 0.5, 0.75, 1]) {
        const x = made.mouth - made.facing * hilt * (1 - f)
        rows.push([x, on.middle + (x - centre) * turned])
    }
    rows.push([made.mouth + made.facing * (whole - tip), mouth + way * (long - kept)], [end, mouth + way * long], [fore, mouth + way * (long + (long > 1 ? Math.abs(fore - end) : 0))])
    if (made.facing < 0) rows.reverse()
    for (const each of rows) add(each[0], each[1])
    return list
}
