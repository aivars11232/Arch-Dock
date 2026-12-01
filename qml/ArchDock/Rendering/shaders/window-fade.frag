#version 440
// A panel's flat look faded out over the last pixels before the edge of a
// window it cannot reach past (an edge panel that hides, drawn in Plasma's
// panel window): its glow then ends softly there instead of in a straight
// cut. `gone` is where nothing is left and `whole` where it is all there,
// both as shares of the item across the panel (along x on a side panel,
// along y otherwise).
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float gone;
    float whole;
    float acrossX;
};
layout(binding = 1) uniform sampler2D source;

void main()
{
    float at = mix(qt_TexCoord0.y, qt_TexCoord0.x, acrossX);
    float span = whole - gone;
    float keep = abs(span) < 1e-6 ? 1.0 : clamp((at - gone) / span, 0.0, 1.0);
    fragColor = texture(source, qt_TexCoord0) * keep * qt_Opacity;
}
