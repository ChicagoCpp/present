import QtQuick

// A box behind text that tones down what's behind it (see
// present::core::Backdrop): a colour at some opacity, with optional rounded
// corners and border. The opacity applies to the border too.
Rectangle {
    property var backdrop: ({})

    color: backdrop.color || "transparent"
    opacity: backdrop.opacity === undefined ? 1 : backdrop.opacity
    radius: backdrop.cornerRadius || 0
    border.color: backdrop.borderColor || "transparent"
    border.width: backdrop.borderColor ? (backdrop.borderWidth || 0) : 0
}
