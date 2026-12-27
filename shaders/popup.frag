#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float room;
    float pageLuminance;
    float veil;
    float density;
    float rise;
    vec2 extent;
    vec4 ground;
    vec4 tone;
    vec4 shade;
};
layout(binding = 1) uniform sampler2D frost;

#include "pane.glsl"

// The glass of a menu or a dialog, and the shadow around it. It is denser than the glass of the
// player, because its small texts may lie on any cover.
void main() {
    bool dark = pageLuminance < 0.0;
    vec2 size = extent - 2.0 * room;
    vec2 at = (qt_TexCoord0 - 0.5) * extent;
    vec2 normal;
    float away = outline(at, size, radius, normal);
    float inside = clamp(0.5 - away / max(fwidth(away), 0.0001), 0.0, 1.0);

    vec2 place = at / size + 0.5;
    vec4 view = texture(frost, clamp(place, 0.0, 1.0));
    // The window shows its own colour where nothing covers it.
    vec3 behind = (view.rgb + (1.0 - view.a) * ground.rgb) * (1.0 - veil);
    behind = clamp(mix(vec3(dot(behind, LUMA)), behind, 1.5), 0.0, 1.0);

    // Light falls from the upper left.
    float along = clamp(dot(at, vec2(0.42, 0.91)) / dot(size, vec2(0.42, 0.91)) + 0.5, 0.0, 1.0);
    vec3 tint = mix(tone.rgb, shade.rgb, min(along / 0.7, 1.0));
    float share = (1.0 - density) * mix(1.0, dark ? 0.72 : 1.0, min(along / 0.7, 1.0));

    // Hold what shows through within the bound, and keep the colours that respect it as they are.
    float light = sqrt(dot(behind * behind, LUMA)) + 0.0001;
    float body = sqrt(dot(tint * tint, LUMA)) * (1.0 - share);
    float limit = clamp((allowed() - body) / max(share, 0.0001), 0.0, 1.0);
    if (dark) {
        float knee = 0.6 * limit;
        float over = max(light - knee, 0.0) / max(limit - knee, 0.0001);
        behind *= (min(light, knee) + (limit - knee) * (1.0 - exp(-over))) / light;
    } else {
        behind += max(limit - light, 0.0);
    }
    vec3 ink = mix(tint, min(behind, 1.0), share);

    float rim = smoothstep(-1.5, -0.5, away);
    float facing = max(dot(normal, vec2(-0.42, -0.91)), 0.0);
    ink = dark ? mix(ink, vec3(1.0), rim * (0.17 + 0.16 * facing))
               : mix(ink, vec3(0.118, 0.075, 0.094), rim * (0.17 - 0.05 * facing));
    ink = clamp(ink + (noise(gl_FragCoord.xy) - 0.5) / 255.0, 0.0, 1.0);

    vec4 around = shadowAt(at, size, radius);
    color = mix(around, vec4(ink, 1.0), inside) * qt_Opacity;
}
