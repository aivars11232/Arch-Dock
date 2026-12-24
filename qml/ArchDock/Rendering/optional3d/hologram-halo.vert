// A hologram's glow (HologramHalo): its shell, moved further from the eye along
// the line of sight by `behind` of its distance. It is seen where it was, but
// lies behind its solid whichever way that is turned.
VARYING vec3 worldPoint;
VARYING vec3 worldNormal;

void MAIN()
{
    worldPoint = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
    worldNormal = normalize(NORMAL_MATRIX * NORMAL);
    // Moved after it is projected: at 0 it lies to the last bit where the same
    // mesh in another material does, and neither shows through the other.
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(VERTEX, 1.0);
    POSITION += (POSITION - PROJECTION_MATRIX[3]) * behind;
}
