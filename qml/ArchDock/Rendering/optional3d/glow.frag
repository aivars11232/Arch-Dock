// Every pass of the panel's glow (PanelGlow), `part` telling which. They are
// one shader on purpose: Qt Quick 3D (6.12) files a finished pipeline by the
// address of its shader and keeps it after the shader is gone, so a glow
// switched off and on again could be drawn with another pass's shader, and a
// panel with nothing bright on it glowed white. With one shader for all,
// whichever pipeline Qt picks is the right one.

// What a material could not work out (a division of nothing by nothing) is no
// light: spread by the blurs, one such pixel turned the whole panel white.
vec4 sound(vec4 c)
{
    return mix(max(c, vec4(0.0)), vec4(0.0), isnan(c));
}

// Two neighbouring pixels in one read, mixed by the filter as their weights
// ask.
vec4 pair(float first, vec2 weights, float y)
{
    float both = weights.x + weights.y;
    return textureLod(INPUT, vec2((first + weights.y / both) / INPUT_SIZE.x, y), 0.0) * both;
}

// A halving's blur across, with the Gaussian weights of Qt Quick 3D's glow:
// nine over two rows, or seven over one when not `fine`; so read, half the
// reads give the same blur, wherever between its pixels the picture is read.
vec4 across()
{
    // The pixel to the left of where it is read, and how far past it.
    float x = INPUT_UV.x * INPUT_SIZE.x - 0.5;
    float past = fract(x);
    x += 0.5 - past;
    float y = INPUT_UV.y;
    vec4 c;
    if (fine) {
        vec4 left = mix(vec4(0.063327, 0.093095, 0.122589, 0.144599), vec4(0.0, 0.063327, 0.093095, 0.122589), past);
        vec2 middle = mix(vec2(0.152781, 0.144599), vec2(0.144599, 0.152781), past);
        vec4 right = mix(vec4(0.122589, 0.093095, 0.063327, 0.0), vec4(0.144599, 0.122589, 0.093095, 0.063327), past);
        float below = y + 1.0 / INPUT_SIZE.y;
        c = pair(x - 4.0, left.xy, y) + pair(x - 2.0, left.zw, y) + pair(x, middle, y)
            + pair(x + 2.0, right.xy, y) + pair(x + 4.0, right.zw, y)
            + pair(x - 4.0, left.xy, below) + pair(x - 2.0, left.zw, below) + pair(x, middle, below)
            + pair(x + 2.0, right.xy, below) + pair(x + 4.0, right.zw, below);
        c *= 0.5;
    } else {
        vec4 left = mix(vec4(0.106595, 0.140367, 0.165569, 0.174938), vec4(0.0, 0.106595, 0.140367, 0.165569), past);
        vec4 right = mix(vec4(0.165569, 0.140367, 0.106595, 0.0), vec4(0.174938, 0.165569, 0.140367, 0.106595), past);
        c = pair(x - 3.0, left.xy, y) + pair(x - 1.0, left.zw, y)
            + pair(x + 1.0, right.xy, y) + pair(x + 3.0, right.zw, y);
    }
    return c * strength;
}

// Only what is brighter than white: from white (1) on, fully by three times
// as bright, at most 12.
vec4 brightOnly(vec4 c)
{
    c = sound(c);
    float brightest = max(c.r, max(c.g, c.b));
    return min(c * smoothstep(1.0, 3.0, brightest), vec4(12.0));
}

// A halving's blur down, five Gaussian weights read as three.
vec4 down()
{
    vec2 pixel = 1.0 / INPUT_SIZE;
    vec4 c = textureLod(INPUT, INPUT_UV, 0.0) * 0.288713;
    c += (textureLod(INPUT, INPUT_UV + vec2(0.0, 1.344674) * pixel, 0.0)
        + textureLod(INPUT, INPUT_UV - vec2(0.0, 1.344674) * pixel, 0.0)) * 0.355643;
    return c * strength;
}

// A blurred picture read smoothly (a cubic B-spline over a grid of `grid`
// pixels, in four reads), so that no step of it shows when it is spread out.
vec3 smoothly(sampler2D light, vec2 grid)
{
    vec2 at = INPUT_UV * grid + 0.5;
    vec2 a = fract(at);
    at -= a;
    vec2 a2 = a * a, a3 = a2 * a;
    vec2 w0 = (1.0 - 3.0 * a + 3.0 * a2 - a3) / 6.0;
    vec2 w1 = (4.0 - 6.0 * a2 + 3.0 * a3) / 6.0;
    vec2 w3 = a3 / 6.0;
    vec2 before = w0 + w1, after = 1.0 - before;
    vec2 p = (at - 1.5 + w1 / before) / grid;
    vec2 q = (at + 0.5 + w3 / after) / grid;
    return before.y * (before.x * textureLod(light, p, 0.0).rgb + after.x * textureLod(light, vec2(q.x, p.y), 0.0).rgb)
         + after.y * (before.x * textureLod(light, vec2(p.x, q.y), 0.0).rgb + after.x * textureLod(light, q, 0.0).rgb);
}

// The widest halvings (4 and up), added up at a quarter of the size.
vec3 farSum()
{
    vec3 sum = smoothly(light4, floor(INPUT_SIZE / 8.0));
    if (levels > 4) sum += smoothly(light5, floor(INPUT_SIZE / 16.0));
    if (levels > 5) sum += smoothly(light6, floor(INPUT_SIZE / 32.0));
    if (levels > 6) sum += smoothly(light7, floor(INPUT_SIZE / 64.0));
    return sum;
}

// Halvings 2 and 3, and that sum of the wider ones, at half the size.
vec3 nearSum()
{
    vec3 sum = smoothly(light2, floor(INPUT_SIZE / 2.0)) + smoothly(light3, floor(INPUT_SIZE / 4.0));
    if (levels > 3) sum += textureLod(farLight, INPUT_UV, 0.0).rgb;
    return sum;
}

// Light in the screen's colours (sRGB).
vec3 shown(vec3 light)
{
    vec3 c = clamp(light, vec3(0.0), vec3(1.0));
    return mix(1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, 12.92 * c, vec3(lessThan(c, vec3(0.0031308))));
}

// The picture as the screen shows it, its glow laid over it: the finest
// halving, smoothed over a pixel either way, and the wider ones' sum. Outside
// the scene the glow stays light on nothing, so the desktop shows through it.
vec4 finished()
{
    vec4 scene = sound(texture(INPUT, INPUT_UV));
    vec2 pixel = 1.0 / INPUT_SIZE;
    vec2 p = INPUT_UV - 0.2 * pixel, q = INPUT_UV + pixel;
    vec3 light = (25.0 * textureLod(light1, p, 0.0).rgb + 5.0 * textureLod(light1, vec2(q.x, p.y), 0.0).rgb
        + 5.0 * textureLod(light1, vec2(p.x, q.y), 0.0).rgb + textureLod(light1, q, 0.0).rgb) / 36.0;
    light += textureLod(nearLight, INPUT_UV, 0.0).rgb;
    return vec4(shown(scene.rgb) + shown(light * intensity), scene.a);
}

void MAIN()
{
    if (part == 0) FRAGCOLOR = brightOnly(across());
    else if (part == 1) FRAGCOLOR = across();
    else if (part == 2) FRAGCOLOR = down();
    else if (part == 3) FRAGCOLOR = vec4(farSum(), 1.0);
    else if (part == 4) FRAGCOLOR = vec4(nearSum(), 1.0);
    else FRAGCOLOR = finished();
}
