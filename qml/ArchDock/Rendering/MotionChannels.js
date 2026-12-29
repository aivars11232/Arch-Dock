.pragma library

// Resolves composed animation channels into concrete transform values.
//
// IconMotionController decides which tracks run and publishes one value per
// target/property. This library turns those neutral values into the transform
// an entry actually applies, using the entry's own geometry: which way is
// "out", which way is "along the panel", and how far an effect may travel
// before it leaves the declared effect bounds.
//
// It is deliberately free of QML types so the mapping can be tested without a
// window, and it is the only place that mapping exists: the live host and the
// shared scene both read it, so a motion cannot mean one thing in the applet
// and another in a preview.

// Properties expressed in logical units, where 1.0 is the target's own size.
var TRANSLATION_PROPERTIES = [
    "translate-x", "translate-y", "translate-normal", "translate-tangent",
    "path-radius"
];

function clamp(value, minimum, maximum) {
    return Math.max(minimum, Math.min(maximum, value));
}

function number(value, fallback) {
    var parsed = Number(value);
    return isFinite(parsed) ? parsed : fallback;
}

// The value a property rests at when no track claims it. Mirrors
// AnimationProfileRuntime.restingValue so both agree on "no motion".
function restingValue(property) {
    switch (String(property)) {
    case "scale":
    case "scale-x":
    case "scale-y":
    case "opacity":
        return 1;
    default:
        return 0;
    }
}

function channelValue(channels, target, property) {
    var key = String(target) + "/" + String(property);
    var values = channels || {};
    if (values.hasOwnProperty(key))
        return number(values[key], restingValue(property));
    return restingValue(property);
}

function hasChannel(channels, target, property) {
    return Boolean(channels)
        && channels.hasOwnProperty(String(target) + "/" + String(property));
}

// A resting entry: identity transform, nothing claimed.
function restingMotion() {
    return {
        x: 0,
        y: 0,
        scale: 1,
        scaleX: 1,
        scaleY: 1,
        rotateZ: 0,
        rotateY: 0,
        opacity: 1,
        glow: 0,
        highlight: 0,
        clamped: false,
        active: false
    };
}

function defaultContext() {
    return {
        size: 0,
        normal: { x: 0, y: -1 },
        tangentAngle: 0,
        allowance: null
    };
}

function mergeContext(overrides) {
    var context = defaultContext();
    var source = overrides || {};
    for (var key in source) {
        if (source.hasOwnProperty(key) && source[key] !== undefined
                && source[key] !== null)
            context[key] = source[key];
    }
    if (!context.normal)
        context.normal = { x: 0, y: -1 };
    return context;
}

// Clamps a displacement to the space the theme actually reserved. `allowance`
// is the per-side room from PanelScene; a null allowance means unbounded,
// which is what a host without declared effect bounds gets.
function clampOffset(offset, allowance) {
    var room = allowance || null;
    if (!room)
        return { x: offset.x, y: offset.y, clamped: false };
    var minimumX = -Math.max(0, number(room.left, 0));
    var maximumX = Math.max(0, number(room.right, 0));
    var minimumY = -Math.max(0, number(room.top, 0));
    var maximumY = Math.max(0, number(room.bottom, 0));
    var x = clamp(offset.x, minimumX, maximumX);
    var y = clamp(offset.y, minimumY, maximumY);
    return { x: x, y: y, clamped: x !== offset.x || y !== offset.y };
}

