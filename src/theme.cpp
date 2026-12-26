#include "theme.h"
#include "covertones.h"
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
    {"playerStyle", {"floating", "fixed"}},     {"playerPosition", {"bottom", "top"}},
    {"density", {"standard", "compact"}},       {"motion", {"full", "reduced", "off"}},
    {"speed", {"normal", "fast", "slow"}},      {"progressStyle", {"bar", "waveform"}},
    {"columnStyle", {"satin", "solid", "duo"}}, {"glassMode", {"fixed", "random", "animated"}},
    {"columnTint", {"playback", "theme"}},
};
// The seed is a position in the two-minute fullscreen cycle, in milliseconds.
const QMap<QString, int> limits{
    {"glassSeed", 119999}, {"tintStrength", 100}, {"reflectionStrength", 100}};
using Palette = QMap<QString, QColor>;
const Palette dark{{"background", "#000000"}, {"sidebar", "#030303"},   {"surface", "#161b22"},
                   {"hover", "#20252e"},      {"border", "#575b60"},    {"text", "#f9f8f6"},
                   {"secondary", "#bcbfc3"},  {"accent", "#fea82f"},    {"onAccent", "#000000"},
                   {"focus", "#63a6ff"},      {"reflection", "#2f85fe"}};
const Palette light{{"background", "#fefdfb"}, {"sidebar", "#fcfaf8"},   {"surface", "#fefdfb"},
                    {"hover", "#dde2e9"},      {"border", "#958b7e"},    {"text", "#080602"},
                    {"secondary", "#3d3f43"},  {"accent", "#823b26"},    {"onAccent", "#fefdfb"},
                    {"focus", "#394e8d"},      {"reflection", "#2f85fe"}};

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

QColor mix(QColor a, QColor b, float weight) {
    return QColor::fromRgbF(std::lerp(a.redF(), b.redF(), weight),
                            std::lerp(a.greenF(), b.greenF(), weight),
                            std::lerp(a.blueF(), b.blueF(), weight));
}

// Yellow turns olive once it is dimmed. Bring it to amber, and leave orange and green alone.
float dimmable(float hue) {
    constexpr float Orange = 36 / 360.f, Yellow = 60 / 360.f, Lime = 90 / 360.f, Amber = 40 / 360.f;
    if (hue <= Orange || hue >= Lime)
        return hue;
    return hue < Yellow ? std::lerp(Orange, Amber, (hue - Orange) / (Yellow - Orange))
                        : std::lerp(Amber, Lime, (hue - Yellow) / (Lime - Yellow));
}

