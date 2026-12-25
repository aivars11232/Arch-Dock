// A look's surface lit as a PrincipledMaterial lights it, then made light
// (LookMaterial.qml).
VARYING vec2 lookUv;
VARYING vec3 lookColour;
VARYING vec3 lookTangent;
VARYING vec3 lookBinormal;

vec3 toLinear(vec3 c)
{
    // sRGB made linear as the built-in materials do.
    return c * (c * (c * 0.305306011 + vec3(0.682171111)) + vec3(0.012522878));
}

@ARCHDOCK_AS_LIGHT@

void MAIN()
{
    vec4 picture = textured > 0.5 ? texture(surfaceMap, lookUv) : vec4(1.0);
    // An item's picture comes with its colours multiplied by its alpha.
    vec3 c = toLinear(picture.rgb / max(picture.a, 1e-3));
    if (reliefStrength > 0.0) {
        vec3 bend = texture(reliefMap, lookUv).xyz * 2.0 - 1.0;
        NORMAL = normalize(normalize(NORMAL) * max(bend.z, 0.05)
                           + (lookTangent * bend.x + lookBinormal * bend.y) * reliefStrength);
    }
    BASE_COLOR = vec4(baseColour.rgb * lookColour * c, picture.a * clearness);
    EMISSIVE_COLOR = emission.rgb * emissionStrength * mix(vec3(1.0), c, emissionTextured);
    METALNESS = metal;
    ROUGHNESS = rough;
    SPECULAR_AMOUNT = mirrored;
}

void POST_PROCESS()
{
    COLOR_SUM = asLight(COLOR_SUM.rgb, DIFFUSE.a, lightRim(VAR_WORLD_NORMAL, VAR_WORLD_POSITION));
}
