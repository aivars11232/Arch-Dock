// Plasma: a gas so hot that it glows, as it is seen in a plasma lamp or in a
// lightning bolt. Not one even light: the current runs through it in a few
// thin threads, white hot in their middle, which wander, twist round each
// other and break up again all the time, each in a sheath of glowing gas of
// the plasma's own colour, with cooler, darker gas between them that lets
// through what is behind.
//
// The column is looked into as a volume that gives light and swallows some
// (Max, "Optical Models for Direct Volume Rendering", 1995): for each pixel
// the line of sight's way through the round column is worked out, and how
// near it comes to every thread, so nothing has to be stepped through. A
// thread is a line whose place in the column's round section changes along it
// and in time by smooth noise, finer bends on wider ones.
VARYING vec3 worldPoint;
VARYING float along;
VARYING vec3 columnWay;
VARYING vec3 columnSide;
VARYING vec3 columnUp;
VARYING vec3 columnOut;

// A whole number taken round at `cells`. (mod() may leave it at `cells`
// itself, where a graphics card divides a little short.)
float wrapped(float at, float cells) { return at - cells * floor((at + 0.5) / cells); }

// Two smooth random values from -1 to 1 at a place x along the column and a
// time t. Round a closed column (`cells` steps long) it meets itself, and
// after 64 steps of time it begins again. The random numbers lie in a picture
// (plasma-noise.png, 256 of them along by 64 in time, the same again past its
// edges): read between two of them, a texture's own filter mixes them, so the
// smoothstep of the way from one to the next is all there is to work out. A
// hash of the place worked out here for each of the four numbers would take
// the graphics card seven times as long.
vec2 noise(float x, float cells, float t, float seed)
{
    vec2 at = floor(vec2(x, t));
    vec2 f = vec2(x, t) - at;
    f = f * f * (3.0 - 2.0 * f);
    float step_ = wrapped(at.x, cells);
    vec2 place = vec2(step_, at.y) + seed * 71.0 + 0.5;
    vec2 v = textureLod(noiseMap, (place + f) / vec2(256.0, 64.0), 0.0).rg;
    // From a closed column's last step on to its first.
    if (step_ > cells - 1.5)
        v = mix(textureLod(noiseMap, (place + vec2(0.0, f.y)) / vec2(256.0, 64.0), 0.0).rg,
                textureLod(noiseMap, (place + vec2(-step_, f.y)) / vec2(256.0, 64.0), 0.0).rg, f.x);
    return v * 2.0 - 1.0;
}

// Where thread `k` crosses the column's round section (its radius 1) at a
// place along it: wide bends, bends on them, and the fine kinks of a spark.
vec2 threadAt(float a, float cells, float k)
{
    float t = time;
    vec2 c = 0.80 * noise(a * 0.25, cells * 0.25, t * 0.75, k)
           + 0.34 * noise(a * 0.75, cells * 0.75, t * 1.5, k + 11.0)
           + 0.12 * noise(a * 2.0, cells * 2.0, t * 4.0, k + 23.0);
    float far = length(c);
    return c * min(1.0, 0.86 / max(far, 1e-3));
}

@ARCHDOCK_AS_LIGHT@

