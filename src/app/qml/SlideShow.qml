import QtQuick

// Full-screen show: the same SlideView as the editor, plus keyboard/mouse navigation.
SlideView {
    id: show

    signal exitRequested()

    focus: true
    color: "black"

    // Window-wide shortcuts rather than Keys on this item: they work whichever
    // item has the keyboard focus (a clicked video slider or button, an open
    // menu), and a focused control can't take the keys for itself.
    Shortcut {
        sequences: [StandardKey.Cancel, "Q"]
        onActivated: show.exitRequested()
    }
    Shortcut {
        sequences: ["Right", "Down", "Space", "PgDown", "N"]
        onActivated: if (show.navigator) show.navigator.next()
    }
    Shortcut {
        sequences: ["Left", "Up", "Backspace", "PgUp"]
        onActivated: if (show.navigator) show.navigator.previous()
    }
    Shortcut {
        sequence: "Home"
        onActivated: if (show.navigator) show.navigator.first()
    }
    Shortcut {
        sequence: "End"
        onActivated: if (show.navigator) show.navigator.last()
    }
    Shortcut {
        sequences: ["K", "P"]
        onActivated: if (show.player && show.navigator && show.navigator.hasVideo) show.player.togglePlayback()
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
