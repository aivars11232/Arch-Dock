.pragma library
.import "DecorationCatalogue.js" as Catalogue

// How a bar's application launcher and the button of its power widget stand
// on a panel decoration: each look has them in its own nature. A tree holds
// them by a twig as its leaves, a starship has them as portholes, a map as
// its wax seals, a hive as cells, gold jewellery as set stones. (A blade of
// light has them on its hilt: DecorationScene.withPieces.)
//
// `shapes` draws one button of a nature round (0, 0), 1 being half its
// width, x to the right and y up on the screen however the bar runs, from
// what the look is made of (`c`: its material, its colours, its trim). It
// answers its `parts` from the lowest up, the `room` in the middle of it for
// the icon, where that is (`y`), what a symbol there is made of (`symbol`)
// and how far it reaches (`tall`, `wide`; 1 unless told).
//
// `looks` says which nature each decoration has and where its buttons stand:
// `at` "both" (the launcher at one end, the power button at the other),
// "start" (side by side at the panel's start) or "middle"; `s` how far in
// from the band's end the first one's middle is, in half-widths of the band;
// `size` how wide it is; `instead` which of the decoration's own parts it
// takes the place of. A button that `grows` grows out of the panel into the
// screen, as far as the bar has room for: hanging from a branch at the top of
// the screen, standing on one at its bottom, a little thinner than it (`size`:
// how thick to its thickness). One that is `broken` off lies past the end of
// the look that is, which is turned to where it is wanted. Where scrolls curl
// off the panel's ends the buttons stand past them too, within the scrolls. A
// wand `conjures` them: its light is the one thing to press, and they come out
// of it.

// ---- Drawing helpers ------------------------------------------------------

function part(kind, w, h, more) { return Object.assign({ kind: kind, w: w, h: h, align: "centre" }, more) }
function dome(w, more) { return part("ellipse", w, w, more) }
function ring(w, hole, more) { return part("ring", w, w, Object.assign({ hole: hole }, more)) }
function arc(w, hole, from, to, more) { return part("arc", w, w, Object.assign({ hole: hole, from: from, to: to }, more)) }
function box(w, h, more) { return part("box", w, h, more) }
function shape(points, more) { return Object.assign({ kind: "polygon", points: points }, more) }
// Points round a circle: `each(share of the turn, index)` says how far out.
function round(count, each, turn) {
    const points = []
    for (let k = 0; k < count; ++k) {
        const a = 2 * Math.PI * (k + (turn || 0)) / count, r = typeof each === "function" ? each(k / count, k) : each
        points.push([Math.cos(a) * r, Math.sin(a) * r])
    }
    return points
}
// A flat plate with a bevelled rim, where an ellipse is a dome.
function plate(w, more) { return shape(round(48, w / 2), more) }
function sided(count, w, turn, more) { return shape(round(count, w / 2, turn), more) }
// The same small thing `count` times round the button, `away` from its middle.
function rim(count, away, make, turn) {
    return round(count, away, turn).map(function(p, k) { return Object.assign(make(k), { x: p[0], y: p[1] }) })
}
// A claw reaching in over the button from its right, bent and pointed.
const talon = (function() {
    const one = [], other = []
    for (let k = 0; k <= 12; ++k) {
        const u = k / 12, a = -0.3 + 0.5 * u * u, r = 1.16 - 0.6 * u, half = 0.34 * Math.pow(1 - u, 0.5) * Math.min(1, 0.4 + 2 * u)
        one.push([Math.cos(a) * r - Math.sin(a) * half, Math.sin(a) * r + Math.cos(a) * half])
        other.unshift([Math.cos(a) * r + Math.sin(a) * half, Math.sin(a) * r - Math.cos(a) * half])
    }
    return one.concat(other)
})()
// A symbol laid in metal: in its light, so it stands out from any ground.
const metalLight = { "silver": "#f3f6fa", "white-gold": "#fbf3e2", "brushed-platinum": "#eef2f7", "polished-copper": "#ffb98a", "rose-gold": "#ffd2c4",
                     "red-gold": "#ffb496", "blue-gold": "#cfe0ff", "purple-gold": "#ecd0ff", "green-gold": "#f0eeb0", "black-gold": "#e2c68a",
                     "grey-gold": "#eeeae2", "hull-metal": "#e8edf2", "battle-plates": "#e6ead8" }
function inlay(metal) { return { fill: metalLight[metal.id] || "#ffdf8a", shine: 0.45 } }
function mirrored(points) {
    return points.concat(points.slice().reverse().filter(function(p) { return p[0] !== 0 })
                               .map(function(p) { return [-p[0], p[1]] }))
}

// ---- The natures ----------------------------------------------------------

