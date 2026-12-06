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
}
