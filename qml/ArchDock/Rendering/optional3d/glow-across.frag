// A halving's blur across, with the Gaussian weights of Qt Quick 3D's glow:
// nine over two rows, or seven over one when not `fine`. Neighbouring pixels
// are read together, two at a time, the filter mixing them as the weights
// ask, wherever between its pixels the picture is read; so half the reads
// give the same blur. The first halving keeps only what is brighter than
// white.
vec4 pair(float first, vec2 weights, float y)
{
    float both = weights.x + weights.y;
    return textureLod(INPUT, vec2((first + weights.y / both) / INPUT_SIZE.x, y), 0.0) * both;
}

void MAIN()
{
    // The pixel to the left of where it is read, and how far past it.
    float x = INPUT_UV.x * INPUT_SIZE.x - 0.5;
    float past = fract(x);
    x += 0.5 - past;
    float y = INPUT_UV.y;
    vec4 c;
    if (fine) {
        vec4 left = mix(vec4(0.063327, 0.093095, 0.122589, 0.144599), vec4(0.0, 0.063327, 0.093095, 0.122589), past);
        vec2 middle = mix(vec2(0.152781, 0.144599), vec2(0.144599, 0.152781), past);
        vec4 right = mix(vec4(0.122589, 0.093095, 0.063327, 0.0), vec4(0.144599, 0.122589, 0.093095, 0.063327), past);
        float below = y + 1.0 / INPUT_SIZE.y;
        c = pair(x - 4.0, left.xy, y) + pair(x - 2.0, left.zw, y) + pair(x, middle, y)
            + pair(x + 2.0, right.xy, y) + pair(x + 4.0, right.zw, y)
            + pair(x - 4.0, left.xy, below) + pair(x - 2.0, left.zw, below) + pair(x, middle, below)
            + pair(x + 2.0, right.xy, below) + pair(x + 4.0, right.zw, below);
        c *= 0.5;
    } else {
        vec4 left = mix(vec4(0.106595, 0.140367, 0.165569, 0.174938), vec4(0.0, 0.106595, 0.140367, 0.165569), past);
        vec4 right = mix(vec4(0.165569, 0.140367, 0.106595, 0.0), vec4(0.174938, 0.165569, 0.140367, 0.106595), past);
        c = pair(x - 3.0, left.xy, y) + pair(x - 1.0, left.zw, y)
            + pair(x + 1.0, right.xy, y) + pair(x + 3.0, right.zw, y);
    }
    c *= strength;
    if (firstPass) {
        // From white (1) on, fully by three times as bright, at most 12.
        float brightest = max(c.r, max(c.g, c.b));
        c = min(c * smoothstep(1.0, 3.0, brightest), vec4(12.0));
    }
    FRAGCOLOR = c;
}
