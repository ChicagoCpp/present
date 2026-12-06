import QtQuick
import QtQuick.Controls
import QtMultimedia

// A slide's video (see VideoPlayer). Click to play/pause; hovering shows a
// control bar with the time and a seek bar. Works in the editor and the show.
Rectangle {
    id: root

    // A present::media::VideoPlayer, set from C++ via SlideView.
    property QtObject player: null

    color: "black"
    clip: true

    onPlayerChanged: if (player) player.addVideoSink(video.videoSink)

    function timeText(ms) {
        const s = Math.max(0, Math.floor(ms / 1000))
        const pad = (n) => (n < 10 ? "0" : "") + n
        return Math.floor(s / 60) + ":" + pad(s % 60)
    }

    VideoOutput {
        id: video
        anchors.fill: parent
        fillMode: VideoOutput.PreserveAspectFit
    }

    Text {
        visible: root.player !== null && root.player.status.length > 0
        anchors.centerIn: parent
        width: parent.width * 0.8
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        font.pixelSize: 36
        color: "#d1d5db"
        text: root.player ? root.player.status : ""
    }

    // Big play glyph while paused, so it's obvious the video can be started.
    Text {
        visible: root.player !== null && !root.player.playing && root.player.status.length === 0
        anchors.centerIn: parent
        text: "▶"
        font.pixelSize: Math.min(root.width, root.height) * 0.25
        color: "white"
        opacity: 0.8
        style: Text.Outline
        styleColor: "#80000000"
    }

    MouseArea {
        id: clickArea
        anchors.fill: parent
        hoverEnabled: true
        onClicked: if (root.player) root.player.togglePlayback()
    }

    // ---- control bar (on hover) -------------------------------------------
    Rectangle {
        id: bar
        // Page coordinates are 1920x1080 and scaled down in the editor, so keep
        // the controls large enough to hit at small scales.
        height: 96
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        color: "#b0000000"
        visible: root.player !== null && (clickArea.containsMouse || barHover.hovered || seek.pressed)

        HoverHandler {
            id: barHover
        }

        Row {
            anchors.fill: parent
            anchors.leftMargin: 24
            anchors.rightMargin: 24
            spacing: 24

            Button {
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 36
                padding: 12
                focusPolicy: Qt.NoFocus // keys stay with the slide show
                text: root.player && root.player.playing ? "❚❚" : "▶"
                onClicked: root.player.togglePlayback()
            }
            Slider {
                id: seek
                anchors.verticalCenter: parent.verticalCenter
                width: parent.width - x - timeLabel.width - parent.spacing
                height: 64
                focusPolicy: Qt.NoFocus
                from: 0
                to: root.player ? Math.max(1, root.player.duration) : 1
                value: root.player ? root.player.position : 0
                onMoved: root.player.seek(value)
            }
            Text {
                id: timeLabel
                anchors.verticalCenter: parent.verticalCenter
                font.pixelSize: 32
                color: "white"
                text: root.player ? root.timeText(root.player.position) + " / "
                                    + root.timeText(root.player.duration) : ""
            }
        }
    }
}
