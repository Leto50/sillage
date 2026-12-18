#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float gap;
    float detail;
    float vividness;
};
layout(binding = 1) uniform sampler2D cover;

// An average of the cover, as a soft image or a palette of a few texels. The result is a
// small texture that is rendered once per image, so the moving scene never repeats this
// work. The gap separates the taps, as a share of the cover. The detail is the mip bias
// that keeps the footprint of each tap wider than the gap. An even average of a colourful
// cover is brown or grey, so vividness lets the saturated parts outweigh the neutral ones.
void main() {
    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int y = -5; y <= 5; ++y) {
        for (int x = -5; x <= 5; ++x) {
            vec2 tap = vec2(x, y);
            float weight = exp(-dot(tap, tap) / 12.5);
            vec4 ink = texture(cover, clamp(qt_TexCoord0 + tap * gap, 0.0, 1.0), detail);
            float chroma = max(ink.r, max(ink.g, ink.b)) - min(ink.r, min(ink.g, ink.b));
            weight *= mix(1.0, 0.06 + chroma * chroma, vividness);
            sum += weight * ink;
            total += weight;
        }
    }
    color = sum / total * qt_Opacity;
}
