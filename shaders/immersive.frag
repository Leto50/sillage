#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float phase;
    float blur;
    float focusAmount;
    float stacked;
    float imageAspect;
    float aspect;
    float split;
};
layout(binding = 1) uniform sampler2D cover;

void main() {
    vec2 p = qt_TexCoord0;
    // Broad, independently drifting folds of colour. This phase is ambient, independent
    // of the transport, analysis and lyric clocks. All harmonics loop together.
    vec2 field = (p - 0.5) * vec2(aspect, 1.0);
    field += 0.12 * sin(4.0 * field.yx + vec2(3.0, -2.0) * phase);
    vec2 folds = 0.5 + 0.5 * sin(vec2(6.0, 4.0) * field + phase * vec2(2.0, 3.0)
                                + 1.6 * sin(3.0 * field.yx - phase));
    vec3 palette;
    if (blur > 0.0) {
        // A high mip bias turns the moving sample into soft fields, without a second
        // full-size backdrop texture or a chain of offscreen blur passes.
        // Use affine sample coordinates so the filter does not sharpen at the
        // turning points of the moving folds.
        vec2 drift = 0.12 * vec2(sin(phase * 2.0), cos(phase * 3.0));
        vec3 a = texture(cover, vec2(0.19, 0.11) + 0.26 * p + drift, 9.0).rgb;
        vec3 b = texture(cover, vec2(0.63, 0.60) + 0.22 * p - drift, 9.0).rgb;
        vec3 c = texture(cover, vec2(0.36, 0.42) + 0.23 * p + drift.yx, 9.0).rgb;
        palette = mix(mix(a, b, folds.x), c, folds.y);
    } else {
        vec3 a = texture(cover, vec2(0.28, 0.24)).rgb;
        vec3 b = texture(cover, vec2(0.73, 0.56)).rgb;
        vec3 c = texture(cover, vec2(0.48, 0.84)).rgb;
        palette = mix(mix(a, b, folds.x), c, folds.y);
    }
    float light = dot(palette, vec3(0.2126, 0.7152, 0.0722));
    vec3 atmosphere = mix(vec3(light), palette, 1.24);
    atmosphere = clamp(atmosphere * (0.25 + 0.42 * folds.x) / (0.55 + light)
                       + vec3(0.02, 0.025, 0.04) * (1.0 + folds.y), 0.0, 0.64);
    atmosphere *= 1.0 - 0.36 * abs(2.0 * p.y - 1.0);

    // Keep the main artwork undistorted. Fade along its trailing edge in split
    // view, and out to both sides of the centred artwork in art-only view.
    vec2 size = mix(vec2(1.0), mix(vec2(0.56, 1.0), vec2(1.0, 0.5), stacked), split);
    float ratio = aspect * size.x / (size.y * imageAspect);
    vec2 q = p / size;
    vec2 uv = (q - 0.5) * vec2(ratio, 1.0) / mix(1.0, max(1.0, ratio), split);
    uv *= 0.97 + 0.022 * cos(phase);
    uv += vec2(0.5 + 0.007 * sin(phase), 0.5);
    float edge = mix(abs(uv.x - 0.5) * 2.0, mix(q.x, q.y, stacked), split);
    edge += 0.036 * (folds.y - 0.5);
    float dissolve = smoothstep(0.50, 0.98, edge);
    // Expand the filter footprint continuously as detail dissolves. No mipmaps
    // are allocated or sampled when the user's blur setting is off.
    vec4 ink = blur > 0.0 ? texture(cover, uv, 7.5 * smoothstep(0.46, 0.96, edge))
                          : texture(cover, uv);
    float weight = (1.0 - dissolve) * (1.0 - 0.84 * focusAmount);
    vec3 scene = mix(atmosphere, ink.rgb * 0.94, weight * ink.a);
    color = vec4(scene, 1.0) * qt_Opacity;
}
