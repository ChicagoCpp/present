import QtQuick

// Renders the navigator's current slide on a fixed 1920x1080 "page" that is
// scaled to fit, so layout is identical at every window size.
Rectangle {
    id: root

    // A present::core::SlideNavigator, set from C++.
    property QtObject navigator: null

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
                width: parent.width
                text: root.navigator ? root.navigator.body : ""
                font.pixelSize: 56
                color: "#333333"
                wrapMode: Text.Wrap
                textFormat: Text.PlainText
            }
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