void MAIN()
{
    vec3 way = normalize(columnWay);
    vec3 side = normalize(columnSide);
    vec3 up = normalize(columnUp);
    vec3 outward = normalize(columnOut);
    vec3 sight = normalize(worldPoint - CAMERA_POSITION);
    // The point and the line of sight in the round section, the column's
    // radius 1, and how far it is through it to the other side.
    vec2 p = vec2(dot(outward, side), dot(outward, up));
    vec2 d = vec2(dot(sight, side), dot(sight, up));
    float ahead = dot(sight, way);
    float dd = max(dot(d, d), 0.02);
    float b = dot(p, d);
    float through = (-b + sqrt(max(0.0, b * b - dd * (dot(p, p) - 1.0)))) / dd;
    through = clamp(through, 0.0, 5.0);
    float deep = clamp(through * sqrt(dd) * 0.5, 0.0, 1.0);
    // One pixel in the column's radii: a thread is never thinner.
    float pixel = max(fwidth(along), max(fwidth(p.x), fwidth(p.y)) * 0.5);

    float cells = columnRound > 0.0 ? columnRound : 4096.0;
    // The threads' light where they are clearly seen one by one, and with the
    // panel's glow (`halo` 0 to 1) added up to a bright one that spreads.
    float clear = 0.0;
    float bright = 0.0;
    float dimmed = 1.0;
    float sheath = 0.0;
    float tint = 0.0;
    float thin = mix(0.034, 0.05, halo);
    float width = max(thin, 0.7 * pixel);
    for (int i = 0; i < 5; ++i) {
        float k = float(i);
        float s = 0.5 * through;
        vec2 c = threadAt(along + s * ahead, cells, k);
        s = clamp(dot(c - p, d) / dd, 0.0, through);
        c = threadAt(along + s * ahead, cells, k);
        s = clamp(dot(c - p, d) / dd, 0.0, through);
        float away = length(p + s * d - c);
        // Each burns brighter and fainter along it, and goes out in places.
        vec2 burn = noise(along * 0.375, cells * 0.375, time * 1.25, k + 37.0);
        float power = smoothstep(mix(-0.55, -0.75, halo), mix(0.75, 0.55, halo), burn.x);
        power *= i == 0 ? 1.0 : mix(0.7, 0.85, halo);
        float line = power * exp(-away * away / (width * width)) * thin / width;
        float glow = 1.0 / (1.0 + away * away * mix(70.0, 55.0, halo));
        clear = max(clear, line);
        bright += line;
        dimmed *= 1.0 - power * glow * glow;
        sheath += power * glow * glow;
        tint += power * glow * burn.y;
    }
    float hot = mix(clear * 1.35, min(bright, 2.0) * 1.6, halo);
    sheath = mix((1.0 - dimmed) * 1.25, sheath * 1.5, halo);
    // The gas between: faint, in drifting clouds.
    vec2 cloud = noise(along * 0.5, cells * 0.5, time * 0.5 + p.x * 1.5, 51.0)
               + 0.6 * noise(along * 1.25, cells * 1.25, time + p.y * 2.0, 57.0);
    float gas = max(0.0, deep * (0.25 + 0.2 * cloud.x));
    // Its edge, where the line of sight runs along inside it.
    float rim = pow(1.0 - clamp(abs(dot(outward, sight)), 0.0, 1.0), 2.0) * smoothstep(0.0, 0.3, deep);

    // Its own colour, deep as a glowing gas's (or every colour in turn along
    // it), and its neighbours on the colour wheel either side of it.
    vec3 own = plasmaColour.rgb;
    if (rainbow > 0.5) {
        vec3 wheel = abs(fract(vec3(along / (columnRound > 0.0 ? columnRound : 64.0)) + vec3(0.0, 2.0, 1.0) / 3.0) * 6.0 - 3.0);
        own = clamp(wheel - 1.0, 0.0, 1.0);
    }
    vec3 warm = mix(own, own.brg, mix(0.3, 0.22, halo));
    vec3 cool = mix(own, own.gbr, 0.12);
    vec3 shade = mix(own, tint > 0.0 ? warm : cool, clamp(abs(tint) * 1.4, 0.0, 1.0));
    vec3 light = shade * (sheath + 0.5 * gas + 0.5 * rim) + mix(own, plasmaCore.rgb, 0.8) * hot;
    // Nothing at its very outline, so that is as smooth as the rest.
    light *= level * emissionScale * smoothstep(0.0, 0.12, deep);
    float cover = clamp(deep * mix(0.8, 0.62, halo) + 0.3 * hot, 0.0, 0.93);
    FRAGCOLOR = hologram > 0.5 ? asLight(light / max(cover, 0.05), cover, rim) : vec4(light, cover);
}
