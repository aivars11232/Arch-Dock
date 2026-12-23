// A column of plasma (DecorationTubes' `plasma`, PlasmaColumn.qml): its
// points slid back into their hilt and folded with the platform as the
// decoration's solid is (decoration-surface.vert). The fragment shader gets
// where each point is in the scene, how far along the column it lies, and the
// column's own frame there: its way, the side across it in the panel's plane,
// its up, and the way out of it.
VARYING vec3 worldPoint;
VARYING float along;
VARYING vec3 columnWay;
VARYING vec3 columnSide;
VARYING vec3 columnUp;
VARYING vec3 columnOut;

void MAIN()
{
    vec3 p = VERTEX;
    vec3 n = NORMAL;
    vec3 way = vec3(UV1, 0.0);
    vec3 up = vec3(0.0, 0.0, 1.0);
    if (bladesBack > 0.0) {
        float at = dot(p.xy, bladeWay.xy);
        // How far past the nearer mouth, and which way out of it is.
        float out_ = abs(at - bladeWay.z) < abs(at - bladeWay.w) ? 1.0 : -1.0;
        float past = out_ > 0.0 ? at - bladeWay.z : bladeWay.w - at;
        if (past > 0.0)
            p.xy -= bladeWay.xy * out_ * min(bladesBack, past);
    }
    // The far half (y above the middle) turned about the hinge at the
    // ground, as PlatformGeometry.foldPoint turns the platform.
    if (abs(foldTurn) > 1e-6 && p.y > 0.0) {
        float c = cos(foldTurn);
        float s = sin(foldTurn);
        p = vec3(p.x, p.y * c - p.z * s, p.y * s + p.z * c);
        n = vec3(n.x, n.y * c - n.z * s, n.y * s + n.z * c);
        way = vec3(way.x, way.y * c, way.y * s);
        up = vec3(0.0, -s, c);
    }
    along = UV0.x;
    worldPoint = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
    columnWay = NORMAL_MATRIX * way;
    columnUp = NORMAL_MATRIX * up;
    columnSide = NORMAL_MATRIX * cross(up, way);
    columnOut = NORMAL_MATRIX * n;
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(p, 1.0);
}
