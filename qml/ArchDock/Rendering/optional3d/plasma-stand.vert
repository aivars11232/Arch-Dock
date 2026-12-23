// A stand of plasma (PlasmaStand.qml): the fragment shader gets where on the
// stand a point lies, seen from above, its reach 1 and its own spin turned
// back, and a time of its own for each stand by where it is, so that no two
// side by side show the same threads.
VARYING vec2 place;
VARYING float ownTime;

void MAIN()
{
    float c = cos(standTurn);
    float s = sin(standTurn);
    place = vec2(c * VERTEX.x - s * VERTEX.y, s * VERTEX.x + c * VERTEX.y) / max(standReach, 1e-4);
    float size = max(1e-4, length(MODEL_MATRIX[0].xyz) * standReach);
    ownTime = time + dot(MODEL_MATRIX[3].xyz, vec3(1.1, 0.7, 0.4)) / size;
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(VERTEX, 1.0);
}
