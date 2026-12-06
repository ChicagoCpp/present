import QtQuick
import Present.Text

// A bulleted list (present::core::BulletList; a map from navigator.bulletLists).
// Each bullet appears at its step with its transition (fade, slide in from an
// edge, slam, pop, or typed in), and its sound if it has one, and stays. Space for bullets yet to come is kept, so
// nothing moves as they appear. A list taller than its box shrinks to fit.
//
// Transitions play only when the presenter steps forward; going back, or
// arriving at a slide, shows each bullet as it is at that step at once.
Item {
    id: root

    property var list: ({})
    property QtObject navigator: null
    // A present::media::SoundEffects for transitions' sounds; null: silent.
    property QtObject sounds: null
    property real pageWidth: 1920
    property real pageHeight: 1080

    readonly property rect bounds: list.bounds || Qt.rect(0, 0, 0, 0)
    readonly property var textStyle: list.style || ({})
    readonly property var items: list.items || []
    readonly property var markers: list.markers && list.markers.length > 0 ? list.markers : ["•"]
    readonly property real fontSize: textStyle.size || 56
    readonly property string family: textStyle.fontFamily ? textStyle.fontFamily : Qt.application.font.family
    readonly property color textColor: textStyle.color || "black"

    x: bounds.x * pageWidth
    y: bounds.y * pageHeight
    width: bounds.width * pageWidth
    height: bounds.height * pageHeight

    // Where the presenter was, to tell a step forward from anything else.
    property int lastSlide: -1
    property int lastStepIndex: 0

    function shownAt(info) {
        return root.navigator !== null && (info.step || 0) <= root.navigator.step
    }

    function update() {
        const nav = root.navigator
        const forward = nav !== null && nav.currentIndex === lastSlide && nav.stepIndex > lastStepIndex
        lastSlide = nav ? nav.currentIndex : -1
        lastStepIndex = nav ? nav.stepIndex : 0
        for (let i = 0; i < repeater.count; ++i) {
            const bullet = repeater.itemAt(i)
            if (bullet)
                bullet.show(shownAt(bullet.info), forward)
        }
    }

    Connections {
        target: root.navigator
        function onStepChanged() { root.update() }
    }
    Component.onCompleted: update()

    // The bullet text's look: the list's style, overridden by any markup in the text.
    component BulletText: Text {
        textFormat: Text.RichText
        wrapMode: Text.Wrap
        font.family: root.family
        font.pixelSize: root.fontSize
        font.bold: !!root.textStyle.bold
        font.italic: !!root.textStyle.italic
        font.capitalization: root.textStyle.uppercase ? Font.AllUppercase : Font.MixedCase
        font.letterSpacing: root.textStyle.letterSpacing || 0
        lineHeight: root.textStyle.lineHeight || 1
        color: root.textColor
        horizontalAlignment: root.textStyle.align === "center" ? Text.AlignHCenter
                           : root.textStyle.align === "right" ? Text.AlignRight : Text.AlignLeft
    }

    Column {
        id: column
        width: root.width
        spacing: root.fontSize * (root.list.spacing === undefined ? 0.4 : root.list.spacing)
        transformOrigin: Item.TopLeft
        scale: height > root.height && height > 0 ? root.height / height : 1

        // Rows by position: while the number of bullets stays the same, the
        // rows stay too, so a refresh of the data doesn't cut a transition short.
        Repeater {
            id: repeater
            model: root.items.length

            delegate: Item {
                id: bullet
                required property int index
                readonly property var info: root.items[index] ?? ({})
                readonly property var transition: info.transition || ({})
                // Split is for whole slides; a bullet fades in instead.
                readonly property string kind: transition.kind === "split" ? "fade" : (transition.kind || "none")
                readonly property int level: info.level || 0
                readonly property real indent:
                    level * root.fontSize * (root.list.indent === undefined ? 1.5 : root.list.indent)
                readonly property real textX: indent + root.fontSize * 1.2

                // Through a fade or slide: 0 at the start, 1 when done.
                property real progress: 1
                // While typing: the characters shown so far; -1 when not typing.
                property int typed: -1
                property bool shown: true

                // Off the page, wherever the list sits (the column may be scaled down).
                readonly property real away: (1 - progress) * 1.2 / Math.max(0.1, column.scale)

                width: column.width
                height: Math.max(marker.implicitHeight, sizing.implicitHeight)
                // Hidden bullets keep their room, so the list's size (and its
                // fit-to-box scale) stays put as bullets arrive.
                opacity: !shown ? 0 : kind === "fade" ? progress
                       : kind === "slam" || kind === "pop" ? Math.min(1, progress * 2.5) : 1
                // Slam: down from bigger; pop: up from smaller, past full size.
                // About the marker, so the bullet lands in its place.
                transformOrigin: Item.Left
                scale: kind === "slam" ? 1 + 1.5 * (1 - progress)
                     : kind === "pop" ? 0.3 + 0.7 * progress : 1
                transform: Translate {
                    x: bullet.kind === "left" ? -bullet.away * root.pageWidth
                     : bullet.kind === "right" ? bullet.away * root.pageWidth : 0
                    y: bullet.kind === "top" ? -bullet.away * root.pageHeight
                     : bullet.kind === "bottom" ? bullet.away * root.pageHeight : 0
                }

                Text {
                    id: marker
                    x: bullet.indent
                    text: root.markers[Math.min(bullet.level, root.markers.length - 1)]
                    font.family: root.family
                    font.pixelSize: root.fontSize
                    font.bold: !!root.textStyle.bold
                    lineHeight: root.textStyle.lineHeight || 1
                    color: root.list.markerColor || root.textColor
                }
                // The whole text, laid out but not drawn: sizes the row, so it
                // doesn't grow as text is typed in.
                BulletText {
                    id: sizing
                    x: bullet.textX
                    width: bullet.width - x
                    opacity: 0
                    text: bullet.info.text || ""
                }
                BulletText {
                    x: bullet.textX
                    width: bullet.width - x
                    text: bullet.typed < 0 ? (bullet.info.text || "")
                                           : Markup.visiblePrefix(bullet.info.text || "", bullet.typed)
                }

                SequentialAnimation {
                    id: reveal
                    PauseAnimation { duration: Math.max(0, bullet.transition.delayMs || 0) }
                    NumberAnimation {
                        target: bullet
                        property: "progress"
                        from: 0
                        to: 1
                        duration: Math.max(1, bullet.transition.durationMs || 500)
                        easing.type: bullet.kind === "slam" ? Easing.InQuad
                                   : bullet.kind === "pop" ? Easing.OutBack : Easing.OutCubic
                    }
                }
                SequentialAnimation {
                    id: typing
                    PauseAnimation { duration: Math.max(0, bullet.transition.delayMs || 0) }
                    NumberAnimation {
                        id: typingCharacters
                        target: bullet
                        property: "typed"
                        from: 0
                    }
                    ScriptAction { script: bullet.typed = -1 }
                }

                // Shows or hides the bullet; plays its transition if it's
                // appearing and `animate` (a step forward).
                function show(on, animate) {
                    reveal.stop()
                    typing.stop()
                    const appearing = on && !shown
                    shown = on
                    progress = 1
                    typed = -1
                    if (!appearing || !animate)
                        return
                    if (root.sounds && transition.sound)
                        root.sounds.play(transition.sound, transition.soundVolume ?? 1,
                                         (transition.delayMs || 0) + (transition.soundDelayMs || 0))
                    if (kind === "type") {
                        const length = Markup.visibleLength(info.text || "")
                        const speed = Math.max(1, transition.charactersPerSecond || 30)
                        typingCharacters.to = length
                        typingCharacters.duration = Math.max(1, length / speed * 1000)
                        typed = 0
                        typing.start()
                    } else if (kind !== "none") {
                        progress = 0
                        reveal.start()
                    }
                }

                Component.onCompleted: show(root.shownAt(info), false)
            }
        }
    }
}
