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
    float split;
    float imageAspect;
    float cardRadius;
    vec2 extent;
    vec4 card;
};
layout(binding = 1) uniform sampler2D cover;
layout(binding = 2) uniform sampler2D soft;
layout(binding = 3) uniform sampler2D frost;

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);

mat2 turn(float angle) {
    float s = sin(angle), c = cos(angle);
    return mat2(c, s, -s, c);
}

// Colours of the cover at any coordinate, mirrored at its edges. Without blur the
// texture is a palette of 4 x 4 averages, so ease between its texels.
vec3 tint(vec2 at) {
    at = 1.0 - abs(mod(at, 2.0) - 1.0);
    if (blur == 0.0) {
        vec2 cell = at * 4.0 - 0.5;
        at = (floor(cell) + smoothstep(0.0, 1.0, fract(cell)) + 0.5) / 4.0;
    }
    return texture(soft, at).rgb;
}

// Dark yellow reads as olive, so lean it towards bronze.
vec3 bronze(vec3 ink) {
    ink.g *= 1.0 - 0.20 * clamp(2.0 * (min(ink.r, ink.g) - ink.b) / (ink.r + ink.g + 0.02), 0.0, 1.0);
    return ink;
}

// Folds of the cover's own colours. The phase is ambient, independent of the
// transport, analysis and lyric clocks. Its factors are whole numbers, so every
// movement meets itself when the phase wraps.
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

    // Expose dark and light covers alike. Muted hues need help, since blurring
    // averages them to grey, while vivid ones are left close to the original.
    float level = dot(tint(vec2(0.28)) + tint(vec2(0.72)) + tint(vec2(0.28, 0.72))
                      + tint(vec2(0.72, 0.28)), LUMA) * 0.25;
    float light = dot(ink, LUMA);
    float peak = max(ink.r, max(ink.g, ink.b));
    float vivid = (peak - min(ink.r, min(ink.g, ink.b))) / (peak + 0.02);
    ink = max(vec3(0.0), mix(vec3(light), ink, mix(4.6, 1.2, smoothstep(0.05, 0.60, vivid))));
    ink *= clamp(0.40 / (level + 0.09), 0.6, 2.6);
    ink *= 0.42 + 0.78 * smoothstep(0.0, 1.0, 0.5 + 0.5 * sin(dot(f, vec2(-2.0, 3.4)) - 7.0 * phase));
    ink = bronze(ink);
    // Roll off below the brightness at which white text stops being readable.
    peak = max(dot(ink, LUMA), 0.62 * max(ink.r, max(ink.g, ink.b))) + 0.001;
    return ink * 0.36 * (1.0 - exp(-peak / 0.36)) / peak + vec3(0.012, 0.013, 0.017);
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

// Tinted glass over a scene that is already blurred. The tone curve keeps the hues and
// shapes behind it, but never gets brighter than white text allows. Only the bevel around
// the text gathers more light.
vec3 glass(vec3 behind, float away, float bevel, float height, vec2 normal) {
    float light = dot(behind, LUMA);
    vec3 ink = bronze(max(vec3(0.0), mix(vec3(light), behind, 1.5)));
    float peak = max(dot(ink, LUMA), 0.62 * max(ink.r, max(ink.g, ink.b))) + 0.001;
    float cap = 0.34 + 0.34 * bevel * bevel * bevel;
    ink *= cap * (1.0 - exp(-peak / cap)) / peak;
    ink = ink * 0.94 + 0.045 + 0.045 * (1.0 - smoothstep(0.0, 0.55, height));
    // Light from the upper left catches the rim, and leaves through the opposite corner.
    float facing = dot(normal, vec2(-0.53, -0.85));
    float rim = smoothstep(-1.7, -0.6, away);
    return ink + rim * (0.07 + 0.36 * max(facing, 0.0) + 0.16 * max(-facing, 0.0))
           + 0.06 * bevel * bevel * max(facing, 0.0);
}

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

void main() {
    vec2 p = qt_TexCoord0;
    float aspect = extent.x / extent.y;
    vec3 air = atmosphere(p);

    // Centre the artwork in the first half of a split view and let its far edge
    // dissolve, or out to both sides when it stands alone. Grow the image when
    // needed so that the near edges always reach the screen.
    vec2 whole = vec2(0.5 * imageAspect / aspect, 0.5);
    vec2 beside = whole * max(1.0, 0.27 / whole.x);
    vec2 above = whole * max(0.5, 0.5 / whole.x);
    vec2 reach = mix(whole, mix(beside, above, stacked), split);
    vec2 centre = mix(vec2(0.5), mix(vec2(0.25, 0.5), vec2(0.5, 0.25), stacked), split);
    reach *= 1.03 - 0.012 * cos(3.0 * phase);
    vec2 uv = (p - centre) / (2.0 * reach) + 0.5;
    float end = mix(min(0.545, centre.x + reach.x), min(0.53, centre.y + reach.y), stacked);
    float edge = mix(abs(uv.x - 0.5) * 2.0, mix(p.x, p.y, stacked) / end, split);
    // Bright folds reach further over the artwork, so the boundary is never a seam.
    edge += 0.36 * dot(air, LUMA) * smoothstep(0.35, 0.8, edge);

    vec2 at = p * extent - card.xy - 0.5 * card.zw;
    vec2 normal;
    float away = outline(at, card.zw, cardRadius, normal);
    float pane = blur * clamp(0.5 - away, 0.0, 1.0);
    // The rounded rim of the card, from its inner side to its edge.
    float bevel = clamp(1.0 + away / max(1.0, cardRadius), 0.0, 1.0);

    vec4 art;
    if (blur > 0.0) {
        // Widen the filter footprint as detail dissolves.
        vec4 sharp = texture(cover, uv, 5.0 * smoothstep(0.50, 0.92, edge));
        // The bevel bends what lies beyond the card into view.
        vec2 lens = normal * 34.0 * bevel * bevel * bevel / (extent * 2.0 * reach);
        art = mix(sharp, texture(frost, uv + pane * lens), pane);
        art = mix(art, texture(soft, uv), smoothstep(0.66, 0.96, edge));
    } else {
        art = texture(cover, uv);
    }
    float weight = (1.0 - smoothstep(0.56, 1.0, edge)) * (1.0 - 0.88 * focusAmount);
    vec3 scene = air * (1.0 - weight * art.a) + art.rgb * 0.94 * weight;
    // Lift the card off the artwork with a soft shadow below it.
    vec2 unused;
    float drop = outline(at - vec2(0.0, 10.0), card.zw, cardRadius, unused);
    scene *= 1.0 - 0.34 * blur * (1.0 - pane) * exp(-max(drop, 0.0) / 20.0);
    scene = mix(scene, glass(scene, away, bevel, at.y / max(1.0, card.w) + 0.5, normal), pane);
    // Dither so that dark gradients do not band.
    scene += (noise(gl_FragCoord.xy) - 0.5) / 255.0;
    color = vec4(scene, 1.0) * qt_Opacity;
}
