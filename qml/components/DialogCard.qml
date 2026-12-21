pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Surface {
    radius: Theme.gameEditor.cardRadius
    fill: Theme.frost.enabled ? Theme.frost.control : Theme.gameEditor.cardBackground
    fillEnd: Theme.frost.enabled ? Theme.frost.control : Theme.gameEditor.cardBackgroundEnd
    direction: Theme.gameEditor.gradientDirection
    border.color: Theme.gameEditor.cardBorder
    border.width: Theme.gameEditor.cardBorderWidth
}
