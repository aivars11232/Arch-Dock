#version 440

// What a bar's panelpaper looks like as a thing that stands out, laid over it:
// the relief of its pattern (`normals`, the look's own normal map) and a body
// whose edge is rounded. The light comes from the top left, more across the bar
// than along it, so that it shines along a round one and not on its end alone:
// what turns from it gets darker, what faces it lighter, and what lies flat
// stays as it is.

layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;

layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float relief;   // how many times as steep as in the map the pattern is
    float edge;     // how far in from its side the body is round, in pixels
    float down;     // 1: the bar runs down the screen
    vec2 size;      // the bar's band, in pixels
    vec2 repeats;   // how many times the pattern lies along it and across it
    vec2 start;     // where in the pattern it begins
};
layout(binding = 1) uniform sampler2D normals;

void main()
{
    vec2 p = qt_TexCoord0 * size;
    float radius = 0.5 * min(size.x, size.y);
    // From the line between the middles of its round ends.
    vec2 off = p - clamp(p, vec2(radius), size - radius);
    float away = length(off), inside = radius - away;
    vec2 slope = vec2(0.0);
    // Along the bar and across it from its outer side: one that runs down
    // is a bottom one turned a quarter clockwise. (How fine the pattern is
    // read there follows from its unbroken places, not from where it starts
    // anew, and those steps are taken for every pixel alike.)
    vec2 at = down > 0.5 ? vec2(qt_TexCoord0.y, 1.0 - qt_TexCoord0.x) : qt_TexCoord0;
    vec2 place = start + at * repeats, stepX = dFdx(place), stepY = dFdy(place);
    if (edge > 0.5 && away > 0.001) {
        float up = 0.86 * clamp(1.0 - inside / edge, 0.0, 1.0);
        slope = off / away * up / sqrt(1.0 - up * up);
    }
    if (relief > 0.001) {
        vec3 n = textureGrad(normals, fract(place), stepX, stepY).xyz * 2.0 - 1.0;
        vec2 lean = relief * vec2(n.x, -n.y) / max(0.2, n.z);
        // No part of it stands upright: that would be a black or a white dot.
        lean /= sqrt(1.0 + 1.5 * dot(lean, lean));
        slope += down > 0.5 ? vec2(-lean.y, lean.x) : lean;
    }
    vec3 normal = normalize(vec3(slope, 1.0));
    vec3 light = down > 0.5 ? vec3(-0.739, -0.18, 0.649) : vec3(-0.18, -0.739, 0.649);
    vec3 halfway = normalize(light + vec3(0.0, 0.0, 1.0));
    float shade = 0.58 + 0.42 * max(0.0, dot(normal, light)) / light.z;
    float shine = max(0.0, pow(max(0.0, dot(normal, halfway)), 24.0) - pow(halfway.z, 24.0));
    float dark = clamp(1.0 - shade, 0.0, 1.0);
    float bright = 0.52 * clamp(shade - 1.0, 0.0, 1.0) + 0.16 * shine;
    fragColor = vec4(vec3(bright), dark) * clamp(inside + 0.5, 0.0, 1.0) * qt_Opacity;
}
