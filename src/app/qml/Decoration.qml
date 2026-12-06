import QtQuick

// One of a template's decorations (a map from present::core::toVariant with a
// "kind": rectangle, ellipse, line, picture, label or sponsors), placed on a
// page of pageWidth x pageHeight. The deck's logo arrives as a picture.
Item {
    id: root

    property var decoration: ({})
    property real pageWidth: 1920
    property real pageHeight: 1080
    property string fallbackFamily: ""

    readonly property string kind: decoration.kind || ""
    readonly property rect bounds: decoration.bounds || Qt.rect(0, 0, 0, 0)

    x: bounds.x * pageWidth
    y: bounds.y * pageHeight
    width: bounds.width * pageWidth
    height: bounds.height * pageHeight
    opacity: decoration.opacity === undefined ? 1 : decoration.opacity
    rotation: kind === "line" ? 0 : (decoration.rotation || 0)

    // Rectangle or ellipse.
    Rectangle {
        visible: root.kind === "rectangle" || root.kind === "ellipse"
        anchors.fill: parent
        color: root.decoration.fill || "transparent"
        border.color: root.decoration.stroke || "transparent"
        border.width: root.decoration.stroke ? (root.decoration.strokeWidth || 0) : 0
        radius: root.kind === "ellipse" ? Math.min(width, height) / 2 : (root.decoration.cornerRadius || 0)
    }

    // Line, from the top-left of the bounds to their bottom-right: a thin
    // rectangle turned about its start.
    Rectangle {
        visible: root.kind === "line"
        readonly property real thickness: Math.max(1, root.decoration.strokeWidth || 2)
        x: 0
        y: -thickness / 2
        width: Math.sqrt(root.width * root.width + root.height * root.height)
        height: thickness
        color: root.decoration.stroke || root.decoration.fill || "black"
        transformOrigin: Item.Left
        rotation: Math.atan2(root.height, root.width) * 180 / Math.PI
        antialiasing: true
    }

    // A panel behind pictures (core Panel: a Backdrop whose padding is inside).
    component Panel: Rectangle {
        property var panel: ({})
        readonly property bool shown: !!panel.color
        visible: shown
        color: panel.color || "transparent"
        opacity: panel.opacity === undefined ? 1 : panel.opacity
        radius: panel.cornerRadius || 0
        border.color: panel.borderColor || "transparent"
        border.width: panel.borderColor ? (panel.borderWidth || 0) : 0
        readonly property real inset: shown ? (panel.padding || 0) : 0
    }

    Panel {
        id: picturePanel
        anchors.fill: parent
        panel: root.kind === "picture" ? (root.decoration.panel || ({})) : ({})
    }
    Image {
        visible: root.kind === "picture"
        anchors.fill: parent
        anchors.margins: picturePanel.inset
        source: root.kind === "picture" ? (root.decoration.location || "") : ""
        fillMode: root.decoration.fit === "stretch" ? Image.Stretch
                : root.decoration.fit === "cover" ? Image.PreserveAspectCrop
                : root.decoration.fit === "tile" ? Image.Tile : Image.PreserveAspectFit
        clip: root.decoration.fit === "cover"
        asynchronous: true
        smooth: true
        mipmap: true
        // Scalable images (SVG) render sharp at the size shown; tiled and
        // cropped ones keep their own size.
        sourceSize: root.decoration.fit === "tile" || root.decoration.fit === "cover"
                    ? undefined : Qt.size(width, height)
    }

    SlideText {
        visible: root.kind === "label"
        anchors.fill: parent
        text: root.kind === "label" ? (root.decoration.text || "") : ""
        textStyle: root.decoration.style || ({})
        fallbackFamily: root.fallbackFamily
    }

    // Sponsors: a label over a row of logos, each in an equal share of the row.
    // A logo that is missing or won't load shows the sponsor's name instead.
    Item {
        id: sponsors
        visible: root.kind === "sponsors"
        anchors.fill: parent
        readonly property var logos: root.kind === "sponsors" ? (root.decoration.logos || []) : []
        readonly property real spacing: root.decoration.spacing || 0
        readonly property real labelHeight: root.height * (root.decoration.labelHeight || 0)

        SlideText {
            id: sponsorLabel
            visible: sponsors.labelHeight > 0
            width: parent.width
            height: sponsors.labelHeight
            text: root.kind === "sponsors" ? (root.decoration.label || "") : ""
            textStyle: root.decoration.labelStyle || ({})
            fallbackFamily: root.fallbackFamily
        }
        Panel {
            id: sponsorPanel
            y: sponsors.labelHeight > 0 ? sponsors.labelHeight + sponsors.spacing : 0
            width: parent.width
            height: parent.height - y
            panel: root.kind === "sponsors" ? (root.decoration.panel || ({})) : ({})
        }
        Row {
            id: sponsorRow
            x: sponsorPanel.inset
            y: sponsorPanel.y + sponsorPanel.inset
            width: sponsorPanel.width - 2 * sponsorPanel.inset
            height: sponsorPanel.height - 2 * sponsorPanel.inset
            spacing: sponsors.spacing
            readonly property real cellWidth: sponsors.logos.length > 0
                ? (width - spacing * (sponsors.logos.length - 1)) / sponsors.logos.length : 0

            Repeater {
                model: sponsors.logos.length
                delegate: Item {
                    required property int index
                    readonly property var sponsor: sponsors.logos[index] ?? ({})
                    width: sponsorRow.cellWidth
                    height: sponsorRow.height

                    Image {
                        id: sponsorLogo
                        anchors.fill: parent
                        source: parent.sponsor.location || ""
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        smooth: true
                        mipmap: true
                        sourceSize: Qt.size(width, height)
                    }
                    SlideText {
                        anchors.fill: parent
                        visible: !parent.sponsor.location || sponsorLogo.status === Image.Error
                        text: parent.sponsor.name || ""
                        textStyle: Object.assign({}, root.decoration.labelStyle || {},
                                                 {verticalAlign: "center", backdrop: {}})
                        fallbackFamily: root.fallbackFamily
                    }
                }
            }
        }
    }
}