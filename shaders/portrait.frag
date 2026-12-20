#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec2 size;
    vec2 pixels;
    float radius;
    float blur;
};
layout(binding = 1) uniform sampler2D source;

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 p = (uv - 0.5) * size;
    vec2 d = abs(p) - size * 0.5 + radius;
    float edge = 1.0 - smoothstep(-1.0, 0.0, length(max(d, 0.0)) + min(max(d.x, d.y), 0.0) - radius);
    // A centred crop dissolves into the page at its trailing edge.
    float aspect = size.x / max(1.0, size.y);
    vec2 available = vec2(pixels.x / aspect, pixels.y);
    vec2 crop = min(available.x, available.y) / available;
    vec2 coord = (uv - 0.5) * crop + 0.5;
    float fade = smoothstep(0.55, 1.0, uv.x);
    vec4 ink = texture(source, coord);
    if (fade > 0.0 && blur > 0.0) {
        vec2 delta = 12.0 * fade * crop / size;
        ink = (ink * 2.0 + texture(source, coord + delta) + texture(source, coord - delta)
            + texture(source, coord + vec2(delta.x, -delta.y))
            + texture(source, coord - vec2(delta.x, -delta.y))) / 6.0;
    }
    color = ink * (1.0 - fade) * edge * qt_Opacity;
}
