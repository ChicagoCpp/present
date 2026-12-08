import QtQuick
import QtQuick.Pdf

// Draws a PDF view's page, or the part of it the step asks for, filling this
// item (PdfPageView.qml puts it inside the frame). Only built with Qt PDF.
//
// Where the page goes: the region is scaled to fit the box whole, or, for a
// "fit width" part, to the box's width from the region's top, clamped so the
// view stops at the page's bottom. On a step forward, a move within the same
// page pans and zooms there; another page comes in with the view's
// transition (fade, slide in from a side, or pop). Going back, arriving, or
// a resize cuts, as everywhere else.
//
// PDFium renders a page in the background, and an image being re-rendered
// shows nothing meanwhile, so a sheet on screen is never re-rendered: each
// new page, or a sharper copy after a zoom, renders on the hidden sheet and
// takes over once it's ready.
Item {
    id: root

    property string source: ""
    property var pdf: ({})
    property QtObject navigator: null

    // For the caption.
    readonly property int pageCount: doc.status === PdfDocument.Ready ? doc.pageCount : 0
    readonly property string title: doc.title
    readonly property string problem: doc.status === PdfDocument.Error
                                      ? qsTr("Can't open the document: %1").arg(doc.error) : ""

    // What the step asks for. Functions, not bindings: onPdfChanged can run
    // before bindings on pdf have caught up, and would show the step before.
    function pageIndex() { return Math.min(Math.max(0, (pdf.page || 1) - 1), Math.max(0, doc.pageCount - 1)) }
    function region() { return pdf.region || Qt.rect(0, 0, 1, 1) }
    function transition() { return pdf.transition || ({}) }

    clip: true

    PdfDocument {
        id: doc
        source: root.source ? root.source : ""
        onStatusChanged: if (status === PdfDocument.Ready) Qt.callLater(root.show, false)
    }

    // ---- telling a step forward from anything else --------------------------------
    // Where the presenter was when this last looked; pdf changes at every step.
    property int lastSlide: -1
    property int lastStepIndex: 0
    onPdfChanged: {
        const nav = navigator
        const forward = nav !== null && nav.currentIndex === lastSlide && nav.stepIndex > lastStepIndex
        lastSlide = nav ? nav.currentIndex : -1
        lastStepIndex = nav ? nav.stepIndex : 0
        show(forward)
    }
    onWidthChanged: Qt.callLater(show, false)
    onHeightChanged: Qt.callLater(show, false)

    // ---- where a page goes ------------------------------------------------------------
    /// {x, y, width, height} of the whole page `index`, so that `area` of it
    /// fills this box as described above.
    function placement(index, area, wide) {
        const points = doc.pagePointSize(index)
        if (!points || points.width <= 0 || points.height <= 0 || width <= 0 || height <= 0)
            return null
        const pw = points.width
        const ph = points.height
        const areaWidth = Math.max(area.width, 0.01) * pw
        if (wide) {
            const s = width / areaWidth
            const shown = height / s // page points that fit in the box's height
            const top = shown >= ph ? -(shown - ph) / 2 : Math.max(0, Math.min(area.y * ph, ph - shown))
            return { x: -area.x * pw * s, y: -top * s, width: pw * s, height: ph * s }
        }
        const areaHeight = Math.max(area.height, 0.01) * ph
        const s = Math.min(width / areaWidth, height / areaHeight)
        return {
            x: (width - areaWidth * s) / 2 - area.x * pw * s,
            y: (height - areaHeight * s) / 2 - area.y * ph * s,
            width: pw * s,
            height: ph * s
        }
    }

    /// Pixels to render a page at to show it at `w` × `h` sharply, kept to a
    /// size a GPU takes as one texture.
    function renderSize(w, h) {
        const dpr = Math.min(2, Screen.devicePixelRatio || 1)
        const scale = Math.min(dpr, 8192 / Math.max(w, h, 1))
        return Qt.size(Math.ceil(w * scale), Math.ceil(h * scale))
    }

    // ---- showing a step ---------------------------------------------------------------
    property Item front: first // on screen
    property Item back: null   // leaving, while a page turn plays
    property Item next: null   // rendering on the hidden sheet, to take over
    // How `next` takes over: "cut" (at once), "sharpen" (at once, the same
    // view rendered sharper), or a page turn ("fade", "left", ..., "pop").
    property string nextMode: ""
    property real progress: 1
    property string playing: "none"
    property string shownKey: ""

    function show(forward) {
        if (doc.status !== PdfDocument.Ready)
            return
        const page = pageIndex()
        const area = region()
        const wide = !!pdf.fitWidth
        const target = placement(page, area, wide)
        if (!target)
            return
        const key = [page, area.x, area.y, area.width, area.height, wide, width, height].join()
        if (key === shownKey)
            return
        shownKey = key
        const kind = transition().kind || "fade"
        const animate = forward && kind !== "none" && front.shown
        if (animate && front.currentFrame === page)
            pan(target)
        else
            prepare(page, target, !animate ? "cut"
                                  : ["left", "right", "top", "bottom", "pop"].indexOf(kind) >= 0 ? kind : "fade")
    }

    /// Ends whatever is playing or rendering, leaving `front` alone on screen.
    function settle() {
        panAnimation.stop()
        turnAnimation.stop()
        if (back && back !== front)
            back.shown = false
        back = null
        if (next && next !== front)
            next.shown = false
        next = null
        progress = 1
        playing = "none"
    }

    function place(sheet, target) {
        sheet.x = target.x
        sheet.y = target.y
        sheet.width = target.width
        sheet.height = target.height
    }

    /// Renders `page` for `target` on the hidden sheet; it takes over (see
    /// nextMode) once it has rendered.
    function prepare(page, target, mode) {
        settle()
        const sheet = front === first ? second : first
        const size = renderSize(target.width, target.height)
        const rerender = sheet.currentFrame !== page || sheet.sourceSize.width !== size.width
                         || sheet.sourceSize.height !== size.height || sheet.status !== Image.Ready
        next = sheet
        nextMode = mode
        place(sheet, target)
        sheet.currentFrame = page
        sheet.sourceSize = size
        if (!rerender)
            Qt.callLater(takeOver, sheet)
    }

    function takeOver(sheet) {
        if (sheet !== next || sheet.status === Image.Loading)
            return
        next = null
        if (nextMode === "cut" || nextMode === "sharpen") {
            const old = front
            front = sheet
            sheet.shown = true
            old.shown = false
            return
        }
        back = front
        front = sheet
        sheet.shown = true
        playing = nextMode
        progress = 0
        turning.duration = Math.max(1, transition().durationMs || 600)
        turning.easing.type = playing === "pop" ? Easing.OutBack : Easing.OutCubic
        turnAnimation.start()
    }

    /// Moves the page on screen to `target`; then renders it sharp for there.
    function pan(target) {
        settle()
        panX.to = target.x
        panY.to = target.y
        panWidth.to = target.width
        panHeight.to = target.height
        for (const a of [panX, panY, panWidth, panHeight])
            a.duration = Math.max(1, transition().durationMs || 600)
        panEnd.goal = target
        panAnimation.start()
    }

    SequentialAnimation {
        id: panAnimation
        ParallelAnimation {
            NumberAnimation { id: panX; target: root.front; property: "x"; easing.type: Easing.InOutCubic }
            NumberAnimation { id: panY; target: root.front; property: "y"; easing.type: Easing.InOutCubic }
            NumberAnimation { id: panWidth; target: root.front; property: "width"; easing.type: Easing.InOutCubic }
            NumberAnimation { id: panHeight; target: root.front; property: "height"; easing.type: Easing.InOutCubic }
        }
        ScriptAction {
            id: panEnd
            property var goal: null
            script: {
                const target = panEnd.goal
                const size = root.renderSize(target.width, target.height)
                if (size.width > root.front.sourceSize.width)
                    root.prepare(root.front.currentFrame, target, "sharpen")
            }
        }
    }

    SequentialAnimation {
        id: turnAnimation
        NumberAnimation { id: turning; target: root; property: "progress"; from: 0; to: 1 }
        ScriptAction {
            script: {
                if (root.back)
                    root.back.shown = false
                root.back = null
                root.playing = "none"
            }
        }
    }

    // A page on white paper (a PDF page is transparent where nothing's drawn).
    component Sheet: Item {
        id: sheet
        property alias currentFrame: image.currentFrame
        property alias sourceSize: image.sourceSize
        property alias status: image.status // read through: a copy lags in onStatusChanged
        property bool shown: false
        readonly property bool isFront: root.front === sheet
        readonly property bool isBack: root.back === sheet
        readonly property real away: isFront ? 1 - root.progress : 0

        visible: shown && (isFront || isBack)
        z: isFront ? 1 : 0
        opacity: isBack ? 1 - root.progress
               : root.playing === "fade" ? root.progress
               : root.playing === "pop" ? Math.min(1, root.progress * 2.5) : 1
        scale: isFront && root.playing === "pop" ? 0.4 + 0.6 * root.progress : 1
        transform: Translate {
            x: root.playing === "left" ? -sheet.away * root.width
             : root.playing === "right" ? sheet.away * root.width : 0
            y: root.playing === "top" ? -sheet.away * root.height
             : root.playing === "bottom" ? sheet.away * root.height : 0
        }

        Rectangle {
            anchors.fill: parent
            color: "white"
        }
        PdfPageImage {
            id: image
            anchors.fill: parent
            document: doc
            asynchronous: true
            smooth: true
            mipmap: true
            onStatusChanged: if (status === Image.Ready || status === Image.Error) root.takeOver(sheet)
        }
    }

    Sheet { id: first }
    Sheet { id: second }
}