// The transform one target should apply for the current channel values.
//
// Translation is composed from four independent contributions, all in logical
// units: the two axis translations, a displacement along the panel's outward
// normal (jump), a displacement along its tangent (shake), and a polar offset
// from the orbit/spiral angle and its companion radius. They sum, then the sum
// is clamped once, so no single contribution can be silently dropped.
function motionFor(channels, target, context) {
    var resolved = mergeContext(context);
    var size = Math.max(0, number(resolved.size, 0));
    var motion = restingMotion();

    var normalOffset = channelValue(channels, target, "translate-normal") * size;
    var tangentOffset = channelValue(channels, target, "translate-tangent") * size;
    var tangentRadians = number(resolved.tangentAngle, 0) * Math.PI / 180;
    var polarRadius = channelValue(channels, target, "path-radius") * size;
    var polarDegrees = channelValue(channels, target, "orbit")
        + channelValue(channels, target, "spiral");
    var polarRadians = polarDegrees * Math.PI / 180;

    var offset = {
        x: channelValue(channels, target, "translate-x") * size
            + number(resolved.normal.x, 0) * normalOffset
            + Math.cos(tangentRadians) * tangentOffset
            + Math.cos(polarRadians) * polarRadius,
        y: channelValue(channels, target, "translate-y") * size
            + number(resolved.normal.y, -1) * normalOffset
            + Math.sin(tangentRadians) * tangentOffset
            + Math.sin(polarRadians) * polarRadius
    };

    var bounded = clampOffset(offset, resolved.allowance);
    motion.x = bounded.x;
    motion.y = bounded.y;
    motion.clamped = bounded.clamped;
    motion.scale = channelValue(channels, target, "scale");
    motion.scaleX = channelValue(channels, target, "scale-x");
    motion.scaleY = channelValue(channels, target, "scale-y");
    motion.rotateZ = channelValue(channels, target, "rotate-z");
    motion.rotateY = channelValue(channels, target, "rotate-y");
    motion.opacity = channelValue(channels, target, "opacity");
    motion.glow = channelValue(channels, target, "glow");
    // A flat card turning away from the viewer catches the light on its
    // leading edge. The highlight follows the turn rather than being animated
    // separately, so it can never drift out of step with the rotation.
    motion.highlight = Math.sin(motion.rotateY * Math.PI / 180);
    motion.active = motion.x !== 0 || motion.y !== 0
        || motion.scale !== 1 || motion.scaleX !== 1 || motion.scaleY !== 1
        || motion.rotateZ !== 0 || motion.rotateY !== 0
        || motion.opacity !== 1 || motion.glow !== 0;
    return motion;
}

// Horizontal compression of a flat card turned around its vertical axis. This
// is the 2D/skinned reading of a Y-axis turn: the card narrows towards its
// centre as it turns, and never inverts.
function turnCompression(rotateY) {
    return Math.max(0.02, Math.abs(Math.cos(number(rotateY, 0) * Math.PI / 180)));
}

// Neighbour influence: how strongly an entry follows the hovered one, as a
// function of how many positions away it sits.
//
// This is visual influence only. It scales what is drawn and never the entry's
// logical size, position or hit area, so magnifying an icon cannot move the
// layout underneath it. Physical rearrangement is a separate capability and is
// deliberately not wired to this.
//
// `linear` with a reach of one icon is the default: a hover moves the
// hovered icon alone; a wider reach spreads it to the neighbours.
function magnificationInfluence(indexDistance, radius, falloff) {
    var distance = Math.abs(number(indexDistance, 0));
    var reach = Math.max(0.0001, number(radius, 1.0));
    if (distance >= reach)
        return 0;
    var progress = distance / reach;
    switch (String(falloff || "linear")) {
    case "cosine":
        return 0.5 * (1 + Math.cos(Math.PI * progress));
    case "gaussian":
        // Bounded on purpose: a gaussian never reaches zero, so it is cut off
        // at the declared reach rather than influencing the whole panel.
        var sigma = 0.5;
        return Math.exp(-(progress * progress) / (2 * sigma * sigma));
    default:
        return 1 - progress;
    }
}

// The scale a neighbour draws at for a given influence. Resting is exactly 1,
// and the hovered entry itself reaches the configured magnification.
function magnificationScale(magnification, influence) {
    var peak = Math.max(1, number(magnification, 1));
    return 1 + (peak - 1) * clamp(number(influence, 0), 0, 1);
}