const shapes = {
    // A porthole: a bolted metal ring, its rim lit, dark glass in it.
    port: function(c) {
        return { parts: [plate(2, { material: c.trim, shade: "chrome" })]
                     .concat(rim(8, 0.9, function() { return dome(0.13, { material: { id: "black-metal" } }) }, 0.5),
                             ring(1.62, 0.9, { fill: c.light, glow: c.glow }),
                             dome(1.46, { fill: "#0b0e12", shade: "chrome" })),
                 room: 1.38, symbol: { fill: c.light, glow: c.glow } }
    },
    // The look's own round frame, polished, with the button for its lamp.
    lamp: function(c) {
        return { parts: [dome(2, { material: c.trim, shade: "chrome" }),
                         ring(1.5, 0.94, { fill: c.light, glow: c.glow }),
                         dome(1.41, { fill: c.ground || "#0d0a0b", shade: "chrome" })],
                 room: 1.36, symbol: { fill: c.light, glow: c.glow } }
    },
    // An electrode: a polished ball, the current's light on it.
    electrode: function(c) {
        return { parts: [dome(2, { material: c.trim, shade: "chrome" }), ring(1.6, 0.9, { material: { id: "black-metal" } }),
                         dome(1.44, { fill: "#0a1024", shade: "chrome" })],
                 room: 1.36, symbol: { fill: c.light, glow: c.glow } }
    },
    // A ring of light holding a field of its own.
    emitter: function(c) {
        return { parts: [plate(1.9, { fill: c.body, opacity: 0.8 }), ring(2, 0.9, { fill: c.light, glow: c.glow }),
                         ring(1.62, 0.96, { fill: c.light, opacity: 0.7 })],
                 room: 1.5, symbol: { fill: c.light, glow: c.glow } }
    },
    // A plate of a chassis, pointed as its ends are, a line of light round it.
    hatch: function(c) {
        return { parts: [sided(6, 2.2, 0, { fill: c.edge }), sided(6, 2.02, 0, { fill: c.body }), sided(6, 1.74, 0, { fill: c.light, glow: c.glow }),
                         sided(6, 1.64, 0, { fill: c.body })],
                 room: 1.3, wide: 1.1, symbol: { fill: c.light, glow: c.glow } }
    },
    // A cell of a honeycomb, lit from inside.
    cell: function(c) {
        return { parts: [sided(6, 2.2, 0.5, { material: c.made || { id: "black-metal" } }), sided(6, 1.86, 0.5, { fill: c.light, glow: c.glow }),
                         sided(6, 1.7, 0.5, { fill: c.ground || "#0b0f13" })],
                 room: 1.36, tall: 1.1, symbol: { fill: c.light, glow: c.glow } }
    },
    // A dark orb held by claws.
    claws: function(c) {
        return { parts: [plate(1.86, { material: c.made }), ring(1.62, 0.9, { fill: c.light, glow: c.glow }),
                         dome(1.46, { fill: c.ground || "#0b0c10", shade: "chrome" })]
                     .concat([90, 210, 330].map(function(a) { return shape(talon, { angle: a, fill: c.horn, shade: "chrome", stroke: "#00000088" }) })),
                 room: 1.14, tall: 1.12, symbol: { fill: c.light, glow: c.glow } }
    },
    // A turbine's grille, the heat behind it.
    turbine: function(c) {
        return { parts: [plate(2, { material: c.trim }), plate(1.76, { fill: c.light, glow: c.glow })]
                     .concat(rim(16, 0.78, function(k) { return box(0.24, 0.17, { angle: 360 * k / 16 + 28, material: { id: "black-metal" } }) }),
                             plate(1.34, { material: { id: "black-metal" } })),
                 room: 1.24, symbol: { fill: c.light, glow: c.glow } }
    },
    // A reactor: broken rings of light round a dark core.
    reactor: function(c) {
        return { parts: [plate(2, { material: c.trim })].concat([20, 140, 260].map(function(a) {
                     return arc(1.84, 0.86, a, a + 80, { fill: c.light, glow: c.glow }) }),
                     ring(1.46, 0.95, { fill: c.light, glow: c.glow }), dome(1.36, { fill: "#060b0e", shade: "chrome" })),
                 room: 1.28, symbol: { fill: c.light, glow: c.glow } }
    },
    // A dark plate in a frame of corners.
    frame: function(c) {
        const corner = [[-0.98, 0.98], [-0.42, 0.98], [-0.52, 0.86], [-0.8, 0.86], [-0.86, 0.8], [-0.86, 0.52], [-0.98, 0.42]]
        return { parts: [box(1.84, 1.84, { chamfer: 0.34, material: c.made || { id: "carbon-weave" } }),
                         box(1.56, 1.56, { chamfer: 0.26, fill: c.ground || "#04090c" })]
                     .concat([0, 90, 180, 270].map(function(a) { return shape(corner, { angle: a, fill: c.light, glow: c.glow }) })),
                 room: 1.36, symbol: { fill: c.light, glow: c.glow } }
    },
    // Two bent neon tubes.
    neon: function(c) {
        return { parts: [plate(1.9, { fill: "#03060a", opacity: 0.88 }), ring(2, 0.92, { fill: c.light, glow: c.light }),
                         ring(1.68, 0.93, { fill: c.accent, glow: c.accent })],
                 room: 1.4, symbol: { fill: c.light, glow: c.light } }
    },
    // A bolted warning plate.
    bolted: function(c) {
        return { parts: [sided(8, 2.1, 0.5, { material: c.made || { id: "hazard-stripes" } }), sided(8, 1.72, 0.5, { material: { id: "black-metal" } })]
                     .concat(rim(4, 0.95, function() { return dome(0.2, { material: { id: "silver" }, shade: "chrome" }) }, 0.5),
                             plate(1.4, { fill: c.ground || "#101214" })),
                 room: 1.3, tall: 1.05, symbol: { fill: c.light, glow: c.glow } }
    },
    // A drawn ring of a hologram, with its scale.
    dial: function(c) {
        return { parts: [plate(1.92, { fill: c.ground || "#03101a", opacity: c.solid ? 1 : 0.86 }), ring(2, 0.95, { fill: c.light, glow: c.glow })]
                     .concat(rim(24, 0.84, function(k) { return box(k % 6 ? 0.09 : 0.17, 0.035, { angle: 360 * k / 24, fill: c.light, glow: c.glow }) }),
                             [arc(1.44, 0.93, 25, 155, { fill: c.accent, glow: c.glow }), arc(1.44, 0.93, 205, 335, { fill: c.accent, glow: c.glow })]),
                 room: 1.24, symbol: { fill: c.light, glow: c.glow } }
    },
    // A chip soldered to its board.
    chip: function(c) {
        const pins = []
        for (const a of [0, 90, 180, 270])
            for (const at of [-0.45, -0.15, 0.15, 0.45]) {
                const way = a * Math.PI / 180
                pins.push(box(0.3, 0.13, { x: Math.cos(way) * 0.88 - Math.sin(way) * at, y: Math.sin(way) * 0.88 + Math.cos(way) * at,
                                           angle: a, material: { id: "polished-gold" }, shade: "chrome" }))
            }
        return { parts: pins.concat(box(1.6, 1.6, { r: 0.08, fill: "#14171a" }), box(1.44, 1.44, { r: 0.05, fill: "#0b0d0f" }),
                                    dome(0.13, { x: -0.58, y: 0.58, fill: "#2a2f34" })),
                 room: 1.2, symbol: { fill: c.light, glow: c.glow } }
    },
    // An atom: its electrons round the button.
    atom: function(c) {
        return { parts: [0, 60, 120].map(function(a, k) {
                     return part("ring", 2.08, 0.96, { hole: 0.93, angle: a, fill: k % 2 ? c.accent : c.light, glow: k % 2 ? c.accent : c.light }) })
                     .concat([[0.98, 0.12], [-0.42, 0.93], [-0.6, -0.84]].map(function(p) {
                         return dome(0.16, { x: p[0], y: p[1], fill: "#ffffff", glow: c.light }) }),
                             dome(1.34, { fill: "#1a0f33", shade: "chrome" }), ring(1.36, 0.95, { fill: c.light, glow: c.light })),
                 room: 1.24, tall: 1.05, symbol: { fill: c.light, glow: c.light } }
    },
    // A console's flat round-ended key, its symbol cut out in black.
    key: function(c) {
        return { parts: [part("capsule", 2.5, 1.72, { fill: "#050505" }), part("capsule", 2.3, 1.52, { material: { id: "console-plastic", tint: c.accent } })],
                 room: 1.3, wide: 1.25, tall: 0.86, symbol: { fill: "#0a0a0a" } }
    },
    // A crest: a shield in the house's colours, edged in its metal.
    crest: function(c) {
        const outline = function(w, h) {
            return mirrored([[0, 1.0 * h], [0.42 * w, 0.9 * h], [0.94 * w, 1.0 * h], [0.97 * w, 0.42 * h], [0.9 * w, -0.12 * h],
                             [0.68 * w, -0.56 * h], [0.36 * w, -0.88 * h], [0, -1.12 * h]])
        }
        return { parts: [shape(outline(1, 1), { material: c.trim, shade: "chrome" }), shape(outline(0.84, 0.85), { material: c.made }),
                         shape(outline(0.8, 0.81), { fill: c.ground || "#00000055", opacity: 0.35 })],
                 room: 1.22, y: 0.1, tall: 1.12, symbol: inlay(c.trim) }
    },
    // A rose window: coloured glass set in stone round the button, lit from
    // behind.
    window: function(c) {
        const glass = c.glass || [c.light, c.accent]
        return { parts: [plate(2, { material: c.trim })]
                     .concat(rim(12, 0.79, function(k) { return dome(0.31, { fill: glass[k % glass.length], glow: glass[k % glass.length] }) }),
                             ring(1.4, 0.9, { material: c.trim, shade: "chrome" }), plate(1.27, { fill: c.ground || "#0c0a18" })),
                 room: 1.2, symbol: { fill: c.light, glow: c.glow } }
    },
    // A wax seal on its ribbons.
    seal: function(c) {
        const wax = round(44, function(u) { return 0.95 + 0.035 * Math.sin(u * 2 * Math.PI * 5 + c.k) + 0.03 * Math.sin(u * 2 * Math.PI * 3 + 1.3 + 2 * c.k) })
        return { parts: [shape([[-0.6, -0.4], [-0.1, -0.4], [-0.3, -1.22], [-0.52, -1.06], [-0.78, -1.14]], { fill: c.ribbon || "#5c1016" }),
                         shape([[0.1, -0.4], [0.6, -0.4], [0.78, -1.14], [0.54, -1.05], [0.3, -1.22]], { fill: c.ribbon || "#5c1016" }),
                         shape(wax, { fill: c.wax || "#96161a", shade: "chrome" }), ring(1.56, 0.94, { fill: c.pressed || "#5f0b0f" }),
                         plate(1.46, { fill: c.face || "#a51b1f", shade: "chrome" })],
                 room: 1.32, y: 0, tall: 1.12, symbol: inlay({ id: "gold-leaf" }) }
    },
    // The end of a turned handle, seen end on, in its ferrule.
    knob: function(c) {
        return { parts: [plate(2, { material: c.trim, shade: "chrome" }), dome(1.78, { material: c.made, shade: "chrome" }),
                         ring(1.46, 0.93, { fill: "#00000066" })],
                 room: 1.36, symbol: inlay(c.trim) }
    },
    // A round flask of potion, corked.
    flask: function(c) {
        const level = function(u) { return 0.16 + 0.05 * Math.sin(u * 9) }
        const liquid = []
        for (let k = 0; k <= 20; ++k) { const x = -0.84 + 1.68 * k / 20; liquid.push([x, level(x)]) }
        for (let k = 0; k <= 24; ++k) { const a = 0.18 - (Math.PI + 0.36) * k / 24; liquid.push([Math.cos(a) * 0.86, Math.sin(a) * 0.86]) }
        return { parts: [box(0.4, 0.34, { y: 1.18, r: 0.06, material: { id: "pine-wood" } }),
                         box(0.5, 0.4, { y: 0.98, r: 0.05, fill: "#cfeee4", opacity: 0.55, shade: "chrome" }),
                         box(0.72, 0.13, { y: 1.06, r: 0.06, fill: "#e4fff6", opacity: 0.8, shade: "chrome" }),
                         dome(1.98, { fill: "#0e4a3c", opacity: 0.85, shade: "chrome" }), shape(liquid, { fill: c.liquid || "#15b978", glow: c.glow, opacity: 0.9 }),
                         ring(2, 0.93, { fill: "#d9fff3", opacity: 0.75, shade: "chrome" })]
                     .concat([[-0.62, -0.1, 0.12], [0.58, -0.34, 0.16], [0.66, 0.0, 0.08]].map(function(p) {
                         return dome(p[2], { x: p[0], y: p[1], fill: "#d9fff3", opacity: 0.8 }) })),
                 room: 1.26, tall: 1.36, symbol: { fill: "#f2fff9", glow: c.glow } }
    },
    // A crescent moon holding the button, with its stars.
    moon: function(c) {
        const crescent = []
        for (let k = 0; k <= 40; ++k) { const a = (52 + 256 * k / 40) * Math.PI / 180; crescent.push([Math.cos(a), Math.sin(a)]) }
        for (let k = 0; k <= 40; ++k) { const a = (296 - 232 * k / 40) * Math.PI / 180; crescent.push([0.2 + Math.cos(a) * 0.84, Math.sin(a) * 0.9]) }
        return { parts: [shape(crescent, { material: c.trim, shade: "chrome", glow: undefined }), dome(1.44, { x: 0.16, fill: c.ground || "#120e36", shade: "chrome" }),
                         part("star", 0.42, 0.42, { x: 0.86, y: 0.62, points: 4, hole: 0.2, fill: "#fffbe0", glow: c.light }),
                         part("star", 0.26, 0.26, { x: 0.98, y: -0.42, points: 4, hole: 0.2, fill: "#fffbe0", glow: c.light })],
                 room: 1.3, x: 0.16, symbol: { fill: c.light, glow: c.glow } }
    },
    // A stone disc, the rune carved into it alight.
    rune: function(c) {
        const stone = round(26, function(u, k) { return 0.97 + 0.045 * Math.sin(k * 2.4 + c.k) })
        return { parts: [shape(stone, { material: c.made }), ring(1.72, 0.94, { fill: "#00000088" }), ring(1.66, 0.96, { fill: c.light, glow: c.glow })]
                     .concat(rim(8, 0.68, function(k) { return box(0.16, 0.05, { angle: 45 * k + (k % 2 ? 62 : 14), fill: c.light, glow: c.glow }) }, 0.5)),
                 room: 1.14, tall: 1.02, symbol: { fill: c.light, glow: c.glow } }
    },
    // A knotwork brooch.
    knot: function(c) {
        return { parts: [plate(1.96, { material: c.made })]
                     .concat(rim(4, 0.5, function() { return ring(0.98, 0.76, { material: c.trim, shade: "chrome" }) }),
                             ring(2, 0.92, { material: c.trim, shade: "chrome" }), plate(1.32, { fill: c.ground || "#1b110a" }),
                             ring(1.36, 0.92, { material: c.trim, shade: "chrome" })),
                 room: 1.18, symbol: inlay(c.trim) }
    },
    // An owl's eye, the button in its pupil.
    eye: function(c) {
        return { parts: rim(18, 0.84, function(k) { return part("capsule", 0.46, 0.2, { angle: 20 * k, fill: k % 2 ? "#6b4a38" : "#a98770" }) })
                     .concat(dome(1.6, { gradient: ["#ffc935", "#a34d00"], shade: "chrome" }), dome(1.28, { fill: "#0c0907", shade: "chrome" })),
                 room: 1.18, tall: 1.06, wide: 1.06, symbol: { fill: "#ffd45e", glow: "#ff9d1e" } }
    },
    // A struck coin, enamelled.
    coin: function(c) {
        return { parts: [plate(2, { material: c.trim, shade: "chrome" })]
                     .concat(rim(28, 0.89, function() { return dome(0.13, { material: c.trim, shade: "chrome" }) }),
                             ring(1.6, 0.92, { material: c.trim, shade: "chrome" }), plate(1.48, { fill: c.ground || "#15110c", shade: "chrome" })),
                 room: 1.36, symbol: inlay(c.trim) }
    },
    // The same coin under a crown.
    crowned: function(c) {
        const coin = shapes.coin(c)
        const crown = mirrored([[0, 1.62], [0.16, 1.22], [0.42, 1.5], [0.5, 1.16], [0.8, 1.3], [0.62, 0.78]]).concat([[-0.0, 0.94]])
        coin.parts = [shape(crown.slice(0, 11), { material: c.trim, shade: "chrome" })]
            .concat([[0, 1.62, 0.16], [0.42, 1.5, 0.13], [-0.42, 1.5, 0.13], [0.8, 1.3, 0.11], [-0.8, 1.3, 0.11]].map(function(p) {
                return dome(p[2], { x: p[0], y: p[1], fill: c.jewel || "#e0304a", shade: "chrome" }) }), coin.parts)
        return Object.assign(coin, { tall: 1.34, drop: 0.34 })
    },
    // A cut stone in its claws, the button on its table.
    jewel: function(c) {
        const cut = []
        for (let k = 0; k < 8; ++k) {
            const a = 2 * Math.PI * (k + 0.5) / 8, b = 2 * Math.PI * (k + 1.5) / 8
            cut.push(shape([[Math.cos(a) * 0.86, Math.sin(a) * 0.86], [Math.cos(b) * 0.86, Math.sin(b) * 0.86],
                            [Math.cos(b) * 0.68, Math.sin(b) * 0.68], [Math.cos(a) * 0.68, Math.sin(a) * 0.68]],
                           { material: c.stone, opacity: 1, shade: "chrome", bevel: 0.02 }))
        }
        return { parts: [plate(2, { material: c.trim, shade: "chrome" }), sided(8, 1.76, 0.5, { material: c.stone, shade: "chrome" })]
                     .concat(cut, sided(8, 1.4, 0.5, { fill: c.ground || "#101018", shade: "chrome" }),
                             rim(8, 0.92, function() { return dome(0.2, { material: c.trim, shade: "chrome" }) }, 0.5)),
                 room: 1.26, symbol: inlay(c.trim) }
    },
    // A brass cog.
    gear: function(c) {
        const teeth = []
        for (let k = 0; k < 14; ++k)
            for (const p of [[0, 0.84], [0.14, 1.02], [0.4, 1.02], [0.54, 0.84]]) {
                const a = 2 * Math.PI * (k + p[0]) / 14
                teeth.push([Math.cos(a) * p[1], Math.sin(a) * p[1]])
            }
        return { parts: [shape(teeth, { material: c.trim, shade: "chrome" }), ring(1.62, 0.9, { material: { id: "polished-gold" }, shade: "chrome" }),
                         plate(1.48, { material: { id: "brown-leather" } })]
                     .concat(rim(6, 0.66, function() { return dome(0.11, { material: { id: "polished-gold" }, shade: "chrome" }) })),
                 room: 1.12, tall: 1.02, symbol: inlay({ id: "polished-gold" }) }
    },
    // A sun, its rays round the button.
    sun: function(c) {
        return { parts: [part("star", 2.12, 2.12, { points: 20, hole: 0.76, material: c.trim, shade: "chrome" }),
                         ring(1.58, 0.92, { material: c.trim, shade: "chrome" }), plate(1.47, { fill: c.ground || "#0e0c0a", shade: "chrome" })],
                 room: 1.32, tall: 1.06, wide: 1.06, symbol: inlay(c.trim) }
    },
    // A bubble in the water.
    bubble: function(c) {
        return { parts: [dome(1.98, { fill: c.ground || "#0b5f92", opacity: 0.62, shade: "chrome" }), ring(2, 0.94, { fill: "#e6fbff", opacity: 0.85, shade: "chrome" }),
                         arc(1.72, 0.9, 112, 168, { fill: "#ffffff", opacity: 0.85 }), arc(1.72, 0.92, 292, 334, { fill: "#ffffff", opacity: 0.5 }),
                         dome(0.3, { x: 0.94, y: 0.74, fill: "#d8f7ff", opacity: 0.7, shade: "chrome" }),
                         dome(0.18, { x: 1.04, y: 0.42, fill: "#d8f7ff", opacity: 0.7, shade: "chrome" })],
                 room: 1.34, tall: 1.02, wide: 1.08, symbol: { fill: "#ffffff", glow: "#9be8ff" } }
    },
    // A boiled sweet with its swirl.
    sweet: function(c) {
        const swirl = [0, 1, 2, 3, 4, 5].map(function(n) {
            const out = [], back = []
            for (let k = 0; k <= 8; ++k) {
                const r = 0.55 + 0.41 * k / 8, a = Math.PI * n / 3 + 0.9 * k / 8
                out.push([Math.cos(a) * r, Math.sin(a) * r])
                back.unshift([Math.cos(a + Math.PI / 6) * r, Math.sin(a + Math.PI / 6) * r])
            }
            return shape(out.concat(back), { fill: c.accent2 || "#ff3f77", shade: "chrome", bevel: 0.01 })
        })
        return { parts: [plate(2, { fill: "#fff4f8", shade: "chrome" })].concat(swirl, dome(1.3, { fill: c.ground || "#ff6f9a", shade: "chrome" })),
                 room: 1.18, symbol: { fill: "#ffffff" } }
    },
    // Bamboo cut across.
    cane: function(c) {
        return { parts: [plate(2, { material: { id: "bamboo" } }), plate(1.74, { fill: "#eadfb0" }), plate(1.5, { fill: "#2c3a12" }), ring(1.76, 0.96, { fill: "#a9a05f" })],
                 room: 1.32, symbol: { fill: "#eef6d5", glow: undefined } }
    },
    // A slice of the tree's own wood.
    slice: function(c) {
        return { parts: [box(2, 2, { material: { id: c.pale ? "pale-log-end" : "sawn-log-end", fit: true, cut: true } })],
                 room: 1.34, symbol: { fill: "#2a1507" } }
    },
    // The same hanging as a leaf does, among the leaves (`c.stalk`: how far up
    // the branch it hangs from is; `stands` turns it to where that is).
    hung: function(c) {
        const own = shapes.slice(c)
        if (c.loose) return own
        own.parts = twig(c).concat(leafOf(c, 1.25, -0.8, c.stalk + 0.1, -26), leafOf(c, 1.05, 0.86, c.stalk + 0.16, 34), own.parts)
        return Object.assign(own, { tall: 1.5, wide: 1.3 })
    },
    // A raptor's head on its neck (`c.stalk`: how far up the hull is).
    head: function(c) {
        const neck = Math.max(0.7, c.stalk), wide = c.loose ? 1 : 1.42
        const own = [part("ellipse", 2 * wide, 2.02, { material: c.made, shade: "dome" }), ring(1.8, 0.84, { material: { id: "black-metal" }, shade: "chrome" }),
                     ring(1.62, 0.92, { fill: c.eyes, glow: c.eyes }), dome(1.5, { fill: "#160807", shade: "chrome" })]
        return { parts: c.loose ? own : [shape([[-1.0, 0.2], [1.0, 0.2], [1.36, neck], [-1.36, neck]], { material: c.made })]
                     .concat(own, [-1.17, 1.17].map(function(x) { return part("lens", 0.2, 0.2, { x: x, y: 0.42, colour: c.eyes }) })),
                 room: 1.34, wide: wide, symbol: { fill: c.light, glow: c.glow } }
    },
    // A piece broken off the panel, what is on it cut into it, with crumbs.
    shard: function(c) {
        const outline = [[0.96, 0.18], [0.62, 0.78], [0.1, 0.99], [-0.58, 0.84], [-1.0, 0.3], [-0.9, -0.42], [-0.34, -0.98], [0.5, -0.86], [0.9, -0.4]]
            .map(function(p, n) { const r = 1 + 0.07 * Math.sin(n * 2.6 + 1.9 * c.k); return [p[0] * r * (c.k % 2 ? -1 : 1), p[1] * r] })
        const crumb = function(x, y, r, turn) {
            return shape(round(5, function(u, n) { return r * (n % 2 ? 0.72 : 1) }, turn), { x: x, y: y, material: c.made, shade: "dome" })
        }
        const stone = [shape(outline, { material: c.made, stroke: "#00000066", shade: c.cut ? "chrome" : "dome" })]
        // Glass and gems break in faces.
        if (c.cut) for (let n = 0; n < outline.length; ++n) {
            const p = outline[n], q = outline[(n + 1) % outline.length]
            stone.push(shape([p, q, [q[0] * 0.74, q[1] * 0.74], [p[0] * 0.74, p[1] * 0.74]], { material: c.made, shade: "chrome", bevel: 0.03 }))
        }
        return { parts: [crumb(1.24, -0.62, 0.17, 0.2), crumb(-1.2, -0.72, 0.13, 0.6), crumb(1.16, 0.78, 0.1, 0.1)].concat(stone),
                 room: 1.3, wide: 1.12, tall: 1.04, symbol: c.symbol || { fill: c.carved || "#2b2620" } }
    },
    // A snowflake of ice.
    ice: function(c) {
        const arms = rim(6, 0.84, function(k) { return box(0.46, 0.15, { angle: 60 * k + 30, fill: "#d8f6ff", glow: c.glow }) }, 0.5)
        const twigs = rim(6, 0.92, function(k) { return box(0.12, 0.4, { angle: 60 * k + 30, r: 0.03, fill: "#d8f6ff", glow: c.glow }) }, 0.5)
        return { parts: arms.concat(twigs, sided(6, 1.62, 0, { material: { id: "green-ice" }, shade: "chrome" }), sided(6, 1.4, 0, { fill: "#0b3947", opacity: 0.8, shade: "chrome" })),
                 room: 1.14, tall: 1.08, symbol: { fill: "#f4ffff", glow: c.glow } }
    },
    // A little porcelain dish, gilded.
    dish: function(c) {
        const gold = { id: "polished-gold" }
        return { parts: [plate(2, { material: gold, shade: "chrome" }), plate(1.9, { fill: "#f8f5ee", shade: "chrome" })]
                     .concat(rim(12, 0.8, function(k) { return dome(k % 2 ? 0.08 : 0.16, { fill: k % 2 ? "#d4af37" : "#2c56a8", shade: "chrome" }) }),
                             ring(1.36, 0.96, { material: gold, shade: "chrome" }), plate(1.3, { fill: "#fbf9f4", shade: "chrome" })),
                 room: 1.2, symbol: { fill: "#24488f" } }
    },
    // A snake biting its tail.
    serpent: function(c) {
        return { parts: [ring(2, 0.7, { material: c.made, shade: "cylinder" }), dome(1.42, { fill: c.ground || "#0d1a0c", shade: "chrome" }),
                         shape(mirrored([[0, 0.42], [0.2, 0.34], [0.26, 0.05], [0.14, -0.3], [0, -0.38]]), { x: 0.1, y: 0.86, angle: 84, material: c.made, shade: "chrome" }),
                         dome(0.1, { x: 0.04, y: 0.96, fill: c.light, glow: c.glow })],
                 room: 1.28, tall: 1.06, symbol: { fill: c.light, glow: c.glow } }
    },
    // A slice of banded stone in a gold edge.
    slab: function(c) {
        const edge = function(r) { return round(40, function(u) { return r * (1 + 0.03 * Math.sin(u * 2 * Math.PI * 3 + c.k) + 0.02 * Math.sin(u * 2 * Math.PI * 7)) }) }
        return { parts: [shape(edge(0.99), { material: c.trim, shade: "chrome" }), shape(edge(0.93), { material: c.stone, shade: "chrome" }),
                         shape(edge(0.72), { fill: "#ffffff", opacity: 0.55 }), shape(edge(0.69), { fill: c.ground || "#141a24", opacity: 0.9, shade: "chrome" })],
                 room: 1.22, symbol: { fill: c.symbol || "#ffffff" } }
    },
    // Rock with the lava shining through its crack.
    lava: function(c) {
        const rough = function(r, seed) { return round(30, function(u, k) { return r * (1 + 0.06 * Math.sin(k * 2.1 + seed) + 0.04 * Math.sin(k * 5.3 + seed)) }) }
        return { parts: [shape(rough(0.97, c.k), { material: c.made }), shape(rough(0.8, 1), { fill: c.light, glow: c.glow }), shape(rough(0.72, 3), { fill: "#120a07" })],
                 room: 1.2, tall: 1.04, symbol: { fill: c.accent, glow: c.glow } }
    },
    // An eight-pointed tile star.
    tile: function(c) {
        return { parts: [part("star", 2.1, 2.1, { points: 8, hole: 0.77, material: c.trim, shade: "chrome" }), part("star", 1.86, 1.86, { points: 8, hole: 0.77, fill: c.glaze || "#175e8c", shade: "chrome" }),
                         ring(1.36, 0.93, { material: c.trim, shade: "chrome" }), plate(1.28, { fill: c.ground || "#0d3a5a", shade: "chrome" })],
                 room: 1.16, tall: 1.05, wide: 1.05, symbol: inlay(c.trim) }
    },
    // A planet with its ring.
    planet: function(c) {
        return { parts: [part("ring", 2.7, 0.86, { hole: 0.8, angle: 16, fill: c.accent, glow: c.glow, opacity: 0.8 }),
                         dome(1.72, { gradient: [c.sky || "#33406e", "#05070f"], shade: "chrome" }),
                         shape(band(1.35, 0.43, 1.08, 0.34, 196, 344), { angle: 16, fill: c.accent, glow: c.glow, opacity: 0.95 })],
                 room: 1.3, wide: 1.36, tall: 0.92, y: 0.08, symbol: { fill: "#ffffff", glow: c.glow } }
    },
    // A river stone, wet.
    pebble: function(c) {
        const stone = round(40, function(u) { return 0.96 + 0.035 * Math.sin(u * 2 * Math.PI * 2 + 0.6 + c.k) + 0.015 * Math.sin(u * 2 * Math.PI * 3) })
        return { parts: [shape(stone, { material: { id: "dark-slate", tint: "#b9bab2" }, shade: "chrome" }), ring(1.7, 0.95, { fill: "#e9e6da", opacity: 0.55 })],
                 room: 1.28, symbol: { fill: "#f6f3e8" } }
    },
    // A carved rosette.
    rosette: function(c) {
        return { parts: [plate(2, { material: c.made })]
                     .concat(rim(12, 0.76, function(k) { return part("ellipse", 0.5, 0.33, { angle: 30 * k, material: c.made }) }),
                             ring(1.28, 0.88, { material: c.trim, shade: "chrome" }), plate(1.14, { fill: c.ground || "#2a2622" })),
                 room: 1.06, symbol: inlay(c.trim) }
    },
    // A brass candle dish, its flame above it.
    candle: function(c) {
        return { parts: [part("flame", 0.42, 0.86, { y: 1.26, lean: 0.06, fill: "#ffd36b", glow: "#ffb347" }), box(0.5, 0.36, { y: 0.88, r: 0.05, fill: "#f2e9d2", shade: "cylinder" }),
                         plate(1.96, { material: { id: "polished-gold" }, shade: "chrome" }), ring(1.68, 0.93, { material: { id: "polished-gold" }, shade: "chrome" }),
                         plate(1.56, { fill: "#f2e6c8" })],
                 room: 1.34, tall: 1.34, drop: 0.34, symbol: { fill: "#6d4310" } }
    },
    // Arcs of light turning into each other.
    vortex: function(c) {
        return { parts: [plate(1.9, { fill: "#05070b", opacity: 0.9 }), arc(2, 0.87, 0, 200, { fill: c.light, glow: c.glow }),
                         arc(1.72, 0.87, 100, 300, { fill: c.accent, glow: c.glow, opacity: 0.9 }), arc(1.46, 0.9, 200, 400, { fill: c.light, glow: c.glow, opacity: 0.8 })],
                 room: 1.22, symbol: { fill: c.light, glow: c.glow } }
    },
    // What a wand conjures: an orb of its light, with a spark or two.
    conjured: function(c) {
        const spark = function(x, y, w, turn) {
            return shape(round(8, function(u, k) { return w / 2 * (k % 2 ? 0.2 : 1) }), { x: x, y: y, angle: turn, fill: "#fffdf2", glow: c.glow })
        }
        return { parts: [dome(1.96, { gradient: ["#3a2f66", "#0f0b22"], shade: "chrome" }), ring(1.98, 0.95, { fill: c.light, glow: c.glow }),
                         arc(1.7, 0.94, 105, 170, { fill: "#ffffff", opacity: 0.7 }),
                         spark(0.72, 0.74, 0.6, 12), spark(-0.9, 0.36, 0.34, 30), spark(-0.52, -0.86, 0.42, 0)],
                 room: 1.3, tall: 1.05, wide: 1.05, symbol: { fill: "#fffdf2", glow: c.glow } }
    },
    // An engine's mouth.
    engine: function(c) {
        return { parts: [plate(2, { material: c.trim, shade: "chrome" }), ring(1.78, 0.84, { fill: c.light, glow: c.glow }), ring(1.46, 0.93, { material: c.trim }),
                         dome(1.36, { gradient: ["#16324f", "#04080e"], shade: "chrome" })],
                 room: 1.28, symbol: { fill: c.light, glow: c.glow } }
    }
}
// A stretch of an elliptic ring.
function band(rx, ry, ix, iy, from, to) {
    const out = [], back = []
    for (let k = 0; k <= 24; ++k) {
        const a = (from + (to - from) * k / 24) * Math.PI / 180
        out.push([Math.cos(a) * rx, Math.sin(a) * ry])
        back.unshift([Math.cos(a) * ix, Math.sin(a) * iy])
    }
    return out.concat(back)
}
// A leaf of the tree's, `long` (`c.leafy`: its share where there is less
// room), hanging by its stalk from (x, top).
const leafWidths = { oak: 0.733, round: 0.757, plane: 0.972, vine: 0.884, ivy: 1.104 }
function leafOf(c, long, x, top, angle) {
    const a = (angle || 0) * Math.PI / 180, h = long * (c.leafy || 1)
    return box(leafWidths[c.leaf] * h, h, { x: x + Math.sin(a) * h / 2, y: top - Math.cos(a) * h / 2, angle: angle || 0,
                                            material: { id: c.leaf + "-leaf", fit: true, cut: true } })
}
// What a tree's button or leaf hangs by: its stalk, and on a trunk, which it
// lies on, a twig (a plait of vines, holding it, has enough of its own).
function twig(c) {
    const wood = c.bark || c.made, top = c.stalk
    if (c.lies && c.plaited) return []
    return (c.lies ? [{ kind: "branch", x: 1.2, y: top + 0.34, angle: -98, length: 2.2, width: 0.24, tip: 0.1, bend: -12, wobble: 0.35,
                        material: wood, twig: true }] : [])
        .concat({ kind: "branch", x: 0, y: top + 0.12, angle: 180, length: top - 0.8, width: 0.13, tip: 0.1, bend: 6, material: wood, twig: true })
}

