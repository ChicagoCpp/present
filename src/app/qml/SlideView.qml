import QtQuick
import QtQuick.Window

// Renders the navigator's current slide on a 16:9 "page" that is scaled to fit
// (letterboxed on displays of other shapes), so layout is identical everywhere.
//
// The slide's template (navigator.look; see present::core::SlideTemplate)
// decides how it looks: background, decorations behind the content, the
// title, subtitle and body boxes, the content elements (capture, video,
// code), decorations over them, the footer, and the footer's chapter
// progress bar, drawn in that order.
//
// Positions and sizes are fractions of the page, the same units the slide
// model uses (present::core::PageRect): x = 0.5 is the page's horizontal
// middle. The page is drawn at 1920x1080 and scaled, so sizes are in those
// page pixels and scale with everything else.
Rectangle {
    id: root

    // A present::core::SlideNavigator, set from C++.
    property QtObject navigator: null
    // A present::capture::CaptureManager, set from C++ (optional).
    property QtObject capture: null
    // A present::media::VideoPlayer, set from C++ (optional).
    property QtObject player: null
    // A present::code::CodeLoader, set from C++ (optional).
    property QtObject codeLoader: null
    // The system's fixed-width font family, set from C++.
    property string monospaceFamily: "monospace"
    // A present::media::SoundEffects, set from C++ (optional): plays
    // transitions' sounds.
    property QtObject sounds: null
    // Off in the editor canvas while the show is up, so each sound plays once.
    property bool soundsEnabled: true
    readonly property QtObject activeSounds: soundsEnabled ? sounds : null

    function playSound(transition) {
        if (activeSounds && transition && transition.sound)
            activeSounds.play(transition.sound, transition.soundVolume ?? 1,
                              (transition.delayMs || 0) + (transition.soundDelayMs || 0))
    }

    readonly property var look: navigator ? navigator.look : ({})
    readonly property string fontFamily: look.fontFamily || ""
    readonly property var bulletLists: navigator ? navigator.bulletLists : []
    readonly property var impactLists: navigator ? navigator.impactLists : []
    readonly property var imageDisplays: navigator ? navigator.imageDisplays : []
    readonly property var webPages: navigator ? navigator.webPages : []
    // Set from C++: whether this build has Qt WebEngine (live web pages).
    property bool webEngineAvailable: false
    readonly property var pdfViews: navigator ? navigator.pdfViews : []
    // Set from C++: whether this build has Qt PDF, and the present::code::
    // DownloadCache that fetches PDFs given by URL.
    property bool pdfAvailable: false
    property QtObject downloads: null
    // A web page on the slide has the keyboard (the presenter clicked into
    // it to type): the show's single-key shortcuts stand aside.
    readonly property bool webHasKeyboard: {
        for (let item = Window.activeFocusItem; item; item = item.parent) {
            if (item.isWebSurface === true)
                return true
        }
        return false
    }

    readonly property bool showsCapture: navigator !== null && navigator.hasScreenCapture
    readonly property bool showsVideo: navigator !== null && navigator.hasVideo
    // Left edge (page fraction) of the leftmost element beside the body text; 1 = none.
    readonly property real elementsLeft: Math.min(showsCapture ? captureView.bounds.x : 1,
                                                  showsVideo ? videoView.bounds.x : 1)
    // The gap between body text and an element beside it, in page fractions.
    readonly property real captureGap: 0.035

    function boundsOf(box) {
        return box && box.bounds ? box.bounds : Qt.rect(0, 0, 0, 0)
    }

    color: "#202124"
    clip: true

    // ---- slide transitions ---------------------------------------------------
    // Moving forward onto a slide plays its entrance transition
    // (navigator.entranceTransition): the new slide fades in, or slides in
    // from an edge, over the one before. Going back, or jumping to an earlier
    // slide, cuts straight to it.
    property bool transitionsEnabled: true
    // The transition playing ("none" when none), and how far it has got (0 to 1).
    property string transitionKind: "none"
    property real transitionProgress: 1
    // For "split": where the old slide parts, from 0 (left edge) to 1.
    property real transitionSplitAt: 0.5
    // The slide shown before the latest change, and the one shown now, to
    // tell a move forward from anything else. Kept from currentChanged, which
    // the navigator also sends when slides are first added (navigated isn't).
    property int previousIndex: -1
    property int shownIndex: -1

    onNavigatorChanged: {
        shownIndex = navigator ? navigator.currentIndex : -1
        previousIndex = shownIndex
    }

    Connections {
        target: root.navigator
        function onCurrentChanged() {
            root.previousIndex = root.shownIndex
            root.shownIndex = root.navigator.currentIndex
            // navigated, if it comes, comes straight after in the same call;
            // after that, forget (e.g. a slide inserted above only shifts the
            // index, and the next step mustn't look like a move).
            Qt.callLater(root.forgetPrevious)
        }
        function onNavigated() { root.slideMoved() }
    }

    function forgetPrevious() { previousIndex = shownIndex }

    function slideMoved() {
        const forward = previousIndex >= 0 && shownIndex > previousIndex
        const moved = shownIndex !== previousIndex
        previousIndex = shownIndex // used up: a later step isn't a move
        if (!moved)
            return // a step within the slide, or the same slide edited
        if (entrance.running) {
            // Moved on mid-transition: the snapshot is out of date, so cut.
            entrance.stop()
            return
        }
        const transition = navigator.entranceTransition || {}
        // Typing is for text; a whole slide fades instead.
        const kind = transition.kind === "type" ? "fade" : (transition.kind || "none")
        if (!forward || !transitionsEnabled)
            return
        playSound(transition)
        if (kind === "none")
            return
        // Freeze the snapshot before the new slide is drawn: this runs before
        // the next frame, so it still holds the slide we're leaving.
        lastPage.live = false
        entrancePause.duration = Math.max(0, transition.delayMs || 0)
        entranceMove.duration = Math.max(1, transition.durationMs || 500)
        transitionSplitAt = Math.max(0, Math.min(1, transition.splitAt ?? 0.5))
        entranceMove.easing.type = kind === "fade" ? Easing.InOutQuad
                                 : kind === "split" ? Easing.InOutCubic
                                 : kind === "slam" ? Easing.InQuad
                                 : kind === "pop" ? Easing.OutBack : Easing.OutCubic
        transitionKind = kind
        transitionProgress = 0
        entrance.start()
    }

    SequentialAnimation {
        id: entrance
        PauseAnimation { id: entrancePause }
        NumberAnimation {
            id: entranceMove
            target: root
            property: "transitionProgress"
            from: 0
            to: 1
        }
        onRunningChanged: {
            if (!running) {
                root.transitionKind = "none"
                root.transitionProgress = 1
                lastPage.live = true
            }
        }
    }

    // The page as last drawn, behind the stage (so normally hidden by it).
    // Kept up to date until a transition freezes it, then shown as the old
    // slide while the new one comes in over it.
    ShaderEffectSource {
        id: lastPage
        visible: root.transitionsEnabled
        sourceItem: page
        live: true
        x: page.x
        y: page.y
        width: page.width
        height: page.height
        scale: page.scale
        // The size it's shown at, not the page's 1920x1080.
        textureSize: Qt.size(Math.max(1, Math.ceil(page.width * page.scale * Screen.devicePixelRatio)),
                             Math.max(1, Math.ceil(page.height * page.scale * Screen.devicePixelRatio)))
    }

    // The page, on a stage that an entrance transition moves or fades.
    Item {
        id: stage
        anchors.fill: parent
        opacity: root.transitionKind === "fade" ? root.transitionProgress
               : root.transitionKind === "slam" || root.transitionKind === "pop"
                 ? Math.min(1, root.transitionProgress * 2.5) : 1
        // Slam: down from bigger; pop: up from smaller, past full size.
        scale: root.transitionKind === "slam" ? 1 + 0.6 * (1 - root.transitionProgress)
             : root.transitionKind === "pop" ? 0.4 + 0.6 * root.transitionProgress : 1
        transform: Translate {
            readonly property real away: 1 - root.transitionProgress
            x: root.transitionKind === "left" ? -away * root.width
             : root.transitionKind === "right" ? away * root.width : 0
            y: root.transitionKind === "top" ? -away * root.height
             : root.transitionKind === "bottom" ? away * root.height : 0
        }

        Rectangle {
            id: page
            width: 1920
            height: 1080
            anchors.centerIn: parent
            scale: Math.min(root.width / width, root.height / height)
            clip: true

            readonly property var background: root.look.background || ({})
            color: background.color || "white"
            gradient: background.gradientTo ? pageGradient : null

            Gradient {
                id: pageGradient
                orientation: page.background.gradientHorizontal ? Gradient.Horizontal : Gradient.Vertical
                GradientStop { position: 0; color: page.background.color || "white" }
                GradientStop { position: 1; color: page.background.gradientTo || "white" }
            }

            Image {
                anchors.fill: parent
                visible: !!page.background.image
                source: page.background.image || ""
                opacity: page.background.imageOpacity === undefined ? 1 : page.background.imageOpacity
                fillMode: page.background.imageFit === "stretch" ? Image.Stretch
                        : page.background.imageFit === "contain" ? Image.PreserveAspectFit
                        : page.background.imageFit === "tile" ? Image.Tile : Image.PreserveAspectCrop
                asynchronous: true
                // Decoded at the size it's shown (with the fill mode, so a
                // cropped one still covers), not its own: a 7000 px photo
                // would otherwise take ~110 MB and long enough to decode that
                // a slide fading in would start without it. Tiles keep theirs.
                sourceSize: page.background.imageFit === "tile" ? undefined
                          : Qt.size(Math.ceil(page.width * shownScale), Math.ceil(page.height * shownScale))
                readonly property real shownScale: Math.max(1, Math.ceil(page.scale * Screen.devicePixelRatio * 4) / 4)
            }

            // ---- decorations behind the content ----------------------------------
            Repeater {
                model: root.look.decorations || []
                delegate: Decoration {
                    required property var modelData
                    decoration: modelData
                    pageWidth: page.width
                    pageHeight: page.height
                    fallbackFamily: root.fontFamily
                }
            }

            // ---- the slide's text -------------------------------------------------
            SlideText {
                readonly property rect box: root.boundsOf(root.look.title)
                visible: !!root.look.title && root.look.title.visible && text.length > 0
                x: box.x * page.width
                y: box.y * page.height
                width: box.width * page.width
                height: box.height * page.height
                textStyle: root.look.title ? root.look.title.style : ({})
                text: root.navigator ? root.navigator.title : ""
            }
            SlideText {
                readonly property rect box: root.boundsOf(root.look.subtitle)
                visible: !!root.look.subtitle && root.look.subtitle.visible && text.length > 0
                x: box.x * page.width
                y: box.y * page.height
                width: box.width * page.width
                height: box.height * page.height
                textStyle: root.look.subtitle ? root.look.subtitle.style : ({})
                text: root.navigator ? root.navigator.subtitle : ""
            }
            SlideText {
                readonly property rect box: root.boundsOf(root.look.body)
                visible: !!root.look.body && root.look.body.visible && text.length > 0
                x: box.x * page.width
                y: box.y * page.height
                // Beside a live capture or video, stop just short of its left edge.
                width: (root.elementsLeft > box.x
                        ? Math.max(0, Math.min(box.width, root.elementsLeft - root.captureGap - box.x))
                        : box.width) * page.width
                height: box.height * page.height
                textStyle: root.look.body ? root.look.body.style : ({})
                text: root.navigator ? root.navigator.body : ""
            }

            // Bulleted lists; by position, so a list's view (and its transitions)
            // survives the data refreshing at each step.
            Repeater {
                model: root.bulletLists.length
                delegate: BulletListView {
                    required property int index
                    list: root.bulletLists[index] ?? ({})
                    navigator: root.navigator
                    sounds: root.activeSounds
                    pageWidth: page.width
                    pageHeight: page.height
                }
            }

            // Image displays: the latest revealed bullet's picture, changing as
            // bullets come in; by position, like the lists.
            Repeater {
                model: root.imageDisplays.length
                delegate: ImageDisplayView {
                    required property int index
                    display: root.imageDisplays[index] ?? ({})
                    navigator: root.navigator
                    pageWidth: page.width
                    pageHeight: page.height
                }
            }

            // ---- the slide's elements --------------------------------------------
            LiveCapture {
                id: captureView
                // Placement from the slide, in page fractions.
                readonly property rect bounds: root.navigator ? root.navigator.screenCaptureBounds
                                                              : Qt.rect(0, 0, 0, 0)
                visible: root.showsCapture
                capture: root.capture
                description: root.navigator ? root.navigator.screenCaptureDescription : ""
                x: bounds.x * page.width
                y: bounds.y * page.height
                width: bounds.width * page.width
                height: bounds.height * page.height
            }

            VideoClip {
                id: videoView
                // Placement from the slide, in page fractions.
                readonly property rect bounds: root.navigator ? root.navigator.videoBounds
                                                              : Qt.rect(0, 0, 0, 0)
                visible: root.showsVideo
                player: root.player
                x: bounds.x * page.width
                y: bounds.y * page.height
                width: bounds.width * page.width
                height: bounds.height * page.height
            }

            // Code listings, drawn in order (later ones on top).
            Repeater {
                model: root.navigator ? root.navigator.codeCount : 0
                delegate: CodeView {
                    required property int index
                    navigator: root.navigator
                    loader: root.codeLoader
                    elementIndex: index
                    monospaceFamily: root.monospaceFamily
                    x: listingBounds.x * page.width
                    y: listingBounds.y * page.height
                    width: listingBounds.width * page.width
                    height: listingBounds.height * page.height
                }
            }

            // Live web pages (e.g. Compiler Explorer); by position, so a page
            // isn't reloaded when the data refreshes at a step.
            Repeater {
                model: root.webPages.length
                delegate: WebPageView {
                    required property int index
                    webPage: root.webPages[index] ?? ({})
                    engineAvailable: root.webEngineAvailable
                    pageWidth: page.width
                    pageHeight: page.height
                }
            }

            // PDF documents; by position, so a document isn't reopened at a step.
            Repeater {
                model: root.pdfViews.length
                delegate: PdfPageView {
                    required property int index
                    pdf: root.pdfViews[index] ?? ({})
                    rendererAvailable: root.pdfAvailable
                    downloads: root.downloads
                    navigator: root.navigator
                    pageWidth: page.width
                    pageHeight: page.height
                }
            }

            // Impact lists: items landing over the rest of the content.
            Repeater {
                model: root.impactLists.length
                delegate: ImpactListView {
                    required property int index
                    list: root.impactLists[index] ?? ({})
                    navigator: root.navigator
                    sounds: root.activeSounds
                    pageWidth: page.width
                    pageHeight: page.height
                }
            }

            // ---- decorations over the content --------------------------------------
            Repeater {
                model: root.look.overlays || []
                delegate: Decoration {
                    required property var modelData
                    decoration: modelData
                    pageWidth: page.width
                    pageHeight: page.height
                    fallbackFamily: root.fontFamily
                }
            }

            // ---- footer ------------------------------------------------------------
            Item {
                id: footer
                readonly property var info: root.look.footer || ({})
                readonly property rect box: root.boundsOf(info)
                visible: !!info.visible
                x: box.x * page.width
                y: box.y * page.height
                width: box.width * page.width
                height: box.height * page.height

                readonly property var style: info.style || ({})
                readonly property var backdrop: style.backdrop || ({})

                // One backdrop for the whole band; when it hugs the text instead,
                // each part draws its own.
                TextBackdrop {
                    readonly property real pad: footer.backdrop.padding || 0
                    visible: !!footer.backdrop.color && !footer.backdrop.fitToText
                    backdrop: footer.backdrop
                    x: -pad
                    y: -pad
                    width: parent.width + 2 * pad
                    height: parent.height + 2 * pad
                }

                Repeater {
                    model: ["left", "center", "right"]
                    delegate: SlideText {
                        required property string modelData
                        anchors.fill: parent
                        text: footer.info[modelData] || ""
                        textStyle: Object.assign({}, footer.style, {
                            align: modelData,
                            backdrop: footer.backdrop.fitToText ? footer.backdrop : {}
                        })
                        wrapMode: Text.NoWrap
                    }
                }
            }

            // ---- chapter progress ---------------------------------------------------
            // A bar in the chapter's colour, filled from the left as far as the
            // show has got through the chapter (navigator.chapter.fraction). It
            // grows step by step within a chapter, and starts afresh, in the
            // next chapter's colour, when the show enters another.
            Item {
                id: chapterBar
                readonly property var info: (root.look.footer || {}).chapterBar || ({})
                readonly property var chapter: root.navigator ? root.navigator.chapter : ({})
                readonly property rect box: root.boundsOf(info)
                visible: footer.visible && !!info.visible && (chapter.number || 0) > 0
                x: box.x * page.width
                y: box.y * page.height
                width: box.width * page.width
                height: box.height * page.height
                opacity: info.opacity === undefined ? 1 : info.opacity

                // How much is filled now (0 to 1), and in which chapter.
                property real shown: 0
                property int shownChapter: 0

                function follow() {
                    const to = chapter.fraction || 0
                    const sameChapter = (chapter.number || 0) === shownChapter
                    grow.stop()
                    if (sameChapter && (info.animationMs || 0) > 0 && to !== shown) {
                        grow.from = shown
                        grow.to = to
                        grow.duration = info.animationMs
                        grow.start()
                    } else {
                        shown = to
                    }
                    shownChapter = chapter.number || 0
                }
                onChapterChanged: follow()
                Component.onCompleted: follow()

                NumberAnimation {
                    id: grow
                    target: chapterBar
                    property: "shown"
                    easing.type: Easing.OutCubic
                }

                Rectangle {
                    anchors.fill: parent
                    visible: !!chapterBar.info.trackColor
                    color: chapterBar.info.trackColor || "transparent"
                    radius: chapterBar.info.cornerRadius || 0
                }
                Rectangle {
                    width: chapterBar.shown * parent.width
                    height: parent.height
                    color: chapterBar.chapter.color || "transparent"
                    radius: chapterBar.info.cornerRadius || 0
                }
            }
        }
    }

    // ---- split ---------------------------------------------------------------
    // The "split" entrance: the new slide stays still on the stage, and the
    // old one (the frozen snapshot, lastPage) is drawn over it in two halves
    // that part at transitionSplitAt, each moving out past its own edge of
    // the view, like curtains opening.
    Item {
        id: split
        anchors.fill: parent
        visible: root.transitionKind === "split"

        // Where the page is drawn in the view (it's scaled about its centre).
        readonly property real pageW: page.width * page.scale
        readonly property real pageH: page.height * page.scale
        readonly property real pageX: (root.width - pageW) / 2
        readonly property real pageY: (root.height - pageH) / 2
        readonly property real at: root.transitionSplitAt * pageW
        readonly property real progress: root.transitionProgress

        // Each half clips the whole snapshot to its side; the snapshot sits
        // at the page's place inside it.
        Item {
            x: split.pageX - split.progress * (split.pageX + split.at)
            y: split.pageY
            width: split.at
            height: split.pageH
            clip: true
            ShaderEffect {
                width: split.pageW
                height: split.pageH
                property var source: lastPage
            }
        }
        Item {
            x: split.pageX + split.at + split.progress * (split.pageX + split.pageW - split.at)
            y: split.pageY
            width: split.pageW - split.at
            height: split.pageH
            clip: true
            ShaderEffect {
                x: -split.at
                width: split.pageW
                height: split.pageH
                property var source: lastPage
            }
        }
    }

    // ---- chapter index ---------------------------------------------------------
    // The chapter's list of slides (navigator.chapterIndex), above the page
    // rather than on it: the stage's transitions move slides under it while it
    // stays put, gliding between its places and from entry to entry.
    Item {
        width: page.width
        height: page.height
        anchors.centerIn: parent
        scale: page.scale

        ChapterIndexView {
            anchors.fill: parent
            index: root.navigator ? root.navigator.chapterIndex : ({})
            navigator: root.navigator
            animate: root.transitionsEnabled
            pageWidth: page.width
            pageHeight: page.height
            fallbackFamily: root.fontFamily
        }
    }
}
