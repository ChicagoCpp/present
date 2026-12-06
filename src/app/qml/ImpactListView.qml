import QtQuick

// An impact list (present::core::ImpactList; a map from navigator.impactLists):
// items that land on the page one step at a time, each where its placement
// says (centre, rotation, scale), drawn by its item template (ItemCard), with
// its transition and, if it has one, its sound. Later items land on top.
//
// As with bulleted lists, transitions (and sounds) play only when the
// presenter steps forward; going back, or arriving at the slide, shows each
// item as it is at that step at once.
Item {
    id: root

    property var list: ({})
    property QtObject navigator: null
    // A present::media::SoundEffects; null: silent (e.g. the editor while the
    // show is up, so each sound is heard once).
    property QtObject sounds: null
    property real pageWidth: 1920
    property real pageHeight: 1080

    readonly property var items: list.items || []

    width: pageWidth
    height: pageHeight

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
            const item = repeater.itemAt(i)
            if (item)
                item.show(shownAt(item.info), forward)
        }
    }

    // Decode the sounds now, so the first one lands on time.
    function preloadSounds() {
        if (!root.sounds)
            return
        for (let i = 0; i < items.length; ++i) {
            const t = items[i].transition || {}
            if (t.sound)
                root.sounds.preload(t.sound)
        }
    }
    onItemsChanged: preloadSounds()
    onSoundsChanged: preloadSounds()

    Connections {
        target: root.navigator
        function onStepChanged() { root.update() }
    }
    Component.onCompleted: update()

    // Items by position, so a refresh of the data doesn't cut a landing short.
    Repeater {
        id: repeater
        model: root.items.length

        delegate: Item {
            id: item
            required property int index
            readonly property var info: root.items[index] ?? ({})
            readonly property var transition: info.transition || ({})
            // Typing is for text; a whole item fades instead.
            // Typing is for text, and split for whole slides: both fade here.
            readonly property string kind: transition.kind === "type" || transition.kind === "split"
                                           ? "fade" : (transition.kind || "none")

            // Through its landing: 0 at the start, 1 when done (past 1 for a
            // pop's overshoot).
            property real progress: 1
            // A slam's jolt as it lands: 0 to 1 and back.
            property real jolt: 0
            property bool shown: true

            readonly property real away: 1 - progress
            // Slam: from far bigger, as if dropped from above the page. Pop:
            // from small, past full size, and back.
            readonly property real entranceScale: kind === "slam" ? 1 + 2.2 * away
                                                : kind === "pop" ? 0.25 + 0.75 * progress : 1
            readonly property real entranceOpacity: kind === "slam" ? Math.min(1, progress * 2.5)
                                                  : kind === "pop" ? Math.min(1, progress * 3)
                                                  : kind === "fade" ? progress : 1

            z: index
            width: card.width
            height: card.height
            x: (info.x || 0) * root.pageWidth - width / 2
            y: (info.y || 0) * root.pageHeight - height / 2
            rotation: info.rotation || 0
            scale: (info.scale || 1) * entranceScale * (1 - 0.05 * jolt)
            opacity: shown ? entranceOpacity : 0
            transform: Translate {
                x: item.kind === "left" ? -item.away * root.pageWidth
                 : item.kind === "right" ? item.away * root.pageWidth : 0
                y: item.kind === "top" ? -item.away * root.pageHeight
                 : item.kind === "bottom" ? item.away * root.pageHeight : 0
            }

            ItemCard {
                id: card
                card: item.info.card || ({})
            }

            SequentialAnimation {
                id: landing
                PauseAnimation { duration: Math.max(0, item.transition.delayMs || 0) }
                NumberAnimation {
                    target: item
                    property: "progress"
                    from: 0
                    to: 1
                    duration: Math.max(1, item.transition.durationMs || 400)
                    // A slam speeds up into the page and stops dead; a pop
                    // overshoots; the rest ease out.
                    easing.type: item.kind === "slam" ? Easing.InQuad
                               : item.kind === "pop" ? Easing.OutBack : Easing.OutCubic
                    easing.overshoot: 2.2
                }
                SequentialAnimation {
                    // Only a slam jolts.
                    NumberAnimation {
                        target: item; property: "jolt"; from: 0
                        to: item.kind === "slam" ? 1 : 0
                        duration: item.kind === "slam" ? 50 : 0
                        easing.type: Easing.OutQuad
                    }
                    NumberAnimation {
                        target: item; property: "jolt"; to: 0
                        duration: item.kind === "slam" ? 160 : 0
                        easing.type: Easing.OutBack
                    }
                }
            }

            // Shows or hides the item; plays its landing (and sound) if it's
            // appearing and `animate` (a step forward).
            function show(on, animate) {
                landing.stop()
                const appearing = on && !shown
                shown = on
                progress = 1
                jolt = 0
                if (!appearing || !animate)
                    return
                if (root.sounds && transition.sound)
                    root.sounds.play(transition.sound, transition.soundVolume ?? 1,
                                     (transition.delayMs || 0) + (transition.soundDelayMs || 0))
                if (kind !== "none") {
                    progress = 0
                    landing.start()
                }
            }

            Component.onCompleted: show(root.shownAt(info), false)
        }
    }
}