// ---- What each decoration has ---------------------------------------------

const gold = { id: "polished-gold" }, silver = { id: "silver" }, platinum = { id: "brushed-platinum" }
const blackMetal = { id: "black-metal" }, copper = { id: "polished-copper" }
function hull(tint) { return { id: "hull-metal", tint: tint } }
// The round pieces a decoration has at both its ends already: the buttons
// take their place.
const endLamps = { at: "both", kinds: ["ellipse", "lens", "ring", "arc"] }
// A trunk's roots where they hang.
const roots = { at: "start", kinds: ["branch"] }

const looks = {
    // Science fiction and alien craft
    "alien-pods-green": ["cell"], "alien-pods-white": ["cell", { ground: "#10222b" }], "alien-pods-black": ["cell"],
    "hex-hive": ["cell", { ground: "#2a1a04" }],
    "alien-legend": ["claws", { horn: "#a9c3d6" }], "alien-talon": ["claws", { horn: "#8d9a86" }],
    "obsidian-shard": ["shard", { broken: true, cut: true, symbol: { fill: "#ffffff", glow: "#c9d4ff" } }], "honey-onyx-talon": ["claws", { horn: "#f0d48c", ground: "#2a1605" }],
    "dragon-scale": ["claws", { horn: "#e2cfa8", ground: "#1d0705" }],
    "alien-area": ["frame"], "cyber-frame": ["frame"], "starship-light-table": ["dial", { ground: "#0b1624", solid: true }],
    "starship-console-amber": ["dial", { ground: "#1a1208", solid: true }], "starship-tactical": ["dial", { ground: "#05080b" }], "alien-hud": ["dial", { ground: "#020c14" }],
    "holo-rail": ["dial"], "alien-vents": ["turbine", { trim: hull("#7a8590") }], "alien-core": ["reactor", { trim: blackMetal }],
    "neon-grid": ["neon"], "mecha-plate": ["bolted"], "circuit-trace": ["chip"], "quantum-wave": ["atom"],
    "plasma-conduit": ["reactor", { trim: blackMetal }], "iridescent-shell": ["slab", { trim: silver, ground: "#1c1033" }],
    "alien-darkstar": ["bolted", { made: blackMetal }], "collective-hull": ["frame", { made: { id: "black-metal", tint: "#7d8a80" }, ground: "#070c08" }],
    // Starships
    "starship-console": ["key"], "starship-bridge": ["key"], "starship-alert": ["key"], "starship-deck": ["key"],
    "starship-hull": ["port", { trim: silver }], "starship-warp": ["port", { trim: hull("#8fa0b4") }], "starship-saucer": ["port", { trim: silver }],
    "starship-battle": ["port", { trim: { id: "battle-plates" } }], "starship-deckplate": ["bolted", { made: { id: "perforated-deck" } }],
    "warp-nacelle": ["engine", { trim: hull("#d4d9e0"), light: "#ff5a3c", glow: "#ff3b1f" }],
    "star-cruiser-hull": ["engine", { trim: hull("#b8bec6"), light: "#8fd8ff", glow: "#4fb4ff" }],
    "starship-viewport": ["port", { trim: hull("#c3c9d0"), light: "#8fd8ff", glow: "#4fb4ff", at: "both", s: 0.6, instead: { at: "any", kinds: ["lens", "box"], w: 0.75 } }],
    "raptor-hull": ["head", { grows: true, at: "middle", eyes: "#ff3b1f", instead: { at: "middle", kinds: ["ellipse", "lens", "ring", "trapezoid"] } }],
    "starship-red-core": ["lamp", { trim: silver, at: "both", s: -0.2, instead: endLamps }],
    "starship-biomech": ["lamp", { trim: silver, at: "both", s: -0.4, instead: endLamps }],
    "starship-command-deck": ["lamp", { trim: silver, at: "both", s: 0.2, instead: endLamps }],
    "alien-invader-chrome": ["lamp", { trim: silver, ground: "#04101c", at: "both", s: -0.4, instead: endLamps }],
    "alien-green-gauges": ["dial", { ground: "#050806", at: "both", s: -0.5, instead: endLamps }],
    "alien-vortex": ["vortex", { at: "both", s: -0.9, instead: endLamps }],
    "alien-chassis-lunar": ["lamp", { trim: silver, at: "both", instead: { at: "end", kinds: ["capsule"] } }],
    "alien-chassis-dark": ["lamp", { trim: blackMetal, at: "both", instead: { at: "end", kinds: ["capsule"] } }],
    // Energy
    "laser-gate": ["port", { trim: blackMetal, at: "both", s: -0.45 }], "plasma-arc": ["electrode", { trim: platinum, at: "both", s: -0.45, instead: endLamps }],
    "force-field": ["emitter", { at: "both", s: 0.55, instead: endLamps }],
    // Magic
    "wizard-arches": ["window", { trim: gold }], "gothic-cathedral": ["window", { trim: silver, glass: ["#5c7cff", "#e0455a", "#ffd25a"] }],
    "ruby-cathedral": ["window", { trim: gold, glass: ["#ff4060", "#ffb0b8"], ground: "#25060c" }], "emerald-arches": ["window", { trim: gold, glass: ["#38e08c", "#b8ffd8"], ground: "#04180e" }],
    "black-marble-cathedral": ["window", { trim: silver, glass: ["#ffffff", "#9fb4ff"] }],
    "wizard-emerald": ["crest", { trim: silver }], "wizard-scarlet": ["crest", { trim: gold }], "wizard-sapphire": ["crest", { trim: copper }],
    "crimson-gold-banner": ["crest", { trim: gold, at: "both" }], "emerald-silver-banner": ["crest", { trim: silver, at: "both" }],
    "sapphire-bronze-banner": ["crest", { trim: copper, at: "both" }], "amber-black-banner": ["crest", { trim: gold, at: "both" }],
    "castle-battlement": ["crest", { trim: { id: "hull-metal", tint: "#c8c2b6" }, made: { id: "dark-walnut" } }],
    "spellbook": ["seal"], "gilded-grimoire": ["seal"], "wizards-map": ["seal", { at: "both", s: 0.95 }],
    "magic-wand": ["conjured", { conjures: true, star: 1.1 }], "knotted-wand": ["conjured", { conjures: true }], "racing-broom": ["knob", { trim: gold, instead: { at: "start", kinds: ["capsule", "box"] } }],
    "potion-glass": ["flask"], "starry-night": ["moon", { trim: silver }], "silver-moon": ["moon", { trim: silver, ground: "#14161c", light: "#eef4ff", glow: "#9fb8ff" }],
    "runestone": ["rune"], "runic-stone": ["rune"], "red-jasper-totem": ["rune"], "celtic-knot": ["knot", { trim: gold }],
    "owl-feather": ["eye"], "frost-crystal": ["ice"], "crystal-spire": ["ice"], "gilded-porcelain": ["dish"], "serpent-coil": ["serpent"],
    "floating-candles": ["candle"],
    // Style
    "art-deco": ["sun", { trim: gold }], "steampunk-brass": ["gear", { trim: copper }], "ocean-tide": ["bubble"], "candy-pop": ["sweet"],
    "bamboo-grove": ["cane"], "royal-crown": ["crowned", { trim: gold, ground: "#2f0d5c" }],
    // Trees and vines
    "elven-vine": ["hung", { leaf: "ivy" }], "enchanted-moss": ["hung", { leaf: "round" }], "peridot-vine": ["hung", { leaf: "ivy" }], "moss-agate-grove": ["hung", { leaf: "round" }],
    "twisted-vine": ["hung", { leaf: "ivy" }], "grapevine": ["hung", { leaf: "vine" }], "jungle-liana": ["hung", { leaf: "round" }],
    "oak-branch": ["hung", { leaf: "oak" }], "birch-branch": ["hung", { leaf: "round", pale: true }], "plane-tree-branch": ["hung", { leaf: "plane", pale: true }],
    "mossy-trunk": ["hung", { leaf: "ivy", instead: roots }], "old-oak-trunk": ["hung", { leaf: "oak", instead: roots }], "cedar-log": ["slice", { at: "both", s: 0.1, size: 0.92, instead: { at: "any", kinds: ["ellipse"] } }], "driftwood": ["slice", { at: "both", size: 0.92 }],
    // Stone
    "agate-flow": ["slab", { trim: gold }], "carnelian-band": ["slab", { trim: gold, ground: "#2a0d05" }], "opal-dream": ["slab", { trim: silver, ground: "#20203a" }],
    "chrysocolla-ripple": ["slab", { trim: copper, ground: "#04302c" }], "volcanic-rift": ["lava"], "moroccan-mosaic": ["tile", { trim: gold }],
    "azure-palace": ["tile", { trim: silver, glaze: "#2a5fb8", ground: "#12336e" }], "river-pebbles": ["pebble"],
    "cracked-pillar": ["shard", { broken: true, instead: { at: "end", kinds: ["polygon"] } }], "marble-column": ["rosette", { trim: gold, s: 1.8 }], "white-marble-halo": ["rosette", { trim: gold }], "nero-portoro": ["rosette", { trim: gold, ground: "#0d0c0b" }],
    "broken-concrete-beam": ["shard", { broken: true, carved: "#262421", instead: { at: "end", kinds: ["strut"] }, bars: "#7a3f1d" }],
    // Gold and stones: the family's own (below), but
    "golden-throne": ["crowned", { ground: "#3a0a12" }], "bright-gold-crown": ["crowned", { ground: "#2a0a30" }], "sapphire-crown": ["crowned", { trim: silver, ground: "#0a1a4a", jewel: "#3d6be0" }],
    "citrine-sun": ["sun", { trim: gold, ground: "#3a2403" }], "topaz-rays": ["sun", { trim: gold, ground: "#3a2403" }], "aquamarine-wave": ["bubble", { ground: "#1a8a9c" }],
    "garnet-shard": ["shard", { broken: true, cut: true, symbol: inlay(gold) }],
    "copper-torc": ["coin", { trim: copper, ground: "#2a0f06", at: "both" }]
}
// Those not named above, by their family.
const families = {
    galactic: ["planet"], precious: ["coin"], jewellery: ["jewel"], gem: ["jewel"], alien: ["port", { trim: blackMetal }],
    "sci-fi": ["frame"], skin: ["hatch", { trim: blackMetal, at: "both", size: 1.36 }], starship: ["port", { trim: silver }], magic: ["coin", { trim: gold }], style: ["coin", { trim: gold }]
}
const planetSkies = { "carina-nebula": ["#a8562c", "#ffb27a"], "pillars-of-creation": ["#8a5a34", "#ffd9a0"], "southern-ring-nebula": ["#2f5f92", "#8fd0ff"],
                      "tarantula-nebula": ["#8a3a66", "#ff9fce"], "deep-field": ["#3a3f78", "#ffd890"] }

