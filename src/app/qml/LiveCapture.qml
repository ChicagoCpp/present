import QtQuick
import QtQuick.Controls
import QtMultimedia

// A live mirror of a screen, window or screen region (see CaptureManager).
// Hovering shows a "Source" button in the bottom-right corner that picks what
// to mirror; it works both in the editor and during the slide show.
Rectangle {
    id: root

    // A present::capture::CaptureManager, set from C++ via SlideView.
    property QtObject capture: null
    // Fallback text when nothing is being captured, e.g. "No source selected".
    property string description: ""

    // Source lists, refreshed each time the menu opens (windows come and go).
    property var screenList: []
    property var windowList: []

    color: "#eef0f3"
    border.color: "#c5cad3"
    border.width: 2
    clip: true

    onCaptureChanged: if (capture) capture.addVideoSink(video.videoSink)

    // ---- the picture ------------------------------------------------------
    Item {
        id: viewport
        anchors.fill: parent
        anchors.margins: root.border.width
        clip: true

        readonly property size frame: root.capture ? root.capture.frameSize : Qt.size(0, 0)
        // Part of the frame to show: the selected region, or the whole frame.
        readonly property rect crop: root.capture && root.capture.cropRect.width > 0
                                     ? root.capture.cropRect
                                     : Qt.rect(0, 0, frame.width, frame.height)
        // Scale that fits the crop inside the viewport, preserving aspect ratio.
        readonly property real fit: crop.width > 0 && crop.height > 0
                                    ? Math.min(width / crop.width, height / crop.height) : 1

        // The VideoOutput shows the whole frame; it's sized and offset so only
        // the crop rectangle lands inside the (clipping) viewport.
        VideoOutput {
            id: video
            visible: root.capture !== null && root.capture.active
            fillMode: VideoOutput.Stretch
            width: viewport.frame.width * viewport.fit
            height: viewport.frame.height * viewport.fit
            x: (viewport.width - viewport.crop.width * viewport.fit) / 2 - viewport.crop.x * viewport.fit
            y: (viewport.height - viewport.crop.height * viewport.fit) / 2 - viewport.crop.y * viewport.fit
        }
    }

    Text {
        visible: !video.visible
        anchors.centerIn: parent
        width: parent.width * 0.8
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        font.pixelSize: 40
        color: "#6b7280"
        text: (root.capture && root.capture.status.length > 0 ? root.capture.status : root.description)
              + "\n\n" + qsTr("Hover here and use the Source button to pick a screen, window or region.")
    }

    // ---- the hover control ------------------------------------------------
    HoverHandler {
        id: hover
    }

    Button {
        id: sourceButton
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 24
        // Page coordinates are 1920x1080 and scaled down in the editor, so keep
        // the control large enough to hit at small scales.
        font.pixelSize: 36
        padding: 18
        focusPolicy: Qt.NoFocus // keys stay with the slide show
        text: qsTr("⧉ Source")
        visible: hover.hovered || sourceMenu.visible
        opacity: 0.92
        onClicked: {
            root.screenList = root.capture ? root.capture.screens() : []
            root.windowList = root.capture ? root.capture.windows() : []
            sourceMenu.popup(sourceButton, 0, sourceButton.height)
        }
    }

    Menu {
        id: sourceMenu

        Menu {
            id: screenMenu
            title: qsTr("Screen")
            Instantiator {
                model: root.screenList
                delegate: MenuItem {
                    required property var modelData
                    text: modelData.label
                    onTriggered: root.capture.useScreen(modelData.name)
                }
                onObjectAdded: (index, object) => screenMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => screenMenu.removeItem(object)
            }
        }

        Menu {
            id: windowMenu
            title: qsTr("Window")
            Instantiator {
                model: root.windowList
                delegate: MenuItem {
                    required property var modelData
                    text: modelData.title
                    onTriggered: root.capture.useWindow(modelData.title)
                }
                onObjectAdded: (index, object) => windowMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => windowMenu.removeItem(object)
            }
        }

        Menu {
            id: regionMenu
            title: qsTr("Region of screen")
            Instantiator {
                model: root.screenList
                delegate: MenuItem {
                    required property var modelData
                    text: modelData.label
                    onTriggered: root.capture.requestRegion(modelData.name)
                }
                onObjectAdded: (index, object) => regionMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => regionMenu.removeItem(object)
            }
        }

        MenuSeparator {}

        MenuItem {
            text: qsTr("Remove from slide")
            onTriggered: root.capture.removeFromCurrentSlide()
        }
    }
}
