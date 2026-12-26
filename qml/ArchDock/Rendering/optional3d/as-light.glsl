// A surface drawn as light (LookMaterial.qml), one text for every shader of
// its kind: CMakeLists.txt writes it into each where it says so.
float lightHash(float n) { return fract(sin(n * 12.9898 + lightSeed * 78.233) * 43758.5453); }

// How much a surface turns away from the eye.
float lightRim(vec3 normal, vec3 point)
{
    // (A surface that faces the eye may round to a little past it.)
    return pow(max(0.0, 1.0 - abs(dot(normalize(normal), normalize(CAMERA_POSITION - point)))), 3.0);
}

// What it hides and its light over that (premultiplied), from its colour as
// it is lit, how much of it there is, and how much of a rim.
vec4 asLight(vec3 colour, float amount, float rim)
{
    // A dark part is a little brighter as light, the darker the more.
    float peak = max(colour.r, max(colour.g, colour.b));
    colour *= pow(clamp(peak, 0.01, 1.0), -0.15);
    // As bright as the eye sees it, by which its pattern's edges are found,
    // fainter ones on a dark part.
    float seen = sqrt(max(0.0, dot(colour, vec3(0.2126, 0.7152, 0.0722))));
    float inner = clamp(length(vec2(dFdx(seen), dFdy(seen))) * lightFinerPixels * 3.0 / (0.4 + 0.6 * seen), 0.0, 1.0);
    // A bright light of its own hue, for its lines and its glow; the look's
    // own light where it is too dark to have one.
    vec3 hue = mix(lightOwnColour.rgb, colour / max(1e-3, max(colour.r, max(colour.g, colour.b))),
                   smoothstep(0.002, 0.03, peak));
    vec3 volume = mix(lightVolume.rgb * (0.12 + 1.4 * seen), colour, lightOwn.z);
    vec3 innerLine = mix(lightInline.rgb, colour * 1.4 + hue * 0.06, lightOwn.y);
    vec3 outerLine = mix(lightOutline.rgb, colour * 1.2 + hue * 0.3, lightOwn.x);
    // (A set's lines are nearly white: a pattern full of them stays one.)
    vec3 result = mix(volume, innerLine, inner * mix(0.3, 0.8, lightOwn.y));
    result = mix(result, outerLine, clamp(rim * 1.1, 0.0, 1.0));
    float scan = 0.76 + 0.24 * sin((FRAGCOORD.y / max(1.0, lightSpacing * lightFinerPixels) + lightTime * 1.6) * 6.2831853);
    float blink = 1.0 - min(1.0, lightFlicker) * 0.55
        * step(1.0 - 0.06 * lightFlicker, lightHash(floor(lightTime * 14.0)));
    vec3 light = result * scan * 1.3 * lightBrightness * amount
        + mix(lightGlow.rgb, hue, lightOwn.w) * pow(max(rim, 0.0), 0.7) * amount * lightGlowStrength;
    return vec4(light * blink, min(amount, mix(lightCover, 0.95, rim)) * blink);
}
