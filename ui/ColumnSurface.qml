import QtQuick

// The light behind the navigation or the open panel.
Rectangle {
    id: column
    // Three colours from top to bottom, and the height of the middle one.
    required property var tones
    property color upper: tones.top
    property color lower: tones.bottom
    component Drift: ColorAnimation { duration: T.slow || T.fast }
    Behavior on upper {
        enabled: T.fast > 0 && !systemApp.updatingTheme
        Drift {}
    }
    Behavior on lower {
        enabled: T.fast > 0 && !systemApp.updatingTheme
        Drift {}
    }
    color: tones.middle
    gradient: T.solidColumns ? null : satin
    Gradient {
        id: satin
        GradientStop { position: 0; color: column.upper }
        GradientStop { position: column.tones.waist; color: column.tones.middle }
        GradientStop { position: 1; color: column.lower }
    }

    // The colour at a given height.
    function toneAt(level) {
        const at = level / Math.max(1, height), waist = tones.waist;
        const share = at < waist ? at / waist : (1 - at) / (1 - waist);
        return Qt.tint(at < waist ? upper : lower,
                       Qt.alpha(tones.middle, Math.max(0, Math.min(1, share))));
    }
}