// What a decoration's buttons are made by: the nature, where they stand
// and the colours and materials they are made of. Null for a blade of light,
// whose hilt holds them, and for no decoration.
function lookOf(decoration) {
    if (!decoration || decoration.hilt || !decoration.contour) return null
    const named = looks[decoration.id] || families[decoration.family] || ["port"]
    const own = named[1] || ({}), colours = decoration.contour.colours || ({})
    const light = colours.light || "#ffffff", made = decoration.material || null
    const metal = made && ["precious", "jewellery"].indexOf(decoration.family) >= 0 ? made : null
    const trim = own.trim || metal || (["gem", "jewellery"].indexOf(decoration.family) >= 0 ? gold : platinum)
    const look = Object.assign({ at: "start", size: 2.4, light: light, accent: colours.accent || light, edge: colours.edge, body: colours.body || "#10141a",
                                 made: made || trim, stone: made || { id: "diamond" }, k: 0 }, own, { nature: named[0], trim: trim })
    look.glow = own.glow || (own.light ? own.light : light)
    if (planetSkies[decoration.id]) Object.assign(look, { sky: planetSkies[decoration.id][0], accent: planetSkies[decoration.id][1], glow: planetSkies[decoration.id][1] })
    if (look.nature === "hung" || look.nature === "slice") {
        look.exact = true
        look.grows = look.nature === "hung"
        look.plaited = (decoration.contour.lines || []).some(function(line) { return line.kind === "plait" })
        look.size = (own.size || 0.9) * 2 * woodHalf(decoration)
    }
    const scroll = (decoration.contour.lines || []).find(function(line) { return line.kind === "spiral" && !line.at })
    if (scroll) Object.assign(look, { scrolled: scroll, exact: true, grows: false, at: own.at || "both", size: 1.2 * scroll.size })
    if (look.conjures) look.light = look.glow = light === "#ffffff" ? "#ffe6a8" : light
    if (look.broken) Object.assign(look, { exact: true, size: 1.9 })
    if (look.s === undefined) look.s = (look.grows ? 1.3 : 0.85) * look.size / 2
    return look
}

