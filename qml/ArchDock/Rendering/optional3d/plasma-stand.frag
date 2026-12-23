// A plasma lamp's disc: threads of current from the electrode in its middle to
// its rim and down its side, wandering and flickering as the column's do
// (plasma-column.frag, whose noise this is), in dark glass lit by the scene.
VARYING vec2 place;
VARYING float ownTime;

vec2 hash22(vec2 p)
{
    vec3 q = fract(vec3(p.xyx) * vec3(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yzx + 33.33);
    return fract((q.xx + q.yz) * q.zy);
}

// Two smooth random values from -1 to 1.
vec2 noise(float x, float t, float seed)
{
    vec2 at = floor(vec2(x, t));
    vec2 f = vec2(x, t) - at;
    f = f * f * (3.0 - 2.0 * f);
    vec4 lattice = vec4(at.x, at.x + 1.0, at.y, at.y + 1.0) - vec4(0.0, 0.0, 64.0 * floor((at.yy + vec2(0.5, 1.5)) / 64.0))
                 + seed * 71.0;
    vec2 a = mix(hash22(lattice.xz), hash22(lattice.yz), f.x);
    vec2 b = mix(hash22(lattice.xw), hash22(lattice.yw), f.x);
    return mix(a, b, f.y) * 2.0 - 1.0;
}

void MAIN()
{
    float r = min(length(place), 1.0);
    // No angle of its own in the very middle, where both are nought.
    float angle = r > 1e-5 ? atan(place.y, place.x) : 0.0;
    float pixel = max(fwidth(place.x), fwidth(place.y));
    float hot = 0.0;
    float dimmed = 1.0;
    float tint = 0.0;
    float width = max(0.02, 0.7 * pixel);
    for (int i = 0; i < 7; ++i) {
        float k = float(i);
        // Where the thread is at this distance from the middle.
        float drift = noise(0.5, ownTime * 0.25, k + 81.0).x;
        float bend = noise(r * 2.0, ownTime * 0.75, k + 3.0).x * 0.75 + noise(r * 5.0, ownTime * 1.5, k + 29.0).x * 0.28
                   + noise(r * 13.0, ownTime * 4.0, k + 47.0).x * 0.09;
        float at = 6.2831853 * (k + 0.8 * drift) / 7.0 + bend * smoothstep(0.0, 0.3, r);
        float off = angle - at;
        off -= 6.2831853 * floor(off / 6.2831853 + 0.5);
        float away = r * abs(off);
        vec2 burn = noise(r * 2.5, ownTime * 1.25, k + 37.0);
        float power = smoothstep(-0.55, 0.75, burn.x);
        float glow = 1.0 / (1.0 + away * away * 90.0);
        hot = max(hot, power * exp(-away * away / (width * width)) * 0.02 / width);
        dimmed *= 1.0 - 0.8 * power * glow * glow;
        tint += power * glow * burn.y;
    }
    float electrode = exp(-r * r / 0.02);
    float rim = smoothstep(0.86, 0.95, r) * (1.0 - smoothstep(0.97, 1.0, r) * 0.6);

    vec3 own = plasmaColour.rgb;
    if (rainbow > 0.5) {
        vec3 wheel = abs(fract(vec3(angle / 6.2831853) + vec3(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0);
        own = clamp(wheel - 1.0, 0.0, 1.0);
    }
    vec3 shade = mix(own, tint > 0.0 ? mix(own, own.brg, 0.3) : mix(own, own.gbr, 0.12), clamp(abs(tint) * 1.4, 0.0, 1.0));
    vec3 light = shade * ((1.0 - dimmed) * 0.75 + rim * 0.35 + 0.06) + mix(own, plasmaCore.rgb, 0.8) * (hot * 1.35 + electrode * 0.9);
    BASE_COLOR = vec4(own * 0.04 + vec3(0.006), 1.0);
    ROUGHNESS = 0.16;
    METALNESS = 0.0;
    SPECULAR_AMOUNT = reflections > 0.5 ? 0.6 : 0.0;
    EMISSIVE_COLOR = light * level * emissionScale * (1.0 + 0.7 * halo);
}

// What it mirrors never lifts it past white, so the view's glow spreads its
// own light alone; with reflections off it mirrors nothing.
void POST_PROCESS()
{
    vec3 matt = DIFFUSE.rgb + EMISSIVE;
    COLOR_SUM.rgb = reflections > 0.5 ? min(COLOR_SUM.rgb, max(matt, vec3(1.0))) : matt;
}
