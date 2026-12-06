import QtQuick
import QtQuick.Controls
import Present.Code

// A source code listing on a slide (present::core::SourceCode), drawn from a
// CodeListingModel: syntax highlighted, the font sized to fit (between the
// listing's minimum and maximum), the current step's lines highlighted and
// the others dimmed, and hidden sections folded behind thin bars that open and
// close when clicked. Code that doesn't fit at the minimum size scrolls, and
// each step scrolls its highlight into view. Changes fade and slide rather
// than jump. Hovering shows a "View" button for the listing's options.
//
// Colours and effects come from CodeStyle.
Rectangle {
    id: root

    // Set by SlideView.
    property QtObject navigator: null
    property QtObject loader: null
    property int elementIndex: 0
    // Fixed-width font to use when the listing doesn't name one.
    property string monospaceFamily: ""

    readonly property alias listing: code
    readonly property rect listingBounds: code.bounds

    CodeListingModel {
        id: code
        navigator: root.navigator
        loader: root.loader
        elementIndex: root.elementIndex
    }

    // Converted to a JS array once per change, not once per row.
    readonly property var rowList: code.rows

    // Sizes in page pixels (the page is 1920x1080, scaled to fit).
    readonly property real padding: 20
    readonly property real headerHeight: code.showFileName && code.fileName.length > 0 ? 60 : 0
    readonly property real lineHeightFactor: 1.3 // line height, in font sizes
    // Section bars don't shrink with the code: they must stay readable and clickable.
    readonly property real barHeight: 34
    readonly property real barLabelSize: 20
    readonly property real scrollBarSize: 14

    readonly property string family: code.fontFamily.length > 0 ? code.fontFamily
                                                                  : root.monospaceFamily
    readonly property int lineRows: rowList.filter(r => r.kind === "line").length
    readonly property int barRows: rowList.length - lineRows
    readonly property int gutterColumns: code.showLineNumbers ? code.lineNumberDigits + 2 : 0
    readonly property real charWidth: metrics.advanceWidth("M") / metrics.font.pixelSize // per font pixel

    // The largest font size (up to the listing's maximum) at which every
    // shown row fits the height and the longest line fits the width, but not
    // below the listing's minimum: then the code scrolls.
    readonly property real fontSize: {
        const byHeight = Math.max(0, flick.height - barRows * barHeight) / Math.max(1, lineRows * lineHeightFactor)
        const byWidth = Math.max(0, flick.width) / Math.max(1, (code.columns + gutterColumns + 1) * charWidth)
        const smallest = Math.min(code.minFontSize, code.maxFontSize)
        return Math.max(smallest, Math.min(code.maxFontSize, byHeight, byWidth))
    }
    // What's drawn: follows fontSize smoothly, e.g. when a section opens.
    property real shownFontSize: fontSize
    Behavior on shownFontSize {
        NumberAnimation { duration: CodeStyle.animationMs; easing.type: Easing.OutCubic }
    }

    readonly property real lineHeight: shownFontSize * lineHeightFactor
    // Whether lines that aren't highlighted are dimmed right now.
    readonly property bool dimming: CodeStyle.dimUnhighlighted && code.highlightFirstRow >= 0

    // Top of row `index`, at the target font size (rows before it are lines or bars).
    function rowTop(index) {
        let y = 0
        for (let i = 0; i < index && i < rowList.length; ++i)
            y += rowList[i].kind === "line" ? fontSize * lineHeightFactor : barHeight
        return y
    }

    // Scrolls so the highlighted rows are in view: centred if they fit,
    // otherwise from their first line. With no highlight, back to the top.
    function scrollToHighlight() {
        let target = 0
        if (code.highlightFirstRow >= 0) {
            const top = rowTop(code.highlightFirstRow)
            const span = rowTop(code.highlightLastRow + 1) - top
            target = span <= flick.height ? top - (flick.height - span) / 2
                                          : top - fontSize * lineHeightFactor
        }
        const bottom = rowTop(rowList.length) - flick.height
        scrollY.to = Math.max(0, Math.min(target, bottom))
        scrollX.to = 0
        scroll.restart()
    }

    Connections {
        target: code
        function onHighlightMoved() { Qt.callLater(root.scrollToHighlight) }
    }
    Connections {
        target: root.navigator
        function onNavigated() { Qt.callLater(root.scrollToHighlight) }
    }

    FontMetrics {
        id: metrics
        font.family: root.family
        font.pixelSize: 100
    }

    color: CodeStyle.background
    border.color: CodeStyle.border
    border.width: 2
    radius: 10
    clip: true
    visible: code.exists

    // ---- file name ---------------------------------------------------------
    Rectangle {
        id: header
        visible: root.headerHeight > 0
        width: parent.width
        height: root.headerHeight
        color: CodeStyle.headerBackground
        radius: root.radius

        Rectangle { // square off the header's bottom corners
            anchors.bottom: parent.bottom
            width: parent.width
            height: parent.radius
            color: parent.color
        }
        Rectangle {
            anchors.bottom: parent.bottom
            width: parent.width
            height: 2
            color: root.border.color
        }
        Text {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: root.padding
            anchors.right: parent.right
            anchors.rightMargin: root.padding
            text: code.fileName
            elide: Text.ElideMiddle
            font.family: root.family
            font.pixelSize: 30
            color: CodeStyle.headerText
        }
    }

    // ---- the code ------------------------------------------------------------
    Flickable {
        id: flick
        anchors.top: header.visible ? header.bottom : parent.top
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.topMargin: root.padding
        anchors.bottomMargin: root.padding / 2
        anchors.leftMargin: root.padding / 2
        anchors.rightMargin: root.padding / 2
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        contentHeight: rows.height
        contentWidth: Math.max(width, (code.columns + root.gutterColumns + 1) * root.charWidth * root.shownFontSize)
        interactive: contentHeight > height || contentWidth > width

        ScrollBar.vertical: ScrollBar {
            policy: flick.contentHeight > flick.height + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            implicitWidth: root.scrollBarSize
        }
        ScrollBar.horizontal: ScrollBar {
            policy: flick.contentWidth > flick.width + 1 ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
            implicitHeight: root.scrollBarSize
        }

        ParallelAnimation {
            id: scroll
            NumberAnimation {
                id: scrollY
                target: flick
                property: "contentY"
                duration: CodeStyle.animationMs
                easing.type: Easing.InOutCubic
            }
            NumberAnimation {
                id: scrollX
                target: flick
                property: "contentX"
                duration: CodeStyle.animationMs
                easing.type: Easing.InOutCubic
            }
        }

        Column {
            id: rows
            width: flick.contentWidth

            // Rows by position: while the number of rows stays the same (a
            // step moving the highlight), the rows stay and animate.
            Repeater {
                model: root.rowList.length

                delegate: Item {
                    id: row
                    required property int index
                    readonly property var info: root.rowList[index] ?? ({ kind: "line" })
                    readonly property bool isLine: info.kind === "line"
                    readonly property bool lit: isLine && !!info.highlighted

                    width: rows.width
                    height: isLine ? root.lineHeight : root.barHeight

                    // A source line.
                    Item {
                        visible: row.isLine
                        anchors.fill: parent
                        opacity: root.dimming && !row.lit ? CodeStyle.dimOpacity : 1
                        Behavior on opacity {
                            NumberAnimation { duration: CodeStyle.animationMs }
                        }

                        Rectangle {
                            anchors.fill: parent
                            color: CodeStyle.highlight
                            opacity: row.lit ? 1 : 0
                            Behavior on opacity {
                                NumberAnimation { duration: CodeStyle.animationMs }
                            }
                            Rectangle {
                                width: 6
                                height: parent.height
                                color: CodeStyle.highlightAccent
                            }
                        }
                        Text {
                            id: number
                            visible: code.showLineNumbers
                            width: code.showLineNumbers ? root.shownFontSize * (code.lineNumberDigits + 1) * root.charWidth : 0
                            height: parent.height
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignRight
                            text: row.isLine ? row.info.number : ""
                            font.family: root.family
                            font.pixelSize: root.shownFontSize
                            color: CodeStyle.lineNumber
                        }
                        Text {
                            anchors.left: number.right
                            anchors.leftMargin: code.showLineNumbers ? root.shownFontSize : root.padding / 2
                            anchors.right: parent.right
                            height: parent.height
                            verticalAlignment: Text.AlignVCenter
                            textFormat: Text.RichText
                            text: row.isLine ? row.info.html : ""
                            font.family: root.family
                            font.pixelSize: root.shownFontSize
                            color: CodeStyle.text
                            clip: true
                        }
                    }

                    // A hidden section: a thin bar; click to show or hide its lines.
                    Item {
                        visible: !row.isLine
                        anchors.fill: parent

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: parent.width
                            height: 3
                            color: barArea.containsMouse ? CodeStyle.sectionBarHover : CodeStyle.sectionBar
                        }
                        Rectangle {
                            // Centred in the visible part when the code scrolls sideways.
                            x: flick.contentX + (flick.width - width) / 2
                            anchors.verticalCenter: parent.verticalCenter
                            width: barLabel.implicitWidth + root.barLabelSize
                            height: parent.height * 0.8
                            radius: height / 2
                            color: barArea.containsMouse ? CodeStyle.sectionBarHover : CodeStyle.sectionBar
                            Text {
                                id: barLabel
                                anchors.centerIn: parent
                                font.pixelSize: root.barLabelSize
                                color: CodeStyle.text
                                text: row.isLine ? "" : row.info.expanded
                                    ? qsTr("▾ hide lines %1–%2").arg(row.info.first).arg(row.info.last)
                                    : (row.info.count === 1
                                       ? qsTr("⋯ line %1 hidden").arg(row.info.first)
                                       : qsTr("⋯ %1 lines hidden (%2–%3)").arg(row.info.count)
                                             .arg(row.info.first).arg(row.info.last))
                            }
                        }
                        MouseArea {
                            id: barArea
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: code.toggleSection(row.info.section)
                        }
                    }
                }
            }
        }
    }

    Text {
        visible: code.status.length > 0
        anchors.centerIn: parent
        width: parent.width * 0.8
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        font.pixelSize: 36
        color: CodeStyle.status
        text: code.status
    }

    // ---- options --------------------------------------------------------------
    HoverHandler {
        id: hover
    }

    Button {
        id: viewButton
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 20
        anchors.rightMargin: 20 + root.scrollBarSize
        // Page coordinates are scaled down in the editor: keep it big enough to hit.
        font.pixelSize: 32
        padding: 16
        focusPolicy: Qt.NoFocus // keys stay with the slide show
        text: qsTr("⚙ View")
        visible: hover.hovered || viewMenu.visible
        opacity: 0.92
        onClicked: viewMenu.popup(viewButton, 0, viewButton.height)
    }

    Menu {
        id: viewMenu

        MenuItem {
            text: qsTr("Line numbers")
            checkable: true
            checked: code.showLineNumbers
            onTriggered: code.setShowLineNumbers(!code.showLineNumbers)
        }
        MenuItem {
            text: qsTr("File name")
            checkable: true
            checked: code.showFileName
            onTriggered: code.setShowFileName(!code.showFileName)
        }
        MenuItem {
            text: qsTr("Show hidden lines")
            checkable: true
            enabled: code.hasHiddenSections
            checked: code.allExpanded
            onTriggered: code.setAllExpanded(!code.allExpanded)
        }
        MenuItem {
            // A preference for every listing (CodeStyle), not part of the slide.
            text: qsTr("Dim other lines")
            checkable: true
            checked: CodeStyle.dimUnhighlighted
            onTriggered: CodeStyle.dimUnhighlighted = !CodeStyle.dimUnhighlighted
        }
    }
}
