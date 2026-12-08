import QtQuick

// A live web page on the slide (present::core::WebPage; navigator.webPages):
// a framed box with a caption naming the site and the address, and the page
// itself, usable (scroll, click, type) unless the slide says otherwise.
//
// The browser is Qt WebEngine, drawn into the scene like any item, so it
// moves with slide transitions. It's in WebSurface.qml, loaded by name: a
// build without WebEngine leaves that file out and shows a placeholder with
// the address here instead. Compiler Explorer (godbolt) pages get their own
// caption colours.
Item {
    id: root

    property var webPage: ({})
    property bool engineAvailable: false
    property real pageWidth: 1920
    property real pageHeight: 1080

    readonly property rect bounds: webPage.bounds || Qt.rect(0, 0, 0, 0)
    readonly property bool godbolt: webPage.site === "godbolt"
    readonly property real captionHeight: webPage.showAddress === false ? 0 : 56

    x: bounds.x * pageWidth
    y: bounds.y * pageHeight
    width: bounds.width * pageWidth
    height: bounds.height * pageHeight

    // The frame; the caption and the page sit inside its border.
    Rectangle {
        id: frame
        anchors.fill: parent
        radius: 14
        color: root.godbolt ? "#1e293b" : "#e2e8f0"
        border.color: root.godbolt ? "#334155" : "#cbd5e1"
        border.width: 3
    }

    // ---- caption: the site and the address --------------------------------------
    Item {
        id: caption
        visible: root.captionHeight > 0
        x: 18
        width: parent.width - 36
        height: root.captionHeight

        // Compiler Explorer's mark: a green badge, as on its own site.
        Rectangle {
            id: badge
            visible: root.godbolt
            anchors.verticalCenter: parent.verticalCenter
            width: 34
            height: 34
            radius: 8
            color: "#67c52a"
            Text {
                anchors.centerIn: parent
                text: "CE"
                color: "#0f172a"
                font.pixelSize: 17
                font.bold: true
            }
        }
        Text {
            id: siteName
            anchors.left: badge.visible ? badge.right : parent.left
            anchors.leftMargin: badge.visible ? 12 : 0
            anchors.verticalCenter: parent.verticalCenter
            text: root.webPage.siteName || ""
            color: root.godbolt ? "#f8fafc" : "#0f172a"
            font.pixelSize: 26
            font.bold: true
        }
        Text {
            anchors.left: siteName.right
            anchors.leftMargin: 16
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            text: root.webPage.address || ""
            color: root.godbolt ? "#94a3b8" : "#475569"
            font.pixelSize: 24
            elide: Text.ElideMiddle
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

        Rectangle {
            anchors.fill: parent
            color: "white"
        }

        Loader {
            id: surface
            anchors.fill: parent
            active: root.engineAvailable && !!root.webPage.url
            source: "WebSurface.qml"
            onLoaded: item.page = Qt.binding(() => root.webPage)
        }

        // Without WebEngine: say so, and where the page is.
        Column {
            visible: !root.engineAvailable
            anchors.centerIn: parent
            width: parent.width * 0.8
            spacing: 16
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: root.webPage.address || ""
                color: "#0f172a"
                font.pixelSize: 40
                font.bold: true
            }
            Text {
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                text: qsTr("This build of present has no Qt WebEngine, so the page isn't shown live.")
                color: "#64748b"
                font.pixelSize: 26
            }
        }
    }
}
