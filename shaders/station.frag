#version 440
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 color;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    // 0 for a tile, 1 for the wide card, 2 for a strip, 3 for a band.
    float form;
    float glow;
    float zoom;
    float ratio;
    vec2 extent;
    vec4 label;
    vec4 base;
    vec4 far;
};
layout(binding = 1) uniform sampler2D cover;
layout(binding = 2) uniform sampler2D tones;

const vec3 LUMA = vec3(0.2126, 0.7152, 0.0722);
// The highest luminance behind the label, white at 90 %, for a contrast of 4.5:1. A grey of 0.4 has
// it.
const float BOUND = 0.136;
// The veil of a tile, almost black.
const vec3 NIGHT = vec3(0.045, 0.03, 0.06);

vec3 toLinear(vec3 rgb) {
    return mix(pow((rgb + 0.055) / 1.055, vec3(2.4)), rgb / 12.92,
               lessThanEqual(rgb, vec3(0.04045)));
}

vec3 toScreen(vec3 light) {
    light = clamp(light, 0.0, 1.0);
    return mix(1.055 * pow(light, vec3(1.0 / 2.4)) - 0.055, 12.92 * light,
               lessThanEqual(light, vec3(0.0031308)));
}

// Broadcast logos are often transparent.
vec3 solid(vec4 texel) {
    return texel.rgb + (1.0 - texel.a) * base.rgb;
}

// The part of the artwork that fills a box of this size, without stretching it.
vec2 crop(vec2 at, vec2 box) {
    float shape = box.x / box.y;
    return 0.5 + (at - 0.5) * vec2(min(1.0, shape / ratio), min(1.0, ratio / shape));
}

float ramp(float from, float to, float x) {
    return clamp((x - from) / (to - from), 0.0, 1.0);
}

// A dark tint with the hue of the whole artwork. Neighbouring pixels read places so far apart that
// the smallest mipmap answers, and that one is the average. The tint of a wide card gets darker with
// the artwork. In a band, only a black one stays black.
vec3 shade(vec2 at) {
    vec3 light = toLinear(solid(texture(tones, at * 4096.0)));
    float y = dot(light, LUMA);
    vec3 hue = max(vec3(0.0), mix(vec3(y), light, form > 2.5 ? 1.5 : 1.9));
    float depth = form > 2.5 ? 0.025 * smoothstep(0.0, 0.012, y) : 0.04 * (1.0 - exp(-2.75 * y));
    return max(base.rgb, toScreen(hue * depth / max(y, 0.001)));
}

float veil(float y) {
    return 0.05 * ramp(0.27, 0.41, y) + 0.23 * ramp(0.41, 0.59, y) + 0.51 * ramp(0.59, 0.99, y);
}

// How light the artwork is around a point of the card.
float glare(vec2 at) {
    return dot(solid(texture(tones, crop(at, extent))), LUMA);
}

// Dims what is too light to read a white label on it. A tile does so around its label only, and a
// band over its whole height, because its cover fades from one side to the other.
vec3 quiet(vec3 ink, vec2 at) {
    vec3 beam = toLinear(ink);
    float y = dot(beam, LUMA);
    if (y <= BOUND)
        return ink;
    bool band = form > 2.5;
    vec2 gap = max(abs(at * extent - label.xy - 0.5 * label.zw) - 0.5 * label.zw, 0.0);
    float away = band ? step(label.x, at.x * extent.x) * gap.x : length(gap);
    return mix(toScreen(beam * BOUND / y), ink, smoothstep(1.0, band ? 72.0 : 24.0, away));
}

// The artwork fills the card and darkens towards the text at the bottom. Where the artwork is
// light behind the label, the veil gets denser over the whole width.
vec3 tile(vec2 at) {
    vec2 start = label.xy / extent;
    vec2 size = label.zw / extent;
    float light = max(glare(start), max(glare(start + size * vec2(0.5, 0.0)),
                                        glare(start + size * vec2(1.0, 0.0))));
    light = mix(light, 0.04, veil(start.y));
    float dense = clamp((light - 0.38) / max(light - 0.04, 0.001), 0.0, 1.0);

    vec3 ink = solid(texture(cover, crop(0.5 + (at - 0.5) / zoom, extent)));
    return mix(NIGHT, ink, (1.0 - veil(at.y)) * (1.0 - dense * smoothstep(0.1, start.y, at.y)));
}

