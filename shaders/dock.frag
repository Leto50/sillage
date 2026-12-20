#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float margin;
    float level;
    vec2 extent;
    vec4 surface;
};
layout(binding = 1) uniform sampler2D frost;

#include "glass.glsl"

void main() {
    vec2 pixel = qt_TexCoord0 * (extent + 2.0 * margin) - margin;
    Pane pane = Pane(vec2(0.0), vec2(1.0), vec2(0.0), 1.0, 0.0, 1e6, 1.0);
    pane = lay(pane, pixel, vec4(0.0, 0.0, extent), radius, 1.0, vec3(10.0, 20.0, 0.34));
    float inside = clamp(0.5 - pane.away, 0.0, 1.0);
    float depth = max(1.0, min(radius, 0.3 * extent.y));
    float bevel = clamp(1.0 + pane.away / depth, 0.0, 1.0);
    vec2 lens = pane.normal * 1.7 * depth * bevel * bevel * bevel;
    // A fixed strip sees a slice of the square backdrop, without stretching it.
    vec2 uv = (pixel + lens) / extent;
    if (level == 0.0)
        uv.y = 0.5 + (uv.y - 0.5) * extent.y / extent.x;
    vec3 behind = textureLod(frost, uv, level).rgb;
    // Small controls need contrast even when several bright covers pass underneath.
    behind = mix(surface.rgb, behind, level == 0.0 ? 0.19 : 0.38);
    vec3 ink = glass(behind, pane.away, bevel, pixel.y / extent.y, pane.normal);
    // Keep dark text legible in light themes.
    float light = smoothstep(0.35, 0.65, dot(surface.rgb, LUMA));
    ink = mix(ink, mix(ink, surface.rgb, 0.84), light);
    color = vec4(ink * inside, mix(1.0 - pane.light, 1.0, inside)) * qt_Opacity;
}
