#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 base;
    vec4 primary;
    float blend;
    vec2 extent;
    float radius;
};

layout(binding = 1) uniform sampler2D tones;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

mat2 turn(float angle) {
    float s = sin(angle), c = cos(angle);
    return mat2(c, s, -s, c);
}

// Yellow and orange turn to olive and brown when they get darker. Lean them towards red, or
// towards green on the other side of yellow, to keep them looking like colours.
vec3 warm(vec3 ink, float amount) {
    float yellow = clamp(2.0 * (min(ink.r, ink.g) - ink.b) / (ink.r + ink.g + 0.02), 0.0, 1.0);
    float red = smoothstep(-0.30, -0.05, (ink.r - ink.g) / (max(ink.r, ink.g) + 0.02));
    ink.rg *= 1.0 - amount * yellow * vec2(1.0 - red, red);
    return ink;
}

// Roll off towards the luminance that white text needs behind it. Measuring the light instead
// of the strongest channel leaves red, orange and blue vivid.
vec3 expose(vec3 ink, float limit) {
    float light = dot(ink * ink, LUMA) + 0.0001;
    ink *= sqrt(limit * (1.0 - exp(-light / limit)) / light);
    return min(ink, 0.96);
}

// A still variation of the fullscreen folds. Warp the palette coordinates,
// keeping both colour fields independent of the page's scrolling position.
vec3 atmosphere(vec2 p, float light) {
    vec2 f = (p - 0.5) * vec2(extent.x / extent.y, 1.0);
    f += 0.30 * sin(2.3 * f.yx + vec2(0.0, 1.7));
    f += 0.17 * sin(4.1 * f.yx + vec2(2.1, 0.4));
    f += 0.08 * sin(7.3 * f.yx);
    float twist = 1.5 * exp(-1.3 * dot(f, f));
    float fold = smoothstep(0.0, 1.0, 0.5 + 0.5 * sin(dot(f, vec2(3.1, -2.2))));
    float glow = 0.5 + 0.5 * sin(dot(f, vec2(-2.0, 3.4)) + 0.8);
    // With no cover, split the accent into neighbouring hues around the grey axis.
    // Neutral themes remain neutral. Lit folds keep the original accent.
    vec3 axis = vec3(0.57735027);
    float angle = -1.05 * (1.0 - glow) - 0.35 * fold;
    vec3 neutral = vec3(dot(primary.rgb, vec3(1.0 / 3.0)));
    vec3 tint = neutral + (primary.rgb - neutral) * cos(angle)
                + cross(axis, primary.rgb) * sin(angle);
    if (blend > 0.0) {
        vec3 a = texture(tones, turn(twist) * f * 0.62 + 0.5).rgb;
        vec3 b = texture(tones, turn(2.4 - twist) * f * 0.95 + vec2(0.36, 0.61)).rgb;
        tint = mix(tint, mix(a, b, fold), blend);
    }
    float level = dot(tint, LUMA);
    vec3 vivid = max(vec3(0.0), mix(vec3(level), tint, 1.45));
    vivid = warm(vivid, 0.64 - 0.42 * glow);
    float energy = (0.06 + 0.94 * glow) * (0.20 + 0.80 * fold);
    float crest = sin(5.2 * f.x + 3.0 * f.y + 0.65);
    energy = mix(energy, smoothstep(-0.45, 1.0, crest), 0.32);
    energy *= 1.0 - 0.68 * smoothstep(0.14, 0.92, p.y);
    vec3 dark = expose(vivid, 0.062) * (0.035 + 0.965 * energy);
    vec3 pale = mix(base.rgb, vivid, 0.015 + 0.34 * energy);
    return mix(base.rgb + dark * (1.0 - base.rgb), pale, light);
}

// Signed distance and outward normal of the rounded pane, as on the fullscreen card.
float outline(vec2 at, out vec2 normal) {
    vec2 box = abs(at) - 0.5 * extent + radius;
    vec2 corner = max(box, 0.0);
    normal = dot(corner, corner) > 0.0 ? normalize(corner)
                                       : (box.x > box.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    normal *= sign(at);
    return length(corner) + min(max(box.x, box.y), 0.0) - radius;
}

void main() {
    vec2 p = qt_TexCoord0;
    vec2 normal;
    float edge = -outline((p - 0.5) * extent, normal);
    float bevel = 1.0 - smoothstep(0.0, radius, edge);
    bevel *= bevel;
    vec2 uv = p + normal * bevel * radius / extent;
    float light = smoothstep(0.0, 1.0, dot(base.rgb, LUMA));
    vec3 ink = atmosphere(uv, light);

    // Soft reflection across the face and a fine directional highlight on the lip.
    float facing = dot(normal, vec2(-0.53, -0.85));
    float shine = 1.0 - smoothstep(0.0, 0.52, abs(uv.x + 0.78 * uv.y - 0.36));
    ink = mix(ink, vec3(1.0), (0.024 + 0.038 * shine) * (1.0 - uv.y));
    ink += bevel * (0.022 + 0.065 * max(0.0, facing));
    float rim = 1.0 - smoothstep(0.45, 1.55, edge);
    ink = mix(ink, vec3(1.0 - light), rim * (0.16 + 0.32 * max(0.0, facing)));
    float noise = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
    ink += (noise - 0.5) / 255.0;
    float alpha = smoothstep(-0.5, 0.5, edge) * qt_Opacity;
    color = vec4(ink * alpha, alpha);
}
