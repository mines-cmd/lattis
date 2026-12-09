pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
Item {
    id: root

    default property alias content: column.data
    property alias spacing: column.spacing

    // Off while the dialog around it opens, and for the moment after: the first layout isn't a change.
    property bool settled: false
    readonly property real target: column.implicitHeight
    property real shownHeight: target

    Layout.fillWidth: true
    implicitHeight: Math.round(shownHeight)
    clip: true

    onTargetChanged: shownHeight = target
    onVisibleChanged: {
        settled = false
        if (visible)
            Qt.callLater(() => root.settled = root.visible)
    }

    Behavior on shownHeight {
        enabled: root.settled && Motion.on
        MotionNumber { speed: "normal" }
    }

    ColumnLayout {
        id: column
        width: parent.width
    }
}