// The artwork stands on the right and dissolves into its own tint, where the text goes.
vec3 wide(vec2 at) {
    vec3 tint = shade(at);
    vec2 share = vec2(1.12, 1.36);
    vec3 haze = solid(texture(tones, crop((at + vec2(0.15, 0.12)) / share, extent * share)));
    haze = max(vec3(0.0), mix(vec3(dot(haze, LUMA)), haze, 1.22));
    vec3 ink = mix(tint, haze, form > 2.5 ? 0.45 : 0.69);

    float across = (at.x - 0.38) / 0.62;
    vec2 view = 0.5 + (vec2(across, at.y) - 0.5) / zoom;
    vec3 picture = solid(texture(cover, crop(view, extent * vec2(0.62, 1.0))));
    ink = mix(ink, picture, 0.27 * ramp(0.0, 0.14, across) + 0.66 * ramp(0.14, 0.4, across)
                            + 0.07 * ramp(0.4, 0.55, across));

    vec2 way = vec2(0.99, 0.139);
    float along = 0.5 + dot((at - 0.5) * extent, way) / dot(extent, way);
    return mix(ink, tint, 1.0 - 0.2 * ramp(0.01, 0.29, along) - 0.8 * ramp(0.29, 0.69, along));
}

// The whole artwork at the start of a low card, then its tint, which clears towards the end.
vec4 strip(vec2 at) {
    vec2 way = vec2(0.97, 0.242);
    float along = 0.5 + dot((at - 0.5) * extent, way) / dot(extent, way);
    vec4 near = vec4(mix(shade(at), vec3(1.0), 0.1), 1.0) * 0.87;
    vec4 ink = mix(near, vec4(far.rgb, 1.0) * far.a, along);
    vec2 square = vec2(at.x * extent.x / extent.y, at.y);
    vec4 picture = vec4(solid(texture(cover, crop(square, vec2(1.0)))), 1.0);
    float edge = (1.0 - square.x) * extent.y;
    return mix(ink, picture, clamp(0.5 + edge / max(fwidth(edge), 0.0001), 0.0, 1.0));
}

float noise(vec2 at) {
    return fract(52.9829189 * fract(dot(at, vec2(0.06711056, 0.00583715))));
}

void main() {
    vec2 at = (qt_TexCoord0 - 0.5) * extent;
    vec2 box = abs(at) - 0.5 * extent + radius;
    vec2 corner = max(box, 0.0);
    float away = length(corner) + min(max(box.x, box.y), 0.0) - radius;
    float pixel = max(fwidth(away), 0.0001);
    float inside = clamp(0.5 - away / pixel, 0.0, 1.0);

    bool low = form > 1.5 && form < 2.5;
    bool side = form > 0.5 && form < 1.5;
    vec4 ink = low ? strip(qt_TexCoord0)
             : vec4(side ? wide(qt_TexCoord0)
                         : quiet(form > 2.5 ? wide(qt_TexCoord0) : tile(qt_TexCoord0), qt_TexCoord0), 1.0);
    // Dither so that dark gradients do not band.
    ink.rgb = max(vec3(0.0), ink.rgb + (noise(gl_FragCoord.xy) - 0.5) / 255.0 * ink.a);

    // A fine line of light, brighter along the upper edge and under the pointer.
    float upper = box.y > 0.0 && at.y < 0.0 ? box.y / max(length(corner), 0.0001) : 0.0;
    float rim = clamp(0.5 + (1.0 + 0.5 * glow + away) / pixel, 0.0, 1.0);
    float shine = (low ? 0.09 + 0.07 * upper : 0.13 + 0.18 * upper) * (1.0 - glow)
                + (0.3 + 0.14 * upper) * glow;
    ink = mix(ink, vec4(1.0), rim * shine);
    color = ink * inside * qt_Opacity;
}
