#version 440
#extension GL_GOOGLE_include_directive : require
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float pageLuminance;
    float rise;
    float room;
    vec2 extent;
    vec4 place;
    vec4 base;
};
layout(binding = 1) uniform sampler2D frost;

#include "pane.glsl"

// Dark glass, with the tones of the small fullscreen controls. Highlights roll off below the
// bound of the icons, and only the bevel around them gathers more light.
vec3 smoked(vec3 behind, float bevel, float height, float facing, float rim) {
    float ceiling = max(allowed() - 0.09, 0.05) / 0.94;
    float limit = ceiling * ceiling + 0.156 * bevel * bevel * bevel;
    vec3 ink = behind * 0.94;
    float light = dot(ink * ink, LUMA) + 0.0001;
    ink *= sqrt(limit * (1.0 - exp(-light / limit)) / light);
    ink = min(ink, 0.96) * 0.94 + 0.045 + 0.045 * (1.0 - smoothstep(0.0, 0.55, height));
    return ink + rim * (0.042 + 0.216 * max(facing, 0.0) + 0.096 * max(-facing, 0.0));
}

// Lift the darkest parts of the picture into the range the ink allows. Keep the colour
// differences across the glass, including where the picture is too dark to write on.
vec3 clearGlass(vec3 behind, float bevel, float height, float facing, float rim) {
    vec3 ink = mix(min(behind, 1.0), base.rgb, 0.16);
    float light = dot(ink, LUMA);
    float floorLight = min(1.0, allowed() + 0.006);
    float square = light * light;
    float level = mix(floorLight, 1.0, square * square * light);
    ink = min(ink + max(0.0, level - light), 1.0);
    // A saturated channel can reach white before we have enough light for the text.
    float headroom = max(1.0 - dot(ink, LUMA), 0.0001);
    ink = mix(ink, vec3(1.0), clamp(1.0 - (1.0 - floorLight) / headroom, 0.0, 1.0));

    // The top catches the light. The rounded sides reflect it along the opposite edge.
    float top = 1.0 - smoothstep(0.0, 0.32, height);
    ink = mix(ink, vec3(1.0), 0.16 * top + 0.38 * bevel * max(facing, 0.0));
    ink *= 1.0 - (0.1 - 0.08 * facing) * bevel * bevel;
    return mix(ink, vec3(1.0), rim * (0.19 + 0.72 * abs(facing)));
}

void main() {
    vec2 at = (qt_TexCoord0 - 0.5) * extent;
    vec2 size = extent - 2.0 * room;
    float curve = min(radius, 0.5 * min(size.x, size.y));
    vec2 normal;
    float away = outline(at, size, curve, normal);
    // Cover the last screen pixel in part, at any scale.
    float inside = clamp(0.5 - away / max(fwidth(away), 0.0001), 0.0, 1.0);

    // The rounded rim bends what lies beyond the glass into view.
    float depth = max(1.0, min(curve, 0.3 * size.y));
    float bevel = clamp(1.0 + away / depth, 0.0, 1.0);
    vec2 lens = normal * 1.7 * depth * bevel * bevel * bevel;
    vec3 behind = texture(frost, place.xy + place.zw * (0.5 + (at + lens) / size)).rgb;
    behind = max(vec3(0.0), mix(vec3(dot(behind, LUMA)), behind, 1.5));

    float height = at.y / size.y + 0.5;
    // Light from the upper left catches the rim, and leaves through the opposite corner.
    float facing = dot(normal, vec2(-0.53, -0.85));
    float rim = smoothstep(-1.7, -0.6, away);
    vec3 ink = pageLuminance < 0.0 ? smoked(behind, bevel, height, facing, rim)
                                   : clearGlass(behind, bevel, height, facing, rim);
    // Dither so that dark gradients do not band.
    ink = clamp(ink + (noise(gl_FragCoord.xy) - 0.5) / 255.0, 0.0, 1.0);
    color = mix(shadowAt(at, size, curve), vec4(ink, 1.0), inside) * qt_Opacity;
}
