#include "covertones.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace {
// Hues are fractions of a turn, as in QColor. They are counted in steps of ten degrees.
constexpr float Degree = 1.0f / 360;
constexpr int Steps = 36;

struct Pixel {
    QColor color;
    float hue, weight;
};
struct Sum {
    float red = 0, green = 0, blue = 0, total = 0;
    void add(const QColor &color, float weight) {
        red += weight * color.redF();
        green += weight * color.greenF();
        blue += weight * color.blueF();
        total += weight;
    }
    QColor mean() const {
        return total > 0 ? QColor::fromRgbF(red / total, green / total, blue / total) : QColor();
    }
};

float middle(int step) {
    return (step + 0.5f) / Steps;
}

float distance(float a, float b) {
    const float gap = std::abs(a - b);
    return std::min(gap, 1 - gap);
}

// How much each hue weighs, together with its closest neighbours.
std::array<float, Steps> weigh(const std::vector<Pixel> &pixels) {
    std::array<float, Steps> own{}, around{};
    for (const auto &pixel : pixels)
        own[int(pixel.hue * Steps) % Steps] += pixel.weight;
    for (int i = 0; i < Steps; ++i)
        around[i] = own[i] + 0.5f * (own[(i + 1) % Steps] + own[(i + Steps - 1) % Steps]);
    return around;
}

// The next colour of a cover after the first one. A shade close to the first has to weigh more to
// be chosen, and an opposite colour has to be more than a detail.
std::optional<int> next(const std::array<float, Steps> &weights, int first) {
    constexpr float Same = 15 * Degree, Distinct = 50 * Degree;
    const auto apart = [&](int step) { return distance(middle(step), middle(first)); };
    const auto score = [&](int step) {
        return weights[step] / weights[first] *
               std::clamp((apart(step) - Same) / (Distinct - Same), 0.0f, 1.0f);
    };
    int best = first;
    for (int i = 0; i < Steps; ++i)
        if (score(i) > score(best))
            best = i;
    const float least = apart(best) < Distinct ? 0.03f : 0.12f;
    return score(best) >= least ? std::optional(best) : std::nullopt;
}

// The mean of the pixels around a hue, except those closer to the other one.
QColor blend(const std::vector<Pixel> &pixels, float hue, std::optional<float> other) {
    Sum sum;
    for (const auto &[color, own, weight] : pixels) {
        const float gap = distance(own, hue);
        if (gap < 25 * Degree && (!other || gap <= distance(own, *other)))
            sum.add(color, weight);
    }
    return sum.mean();
}

// A close shade on the deeper side: yellow leads to red, while green and violet lead to blue.
QColor deeper(const QColor &color) {
    constexpr float Red = 350 * Degree, Blue = 252 * Degree, Shift = 20 * Degree;
    const float hue = std::max(color.hsvHueF(), 0.0f);
    const float target = hue < 90 * Degree ? Red - 1 : hue > 302 * Degree ? Red : Blue;
    const float shade = hue + std::clamp(target - hue, -Shift, Shift);
    return QColor::fromHsvF(shade < 0 ? shade + 1 : shade, color.hsvSaturationF(), color.valueF());
}

// Close to orange.
bool warmer(const QColor &a, const QColor &b) {
    constexpr float Orange = 32 * Degree;
    return distance(a.hsvHueF(), Orange) < distance(b.hsvHueF(), Orange);
}
} // namespace

std::optional<CoverTones> coverTones(const QImage &sample) {
    std::vector<Pixel> pixels;
    pixels.reserve(size_t(sample.width()) * sample.height());
    Sum all;
    float colour = 0;
    for (int y = 0; y < sample.height(); ++y) {
        for (int x = 0; x < sample.width(); ++x) {
            const auto color = sample.pixelColor(x, y);
            // Vivid pixels count more than dull or dark ones.
            const float weight =
                color.alphaF() * std::pow(color.hsvSaturationF() * color.valueF(), 1.5f);
            pixels.push_back({color, std::max(color.hsvHueF(), 0.0f), weight});
            all.add(color, color.alphaF());
            colour += weight;
        }
    }
    if (all.total <= 0)
        return {};
    const auto average = all.mean();
    const float presence = std::min(1.0f, colour / all.total / 0.05f);
    if (presence <= 0)
        return CoverTones{average, average, average, 0};

    const auto weights = weigh(pixels);
    const int first = int(std::max_element(weights.begin(), weights.end()) - weights.begin());
    const auto second = next(weights, first);
    const auto hue = second ? std::optional(middle(*second)) : std::nullopt;
    auto primary = blend(pixels, middle(first), hue);
    auto secondary = hue ? blend(pixels, *hue, middle(first)) : QColor();
    if (!secondary.isValid())
        secondary = deeper(primary);
    // Scaling a cover changes these weights a little. Between two close ones the warm colour leads,
    // as amber leads blue without a cover, so that the two do not swap from one copy to another.
    else if (weights[*second] > 0.8f * weights[first] && warmer(secondary, primary))
        std::swap(primary, secondary);
    return CoverTones{primary, secondary, average, presence};
}
