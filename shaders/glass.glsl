const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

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

// The distance from the edge of a rounded card, negative inside, and the direction of the
// closest edge.
float outline(vec2 at, vec2 size, float radius, out vec2 normal) {
    vec2 box = abs(at) - 0.5 * size + radius;
    vec2 corner = max(box, 0.0);
    normal = dot(corner, corner) > 0.0 ? normalize(corner)
                                       : (box.x > box.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    normal *= vec2(at.x < 0.0 ? -1.0 : 1.0, at.y < 0.0 ? -1.0 : 1.0);
    return length(corner) + min(max(box.x, box.y), 0.0) - radius;
}

// One piece of glass: the card, or a small control.
struct Pane {
    vec2 at;
    vec2 size;
    vec2 normal;
    float radius;
    float opacity;
    float away;
    // What the shadows of every pane leave of the light.
    float light;
};

// Keep the closest pane, and lift each of them off the artwork with a soft shadow below it.
Pane lay(Pane nearest, vec2 pixel, vec4 shape, float radius, float opacity, vec3 shadow) {
    vec2 at = pixel - shape.xy - 0.5 * shape.zw;
    // Most of the screen is out of reach, where the shadow is too weak to see.
    vec2 gap = abs(at) - 0.5 * shape.zw;
    if (opacity <= 0.0 || max(gap.x, gap.y) > shadow.x + 6.0 * shadow.y)
        return nearest;
    vec2 normal, unused;
    radius = min(radius, 0.5 * min(shape.z, shape.w));
    float away = outline(at, shape.zw, radius, normal);
    float drop = outline(at - vec2(0.0, shadow.x), shape.zw, radius, unused);
    float light = nearest.light * (1.0 - shadow.z * opacity * exp(-max(drop, 0.0) / shadow.y));
    if (away < nearest.away)
        nearest = Pane(at, shape.zw, normal, radius, opacity, away, light);
    nearest.light = light;
    return nearest;
}

// Tinted glass over a scene that is already blurred. The tone curve keeps the hues and
// shapes behind it, but never gets brighter than white text allows. Only the bevel around
// the text gathers more light.
vec3 glass(vec3 behind, float away, float bevel, float height, vec2 normal) {
    float light = dot(behind, LUMA);
    vec3 ink = warm(max(vec3(0.0), mix(vec3(light), behind, 1.5)), 0.34);
    ink = expose(ink, 0.11 + 0.156 * bevel * bevel * bevel);
    ink = ink * 0.94 + 0.045 + 0.045 * (1.0 - smoothstep(0.0, 0.55, height));
    // Light from the upper left catches the rim, and leaves through the opposite corner. It stays
    // faint, since the same rim is a large part of a small control.
    float facing = dot(normal, vec2(-0.53, -0.85));
    float rim = smoothstep(-1.7, -0.6, away);
    return ink + rim * (0.042 + 0.216 * max(facing, 0.0) + 0.096 * max(-facing, 0.0))
           + 0.036 * bevel * bevel * max(facing, 0.0);
}
