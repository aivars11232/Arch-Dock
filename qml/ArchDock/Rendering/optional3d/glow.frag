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
// nine, or seven when not `fine`; so read, half the reads give the same blur,
// wherever between its pixels the picture is read. (Qt's takes the nine from
// two rows; the blur down is that much wider and lower instead.)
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
        c = pair(x - 4.0, left.xy, y) + pair(x - 2.0, left.zw, y) + pair(x, middle, y)
            + pair(x + 2.0, right.xy, y) + pair(x + 4.0, right.zw, y);
    } else {
        vec4 left = mix(vec4(0.106595, 0.140367, 0.165569, 0.174938), vec4(0.0, 0.106595, 0.140367, 0.165569), past);
        vec4 right = mix(vec4(0.165569, 0.140367, 0.106595, 0.0), vec4(0.174938, 0.165569, 0.140367, 0.106595), past);
        c = pair(x - 3.0, left.xy, y) + pair(x - 1.0, left.zw, y)
            + pair(x + 1.0, right.xy, y) + pair(x + 3.0, right.zw, y);
    }
    return c * strength;
}

// The first blur across on a scaled display: the same weights, each for as many
// of its finer pixels, beside each other and below, as one was.
vec4 acrossFiner()
{
    const float nine[5] = float[5](0.152781, 0.144599, 0.122589, 0.093095, 0.063327);
    const float seven[5] = float[5](0.174938, 0.165569, 0.140367, 0.106595, 0.0);
    vec2 step = finerPixels / INPUT_SIZE.xy;
    vec4 c = vec4(0.0);
    for (int k = -4; k <= 4; ++k) {
        float weight = 0.5 * (fine ? nine[abs(k)] : seven[abs(k)]);
        float x = INPUT_UV.x + float(k) * step.x;
        c += weight * (textureLod(INPUT, vec2(x, INPUT_UV.y - 0.5 * step.y), 0.0)
                       + textureLod(INPUT, vec2(x, INPUT_UV.y + 0.5 * step.y), 0.0));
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
    vec2 middle = INPUT_UV + vec2(0.0, fine ? 0.25 / INPUT_SIZE.y : 0.0);
    vec2 away = vec2(0.0, (fine ? 1.369428 : 1.344674) / INPUT_SIZE.y);
    vec4 c = textureLod(INPUT, middle, 0.0) * 0.288713;
    c += (textureLod(INPUT, middle + away, 0.0) + textureLod(INPUT, middle - away, 0.0)) * 0.355643;
    return c * strength;
}

// The sum of the wider blurs read smoothly (a cubic B-spline over its pixels,
// in four reads), so that no step of it shows when it is spread out.
vec3 wideSmoothly()
{
    vec2 grid = vec2(textureSize(wideLight, 0));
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
    return before.y * (before.x * textureLod(wideLight, p, 0.0).rgb + after.x * textureLod(wideLight, vec2(q.x, p.y), 0.0).rgb)
         + after.y * (before.x * textureLod(wideLight, vec2(p.x, q.y), 0.0).rgb + after.x * textureLod(wideLight, q, 0.0).rgb);
}

// Light in the screen's colours (sRGB).
vec3 shown(vec3 light)
{
    vec3 c = clamp(light, vec3(0.0), vec3(1.0));
    return mix(1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, 12.92 * c, vec3(lessThan(c, vec3(0.0031308))));
}

// The picture as the screen shows it, its glow laid over it. Outside the scene
// the glow stays light on nothing, so the desktop shows through it. A trace of
// it less, about one step of the screen's colours, ends it inside the view.
vec4 finished()
{
    vec4 scene = sound(texture(INPUT, INPUT_UV));
    vec3 light = textureLod(wideLight, INPUT_UV, 0.0).rgb * intensity - 0.0004;
    return vec4(shown(scene.rgb) + shown(light), scene.a);
}

void MAIN()
{
    if (part == 0) FRAGCOLOR = brightOnly(finerPixels > 1.01 ? acrossFiner() : across());
    else if (part == 1) FRAGCOLOR = across();
    else if (part == 2) FRAGCOLOR = down();
    else if (part == 3) FRAGCOLOR = vec4(textureLod(fineLight, INPUT_UV, 0.0).rgb + wideSmoothly(), 1.0);
    else FRAGCOLOR = finished();
}
