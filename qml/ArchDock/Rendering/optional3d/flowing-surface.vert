// The band's texture coordinates along and across it, and its tangent
// frame in world space, for the ripples to bend the light in. A theme's own
// mesh carries no frame: there it is zero, and its surface stays smooth.
VARYING vec2 flowUv;
VARYING vec3 flowTangent;
VARYING vec3 flowBinormal;

// Zero stays zero: normalize() of it is undefined, and some graphics
// drivers make the whole surface's light wrong with it.
vec3 flowDirection(vec3 v)
{
    float squared = dot(v, v);
    return squared > 0.0 ? v / sqrt(squared) : vec3(0.0);
}

void MAIN()
{
    flowUv = vec2(UV0.x * repeatU, UV0.y);
    flowTangent = flowDirection((MODEL_MATRIX * vec4(TANGENT, 0.0)).xyz);
    flowBinormal = flowDirection((MODEL_MATRIX * vec4(BINORMAL, 0.0)).xyz);
    POSITION = MODELVIEWPROJECTION_MATRIX * vec4(VERTEX, 1.0);
}
