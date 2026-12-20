import QtQuick
import QtQuick.Effects

MultiEffect {
    source: artwork
    autoPaddingEnabled: false
    blurEnabled: true
    blurMax: 32
    blur: 1
    saturation: 0.45
}
