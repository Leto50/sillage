#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float phase;
    float blur;
    float veil;
    float beside;
    float cardRadius;
    float grain;
    vec2 extent;
    vec2 heading;
    vec4 card;
    vec4 place;
    vec4 paneA;
    vec4 paneB;
    vec4 paneC;
    vec4 paneD;
    vec4 paneRadii;
    vec4 paneOpacities;
};
layout(binding = 1) uniform sampler2D cover;
layout(binding = 2) uniform sampler2D soft;
layout(binding = 3) uniform sampler2D frost;
layout(binding = 4) uniform sampler2D hazy;

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
// The share of the artwork that stretches into the background.
const float HEM = 0.028;

// Stay on the cover, mirrored at its edges.
vec2 mirror(vec2 at) {
    return 1.0 - abs(mod(at, 2.0) - 1.0);
}

mat2 turn(float angle) {
    float s = sin(angle), c = cos(angle);
    return mat2(c, s, -s, c);
}

// Colours of the cover at any coordinate, mirrored at its edges. Without blur the
// texture is a palette of 4 x 4 averages, so ease between its texels.
vec3 tint(vec2 at) {
    at = mirror(at);
    if (blur == 0.0) {
        vec2 cell = at * 4.0 - 0.5;
        at = (floor(cell) + smoothstep(0.0, 1.0, fract(cell)) + 0.5) / 4.0;
    }
    return texture(soft, at).rgb;
}

