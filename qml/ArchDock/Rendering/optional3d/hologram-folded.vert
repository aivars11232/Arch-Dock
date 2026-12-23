// A hologram's surface folded with the platform, as a panel decoration's
// solid and tubes are (decoration-surface.vert): the far half (y above the
// middle) turned about the hinge at the ground. The fragment shader gets
// where each point is in the scene, its normal there and its picture's
// coordinate, as hologram-surface.vert gives them.
VARYING vec2 pictureUv;
VARYING vec3 worldPoint;
VARYING vec3 worldNormal;

void MAIN()
{
    vec3 p = VERTEX;
    vec3 n = NORMAL;
    // Its blades of light slid back into their hilt while they come out of it
    // (DecorationScene.blades). What is still inside lies flat at its mouth
    // and closes it, in the colour just inside it.
    vec2 uv = UV0;
    if (bladesBack > 0.0) {
        float along = dot(p.xy, bladeWay.xy);
        // How far past the nearer mouth, and which way out of it is.
        float way = abs(along - bladeWay.z) < abs(along - bladeWay.w) ? 1.0 : -1.0;
        float past = way > 0.0 ? along - bladeWay.z : bladeWay.w - along;
        if (past > 0.0)
            p.xy -= bladeWay.xy * way * min(bladesBack, past);
        if (past > 0.0 && past <= bladesBack)
            uv -= bladeWay.xy * way * (past + 0.06 * hiltHalfWidth) * mapPerUnit;
    }
    if (abs(foldTurn) > 1e-6 && p.y > 0.0) {
        float c = cos(foldTurn);
        float s = sin(foldTurn);
        p = vec3(p.x, p.y * c - p.z * s, p.y * s + p.z * c);
        n = vec3(n.x, n.y * c - n.z * s, n.y * s + n.z * c);
    }
    pictureUv = uv;
    worldPoint = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
    worldNormal = normalize(NORMAL_MATRIX * n);
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(p, 1.0);
}
