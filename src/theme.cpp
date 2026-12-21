#include "theme.h"
#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <cmath>

namespace {
constexpr int Version = 2;
constexpr int MaxBytes = 64 * 1024;
constexpr int MaxDiagnostics = 12;

QString tr(const char *message) {
    return QCoreApplication::translate("Theme", message);
}

const QMap<QString, QStringList> choices{
    {"playerStyle", {"floating", "fixed"}}, {"playerPosition", {"bottom", "top"}},
    {"sidebarPosition", {"left", "right"}}, {"density", {"standard", "compact"}},
    {"motion", {"full", "reduced", "off"}}, {"speed", {"normal", "fast", "slow"}},
    {"progressStyle", {"bar", "waveform"}},
};
using Palette = QMap<QString, QColor>;
const Palette dark{{"background", "#000000"}, {"sidebar", "#030303"}, {"surface", "#161b22"},
                   {"hover", "#20252e"},      {"border", "#575b60"},  {"text", "#f9f8f6"},
                   {"secondary", "#bcbfc3"},  {"accent", "#fea82f"},  {"onAccent", "#000000"},
                   {"focus", "#63a6ff"}};
const Palette light{{"background", "#faf4e8"}, {"sidebar", "#e9dec9"}, {"surface", "#fffaf0"},
                    {"hover", "#ebddc2"},      {"border", "#95866d"},  {"text", "#282217"},
                    {"secondary", "#564f3c"},  {"accent", "#823b26"},  {"onAccent", "#fffaf0"},
                    {"focus", "#394e8d"}};

double luminance(QColor c) {
    const auto linear = [](double v) {
        return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
}

double contrast(QColor a, QColor b) {
    const double x = luminance(a) + 0.05, y = luminance(b) + 0.05;
    return std::max(x, y) / std::min(x, y);
}

// Include the brightest or darkest possible artwork behind page text.
bool readable(const Palette &colors, const QString &key) {
    for (const auto surface : {"background", "sidebar", "surface", "hover"})
        if (contrast(colors[key], colors[surface]) < (key == "focus" ? 3 : 4.5))
            return false;
    const QColor bg = colors["background"];
    const double extreme = luminance(colors[key]) > luminance(bg) ? 1 : 0;
    const auto mix = [extreme](double channel) { return 0.82 * channel + 0.18 * extreme; };
    const auto backdrop = QColor::fromRgbF(mix(bg.redF()), mix(bg.greenF()), mix(bg.blueF()));
    return contrast(colors[key], backdrop) >= (key == "focus" ? 3 : 4.5);
}

// The fullscreen scene is dark whatever the theme. Lighten the accent until an icon stands out
// on the brightest glass of its card, and keep it vivid so that it does not pass for white.
QColor litAccent(const QColor &accent) {
    const QColor glass(0x61, 0x61, 0x61);
    const bool hued = accent.hslSaturationF() > 0.1f;
    const float saturation = hued ? std::max(accent.hslSaturationF(), 0.85f) : 0;
    QColor lit = accent;
    for (float lightness = accent.lightnessF(); lightness < 1 && contrast(lit, glass) < 3;
         lightness += 0.02f)
        lit = QColor::fromHslF(std::max(accent.hslHueF(), 0.0f), saturation, lightness);
    return contrast(lit, glass) < 3 ? Qt::white : lit;
}

// Keep the album palette independent of the window. Bound the glass by
// the secondary label at its lowest contrast and give accent text at least
// the same contrast, retaining the chosen hue.
QVariantMap glassInk(QColor accent, bool onDark) {
    const QColor text = onDark ? QColor(Qt::white) : QColor("#111216");
    const QColor base = onDark ? Qt::black : Qt::white;
    constexpr double opacity = 0.8;
    const auto channel = [onDark](double value) {
        return value * opacity + (onDark ? 0.0 : 1.0 - opacity);
    };
    const QColor dim =
        QColor::fromRgbF(channel(text.redF()), channel(text.greenF()), channel(text.blueF()));
    const double limit = luminance(dim);
    const double bound = (limit + 0.05) * (onDark ? 1.0 / 4.5 : 4.5) - 0.05;
    const auto hue = accent.hslHueF();
    const auto saturation = accent.hslSaturationF();
    while (onDark ? luminance(accent) < limit : luminance(accent) > limit) {
        const float next = accent.lightnessF() + (onDark ? 0.02f : -0.02f);
        accent = QColor::fromHslF(hue, saturation, std::clamp(next, 0.0f, 1.0f));
    }
    QColor secondary = text;
    secondary.setAlphaF(opacity);
    return {{"text", text},
            {"dim", secondary},
            {"background", base},
            {"mark", accent},
            {"pageLuminance", onDark ? -bound : bound}};
}

QJsonObject load(const QString &path, Theme::Result &result) {
    QFileInfo info(path);
    if (!info.exists() && !info.isSymLink())
        return {};
    QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly)) {
        result.diagnostics << (info.isFile()
                                   ? tr("Cannot read the file (%1).").arg(file.errorString())
                                   : tr("Expected a regular file."));
        return {};
    }
    const auto data = file.read(MaxBytes + 1);
    if (file.error() != QFileDevice::NoError) {
        result.diagnostics << tr("Cannot read the file (%1).").arg(file.errorString());
        return {};
    }
    if (data.size() > MaxBytes) {
        result.diagnostics << tr("File exceeds 64 KiB.");
        return {};
    }

    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        result.diagnostics
            << tr("Invalid JSON near byte %1 (%2).").arg(error.offset).arg(error.errorString());
        return {};
    }
    if (!doc.isObject()) {
        result.diagnostics << tr("Expected a JSON object.");
        return {};
    }
    const auto overrides = doc.object();
    if (overrides.contains("version") && overrides.value("version").toDouble() != Version &&
        overrides.value("version").toDouble() != 1) {
        result.diagnostics << tr("Unsupported theme version. Use \"version\": %1.").arg(Version);
        return {};
    }

    return overrides;
}

