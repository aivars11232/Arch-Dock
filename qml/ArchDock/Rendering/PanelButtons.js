.pragma library
.import "ContourFrames.js" as Frames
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
// and how far it reaches up, down and to its sides (`tall`, `under`, `wide`;
// 1 unless told) or, of one that lies along the panel, that way (`long`), `drop` lower than its place for what is on top of it.
//
// `looks` says which nature each decoration has and where its buttons stand:
// `at` "both" (the launcher at one end, the power button at the other)
// or "start" (side by side at the panel's start); `s` how far in
// from the band's end the first one's middle is, in half-widths of the band;
// (`fixed`: exactly there, on what the decoration has there, however large
// they are); `size` how wide it is; `instead` which of the decoration's own parts it
// takes the place of (one, or a list); `far` where they are on what the look has past its far
// end (a broom's brush): `s` how far out the middle of them is, `most` half as
// wide as one may be there, `other` the nature of one at its other end, `cap`
// how far in what the look has there reaches, with none on it. Such
// a look is turned to have that where they are wanted, as a wand is. A button that `grows` grows out of the panel into the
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
function inlay(metal) { return { fill: metalLight[metal.id] || "#ffdf8a", shine: 0.45, metal: metal.id } }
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
                 clear: 0.95, room: 1.5, symbol: { fill: c.light, glow: c.glow } }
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
                 room: 1.14, tall: 1.14, under: 1.12, wide: 1.14, symbol: { fill: c.light, glow: c.glow } }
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
                 clear: 0.96, room: 1.4, symbol: { fill: c.light, glow: c.light } }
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
                 clear: c.solid ? 0 : 0.97, room: 1.24, symbol: { fill: c.light, glow: c.glow } }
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
        return { parts: [part("capsule", 2.5, 1.72, { fill: "#050505" }), part("capsule", 2.3, 1.52, { material: { body: true, tint: c.accent, swatch: c.swatch } })],
                 room: 1.3, wide: 1.25, tall: 0.86, under: 0.86, symbol: { fill: "#0a0a0a" } }
    },
    // A crest: a shield in the house's colours, edged in its metal.
    crest: function(c) {
        const outline = function(w, h) {
            return mirrored([[0, 1.0 * h], [0.42 * w, 0.9 * h], [0.94 * w, 1.0 * h], [0.97 * w, 0.42 * h], [0.9 * w, -0.12 * h],
                             [0.68 * w, -0.56 * h], [0.36 * w, -0.88 * h], [0, -1.12 * h]])
        }
        return { parts: [shape(outline(1, 1), { material: c.trim, shade: "chrome" }), shape(outline(0.84, 0.85), { material: c.made }),
                         shape(outline(0.8, 0.81), { fill: c.ground || "#00000055", opacity: 0.35 })],
                 room: 1.22, y: 0.1, under: 1.12, symbol: inlay(c.trim) }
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
                 room: 1.32, y: 0, under: 1.12, symbol: inlay({ id: "gold-leaf" }) }
    },
    // The gold cap of a broom's handle, grown to hold the icon: it lies along
    // the handle, which has a thin ring of the same before it.
    pommel: function(c) {
        const on = function(away, own) { return Object.assign(own, c.down ? { x: 0, y: -away, angle: 90 } : { x: away, y: 0 }) }
        return { parts: [on(1.5, box(0.13, 0.6, { r: 0.05, material: c.trim, shade: "chrome" })),
                         on(0, part("capsule", 2.6, 2, { material: c.trim, shade: "chrome" })),
                         plate(1.62, { fill: "#2a1c0c" }), plate(1.5, { material: c.made })],
                 room: 1.4, wide: c.down ? 1 : 1.3, long: 1.56, symbol: inlay(c.trim) }
    },
    // The end of a turned handle, seen end on, in its ferrule.
    knob: function(c) {
        return { parts: [plate(2, { material: c.trim, shade: "chrome" }), dome(1.78, { material: c.made, shade: "chrome" }),
                         ring(1.46, 0.93, { fill: "#00000066" })],
                 room: 1.36, symbol: inlay(c.trim) }
    },
    // A round flask of potion, corked.
    flask: function(c) {
        // Filled to over the symbol, and dark enough for that to be read.
        const level = function(u) { return 0.56 + 0.035 * Math.sin(u * 9) }, side = 0.86 * Math.cos(0.7)
        const liquid = []
        for (let k = 0; k <= 20; ++k) { const x = side * (k / 10 - 1); liquid.push([x, level(x)]) }
        const surface = liquid.concat(liquid.slice().reverse().map(function(p) { return [p[0], p[1] - 0.06] }))
        for (let k = 0; k <= 32; ++k) { const a = 0.7 - (Math.PI + 1.4) * k / 32; liquid.push([Math.cos(a) * 0.86, Math.sin(a) * 0.86]) }
        return { parts: [box(0.4, 0.34, { y: 1.18, r: 0.06, material: { id: "pine-wood" } }),
                         box(0.5, 0.4, { y: 0.98, r: 0.05, fill: "#cfeee4", opacity: 0.55, shade: "chrome" }),
                         box(0.72, 0.13, { y: 1.06, r: 0.06, fill: "#e4fff6", opacity: 0.8, shade: "chrome" }),
                         dome(1.98, { fill: "#0e4a3c", opacity: 0.85, shade: "chrome" }), shape(liquid, { gradient: ["#10a06c", "#04402c"], opacity: 0.92, shade: "chrome" }),
                         shape(surface, { fill: "#7ff0c4", opacity: 0.85 }),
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
                 room: 1.3, x: 0.16, ball: 0.16, symbol: { fill: c.light, glow: c.glow } }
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
        return Object.assign(coin, { tall: 1.7, drop: 0.34, meets: true })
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
                 clear: 0.96, room: 1.34, tall: 1.02, wide: 1.08, symbol: { fill: "#ffffff", glow: "#9be8ff" } }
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
    // The same hanging as a leaf does, among the leaves: from a shoot of the
    // tree's, or, among vines (`c.stalk`), from what is over it.
    hung: function(c) {
        const own = shapes.slice(c)
        if (c.loose) return own
        const hangs = c.wood ? shootOf(c, true) : [stalkOf(c), leafOf(c, 1.5, -0.8, c.stalk + 0.1, -26), leafOf(c, 1.26, 0.86, c.stalk + 0.16, 34)]
        own.parts = hangs.concat(own.parts)
        return Object.assign(own, { tall: 1.5, wide: 1.3 })
    },
    // A raptor's eye, the hull itself growing into its head, or with that round
    // it where it comes out of another (`c.loose`).
    head: function(c) {
        const eye = [ring(1.8, 0.84, { material: { id: "black-metal" }, shade: "chrome" }), ring(1.62, 0.92, { fill: c.eyes, glow: c.eyes }), dome(1.5, { fill: "#160807", shade: "chrome" })]
        return { parts: c.loose ? [part("ellipse", 2, 2.02, { material: c.made, shade: "dome" })].concat(eye) : eye,
                 room: 1.34, symbol: { fill: c.light, glow: c.glow } }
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
        return { parts: [crumb(1, -0.8, 0.17, 0.2), crumb(-1.04, -0.86, 0.13, 0.6), crumb(1.06, 0.84, 0.1, 0.1)].concat(stone),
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
        return { parts: [part("ring", 2.7, 1.0, { hole: 0.8, angle: 16, fill: c.accent, glow: c.glow, opacity: 0.8 }),
                         dome(1.72, { gradient: [c.sky || "#33406e", "#05070f"], shade: "chrome" }),
                         shape(band(1.35, 0.5, 1.08, 0.4, 196, 344), { angle: 16, fill: c.accent, glow: c.glow, opacity: 0.95 })],
                 room: 1.3, wide: 1.36, tall: 0.92, y: 0.08, sign: { size: 0.86, y: 0.2 }, symbol: { fill: "#ffffff", glow: c.glow } }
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
                 room: 1.34, tall: 1.7, drop: 0.34, floats: true, symbol: { fill: "#6d4310" } }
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
// How far along the tree beside its button a shoot comes out of it.
const shootFrom = 1.6
const leafWidths = { oak: 0.733, round: 0.757, plane: 0.972, vine: 0.884, ivy: 1.104 }
// Where it is held by its stalk in its picture, across that and down it: near
// that's end, a long thin one at the leaf.
const leafStems = { oak: [0.405, 0.03], round: [0.455, 0.03], plane: [0.493, 0.28], vine: [0.482, 0.3], ivy: [0.516, 0.135] }
function leafOf(c, long, x, top, angle) {
    const a = (angle || 0) * Math.PI / 180, h = long * (c.leafy || 1), w = leafWidths[c.leaf] * h, stem = leafStems[c.leaf]
    // (It goes a little way into what it hangs from.)
    const right = (0.5 - stem[0]) * w, down = (0.5 - stem[1]) * h - 0.05
    // (Whatever it hangs over, it lies level: no edge of that shows in it.)
    return box(w, h, { x: x + Math.cos(a) * right + Math.sin(a) * down, y: top + Math.sin(a) * right - Math.cos(a) * down, angle: angle || 0, twig: true, lift: 0.4,
                       hangs: { from: [x, top], long: long }, material: { id: c.leaf + "-leaf", fit: true, cut: true } })
}
// The stalk one hangs by from what is `c.stalk` over it.
function stalkOf(c) {
    return { kind: "branch", x: 0, y: c.stalk + 0.12, angle: 180, length: c.stalk - 0.8, width: 0.13, tip: 0.1, bend: 6, material: c.made, twig: true }
}
// The shoot a tree's button, or its leaf, hangs from, as { x, y, angle, ... }:
// it grew out of the wood (`c.wood`: which way that is, `c.away`: how far its
// middle) beside it and bends over it, twigs of its own with a leaf each. The
// button's stalk is one of them. (`c.icon`: what hangs there is one of the
// panel's icons, bare and as good as square, with `c.room` between it and the one
// before: it grows between the two, each a little differently.)
function shootOf(c, button) {
    const over = c.wood.y > 0, level = c.wood.y === 0, way = level ? -c.wood.x : 1, icon = c.icon === true
    let n = 5
    const vary = function(least, most) { return least + (most - least) * Frames.hash(c.k, n++) }, beside = 1 + Math.min(0.24, c.room / 2)
    const from = level ? [-c.away, icon ? beside + 0.1 : 0.35] : [icon ? -beside : -shootFrom, c.wood.y * c.away]
    const to = icon ? [vary(0.2, 0.5), over ? vary(1.2, 1.3) : vary(1.26, 1.4)] : [0.5, over ? 1.3 : 1.26]
    const dx = to[0] - from[0], dy = to[1] - from[1], chord = Math.atan2(dx, dy) * 180 / Math.PI
    let limb = null, spine = null, best = null
    // An arc from there to here, as straight as leaves the button free.
    const clear = function(p) { return (icon ? Math.pow(Math.pow(p[0], 4) + Math.pow(p[1], 4), 0.25) : Math.hypot(p[0], p[1]) - 0.04) - 1 - p[2] / 2 }
    for (let k = 0; k <= 12; ++k) {
        const angle = over ? chord + 34 - 5 * k : chord - 20 - 5 * k, half = (chord - angle) * Math.PI / 180
        limb = { kind: "branch", x: from[0], y: from[1], angle: angle, bend: 2 * (chord - angle), width: icon ? Math.max(0.15, Math.min(0.32, 0.7 * c.room)) : 0.36, tip: 0.1, flare: icon ? 0.2 : 0.3, knots: 0.16,
                 wobble: 0.5, seed: 3 + 4 * c.k, length: Math.hypot(dx, dy) * (Math.abs(half) > 0.01 ? half / Math.sin(half) : 1) }
        spine = Frames.limbRings(limb, 0)[0].spine
        const free = Math.min.apply(null, spine.slice(5).map(clear))
        if (!best || free > best.free + 0.01) best = { free: free, limb: limb, spine: spine }
        if (free > 0) break
    }
    limb = best.limb
    spine = best.spine
    const last = spine.length - 1
    const heading = function(k) {
        const p = spine[Math.max(0, k - 1)], q = spine[Math.min(last, k + 1)]
        return Math.atan2(q[0] - p[0], q[1] - p[1]) * 180 / Math.PI
    }
    const twigs = [{ at: 0.5, angle: over ? 48 : -46, length: 0.5, width: 0.15, tip: 0.07, bend: over ? 20 : -30 },
                   { at: 0.82, angle: -40, length: 0.42, width: 0.12, tip: 0.06, bend: 34 }]
    if (icon) {
        twigs[0].at = vary(0.46, 0.62)
        for (const twig of twigs) Object.assign(twig, { angle: twig.angle * vary(0.7, 1.25), length: twig.length * vary(0.75, 1.15) })
    }
    const size = function(long) { return icon ? long * vary(0.75, 1.1) : long }
    const stem = spine.reduce(function(best, p, k) { return Math.abs(p[0]) < Math.abs(spine[best][0]) ? k : best }, 1)
    const forks = twigs.concat(button ? { at: stem / last, angle: 180 - heading(stem), length: Math.max(0.15, spine[stem][1] - (icon ? 0.5 : 0.86)), width: 0.15, tip: 0.11, bend: 0 } : [])
    const grown = Frames.limbRings(Object.assign({}, limb, { forks: forks }), 1)
    // A leaf hangs from its twig's end, more down than that points.
    const leaf = function(long, own, turn) {
        const p = own[own.length - 1], q = own[own.length - 4], a = Math.atan2(p[0] - q[0], -(p[1] - q[1])) * 180 / Math.PI
        return leafOf(c, long, way * p[0], p[1], way * (turn === undefined ? 0.62 * a : turn))
    }
    const turned = function(own) { return Object.assign({}, own, { angle: way * own.angle, bend: way * own.bend }) }
    return [Object.assign(turned(limb), { x: way * limb.x, wobble: way * limb.wobble, forks: forks.map(turned), material: c.made, twig: true,
                                          grown: true })]
        .concat(leaf(size(0.95), grown[1].spine), leaf(size(button ? 0.7 : 0.8), grown[2].spine),
                button ? leaf(size(0.9), spine, icon ? vary(20, 64) : 42) : leaf(Math.min(2.2, 2 / leafWidths[c.leaf]), spine, 6))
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
    "neon-grid": ["neon"], "mecha-plate": ["bolted", { s: 1.44 }], "circuit-trace": ["chip"], "quantum-wave": ["atom"],
    "plasma-conduit": ["reactor", { trim: blackMetal }], "iridescent-shell": ["slab", { trim: silver, ground: "#1c1033" }],
    "alien-darkstar": ["bolted", { made: blackMetal, s: 1.5 }], "collective-hull": ["frame", { made: { id: "black-metal", tint: "#7d8a80" }, ground: "#070c08" }],
    // Starships
    "starship-console": ["key"], "starship-bridge": ["key"], "starship-alert": ["key"], "starship-deck": ["key"],
    "starship-hull": ["port", { trim: silver }], "starship-warp": ["port", { trim: hull("#8fa0b4") }], "starship-saucer": ["port", { trim: silver }],
    "starship-battle": ["port", { trim: { id: "battle-plates" } }], "starship-deckplate": ["bolted", { made: { id: "perforated-deck" } }],
    "warp-nacelle": ["engine", { trim: hull("#d4d9e0"), light: "#ff5a3c", glow: "#ff3b1f" }],
    "star-cruiser-hull": ["engine", { trim: hull("#b8bec6"), light: "#8fd8ff", glow: "#4fb4ff" }],
    "starship-viewport": ["port", { trim: hull("#c3c9d0"), light: "#8fd8ff", glow: "#4fb4ff", at: "both", s: 0.6, fixed: true, instead: { at: "any", kinds: ["lens", "box"], w: 0.75 } }],
    "raptor-hull": ["head", { grows: true, at: "both", eyes: "#ff3b1f", instead: { at: "both", kinds: ["strut", "box", "ring", "lens"] } }],
    "starship-red-core": ["lamp", { trim: silver, at: "both", s: -0.2, instead: endLamps }],
    "starship-biomech": ["lamp", { trim: silver, at: "both", s: -0.4, instead: endLamps }],
    "starship-command-deck": ["lamp", { trim: silver, at: "both", s: 0.2, instead: endLamps }],
    "alien-invader-chrome": ["lamp", { trim: silver, ground: "#04101c", at: "both", s: -0.4, instead: endLamps }],
    "alien-green-gauges": ["dial", { ground: "#050806", at: "both", s: -0.5, instead: endLamps }],
    "alien-vortex": ["vortex", { at: "both", s: -0.9, instead: endLamps }],
    "alien-chassis-lunar": ["lamp", { trim: silver, at: "both", instead: { at: "end", kinds: ["capsule"] } }],
    "alien-chassis-dark": ["lamp", { trim: blackMetal, at: "both", instead: { at: "end", kinds: ["capsule"] } }],
    // Energy
    "laser-gate": ["port", { trim: blackMetal, at: "both", s: -0.45, fixed: true }], "plasma-arc": ["electrode", { trim: platinum, at: "both", s: -0.45, fixed: true, instead: endLamps }],
    "force-field": ["emitter", { at: "both", s: 0.55, instead: endLamps }],
    // Magic
    "wizard-arches": ["window", { trim: gold }], "gothic-cathedral": ["window", { trim: silver, glass: ["#5c7cff", "#e0455a", "#ffd25a"] }],
    "ruby-cathedral": ["window", { trim: gold, glass: ["#ff4060", "#ffb0b8"], ground: "#25060c" }], "emerald-arches": ["window", { trim: gold, glass: ["#38e08c", "#b8ffd8"], ground: "#04180e" }],
    "black-marble-cathedral": ["window", { trim: silver, glass: ["#ffffff", "#9fb4ff"] }],
    "wizard-emerald": ["crest", { trim: silver }], "wizard-scarlet": ["crest", { trim: gold }], "wizard-sapphire": ["crest", { trim: copper }],
    "crimson-gold-banner": ["crest", { trim: gold, at: "both" }], "emerald-silver-banner": ["crest", { trim: silver, at: "both" }],
    "sapphire-bronze-banner": ["crest", { trim: copper, at: "both" }], "amber-black-banner": ["crest", { trim: gold, at: "both" }],
    "castle-battlement": ["crest", { trim: { id: "hull-metal", tint: "#c8c2b6" }, made: { id: "dark-walnut" } }],
    "spellbook": ["seal"], "gilded-grimoire": ["seal"], "wizards-map": ["seal", { at: "both", s: 0.95, fixed: true }],
    "magic-wand": ["conjured", { conjures: true, star: 1.1 }], "knotted-wand": ["conjured", { conjures: true }], "racing-broom": ["knob", { trim: gold, far: { s: 2.75, most: 0.95, other: "pommel", cap: 0.72 }, instead: { at: "start", kinds: ["capsule", "box"] } }],
    "potion-glass": ["flask"], "starry-night": ["moon", { trim: silver }], "silver-moon": ["moon", { trim: silver, ground: "#14161c", light: "#eef4ff", glow: "#9fb8ff" }],
    "runestone": ["rune"], "runic-stone": ["rune"], "red-jasper-totem": ["rune"], "celtic-knot": ["knot", { trim: gold }],
    "owl-feather": ["eye"], "frost-crystal": ["ice"], "crystal-spire": ["ice"], "gilded-porcelain": ["dish"], "serpent-coil": ["serpent"],
    "floating-candles": ["candle"],
    // Style
    "art-deco": ["sun", { trim: gold }], "steampunk-brass": ["gear", { trim: copper }], "ocean-tide": ["bubble"], "candy-pop": ["sweet"],
    "bamboo-grove": ["cane", { round: true }], "royal-crown": ["crowned", { trim: gold, ground: "#2f0d5c" }],
    // Trees and vines
    "elven-vine": ["hung", { leaf: "ivy" }], "enchanted-moss": ["hung", { leaf: "round" }], "peridot-vine": ["hung", { leaf: "ivy" }], "moss-agate-grove": ["hung", { leaf: "round" }],
    "twisted-vine": ["hung", { leaf: "ivy" }], "grapevine": ["hung", { leaf: "vine" }], "jungle-liana": ["hung", { leaf: "round" }],
    "oak-branch": ["hung", { leaf: "oak" }], "birch-branch": ["hung", { leaf: "round", pale: true }], "plane-tree-branch": ["hung", { leaf: "plane", pale: true }],
    "mossy-trunk": ["hung", { leaf: "ivy", instead: roots }], "old-oak-trunk": ["hung", { leaf: "oak", instead: roots }], "cedar-log": ["slice", { at: "both", s: 0.1, size: 0.92, instead: { at: "any", kinds: ["ellipse"] } }], "driftwood": ["slice", { at: "both", size: 0.92 }],
    // Stone
    "agate-flow": ["slab", { trim: gold }], "carnelian-band": ["slab", { trim: gold, ground: "#2a0d05" }], "opal-dream": ["slab", { trim: silver, ground: "#20203a" }],
    "chrysocolla-ripple": ["slab", { trim: copper, ground: "#04302c" }], "volcanic-rift": ["lava"], "moroccan-mosaic": ["tile", { trim: gold }],
    "azure-palace": ["tile", { trim: silver, glaze: "#2a5fb8", ground: "#12336e" }], "river-pebbles": ["pebble"],
    "cracked-pillar": ["shard", { broken: true, instead: { at: "end", kinds: ["polygon"] } }], "marble-column": ["rosette", { trim: gold, s: 1.38 }], "white-marble-halo": ["rosette", { trim: gold }], "nero-portoro": ["rosette", { trim: gold, ground: "#0d0c0b" }],
    "broken-concrete-beam": ["shard", { broken: true, carved: "#262421", instead: { at: "end", kinds: ["strut"] }, bars: "#7a3f1d" }],
    // Gold and stones: the family's own (below), but
    "platinum-edge": ["coin", { round: true }], "grey-gold-frame": ["coin", { round: true }],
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

// How far in from the panel's end their middle is, to how large they are, where
// that would show in a gap of theirs if they stood farther in.
const seats = { moon: 0.5, crowned: 0.5, ice: 0.65, sun: 0.6, neon: 0.6 }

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
    // Which of the panel's own colours that is, where it has several.
    look.swatch = ((decoration.contour.segments || {}).colours || []).indexOf(look.accent)
    if (planetSkies[decoration.id]) Object.assign(look, { sky: planetSkies[decoration.id][0], accent: planetSkies[decoration.id][1], glow: planetSkies[decoration.id][1] })
    if (look.nature === "hung" || look.nature === "slice") {
        look.exact = true
        look.round = look.nature === "slice"
        look.grows = look.nature === "hung"
        const plait = (decoration.contour.lines || []).find(function(line) { return line.kind === "plait" })
        if (plait) look.made = plait.material
        look.size = (own.size || 0.9) * 2 * woodHalf(decoration)
    }
    const scroll = (decoration.contour.lines || []).find(function(line) { return line.kind === "spiral" && !line.at })
    if (scroll) Object.assign(look, { scrolled: scroll, exact: true, grows: false, at: own.at || "both", size: 1.2 * scroll.size })
    if (look.conjures) look.light = look.glow = light === "#ffffff" ? "#ffe6a8" : light
    if (look.broken) Object.assign(look, { exact: true, size: 1.9 })
    if (look.s === undefined) look.s = (look.grows ? 1.3 : seats[look.nature] || 0.85) * look.size / 2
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
function turnedBy(own, stands, look) {
    const sign = stands.flip ? -1 : 1, x = sign * (own.x || 0), y = own.y || 0, cos = Math.cos(stands.turn), sin = Math.sin(stands.turn)
    const angle = sign * (own.angle || 0), degrees = stands.turn * 180 / Math.PI
    if (own.hangs) {
        const from = own.hangs.from, at = [sign * from[0], from[1]]
        return leafOf(look, own.hangs.long, at[0] * cos - at[1] * sin, at[0] * sin + at[1] * cos, angle + degrees)
    }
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
    const grown = function(parts) { return look.stands ? parts.map(function(p) { return turnedBy(p, look.stands, look) }) : parts }
    if (!piece) {
        return { parts: grown(c.wood ? shootOf(c, false) : [stalkOf(c), leafOf(c, Math.min(2.4, 2.2 / leafWidths[look.leaf]), 0, c.stalk)]), tall: 1.5, under: 1, wide: 1.3, drop: 0 }
    }
    const made = shapes[look.nature](c), kind = String(piece.kind || "light")
    const own = grown(made.parts)
    const plain = kind === "light" || kind === "dark", symbol = kind === "symbol" || kind === "shape"
    // (A symbol may have a place of its own there: clear of a planet's ring.)
    const sign = symbol && made.sign ? made.sign : null, at = { x: made.x || 0, y: sign ? sign.y : made.y || 0 }
    // A picture lies on a plate it stands out from, in the nature's own
    // colour where that does.
    if (plain) own.push(plate(made.room * 0.98, Object.assign({ fill: kind === "light" ? "#dfe5ee" : "#16191f" }, at)))
    // One of the viewer's own is to be seen as on the desktop: as large as the
    // plate allows, over its rim if it is a disc itself, and a dark one with
    // light behind it.
    const size = sign ? sign.size : symbol || plain ? made.room * (symbol ? 0.78 : 0.76) : kind === "round" ? made.room
        : Math.min(1.84, made.room * (piece.disc ? 1.24 : 1.36))
    if (piece.dark && !symbol && !plain && !piece.disc)
        own.push(plate(made.room * 1.02, Object.assign({ w: made.room * 1.1, gradient: [backing(c.light), c.body || "#10141a"] }, at)))
    // Whatever the panel is like under it, it lies level: its widest part does,
    // and the others on that. (What it hangs by is not that part.)
    const base = own.findIndex(function(p) { return !p.twig && !(p.opacity < 1) && (p.w >= 1.3 || (p.kind === "polygon" && p.points.length > 7 && !p.x)) })
    if (base >= 0) own[base] = Object.assign({ lift: 0.3 }, own[base])
    own.push(Object.assign(part("icon", size, size, at), kind === "round" ? { r: size / 2 } : ({}), { pieceKind: kind, dark: piece.dark === true, symbol: symbol ? made.symbol : undefined }))
    return Object.assign({ tall: 1, under: 1, wide: 1, drop: 0 }, made, { parts: own })
}
// A part of a button drawn `scale` as large, standing at `place` on the band.
// (`trim`: the look's metal, polished as jewellery is photographed.)
function seated(own, scale, place, drop, trim) {
    const times = function(value) { return value === undefined ? undefined : value * scale }
    const result = Object.assign({}, own, place, { upright: true, z: "front", dx: times(own.x || 0) + (place.aside || 0), dy: times((own.y || 0) - drop) })
    delete result.x
    delete result.y
    delete result.hangs
    if (trim && own.material === trim) result.gleam = 1.8
    // No light of what lies under it shines through what gives none itself.
    if (!own.glow && !(own.opacity < 1) && !own.grown) result.covers = true
    for (const key of ["w", "h", "r", "chamfer", "width", "length", "tip", "flare", "bevel"]) if (own[key] !== undefined) result[key] = own[key] * scale
    if (own.forks) result.forks = own.forks.map(function(fork) {
        return Object.assign({}, fork, { length: fork.length * scale, width: fork.width * scale, tip: fork.tip * scale }) })
    if (own.points && own.points.length !== undefined && own.kind === "polygon")
        result.points = own.points.map(function(p) { return [p[0] * scale, p[1] * scale] })
    return result
}

// What of a button is made of the look's own material is a piece of the panel:
// it follows the viewer's colour and material for that. (Not where that is the
// metal of the look's trims, which has a choice of its own.) `kept`: it is as
// large as on the usual band where that is made wider, and stands out no more.
function ofPanel(part, look, decoration, kept) {
    if (part.material && part.material === decoration.material && look.trim !== decoration.material) part.material = true
    if (kept && decoration.wider > 1) part.rises = 1 / decoration.wider
    return part
}

// ---- On the decoration ----------------------------------------------------

// From the middle of one button to the next one's, for buttons with this
// radius standing beside each other, or one over the other (`down`): a crown
// touches the one over it (`meets`).
function stepOf(own, radius, down) {
    return (!down ? 2 * Math.max(1, own.wide) + 0.14 : own.under + own.tall + (own.meets ? -0.03 : 0.14)) * radius
}
// How large a button is at most beside the bar's icons, by their size: as on
// most looks; and half of that, in half-widths (`choices.icon`: how large those
// are).
const largestByIcon = 1.15
function largestOf(choices) { return Number(choices.icon) > 0 ? largestByIcon / 2 * Number(choices.icon) : Infinity }
// How far off the panel's middle one that grows stands, and what it grows on:
// `room` is how far the bar reaches that way, `out`. A tree's hang on their
// shoots as far out as looks natural, past the bar too (`reach`).
function growth(decoration, look, room, out, largest) {
    if (decoration.hung) {
        // In a row with the icons that hang there, as large as they. (In wood
        // made wider than usual their shoots start as far under its bark as in
        // the usual one, and come out of it in the same bow.)
        const own = decoration.hung.radius, away = decoration.hung.away
        return { own: own, hangs: away, wood: { x: -out.x, y: out.y }, away: Math.min(away / own, decoration.hung.rise || Infinity), thick: woodHalf(decoration), reach: away + (pastMiddle(out) + 0.12) * own }
    }
    if (look.nature === "head") {
        // (Its inner side runs on from the hull's.)
        const own = Math.max(0.3, Math.min(1.9, 0.57 * room, largest || Infinity)), hangs = Math.min(room - own, 1.1 * own - 0.35)
        return { own: own, hangs: hangs, reach: 0 }
    }
    const own = Math.min(largest || Infinity, Math.max(Math.min(look.size / 2, 0.9 * room), 0.62 * room))
    const wood = { x: -out.x, y: out.y }, thick = woodHalf(decoration)
    const hangs = thick + (wood.y > 0 ? 1.6 : wood.y < 0 ? 0.85 : 1.1) * own
    return { own: own, hangs: hangs, wood: wood, away: hangs / own, thick: thick,
             reach: hangs + pastMiddle(out) * own }
}
// How far past its middle, `out` into the screen, what hangs on a shoot reaches
// with that, in halves of its own size.
function pastMiddle(out) { return out.y > 0 ? 1.02 : out.y < 0 ? 1.7 : 1.45 }

// The shoots a bar's icons hang from (`decoration.hung`, as
// DecorationScene.alongBar has it), one for each, `out` into the screen.
function hangingIcons(decoration, look, out) {
    const hung = decoration.hung, own = growth(decoration, look, 0, out), parts = []
    hung.rooms.forEach(function(room, k) {
        const shoot = shootOf(Object.assign({}, look, { wood: own.wood, away: own.away, icon: true, room: room / own.own, k: k }), true)
        for (const loose of shoot) {
            const part = ofPanel(seated(loose, own.own, { at: "icons", skip: k, every: 1000, button: true, aside: out.x * own.hangs },
                                        out.y * own.hangs / own.own, look.trim), look, decoration, true)
            if (loose.grown) part.grown = 1.1 * own.thick
            parts.push(part)
        }
    })
    return parts
}

// How far in from its start the wood is as thick as it gets, in half-widths:
// no shoot grows out of its tip; and how much farther a trunk's foot, broader
// than the rest of it, would cover one that grows beside its button.
function footOf(decoration) {
    const foot = ((decoration.contour.outer || ({})).features || []).find(function(feature) {
        return feature.anchor === "at" && feature.depth > 0 && (feature.at || []).indexOf(0) >= 0 })
    return foot ? 0.18 * foot.length : 0
}
function fullFrom(decoration) {
    const contour = decoration.contour, ends = contour.ends || ({}), end = Object.assign({}, ends, ends.start)
    return end.kind === "point" || end.kind === "broken" ? Number(end.size) || 1
        : (contour.lines || []).some(function(line) { return line.kind === "plait" }) ? 0.9 : woodHalf(decoration) > 1 ? 0.6 : 0.4
}

// How far past the bar those reach, in half-widths (`choices` as `put` has them).
function pastBar(decoration, choices) {
    const look = choices && choices.hiltPieces && choices.room && choices.out ? lookOf(decoration) : null
    return look && look.grows ? Math.max(0, growth(decoration, look, Number(choices.room.out), choices.out, largestOf(choices)).reach - Number(choices.room.out)) : 0
}

// Which of the buttons stand at which end or in the middle: [{ at, pieces }],
// the first of each the outermost. `hiltHold`, the viewer's choice, "together"
// or "both", else the look's own way: side by side where the panel starts,
// which is its end with `hiltEnd` "end", or the launcher at that one and the
// power button at the other. In a panel's middle they stand only where the look
// has them there and nothing else is asked for.
function placesFor(look, pieces, choices) {
    const end = choices.hiltEnd === "end" && pieces.length > 0, asked = String(choices.hiltHold || "")
    const at = asked === "together" ? (look.at === "both" ? "start" : look.at) : asked === "both" ? "both" : look.at
    const numbered = pieces.map(function(piece, k) { return { piece: piece, k: k } })
    if (at !== "both") return [{ at: end !== !!look.far ? "end" : "start", pieces: numbered }]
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
// `choices.down`: the bar runs down the screen; `choices.icon`: how large the
// bar's icons are, in half-widths too, which no button is much larger than.
function put(decoration, choices) {
    const look = lookOf(decoration), pieces = choices && choices.hiltPieces
    if (!look || !pieces) return decoration
    const room = choices.room || { out: 1.6, in: 1.6 }, half = Math.max(0.3, (look.broken || look.grows || look.scrolled ? Math.min(Number(room.out), Number(room.in))
        : (Number(room.out) + Number(room.in)) / 2) - 0.02)
    const down = choices.down === true, out = choices.out || { x: 0, y: -1 }
    if (look.conjures) return conjuring(decoration, look, pieces, choices)
    const largest = largestOf(choices)
    const places = placesFor(look, pieces, choices), parts = [], told = [], hold = { start: null, end: null }, beyond = { start: 0, end: 0 }, necks = ({})
    // Scrolls are as large as the bar has room for: their highest is 1.08 of
    // their size from the band's line, what curls back 0.66.
    const longer = { start: 0, end: 0 }, curledTo = function(reach) {
        return look.scrolled ? Math.max(look.scrolled.size, (Number(reach) - 0.02 - look.scrolled.width) / 1.08) : 0 }
    // Both halves alike, about what is in their middle: the panel's tip.
    const band = Frames.normalizedContour(decoration.contour), thicker = (band.outer.base - band.inner.base) / 2
    // (On a band clearly thicker to one side of its line, about its middle.)
    const centre = thicker > 0.1 ? thicker : 0
    const curl = curledTo(Math.min(Number(room.out), Number(room.in)))
    if (look.scrolled) look.size = Math.max(1.2 * curl, Math.min(0.7 * (Number(room.out) + Number(room.in)) - 0.028, 1.55 * half))
    for (const place of places) {
        const list = place.pieces.length ? place.pieces : look.leaf ? [{ piece: null, k: -1 }] : []
        if (!list.length) continue
        // Along the band, away from where it starts, and into it from its end.
        const along = down ? { x: 0, y: 1 } : { x: 1, y: 0 }, sign = place.at === "end" ? -1 : 1
        const into = { x: sign * along.x, y: sign * along.y }
        const grown = look.grows ? growth(decoration, look, Number(room.out), out, largest) : null
        const far = look.far && (places.length < 2 || place.at === "end") ? look.far : null
        const his = look.far && !far ? Object.assign({}, look, { nature: look.far.other, down: down, s: 1.05 * look.size / 2 }) : look
        if (grown) Object.assign(look, grown, grown.wood ? ({}) : { stands: standing(out, into) })
        else if (look.scrolled && look.leaf) Object.assign(look, { stalk: 1.3, leafy: 0.7, stands: standing({ x: -into.x, y: -into.y }, { x: into.y, y: into.x }) })
        // (The hull itself grows into the heads.)
        const grownInto = look.nature === "head"
        const drawings = list.map(function(each) {
            return { own: drawn(his, each.piece, Math.max(0, each.k)), k: each.k } })
        const tall = Math.max.apply(null, drawings.map(function(d) {
            return grown ? 1 : down ? Math.max(1, d.own.wide) : Math.max(d.own.tall - d.own.drop, d.own.under + d.own.drop) }))
        // How far they reach over their middle and under it; a little smaller
        // where that brings them on the look's line.
        const above = Math.max.apply(null, drawings.map(function(d) { return down ? Math.max(1, d.own.wide) : d.own.tall - d.own.drop }))
        const below = down ? above : Math.max.apply(null, drawings.map(function(d) { return d.own.under + d.own.drop }))
        const outwards = out.y > 0 ? below : above, inwards = out.y > 0 ? above : below
        const most = grown ? grown.own : Math.min(largest, half / tall, far ? far.most : Math.max(look.size / 2, (look.exact ? 0.62 : 0.74) * half))
        const radius = look.exact ? most : Math.max((centre ? 0.75 : 0.94) * most, Math.min(most, (Number(room.in) - 0.02 + centre) / inwards, (Number(room.out) - 0.02 - centre) / outwards))
        const first = drawings[0].own, upright = down && !look.stands && !look.wood, step = stepOf(first, radius, upright), more = (list.length - 1) * step
        // (A tree's reaches as far as its shoot does.)
        const wide = (first.long ? first.long : upright ? 1 : look.wood ? (place.at === "end" ? 1.7 : 1.3) : Math.max(1, first.wide)) * radius
        // On that line, as what stands on the band is, or as near it as they
        // have room to either side.
        const middle = grown || look.broken || look.scrolled ? 0
            : Math.max(inwards * radius - Number(room.in) + 0.02, Math.min(centre, Number(room.out) - 0.02 - outwards * radius))
        // Past the panel's end, or on it.
        const s = look.broken ? -0.25 - wide - more : look.scrolled ? -0.2 - wide - more : look.wood ? (place.at === "end" ? 1.3 * radius : 1.7 * radius + (down ? 0.4 + footOf(decoration) : fullFrom(decoration)))
            : grownInto ? 1.3 * radius : far ? -far.s - more / 2 : look.fixed ? look.s : his.s * radius / (look.size / 2), front = [], behind = []
        drawings.forEach(function(d, n) {
            const at = s + n * step
            const drop = grown ? out.y * grown.hangs : (down ? 0 : d.own.drop * radius) + out.y * middle
            const aside = grown ? out.x * grown.hangs : out.x * middle
            for (const loose of d.own.parts) {
                const each = look.scrolled && loose.hangs && d.k >= 0 ? onWire(look, loose, curl, radius, { s: at, into: into, out: out, room: room }) : loose
                // (The hull's line is bent out to them there.)
                const part = ofPanel(seated(each, radius, { at: place.at, s: at, button: true, aside: grownInto ? 0 : aside }, grownInto ? 0 : drop / radius, look.trim), look, decoration,
                                     radius > 0.99 * largest || decoration.hung !== undefined)
                if (d.k >= 0) part.piece = d.k
                // The wire of a scroll runs over its leaves, and over the
                // stalk that crosses it.
                if (look.scrolled && each.twig) part.z = "under"
                // (Its root is out of the wood at that's side.)
                if (each.grown) part.grown = 1.1 * grown.thick
                if (each.twig) behind.push(part)
                else front.push(part)
            }
            if (d.k >= 0) told[d.k] = { at: place.at, s: at, size: 2 * radius, drop: drop, aside: aside }
        })
        // Pieces of concrete still hang on the bars in it.
        if (look.bars) for (const t of [0.5, 0, -0.5])
            for (let n = 0; n <= drawings.length; ++n)
                behind.push({ kind: "strut", at: place.at, width: 0.1, fill: look.bars, stroke: "#3b1a08",
                             from: [n < drawings.length ? s + n * step - 0.75 * radius : 1.2, t],
                             to: [n > 0 ? s + (n - 1) * step + 0.75 * radius : s - 1.35 * radius - 0.2 * t, n > 0 ? t : t * 1.24 - 0.05] })
        for (const part of behind.concat(front)) parts.push(part)
        if (grownInto) {
            necks[place.at] = { at: s, more: more, step: step, high: radius, drop: grown.hangs, falls: 2.3 * radius }
            // (Lamps on the neck behind the last of them.)
            for (const back of [1.32, 1.62]) parts.push({ kind: "lens", at: place.at, s: s + more + back * radius, w: 0.2 * radius, h: 0.2 * radius, align: "centre", colour: look.eyes, z: "front" })
        }
        // (What rises over one on a bar that runs down, a crown or a flame,
        // points along the bar: at its lower end to the icons.)
        const rises = !upright ? 0 : place.at === "end" ? drawings[drawings.length - 1].own.tall : drawings[drawings.length - 1].own.under
        hold[place.at] = look.broken ? 0.8 : look.scrolled || far ? 0.3
            : s + more + Math.max(wide + (look.leaf ? 0.2 : 0.1) * radius, rises * radius)
        beyond[place.at] = Math.max(0, wide - s)
        // What does not fit under the curls has them past it.
        longer[place.at] = tall * radius + 0.1 > 0.66 * curl ? Math.max(0, wide - s + 0.1 - 0.5 * curl) : more
    }
    if (decoration.hung) parts.unshift.apply(parts, hangingIcons(decoration, look, out))
    // (All on what is at the look's far end, they do not start the panel: its
    // icons go on as they do without them.)
    const hilt = { at: places.length > 1 || look.far ? "both" : places[0].at, handle: true, hold: hold, past: beyond, pieces: told,
                   drawn: parts.length > 0 }
    if (look.far && places.length < 2) Object.assign(hilt, { far: true, cap: look.far.cap, turned: places[0].at === "start" })
    // The scroll that runs over the power button, into the screen, is a picture
    // of its own after the buttons': it grows with those that come out.
    const over = look.scrolled ? places.find(function(place) {
        return place.pieces.some(function(each) { return each.piece.button === true }) }) : null
    if (over) hilt.scroll = { at: over.at, size: curl, longer: longer[over.at], flat: Frames.flatEnd(band.ends[over.at], band.outer.base) }
    if (!parts.length) return Object.assign({}, decoration, { hilt: hilt })
    const taken = places.filter(function(place) { return place.pieces.length > 0 || look.leaf }).map(function(place) { return place.at })
    const worn = look.broken && taken.indexOf("start") >= 0 ? otherWay(decoration, taken.indexOf("end") >= 0)
        : look.round ? roundEnds(decoration, taken) : hilt.turned && taken.length ? otherWay(decoration, false) : decoration
    return Object.assign({}, worn, {
        hilt: hilt,
        contour: Object.assign({}, worn.contour, !necks.start && !necks.end ? ({}) : {
            neck: necks,
            ends: { start: necks.start ? { kind: "square" } : worn.contour.ends, end: necks.end ? { kind: "square" } : worn.contour.ends }
        }, {
            // The scrolls reach round all that stand within them.
            lines: !look.scrolled ? (worn.contour.lines || []).map(function(line) {
                // (No rune is half under a button.)
                return line.kind === "runes" ? Object.assign({}, line, { held: hold })
                    // (Nor a vine's tendril behind one.)
                    : decoration.hung && line.kind === "tendrils" || (necks.start || necks.end) && ["windows", "grilles", "pipes"].indexOf(line.kind) >= 0
                        ? Object.assign({}, line, { margin: Math.max(Number(line.margin) || 0, hold.start || 0, hold.end || 0) }) : line
            }) : worn.contour.lines.reduce(function(all, line) {
                if (line.kind !== "spiral") return all.concat(line)
                const own = Object.assign({}, line, { longer: longer, size: curl })
                return all.concat(over ? [Object.assign({}, own, { noOuter: over.at }),
                                          Object.assign({}, own, { outerOnly: over.at, moves: pieces.length })] : own)
            }, []),
            parts: (hilt.far || !look.instead ? [] : [].concat(look.instead)).reduce(function(kept, instead) {
                return without(kept, look.broken ? Object.assign({}, instead, { at: "any" }) : instead, taken) }, worn.contour.parts || []).concat(parts) })
    })
}
// A hull that grows into the heads at its ends (`neck` of its contour): its
// edges along it as it is drawn, and without the heads, for the picture to be
// bent as they slide (ButtonSlides.headsBent), each with how far its shadow
// reaches there. `contour`: as it is drawn now; `from`, `to`: where its ends are
// now, `first`, `last`: the bar's own. `at`: where along it they are told.
function hullAtRest(contour, half, from, to, first, last) {
    const neck = Frames.normalizedContour(contour).neck, length = to - from
    if (!neck || !neck.start && !neck.end || !(length > 0)) return null
    // (Its waves, not its teeth: those are only drawn along with them.)
    const plainly = function(side) {
        return Object.assign({}, side, { rough: undefined, features: (side.features || []).filter(function(feature) { return feature.kind === "wave" }) }) }
    const ends = { kind: "point", size: 1.2 }
    const smooth = Object.assign({}, contour, { outer: plainly(contour.outer), inner: plainly(contour.inner) })
    const worn = Frames.normalizedContour(smooth), bare = Frames.normalizedContour(Object.assign({}, smooth, { neck: null, ends: ends }))
    const run = { from: 0, to: length, open: true, startCut: false, endCut: false, index: 0 }
    const at = hullPlaces(length, Math.max(3, half / 4), (neck.start || neck.end).high * half, hullShade * half)
    const edges = function(contour, neck) {
        const row = at.map(function(place) {
            const s = Math.max(0, Math.min(length - 1e-6, place)), past = place < 0 || place > length
            const edge = past ? { outer: 0, inner: 0 } : Frames.edgesAt(contour, s, run, length, false, [], half)
            return { away: neck ? Frames.neckAway(neck, s / half, (length - s) / half) : 0, outer: edge.outer, inner: edge.inner, past: past }
        })
        for (const side of ["outer", "inner"]) row.forEach(function(own, k) {
            let far = 0
            for (const way of [-1, 1]) for (let j = k; row[j] && Math.abs(at[j] - at[k]) < hullShade * half; j += way)
                if (!row[j].past) far = Math.max(far, row[j][side] + Math.sqrt(hullShade * hullShade - Math.pow((at[j] - at[k]) / half, 2)))
            own[side + "Shade"] = far
        })
        return row
    }
    const now = edges(worn, worn.neck), none = edges(bare, null)
    // (An end without a head stands back from the bar's, for what it has past
    // it; how far, one that has none now tells.)
    const back = Math.max(neck.start ? 0 : from - first, neck.end ? 0 : last - to, 0) || 2 * half
    return { at: at, now: now, none: none, from: from, to: to, first: first, last: last, back: back, neck: neck.start || neck.end,
             bare: { start: !neck.start, end: !neck.end },
             crest: crestOf(worn.parts, Frames.clearMiddle(neck, length, half, length / 2), half) }
}
// How far its shadow reaches past it, in half-widths, and where along it, a
// `step` apart, its edges are told: closer together at its ends, which are round
// with that radius, and past them as far as the shadow goes.
const hullShade = 0.5
function hullPlaces(length, step, round, shade) {
    const near = []
    for (let k = 0; k <= 8; ++k) near.push(round * (1 - Math.cos(k * Math.PI / 16)))
    for (let k = 0; k <= 6; ++k) near.push((round + shade) * (1 - Math.cos(k * Math.PI / 12)) - shade)
    near.sort(function(a, b) { return a - b })
    const start = near.filter(function(s, k) { return s < length / 3 && (s === 0 || Math.abs(s) > 0.3 && (k === 0 || s - near[k - 1] > 0.3)) })
    const last = start[start.length - 1], count = Math.ceil((length - 2 * last) / step), between = []
    for (let k = 1; k < count; ++k) between.push(last + k * (length - 2 * last) / count)
    return start.concat(between, start.map(function(s) { return length - s }).reverse())
}
// What stands on the hull's outer edge in its middle, a third head: where that
// is and half how far it reaches along it. Null for none.
function crestOf(parts, middle, half) {
    const own = parts.filter(function(part) { return part.at === "middle" && part.on === "outer" })
    return own.length ? { at: middle, wide: half * Math.max.apply(null, own.map(function(part) { return Math.abs(Number(part.s) || 0) + Number(part.w || 0) / 2 })) } : null
}
// A leaf beside a button (`place`: where that stands, which way the panel is
// from it and which way the screen, and the `room` there is) moved to hang from
// the nearest of the scroll's wire where nothing of it is cut off.
function onWire(look, leaf, size, radius, place) {
    const from = leaf.hangs.from, into = place.into, out = place.out
    const s = place.s + (from[0] * into.x - from[1] * into.y) * radius, t = (from[0] * out.x - from[1] * out.y) * radius
    const wire = Frames.scrollPoints(size, look.scrolled.turns === undefined ? 1.25 : look.scrolled.turns, 0, 0, 0).points
        .map(function(p) { return [-p[0], t < 0 ? -p[1] : p[1]] })
    const turn = (leaf.angle || 0) * Math.PI / 180, c = Math.cos(turn), n = Math.sin(turn)
    const reach = [[1, 1], [1, -1], [-1, 1], [-1, -1]].map(function(k) {
        const x = k[0] * leaf.w / 2, y = k[1] * leaf.h / 2
        return ((leaf.x + x * c - y * n - from[0]) * out.x - (leaf.y + x * n + y * c - from[1]) * out.y) * radius })
    const most = Number(place.room.out) - Math.max.apply(null, reach), least = -Number(place.room.in) - Math.min.apply(null, reach)
    const free = wire.filter(function(p) { return p[1] <= most && p[1] >= least })
    const near = (free.length ? free : wire).reduce(function(best, p) {
        return !best || Math.hypot(p[0] - s, p[1] - t) < Math.hypot(best[0] - s, best[1] - t) ? p : best }, null)
    const along = (near[0] - s) / radius, across = (near[1] - t) / radius
    return leafOf(look, leaf.hangs.long, from[0] + along * into.x + across * out.x, from[1] - along * into.y - across * out.y, leaf.angle)
}
// The panel round where round buttons stand on its ends: no corner of it shows
// behind them.
function roundEnds(decoration, taken) {
    const ends = decoration.contour.ends || ({}), shaped = Object.assign({}, ends)
    for (const end of ["start", "end"])
        shaped[end] = taken.indexOf(end) >= 0 ? { kind: "pill", size: 1 } : Object.assign({}, ends, { start: undefined, end: undefined, cut: undefined }, ends[end])
    return Object.assign({}, decoration, { contour: Object.assign({}, decoration.contour, { ends: shaped }) })
}
// A look the other way round, or with what it has at its end at both.
function otherWay(decoration, both) {
    const contour = decoration.contour, ends = contour.ends || ({}), other = { start: "end", end: "start" }
    const side = function(own) { return own && own.taper && !both ? Object.assign({}, own, { taper: own.taper.slice().reverse() }) : own }
    const room = decoration.room || []
    return Object.assign({}, decoration, {
        room: decoration.room && [room[1], both ? room[1] : room[0]].concat(room.slice(2)),
        contour: Object.assign({}, contour, {
            outer: side(contour.outer), inner: side(contour.inner),
            ends: ends.end ? { start: ends.end, end: both ? ends.end : ends.start } : ends,
            lines: (contour.lines || []).map(function(line) {
                return !other[line.at] || both ? line : Object.assign({}, line, { at: other[line.at] }) }),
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
    const hilt = { at: "both", handle: true, conjures: true, hold: hold, past: past, drawn: pieces.length > 0,
                   pieces: pieces.map(function() { return { at: at, s: s, size: Math.min(1.5, 2 * largestOf(choices)), drop: 0, aside: 0 } }) }
    if (!pieces.length) return Object.assign({}, decoration, { hilt: hilt })
    const worn = at === "start" ? otherWay(decoration, false) : decoration
    const star = look.star ? [{ kind: "star", at: at, s: s, w: look.star, h: look.star, points: 4, hole: 0.18, fill: "#fffbe6", glow: look.glow, z: "front" }] : []
    // The light the buttons come out of is a small sharp star.
    const parts = (worn.contour.parts || []).concat(star).map(function(part) {
        return part.kind === "star" && part.at === at ? Object.assign({}, part, { gain: 1.6, moves: 0 }) : part })
    return Object.assign({}, worn, { hilt: hilt, contour: Object.assign({}, worn.contour, { parts: parts }) })
}
// On a bar drawn as a complete theme's skin (DecorationCatalogue.skin) they
// stand in the middle of its end pieces, `cap` half-depths of the bar long, and
// what stands on the bar starts `content` half-depths in: as `put` has it, but
// they are drawn over the skin, not as parts of it.
function onSkin(skin, cap, content, choices) {
    const look = lookOf(skin), pieces = choices && choices.hiltPieces || [], told = [], size = Math.min(look.size, 2 * largestOf(choices || ({})))
    const step = stepOf(shapes[look.nature](Object.assign({ k: 0 }, look)), size / 2, false), hold = { start: null, end: null }
    const places = placesFor(look, pieces, choices || ({}))
    for (const place of places) {
        place.pieces.forEach(function(each, n) {
            told[each.k] = { at: place.at, s: cap / 2 + n * step, size: size, drop: 0, aside: 0 } })
        if (!place.pieces.length) continue
        const reach = cap / 2 + (place.pieces.length - 1) * step + size / 2
        hold[place.at] = place.pieces.length > 1 ? Math.max(content, reach + 0.15) : content
    }
    return { at: places.length > 1 ? "both" : places[0].at, handle: true, skin: skin.id, hold: hold, past: { start: 0, end: 0 },
             drawn: pieces.length > 0, pieces: told }
}
// On a panel's own band, which has round ends and no decoration, in half-widths
// of it: the launcher as large as the band is half deep, in the middle of its
// end as ever, and the power button on a bubble of glass `size` large, there
// too. `gap`: what is kept free next to such a bubble.
function onBand(size, gap, choices) {
    const pieces = choices.hiltPieces || [], told = [], hold = { start: null, end: null }
    const places = placesFor({ at: "both" }, pieces, choices)
    for (const place of places) {
        let reach = 0
        place.pieces.forEach(function(each, n) {
            const own = each.piece.button === true ? size : 1, s = n > 0 ? reach + gap + own / 2 : 1
            told[each.k] = { at: place.at, s: s, size: own, drop: 0, aside: 0 }
            reach = s + own / 2
            hold[place.at] = Math.max(2, reach + gap)
        })
    }
    return { at: places.length > 1 ? "both" : places[0].at, handle: true, plain: true, hold: hold, past: { start: 0, end: 0 },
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
        const free = ["start", "end"].filter(function(end) { return taken.indexOf(end) < 0 })
        kept.push.apply(kept, free.length > 1 ? [part] : free.map(function(end) { return Object.assign({}, part, { at: end }) }))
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
// The scroll over the buttons on the panel (`scroll`: `hilt.scroll` of `put`,
// `s` how far in from the panel's end the one is that they come out of) grown
// taller by its `taller`, along their path and to its left, in half-widths: `joint`,
// how far along it that is where it runs straight on, `past` how far all of it
// reaches along it and `beside` to its sides. `side`: whether the panel's end
// is on the left of that path (1) or on its right (-1).
function scrollOut(decoration, scroll) {
    const look = scroll ? lookOf(decoration) : null
    if (!look || !look.scrolled) return null
    const drawn = Frames.scrollPoints(scroll.size, look.scrolled.turns === undefined ? 1.25 : look.scrolled.turns, scroll.longer, scroll.taller, scroll.flat)
    const points = drawn.points.map(function(p) { return [p[1], scroll.side * (p[0] + scroll.s)] })
    const width = look.scrolled.width / 2 + 0.1 + (look.leaf ? 0.9 * look.scrolled.size : 0)
    return { points: points, joint: points[drawn.joint][0], taller: scroll.taller, straight: points[drawn.joint][1],
             past: Math.max.apply(null, points.map(function(p) { return p[0] })) + width,
             beside: Math.max.apply(null, points.map(function(p) { return Math.abs(p[1]) })) + width }
}
// The buttons that come out of the one on the panel, alone, as
// DecorationScene.buttonsOut has them: along a path from the middle of that
// one, as large as it (`choices.hiltRadius`, in half-widths). Each holds to the
// one before it, but those a wand makes, pieces broken off, and one that stands
// on the panel by itself (`choices.hiltApart`). The scroll over that one
// (`choices.hiltScroll`, as scrollOut has it) is a picture of its own after the
// buttons' (`moves`), as tall as it gets.
function comingOut(decoration, choices) {
    const look = looseLook(decoration), buttons = choices && choices.hiltButtons || [], radius = Number(choices && choices.hiltRadius)
    if (!look || !buttons.length || !(radius > 0)) return decoration
    const parts = [], own = drawn(look, { kind: "symbol" }, 1), step = stepOf(own, radius, choices.down === true)
    const wood = look.nature === "hung" || look.nature === "slice"
    // (A crown touches the button over it itself, and a candle floats.)
    const holds = choices.hiltApart || own.floats || own.meets && choices.down === true ? null : look.bars ? { h: 0.14 * radius, fill: look.bars } : look.conjures || look.broken ? null
        : { h: 0.34 * radius, material: wood ? look.made : look.trim, shade: "cylinder", gleam: wood ? 1 : 1.8 }
    // (Behind a face that is seen through, from its rim to the next one's
    // only; over each other, from the middle of the ball a crescent holds.)
    if (holds) buttons.forEach(function(button, k) {
        parts.push(ofPanel(Object.assign({ kind: "box", at: "start", s: (k + 0.5) * step, w: step - 2 * (own.clear || 0) * radius, align: "centre", z: "front",
                                           upright: true, angle: choices.down === true ? 90 : 0, dx: choices.down === true ? (own.ball || 0) * radius : 0 }, holds), look, decoration))
    })
    buttons.forEach(function(button, k) {
        for (const each of drawn(look, button, k + 1).parts)
            parts.push(ofPanel(Object.assign(seated(each, radius, { at: "start", s: (k + 1) * step }, 0, look.trim), { piece: k }), look, decoration))
    })
    const scroll = choices.hiltApart ? null : scrollOut(decoration, choices.hiltScroll)
    // A vine's has leaves.
    if (scroll && look.leaf) for (let k = 0; k < 2 * buttons.length; ++k) {
        const side = k % 2 ? 1 : -1, across = choices.hiltScroll.sign * choices.hiltScroll.side * scroll.straight / radius
        const down = choices.down === true, out = 0
        const leaf = leafOf(look, 0.62 + 0.14 * ((k * 7) % 3), down ? across + out : 0, down ? 0 : out - across,
                            down ? side * (62 + 9 * (k % 3)) : side > 0 ? 150 : 30)
        parts.push(Object.assign(seated(leaf, radius, { at: "start", s: scroll.joint + (k + 0.7) * step / 2 }, 0, look.trim), { moves: buttons.length, z: "under" }))
    }
    return { id: decoration.id, material: decoration.material,
             contour: { outer: { base: 0.4 }, inner: { base: 0.4 }, body: { fill: "none" }, parts: parts,
                                           lines: scroll ? [Object.assign({}, look.scrolled, { points: scroll.points, moves: buttons.length })] : [],
                                           colours: decoration.contour.colours } }
}
