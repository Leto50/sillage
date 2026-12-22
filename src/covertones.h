#pragma once
#include <QColor>
#include <QImage>
#include <optional>

// The colours that stand for a cover, read from a small copy of it.
struct CoverTones {
    // The colour the cover shows most, then the next one. A cover with a single hue gives a
    // deeper shade of it instead.
    QColor primary, secondary;
    // The whole cover blended into one colour.
    QColor average;
    // How much colour there is, from 0 on a grey cover to 1.
    float presence = 0;
};

// Nothing for an empty or transparent image.
std::optional<CoverTones> coverTones(const QImage &sample);
