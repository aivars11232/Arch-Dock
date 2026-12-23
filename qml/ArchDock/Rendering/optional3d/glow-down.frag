// A halving's blur down, five Gaussian weights read as three.
void MAIN()
{
    vec2 pixel = 1.0 / INPUT_SIZE;
    vec4 c = textureLod(INPUT, INPUT_UV, 0.0) * 0.288713;
    c += (textureLod(INPUT, INPUT_UV + vec2(0.0, 1.344674) * pixel, 0.0)
        + textureLod(INPUT, INPUT_UV - vec2(0.0, 1.344674) * pixel, 0.0)) * 0.355643;
    FRAGCOLOR = c * strength;
}
