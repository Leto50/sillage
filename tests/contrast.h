#pragma once
#include <QColor>
#include <QImage>
#include <QRectF>
#include <QStringList>
#include <QUrl>
#include <QtMath>
#include <algorithm>
#include <functional>

// Whether a white text stays readable on any artwork, for the cards that write on a tint of it.
namespace contrast {

// Artwork that is hard to write on, saved in a folder. The list is empty when that fails.
inline QStringList difficultCovers(const QString &folder) {
    const QList<std::pair<QString, std::function<QColor(int, int)>>> pictures{
        {"white", [](int, int) { return QColor(Qt::white); }},
        {"yellow", [](int, int) { return QColor(Qt::yellow); }},
        {"checks",
         [](int x, int y) { return QColor((x / 12 + y / 12) % 2 ? Qt::white : Qt::black); }},
        {"clear", [](int, int) { return QColor(Qt::transparent); }}};
    QStringList covers;
    for (const auto &[name, colour] : pictures) {
        QImage image(256, 256, QImage::Format_ARGB32);
        for (int y = 0; y < image.height(); ++y)
            for (int x = 0; x < image.width(); ++x)
                image.setPixelColor(x, y, colour(x, y));
        const auto path = folder + "/" + name + ".png";
        if (!image.save(path))
            return {};
        covers << QUrl::fromLocalFile(path).toString();
    }
    return covers << "qrc:/assets/art/2.jpg" << "qrc:/assets/art/8.jpg";
}

inline double luminance(double red, double green, double blue) {
    const auto channel = [](double value) {
        return value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(red) + 0.7152 * channel(green) + 0.0722 * channel(blue);
}

// The lowest contrast of a white text of this opacity with what lies behind it, in a picture of the
// window without the text.
inline double lowest(const QImage &image, const QRectF &area, double opacity) {
    double worst = 21;
    const qreal scale = image.devicePixelRatio();
    const auto ink = [&](double value) { return value + (1 - value) * opacity; };
    for (int y = qFloor(area.top() * scale); y < area.bottom() * scale; ++y)
        for (int x = qFloor(area.left() * scale); x < area.right() * scale; ++x) {
            const auto c = image.pixelColor(x, y);
            const double text = luminance(ink(c.redF()), ink(c.greenF()), ink(c.blueF()));
            worst = std::min(worst,
                             (text + 0.05) / (luminance(c.redF(), c.greenF(), c.blueF()) + 0.05));
        }
    return worst;
}

} // namespace contrast
