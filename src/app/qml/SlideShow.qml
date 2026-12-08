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
    //
    // While a web page on the slide has the keyboard (the presenter clicked
    // into Compiler Explorer to type), the keys that type or move a caret go
    // to the page instead: everything but Esc and the page keys a clicker
    // sends. Esc always ends the show; a click outside the page gives the
    // keyboard back.
    readonly property bool keysToPage: show.webHasKeyboard

    Shortcut {
        sequence: StandardKey.Cancel
        onActivated: show.exitRequested()
    }
    Shortcut {
        sequence: "Q"
        enabled: !show.keysToPage
        onActivated: show.exitRequested()
    }
    Shortcut {
        sequence: "PgDown"
        onActivated: if (show.navigator) show.navigator.next()
    }
    Shortcut {
        sequences: ["Right", "Down", "Space", "N"]
        enabled: !show.keysToPage
        onActivated: if (show.navigator) show.navigator.next()
    }
    Shortcut {
        sequence: "PgUp"
        onActivated: if (show.navigator) show.navigator.previous()
    }
    Shortcut {
        sequences: ["Left", "Up", "Backspace"]
        enabled: !show.keysToPage
        onActivated: if (show.navigator) show.navigator.previous()
    }
    Shortcut {
        sequence: "Home"
        enabled: !show.keysToPage
        onActivated: if (show.navigator) show.navigator.first()
    }
    Shortcut {
        sequence: "End"
        enabled: !show.keysToPage
        onActivated: if (show.navigator) show.navigator.last()
    }
    Shortcut {
        sequences: ["K", "P"]
        enabled: !show.keysToPage
        onActivated: if (show.player && show.navigator && show.navigator.hasVideo) show.player.togglePlayback()
    }

    // Below the slide content (z: -1): clicks on controls (video, capture source)
    // reach them, and clicks anywhere else fall through to here. A click away
    // from a web page that has the keyboard only takes the keyboard back.
    MouseArea {
        z: -1
        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (mouse) => {
            if (show.keysToPage) {
                show.forceActiveFocus()
                return
            }
            mouse.button === Qt.RightButton ? show.navigator.previous() : show.navigator.next()
        }
    }

    // Moving to another slide takes the keyboard back from a page.
    Connections {
        target: show.navigator
        function onNavigated() { show.forceActiveFocus() }
    }
}
