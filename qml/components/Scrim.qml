pragma ComponentBehavior: Bound
import QtQuick

// A modal popup's Overlay.modal: the popup sets its opacity to 1 on open and 0 on close, so it
// fades with the popup instead of appearing at once.
Rectangle {
    id: root

    // Dims only this item (a dialog's background, by its corner radius) instead of the whole window.
    property Item target: null
    property real targetRadius: 0

    color: target ? "transparent" : Theme.gameEditor.scrim

    Rectangle {
        visible: root.target !== null
        // Not reactive on its own: the target's place is read again whenever it or the overlay changes size.
        readonly property point origin: {
            if (!root.target)
                return Qt.point(0, 0)
            void root.target.x
            void root.target.y
            void root.width
            void root.height
            return root.target.mapToItem(root, 0, 0)
        }
        x: origin.x
        y: origin.y
        width: root.target?.width ?? 0
        height: root.target?.height ?? 0
        radius: root.targetRadius
        color: Theme.gameEditor.scrim
    }

    Behavior on opacity {
        id: fade
        enabled: Motion.fades
        MotionNumber { fade: true; speed: fade.targetValue > 0 ? "normal" : "fast"; linear: true }
    }
}
