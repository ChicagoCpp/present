import QtQuick

// A PDF document on the slide (present::core::PdfView; navigator.pdfViews):
// a framed box with a caption naming the document and the page, and the
// page itself, or the part of it the current step asks for.
//
// A document given by URL is fetched through the shared DownloadCache
// (`downloads`), which hands back a local copy. The renderer is Qt PDF, in
// PdfSurface.qml, loaded by name: a build without Qt PDF leaves that file
// out and shows a placeholder with the address here instead. Committee
// papers (P2971R3 and the like) get a WG21 badge with their number.
Item {
    id: root

    property var pdf: ({})
    property bool rendererAvailable: false
    property QtObject downloads: null
    property QtObject navigator: null
    property real pageWidth: 1920
    property real pageHeight: 1080

    readonly property rect bounds: pdf.bounds || Qt.rect(0, 0, 0, 0)
    readonly property string source: pdf.source || ""
    readonly property real captionHeight: pdf.showCaption === false ? 0 : 56
    readonly property QtObject document: surface.item

    // The local file to open (empty while downloading), and why there's
    // none, if it failed.
    property string localSource: ""
    property string problem: ""

    function fetch() {
        if (!source) {
            localSource = ""
            problem = ""
        } else if (downloads) {
            localSource = downloads.localFile(source).toString()
            problem = downloads.error(source)
        } else {
            localSource = source.startsWith("file:") ? source : ""
            problem = localSource ? "" : qsTr("No downloader to fetch %1").arg(source)
        }
    }
    onSourceChanged: fetch()
    onDownloadsChanged: fetch()
    Component.onCompleted: fetch()
    Connections {
        target: root.downloads
        function onFinished(location) {
            if (location.toString() === root.source)
                root.fetch()
        }
    }

    x: bounds.x * pageWidth
    y: bounds.y * pageHeight
    width: bounds.width * pageWidth
    height: bounds.height * pageHeight

    Rectangle {
        id: frame
        anchors.fill: parent
        radius: 14
        color: "#e2e8f0"
        border.color: "#cbd5e1"
        border.width: 3
    }

    // ---- caption: the document and the page ------------------------------------
    Item {
        id: caption
        visible: root.captionHeight > 0
        x: 18
        width: parent.width - 36
        height: root.captionHeight

        // A committee paper's mark.
        Rectangle {
            id: badge
            visible: !!root.pdf.paper
            anchors.verticalCenter: parent.verticalCenter
            width: badgeText.implicitWidth + 16
            height: 34
            radius: 8
            color: "#1d4ed8"
            Text {
                id: badgeText
                anchors.centerIn: parent
                text: "WG21"
                color: "white"
                font.pixelSize: 17
                font.bold: true
            }
        }
        Text {
            id: name
            anchors.left: badge.visible ? badge.right : parent.left
            anchors.leftMargin: badge.visible ? 12 : 0
            anchors.verticalCenter: parent.verticalCenter
            text: root.pdf.caption || root.pdf.paper
                  || (root.document && root.document.title) || root.pdf.fileName || ""
            color: "#0f172a"
            font.pixelSize: 26
            font.bold: true
        }
        // A paper's own title after its number.
        Text {
            anchors.left: name.right
            anchors.leftMargin: 16
            anchors.right: pageNumber.left
            anchors.rightMargin: 16
            anchors.verticalCenter: parent.verticalCenter
            text: !root.pdf.caption && root.pdf.paper && root.document ? root.document.title : ""
            color: "#475569"
            font.pixelSize: 24
            elide: Text.ElideRight
        }
        Text {
            id: pageNumber
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: root.document && root.document.pageCount > 0
                  ? qsTr("page %1 of %2").arg(root.pdf.page || 1).arg(root.document.pageCount) : ""
            color: "#475569"
            font.pixelSize: 24
        }
    }

    // ---- the page ----------------------------------------------------------------
    Item {
        id: body
        anchors.fill: parent
        anchors.topMargin: root.captionHeight > 0 ? root.captionHeight : frame.border.width
        anchors.leftMargin: frame.border.width
        anchors.rightMargin: frame.border.width
        anchors.bottomMargin: frame.border.width
        clip: true

        // As a PDF reader's desk, so a whole page stands out from it.
        Rectangle {
            anchors.fill: parent
            color: "#94a3b8"
        }

        Loader {
            id: surface
            anchors.fill: parent
            active: root.rendererAvailable && root.localSource !== ""
            source: "PdfSurface.qml"
            onLoaded: {
                item.source = Qt.binding(() => root.localSource)
                item.pdf = Qt.binding(() => root.pdf)
                item.navigator = Qt.binding(() => root.navigator)
            }
        }

        // Downloading, failed, or no renderer: say so, and where it is.
        Column {
            readonly property string message:
                !root.rendererAvailable ? qsTr("This build of present has no Qt PDF, so the document isn't shown.")
                : root.problem ? root.problem
                : surface.item && surface.item.problem ? surface.item.problem
                : root.source && !root.localSource ? qsTr("Downloading…") : ""
            visible: message !== ""
            anchors.centerIn: parent
            width: parent.width * 0.8
            spacing: 16
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: root.pdf.address || ""
                color: "#0f172a"
                font.pixelSize: 36
                font.bold: true
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: parent.message
                color: "#1e293b"
                font.pixelSize: 26
            }
        }
    }
}
