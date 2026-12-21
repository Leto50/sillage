#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    vec4 base;
    float hasPalette;
    float pageLuminance;
    vec2 extent;
    float radius;
    float diffusion;
};

layout(binding = 1) uniform sampler2D field;
const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

// Transmit the colour field through the pane. Scatter nearby light without
// washing the whole surface with a fixed percentage of the theme background.
vec3 glass(vec2 uv) {
    vec3 ink = texture(field, uv).rgb;
    if (hasPalette == 0.0)
        return ink;
    if (diffusion > 0.0) {
        vec2 d = vec2(diffusion) / extent;
        vec3 neighbours = texture(field, uv + d).rgb + texture(field, uv - d).rgb
                        + texture(field, uv + vec2(d.x, -d.y)).rgb
                        + texture(field, uv + vec2(-d.x, d.y)).rgb;
        ink = mix(ink, neighbours * 0.25, 0.6);
    }

    // Work in linear light. Lift the colour before scattering theme light on light
    // themes, and attenuate bright patches behind light text on dark themes.
    if (pageLuminance > 0.0)
        ink /= max(0.48, max(ink.r, max(ink.g, ink.b)));
    vec3 linear = pow((ink + 0.055) / 1.055, vec3(2.4));
    float luma = dot(linear, LUMA);
    if (pageLuminance > 0.0) {
        float floorY = min(1.0, pageLuminance + 0.075);
        vec3 scatter = pow((base.rgb + 0.055) / 1.055, vec3(2.4));
        float lift = clamp((floorY - luma) / max(0.001, dot(scatter, LUMA) - luma), 0.0, 1.0);
        linear = mix(linear, scatter, lift);
    } else {
        float ceiling = max(0.001, -pageLuminance * 0.76);
        linear *= ceiling * (1.0 - exp(-luma / ceiling)) / max(luma, 0.00001);
    }
    return max(vec3(0.0), 1.055 * pow(linear, vec3(1.0 / 2.4)) - 0.055);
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
    vec3 ink = glass(uv);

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
