pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Loader {
    id: root

    required property int radius
    required property color fill
    required property int borderWidth
    // What the host multiplies its fill's alpha by.
    readonly property real tint: (item as Frost)?.tint ?? 1

    anchors.fill: parent
    z: -1
    active: Theme.backdrop.pages && fill.a > 0 && Frosting.onPage(root)

    sourceComponent: Frost {
        forced: true
        radius: root.radius
        fill: root.fill
        borderWidth: root.borderWidth
    }
}
