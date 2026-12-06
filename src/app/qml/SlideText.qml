import QtQuick

// Text in a box on the page, styled by a template's text style (a map from
// present::core::toVariant: fontFamily, size, minimumSize, color, bold,
// italic, uppercase, align, verticalAlign, lineHeight, letterSpacing).
// Text that doesn't fit shrinks, down to the style's minimum size.
Text {
    id: text

    property var textStyle: ({})
    // Used when the style names no font (nor does its template). An empty
    // family would get Windows' bitmap "MS Sans Serif", which doesn't scale.
    property string fallbackFamily: ""

    font.family: textStyle.fontFamily ? textStyle.fontFamily
               : fallbackFamily ? fallbackFamily : Qt.application.font.family
    font.pixelSize: textStyle.size || 56
    minimumPixelSize: Math.max(1, textStyle.minimumSize || font.pixelSize)
    fontSizeMode: Text.Fit
    font.bold: !!textStyle.bold
    font.italic: !!textStyle.italic
    font.capitalization: textStyle.uppercase ? Font.AllUppercase : Font.MixedCase
    font.letterSpacing: textStyle.letterSpacing || 0
    color: textStyle.color || "black"
    lineHeight: textStyle.lineHeight || 1
    horizontalAlignment: textStyle.align === "center" ? Text.AlignHCenter
                       : textStyle.align === "right" ? Text.AlignRight : Text.AlignLeft
    verticalAlignment: textStyle.verticalAlign === "center" ? Text.AlignVCenter
                     : textStyle.verticalAlign === "bottom" ? Text.AlignBottom : Text.AlignTop
    wrapMode: Text.Wrap
    textFormat: Text.PlainText

    // Behind the text (z < 0): fills the text's box, or hugs its lines, plus padding.
    TextBackdrop {
        id: backdropBox
        readonly property real pad: backdrop.padding || 0
        readonly property bool hug: !!backdrop.fitToText
        readonly property real textWidth: Math.min(text.contentWidth, text.width)
        readonly property real textHeight: Math.min(text.contentHeight, text.height)

        z: -1
        backdrop: text.textStyle.backdrop || ({})
        visible: !!backdrop.color && text.text.length > 0
        x: (hug ? (text.horizontalAlignment === Text.AlignHCenter ? (text.width - textWidth) / 2
                 : text.horizontalAlignment === Text.AlignRight ? text.width - textWidth : 0) : 0) - pad
        y: (hug ? (text.verticalAlignment === Text.AlignVCenter ? (text.height - textHeight) / 2
                 : text.verticalAlignment === Text.AlignBottom ? text.height - textHeight : 0) : 0) - pad
        width: (hug ? textWidth : text.width) + 2 * pad
        height: (hug ? textHeight : text.height) + 2 * pad
    }
}
