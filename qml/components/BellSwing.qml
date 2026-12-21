pragma ComponentBehavior: Bound
import QtQuick

// The bell's one swing when a new item needs you: `angle` goes on the icon's Rotation, which turns about a point a
// little below its top. See docs/code/qml.md.
Item {
    id: root

    // Not before the first frame: Notifications touches the updaters.
    property bool started: false
    property real angle: 0
    // Where the swing turns, as a fraction of the icon's height.
    readonly property real pivot: 0.08

    readonly property real total: Theme.notifications.swingDuration
    readonly property real swing: Theme.notifications.swingAngle

    function play() {
        if (!Motion.on || total <= 0)
            return
        animation.restart()
    }

    component Leg: NumberAnimation {
        target: root
        property: "angle"
        easing.type: Motion.easingType
        easing.bezierCurve: Motion.easingCurve
    }

    // The legs' lengths are shares of the whole swing: the first 15 %, then 17, 18, 18, 16 and the last 16.
    SequentialAnimation {
        id: animation
        Leg { to: root.swing; duration: Motion.duration(root.total * 0.15) }
        Leg { to: -root.swing * 0.8125; duration: Motion.duration(root.total * 0.17) }
        Leg { to: root.swing * 0.5; duration: Motion.duration(root.total * 0.18) }
        Leg { to: -root.swing * 0.25; duration: Motion.duration(root.total * 0.18) }
        Leg { to: root.swing * 0.125; duration: Motion.duration(root.total * 0.16) }
        Leg { to: 0; duration: Motion.duration(root.total * 0.16) }
    }

    Connections {
        target: root.started ? Notifications : null
        function onNeedsYouArrived() { root.play() }
    }
}
