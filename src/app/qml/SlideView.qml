import QtQuick

// Renders the navigator's current slide on a 16:9 "page" that is scaled to fit
// (letterboxed on displays of other shapes), so layout is identical everywhere.
//
// The slide's template (navigator.look; see present::core::SlideTemplate)
// decides how it looks: background, decorations behind the content, the
// title, subtitle and body boxes, the content elements (capture, video,
// code), decorations over them, and the footer, drawn in that order.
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

    readonly property var look: navigator ? navigator.look : ({})
    readonly property string fontFamily: look.fontFamily || ""
    readonly property var bulletLists: navigator ? navigator.bulletLists : []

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
    }
}
