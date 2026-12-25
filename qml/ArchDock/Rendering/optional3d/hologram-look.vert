// The surface's texture coordinates, its colour, its tangent frame and where
// it is in the scene. A mesh without a frame has none here either: its
// surface stays smooth.
VARYING vec2 lookUv;
VARYING vec3 lookColour;
VARYING vec3 lookTangent;
VARYING vec3 lookBinormal;

vec3 lookDirection(vec3 v)
{
    float squared = dot(v, v);
    return squared > 0.0 ? v / sqrt(squared) : vec3(0.0);
}

void MAIN()
{
    // The texture is an item's, its rows running from the top.
    lookUv = vec2(UV0.x * repeatU + shiftU, 1.0 - UV0.y);
    lookColour = coloured > 0.5 ? COLOR.rgb : vec3(1.0);
    lookTangent = lookDirection((MODEL_MATRIX * vec4(TANGENT, 0.0)).xyz);
    lookBinormal = lookDirection((MODEL_MATRIX * vec4(BINORMAL, 0.0)).xyz);
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(VERTEX, 1.0);
}
