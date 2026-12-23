// A 3D panel's glass bubble, 3D icon, flat icon or tile card
// (StraightOnSurface), drawn as the built-in materials draw such things and
// lit with the normal it has before PanelScene3D slid it to be seen straight
// on (straightOnSlide, in the scene's frame): the glass in one colour,
// see-through; a picture in its colours made linear as built-in materials
// make them, its see-through parts cut away (or, `seeThrough`, drawn as they
// are), `own` of its colours shown besides the light, or alone (`unlit`).
void MAIN()
{
    vec3 colour = surfaceColour.rgb;
    float alpha = surfaceColour.a * surfaceOpacity;
    vec3 glow = vec3(0.0);
    if (usePicture > 0.5) {
        // The picture is an item's, its rows running from the top and its
        // colours dimmed by its own opacity: Qt sets such a picture right
        // for its own materials alone.
        vec4 texel = texture(picture, vec2(UV0.x, 1.0 - UV0.y));
        if (texel.a < alphaCut)
            discard;
        vec3 c = min(texel.rgb / max(texel.a, 1e-3), vec3(1.0));
        colour *= c * (c * (c * 0.305306011 + vec3(0.682171111)) + vec3(0.012522878));
        alpha *= seeThrough > 0.5 ? texel.a : 1.0;
        glow = colour * own;
        if (unlit > 0.5)
            colour = vec3(0.0);
    }
    BASE_COLOR = vec4(colour, alpha);
    EMISSIVE_COLOR = glow;
    METALNESS = metalness;
    ROUGHNESS = mix(roughness, 1.0, metalness * (1.0 - reflections));
    SPECULAR_AMOUNT = specularAmount;
    // Slid to be seen straight on, it is lit with the normal it had before:
    // n = n' - v (s . n'), v toward the viewer.
    if (dot(straightOnSlide, straightOnSlide) > 0.0)
        NORMAL = normalize(NORMAL + normalize(CAMERA_DIRECTION) * dot(straightOnSlide, NORMAL));
}

// What it mirrors never lifts it past white, so a glow in the scene, which
// spreads what is brighter than white, leaves its reflections as they are.
// With reflections off it mirrors nothing; a metal, whose colour is all
// mirrored light, is matt.
void POST_PROCESS()
{
    vec3 matt = DIFFUSE.rgb + EMISSIVE;
    COLOR_SUM.rgb = reflections > 0.5 ? min(COLOR_SUM.rgb, max(matt, vec3(1.0))) : matt + SPECULAR * metalness;
}
