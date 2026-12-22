#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 gap;
};
layout(binding = 1) uniform sampler2D page;

// Blur the strip of the page behind the toolbar. The gap separates the taps as a share of the
// strip on each axis, so that a long and narrow strip gets the same blur both ways. The result is
// a small texture, and the mipmaps it reads fill the gaps.
void main() {
    vec4 sum = vec4(0.0);
    float total = 0.0;
    for (int y = -5; y <= 5; ++y) {
        for (int x = -5; x <= 5; ++x) {
            vec2 tap = vec2(x, y);
            float weight = exp(-dot(tap, tap) / 12.5);
            sum += weight * texture(page, clamp(qt_TexCoord0 + tap * gap, 0.0, 1.0));
            total += weight;
        }
    }
    color = sum / total * qt_Opacity;
}