// Half how thick a branch, a trunk or a plait of vines is, in half-widths.
function woodHalf(decoration) {
    const contour = decoration.contour, plait = (contour.lines || []).find(function(line) { return line.kind === "plait" })
    return Math.max(0.5, plait ? plait.amp + plait.width / 2 : Math.min(1.1, Number((contour.outer || ({})).base) || 1))
}

// A drawing whose panel is over it, turned to stand `out` of that instead (a
// way across the screen, y down it), `flip` the other way round.
function standing(out, along) {
    const turn = Math.atan2(out.x, out.y)
    return { turn: turn, flip: Math.cos(turn) * along.x - Math.sin(turn) * along.y < 0 }
}
function turnedBy(own, stands) {
    const sign = stands.flip ? -1 : 1, x = sign * (own.x || 0), y = own.y || 0, cos = Math.cos(stands.turn), sin = Math.sin(stands.turn)
    const angle = sign * (own.angle || 0), degrees = stands.turn * 180 / Math.PI
    return Object.assign({}, own, { x: x * cos - y * sin, y: x * sin + y * cos }, own.kind === "branch"
        ? { angle: angle - degrees, bend: sign * (own.bend || 0) } : { angle: angle + degrees })
}

// What shines behind a dark picture: the look's light, paler.
function backing(light) {
    const hex = /^#[0-9a-fA-F]{6}/.test(String(light)) ? String(light) : "#ffffff"
    return "#" + [1, 3, 5].map(function(k) {
        return Math.round(0.4 * parseInt(hex.slice(k, k + 2), 16) + 0.6 * 235).toString(16).padStart(2, "0") }).join("")
}
// One button's drawing, `kind` as DecorationScene.isPiece has it: its parts,
// the icon in the middle of them. `empty`: the place a tree has a leaf in.
function drawn(look, piece, k) {
    const c = Object.assign({ stalk: 1.3 }, look, { k: k })
    const grown = function(parts) { return look.stands ? parts.map(function(p) { return turnedBy(p, look.stands) }) : parts }
    if (!piece) {
        return { parts: grown(twig(c).concat(leafOf(c, Math.min(2.4, 2.2 / leafWidths[look.leaf]), 0, c.stalk))), tall: 1.5, wide: 1.3, drop: 0 }
    }
    const made = shapes[look.nature](c), kind = String(piece.kind || "light")
    const at = { x: made.x || 0, y: made.y || 0 }, own = grown(made.parts)
    const plain = kind === "light" || kind === "dark", symbol = kind === "symbol" || kind === "shape"
    // A picture lies on a plate it stands out from, in the nature's own
    // colour where that does.
    if (plain) own.push(plate(made.room * 0.98, Object.assign({ fill: kind === "light" ? "#dfe5ee" : "#16191f" }, at)))
    // One of the viewer's own is to be seen as on the desktop: as large as the
    // plate allows, over its rim if it is a disc itself, and a dark one with
    // light behind it.
    const size = symbol || plain ? made.room * (symbol ? 0.78 : 0.76) : kind === "round" ? made.room
        : Math.min(1.84, made.room * (piece.disc ? 1.24 : 1.36))
    if (piece.dark && !symbol && !plain && !piece.disc)
        own.push(plate(made.room * 1.02, Object.assign({ w: made.room * 1.1, gradient: [backing(c.light), c.body || "#10141a"] }, at)))
    // Whatever the panel is like under it, it lies level: its widest part does,
    // and the others on that.
    const base = own.findIndex(function(p) { return !p.twig && !(p.opacity < 1) && (p.w >= 1.3 || (p.kind === "polygon" && p.points.length > 7 && !p.x)) })
    if (base >= 0) own[base] = Object.assign({ lift: 0.3 }, own[base])
    own.push(Object.assign(part("icon", size, size, at), kind === "round" ? { r: size / 2 } : ({}), { pieceKind: kind, dark: piece.dark === true, symbol: symbol ? made.symbol : undefined }))
    return Object.assign({ tall: 1, wide: 1, drop: 0 }, made, { parts: own })
}
// A part of a button drawn `scale` as large, standing at `place` on the band.
// (`trim`: the look's metal, polished as jewellery is photographed.)
function seated(own, scale, place, drop, trim) {
    const times = function(value) { return value === undefined ? undefined : value * scale }
    const result = Object.assign({}, own, place, { upright: true, z: "front", dx: times(own.x || 0) + (place.aside || 0), dy: times((own.y || 0) - drop) })
    delete result.x
    delete result.y
    if (trim && own.material === trim) result.gleam = 1.8
    // No light of what lies under it shines through what gives none itself.
    if (!own.glow && !(own.opacity < 1)) result.covers = true
    for (const key of ["w", "h", "r", "chamfer", "width", "length", "tip", "bevel"]) if (own[key] !== undefined) result[key] = own[key] * scale
    if (own.points && own.points.length !== undefined && own.kind === "polygon")
        result.points = own.points.map(function(p) { return [p[0] * scale, p[1] * scale] })
    return result
}

