import QtQuick

// Renders the navigator's current slide on a 16:9 "page" that is scaled to fit
// (letterboxed on displays of other shapes), so layout is identical everywhere.
//
// Positions and sizes are fractions of the page, the same units the slide
// model uses (present::core::PageRect): x = 0.5 is the page's horizontal
// middle. The page is drawn at 1920x1080 and scaled, so font sizes below are
// in those page pixels and scale with everything else.
Rectangle {
    id: root

    // A present::core::SlideNavigator, set from C++.
    property QtObject navigator: null
    // A present::capture::CaptureManager, set from C++ (optional).
    property QtObject capture: null
    // A present::media::VideoPlayer, set from C++ (optional).
    property QtObject player: null
    // A present::code::CodeLoader, set from C++ (optional).
    property QtObject codeLoader: null
    // The system's fixed-width font family, set from C++.
    property string monospaceFamily: "monospace"

    readonly property bool showsCapture: navigator !== null && navigator.hasScreenCapture
    readonly property bool showsVideo: navigator !== null && navigator.hasVideo
    // Left edge (page fraction) of the leftmost element beside the body text; 1 = none.
    readonly property real elementsLeft: Math.min(showsCapture ? captureView.bounds.x : 1,
                                                  showsVideo ? videoView.bounds.x : 1)

    // Page margins and the gap between body text and a live capture, in page fractions.
    readonly property real marginX: 0.0625
    readonly property real marginY: 0.1111
    readonly property real captureGap: 0.035

    color: "#202124"

    Rectangle {
        id: page
        width: 1920
        height: 1080
        anchors.centerIn: parent
        scale: Math.min(root.width / width, root.height / height)
        color: "white"

        Column {
            anchors.fill: parent
            anchors.leftMargin: root.marginX * page.width
            anchors.rightMargin: root.marginX * page.width
            anchors.topMargin: root.marginY * page.height
            anchors.bottomMargin: root.marginY * page.height
            spacing: 0.0556 * page.height

            Text {
                width: parent.width
                text: root.navigator ? root.navigator.title : ""
                font.pixelSize: 110
                font.bold: true
                color: "#1a1a1a"
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
            Text {
                // Beside a live capture or video, stop just short of its left edge.
                width: root.elementsLeft < 1
                       ? Math.max(0, (root.elementsLeft - root.captureGap - root.marginX) * page.width)
                       : parent.width
                text: root.navigator ? root.navigator.body : ""
                font.pixelSize: 56
                color: "#333333"
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
        }

        LiveCapture {
            id: captureView
            // Placement from the slide, in page fractions.
            readonly property rect bounds: root.navigator ? root.navigator.screenCaptureBounds
                                                          : Qt.rect(0, 0, 0, 0)
            visible: root.showsCapture
            capture: root.capture
            description: root.navigator ? root.navigator.screenCaptureDescription : ""
            x: bounds.x * page.width
            y: bounds.y * page.height
            width: bounds.width * page.width
            height: bounds.height * page.height
        }

        VideoClip {
            id: videoView
            // Placement from the slide, in page fractions.
            readonly property rect bounds: root.navigator ? root.navigator.videoBounds
                                                          : Qt.rect(0, 0, 0, 0)
            visible: root.showsVideo
            player: root.player
            x: bounds.x * page.width
            y: bounds.y * page.height
            width: bounds.width * page.width
            height: bounds.height * page.height
        }

        // Code listings, drawn in order (later ones on top).
        Repeater {
            model: root.navigator ? root.navigator.codeCount : 0
            delegate: CodeView {
                required property int index
                navigator: root.navigator
                loader: root.codeLoader
                elementIndex: index
                monospaceFamily: root.monospaceFamily
                x: listingBounds.x * page.width
                y: listingBounds.y * page.height
                width: listingBounds.width * page.width
                height: listingBounds.height * page.height
            }
        }

        Text {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.rightMargin: 0.025 * page.width
            anchors.bottomMargin: 0.0444 * page.height
            font.pixelSize: 32
            color: "#888888"
            // "3 / 12", and on a slide with steps, which step: "3 / 12 · 2/4".
            text: root.navigator && root.navigator.count > 0
                  ? (root.navigator.currentIndex + 1) + " / " + root.navigator.count
                    + (root.navigator.stepCount > 0
                       ? "  ·  " + root.navigator.stepIndex + "/" + root.navigator.stepCount : "")
                  : ""
        }
    }
}
