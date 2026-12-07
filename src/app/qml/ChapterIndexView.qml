import QtQuick

// A chapter's index (navigator.chapterIndex; see present::core::ChapterIndex):
// the chapter's slides listed, the one shown highlighted in the chapter's
// colour, so the audience keeps its place in the topic.
//
// SlideView draws it above the page, not on it, so it stays still while the
// slides change under it. Between two slides of its chapter it glides to its
// new place and size (large on the index slide, a column on the others) and
// the highlight glides to the new entry, both ways: it's continuity, not an
// entrance. Moving forward into the chapter fades it in, and out of it fades
// it out; going back cuts, like the slides do.
//
// It animates imperatively rather than with Behaviors, so a step within a
// slide (which refreshes the navigator's maps) doesn't disturb a glide.
Item {
    id: root

    // navigator.chapterIndex: bounds, style, highlightColor,
    // highlightTextColor, cornerRadius, panel, animationMs, entries, current,
    // opening, chapter. Empty: none.
    property var index: ({})
    property QtObject navigator: null
    // Off: no fades or glides (e.g. a view that cuts everywhere).
    property bool animate: true
    property real pageWidth: 1920
    property real pageHeight: 1080
    property string fallbackFamily: ""

    // What's drawn now, in page pixels, moving toward the index's values.
    property real boxX: 0
    property real boxY: 0
    property real boxW: 0
    property real boxH: 0
    property real fontSize: 30
    // The highlighted row; fractional while it glides.
    property real highlightAt: 0

    property var entries: []
    property int current: -1
    property var textStyle: ({})
    property var panel: ({})
    property string highlightColor: "transparent"
    property string highlightTextColor: "white"
    property real cornerRadius: 0

    // Which chapter's index is up (0: none), and the slide it was last on.
    property int shownChapter: 0
    property int lastSlide: -1
    property string lastKey: ""

    opacity: 0
    visible: opacity > 0

    onIndexChanged: apply()
    Component.onCompleted: apply()

    function apply() {
        const ix = index || {}
        const slide = navigator ? navigator.currentIndex : -1
        const key = JSON.stringify(ix) + "@" + slide
        if (key === lastKey)
            return // e.g. a step on the same slide
        lastKey = key

        const forward = lastSlide >= 0 && slide > lastSlide
        const moved = slide !== lastSlide
        lastSlide = slide
        const has = (ix.chapter || 0) > 0 && (ix.entries || []).length > 0

        if (!has) {
            glide.stop()
            if (shownChapter > 0 && forward && animate)
                fadeTo(0, 400)
            else {
                fade.stop()
                opacity = 0
            }
            shownChapter = 0
            return
        }

        const b = ix.bounds || Qt.rect(0, 0, 0, 0)
        const to = {
            x: b.x * pageWidth, y: b.y * pageHeight,
            w: b.width * pageWidth, h: b.height * pageHeight,
            size: (ix.style || {}).size || 30,
            at: ix.current >= 0 ? ix.current : root.highlightAt
        }
        const sameChapter = ix.chapter === shownChapter && opacity > 0
        const wasHighlighted = current >= 0

        entries = ix.entries
        textStyle = ix.style || {}
        panel = ix.panel || {}
        highlightColor = ix.highlightColor || "transparent"
        highlightTextColor = ix.highlightTextColor || "white"
        cornerRadius = ix.cornerRadius || 0
        current = ix.current
        shownChapter = ix.chapter

        glide.stop()
        if (sameChapter && moved && animate && (ix.animationMs || 0) > 0) {
            // From nothing highlighted (the index slide), the highlight
            // appears at its entry rather than sliding in from the top.
            if (!wasHighlighted)
                highlightAt = to.at
            glideX.to = to.x
            glideY.to = to.y
            glideW.to = to.w
            glideH.to = to.h
            glideSize.to = to.size
            glideAt.to = to.at
            for (const a of [glideX, glideY, glideW, glideH, glideSize, glideAt])
                a.duration = ix.animationMs
            glide.start()
        } else {
            boxX = to.x
            boxY = to.y
            boxW = to.w
            boxH = to.h
            fontSize = to.size
            highlightAt = to.at
        }
        if (!sameChapter) {
            if (forward && animate)
                fadeTo(1, 400)
            else {
                fade.stop()
                opacity = 1
            }
        }
    }

    function fadeTo(value, ms) {
        fade.stop()
        fade.to = value
        fade.duration = ms
        fade.start()
    }

    NumberAnimation { id: fade; target: root; property: "opacity"; easing.type: Easing.InOutQuad }

    ParallelAnimation {
        id: glide
        NumberAnimation { id: glideX; target: root; property: "boxX"; easing.type: Easing.InOutCubic }
        NumberAnimation { id: glideY; target: root; property: "boxY"; easing.type: Easing.InOutCubic }
        NumberAnimation { id: glideW; target: root; property: "boxW"; easing.type: Easing.InOutCubic }
        NumberAnimation { id: glideH; target: root; property: "boxH"; easing.type: Easing.InOutCubic }
        NumberAnimation { id: glideSize; target: root; property: "fontSize"; easing.type: Easing.InOutCubic }
        NumberAnimation { id: glideAt; target: root; property: "highlightAt"; easing.type: Easing.InOutCubic }
    }

    // ---- drawing ---------------------------------------------------------------
    Item {
        id: box
        x: root.boxX
        y: root.boxY
        width: root.boxW
        height: root.boxH

        readonly property real pad: panelBox.shown ? (root.panel.padding || 0) : 0
        // Rows share the height, but no taller than suits the text, so a
        // short list sits at the top rather than spreading out.
        readonly property real rowHeight:
            Math.min((height - 2 * pad) / Math.max(1, root.entries.length), root.fontSize * 1.9)

        // Behind the list, hugging its rows; its padding is inside the box.
        Rectangle {
            id: panelBox
            width: parent.width
            height: Math.min(parent.height, root.entries.length * box.rowHeight + 2 * box.pad)
            readonly property bool shown: !!root.panel.color
            visible: shown
            color: root.panel.color || "transparent"
            opacity: root.panel.opacity === undefined ? 1 : root.panel.opacity
            radius: root.panel.cornerRadius || 0
            border.color: root.panel.borderColor || "transparent"
            border.width: root.panel.borderColor ? (root.panel.borderWidth || 0) : 0
        }

        Item {
            id: list
            anchors.fill: parent
            anchors.margins: box.pad

            readonly property real rowHeight: box.rowHeight
            readonly property real inset: root.fontSize * 0.5

            Rectangle {
                y: root.highlightAt * list.rowHeight
                width: list.width
                height: list.rowHeight
                radius: root.cornerRadius
                color: root.highlightColor
                opacity: root.current >= 0 ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 250 } }
            }

            Repeater {
                model: root.entries.length
                delegate: Text {
                    required property int index
                    readonly property bool isCurrent: index === root.current

                    x: list.inset
                    y: index * list.rowHeight
                    width: list.width - 2 * list.inset
                    height: list.rowHeight
                    verticalAlignment: Text.AlignVCenter
                    text: root.entries[index] ?? ""
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    font.family: root.textStyle.fontFamily ? root.textStyle.fontFamily
                               : root.fallbackFamily ? root.fallbackFamily : Qt.application.font.family
                    font.pixelSize: Math.max(1, root.fontSize)
                    // Long titles shrink to the column's width before eliding.
                    fontSizeMode: Text.HorizontalFit
                    minimumPixelSize: Math.max(1, root.fontSize * 0.6)
                    font.bold: !!root.textStyle.bold || isCurrent
                    font.italic: !!root.textStyle.italic
                    color: isCurrent ? root.highlightTextColor : (root.textStyle.color || "black")
                    Behavior on color { ColorAnimation { duration: 250 } }
                }
            }
        }
    }
}
