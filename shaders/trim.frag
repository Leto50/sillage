#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    vec2 extent;
};
layout(binding = 1) uniform sampler2D source;

// Cut an opaque layer along its rounded outline. Pixels up to the outline stay as they are, which
// keeps a thin bright rim intact. The layer has already mixed its own surroundings into the pixels
// that the outline crosses, so those take their colour from just inside.
void main() {
    vec2 at = (qt_TexCoord0 - 0.5) * extent;
    vec2 box = abs(at) - 0.5 * extent + radius;
    vec2 corner = max(box, 0.0);
    float reach = length(corner);
    float away = reach + min(max(box.x, box.y), 0.0) - radius;
    float inside = clamp(0.5 - away / max(fwidth(away), 0.0001), 0.0, 1.0);
    vec2 inward = -sign(at) * corner / max(reach, 0.0001) * max(0.0, 1.5 * (away + 0.5));
    color = texture(source, qt_TexCoord0 + inward / extent) * inside * qt_Opacity;
}
