#version 440
// A bubble of glass over the picture of what lies under it: a rounded box
// that bends the picture near its rim as a lens does, blurs it as far as
// asked, lays a thin veil of colour over it and catches the light at its
// upper left and, fainter, its lower right. A soft shadow lies round it.
// The distance to a rounded box is Inigo Quilez's well-known formula. In the
// look's own colours its rim is a line of light or of metal all round, with a
// dark one inside it.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // The colour of the veil, not multiplied by how strong it is (its fourth).
    vec4 veil;
    // This item in pixels, and half the bubble in its middle.
    vec2 size;
    vec2 halfBox;
    // Where this item's corner lies in the picture and how large one pixel is there.
    vec2 origin;
    vec2 one;
    float corner;
    // How far the blur reaches, in pixels, and how strongly the rim bends.
    float blurs;
    float bend;
    // How bright its edge shines.
    float shine;
    // One pixel of the screen, and how strong the shadow round it is.
    float fine;
    float shade;
    // Which outline it has (WidgetGlass.js: `outline`), and how strongly its
    // rim shines round it.
    float form;
    float glow;
    // The rim's own colour, and how much of it is in that.
    vec4 lamp;
    // The colour of what else it has in the look's manner, and what that is
    // (WidgetGlass.js: `marks`).
    vec4 trim;
    float mark;
};
layout(binding = 1) uniform sampler2D look;

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1.0, 0.0)), f.x), mix(hash(i + vec2(0.0, 1.0)), hash(i + vec2(1.0, 1.0)), f.x), f.y);
}
bool has(float one) { return abs(mark - one) < 0.5; }
// How far `p` lies from a leaf that grows from `foot` along `way`, and how far
// along it and across it that is.
vec3 leaf(vec2 p, vec2 foot, vec2 way, float len, float wide)
{
    vec2 q = p - foot;
    float on = dot(q, way) / len, off = dot(q, vec2(-way.y, way.x)), at = clamp(on, 0.0, 1.0);
    float side = wide * 2.6 * at * pow(1.0 - at, 0.7);
    return vec3(max(abs(off) - side, max(-on, on - 1.0) * len), on, off / max(side, 0.3));
}

float outline(vec2 p)
{
    vec2 q = abs(p) - halfBox;
    if (form > 2.5)
        return max(length(max(q, 0.0)) + min(max(q.x, q.y), 0.0), corner - length(q));
    if (form > 1.5) {
        // Straight sides, and at either end two arcs that go on from them and meet.
        bool down = halfBox.y > halfBox.x;
        vec2 a = down ? abs(p.yx) : abs(p), wide = down ? halfBox.yx : halfBox;
        float end = min(corner, wide.x), arc = (end * end + wide.y * wide.y) / (2.0 * wide.y), on = a.x - wide.x + end;
        return on > 0.0 ? length(vec2(on, a.y + arc - wide.y)) - arc : a.y - wide.y;
    }
    if (form > 0.5)
        return max(max(q.x, q.y), (q.x + q.y + corner) * 0.7071068);
    q += corner;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - corner;
}

// Hewn from stone its edge is uneven.
float box(vec2 p)
{
    return outline(p) + (has(6.0) ? 1.5 * noise(p * 0.32 + 3.0) + 0.5 * noise(p * 0.9) - 0.4 : 0.0);
}

