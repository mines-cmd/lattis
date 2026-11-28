pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Label {
    property string title
    text: Theme.filters.headingUppercase ? title.toUpperCase() : title
    color: Theme.filters.headingColor
    font.weight: Theme.font.strongWeight
    font.pixelSize: Theme.filters.headingFontSize
    font.letterSpacing: Theme.filters.headingUppercase ? 0.8 : 0
}