// The soft colours on both sides of a point.
vec4 around(vec2 at, vec2 offset) {
    return texture(soft, mirror(at - offset)) + texture(soft, mirror(at + offset));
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
vec3 atmosphere(vec2 p, vec3 average, float limit) {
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
    float level = dot(average, LUMA);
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
    return expose(ink, limit) + vec3(0.012, 0.013, 0.017);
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

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

void main() {
    vec2 p = qt_TexCoord0;
    float aspect = extent.x / extent.y;
    vec3 average = 0.25 * (tint(vec2(0.28)) + tint(vec2(0.72)) + tint(vec2(0.28, 0.72))
                           + tint(vec2(0.72, 0.28)));
    // Beside text the background may be as bright as large white text allows.
    float limit = mix(0.17, 0.40, beside);
    vec3 air = atmosphere(p, average, limit);

    vec2 centre = (place.xy + 0.5 * place.zw) / extent;
    vec2 room = 0.5 - abs(centre - 0.5) - 0.5 * place.zw / extent;
    vec2 reach = 0.5 * place.zw / extent * (1.012 - 0.012 * cos(3.0 * phase));
    vec2 uv = (p - centre) / (2.0 * reach) + 0.5;
    // The image keeps its colours up to the sides that do not reach the screen, and the
    // background pours out of them. A narrow hem stretches without end instead of stopping,
    // so no seam shows where the image is over.
    vec2 open = clamp(room * extent / 8.0, 0.0, 1.0);
    vec2 side = abs(uv - 0.5);
    vec2 past = max(side - 0.5 + HEM, 0.0);
    vec2 pulled = min(side, 0.5 - HEM) + HEM * (1.0 - exp(-past / HEM));
    vec2 poured = 0.5 + sign(uv - 0.5) * mix(side, pulled, open);
    // Waves travel outwards and bend the colours more and more. Distances are in screen heights.
    vec2 size = 2.0 * reach * vec2(aspect, 1.0);
    float run = length(past * open * size);
    // The distance past the edge on the side of the text, and the position along that edge.
    vec2 from = (uv - 0.5) * size;
    float toward = dot(from, heading) - 0.5 * dot(size, heading);
    float across = dot(from, heading.yx);
    float along = dot(p * vec2(aspect, 1.0), open.yx);
    float wave = sin(5.0 * along + 8.0 * run - 9.0 * phase)
                 + 0.6 * sin(9.0 * along - 11.0 * run + 14.0 * phase + 1.3);
    poured += open.yx * 0.16 * smoothstep(0.0, 0.5, run) * wave / size;
    // How far each pixel lost its detail, its shapes and the image itself.
    vec3 loss = vec3(min(0.66, 0.2 * log2(1.0 + 70.0 * run)), smoothstep(0.02, 0.13, run),
                     smoothstep(0.05, 0.62, run + 0.05 * wave * smoothstep(0.0, 0.2, run)));
    // The corners of a cover often hold a hard shape that would grow into a large bubble, so colours
    // spread there like ink in water. They keep flowing in waves along the sides.
    float nook = min(side.x, side.y);
    float spill = smoothstep(0.004, 0.08, run) * smoothstep(0.24, 0.46, nook) * open.x * open.y;
    vec2 outward = past * open * size * sign(uv - 0.5);
    uv = mirror(poured);

    Pane pane = Pane(vec2(0.0), vec2(1.0), vec2(0.0), 1.0, 0.0, 1e6, 1.0);
    if (blur > 0.0) {
        vec2 pixel = p * extent;
        pane = lay(pane, pixel, card, cardRadius, 1.0, vec3(10.0, 20.0, 0.34));
        const vec3 low = vec3(4.0, 10.0, 0.2);
        pane = lay(pane, pixel, paneA, paneRadii.x, paneOpacities.x, low);
        pane = lay(pane, pixel, paneB, paneRadii.y, paneOpacities.y, low);
        pane = lay(pane, pixel, paneC, paneRadii.z, paneOpacities.z, low);
        pane = lay(pane, pixel, paneD, paneRadii.w, paneOpacities.w, low);
    }
    float inside = pane.opacity * clamp(0.5 - pane.away, 0.0, 1.0);
    // The rounded rim of the glass, from its inner side to its edge. Small panes have a thin one.
    float depth = max(1.0, min(pane.radius, 0.3 * pane.size.y));
    float bevel = clamp(1.0 + pane.away / depth, 0.0, 1.0);

    vec4 art;
    if (blur > 0.0) {
        // Widen the filter footprint as detail dissolves.
        vec4 sharp = texture(cover, uv, grain + 5.0 * loss.x);
        // The bevel bends what lies beyond the glass into view.
        vec2 lens = pane.normal * 1.7 * depth * bevel * bevel * bevel / (extent * 2.0 * reach);
        art = mix(sharp, texture(frost, uv + inside * lens), inside);
        art = mix(art, texture(hazy, uv), veil * (1.0 - inside));
        art = mix(art, texture(frost, uv), loss.y);
    } else {
        // Nothing blurs the stretched image here, so move on to the palette.
        art = mix(texture(cover, uv), vec4(tint(uv), 1.0), loss.y);
    }
    if (spill > 0.0) {
        float wide = 0.09 * (1.0 - exp(-run / 0.03)) + 0.7 * run;
        vec2 aside = vec2(-outward.y, outward.x) / run * wide / size;
        vec4 spread = 0.232 * texture(soft, mirror(poured)) + 0.195 * around(poured, aside / 3.0)
                      + 0.1225 * around(poured, aside / 1.5) + 0.0665 * around(poured, aside);
        art = mix(art, spread, spill);
    }
    // Light falls off towards the text, from well inside the artwork and along a curve, so that
    // no edge shows between them. The other sides have no text and keep their light.
    float swell = 0.035 * sin(5.0 * across - 9.0 * phase) + 0.02 * sin(9.0 * across + 14.0 * phase);
    float fall = smoothstep(-0.4 * dot(size, heading), 0.09, toward + swell + 0.3 * across * across);
    art.rgb = mix(art.rgb, expose(warm(art.rgb, 0.34), limit), beside * fall);
    float weight = 1.0 - loss.z;
    vec3 scene = air * (1.0 - weight * art.a) + art.rgb * 0.94 * weight;
    // Lyrics in front of the artwork darken every colour by the same share. Limiting the bright
    // ones only, as beside text, would flatten faces and make the other colours stand out.
    // White still gets dark enough for large white text.
    scene *= 1.0 - 0.38 * veil;
    scene *= mix(pane.light, 1.0, inside);
    scene = mix(scene, glass(scene, pane.away, bevel, pane.at.y / max(1.0, pane.size.y) + 0.5,
                             pane.normal), inside);
    // Dither so that dark gradients do not band.
    scene += (noise(gl_FragCoord.xy) - 0.5) / 255.0;
    color = vec4(scene, 1.0) * qt_Opacity;
}
