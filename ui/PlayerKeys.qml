import QtQuick

// The keys that act on what plays, in the window and in the fullscreen player alike. One that stays
// down counts once.
Item {
    id: keys
    // Nothing in front of the player waits for an answer.
    required property bool free
    // The keyboard writes in a text field.
    required property bool typing
    // The player answers a key.
    signal used

    component PlayerKey: Shortcut {
        property bool offered: true
        autoRepeat: false
        enabled: keys.free && !keys.typing && offered
        onActivated: keys.used()
    }
    PlayerKey {
        sequence: "M"
        offered: n.volume.usable
        onActivated: n.volume.mute()
    }
    PlayerKey {
        sequence: "Ctrl+S"
        offered: n.canShuffle
        onActivated: n.shuffle()
    }
    PlayerKey {
        sequence: "Ctrl+R"
        offered: n.canRepeat
        onActivated: n.repeat()
    }
    // It leads to a song, so it works in a text field too, and leaves it.
    Shortcut {
        sequence: "Ctrl+J"
        autoRepeat: false
        enabled: keys.free && n.canShowPlaying
        onActivated: {
            const written = keys.typing;
            n.showPlaying();
            if (written)
                stage.forceActiveFocus();
        }
    }
}
