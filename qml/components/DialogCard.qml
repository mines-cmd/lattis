pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Surface {
    id: root

    readonly property bool frosted: Frosting.on(root)

    radius: Theme.gameEditor.cardRadius
    // Inside a large dialog, some of its frosted background comes through.
    fillOpacity: Theme.frost.enabled && !frosted ? Theme.frost.cardTint : 1
    fill: frosted ? Theme.frost.control : Theme.gameEditor.cardBackground
    fillEnd: frosted ? Theme.frost.control : Theme.gameEditor.cardBackgroundEnd
    direction: Theme.gameEditor.gradientDirection
    border.color: Theme.gameEditor.cardBorder
    border.width: Theme.gameEditor.cardBorderWidth
}
