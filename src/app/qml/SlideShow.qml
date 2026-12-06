import QtQuick

// Full-screen show: the same SlideView as the editor, plus keyboard/mouse navigation.
SlideView {
    id: show

    signal exitRequested()

    focus: true
    color: "black"

    Keys.onPressed: (event) => {
        if (!show.navigator) {
            return
        }
        switch (event.key) {
        case Qt.Key_Right: case Qt.Key_Down: case Qt.Key_Space: case Qt.Key_PageDown:
            show.navigator.next(); break
        case Qt.Key_Left: case Qt.Key_Up: case Qt.Key_Backspace: case Qt.Key_PageUp:
            show.navigator.previous(); break
        case Qt.Key_Home:
            show.navigator.first(); break
        case Qt.Key_End:
            show.navigator.last(); break
        case Qt.Key_Escape:
            show.exitRequested(); break
        case Qt.Key_K: case Qt.Key_P:
            if (show.player && show.navigator.hasVideo) show.player.togglePlayback()
            break
        default:
            return
        }
        event.accepted = true
    }

    // Below the slide content (z: -1): clicks on controls (video, capture source)
    // reach them, and clicks anywhere else fall through to here.
    MouseArea {
        z: -1
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (mouse) => mouse.button === Qt.RightButton ? show.navigator.previous()
                                                                : show.navigator.next()
    }
}
