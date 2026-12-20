#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;
    vec2 pixels;
    float radius;
    float tintStrength;
    float blur;
};
layout(binding = 1) uniform sampler2D source;

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 p = (uv - 0.5) * size;
    vec2 d = abs(p) - size * 0.5 + radius;
    float edge = 1.0 - smoothstep(-1.0, 0.0, length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius);
    // A square crop on the left dissolves into a field of the image's own colours.
    vec2 crop = min(pixels.x, pixels.y) / pixels;
    float x = uv.x * size.x / size.y;
    vec2 coord = (vec2(x, uv.y) - 0.5) * crop + 0.5;
    float fade = smoothstep(size.x > size.y ? 0.74 : 0.60, 1.0, x);
    vec4 ink = texture(source, coord);
    if (fade > 0.0 && fade < 1.0 && blur > 0.0) {
        vec2 delta = 12.0 * fade * crop / size.y;
        ink = (ink * 2.0 + texture(source, coord + delta) + texture(source, coord - delta)
            + texture(source, coord + vec2(delta.x, -delta.y))
            + texture(source, coord - vec2(delta.x, -delta.y))) / 6.0;
    }
    vec4 field = vec4(0.0);
    if (size.x > size.y && fade > 0.0 && tintStrength > 0.0) {
        vec4 top = texture(source, vec2(0.45, 0.24));
        vec4 bottom = texture(source, vec2(0.65, 0.78));
        field = mix(top, bottom, uv.y) * tintStrength;
    }
    color = mix(ink, field, fade) * edge * qt_Opacity;
}