// ---- On the decoration ----------------------------------------------------

// From the middle of one button to the next one's, for buttons with this
// radius standing beside each other, or one over the other (`down`).
function stepOf(own, radius, down) { return ((down ? 1 + own.tall : 2 * Math.max(1, own.wide)) + 0.14) * radius }
// How far off the panel's middle one that grows stands, and what it grows on:
// `room` is how far the bar reaches that way.
function growth(decoration, look, room) {
    if (look.nature === "head") {
        const own = Math.max(0.3, Math.min(1.9, 0.57 * room)), hangs = Math.min(room - own, 1.15 + 0.75 * own)
        return { own: own, hangs: hangs, stalk: (hangs - 0.7) / own }
    }
    const own = Math.max(Math.min(look.size / 2, 0.9 * room), 0.62 * room), wood = woodHalf(decoration), hangs = Math.max(0, Math.min(wood + 0.22 + own, room - own))
    return { own: own, hangs: hangs, stalk: Math.max(1.3, (hangs - wood) / own), lies: hangs < wood + 0.9 * own }
}

// Which of the buttons stand at which end or in the middle: [{ at, pieces }],
// the first of each the outermost. `hiltHold`, the viewer's choice, "together"
// or "both", else the look's own way: side by side where the panel starts,
// which is its end with `hiltEnd` "end", or the launcher at that one and the
// power button at the other.
function placesFor(look, pieces, choices) {
    const end = choices.hiltEnd === "end" && pieces.length > 0, asked = String(choices.hiltHold || "")
    const at = asked === "together" ? (look.at === "both" ? "start" : look.at) : asked === "both" ? "both" : look.at
    const numbered = pieces.map(function(piece, k) { return { piece: piece, k: k } })
    if (at === "middle") return [{ at: "middle", pieces: numbered }]
    if (at !== "both") return [{ at: end ? "end" : "start", pieces: numbered }]
    const buttons = numbered.filter(function(each) { return each.piece.button === true })
    return [{ at: end ? "end" : "start", pieces: numbered.filter(function(each) { return each.piece.button !== true }) },
            { at: end ? "start" : "end", pieces: buttons }]
}

