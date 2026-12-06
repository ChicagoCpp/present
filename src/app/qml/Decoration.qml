import QtQuick

// One of a template's decorations (a map from present::core::toVariant with a
// "kind": rectangle, ellipse, line, picture or label), placed on a page of
// pageWidth x pageHeight.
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

    Image {
        visible: root.kind === "picture"
        anchors.fill: parent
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
}
