// The picture as the screen shows it, its glow laid over it: the finest
// halving, smoothed over a pixel either way, and the wider ones' sum. Outside
// the scene the glow stays light on nothing, so the desktop shows through it.
vec3 shown(vec3 light)
{
    vec3 c = clamp(light, vec3(0.0), vec3(1.0));
    return mix(1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, 12.92 * c, vec3(lessThan(c, vec3(0.0031308))));
}

void MAIN()
{
    vec4 scene = texture(INPUT, INPUT_UV);
    vec2 pixel = 1.0 / INPUT_SIZE;
    vec2 p = INPUT_UV - 0.2 * pixel, q = INPUT_UV + pixel;
    vec3 light = (25.0 * textureLod(light1, p, 0.0).rgb + 5.0 * textureLod(light1, vec2(q.x, p.y), 0.0).rgb
        + 5.0 * textureLod(light1, vec2(p.x, q.y), 0.0).rgb + textureLod(light1, q, 0.0).rgb) / 36.0;
    light += textureLod(nearLight, INPUT_UV, 0.0).rgb;
    FRAGCOLOR = vec4(shown(scene.rgb) + shown(light * intensity), scene.a);
}