bool usableFont(const QString &name) {
    if (name.isEmpty() || name.size() > 80 || !QFontDatabase::families().contains(name))
        return false;
    QFont font(name);
    font.setPixelSize(14);
    QFontMetrics metrics(font);
    return metrics.height() <= 23 && metrics.horizontalAdvance("Settings") <= 110 &&
           metrics.inFont('A') && metrics.inFont('0');
}
} // namespace

bool Theme::prefersLightText(const QImage &sample) {
    // Each swatch votes for the higher contrast. A small highlight should
    // not turn a predominantly dark cover into a light page.
    qint64 votes = 0;
    for (int y = 0; y < sample.height(); ++y)
        for (int x = 0; x < sample.width(); ++x) {
            const QColor pixel = sample.pixelColor(x, y);
            const double level = luminance(pixel) + 0.05;
            votes += 1.05 / level > level / 0.05 ? pixel.alpha() : -pixel.alpha();
        }
    return votes > 0;
}

Theme::Result Theme::read(const QString &path, const QVariantMap &preferences) {
    Result result;
    auto &values = result.values;
    auto mode = preferences.value("mode").toString();
    if (mode != "dark" && mode != "light" && mode != "custom")
        mode = QFileInfo::exists(path) ? "custom" : "dark";
    values["mode"] = mode;
    const auto file = mode == "custom" ? load(path, result) : QJsonObject{};
    const auto oldBackground = QColor::fromString(file.value("background").toString());
    const bool legacyLight = file.value("version").toInt(1) == 1 && !file.contains("base") &&
                             oldBackground.isValid() && oldBackground.alpha() == 255 &&
                             luminance(oldBackground) > 0.5;
    const auto &base =
        mode == "light" || file.value("base") == "light" || legacyLight ? light : dark;
    Palette colors = base;
    for (auto it = choices.cbegin(); it != choices.cend(); ++it)
        values[it.key()] = it->first();
    values["showBackdrop"] = true;
    values["blur"] = true;
    values["font"] = usableFont("Noto Sans")
                         ? "Noto Sans"
                         : QFontDatabase::systemFont(QFontDatabase::GeneralFont).family();
    const auto warn =
        [&](const QString &key) {
            if (result.diagnostics.size() < MaxDiagnostics)
                result.diagnostics
                    << tr("Ignored unsupported or unsafe value for “%1”.").arg(key.left(80));
            else if (result.diagnostics.size() == MaxDiagnostics)
                result.diagnostics << tr("Additional invalid values omitted.");
        };
    const auto apply = [&](const QJsonObject &input, bool external) {
        for (auto it = input.begin(); it != input.end(); ++it) {
            const auto key = it.key();
            const auto value = it.value();
            const auto name = value.toString();
            if (external &&
                (key == "version" || (key == "base" && (name == "dark" || name == "light"))))
                continue;
            if (!external && key == "mode")
                continue;
            if (colors.contains(key)) {
                QColor color = QColor::fromString(name);
                if (!color.isValid() || color.alpha() != 255) {
                    warn(key);
                    continue;
                }
                colors[key] = color;
            } else if (choices.value(key).contains(name) ||
                       ((key == "blur" || key == "showBackdrop") && value.isBool()) ||
                       (key == "font" && usableFont(name))) {
                values[key] = value.toVariant();
            } else {
                warn(key);
            }
        }
    };
    apply(file, true);
    apply(QJsonObject::fromVariantMap(preferences), false);
    // Reject incompatible surfaces together, then repair individual foregrounds.
    if (!readable(colors, "text")) {
        warn("text/background");
        colors["text"] = base["text"];
        if (!readable(colors, "text"))
            for (const auto key : {"background", "sidebar", "surface", "hover"})
                colors[key] = base[key];
    }
    for (const auto key : {"secondary", "accent", "focus"}) {
        if (!readable(colors, key)) {
            warn(key);
            colors[key] = base[key];
            if (!readable(colors, key))
                colors[key] = colors["text"];
        }
    }
    if (contrast(colors["accent"], colors["onAccent"]) < 4.5)
        colors["onAccent"] = luminance(colors["accent"]) > 0.179 ? Qt::black : Qt::white;
    if (contrast(colors["border"], colors["surface"]) < 1.5) {
        warn("border");
        colors["border"] = colors["secondary"];
    }
    for (auto it = colors.cbegin(); it != colors.cend(); ++it)
        values[it.key()] = it.value();
    // A positive bound is the minimum luminance behind dark ink. A negative
    // bound is the negated maximum behind light ink.
    const double bg = luminance(colors["background"]);
    const bool lightPage = bg > luminance(colors["text"]);
    double bound = lightPage ? 0.0 : 1.0;
    for (const auto key : {"text", "secondary", "accent", "focus"}) {
        const double ink = luminance(colors[key]) + 0.05;
        const double ratio = key == QStringLiteral("focus") ? 3.0 : 4.5;
        bound = lightPage ? std::max(bound, ink * ratio - 0.05)
                          : std::min(bound, ink / ratio - 0.05);
    }
    values["pageLuminance"] = lightPage ? bound : -bound;
    values["litAccent"] = litAccent(colors["accent"]);
    values["darkGlass"] = glassInk(colors["accent"], true);
    values["lightGlass"] = glassInk(colors["accent"], false);
    return result;
}
