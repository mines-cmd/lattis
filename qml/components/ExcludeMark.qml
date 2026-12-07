import QtQuick

// See docs/code/qml.md.
Rectangle {
    implicitWidth: Theme.filters.excludedMarkWidth
    implicitHeight: Theme.filters.excludedMarkHeight
    radius: height / 2
    color: Theme.filters.excludedMark
}
