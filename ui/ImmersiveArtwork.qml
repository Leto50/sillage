import QtQuick

Item {
    id: scene
    required property string art
    // Where the artwork goes beside text.
    required property rect area
    required property bool split
    // From the artwork to the text.
    required property vector2d heading
    // Lyrics are in front of the artwork, which gets a light blur and an even shade.
    required property bool veiled
    // Frost the artwork under the title card, in the coordinates of this item.
    property rect cardArea
    property real cardRadius: 0
    // The same for up to four smaller controls: {area, radius, opacity}. One without opacity is
    // not drawn.
    property var panes: []
    readonly property vector4d paneRadii: Qt.vector4d(...[0, 1, 2, 3].map(at => panes[at]?.radius ?? 0))
    readonly property vector4d paneOpacities: Qt.vector4d(...[0, 1, 2, 3].map(at => panes[at]?.opacity ?? 0))
    readonly property bool frosted: blur && hasArt && front.gpu
    readonly property bool accelerated: GraphicsInfo.api !== GraphicsInfo.Software
        && GraphicsInfo.api !== GraphicsInfo.Unknown && GraphicsInfo.api !== GraphicsInfo.Null
    readonly property bool blur: accelerated && T.theme.blur
    readonly property bool hasArt: front.ready || back.ready
    // Behind the feathered artwork when no shader is available.
    readonly property color plain: "#111318"
    property real division: split ? 1 : 0
    property real veil: veiled ? 1 : 0
    property real phase: 0
    Behavior on division { NumberAnimation { duration: T.slow * 2; easing.type: T.curve } }
    Behavior on veil { NumberAnimation { duration: T.slow * 2; easing.type: T.curve } }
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
        // Steps avoid decoding again for every size of a resized window.
        readonly property int side: Math.min(1536, Math.ceil(Math.max(scene.width * 0.56, scene.height)
            * Screen.devicePixelRatio / 256) * 256)
        readonly property size decoded: Qt.size(side, side)
        // The first copy only needs its own size when a larger one follows.
        property bool layered: false
        readonly property Image best: detailed.status === Image.Ready ? detailed : picture
        readonly property url shown: best.source
        readonly property int detail: detailed.status
        // The complete artwork, in the centre of the screen or beside text.
        readonly property rect place: {
            const ease = (from, to) => from + (to - from) * scene.division;
            const area = Qt.rect(ease(0, scene.area.x), ease(0, scene.area.y),
                ease(scene.width, scene.area.width), ease(scene.height, scene.area.height));
            const aspect = Math.max(0.01, picture.aspect);
            const width = Math.min(area.width, area.height * aspect);
            const height = width / aspect;
            return Qt.rect(area.x + (area.width - width) / 2, area.y + (area.height - height) / 2, width, height);
        }
        anchors.fill: parent
        z: scene.front === frame ? 1 : 0
        opacity: 0
        function load(source) {
            fade.stop();
            opacity = 0;
            // Set this before the address, so that the image loads once.
            if (source)
                layered = player.artwork(source, side) !== source;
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
        // Without a shader the artwork may not cover the scene.
        Rectangle {
            anchors.fill: parent
            visible: !frame.gpu && frame.ready
            color: scene.plain
        }
        // The artwork that lists already loaded shows at once and colours the scene. A copy at
        // the size of the screen replaces it when it arrives.
        Image {
            id: picture
            readonly property real aspect: implicitWidth / Math.max(1, implicitHeight)
            source: frame.url
            sourceSize: frame.layered ? Qt.size(512, 512) : frame.decoded
            asynchronous: true
            mipmap: scene.blur
            visible: !frame.gpu && frame.best === picture
            fillMode: Image.PreserveAspectCrop
            x: frame.place.x
            y: frame.place.y
            width: frame.place.width
            height: frame.place.height
            opacity: 1 - 0.38 * scene.veil
            onStatusChanged: if (status === Image.Ready)
                frame.reveal()
        }
        Image {
            id: detailed
            readonly property real aspect: picture.aspect
            // The longest side of the artwork on the screen.
            readonly property real edge: Math.max(1, aspect) * Screen.devicePixelRatio
                * Math.min(scene.height, scene.width / aspect)
            readonly property string large: frame.ready ? player.artwork(frame.url, Math.ceil(edge)) : ""
            source: large === frame.url ? "" : large
            sourceSize: frame.decoded
            asynchronous: true
            mipmap: picture.mipmap
            visible: !frame.gpu && frame.best === detailed
            fillMode: picture.fillMode
            anchors.fill: picture
            opacity: picture.opacity
            onStatusChanged: if (status === Image.Ready && frame.opacity > 0 && T.slow)
                focusing.restart()
        }
        NumberAnimation {
            id: focusing
            target: effect
            property: "grain"
            from: 1.2
            to: 0
            duration: T.slow * 2
            easing.type: T.curve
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
            property real vividness: 1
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
            property real vividness: 0
            layer.enabled: softened.layer.enabled && scene.blur
            layer.textureSize: Qt.size(width, height)
            layer.smooth: true
        }
        // Behind lyrics the artwork only loses its fine detail.
        ShaderEffect {
            id: sheer
            width: 512
            height: width
            visible: false
            fragmentShader: "qrc:/shaders/soften.frag.qsb"
            property var cover: picture
            property real gap: 0.0013
            property real detail: 0.5
            property real vividness: 0
            layer.enabled: frosted.layer.enabled && scene.veil > 0
            layer.textureSize: Qt.size(width, height)
            layer.smooth: true
        }
        ShaderEffect {
            id: effect
            anchors.fill: parent
            visible: frame.ready && frame.gpu
            fragmentShader: "qrc:/shaders/immersive.frag.qsb"
            property var cover: frame.best
            property var soft: softened.layer.enabled ? softened : picture
            property var frost: frosted.layer.enabled ? frosted : picture
            property var hazy: sheer.layer.enabled ? sheer : picture
            property real phase: scene.phase
            property real blur: scene.blur ? 1 : 0
            property real veil: scene.veil
            property real beside: scene.division
            property size extent: Qt.size(Math.max(1, width), Math.max(1, height))
            property vector2d heading: scene.heading
            property rect place: frame.place
            property rect card: scene.cardArea
            property real cardRadius: scene.cardRadius
            property rect paneA: scene.panes[0]?.area ?? Qt.rect(0, 0, 0, 0)
            property rect paneB: scene.panes[1]?.area ?? Qt.rect(0, 0, 0, 0)
            property rect paneC: scene.panes[2]?.area ?? Qt.rect(0, 0, 0, 0)
            property rect paneD: scene.panes[3]?.area ?? Qt.rect(0, 0, 0, 0)
            property vector4d paneRadii: scene.paneRadii
            property vector4d paneOpacities: scene.paneOpacities
            // Extra blur that fades once the detailed copy replaces the small one.
            property real grain: 0
        }
    }
    Frame { id: first }
    Frame { id: second }
}
