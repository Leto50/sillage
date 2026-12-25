#pragma once
#include <QColor>
#include <QImage>
#include <QRectF>
#include <QStringList>
#include <QUrl>
#include <QtMath>
#include <algorithm>
#include <functional>

// Whether a text stays readable on any artwork, on the cards and the glass that let it through.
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

// The lowest contrast of a text with what lies behind it, in a picture of the window without the
// text. The ink may be translucent.
inline double lowest(const QImage &image, const QRectF &area, const QColor &text) {
    double worst = 21;
    const qreal scale = image.devicePixelRatio();
    const auto ink = [&](double over, double below) {
        return below + (over - below) * text.alphaF();
    };
    for (int y = qFloor(area.top() * scale); y < area.bottom() * scale; ++y)
        for (int x = qFloor(area.left() * scale); x < area.right() * scale; ++x) {
            const auto c = image.pixelColor(x, y);
            const double front =
                luminance(ink(text.redF(), c.redF()), ink(text.greenF(), c.greenF()),
                          ink(text.blueF(), c.blueF())) +
                0.05;
            const double back = luminance(c.redF(), c.greenF(), c.blueF()) + 0.05;
            worst = std::min(worst, std::max(front, back) / std::min(front, back));
        }
    return worst;
}

// The same for a white text of this opacity.
inline double lowest(const QImage &image, const QRectF &area, double opacity) {
    return lowest(image, area, QColor::fromRgbF(1, 1, 1, float(opacity)));
}

} // namespace contrast
