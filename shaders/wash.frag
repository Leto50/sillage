#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float falling;
    vec4 start;
    vec4 end;
};

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

// Light that rises from the lower edge, or falls from the upper one, and fades before the other. It
// turns from one colour into another on its way. Both come with their strength, multiplied in.
void main() {
    float near = mix(qt_TexCoord0.y, 1.0 - qt_TexCoord0.y, falling);
    vec4 light = mix(start, end, smoothstep(0.12, 0.88, qt_TexCoord0.x));
    light *= smoothstep(0.0, 1.0, near) * qt_Opacity;
    // Dither so that so little light does not band.
    color = max(light + (noise(gl_FragCoord.xy) - 0.5) / 255.0 * vec4(1.0, 1.0, 1.0, 0.0), 0.0);
}
