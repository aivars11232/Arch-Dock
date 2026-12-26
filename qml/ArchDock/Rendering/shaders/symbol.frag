#version 440
// Letters and symbols drawn as if they stood solid on the panel: rounded at
// their edges, lit from the upper left, darker and deeper in colour towards
// their foot, with light thrown back from below, a gleam, a soft shadow and,
// where their style has it, a glow, a metal's reflections, clear glass or a
// thin film's colours. Their shape is the alpha of `source`, a picture of them
// some times as fine as the screen.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    // Their colour at the top and at the foot, and that of the shadow and the
    // glow (each with how strong it is).
    vec4 upper;
    vec4 lower;
    vec4 shadow;
    vec4 glow;
    // This item in pixels, and one of them in the picture.
    vec2 size;
    vec2 one;
    // Where they start and end down this item, a 24th of their size, and one
    // pixel of the screen.
    float top2;
    float foot2;
    float unit;
    float fine;
    // How rounded they are, how strong the light on their edges, the shade,
    // the light from below and the gleam are, and how small the gleam is.
    float bevel;
    float rim;
    float shade;
    float back;
    float shine;
    float sharp;
    // How far the shadow falls, and how much of them is clear, metal or film.
    float drop;
    float clear;
    float metal;
    float film;
};
layout(binding = 1) uniform sampler2D source;

float at(vec2 p) { return texture(source, p * one).a; }
// Which of eight ways, and those between them.
vec2 way(int k, float turn) { float a = 0.7853982 * float(k) + turn; return vec2(cos(a), sin(a)); }
// The shape blurred so far, seen `p`.
float soft(vec2 p, float r)
{
    float sum = at(p) * 1.2, weight = 1.2;
    for (int k = 0; k < 8; ++k) {
        sum += at(p + way(k, 0.0) * r * 0.75) + at(p + way(k, 0.3927) * r * 1.5) * 0.5;
        weight += 1.5;
    }
    return sum / weight;
}

void main()
{
    vec2 p = qt_TexCoord0 * size;
    float e = 0.25 * fine;
    // Small letters are all edge: lit as large ones they would be half in the
    // dark and break up, so they are the flatter and the fuller the smaller
    // they are on the screen.
    float large = smoothstep(11.0, 30.0, 24.0 * unit / fine);
    float shape = 0.25 * (at(p + vec2(e, e)) + at(p + vec2(-e, e)) + at(p + vec2(e, -e)) + at(p - vec2(e, e)));
    shape = pow(shape, mix(0.62, 1.0, large));
    vec4 under = vec4(0.0);
    if (glow.a > 0.0) {
        float g = clamp((soft(p, 3.4 * unit) * 0.9 + soft(p, 1.3 * unit) * 0.5) * glow.a, 0.0, 1.0);
        under = vec4(glow.rgb * g, g);
    }
    if (shadow.a > 0.0) {
        float s = clamp(soft(p - vec2(0.45, 1.3) * unit * drop, 1.3 * unit * drop) * shadow.a, 0.0, 1.0);
        under = under * (1.0 - s) + vec4(shadow.rgb * s, s);
    }
    vec4 own = vec4(0.0);
    if (shape > 0.004) {
        // How it leans here: the way its height falls, near by and farther off.
        float b = max(bevel * unit, 0.35 * fine);
        vec2 lean = vec2(0.0);
        for (int k = 0; k < 8; ++k) {
            vec2 near = way(k, 0.0), far = way(k, 0.3927);
            lean += near * at(p + near * b * 0.8) * 0.6 / (b * 0.8) * 0.25;
            lean += far * at(p + far * b * 1.9) * 0.4 / (b * 1.9) * 0.25;
        }
        vec3 n = normalize(vec3(-lean * 3.4 * b, 1.0));
        vec3 light = normalize(vec3(-0.42, -0.78, 0.72));
        float d = dot(n, light) - light.z;
        float v = clamp((p.y - top2) / max(1.0, foot2 - top2), 0.0, 1.0);
        vec3 c = mix(upper.rgb, lower.rgb, v);
        if (metal > 0.0) {
            // A room seen in it: the sky, a dark horizon, the ground.
            float t = clamp(0.5 + n.y * 0.62 + (v - 0.5) * 0.5, 0.0, 1.0);
            float band = mix(1.12, 1.02, smoothstep(0.0, 0.3, t));
            band = mix(band, 0.82, smoothstep(0.3, 0.47, t));
            band = mix(band, 0.38, smoothstep(0.47, 0.53, t));
            band = mix(band, 0.72, smoothstep(0.53, 0.72, t));
            band = mix(band, 1.05, smoothstep(0.72, 1.0, t));
            c = mix(c, c * band, metal * mix(0.25, 1.0, large));
        }
        if (film > 0.0) {
            float f = (n.x * 0.9 + n.y * 0.7) * 1.4 + v * 0.5;
            vec3 skin = 0.5 + 0.5 * cos(6.2832 * (vec3(f) + vec3(0.0, 0.33, 0.67)));
            c = mix(c, c * 0.35 + skin * 0.75, film * mix(0.3, 1.0, large));
        }
        c += (1.0 - c) * clamp(max(d, 0.0) * rim * mix(0.7, 1.9, large), 0.0, 1.0);
        c *= 1.0 - clamp(max(-d, 0.0) * shade * mix(0.2, 1.7, large), 0.0, 0.85) * (1.0 - lower.rgb * 0.35);
        float below = clamp(n.x * 0.3 + n.y * 0.85 - 0.35, 0.0, 1.0) * back * 1.6;
        c += (upper.rgb * 0.6 + 0.4 - c) * clamp(below, 0.0, 1.0);
        float gleam = pow(clamp(dot(n, normalize(light + vec3(0.0, 0.0, 1.0))), 0.0, 1.0), sharp) * clamp(1.0 - v * 1.15, 0.0, 1.0);
        c += (1.0 - c) * gleam * shine;
        float a = shape * (1.0 - clear * large * (1.0 - clamp(length(n.xy) * 1.5, 0.0, 1.0)));
        own = vec4(clamp(c, 0.0, 1.0) * a, a);
    }
    fragColor = (own + under * (1.0 - own.a)) * qt_Opacity;
}
