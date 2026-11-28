pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Rectangle {
    anchors.fill: parent
    anchors.margins: -3
    radius: Theme.filters.sortRadius + 3
    color: "transparent"
    border.color: Theme.filters.focusRing
    border.width: Theme.filters.focusRingWidth
    property var control: parent
    visible: control?.visualFocus ?? false
}
