import QtQuick

Item {
    id: scene
    required property string art
    required property bool stacked
    required property bool split
    required property bool lyricsFocus
    // Frost the artwork under the title card, in the coordinates of this item.
    property rect cardArea
    property real cardRadius: 0
    readonly property bool frosted: blur && hasArt && front.gpu
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null
    readonly property bool blur: accelerated && T.theme.blur
    readonly property bool hasArt: front.ready || back.ready
    // Behind the feathered artwork when no shader is available.
    readonly property color plain: "#111318"
    property real division: split ? 1 : 0
    property real shade: lyricsFocus ? 1 : 0
    property real phase: 0
    Behavior on division { NumberAnimation { duration: T.slow * 2; easing.type: T.curve } }
    Behavior on shade { NumberAnimation { duration: T.fast; easing.type: T.curve } }
    NumberAnimation on phase {
        from: 0
        to: Math.PI * 2
        duration: 120000
        loops: Animation.Infinite
        running: scene.visible && T.fullMotion && scene.accelerated
            && (!scene.hasArt || scene.front.gpu)
    }

    // Only the most recent request can fade in. Hold the outgoing scene under
    // the incoming one, but retire it even when the network stalls or fails.
    property Frame front: first
    readonly property Frame back: front === first ? second : first
    function change() {
        if (front.url === art)
            return;
        if (front.opacity >= 0.5)
            front = back;
        expiry.restart();
        front.load(art);
    }
    onArtChanged: Qt.callLater(change)
    Component.onCompleted: change()
    Timer {
        id: expiry
        interval: Math.max(T.slow * 2, T.fast)
        onTriggered: scene.back.retire()
    }

    Rectangle {
        anchors.fill: parent
        visible: scene.front.opacity < 1 && scene.back.opacity < 1
        color: Qt.darker(T.accent, 9)
        Rectangle {
            anchors.fill: parent
            opacity: visible ? 0.73 + 0.24 * Math.sin(scene.phase * 9) : 0
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.darker(T.accent, 3) }
                GradientStop { position: 1; color: Qt.darker(T.accent, 12) }
            }
        }
    }
    component Frame: Item {
        id: frame
        property string url: ""
        readonly property bool ready: picture.status === Image.Ready
        readonly property bool gpu: scene.accelerated && effect.status !== ShaderEffect.Error
        anchors.fill: parent
        z: scene.front === frame ? 1 : 0
        opacity: 0
        function load(source) {
            fade.stop();
            opacity = 0;
            url = source;
            if (ready)
                reveal();
        }
        function reveal() {
            if (scene.front !== frame || opacity === 1)
                return;
            expiry.stop();
            fade.to = 1;
            fade.restart();
        }
        function retire() {
            fade.to = 0;
            fade.restart();
        }
        NumberAnimation {
            id: fade
            target: frame
            property: "opacity"
            duration: T.slow ? T.slow * 2 : T.fast
            easing.type: Easing.InOutSine
            onFinished: {
                if (to === 0)
                    frame.url = "";
                else if (frame === scene.front)
                    scene.back.load("");
            }
        }
        Image {
            id: picture
            source: frame.url
            sourceSize: Qt.size(edge, edge)
            readonly property int edge: Math.min(1536, Math.ceil(Math.max(scene.width * 0.56,
                scene.height) * Screen.devicePixelRatio / 256) * 256)
            asynchronous: true
            mipmap: scene.blur
            visible: !frame.gpu
            fillMode: Image.PreserveAspectCrop
            width: parent.width * (scene.split && !scene.stacked ? 0.56 : 1)
            height: parent.height * (scene.split && scene.stacked ? 0.5 : 1)
            opacity: scene.lyricsFocus ? 0.12 : 1
            onStatusChanged: if (status === Image.Ready)
                frame.reveal()
        }
        Rectangle {
            visible: !frame.gpu && scene.split
            anchors.fill: picture
            gradient: Gradient {
                orientation: scene.stacked ? Gradient.Vertical : Gradient.Horizontal
                GradientStop { position: 0.48; color: "transparent" }
                GradientStop { position: 1; color: scene.plain }
            }
        }
        Rectangle {
            visible: !frame.gpu && scene.split
            x: scene.stacked ? 0 : picture.width
            y: scene.stacked ? picture.height : 0
            width: parent.width - x
            height: parent.height - y
            color: scene.plain
        }
        // A soft copy of the image, or a 4 x 4 palette of it without blur. The layer is
        // drawn again only when the image or that setting changes. Half floats keep the
        // dark gradients smooth once the scene lifts their exposure.
        ShaderEffect {
            id: softened
            width: scene.blur ? 128 : 4
            height: width
            visible: false
            fragmentShader: "qrc:/shaders/soften.frag.qsb"
            property var cover: picture
            property real gap: 0.024
            property real detail: 2
            layer.enabled: frame.ready && frame.gpu
            layer.textureSize: Qt.size(width, height)
            layer.smooth: true
            layer.format: ShaderEffectSource.RGBA16F
        }
        // The glass card needs a lighter blur, which keeps the shapes behind it.
        ShaderEffect {
            id: frosted
            width: 192
            height: width
            visible: false
            fragmentShader: "qrc:/shaders/soften.frag.qsb"
            property var cover: picture
            property real gap: 0.009
            property real detail: 1.5
            layer.enabled: softened.layer.enabled && scene.blur
            layer.textureSize: Qt.size(width, height)
            layer.smooth: true
        }
        ShaderEffect {
            id: effect
            anchors.fill: parent
            visible: frame.ready && frame.gpu
            fragmentShader: "qrc:/shaders/immersive.frag.qsb"
            property var cover: picture
            property var soft: softened.layer.enabled ? softened : picture
            property var frost: frosted.layer.enabled ? frosted : picture
            property real phase: scene.phase
            property real blur: scene.blur ? 1 : 0
            property real split: scene.division
            property real focusAmount: scene.shade
            property real stacked: scene.stacked ? 1 : 0
            property size extent: Qt.size(width, Math.max(1, height))
            property real imageAspect: picture.implicitWidth / Math.max(1, picture.implicitHeight)
            property rect card: scene.cardArea
            property real cardRadius: scene.cardRadius
        }
    }
    Frame { id: first }
    Frame { id: second }
}