void main()
{
    vec2 p = (qt_TexCoord0 - 0.5) * size;
    float d = box(p);
    float inside = clamp(0.5 - d / fine, 0.0, 1.0);
    float under = box(p - vec2(0.0, 1.0));
    float dark = shade * (1.0 - smoothstep(-1.0, 4.0, under));
    vec4 glass = vec4(0.0);
    if (inside > 0.0) {
        // Which way out the nearest part of the rim lies.
        vec2 out2 = vec2(box(p + vec2(0.5, 0.0)) - box(p - vec2(0.5, 0.0)),
                         box(p + vec2(0.0, 0.5)) - box(p - vec2(0.0, 0.5)));
        out2 = length(out2) > 0.001 ? normalize(out2) : vec2(0.0);
        float deep = max(1.0, min(halfBox.x, halfBox.y));
        float rim = smoothstep(-0.7 * deep, 0.0, d);
        vec2 at = p - out2 * rim * rim * bend * deep * 0.55;
        vec2 uv = origin + (at + 0.5 * size) * one;
        vec4 seen = texture(look, uv);
        if (blurs > 0.0) {
            // Two rings of eight round it, from the smaller copies of the picture.
            float small = max(0.0, log2(max(1.0, blurs * 0.45 / fine)));
            vec4 sum = texture(look, uv, small) * 2.0;
            float weight = 2.0;
            for (int k = 0; k < 8; ++k) {
                float turn = 0.7853982 * float(k);
                vec2 way = vec2(cos(turn), sin(turn));
                sum += texture(look, uv + way * one * blurs * 0.55, small) * 1.0;
                vec2 half2 = vec2(cos(turn + 0.3926991), sin(turn + 0.3926991));
                sum += texture(look, uv + half2 * one * blurs * 1.1, small) * 0.55;
                weight += 1.55;
            }
            seen = sum / weight;
        }
        glass = seen * (1.0 - veil.a) + vec4(veil.rgb * veil.a, veil.a);
        // The light from above: a soft sheen on its upper part, and its rim.
        float up = clamp(0.5 - 0.5 * p.y / halfBox.y, 0.0, 1.0);
        float sheen = 0.16 * shine * up * up;
        float line = smoothstep(-1.6, -0.3, d);
        float turned = dot(out2, vec2(-0.7071068, -0.7071068));
        float lit = 0.16 + 0.84 * pow(max(turned, 0.0), 1.5) + 0.45 * pow(max(-turned, 0.0), 2.0);
        // What else it has: `a` along it and across it.
        bool down = halfBox.y > halfBox.x;
        vec2 a = down ? p.yx : p, wide = down ? halfBox.yx : halfBox;
        float topLeft = dot(out2, vec2(-0.5547, -0.8321));
        if (has(7.0)) {
            // Water in its lower part.
            float level = halfBox.y * 0.34 + 1.5 * sin(p.x * 0.21) + 0.6 * sin(p.x * 0.083 + 1.7);
            float wet = smoothstep(-0.7, 0.7, p.y - level);
            glass.rgb = mix(glass.rgb, glass.rgb * 0.72 + trim.rgb * 0.3 * glass.a, wet);
            glass.rgb += trim.rgb * 0.55 * (1.0 - smoothstep(0.3, 1.5, abs(p.y - level))) * glass.a;
        } else if (has(8.0)) {
            // Stars, fewer and fainter where the letters stand.
            float quiet = mix(0.35, 1.0, smoothstep(-0.55 * deep, -0.2 * deep, d));
            for (int k = 0; k < 2; ++k) {
                float step2 = k == 0 ? 11.0 : 7.0;
                vec2 cell = floor(p / step2) + float(k) * 37.0;
                vec2 spot = (cell - float(k) * 37.0 + 0.2 + 0.6 * vec2(hash(cell), hash(cell + 9.0))) * step2;
                float size = 0.5 + 0.7 * hash(cell + 4.0), far = length(p - spot);
                float star = hash(cell + 17.0) > 0.55 ? 1.0 - smoothstep(size * 0.4, size * 1.5, far) : 0.0;
                glass.rgb += mix(vec3(1.0), trim.rgb, 0.5) * star * quiet * (k == 0 ? 0.75 : 0.4) * glass.a;
            }
        } else if (has(9.0)) {
            // Cut as a stone: slanting faces round a flat one, which holds the
            // letters.
            float face = smoothstep(-0.24 * deep - 0.6, -0.24 * deep + 0.6, d);
            glass.rgb = mix(glass.rgb, topLeft > 0.0 ? mix(glass.rgb, vec3(glass.a), 0.42 * topLeft) : glass.rgb * (1.0 + 0.5 * topLeft), face);
            glass.rgb += trim.rgb * 0.3 * (1.0 - smoothstep(0.2, 1.1, abs(d + 0.24 * deep))) * glass.a;
        } else if (has(11.0)) {
            // The light of a fire under it, and sparks.
            float heat = smoothstep(-0.3, 1.0, p.y / halfBox.y);
            glass.rgb += trim.rgb * 0.42 * heat * heat * glass.a;
            vec2 cell = floor(p / 8.0), spot = (cell + 0.2 + 0.6 * vec2(hash(cell), hash(cell + 5.0))) * 8.0;
            float spark = hash(cell + 2.0) > 0.62 ? 1.0 - smoothstep(0.3, 1.3, length(p - spot)) : 0.0;
            glass.rgb += (trim.rgb + 0.25) * spark * (0.25 + 0.75 * heat) * mix(0.3, 0.8, smoothstep(-0.5 * deep, -0.25 * deep, d)) * glass.a;
        } else if (has(12.0)) {
            // Frost creeping in from its edge, farther at its ends than
            // where the letters stand.
            float grown = deep * mix(0.17, 0.42, smoothstep(wide.x - 1.3 * wide.y, wide.x - 0.4 * wide.y, abs(a.x)));
            float ice = smoothstep(-grown, -0.02 * deep, d + 0.83 * grown * (noise(p * 0.45) - 0.45) + 0.33 * grown * noise(p * 1.3));
            glass = mix(glass, vec4(0.93, 0.97, 1.0, 1.0), 0.62 * ice);
        } else if (has(13.0) && wide.x > 1.7 * wide.y) {
            // Coloured panes in lead at both its ends.
            float end = wide.x - abs(a.x), room = 0.62 * corner;
            vec3 pane = a.y * sign(a.x) > 0.0 ? vec3(0.78, 0.16, 0.26) : vec3(0.16, 0.36, 0.84);
            float inPane = 1.0 - smoothstep(room - 0.5, room + 0.5, end);
            glass = mix(glass, vec4(pane * (0.75 + 0.5 * noise(p * 0.5)), 1.0), 0.8 * inPane);
            float lead = max(1.0 - smoothstep(0.35, 1.1, abs(end - room)), inPane * (1.0 - smoothstep(0.3, 1.0, abs(a.y))));
            glass = mix(glass, vec4(lamp.rgb * 0.8, 1.0), 0.85 * lead);
        } else if (has(14.0)) {
            // Old parchment, its edges browned.
            float brown = smoothstep(-0.5 * deep, 0.0, d + 0.3 * deep * (noise(p * 0.22) - 0.5));
            glass.rgb *= 1.0 - 0.5 * brown * vec3(0.55, 0.8, 1.0);
            glass.rgb *= 0.96 + 0.08 * noise(p * vec2(0.5, 1.6));
        } else if (has(6.0)) {
            glass.rgb *= 0.86 + 0.28 * noise(p * 0.7);
        }
        // A line of light is as bright all round, one of metal nearly so.
        lit = mix(lit, glow > 0.0 ? 1.0 : 0.55 + 0.45 * turned, lamp.a);
        glass.rgb *= 1.0 - lamp.a * 0.45 * smoothstep(-3.6, -2.2, d) * (1.0 - smoothstep(-2.2, -1.2, d));
        glass.rgb += lamp.rgb * glow * 0.28 * smoothstep(-0.55 * deep, 0.0, d) * glass.a;
        glass = glass * (1.0 - sheen) + vec4(sheen);
        float light = clamp(line * lit * (shine + 0.5 * lamp.a * step(0.01, shine) * (1.0 - shine)), 0.0, 1.0);
        vec3 rimmed = mix(vec3(1.0), lamp.rgb, lamp.a);
        if (has(10.0)) {
            // A rim wound as a stick of candy.
            float wound = smoothstep(0.42, 0.58, abs(fract((p.x + p.y) / 9.0) * 2.0 - 1.0));
            rimmed = mix(vec3(1.0), trim.rgb * vec3(1.0, 0.35, 0.5), wound) * (0.8 + 0.25 * topLeft);
            light = smoothstep(-3.4, -2.6, d);
        } else if (has(3.0)) {
            // Its rim is heavier in the middle of each side.
            float bold = max(1.0 - smoothstep(0.16 * wide.x - 0.5, 0.16 * wide.x + 0.5, abs(a.x)),
                             wide.x - abs(a.x) < wide.y * 0.7 ? 1.0 - smoothstep(0.34 * wide.y - 0.5, 0.34 * wide.y + 0.5, abs(a.y)) : 0.0);
            light = max(light, bold * smoothstep(-2.9, -2.1, d) * min(1.0, shine + 0.3));
        }
        glass = glass * (1.0 - light) + vec4(rimmed, 1.0) * light;
        // Domes let into it: a stud in either end, rivets in its corners, or
        // beads along its rim.
        float dome = 1.0, size = 1.0;
        vec2 up2 = vec2(1000.0);
        if (has(1.0) && wide.x > 1.7 * wide.y) {
            size = clamp(0.17 * deep, 2.0, 4.5);
            up2 = vec2(abs(a.x) - wide.x + (form > 1.5 && form < 2.5 ? 0.42 * corner : 0.42 * deep), a.y);
            up2.x *= sign(a.x);
            up2 = down ? up2.yx : up2;
        } else if (has(2.0)) {
            size = clamp(0.085 * deep, 1.1, 2.4);
            float in2 = max(0.27 * deep, 3.4);
            vec2 corner2 = halfBox - vec2(down ? in2 : max(in2, 0.85 * corner), down ? max(in2, 0.85 * corner) : in2);
            up2 = (abs(p) - corner2) * sign(p);
        } else if (has(4.0)) {
            size = clamp(0.075 * deep, 1.05, 2.0);
            float turnAt = wide.x - corner, on = abs(a.x) <= turnAt || form > 0.5 ? a.x
                : sign(a.x) * (turnAt + corner * atan(abs(a.x) - turnAt, abs(a.y)));
            float each = 2.9 * size;
            up2 = vec2((fract(on / each + 0.5) - 0.5) * each, d + 1.35 * size);
        }
        if (mark > 0.5 && mark < 4.5 && !has(3.0)) {
            dome = length(up2) / size;
            float on = 1.0 - smoothstep(1.0 - 0.6 / size, 1.0 + 0.4 / size, dome);
            float round2 = sqrt(max(0.0, 1.0 - dome * dome)), lights = clamp(0.5 * round2 + dot(up2 / size, vec2(-0.45, -0.6)), 0.0, 1.0);
            vec3 metal = trim.rgb * (0.35 + 0.95 * lights) + pow(lights, 6.0) * 0.6;
            glass = mix(glass * (1.0 - 0.45 * (1.0 - smoothstep(1.0, 1.0 + 1.6 / size, length(up2 - vec2(0.3, 0.6)) / size))), vec4(min(metal, 1.0), 1.0), on);
        }
    }
    float shining = glow * 0.55 * pow(1.0 - smoothstep(0.0, 6.0, d), 2.0);
    vec4 halo = vec4(lamp.rgb * shining, max(dark, 0.4 * shining));
    vec4 drawn = glass * inside + halo * (1.0 - inside);
    if (has(5.0)) {
        // Leaves that grow over two of its corners.
        float len = clamp(0.72 * min(halfBox.x, halfBox.y), 9.0, 16.0);
        for (int k = 0; k < 4; ++k) {
            float way = k < 2 ? 1.0 : -1.0;
            vec2 foot = way * (vec2(-halfBox.x, -halfBox.y) + vec2(2.5, 3.0));
            float turn = k == 0 ? 0.16 : k == 1 ? 1.22 : k == 2 ? 0.08 : 1.34;
            vec3 one = leaf(p, foot, way * vec2(cos(turn), sin(turn)), len * (mod(float(k), 2.0) < 0.5 ? 1.0 : 0.74), len * 0.2);
            float on = clamp(0.5 - one.x / fine, 0.0, 1.0), rib = 1.0 - smoothstep(0.08, 0.3, abs(one.z));
            float shadeOn = 0.35 * (1.0 - smoothstep(-0.5, 2.4, leaf(p - vec2(0.5, 1.2), foot, way * vec2(cos(turn), sin(turn)), len * (mod(float(k), 2.0) < 0.5 ? 1.0 : 0.74), len * 0.2).x));
            drawn = drawn * (1.0 - shadeOn) + vec4(0.0, 0.0, 0.0, shadeOn);
            vec3 green = trim.rgb * (0.78 + 0.42 * smoothstep(0.7, -0.7, one.z * way) - 0.16 * one.y) * (1.0 + 0.35 * rib);
            drawn = mix(drawn, vec4(min(green, 1.0), 1.0), on);
        }
    }
    fragColor = drawn * qt_Opacity;
}
