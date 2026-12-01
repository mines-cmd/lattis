pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Icon {
    id: root

    property bool busy: false
    // What shows while it isn't busy.
    property string idlePath

    path: busy ? Icons.loader : idlePath

    RotationAnimation on rotation {
        running: root.busy
        from: 0
        to: 360
        duration: Theme.iconButton.spinDuration
        loops: Animation.Infinite
        onStopped: root.rotation = 0
    }
}
