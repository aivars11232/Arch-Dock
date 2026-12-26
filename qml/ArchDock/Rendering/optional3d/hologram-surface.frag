// A picture drawn as light, as the flat holograms are (shaders/hologram.frag):
// its own shapes, see-through, its outline - where the card turns away from
// the eye, and where the picture ends - and its inline - where the picture's
// brightness changes - brighter, each part in its colour or in the picture's
// own made light (`own`), crossed by scan lines across the view and blinking
// now and then as a weak signal does. After the holographic material for
// three.js by Anderson Mancini (MIT): a Fresnel rim, screen-space scan lines,
// a signal's blink, added light.
VARYING vec2 pictureUv;
VARYING vec3 worldPoint;
VARYING vec3 worldNormal;

float hash(float n) { return fract(sin(n * 12.9898 + seed * 78.233) * 43758.5453); }
float luminance(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }

void MAIN()
{
    vec4 c = texture(picture, pictureUv);
    float a = c.a;
    if (a < 0.03)
        discard;
    vec3 colour = c.rgb / max(a, 1e-3);
    float lum = luminance(colour);
    vec3 toEye = normalize(CAMERA_POSITION - worldPoint);
    float rim = pow(max(0.0, 1.0 - abs(dot(normalize(worldNormal), toEye))), 2.0);
    float inner = clamp(length(vec2(dFdx(lum), dFdy(lum))) * finerPixels * 6.0, 0.0, 1.0);
    float edge = clamp(length(vec2(dFdx(a), dFdy(a))) * finerPixels * 4.0, 0.0, 1.0);
    float outer = max(rim, edge);
    vec3 lit = colour * 1.1 + vec3(0.08);
    vec3 volume = mix(volumeColour.rgb * (0.75 + 0.55 * lum), lit, own.z);
    vec3 innerLine = mix(inlineColour.rgb, mix(lit, vec3(1.0), 0.45), own.y);
    vec3 outerLine = mix(outlineColour.rgb, mix(lit, vec3(1.0), 0.65), own.x);
    vec3 result = mix(volume, innerLine, clamp(inner * 0.96, 0.0, 1.0));
    result = mix(result, outerLine, clamp(outer * 1.2, 0.0, 1.0));
    float scan = 0.7 + 0.3 * sin((FRAGCOORD.y / max(1.0, lineSpacing * finerPixels) + time * 1.6) * 6.2831853);
    float blink = 1.0 - min(1.0, flicker) * 0.55 * step(1.0 - 0.06 * flicker, hash(floor(time * 14.0)));
    float alpha = a * (0.55 + 0.45 * max(outer, inner)) * blink;
    FRAGCOLOR = vec4(result * scan * 1.15 * alpha * brightness, 0.0);
}