// Flat-card perspective around the vertical axis: translate the centre to the
// origin, turn about Y, divide by the viewing distance, translate back. This is
// the 2D/skinned reading of a Y-axis turn - the card narrows and one edge
// recedes. No mesh is involved; AD-0015 owns true 3D.
function turnMatrix(angle, itemWidth, itemHeight, viewDistance) {
    var radians = number(angle, 0) * Math.PI / 180;
    var cosine = Math.cos(radians);
    var sine = Math.sin(radians);
    var distance = Math.max(1, number(viewDistance, 0)
                            || Math.max(1, number(itemWidth, 1)) * 2.4);
    var centerX = number(itemWidth, 0) / 2;
    var centerY = number(itemHeight, 0) / 2;
    var toOrigin = Qt.matrix4x4(1, 0, 0, -centerX,
                                0, 1, 0, -centerY,
                                0, 0, 1, 0,
                                0, 0, 0, 1);
    var turn = Qt.matrix4x4(cosine, 0, sine, 0,
                            0, 1, 0, 0,
                            -sine, 0, cosine, 0,
                            0, 0, 0, 1);
    var perspective = Qt.matrix4x4(1, 0, 0, 0,
                                   0, 1, 0, 0,
                                   0, 0, 1, 0,
                                   0, 0, -1 / distance, 1);
    var fromOrigin = Qt.matrix4x4(1, 0, 0, centerX,
                                  0, 1, 0, centerY,
                                  0, 0, 1, 0,
                                  0, 0, 0, 1);
    return fromOrigin.times(perspective).times(turn).times(toOrigin);
}

// How many times as fast as declared the icons' motions run: a profile's
// timings are for a cycle of 170 ms.
function profileSpeed(duration, speed) {
    return 170 / Math.max(1, number(duration, 0) || 170) * Math.max(0.2, number(speed, 0) || 1);
}

// Whether a track turns something the whole way round, once or more, and starts
// again from there. A part of such a turn would jump back at its end, so the
// user's intensity leaves it whole.
function turnsWhole(property, track) {
    var turn = number(track.to, 0) - number(track.from, 0);
    return ["rotate-x", "rotate-y", "rotate-z", "orbit", "spiral", "path-rotation"].indexOf(String(property)) >= 0
        && String(track.direction || "normal") !== "alternate" && turn !== 0 && turn % 360 === 0;
}

// The largest displacement, in logical units, the given profiles can reach at
// the given intensity. Hosts use it to reserve headroom so an effect is not
// clipped by the panel it lives in.
function maximumDisplacement(profiles, intensity) {
    var list = profiles || [];
    var scale = Math.max(0, number(intensity, 1));
    var largest = 0;
    for (var index = 0; index < list.length; ++index) {
        var profile = list[index];
        if (!profile || profile.valid === false)
            continue;
        var tracks = profile.tracks || [];
        for (var trackIndex = 0; trackIndex < tracks.length; ++trackIndex) {
            var track = tracks[trackIndex];
            if (!track || TRANSLATION_PROPERTIES.indexOf(
                    String(track.property)) < 0)
                continue;
            var trackScale = clamp(number(track.intensityScale, 1), 0, 10);
            var reach = Math.max(Math.abs(number(track.from, 0)),
                                 Math.abs(number(track.to, 0)));
            largest = Math.max(largest, reach * scale * trackScale);
        }
    }
    return largest;
}

// The most an icon is swollen by the chosen animations, as a factor of its
// size: the counterpart of maximumDisplacement for the scale tracks. A
// track's end is scaled by the intensity as AnimationProfileRuntime scales
// it; a track that shrinks counts as 1. The icon's own scale wraps its tile
// and its picture, so theirs multiply it.
function maximumScale(profiles, intensity) {
    var list = profiles || [];
    var strength = clamp(number(intensity, 1), 0, 10);
    var largest = 1;
    for (var index = 0; index < list.length; ++index) {
        var profile = list[index];
        if (!profile || profile.valid === false)
            continue;
        // Per target: the largest whole scale times the largest one-way one.
        var whole = {}, oneWay = {};
        var tracks = profile.tracks || [];
        for (var trackIndex = 0; trackIndex < tracks.length; ++trackIndex) {
            var track = tracks[trackIndex];
            var property = track ? String(track.property) : "";
            if (property !== "scale" && property !== "scale-x" && property !== "scale-y")
                continue;
            var target = String(track.target || profile.target || "icon");
            var trackScale = clamp(number(track.intensityScale, 1), 0, 10);
            var end = Math.max(number(track.from, 1), number(track.to, 1));
            var swell = 1 + Math.max(0, end - 1) * strength * trackScale;
            var into = property === "scale" ? whole : oneWay;
            into[target] = Math.max(into[target] || 1, swell);
        }
        var scaleOf = function(name) { return (whole[name] || 1) * Math.max(oneWay[name] || 1, 1); };
        largest = Math.max(largest, scaleOf("icon") * Math.max(scaleOf("tile"), scaleOf("glyph"), 1));
    }
    return largest;
}

