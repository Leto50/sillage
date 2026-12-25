#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float zoom;
    float ratio;
    vec2 extent;
    vec4 veil;
};
layout(binding = 1) uniform sampler2D photo;

float ramp(float from, float to, float x) {
    return clamp((x - from) / (to - from), 0.0, 1.0);
}

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

// A wide photo at the top of a page. It fills its box without stretching, and dissolves into the
// page below it. A veil in the colour of the page spreads where the name of the artist lies, so
// that the ink of the page stays readable on a white photo and on a black one.
void main() {
    vec2 at = qt_TexCoord0;
    float shape = extent.x / extent.y;
    vec2 seen = vec2(min(1.0, shape / ratio), min(1.0, ratio / shape));
    // Faces are closer to the top of a photo than to its middle.
    vec2 spot = (1.0 - seen) * vec2(0.5, 0.2) + seen * (0.5 + (at - 0.5) / zoom);
    vec4 texel = texture(photo, spot);
    vec3 ink = texel.rgb + (1.0 - texel.a) * veil.rgb;

    float pale = step(0.5, veil.g);
    vec2 away = mix((at - vec2(0.08, 0.92)) / vec2(0.62, 0.66),
                    (at - vec2(0.06, 0.94)) / vec2(0.66, 0.7), pale);
    ink = mix(ink, veil.rgb, mix(0.5, 0.69, pale) * (1.0 - min(1.0, length(away))));
    ink = mix(ink, veil.rgb, mix(0.5 * ramp(0.3, 0.82, at.y), 0.55 * ramp(0.34, 0.8, at.y), pale));

    float fade = 1.0 - 0.12 * ramp(0.34, 0.46, at.y) - 0.22 * ramp(0.46, 0.6, at.y)
                     - 0.3 * ramp(0.6, 0.75, at.y) - 0.24 * ramp(0.75, 0.89, at.y)
                     - 0.12 * ramp(0.89, 1.0, at.y);
    // Dither so that dark gradients do not band.
    ink = clamp(ink + (noise(gl_FragCoord.xy) - 0.5) / 255.0, 0.0, 1.0);
    color = vec4(ink, 1.0) * fade * qt_Opacity;
}
