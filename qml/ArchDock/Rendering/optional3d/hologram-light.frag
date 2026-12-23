// A projector's light in a 3D scene: the flat panels' light
// (shaders/hologram-beam.frag), on a strip facing the viewer, its foot at
// the opening. See that shader for the light and its motion.
float hash(vec2 p) { return fract(sin(dot(p, vec2(12.9898, 78.233)) + seed) * 43758.5453); }

// The picture's main colour: its covered parts' average, as bright as light.
VARYING vec2 pictureUv;
VARYING vec3 worldPoint;
VARYING vec3 worldNormal;

vec3 mainColour()
{
    vec4 sum = vec4(0.0);
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j)
            sum += texture(picture, vec2(0.2 + 0.2 * float(i), 0.2 + 0.2 * float(j)));
    vec3 average = sum.a > 1e-3 ? sum.rgb / sum.a : vec3(1.0);
    return average / max(max(average.r, average.g), max(average.b, 0.2));
}

// One layer of streaks: thin bright columns, some of them lit.
float streakLayer(float x, float count, float shift, float up, float phase)
{
    float position = x * count + shift;
    float column = floor(position);
    float h = hash(vec2(column, 3.0 + phase));
    float waves = mix(0.8, 0.55 + 0.45 * sin(up * 9.0 - time * (1.5 + 2.5 * h) + h * 40.0), motion.x);
    float thin = 1.0 - abs(fract(position) - 0.5) * 2.0;
    return step(0.55, h) * waves * pow(thin, 3.0);
}

void MAIN()
{
    // A pixel on the strip's edge may be read a little outside it, where a
    // power of less than nothing is no number and drew a dark line across the
    // stand.
    float up = clamp(1.0 - pictureUv.y, 0.0, 1.0);
    float half_ = mix(startHalf, endHalf, pow(up, 0.85));
    float across = (pictureUv.x - 0.5) / half_;
    float body = 1.0 - smoothstep(0.55, 1.0, abs(across));
    float fading = pow(1.0 - up, fade);
    float x = across * 0.5 + 0.5;
    // The rays drift sideways and back, the fine ones faster.
    float driftA = motion.y * sin(time * 0.35 + seed) * 1.6;
    float driftB = motion.y * sin(time * 0.6 + seed * 1.7 + 1.0) * 2.4;
    // The rays are about as fine as the pixels: read twice across each, they
    // stay smooth where the view draws every pixel once.
    float aside = 0.25 * fwidth(x);
    float streak = 0.0;
    for (int side = -1; side <= 1; side += 2) {
        float at = x + float(side) * aside;
        streak += 0.5 * (streakLayer(at, streaks, driftA, up, 0.0)
            + 0.35 * streakLayer(at, streaks * 2.6, driftB, up, 5.0));
    }
    float core = 1.0 - smoothstep(0.0, 0.8, abs(across));
    float lit = body * fading * (0.55 + 1.4 * streak + 0.45 * core);
    // Rings of light rising through it.
    float ring = smoothstep(0.86, 1.0, 0.5 + 0.5 * sin((up * 3.0 - time * 0.9) * 6.2831853));
    lit *= 1.0 + motion.z * 1.3 * ring;
    // A bright band sweeping across it.
    float off = (across - 0.85 * sin(time * 0.8 + seed)) / 0.28;
    float band = exp(-off * off);
    lit *= 1.0 + motion.w * 1.4 * band;
    vec2 grid = vec2(x * 9.0, up * 14.0 - time * 1.2 * motion.x);
    vec2 cell = floor(grid);
    float r = hash(cell);
    float spark = step(1.0 - sparks, r)
        * smoothstep(0.16, 0.0, length(fract(grid) - vec2(0.5 + 0.3 * (hash(cell + 7.0) - 0.5), 0.5)));
    float light = (lit + spark * body * fading * 1.4) * strength;
    vec3 colour = mix(tint.rgb, mainColour(), own);
    // Light glow: what is brighter than a little below white is kept at
    // `glow` of its strength (all of it at 1), in its own colour, so with
    // none nothing of it is bright enough for the view's glow.
    vec3 drawn = colour * light * 1.2 * brightness;
    float peak = max(max(drawn.r, drawn.g), drawn.b);
    float limit = 0.7;
    if (peak > limit)
        drawn *= (limit + (peak - limit) * glow) / peak;
    FRAGCOLOR = vec4(drawn, 0.0);
}
