import QtQuick

// An image display (present::core::ImageDisplay; a map from
// navigator.imageDisplays): a box showing the picture of the latest bullet
// revealed, which the navigator works out for each step ("image").
//
// When the picture changes on a step forward, the new one comes in with the
// display's transition (cross-fade, slide in from a side of the box, or pop)
// while the old one fades away under it; going back, or arriving at the
// slide, cuts straight to the picture, as bullets do. A new picture plays
// its transition once it has loaded, so it never slides in blank.
Item {
    id: root

    property var display: ({})
    property QtObject navigator: null
    property real pageWidth: 1920
    property real pageHeight: 1080

    readonly property rect bounds: display.bounds || Qt.rect(0, 0, 0, 0)
    readonly property string image: display.image || ""
    readonly property string fit: display.fit || "contain"
    readonly property var transition: display.transition || ({})
    readonly property var panel: display.panel || ({})

    x: bounds.x * pageWidth
    y: bounds.y * pageHeight
    width: bounds.width * pageWidth
    height: bounds.height * pageHeight

    // Where the presenter was when the picture last changed, to tell a step
    // forward from anything else.
    property int lastSlide: -1
    property int lastStepIndex: 0

    function remember() {
        lastSlide = navigator ? navigator.currentIndex : -1
        lastStepIndex = navigator ? navigator.stepIndex : 0
    }

    Connections {
        target: root.navigator
        function onStepChanged() { root.remember() }
    }

    // The picture showing (or coming in), and the one it replaces while the
    // change plays (null otherwise).
    property Item front: first
    property Item back: null
    // How far the change has got, 0 to 1, and how it plays.
    property real progress: 1
    property string playing: "none"
    // Waiting for the front picture to load before playing.
    property bool waiting: false

    onImageChanged: {
        const nav = navigator
        const forward = nav !== null && nav.currentIndex === lastSlide && nav.stepIndex > lastStepIndex
        remember()
        const kind = transition.kind || "fade"
        if (!forward || kind === "none")
            cut()
        else
            change(["left", "right", "top", "bottom", "pop"].indexOf(kind) >= 0 ? kind : "fade")
    }
    Component.onCompleted: {
        remember()
        cut()
    }

    function cut() {
        changeAnimation.stop()
        waiting = false
        if (back)
            back.source = ""
        back = null
        progress = 1
        playing = "none"
        front.source = image
    }

    function change(kind) {
        changeAnimation.stop()
        if (back)
            back.source = "" // a change still playing: drop the oldest picture
        back = front
        front = front === first ? second : first
        playing = kind
        progress = 0
        front.source = image
        waiting = true
        startWhenLoaded()
    }

    function startWhenLoaded() {
        if (waiting && front.status !== Image.Loading) {
            waiting = false
            changing.duration = Math.max(1, transition.durationMs || 450)
            changing.easing.type = playing === "pop" ? Easing.OutBack : Easing.OutCubic
            changingPause.duration = Math.max(0, transition.delayMs || 0)
            changeAnimation.start()
        }
    }

    SequentialAnimation {
        id: changeAnimation
        PauseAnimation { id: changingPause }
        NumberAnimation {
            id: changing
            target: root
            property: "progress"
            from: 0
            to: 1
        }
        ScriptAction {
            script: {
                if (root.back)
                    root.back.source = ""
                root.back = null
                root.playing = "none"
            }
        }
    }

    // Behind the picture, e.g. a white card; its padding is kept inside.
    Rectangle {
        id: panelBox
        anchors.fill: parent
        readonly property bool shown: !!root.panel.color
        visible: shown
        color: root.panel.color || "transparent"
        opacity: root.panel.opacity === undefined ? 1 : root.panel.opacity
        radius: root.panel.cornerRadius || 0
        border.color: root.panel.borderColor || "transparent"
        border.width: root.panel.borderColor ? (root.panel.borderWidth || 0) : 0
    }

    component Picture: Image {
        id: picture
        readonly property bool isFront: root.front === picture
        readonly property bool isBack: root.back === picture
        // How far in this picture is: the front comes in, the back is all in.
        readonly property real shownBy: isFront ? root.progress : 1
        readonly property real away: 1 - shownBy

        width: frame.width
        height: frame.height
        visible: (isFront || isBack) && source != ""
        z: isFront ? 1 : 0
        // The old picture fades away as the new one comes in.
        opacity: isBack ? 1 - root.progress
               : root.playing === "fade" ? shownBy
               : root.playing === "pop" ? Math.min(1, shownBy * 2.5) : 1
        scale: isFront && root.playing === "pop" ? 0.4 + 0.6 * shownBy : 1
        transform: Translate {
            x: !picture.isFront ? 0
             : root.playing === "left" ? -picture.away * frame.width
             : root.playing === "right" ? picture.away * frame.width : 0
            y: !picture.isFront ? 0
             : root.playing === "top" ? -picture.away * frame.height
             : root.playing === "bottom" ? picture.away * frame.height : 0
        }

        fillMode: root.fit === "stretch" ? Image.Stretch
                : root.fit === "cover" ? Image.PreserveAspectCrop
                : root.fit === "tile" ? Image.Tile : Image.PreserveAspectFit
        clip: root.fit === "cover"
        asynchronous: true
        smooth: true
        mipmap: true
        // Scalable pictures (SVG) render sharp at the size shown; tiled and
        // cropped ones keep their own size.
        sourceSize: root.fit === "tile" || root.fit === "cover" ? undefined : Qt.size(width, height)

        onStatusChanged: if (isFront) root.startWhenLoaded()
    }

    // The pictures, inside the panel's padding; slides in from the box's
    // edges are clipped to it.
    Item {
        id: frame
        anchors.fill: parent
        anchors.margins: panelBox.shown ? (root.panel.padding || 0) : 0
        clip: true

        Picture { id: first }
        Picture { id: second }
    }
}
