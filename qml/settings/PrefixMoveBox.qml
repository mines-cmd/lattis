pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
RowCard {
    padding: Theme.layout.spacingSmall
    radius: Theme.gameEditor.prefixResultBoxRadius
    fill: "transparent"
    fillEnd: "transparent"
    border.color: Theme.gameEditor.prefixResultBoxBorder
    border.width: Theme.gameEditor.borderWidth
}