// How much farther a tile reaches when the chosen animations turn it, as a
// factor of its reach: a square tile turned by an angle reaches its cosine
// plus its sine of its half size, the square root of two at 45 degrees and
// beyond (a whole turn). Turns of the icon or of its tile count; the picture
// turning on its tile leaves the tile where it is.
function maximumTurnReach(profiles, intensity) {
    var list = profiles || [];
    var strength = clamp(number(intensity, 1), 0, 10);
    var widest = 0;
    for (var index = 0; index < list.length; ++index) {
        var profile = list[index];
        if (!profile || profile.valid === false)
            continue;
        var tracks = profile.tracks || [];
        for (var trackIndex = 0; trackIndex < tracks.length; ++trackIndex) {
            var track = tracks[trackIndex];
            if (!track || String(track.property) !== "rotate-z")
                continue;
            var target = String(track.target || profile.target || "icon");
            if (target !== "icon" && target !== "tile")
                continue;
            var trackScale = clamp(number(track.intensityScale, 1), 0, 10);
            var amplitude = Math.max(Math.abs(number(track.from, 0)), Math.abs(number(track.to, 0)));
            widest = Math.max(widest, turnsWhole("rotate-z", track) ? amplitude : amplitude * strength * trackScale);
        }
    }
    if (widest >= 45)
        return Math.SQRT2;
    var turn = widest * Math.PI / 180;
    return Math.cos(turn) + Math.sin(turn);
}

// How far an icon may grow when its panel must hold its tile whole: the
// magnification asked for, no more than keeps the grown tile, swollen by
// its animation and moved by its hop, within half the panel's thickness
// from the panel's middle. `reach` is how far the tile reaches from its
// middle at rest (at least half its cell); the hop is the room the panel
// leaves it. A panel without a thickness holds no limit.
function magnificationWithin(thickness, cell, reach, magnification, scale, shift) {
    var set = Math.max(1, number(magnification, 1));
    var depth = number(thickness, 0);
    if (!(depth > 0))
        return set;
    var size = Math.max(0, number(cell, 0));
    var half = Math.max(size / 2, number(reach, 0));
    var hop = Math.min(Math.max(0, number(shift, 0)), Math.max(0, (depth - size) / 2));
    var grownHalf = half * Math.max(1, number(scale, 1)) + hop;
    if (!(grownHalf > 0))
        return set;
    return Math.max(1, Math.min(set, depth / 2 / grownHalf));
}

// The four folder motions: how far a folder has opened, 0 shut and 1
// open, at time `t` through its animation, 0 to 1. An opening runs t up and a
// closing runs it down, so the closing plays the same motion backwards.
// outCubic, outBack and outElastic are Qt's curves of those names; spring is
// a damped spring let go from rest: slower to start than any of them, it
// swings past its place once and settles.
function folderEasing(name, t) {
    var time = clamp(number(t, 0), 0, 1);
    if (time <= 0)
        return 0;
    if (time >= 1)
        return 1;
    var back = time - 1;
    switch (String(name || "")) {
    case "outCubic":
        return 1 + back * back * back;
    case "outElastic":
        // QEasingCurve::OutElastic: amplitude 1, period 0.3.
        return Math.pow(2, -10 * time)
            * Math.sin((time - 0.3 / 4) * 2 * Math.PI / 0.3) + 1;
    case "spring":
        // x'' + 2 zeta w x' + w^2 x = w^2 from rest: zeta 0.4, within 0.1%
        // of its place by the end.
        var damping = 0.4;
        var decay = 5;
        var swing = decay / damping * Math.sqrt(1 - damping * damping);
        return 1 - Math.exp(-decay * time)
            * (Math.cos(swing * time) + decay / swing * Math.sin(swing * time));
    default:
        // QEasingCurve::OutBack: overshoot 1.70158.
        return 1 + 2.70158 * back * back * back + 1.70158 * back * back;
    }
}
