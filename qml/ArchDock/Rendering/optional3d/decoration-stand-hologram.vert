// A stand wearing the panel's decoration, drawn as light (StandDecoration3D's
// hologram): the piece laid on it from above and folded down over its edge
// as decoration-stand.vert lays it, held still while the stand turns on its own, as the picture
// hologram-surface.frag makes light. The fragment shader gets where each
// point is in the scene, its normal there and its picture's coordinate, as
// hologram-surface.vert gives them.
VARYING vec2 pictureUv;
VARYING vec3 worldPoint;
VARYING vec3 worldNormal;

void MAIN()
{
    float c = cos(standTurn);
    float s = sin(standTurn);
    float side = 1.0 - smoothstep(0.3, 0.5, abs(NORMAL.z));
    vec2 at = VERTEX.xy;
    if (side > 0.0)
        at -= normalize(NORMAL.xy) * clamp((standFold.x - VERTEX.z) * standFold.y, 0.0, standFold.z) * side;
    vec2 q = vec2(c * at.x - s * at.y, s * at.x + c * at.y);
    pictureUv = vec2(standWindow.x + q.x * standWindow.z, standWindow.y - q.y * standWindow.w);
    worldPoint = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz;
    worldNormal = normalize(NORMAL_MATRIX * NORMAL);
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(VERTEX, 1.0);
}
