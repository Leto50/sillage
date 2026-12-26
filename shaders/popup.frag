#version 440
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

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

float outline(vec2 at, vec2 size, float curve, out vec2 normal) {
    vec2 box = abs(at) - 0.5 * size + curve;
    vec2 corner = max(box, 0.0);
    normal = dot(corner, corner) > 0.0 ? normalize(corner)
                                       : (box.x > box.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    normal *= vec2(at.x < 0.0 ? -1.0 : 1.0, at.y < 0.0 ? -1.0 : 1.0);
    return length(corner) + min(max(box.x, box.y), 0.0) - curve;
}

// A shadow that lies lower than its pane. Half as much as `soft` is the deviation of its blur.
float fall(vec2 at, vec2 size, float curve, float lower, float soft) {
    vec2 unused;
    return 1.0 - smoothstep(-soft, soft, outline(at - vec2(0.0, lower), size, curve, unused));
}

// The grey at the contrast bound of the theme: the lightest one that light ink allows behind it, or
// the darkest one for dark ink.
float allowed() {
    return max(0.0, 1.055 * pow(abs(pageLuminance), 1.0 / 2.4) - 0.055);
}

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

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

    float far = fall(at, size, radius, rise * (dark ? 22.0 : 20.0), rise * (dark ? 60.0 : 54.0));
    float near = fall(at, size, radius, rise * (dark ? 3.0 : 2.0), rise * (dark ? 12.0 : 9.0));
    float shadow = 1.0 - (1.0 - far * (dark ? 0.6 : 0.2)) * (1.0 - near * (dark ? 0.4 : 0.12));
    vec4 around = vec4(dark ? vec3(0.0) : vec3(0.173, 0.137, 0.137), 1.0) * shadow;
    color = mix(around, vec4(ink, 1.0), inside) * qt_Opacity;
}
