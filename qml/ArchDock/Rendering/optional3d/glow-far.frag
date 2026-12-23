// The widest halvings (4 and up), added up at a quarter of the size.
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

void MAIN()
{
    vec3 sum = smoothly(light4, floor(INPUT_SIZE / 8.0));
    if (levels > 4) sum += smoothly(light5, floor(INPUT_SIZE / 16.0));
    if (levels > 5) sum += smoothly(light6, floor(INPUT_SIZE / 32.0));
    if (levels > 6) sum += smoothly(light7, floor(INPUT_SIZE / 64.0));
    FRAGCOLOR = vec4(sum, 1.0);
}
