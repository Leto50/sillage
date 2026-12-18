#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
};
layout(binding = 1) uniform sampler2D cover;

// A wide average of the cover, as a soft image or a palette of a few texels. The result is a small texture that is rendered
// once per image, so the moving scene never repeats this work. The bias keeps the
// footprint of each tap wider than the gap to the next one.
void main() {
    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int y = -5; y <= 5; ++y) {
        for (int x = -5; x <= 5; ++x) {
            vec2 tap = vec2(x, y);
            float weight = exp(-dot(tap, tap) / 12.5);
            sum += weight * texture(cover, clamp(qt_TexCoord0 + tap * 0.024, 0.0, 1.0), 2.0);
            total += weight;
        }
    }
    color = sum / total * qt_Opacity;
}
