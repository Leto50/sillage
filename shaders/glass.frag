#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float pageLuminance;
    vec2 extent;
    vec4 place;
    vec4 base;
};
layout(binding = 1) uniform sampler2D frost;

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

// Signed distance and outward normal of the rounded pane, as on the fullscreen card.
float outline(vec2 at, float curve, out vec2 normal) {
    vec2 box = abs(at) - 0.5 * extent + curve;
    vec2 corner = max(box, 0.0);
    normal = dot(corner, corner) > 0.0 ? normalize(corner)
                                       : (box.x > box.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    normal *= vec2(at.x < 0.0 ? -1.0 : 1.0, at.y < 0.0 ? -1.0 : 1.0);
    return length(corner) + min(max(box.x, box.y), 0.0) - curve;
}

// The grey at the contrast bound of the page: the lightest one that light ink allows behind it,
// or the darkest one for dark ink.
float allowed() {
    return max(0.0, 1.055 * pow(abs(pageLuminance), 1.0 / 2.4) - 0.055);
}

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

// Light glass lets a small share of the page through its own white, little enough for dark icons
// on a black cover. A hairline marks its edge.
vec3 milky(vec3 behind, float height, float facing, float rim) {
    vec3 ink = mix(base.rgb, min(behind, 1.0), min(0.2, 1.0 - allowed()));
    ink = mix(ink, vec3(1.0), 0.3 * (1.0 - smoothstep(0.0, 0.55, height)));
    return ink * (1.0 - rim * (0.12 + 0.06 * max(-facing, 0.0)));
}

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

void main() {
    vec2 at = (qt_TexCoord0 - 0.5) * extent;
    float curve = min(radius, 0.5 * min(extent.x, extent.y));
    vec2 normal;
    float away = outline(at, curve, normal);
    // Nothing is drawn past the outline. Cover the last screen pixel in part, at any scale.
    float inside = clamp(0.5 - away / max(fwidth(away), 0.0001), 0.0, 1.0);

    // The rounded rim bends what lies beyond the glass into view.
    float depth = max(1.0, min(curve, 0.3 * extent.y));
    float bevel = clamp(1.0 + away / depth, 0.0, 1.0);
    vec2 lens = normal * 1.7 * depth * bevel * bevel * bevel;
    vec3 behind = texture(frost, place.xy + place.zw * (0.5 + (at + lens) / extent)).rgb;
    behind = max(vec3(0.0), mix(vec3(dot(behind, LUMA)), behind, 1.5));

    float height = at.y / extent.y + 0.5;
    // Light from the upper left catches the rim, and leaves through the opposite corner.
    float facing = dot(normal, vec2(-0.53, -0.85));
    float rim = smoothstep(-1.7, -0.6, away);
    vec3 ink = pageLuminance < 0.0 ? smoked(behind, bevel, height, facing, rim)
                                   : milky(behind, height, facing, rim);
    // Dither so that dark gradients do not band.
    ink = clamp(ink + (noise(gl_FragCoord.xy) - 0.5) / 255.0, 0.0, 1.0);
    color = vec4(ink, 1.0) * inside * qt_Opacity;
}
