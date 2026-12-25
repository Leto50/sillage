import QtQuick

Item {
    id: pane
    objectName: "pageGlass"
    // The cover of the page itself.
    required property string art
    // The page has one, which may not be known yet.
    property bool awaiting: false
    // The cover of the song in the player. It colours every page that has no cover of its own.
    property string playing: ""
    required property real radius
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Null && GraphicsInfo.api !== GraphicsInfo.Unknown
        && !plain.failed && !first.failed && !second.failed
    readonly property color primary: T.glassAccent
    // The page has the colours of a cover, and its inks with them. It keeps both while it waits
    // for those of the next page.
    property bool hasPalette: false
    readonly property bool ready: accelerated && hasPalette
    readonly property QtObject colors: ready ? T.tinted : T

    // A seed selects one instant of the fullscreen cycle. Random draws once
    // per window and stays still across navigation, resizing and track changes.
    readonly property int cycle: 120000
    property int randomSeed: Math.floor(Math.random() * cycle)
    property int previewSeed: -1
    property int elapsed: 0
    readonly property bool animated: T.theme.glassMode === "animated"
    onAnimatedChanged: if (!animated) elapsed = 0
    readonly property int seed: T.theme.glassMode === "random" ? randomSeed
        : animated ? (T.theme.glassSeed + elapsed) % cycle
        : previewSeed >= 0 ? previewSeed : T.theme.glassSeed
    readonly property bool moving: animated && T.fullMotion && T.tintStrength > 0
        && accelerated && visible && !!Window.window?.visible && Window.window.visibility !== Window.Minimized
    // The slow drift needs at most 30 updates per second, even on high-refresh displays.
    Timer {
        property double last: 0
        interval: 34
        repeat: true
        running: pane.moving
        onRunningChanged: last = Date.now()
        onTriggered: {
            const now = Date.now();
            pane.elapsed = (pane.elapsed + Math.max(0, Math.min(100, now - last))) % pane.cycle;
            last = now;
        }
    }

    function shuffle() {
        // Avoid drawing two almost identical frames in succession.
        randomSeed = (seed + 5000 + Math.floor(Math.random() * (cycle - 10000))) % cycle;
    }
    function keep() {
        systemApp.setPreference("glassSeed", seed);
        systemApp.setPreference("glassMode", "fixed");
    }

    // Only the most recent cover can fade in. The previous one stays under it until then, so that the
    // bare theme does not flash between two covers.
    property Backdrop front: first
    readonly property Backdrop back: front === first ? second : first
    readonly property bool allowed: T.theme.showBackdrop
    readonly property bool arrived: own.status === Image.Ready
    readonly property bool expected: awaiting && !arrived && own.status !== Image.Error
    // One song is gone, and the next one may come in a moment.
    property bool between: false
    function change() {
        // The colours stay for a moment rather than change twice in a row.
        if (allowed && !arrived && patience.running && (expected || between))
            return;
        const wanted = !allowed ? "" : arrived ? art : playing;
        if (front.art !== wanted) {
            if (front.opacity >= 0.5) {
                front.settle();
                front = back;
            }
            front.load(wanted);
            if (wanted && !front.hasPalette)
                limit.restart();
        }
        if (!wanted)
            fall();
    }
    function fall() {
        hasPalette = false;
        back.retire();
    }
    function wait() {
        if (expected)
            patience.restart();
        Qt.callLater(change);
    }
    onArtChanged: wait()
    onArrivedChanged: wait()
    onExpectedChanged: wait()
    onAllowedChanged: wait()
    onPlayingChanged: {
        between = !playing;
        if (between)
            patience.restart();
        Qt.callLater(change);
    }
    Component.onCompleted: change()
    // Without its own cover by then, the page takes the colours of what plays.
    Timer {
        id: patience
        objectName: "coverPatience"
        interval: 400
        onTriggered: {
            pane.between = false;
            pane.change();
        }
    }
    // The colours of another song leave after this, even when no cover has come. A late one still
    // fades in.
    Timer {
        id: limit
        objectName: "coverLimit"
        interval: 3000
        onTriggered: if (pane.front.art && !pane.front.hasPalette) pane.fall()
    }
    // A backdrop takes the cover of the page once it is here. Qt shares the picture between the two.
    Image {
        id: own
        visible: false
        asynchronous: true
        sourceSize: Qt.size(128, 128)
        source: pane.allowed && pane.art ? player.artwork(pane.art, 128) : ""
    }

    Rectangle {
        anchors.fill: parent
        visible: !pane.accelerated
        radius: pane.radius
        gradient: Gradient {
            GradientStop { position: 0; color: Qt.tint(T.bg, Qt.alpha(pane.primary, 0.18 * T.tintStrength)) }
            GradientStop { position: 0.5 + 0.23 * Math.cos(2 * Math.PI * pane.seed / pane.cycle); color: T.bg }
            GradientStop { position: 1; color: Qt.tint(T.bg, Qt.alpha(T.reflection, 0.18 * T.reflectionStrength * T.tintStrength)) }
        }
    }
    Backdrop {
        id: plain
        opacity: first.opacity < 1 && second.opacity < 1 ? 1 : 0
    }
    Backdrop { id: first }
    Backdrop { id: second }

    // The colours of one cover behind the glass, or those of the theme without a cover.
    component Backdrop: Item {
        id: sheet
        property string art: ""
        readonly property bool hasPalette: picture.status === Image.Ready
        readonly property bool tinted: pane.accelerated && hasPalette
        readonly property QtObject colors: tinted ? T.tinted : T
        readonly property bool failed: swatches.status === ShaderEffect.Error
            || atmosphere.status === ShaderEffect.Error || glass.status === ShaderEffect.Error
        anchors.fill: parent
        z: pane.front === sheet ? 1 : 0
        opacity: 0
        visible: pane.accelerated && opacity > 0
        function load(source) {
            fade.stop();
            opacity = 0;
            art = source;
            if (hasPalette)
                reveal();
        }
        function reveal() {
            if (pane.front !== sheet || opacity === 1)
                return;
            pane.hasPalette = true;
            fade.to = 1;
            fade.restart();
        }
        // Another cover follows before this one is whole.
        function settle() {
            fade.stop();
            opacity = 1;
        }
        function retire() {
            fade.to = 0;
            fade.restart();
        }
        onHasPaletteChanged: if (hasPalette) reveal()
        NumberAnimation {
            id: fade
            target: sheet
            property: "opacity"
            duration: T.slow
            easing.type: T.curve
            onFinished: {
                if (to === 0)
                    sheet.art = "";
                else if (sheet === pane.front)
                    pane.back.load("");
            }
        }
        Image {
            id: picture
            objectName: pane.front === sheet ? "backdrop" : ""
            visible: false
            asynchronous: true
            sourceSize: Qt.size(128, 128)
            source: sheet.art ? player.artwork(sheet.art, 128) : ""
            onStatusChanged: if (status === Image.Error && pane.front === sheet) pane.fall()
        }
        // Average local colours once per cover. Mipmaps plus a positive LOD bias
        // would average the whole image before the shader could weight its colours.
        ShaderEffect {
            id: swatches
            width: 32
            height: width
            visible: false
            fragmentShader: "qrc:/shaders/soften.frag.qsb"
            property var cover: picture
            property real gap: 0.012
            property real detail: 0
            property real vividness: 1
            layer.enabled: sheet.tinted
            layer.textureSize: Qt.size(width, height)
            layer.smooth: true
            layer.format: ShaderEffectSource.RGBA16F
        }
        // Only the small colour field moves, and only in animated mode.
        ShaderEffect {
            id: atmosphere
            width: 256
            height: 256
            visible: false
            fragmentShader: "qrc:/shaders/atmosphere.frag.qsb"
            property color base: sheet.colors.bg
            property color primary: pane.primary
            property color reflection: T.reflection
            property real reflectionStrength: T.reflectionStrength
            property real tintStrength: T.tintStrength
            property real phase: 2 * Math.PI * pane.seed / pane.cycle
            property var tones: sheet.hasPalette ? swatches : picture
            property real hasPalette: sheet.tinted ? 1 : 0
            property vector2d extent: Qt.vector2d(pane.width, Math.max(1, pane.height))
            // The glass would lose a layer that stops while it is hidden.
            layer.enabled: pane.accelerated
            layer.smooth: true
            layer.textureSize: Qt.size(width, height)
            layer.format: ShaderEffectSource.RGBA16F
        }
        ShaderEffect {
            id: glass
            anchors.fill: parent
            fragmentShader: "qrc:/shaders/page.frag.qsb"
            property color base: sheet.colors.bg
            property var field: atmosphere
            property real pageLuminance: sheet.colors.pageLuminance
            property real diffusion: T.theme.blur ? T.radius : 0
            property real hasPalette: sheet.tinted ? 1 : 0
            property vector2d extent: Qt.vector2d(width, height)
            property real radius: pane.radius
        }
    }
}
