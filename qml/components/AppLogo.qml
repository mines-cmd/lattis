pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects

// See docs/code/qml.md.
Item {
    id: root

    property real size: Theme.rail.logoSize
    property bool highlighted: false
    // The bell's badge is on the logo while the bell is in the logo menu.
    property bool bellStarted: false

    readonly property real radius: Theme.rail.logoRadius * size / Theme.rail.logoSize
    readonly property bool cut: badge.shown && Theme.notifications.logoGap > 0
    property real lift: highlighted ? 1 : 0
    Behavior on lift { enabled: Motion.on; MotionNumber {} }

    implicitWidth: size
    implicitHeight: size

    // While the bell is in the logo menu, the logo (with its badge) takes the bell's one swing.
    BellSwing {
        id: swing
        started: root.bellStarted
    }
    transform: Rotation {
        origin.x: root.width / 2
        origin.y: root.height * swing.pivot
        angle: swing.angle
    }

    // The margin keeps the tile's smooth edge inside the layer.
    Item {
        anchors.fill: parent
        anchors.margins: -2
        layer.enabled: root.cut
        layer.effect: MultiEffect {
            maskEnabled: true
            maskInverted: true
            maskSource: hole
            maskThresholdMin: 0.5
            maskSpreadAtMin: 1
        }

        Item {
            anchors.fill: parent
            anchors.margins: 2

            DogLogo {
                anchors.fill: parent
                radius: root.radius
            }

            Rectangle {
                anchors.fill: parent
                visible: root.lift > 0
                opacity: root.lift
                radius: root.radius
                color: Theme.rail.logoHover
            }
        }
    }

    Item {
        id: hole
        anchors.fill: parent
        anchors.margins: -2
        visible: false
        layer.enabled: root.cut

        // Not `visible`: showing a child of a hidden item doesn't redraw it in the layer.
        Rectangle {
            opacity: root.cut ? 1 : 0
            x: badge.x + 2 - Theme.notifications.logoGap
            y: badge.y + 2 - Theme.notifications.logoGap
            width: badge.width + 2 * Theme.notifications.logoGap
            height: badge.height + 2 * Theme.notifications.logoGap
            radius: Math.min(width, height) / 2
        }
    }

    NotificationBadge {
        id: badge
        place: "logo"
        started: root.bellStarted
        ring: false
    }
}
