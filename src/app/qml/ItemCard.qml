import QtQuick
import QtQuick.Effects

// One item drawn by an item template (present::core::ItemTemplate; a map from
// its toVariant, with the item's fields filled in): a box with a soft shadow,
// and the template's parts in it. Parts are placed in fractions of the box,
// and sized in page pixels, as decorations are on a page.
Item {
    id: root

    property var card: ({})
    readonly property var shadow: card.shadow || ({})
    readonly property bool hasShadow: !!shadow.color && (shadow.opacity || 0) > 0

    width: card.width || 720
    height: card.height || 220

    Rectangle {
        id: box
        anchors.fill: parent
        color: root.card.background || "transparent"
        radius: root.card.cornerRadius || 0
        border.color: root.card.borderColor || "transparent"
        border.width: root.card.borderColor ? (root.card.borderWidth || 0) : 0
        // Drawn by the effect, with its shadow, when there is one.
        visible: !root.hasShadow
    }
    MultiEffect {
        visible: root.hasShadow
        source: box
        anchors.fill: box
        shadowEnabled: true
        shadowColor: root.shadow.color || "black"
        shadowOpacity: root.shadow.opacity || 0
        shadowHorizontalOffset: root.shadow.offsetX || 0
        shadowVerticalOffset: root.shadow.offsetY || 0
        shadowBlur: 1.0
        blurMax: Math.max(1, Math.round(root.shadow.blur || 0))
    }

    Repeater {
        model: root.card.parts || []
        delegate: Decoration {
            required property var modelData
            decoration: modelData
            pageWidth: root.width
            pageHeight: root.height
            fallbackFamily: root.card.fontFamily || ""
        }
    }
}
