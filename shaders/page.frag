#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 base;
    vec4 primary;
    float hasPalette;
    vec2 extent;
    float radius;
};

layout(binding = 1) uniform sampler2D tones;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

// Hold the fullscreen atmosphere at its initial phase.
const float phase = 0.0;

// Stay on the cover, mirrored at its edges.
vec2 mirror(vec2 at) {
    return 1.0 - abs(mod(at, 2.0) - 1.0);
}

mat2 turn(float angle) {
    float s = sin(angle), c = cos(angle);
    return mat2(c, s, -s, c);
}

vec3 tint(vec2 at) {
    if (hasPalette > 0.0)
        return texture(tones, mirror(at)).rgb;
    vec2 cell = mirror(at) * 4.0 - 0.5;
    at = (floor(cell) + smoothstep(0.0, 1.0, fract(cell)) + 0.5) / 4.0;
    // Without a cover, feed a neutral ramp through the same folds. Its output
    // controls only the amount of accent mixed into the theme background.
    return vec3(smoothstep(0.75, 1.35, at.x + at.y));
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

// Keep this function identical to atmosphere() in immersive.frag.
vec3 atmosphere(vec2 p, vec3 average, float limit) {
    vec2 f = (p - 0.5) * vec2(extent.x / extent.y, 1.0);
    f += 0.30 * sin(2.3 * f.yx + phase * vec2(9.0, -11.0) + vec2(0.0, 1.7));
    f += 0.17 * sin(4.1 * f.yx + phase * vec2(-14.0, 10.0) + vec2(2.1, 0.4));
    f += 0.08 * sin(7.3 * f.yx + phase * vec2(13.0, 19.0));
    float twist = 1.5 * exp(-1.3 * dot(f, f));
    vec3 near = tint(turn(4.0 * phase + twist) * f * 0.62 + 0.5);
    vec3 far = tint(turn(2.4 - 5.0 * phase - twist) * f * 0.95 + vec2(0.36, 0.61));
    float fold = 0.5 + 0.5 * sin(dot(f, vec2(3.1, -2.2)) + 8.0 * phase);
    vec3 ink = mix(near, far, smoothstep(0.15, 0.85, fold));

    // Expose dark and light covers alike. Muted hues need help, since blurring
    // averages them to grey, while vivid ones are left close to the original.
    float level = dot(average, LUMA);
    float light = dot(ink, LUMA);
    float peak = max(ink.r, max(ink.g, ink.b));
    float vivid = (peak - min(ink.r, min(ink.g, ink.b))) / (peak + 0.02);
    ink = max(vec3(0.0), mix(vec3(light), ink, mix(3.8, 1.15, smoothstep(0.05, 0.90, vivid))));
    ink *= clamp(0.44 / (level + 0.09), 0.7, 2.6);
    // Brown is a dark orange, so light the warm shades. What is nearly black stays black.
    float brown = smoothstep(0.25, 0.75, (min(ink.r, 1.4 * ink.g) - ink.b) / (peak + 0.05));
    ink *= 1.0 + 1.5 * brown * (1.0 - smoothstep(0.05, 0.50, light));
    float glow = smoothstep(0.0, 1.0, 0.5 + 0.5 * sin(dot(f, vec2(-2.0, 3.4)) - 7.0 * phase));
    ink = warm(ink * mix(0.50 + 0.26 * brown, 1.20, glow), 0.52 - 0.18 * glow);
    return expose(ink, limit) + vec3(0.012, 0.013, 0.017);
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
    vec3 average = 0.25 * (tint(vec2(0.28)) + tint(vec2(0.72)) + tint(vec2(0.28, 0.72))
                           + tint(vec2(0.72, 0.28)));
    vec3 air = atmosphere(uv, average, 0.17);
    // Keep the header luminous and dim the folds behind the track list.
    float transmission = mix(0.78, 0.52, smoothstep(0.08, 0.45, p.y));
    vec3 ink = hasPalette == 0.0 ? mix(base.rgb, primary.rgb, 0.62 * dot(air, LUMA))
                                 : mix(air * transmission, mix(base.rgb, air, 0.24), light);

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
