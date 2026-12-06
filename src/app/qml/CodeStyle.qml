pragma Singleton
import QtQuick

// The look of every code listing (CodeView.qml), kept in one place so a deck
// theme or style sheet can set it later. Qt Style Sheets (QSS) only style Qt
// Widgets, not Qt Quick, so styling slides needs its own loader that writes
// these properties; see "Deck styles" in docs/future.md.
//
// Token colours (keywords, strings, ...) are in present::code::CodeTheme.
QtObject {
    // Dim the lines that aren't highlighted while a highlight shows.
    property bool dimUnhighlighted: true
    property real dimOpacity: 0.35

    // Fades, font size changes and scrolling, in milliseconds (0: none).
    property int animationMs: 300

    property color background: "#f6f8fa"
    property color border: "#d0d7de"
    property color headerBackground: "#eaeef2"
    property color headerText: "#57606a"
    property color text: "#24292f"
    property color lineNumber: "#8c959f"
    property color highlight: "#fff1b8"
    property color highlightAccent: "#d4a72c"
    property color sectionBar: "#d0d7de"
    property color sectionBarHover: "#afb8c1"
    property color status: "#6b7280"
}
