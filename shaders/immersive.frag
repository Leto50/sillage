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
    float grain;
    vec2 extent;
    vec4 card;
};
layout(binding = 1) uniform sampler2D cover;
layout(binding = 2) uniform sampler2D soft;
layout(binding = 3) uniform sampler2D frost;

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
// The share of the artwork that stretches into the background.
const float HEM = 0.028;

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
    ink = max(vec3(0.0), mix(vec3(light), ink, mix(3.8, 1.15, smoothstep(0.05, 0.90, vivid))));
    ink *= clamp(0.44 / (level + 0.09), 0.7, 2.6);
    // Brown is a dark orange, so light the warm shades. What is nearly black stays black.
    float brown = smoothstep(0.25, 0.75, (min(ink.r, 1.4 * ink.g) - ink.b) / (peak + 0.05));
    ink *= 1.0 + 1.5 * brown * (1.0 - smoothstep(0.05, 0.50, light));
    float glow = smoothstep(0.0, 1.0, 0.5 + 0.5 * sin(dot(f, vec2(-2.0, 3.4)) - 7.0 * phase));
    ink = warm(ink * mix(0.50 + 0.26 * brown, 1.20, glow), 0.52 - 0.18 * glow);
    return expose(ink, 0.17) + vec3(0.012, 0.013, 0.017);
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
    vec3 ink = warm(max(vec3(0.0), mix(vec3(light), behind, 1.5)), 0.34);
    ink = expose(ink, 0.11 + 0.26 * bevel * bevel * bevel);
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
    // dissolve. Grow the image when needed so that the near edges always reach the
    // screen. When it stands alone, fit all of it.
    vec2 whole = vec2(0.5 * imageAspect / aspect, 0.5);
    vec2 beside = whole * max(1.0, 0.27 / whole.x);
    vec2 above = whole * max(0.5, 0.5 / whole.x);
    whole *= min(1.0, 0.5 / whole.x);
    vec2 reach = mix(whole, mix(beside, above, stacked), split);
    vec2 centre = mix(vec2(0.5), mix(vec2(0.25, 0.5), vec2(0.5, above.y), stacked), split);
    reach *= 1.012 + 0.018 * split - 0.012 * cos(3.0 * phase);
    vec2 uv = (p - centre) / (2.0 * reach) + 0.5;
    float end = mix(min(0.545, centre.x + reach.x), min(0.47, centre.y + reach.y), stacked);
    // How far each pixel lost its detail, its shapes and the image itself.
    float edge = mix(p.x, p.y, stacked) / end;
    vec3 halved = smoothstep(vec3(0.60, 0.70, 0.58), vec3(0.95, 0.98, 1.04), vec3(edge));
    // Alone, the image keeps its colours up to the sides that do not reach the screen, and
    // the background pours out of them. A narrow hem stretches without end instead of
    // stopping, so no seam shows where the image is over.
    vec2 open = clamp((0.5 - whole) * 40.0, 0.0, 1.0);
    vec2 side = abs(uv - 0.5);
    vec2 past = max(side - 0.5 + HEM, 0.0);
    vec2 pulled = min(side, 0.5 - HEM) + HEM * (1.0 - exp(-past / HEM));
    vec2 poured = 0.5 + sign(uv - 0.5) * mix(side, pulled, open);
    // Waves travel outwards and bend the colours more and more. Distances are in screen heights.
    vec2 size = 2.0 * reach * vec2(aspect, 1.0);
    vec2 beyond = past * open * size;
    float run = max(beyond.x, beyond.y);
    float along = dot(p * vec2(aspect, 1.0), open.yx);
    float wave = sin(5.0 * along + 8.0 * run - 9.0 * phase)
                 + 0.6 * sin(9.0 * along - 11.0 * run + 14.0 * phase + 1.3);
    poured += open.yx * 0.16 * smoothstep(0.0, 0.5, run) * wave / size;
    vec3 alone = vec3(min(0.66, 0.2 * log2(1.0 + 70.0 * run)), smoothstep(0.02, 0.13, run),
                      smoothstep(0.05, 0.62, run + 0.05 * wave * smoothstep(0.0, 0.2, run)));
    vec3 loss = mix(alone, halved, split);
    // Beside text, the soft copy is a reflection, so its colours continue across the edge.
    uv = mix(poured, uv, split);
    uv = 1.0 - abs(mod(uv, 2.0) - 1.0);

    vec2 at = p * extent - card.xy - 0.5 * card.zw;
    vec2 normal;
    float away = outline(at, card.zw, cardRadius, normal);
    float pane = blur * clamp(0.5 - away, 0.0, 1.0);
    // The rounded rim of the card, from its inner side to its edge.
    float bevel = clamp(1.0 + away / max(1.0, cardRadius), 0.0, 1.0);

    vec4 art;
    if (blur > 0.0) {
        // Widen the filter footprint as detail dissolves.
        vec4 sharp = texture(cover, uv, grain + 5.0 * loss.x);
        // The bevel bends what lies beyond the card into view.
        vec2 lens = normal * 34.0 * bevel * bevel * bevel / (extent * 2.0 * reach);
        art = mix(sharp, texture(frost, uv + pane * lens), pane);
        // The lighter blur holds the colours of the edge, the vivid one leads into the scene.
        art = mix(art, mix(texture(frost, uv), texture(soft, uv), split), loss.y);
    } else {
        // Nothing blurs the stretched image here, so move on to the palette.
        art = mix(texture(cover, uv), vec4(tint(uv), 1.0), loss.y * (1.0 - split));
    }
    float weight = (1.0 - loss.z) * (1.0 - 0.88 * focusAmount);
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
