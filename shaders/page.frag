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

    return ink;
}

vec3 toLinear(vec3 rgb) {
    return mix(pow((rgb + 0.055) / 1.055, vec3(2.4)), rgb / 12.92,
               lessThanEqual(rgb, vec3(0.04045)));
}

float encode(float level) {
    return level <= 0.0031308 ? 12.92 * level : 1.055 * pow(level, 1.0 / 2.4) - 0.055;
}

// The colours of a cover, held within the luminance that the page ink allows. A dark page dims
// bright colours along one curve instead of clipping them. A pale page lets a share of them
// through its paper.
vec3 settle(vec3 rgb) {
    float bound = abs(pageLuminance);
    float y = dot(toLinear(rgb), LUMA);
    if (pageLuminance < 0.0)
        return rgb * pow(bound / (bound + y * (1.0 - bound)), 0.441);
    return mix(base.rgb, rgb, 1.0 - encode(bound) - 0.062 * y);
}

// Without a cover the gradient already has the hues of the theme. Bring back only what passes the
// bound.
vec3 preserveContrast(vec3 rgb) {
    vec3 surface = toLinear(rgb), background = toLinear(base.rgb);
    float bg = dot(background, LUMA);
    float direction = sign(pageLuminance);
    float range = direction * (bg - abs(pageLuminance));
    float distance = direction * (bg - dot(surface, LUMA));
    if (distance <= range)
        return rgb;
    vec3 result = clamp(mix(background, surface, range / distance), 0.0, 1.0);
    return mix(1.055 * pow(result, vec3(1.0 / 2.4)) - 0.055, 12.92 * result,
               lessThanEqual(result, vec3(0.0031308)));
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
    ink = hasPalette > 0.0 ? settle(ink) : preserveContrast(ink);
    ink += bevel * (0.022 + 0.065 * max(0.0, facing));
    // Integrate the inner edge of the one-unit highlight over a screen pixel.
    float pixel = max(fwidth(edge), 0.0001);
    float rim = clamp(0.5 + (1.0 - edge) / pixel, 0.0, 1.0);
    ink = mix(ink, vec3(1.0 - light), rim * (0.16 + 0.32 * max(0.0, facing)));
    // The corner masks in Main clip the glass and the scrolling content together.
    // Applying coverage here too would square it along the outer curve.
    color = vec4(ink, 1.0) * qt_Opacity;
}
