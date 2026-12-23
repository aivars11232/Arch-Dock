// The inside of a hologram (HologramInside): its solid a hair further from the
// eye, along the line of sight, so it is seen just where the solid is.
void MAIN()
{
    vec3 place = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
    place += (place - CAMERA_POSITION) * 0.0003;
    POSITION = VIEWPROJECTION_MATRIX * vec4(place, 1.0);
}