// A colour of the cover as light behind the glass, at full strength. A grey cover stays grey and
// never clouds a dark column.
QColor glow(const QColor &tone, const CoverTones &cover, bool pale) {
    const auto light = [](const QColor &color, float hue, float saturation, float value) {
        return QColor::fromHsvF(std::max(hue, 0.0f), std::max(color.hsvSaturationF(), saturation),
                                value);
    };
    const float hue = std::max(tone.hsvHueF(), 0.0f);
    const auto &grey = cover.average;
    const auto lit = mix(light(grey, grey.hsvHueF(), 0, pale ? 1 : grey.valueF()),
                         light(tone, pale ? hue : dimmable(hue), 0.62f, 1), cover.presence);
    // At the same strength, cyan or white would show more than violet.
    const double excess = luminance(lit) / 0.5;
    return pale || excess <= 1 ? lit : mix(Qt::black, lit, float(std::pow(excess, -1 / 2.2)));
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

// Ink over a picture whatever the theme, as on a station card. The bound comes from the secondary
// label at its lowest contrast. Accent text gets at least the same contrast and keeps its hue.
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

// The grey of this luminance.
QColor grey(double light) {
    const double channel =
        light <= 0.0031308 ? 12.92 * light : 1.055 * std::pow(light, 1 / 2.4) - 0.055;
    return QColor::fromRgbF(float(channel), float(channel), float(channel));
}

// Behind the songs that the user picked, at rest and under the pointer: this colour, as strong as
// the text over it allows on the hardest page.
QVariantMap pickedFill(const QColor &colour, const QColor &text, const QColor &page) {
    const bool onDark = luminance(page) < luminance(text);
    const auto fill = [&](float strength, double ratio) {
        while (strength > 0.02f && contrast(text, mix(page, colour, strength)) < ratio)
            strength -= 0.01f;
        QColor result = colour;
        result.setAlphaF(strength);
        return result;
    };
    return {{"picked", fill(onDark ? 0.24f : 0.34f, 4.8)},
            {"pickedHot", fill(onDark ? 0.32f : 0.46f, 4.5)}};
}

// A page tinted by a cover keeps the theme's side: white ink on a dark page, black ink on a pale
// one. page.frag holds any cover within the extremes below, so the inks do not depend on it. The
// accent keeps its hue and moves until it stands out on the hardest cover. As a fill, it shines.
QVariantMap pageInk(QColor accent, const QColor &shine, bool onDark) {
    const QColor text(onDark ? "#ffffff" : "#080602"), dim(onDark ? "#e8eaf0" : "#25272d");
    const QColor base(onDark ? "#000000" : "#fefdfb");
    // The page behind a white cover, or behind a black one.
    const QColor extreme = onDark ? QColor(91, 91, 91) : QColor(153, 152, 151);
    const double ratio = onDark ? 5.2 : 4.7;
    const float hue = std::max(accent.hslHueF(), 0.0f), saturation = accent.hslSaturationF();
    for (float lightness = accent.lightnessF();
         contrast(accent, extreme) < ratio && lightness > 0 && lightness < 1;
         accent = QColor::fromHslF(hue, saturation, lightness))
        lightness = std::clamp(lightness + (onDark ? 0.01f : -0.01f), 0.0f, 1.0f);
    QVariantMap ink{{"text", text},
                    {"dim", dim},
                    {"background", base},
                    {"mark", accent},
                    // Glass on a dark page keeps the tones it has over any picture, see glassInk().
                    {"pageLuminance", onDark ? -0.096 : luminance(extreme)}};
    ink.insert(pickedFill(shine, text, extreme));
    return ink;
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

// Three stops for each column, from top to bottom, and the window around the page, into which they
// fade. Light falls from above. The two columns take the same two hues in opposite order. So does
// the light of a fixed player, from one end to the other.
QVariantMap Theme::columnColors(const QVariantMap &theme, const QImage &sample) {
    const auto column = [](const QColor &top, const QColor &middle, const QColor &bottom,
                           double waist) {
        return QVariantMap{{"top", top}, {"middle", middle}, {"bottom", bottom}, {"waist", waist}};
    };
    const QColor rail = theme["sidebar"].value<QColor>();
    if (theme["columnStyle"] == "solid") {
        const auto flat = column(rail, rail, rail, 0.5);
        const QColor none(Qt::transparent);
        return {{"window", rail},
                {"navigation", flat},
                {"panel", flat},
                {"player", QVariantMap{{"left", none}, {"right", none}}}};
    }

    const bool duo = theme["columnStyle"] == "duo";
    const auto cover = theme["showBackdrop"].toBool() && theme["columnTint"] == "playback"
                           ? coverTones(sample)
                           : std::nullopt;
    const float strength = theme["tintStrength"].toInt() / 100.f;
    const double bound = theme["pageLuminance"].toDouble();
    const bool pale = bound > 0;
    const QColor neutral = theme[pale ? "hover" : "surface"].value<QColor>();
    // The two colours of the cover take the place of the two colours of the theme, at the same
    // strength.
    const auto hue = [&](const char *key, QColor CoverTones::*tone) {
        const auto chosen = theme[key].value<QColor>();
        if (!cover)
            return chosen;
        const auto light = glow(*cover.*tone, *cover, pale);
        return duo ? mix(chosen, light, 0.32f) : light;
    };
    const QColor primary = hue("glassAccent", &CoverTones::primary);
    const QColor secondary = hue("reflection", &CoverTones::secondary);
    // How much of a tint this base takes. Respect the same text and focus limits as the central
    // pane, even with a white cover or a custom reflection at full strength.
    const auto share = [&](const QColor &base, const QColor &tint, float amount) {
        float weight = amount * strength;
        const auto beyond = [&] {
            const double light = luminance(mix(base, tint, weight));
            return pale ? light < bound : light > -bound;
        };
        while (weight > 0 && beyond())
            weight = std::max(0.f, weight - 0.01f);
        return weight;
    };
    // Tint a base that takes a part of the neutral surface.
    const auto lit = [&](float part, const QColor &tint, float amount) {
        const auto base = mix(rail, neutral, part);
        return mix(base, tint, share(base, tint, amount));
    };
    const auto window = mix(rail, neutral, 0.58f);
    const auto navigation = column(lit(pale ? 0.3f : 1, primary, duo ? 0.5f : 0.11f),
                                   mix(rail, neutral, pale ? 0.05f : 0.21f),
                                   lit(pale ? 0.55f : 0, secondary, duo ? 0.3f : 0.05f), 0.61);
    const auto panel = column(lit(pale ? 0.35f : 1, secondary, duo ? 0.42f : 0.09f),
                              mix(rail, neutral, pale ? 0.25f : 0.7f),
                              lit(pale ? 0 : 0.25f, primary, duo ? 0.4f : 0.07f), 0.5);
    // A fixed player lies over the end of both columns and over the window between them. Its light
    // suits the three of them.
    const auto *end = theme["playerPosition"] == "top" ? "top" : "bottom";
    const auto glowing = [&](QColor tint, float amount) {
        float weight = 1;
        for (const auto &ground :
             {window, navigation[end].value<QColor>(), panel[end].value<QColor>()})
            weight = std::min(weight, share(ground, tint, amount));
        tint.setAlphaF(weight);
        return tint;
    };
    // The cover of the song stands on the left. Its light loses strength on the way to the right.
    return {{"window", window},
            {"navigation", navigation},
            {"panel", panel},
            {"player",
             QVariantMap{{"left", glowing(primary, 0.3f)}, {"right", glowing(secondary, 0.18f)}}}};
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
    values["glassSeed"] = 0;
    values["tintStrength"] = 65;
    values["reflectionStrength"] = 8;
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
            // It put navigation on the right, also in both example themes.
            if (key == "sidebarPosition")
                continue;
            if (colors.contains(key)) {
                QColor color = QColor::fromString(name);
                if (!color.isValid() || color.alpha() != 255) {
                    warn(key);
                    continue;
                }
                colors[key] = color;
            } else if (limits.contains(key) && value.toInt(-1) >= 0 &&
                       value.toInt() <= limits[key]) {
                values[key] = value.toInt();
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
    // Only a fixed player can be at the top.
    if (values["playerStyle"] == "floating")
        values["playerPosition"] = "bottom";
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
    // Both palettes use amber for light on glass. The light theme needs a
    // deeper ink for accent text. A chosen accent also colours the glass.
    const auto glassAccent = colors["accent"] == base["accent"] ? dark["accent"] : colors["accent"];
    values["glassAccent"] = glassAccent;
    values["glassInk"] = QColor(luminance(glassAccent) > 0.179 ? Qt::black : Qt::white);
    // A positive bound is the minimum luminance behind dark ink. A negative
    // bound is the negated maximum behind light ink.
    const double bg = luminance(colors["background"]);
    const bool lightPage = bg > luminance(colors["text"]);
    double bound = lightPage ? 0.0 : 1.0;
    for (const auto key : {"text", "secondary", "accent", "focus"}) {
        const double ink = luminance(colors[key]) + 0.05;
        const double ratio = key == QStringLiteral("focus") ? 3.0 : 4.5;
        bound =
            lightPage ? std::max(bound, ink * ratio - 0.05) : std::min(bound, ink / ratio - 0.05);
    }
    values["pageLuminance"] = lightPage ? bound : -bound;
    values["litAccent"] = litAccent(colors["accent"]);
    const QColor shine = lightPage ? glassAccent : litAccent(colors["accent"]);
    values.insert(pickedFill(shine, colors["text"], grey(bound)));
    values["pageInk"] = pageInk(colors["accent"], shine, !lightPage);
    values["darkGlass"] = glassInk(colors["accent"], true);
    values["lightGlass"] = glassInk(colors["accent"], false);
    return result;
}
