import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Rectangle {
    id: root

    property bool shown: false
    property bool inCount: false
    // With `inCount`, the count's place and size: the first half of `progress` squashes the count
    // (`squash`) down to the minus' thickness, the second draws that bar in to the minus' width.
    property real countCenter
    property real countWidth
    property real countHeight
    property real progress: shown ? 1 : 0
    readonly property bool morphed: progress >= 0.5
    readonly property real squash: countHeight > 0
        ? 1 - (1 - Theme.filters.excludedMarkHeight / countHeight) * Math.min(1, 2 * progress) : 1
    property bool atLeft: false
    property color ink: Theme.filters.excludeButtonColor
    readonly property alias hovered: hover.hovered

    signal clicked()

    x: inCount ? countCenter - width / 2 : atLeft ? -width / 4 : parent.width - 3 * width / 4
    y: inCount ? (parent.height - height) / 2 : -height / 4
    z: 1
    visible: progress > 0
    opacity: inCount ? 1 : progress
    scale: inCount ? 1 : 0.6 + 0.4 * progress

    Behavior on progress { enabled: Motion.on; MotionNumber { speed: "normal"; linear: true } }
    width: Theme.filters.excludeButtonSize
    height: width
    radius: width / 2
    color: inCount ? "transparent" : Theme.filters.excludeButtonBackground

    Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: root.ink
        opacity: hover.hovered ? Theme.filters.excludeButtonHoverOpacity : 0
    }

    ExcludeMark {
        readonly property real full: Math.min(implicitWidth, root.width - root.width / 3)

        anchors.centerIn: parent
        visible: !root.inCount || root.morphed
        width: root.inCount ? root.countWidth + (full - root.countWidth) * (2 * root.progress - 1) : full
        color: root.ink
    }

    // A HoverHandler lets the chip underneath stay hovered, or the button would vanish under the pointer.
    HoverHandler {
        id: hover
    }
    MouseArea {
        anchors.fill: parent
        cursorShape: Qt.PointingHandCursor
        onClicked: root.clicked()
    }

    ToolTip.visible: hover.hovered
    ToolTip.delay: Theme.tooltip.delay
    ToolTip.text: qsTr("Exclude")
}
