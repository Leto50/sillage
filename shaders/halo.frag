#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float reach;
    float blur;
    float vivid;
    float light;
    vec2 extent;
    vec4 shade;
};
layout(binding = 1) uniform sampler2D picture;

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

// The colours of a picture, blurred and spread around its shape. A plain colour in their place
// makes a shadow. `blur` skips to a small mipmap of the picture, and four readings hide its grid.
void main() {
    vec2 size = extent - 2.0 * reach;
    vec2 at = qt_TexCoord0 * extent - reach;
    vec2 box = abs(at - 0.5 * size) - 0.5 * size + radius;
    float away = length(max(box, 0.0)) + min(max(box.x, box.y), 0.0) - radius;
    float strength = 1.0 - smoothstep(-reach, reach, away);

    vec4 ink = vec4(0.0);
    for (int i = 0; i < 4; ++i) {
        vec2 aside = vec2(i < 2 ? -0.08 : 0.08, i == 0 || i == 2 ? -0.08 : 0.08);
        ink += 0.25 * texture(picture, clamp(at / size + aside, 0.0, 1.0), blur);
    }
    vec3 beam = ink.rgb / max(ink.a, 0.001);
    beam = clamp(mix(vec3(dot(beam, LUMA)), beam, vivid) * light, 0.0, 1.0);
    beam = mix(beam, shade.rgb, shade.a);
    // Dither so that the light does not band where it fades.
    beam = clamp(beam + (noise(gl_FragCoord.xy) - 0.5) / 255.0 / max(strength * qt_Opacity, 0.05), 0.0, 1.0);
    color = vec4(beam, 1.0) * strength * mix(ink.a, 1.0, shade.a) * qt_Opacity;
}
