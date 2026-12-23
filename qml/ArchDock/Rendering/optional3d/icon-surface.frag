// A 3D icon made into an object: each point in the colour the object has
// there, taken as it comes (as a built-in material takes a mesh's own
// colours), modelled by the lamps, with as much of it besides as Icon
// lighting keeps for its own.
VARYING vec3 pointColour;

void MAIN()
{
    BASE_COLOR = vec4(pointColour, 1.0);
    METALNESS = 0.0;
    ROUGHNESS = roughness;
    EMISSIVE_COLOR = pointColour * own;
    // A 3D panel's icon slid to be seen straight on (straightOnSlide,
    // PanelScene3D) is lit with the normal it has before that slide;
    // nothing changes elsewhere.
    if (dot(straightOnSlide, straightOnSlide) > 0.0)
        NORMAL = normalize(NORMAL + normalize(CAMERA_DIRECTION) * dot(straightOnSlide, NORMAL));
}

// What it mirrors never lifts it past white, so a glow in the scene, which
// spreads what is brighter than white, leaves its reflections as they are.
// With reflections off it mirrors nothing.
void POST_PROCESS()
{
    vec3 matt = DIFFUSE.rgb + EMISSIVE;
    COLOR_SUM.rgb = reflections > 0.5 ? min(COLOR_SUM.rgb, max(matt, vec3(1.0))) : matt;
}
