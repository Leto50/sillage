#include "theme.h"
#include <QColor>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <cmath>

namespace {
constexpr int Version = 1;
constexpr int MaxBytes = 64 * 1024;
constexpr int MaxDiagnostics = 12;

enum class Type { Color, Font, Integer, Real, Boolean, Choice };

struct Token {
    Type type;
    QVariant fallback;
    double min = 0, max = 0;
    QStringList choices = {};
};

// The defaults are also the fallback for individual invalid overrides.
const QMap<QString, Token> Tokens{
    {"background", {Type::Color, "#000000"}},
    {"sidebar", {Type::Color, "#030303"}},
    {"surface", {Type::Color, "#fa161b22"}},
    {"hover", {Type::Color, "#161b22"}},
    {"border", {Type::Color, "#29251f"}},
    {"text", {Type::Color, "#f9f8f6"}},
    {"secondary", {Type::Color, "#bcbfc3"}},
    {"accent", {Type::Color, "#fea82f"}},
    {"onAccent", {Type::Color, "#000000"}},
    {"focus", {Type::Color, "#2f85fe"}},
    {"shade", {Type::Color, "#55000000"}},
    {"topShade", {Type::Color, "#88000000"}},
    {"artShade", {Type::Color, "#20000000"}},
    {"artOpacity", {Type::Real, 0.78, 0, 1}},
    {"artFade", {Type::Real, 0.59, 0.05, 1}},
    {"showBackdrop", {Type::Boolean, true}},
    {"font", {Type::Font, "Noto Sans"}},
    {"size", {Type::Integer, 14, 11, 18}},
    {"smallOffset", {Type::Integer, 2, 1, 3}},
    {"headingOffset", {Type::Integer, 8, 4, 12}},
    {"titleOffset", {Type::Integer, 24, 12, 32}},
    {"spacing", {Type::Integer, 9, 5, 12}},
    {"compactSpacing", {Type::Integer, 6, 4, 8}},
    {"radius", {Type::Integer, 10, 0, 24}},
    {"rowHeight", {Type::Integer, 39, 36, 46}},
    {"compactRowHeight", {Type::Integer, 33, 30, 38}},
    {"trackExtraHeight", {Type::Integer, 16, 10, 22}},
    {"iconSize", {Type::Integer, 18, 14, 22}},
    {"borderWidth", {Type::Integer, 1, 1, 3}},
    {"sliderThickness", {Type::Integer, 4, 2, 8}},
    {"sidebarWidth", {Type::Integer, 214, 185, 260}},
    {"sidebarPosition", {Type::Choice, "left", 0, 0, {"left", "right"}}},
    {"showSidebar", {Type::Boolean, true}},
    {"playerHeight", {Type::Integer, 94, 86, 126}},
    {"playerPosition", {Type::Choice, "bottom", 0, 0, {"bottom", "top"}}},
    {"showPlayer", {Type::Boolean, true}},
    {"showVolume", {Type::Boolean, true}},
    {"panelWidth", {Type::Integer, 310, 260, 340}},
    {"panelBreakpoint", {Type::Integer, 1120, 1100, 1500}},
    {"gridCellWidth", {Type::Integer, 174, 135, 250}},
    {"railCellWidth", {Type::Integer, 154, 120, 230}},
    {"featureCoverSize", {Type::Integer, 265, 160, 320}},
    {"duration", {Type::Integer, 155, 0, 500}},
    {"slowFactor", {Type::Real, 1.6, 1, 2}},
    {"easing", {Type::Choice, "outCubic", 0, 0, {"outCubic", "inOutQuad", "linear"}}},
    {"pageSlide", {Type::Boolean, true}},
    {"pressScale", {Type::Real, 0.94, 0.85, 1}},
    {"coverScale", {Type::Real, 0.98, 0.85, 1}},
    {"disabledOpacity", {Type::Real, 0.45, 0.3, 0.8}},
    {"tooltipDelay", {Type::Integer, 550, 0, 1500}},
};

QString tr(const char *message) {
    return QCoreApplication::translate("Theme", message);
}

QString expected(const Token &token) {
    switch (token.type) {
    case Type::Color:
        return tr("une couleur Qt (par exemple #fea82f ou #80fea82f)");
    case Type::Font:
        return tr("un nom de police de 1 à 80 caractères, sans caractères de contrôle");
    case Type::Integer:
        return tr("un entier de %1 à %2").arg(token.min).arg(token.max);
    case Type::Real:
        return tr("un nombre de %1 à %2").arg(token.min).arg(token.max);
    case Type::Boolean:
        return tr("true ou false");
    case Type::Choice:
        return token.choices.join(" / ");
    }
    return {};
}

QVariant parse(const Token &token, const QJsonValue &value) {
    switch (token.type) {
    case Type::Color: {
        const auto color = QColor::fromString(value.toString());
        return color.isValid() ? QVariant(color) : QVariant{};
    }
    case Type::Font: {
        const auto font = value.toString().trimmed();
        if (font.isEmpty() || font.size() > 80)
            return {};
        for (const auto character : font) {
            if (character.category() == QChar::Other_Control)
                return {};
        }
        return font;
    }
    case Type::Integer:
    case Type::Real: {
        const auto number = value.toDouble();
        if (!value.isDouble() || number < token.min || number > token.max)
            return {};
        if (token.type == Type::Real)
            return number;
        if (std::trunc(number) == number)
            return static_cast<int>(number);
        return {};
    }
    case Type::Boolean:
        return value.isBool() ? QVariant(value.toBool()) : QVariant{};
    case Type::Choice:
        return token.choices.contains(value.toString()) ? QVariant(value.toString()) : QVariant{};
    }
    return {};
}
} // namespace

