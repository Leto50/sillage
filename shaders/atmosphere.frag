#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float strength;
    float dark;
    vec2 span;
};
layout(binding = 1) uniform sampler2D paletteImage;

void main() {
    vec2 uv = qt_TexCoord0;
    vec2 p = vec2(span.x + uv.x * span.y, uv.y);
    // Fold the thumbnail into broad washes without a clock or a full-size blur pass.
    vec2 q = p + 0.18 * sin(4.0 * p.yx + vec2(0.0, 1.4));
    vec3 a = texture(paletteImage, q * 0.77 + 0.1).rgb;
    vec3 b = texture(paletteImage, vec2(0.92, 0.76) - 0.65 * q.yx).rgb;
    float light = 0.5 + 0.5 * sin(dot(q, vec2(5.2, -3.1)));
    vec3 ink = mix(a, b, light);
    const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
    ink = clamp(mix(vec3(dot(ink, luma)), ink, 1.75), 0.0, 1.0);
    // On black, give saturated colours the same light budget as 18% white.
    float budget = mix(0.18, min(0.55, 0.18 * inversesqrt(dot(ink * ink, luma) + 0.001)), dark);
    float alpha = strength * budget * (0.50 + 0.50 * light) * (1.0 - 0.58 * smoothstep(0.2, 1.0, p.y));
    color = vec4(ink, 1.0) * (qt_Opacity * alpha);
}
