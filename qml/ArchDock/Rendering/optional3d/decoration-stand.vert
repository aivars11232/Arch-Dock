// A panel decoration worn by a stand (StandDecoration3D): one short piece of
// it laid on the stand from above and folded down over its edge, so a point
// of the stand's sides wears what lies as far in from the edge as it stands
// below it (`standFold`: the top's height, how much deeper than wide the
// stand is drawn, and how far in at most); the piece held still while the
// stand turns on its own (`standTurn`, its spin, in radians); the stand's
// top raised and sunk with the piece's relief as real geometry,
// round the height most of the piece's top lies at (`reliefBase`), sinking
// no more than `reliefLimit`, following the relief evened out to about two
// of its points per step of the mesh (`reliefLevel`, a level of the maps),
// which the mesh can follow; the finer grain is the fragment shader's. How
// far each point may move is its uv1's x (PlatformGeometry.topReliefMesh:
// none on the top's outline, so it meets the stand's sides). Drawn by the panel decoration's own fragment
// shader (decoration-surface.frag), given the piece's axes on the stand and
// the way to the key light in them.
VARYING vec2 mapUv;
VARYING float upperSurface;
VARYING float edgeRound;
VARYING vec3 worldPoint;
VARYING vec3 axisX;
VARYING vec3 axisY;
VARYING vec3 axisZ;
VARYING float facingUp;
VARYING vec3 lightWay;

void MAIN()
{
    vec3 p = VERTEX;
    float c = cos(standTurn);
    float s = sin(standTurn);
    // Where the point lies on the piece: the stand's frame turned back by
    // its spin; down the maps is down the piece, so their v turns over.
    float side = 1.0 - smoothstep(0.3, 0.5, abs(NORMAL.z));
    vec2 at = p.xy;
    if (side > 0.0)
        at -= normalize(NORMAL.xy) * clamp((standFold.x - p.z) * standFold.y, 0.0, standFold.z) * side;
    vec2 q = vec2(c * at.x - s * at.y, s * at.x + c * at.y);
    vec2 uv = vec2(standWindow.x + q.x * standWindow.z, standWindow.y - q.y * standWindow.w);
    mapUv = uv;
    facingUp = NORMAL.z;
    upperSurface = NORMAL.z > 0.5 ? 1.0 : 0.0;
    // A stand's edges are sharp, as a hard decoration's walls are, and the
    // maps run on down its sides.
    edgeRound = 1.0 + side;
    if (UV1.x > 0.0)
        p.z += UV1.x * max((textureLod(shapeMap, uv, reliefLevel).r - reliefBase) * reliefScale, -reliefLimit);
    worldPoint = (MODEL_MATRIX * vec4(p, 1.0)).xyz;
    axisX = normalize(NORMAL_MATRIX * vec3(c, -s, 0.0));
    axisY = normalize(NORMAL_MATRIX * vec3(s, c, 0.0));
    axisZ = normalize(NORMAL_MATRIX * vec3(0.0, 0.0, 1.0));
    vec3 toward = normalize(lightInScene);
    lightWay = vec3(dot(toward, axisX), dot(toward, axisY), dot(toward, axisZ));
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(p, 1.0);
}
