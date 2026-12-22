#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 base;
    vec4 primary;
    vec4 reflection;
    float reflectionStrength;
    float tintStrength;
    float phase;
    float hasPalette;
    vec2 extent;
};

layout(binding = 1) uniform sampler2D tones;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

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

// Concentrate the second colour in soft reflections, away from the warmest folds.
vec3 finishField(vec3 ink, vec2 p, vec2 f, float warmth) {
    float light = step(0.5, dot(base.rgb, LUMA));
    if (reflectionStrength > 0.0) {
        float swing = 0.5 + 0.5 * sin(dot(f, vec2(-3.3, 4.5)) + 1.6);
        vec2 crown = p - vec2(0.10 + 0.13 * sin(5.0 * p.y), 0.025);
        vec2 wash = p - vec2(0.32, 0.77 - 0.16 * sin(5.0 * p.x - 0.29)
                                     - 0.046 * sin(8.0 * f.x + 1.5));
        vec2 tail = p - vec2(0.98, 0.98 + 0.10 * sin(3.0 * f.x));
        float flare = 0.113 + 0.117 * smoothstep(0.0, 1.0, swing)
                    + 0.76 * exp(-dot(crown * crown, vec2(6.13, 10.75)))
                    + 0.60 * exp(-dot(wash * wash, vec2(4.88, 22.73)))
                    + 0.66 * exp(-dot(tail * tail, vec2(7.14, 23.26)));
        float amount = reflectionStrength;
        if (hasPalette > 0.0) {
            amount *= mix(0.225, 0.20, light);
        } else {
            if (light == 0.0)
                amount *= 2.0 - amount;
            amount *= mix(0.435, 0.55, light) * (1.0 - 0.92 * smoothstep(0.02, 0.94, warmth));
        }
        ink = mix(ink, reflection.rgb, min(1.0, flare) * amount);
    }
    float saturation = 1.0 + max(tintStrength - 0.65, 0.0) * mix(0.8, 0.4, light);
    ink = clamp(mix(vec3(dot(ink, LUMA)), ink, saturation), 0.0, 1.0);
    return mix(base.rgb, ink, min(1.0, tintStrength / 0.65));
}

// Extend the cover edges into the fullscreen folds before the glass.
vec3 atmosphere(vec2 p) {
    vec2 f = (p - 0.5) * vec2(extent.x / extent.y, 1.0);
    f += 0.30 * sin(2.3 * f.yx + phase * vec2(9.0, -11.0) + vec2(0.0, 1.7));
    f += 0.17 * sin(4.1 * f.yx + phase * vec2(-14.0, 10.0) + vec2(2.1, 0.4));
    f += 0.08 * sin(7.3 * f.yx + phase * vec2(13.0, 19.0));
    float twist = 1.5 * exp(-1.3 * dot(f, f));
    vec3 near = tint(turn(4.0 * phase + twist) * f * 0.62 + 0.5);
    vec3 far = tint(turn(2.4 - 5.0 * phase - twist) * f * 0.95 + vec2(0.36, 0.61));
    float fold = 0.5 + 0.5 * sin(dot(f, vec2(3.1, -2.2)) + 8.0 * phase);
    vec3 ink = mix(near, far, smoothstep(0.15, 0.85, fold));

    if (hasPalette > 0.0) {
        // Follow the perimeter, as in the spill beside fullscreen artwork.
        // Pull colours from a narrow strip, never the shapes in the centre.
        vec2 wave = sin(5.0 * p.yx + 8.0 * p - 9.0 * phase)
                  + 0.6 * sin(9.0 * p.yx - 11.0 * p + 14.0 * phase + 1.3);
        vec2 at = p + 0.10 * wave;
        vec3 left = tint(vec2(0.028, at.y));
        vec3 right = tint(vec2(0.972, at.y));
        vec3 across = mix(left, right, smoothstep(0.15, 0.85, at.x));
        vec3 along = mix(tint(vec2(at.x, 0.028)), tint(vec2(at.x, 0.972)),
                         smoothstep(0.1, 0.9, at.y));
        float side = smoothstep(0.08, 0.44, abs(at.x - 0.5));
        vec3 spill = mix(along, across, side);
        // Preserve the cover's dark edges and bright streaks as they cross
        // the pane, without projecting the subject itself.
        ink = mix(ink, spill, 0.55 + 0.4 * side);
        ink = smoothstep(vec3(0.0), vec3(1.0), ink);
        ink = clamp(mix(vec3(dot(ink, LUMA)), ink, 1.22), 0.0, 1.0);
        return finishField(ink, p, f, 0.0);
    }

    // The neutral ramp has a mean of 0.5. Apply the fullscreen exposure
    // curve to the mixing weight alone, keeping the theme hues intact.
    float glow = smoothstep(0.0, 1.0, 0.5 + 0.5 * sin(dot(f, vec2(-2.0, 3.4)) - 7.0 * phase));
    float value = ink.r * (0.44 / 0.59) * mix(0.50, 1.20, glow);
    float power = value * value + 0.0001;
    float exposed = value * sqrt(0.17 * (1.0 - exp(-power / 0.17)) / power);
    float weight = 0.62 * (exposed + 0.013);
    return finishField(mix(base.rgb, primary.rgb, weight), p, f, 4.0 * weight);
}

void main() {
    color = vec4(atmosphere(qt_TexCoord0), 1.0) * qt_Opacity;
}
