import QtQuick

// Renders the navigator's current slide on a fixed 1920x1080 "page" that is
// scaled to fit, so layout is identical at every window size.
Rectangle {
    id: root

    // A present::core::SlideNavigator, set from C++.
    property QtObject navigator: null
    // A present::capture::CaptureManager, set from C++ (optional).
    property QtObject capture: null

    readonly property bool showsCapture: navigator !== null && navigator.hasScreenCapture

    readonly property int pageWidth: 1920
    readonly property int pageHeight: 1080

    color: "#202124"

    Rectangle {
        id: page
        width: root.pageWidth
        height: root.pageHeight
        anchors.centerIn: parent
        scale: Math.min(root.width / width, root.height / height)
        color: "white"

        Column {
            anchors.fill: parent
            anchors.margins: 120
            spacing: 60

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
                // Leave the right side to the live capture when the slide has one.
                width: root.showsCapture ? parent.width * 0.4 : parent.width
                text: root.navigator ? root.navigator.body : ""
                font.pixelSize: 56
                color: "#333333"
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
        }

        LiveCapture {
            visible: root.showsCapture
            capture: root.capture
            description: root.navigator ? root.navigator.screenCaptureDescription : ""
            anchors.right: parent.right
            anchors.rightMargin: 120
            y: 330
            width: 940
            height: 630
        }

        Text {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 48
            font.pixelSize: 32
            color: "#888888"
            text: root.navigator && root.navigator.count > 0
                  ? (root.navigator.currentIndex + 1) + " / " + root.navigator.count : ""
        }
    }
}