Theme::Result Theme::read(const QString &path) {
    Result result;
    for (auto it = Tokens.cbegin(); it != Tokens.cend(); ++it) {
        result.values.insert(it.key(), it->type == Type::Color
                                           ? QVariant(QColor::fromString(it->fallback.toString()))
                                           : it->fallback);
    }

    QFileInfo info(path);
    if (!info.exists() && !info.isSymLink())
        return result;
    QFile file(path);
    if (!info.isFile() || !file.open(QIODevice::ReadOnly)) {
        result.diagnostics
            << (info.isFile() ? tr("Impossible de lire le fichier (%1).").arg(file.errorString())
                              : tr("Le chemin doit désigner un fichier ordinaire."));
        return result;
    }
    const auto data = file.read(MaxBytes + 1);
    if (file.error() != QFileDevice::NoError) {
        result.diagnostics << tr("Impossible de lire le fichier (%1).").arg(file.errorString());
        return result;
    }
    if (data.size() > MaxBytes) {
        result.diagnostics << tr("Le fichier dépasse la limite de 64 Kio.");
        return result;
    }

    QJsonParseError error;
    const auto doc = QJsonDocument::fromJson(data, &error);
    if (error.error != QJsonParseError::NoError) {
        result.diagnostics << tr("JSON invalide près de l’octet %1 (%2).")
                                  .arg(error.offset)
                                  .arg(error.errorString());
        return result;
    }
    if (!doc.isObject()) {
        result.diagnostics << tr("Le fichier doit contenir un objet JSON avec des clés de thème.");
        return result;
    }
    const auto overrides = doc.object();
    if (overrides.contains("version") && overrides.value("version").toDouble() != Version) {
        result.diagnostics
            << tr("Version de thème incompatible. Utilisez \"version\": %1.").arg(Version);
        return result;
    }

    int suppressed = 0;
    for (auto it = overrides.begin(); it != overrides.end(); ++it) {
        if (it.key() == "version")
            continue;
        const auto token = Tokens.constFind(it.key());
        if (token != Tokens.cend()) {
            const auto value = parse(*token, it.value());
            if (value.isValid()) {
                result.values.insert(it.key(), value);
                continue;
            }
        }
        if (result.diagnostics.size() == MaxDiagnostics) {
            ++suppressed;
        } else if (token == Tokens.cend()) {
            result.diagnostics
                << tr("Clé inconnue « %1 ». Vérifiez son nom dans le guide des thèmes.")
                       .arg(it.key().left(80));
        } else {
            result.diagnostics << tr("« %1 » attend %2. La valeur par défaut est utilisée.")
                                      .arg(it.key(), expected(*token));
        }
    }
    if (suppressed)
        result.diagnostics << tr("Autres clés invalides : %1.").arg(suppressed);
    return result;
}