// The decoration with a bar's launcher and power button on it
// (`choices.hiltPieces`, as DecorationScene.withPieces takes them, null
// outside a bar): `hilt` then says where they stand, as a blade of light's
// does, with `hold` how far in from each end they reach, in half-widths.
// `choices.room`: how far the bar reaches from its line either way, in
// half-widths of the band; `choices.out`: which way the screen is from it;
// `choices.down`: the bar runs down the screen.
function put(decoration, choices) {
    const look = lookOf(decoration), pieces = choices && choices.hiltPieces
    if (!look || !pieces) return decoration
    const room = choices.room || { out: 1.6, in: 1.6 }, half = Math.max(0.3, (look.broken || look.grows ? Math.min(Number(room.out), Number(room.in))
        : (Number(room.out) + Number(room.in)) / 2) - 0.02)
    const down = choices.down === true, out = choices.out || { x: 0, y: -1 }
    if (look.conjures) return conjuring(decoration, look, pieces, choices)
    const places = placesFor(look, pieces, choices), parts = [], told = [], hold = { start: null, end: null }, beyond = { start: 0, end: 0 }
    // Scrolls are as large as the bar has room for: their highest is 1.08 of
    // their size from the band's line, what curls back 0.66.
    const longer = { start: 0, end: 0 }, curledTo = function(reach) {
        return look.scrolled ? Math.max(look.scrolled.size, (Number(reach) - 0.02 - look.scrolled.width) / 1.08) : 0 }
    const curl = { out: curledTo(room.out), in: curledTo(room.in) }
    if (look.scrolled) look.size = Math.max(0.6 * (curl.out + curl.in), 1.4 * half)
    let mouth = 0
    for (const place of places) {
        const list = place.pieces.length ? place.pieces : look.leaf && place.at !== "middle" ? [{ piece: null, k: -1 }] : []
        if (!list.length) continue
        // Along the band, away from where it starts, and into it from its end.
        const along = down ? { x: 0, y: 1 } : { x: 1, y: 0 }, sign = place.at === "end" ? -1 : 1
        const into = { x: sign * along.x, y: sign * along.y }
        const grown = look.grows ? growth(decoration, look, Number(room.out)) : null
        if (grown) Object.assign(look, grown, { stands: standing(out, into) })
        else if (look.scrolled && look.leaf) Object.assign(look, { stalk: 1.3, leafy: 0.75, stands: standing({ x: -into.x, y: -into.y }, { x: into.y, y: into.x }) })
        const drawings = list.map(function(each) { return { own: drawn(look, each.piece, Math.max(0, each.k)), k: each.k } })
        const tall = Math.max.apply(null, drawings.map(function(d) {
            return grown ? 1 : down ? Math.max(1, d.own.wide) : (d.own.tall + 1) / 2 + Math.abs((d.own.tall - 1) / 2 - d.own.drop) }))
        const radius = grown ? grown.own : look.exact ? Math.min(Math.max(look.size / 2, 0.62 * half), half / tall) : Math.min(Math.max(look.size / 2, 0.74 * half), half / tall)
        const first = drawings[0].own, upright = down && !look.stands, step = stepOf(first, radius, upright), more = (list.length - 1) * step
        const wide = (upright ? 1 : Math.max(1, first.wide)) * radius
        // In the bar's middle, where the look's own line runs beside that.
        const middle = grown || look.broken ? 0 : (Number(room.out) - Number(room.in)) / 2
        // Past the panel's end, or on it.
        const s = look.broken ? -0.25 - wide - more : look.scrolled ? -0.2 - wide - more : look.s * radius / (look.size / 2), front = [], under = []
        drawings.forEach(function(d, n) {
            const at = place.at === "middle" ? n * step - more / 2 : s + n * step
            const drop = grown ? out.y * grown.hangs : (down ? 0 : d.own.drop * radius) + out.y * middle
            const aside = grown ? out.x * grown.hangs : out.x * middle
            for (const each of d.own.parts) {
                const part = seated(each, radius, { at: place.at, s: at, button: true, aside: aside }, drop / radius, look.trim)
                if (d.k >= 0) part.piece = d.k
                if (each.twig) under.push(part)
                else front.push(part)
            }
            if (d.k >= 0) told[d.k] = { at: place.at, s: at, size: 2 * radius, drop: drop, aside: aside }
        })
        // Pieces of concrete still hang on the bars in it.
        if (look.bars) for (const t of [0.5, 0, -0.5])
            for (let n = 0; n <= drawings.length; ++n)
                under.push({ kind: "strut", at: place.at, width: 0.1, fill: look.bars, stroke: "#3b1a08",
                             from: [n < drawings.length ? s + n * step - 0.75 * radius : 1.2, t],
                             to: [n > 0 ? s + (n - 1) * step + 0.75 * radius : s - 1.35 * radius - 0.2 * t, n > 0 ? t : t * 1.24 - 0.05] })
        for (const part of under.concat(front)) parts.push(part)
        if (place.at === "middle") mouth = more / 2 + (0.1 * radius + wide)
        else {
            hold[place.at] = look.broken ? 0.8 : look.scrolled ? 0.3 : s + more + wide + (look.leaf ? 0.2 : 0.1) * radius
            beyond[place.at] = Math.max(0, wide - s)
            // What does not fit under the curls has them past it.
            longer[place.at] = tall * radius + 0.1 > Math.min(0.66 * curl.out - middle, 0.66 * curl.in + middle)
                ? Math.max(0, wide - s + 0.1 - 0.5 * Math.min(curl.out, curl.in)) : more
        }
    }
    const hilt = { at: places.length > 1 ? "both" : places[0].at, handle: true, mouth: mouth, hold: hold, past: beyond, pieces: told,
                   drawn: parts.length > 0 }
    if (!parts.length) return Object.assign({}, decoration, { hilt: hilt })
    const taken = places.filter(function(place) { return place.pieces.length > 0 || look.leaf }).map(function(place) { return place.at })
    const worn = look.broken && taken.indexOf("start") >= 0 ? otherWay(decoration, taken.indexOf("end") >= 0) : decoration
    return Object.assign({}, worn, {
        hilt: hilt,
        contour: Object.assign({}, worn.contour, {
            launcher: undefined,
            // The scrolls reach round all that stand within them.
            lines: !look.scrolled ? worn.contour.lines : worn.contour.lines.map(function(line) {
                return line.kind === "spiral" ? Object.assign({}, line, { longer: longer, size: curl.out, innerSize: curl.in }) : line }),
            parts: without(worn.contour.parts || [], look.instead && Object.assign({}, look.instead,
                look.broken ? { at: "any" } : ({})), taken).concat(parts) })
    })
}
// A look the other way round, or with what it has at its end at both.
function otherWay(decoration, both) {
    const contour = decoration.contour, ends = contour.ends || ({}), other = { start: "end", end: "start" }
    const side = function(own) { return own && own.taper && !both ? Object.assign({}, own, { taper: own.taper.slice().reverse() }) : own }
    return Object.assign({}, decoration, {
        contour: Object.assign({}, contour, {
            outer: side(contour.outer), inner: side(contour.inner),
            ends: ends.end ? { start: ends.end, end: both ? ends.end : ends.start } : ends,
            parts: (contour.parts || []).filter(function(part) { return !both || part.at !== "start" }).map(function(part) {
                return !other[part.at] ? part : Object.assign({}, part, { at: both ? "both" : other[part.at] }) })
        })
    })
}
// A wand in a bar: its light, at its tip, is the one button there is, and
// slides to the panel's other end with the tip.
function conjuring(decoration, look, pieces, choices) {
    const at = choices.hiltEnd === "end" && pieces.length > 0 ? "start" : "end", s = -0.2
    const hold = { start: null, end: null }, past = { start: 0, end: 0 }
    if (pieces.length) {
        hold[at] = 0.5
        past[at] = 0.75
    }
    const hilt = { at: "both", handle: true, conjures: true, mouth: 0, hold: hold, past: past, drawn: pieces.length > 0,
                   pieces: pieces.map(function() { return { at: at, s: s, size: 1.5, drop: 0, aside: 0 } }) }
    if (!pieces.length) return Object.assign({}, decoration, { hilt: hilt })
    const worn = at === "start" ? otherWay(decoration, false) : decoration
    const star = look.star ? [{ kind: "star", at: at, s: s, w: look.star, h: look.star, points: 4, hole: 0.18, fill: "#fffbe6", glow: look.glow, z: "front" }] : []
    // The light the buttons come out of is a small sharp star.
    const parts = (worn.contour.parts || []).concat(star).map(function(part) {
        return part.kind === "star" && part.at === at ? Object.assign({}, part, { gain: 1.6 }) : part })
    return Object.assign({}, worn, { hilt: hilt, contour: Object.assign({}, worn.contour, { parts: parts }) })
}
// On a bar drawn as a complete theme's skin (DecorationCatalogue.skin) they
// stand in the middle of its end pieces, `cap` half-depths of the bar long, and
// what stands on the bar starts `content` half-depths in: as `put` has it, but
// they are drawn over the skin, not as parts of it.
function onSkin(skin, cap, content, choices) {
    const look = lookOf(skin), pieces = choices && choices.hiltPieces || [], told = []
    const step = stepOf(shapes[look.nature](Object.assign({ k: 0 }, look)), look.size / 2, false), hold = { start: null, end: null }
    const places = placesFor(look, pieces, choices || ({}))
    for (const place of places) {
        place.pieces.forEach(function(each, n) {
            told[each.k] = { at: place.at, s: cap / 2 + n * step, size: look.size, drop: 0, aside: 0 } })
        if (!place.pieces.length) continue
        const reach = cap / 2 + (place.pieces.length - 1) * step + look.size / 2
        hold[place.at] = place.pieces.length > 1 ? Math.max(content, reach + 0.15) : content
    }
    return { at: places.length > 1 ? "both" : places[0].at, handle: true, skin: skin.id, mouth: 0, hold: hold, past: { start: 0, end: 0 },
             drawn: pieces.length > 0, pieces: told }
}
// The decoration's own parts but those the buttons take the place of, which
// stay at an end that has none.
function without(parts, instead, taken) {
    if (!instead) return parts
    const kept = []
    for (const part of parts) {
        const his = (instead.at === "any" ? ["both", "start", "end"].indexOf(part.at) >= 0 : part.at === instead.at)
            && instead.kinds.indexOf(part.kind) >= 0 && !(instead.w > 0 && Number(part.w) > instead.w) && !(part.on && instead.at === "both")
        if (!his) { kept.push(part); continue }
        if (part.at !== "both") {
            if (taken.indexOf(part.at) < 0) kept.push(part)
            continue
        }
        for (const end of ["start", "end"]) if (taken.indexOf(end) < 0) kept.push(Object.assign({}, part, { at: end }))
    }
    return kept
}
// The same look for the buttons that come out of one on the panel, which have
// nothing to hold to there but each other.
function looseLook(decoration) {
    const look = lookOf(decoration)
    return look ? Object.assign(look, { loose: true }) : null
}
// How far apart the middles of the buttons coming out of one of this radius
// are, `down` (or up) the screen or across it.
function outStep(decoration, radius, down) {
    const look = looseLook(decoration)
    return look ? stepOf(drawn(look, { kind: "symbol" }, 1), radius, down) : 0
}
// Whether a wand's light makes them.
function conjures(decoration) {
    const look = lookOf(decoration)
    return look !== null && look.conjures === true
}
// The buttons that come out of the one on the panel, alone, as
// DecorationScene.buttonsOut has them: along a path from the middle of that
// one, as large as it (`choices.hiltRadius`, in half-widths). Each holds to the
// one before it, but those a wand makes, pieces broken off, and one that stands
// on the panel by itself (`choices.hiltApart`).
function comingOut(decoration, choices) {
    const look = looseLook(decoration), buttons = choices && choices.hiltButtons || [], radius = Number(choices && choices.hiltRadius)
    if (!look || !buttons.length || !(radius > 0)) return decoration
    const parts = [], step = outStep(decoration, radius, choices.down === true)
    const wood = look.nature === "hung" || look.nature === "slice"
    const holds = choices.hiltApart ? null : look.bars ? { h: 0.14 * radius, fill: look.bars } : look.conjures || look.broken ? null
        : { h: 0.34 * radius, material: wood ? look.made : look.trim, shade: "cylinder" }
    if (holds) buttons.forEach(function(button, k) {
        parts.push(Object.assign({ kind: "box", at: "start", s: (k + 0.5) * step, w: step, align: "centre", z: "front" }, holds))
    })
    buttons.forEach(function(button, k) {
        for (const each of drawn(look, button, k + 1).parts)
            parts.push(Object.assign(seated(each, radius, { at: "start", s: (k + 1) * step }, 0, look.trim), { piece: k }))
    })
    return { id: decoration.id, contour: { outer: { base: 0.4 }, inner: { base: 0.4 }, body: { fill: "none" }, parts: parts, colours: decoration.contour.colours } }
}
