pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

ScrollBar {
    id: root

    // Two sizes only: the regular bar, and the thin one for lists inside cards, popups and sidebars.
    property bool thin: false
    readonly property int thickness: thin ? Theme.controls.scrollbarWidthThin : Theme.controls.scrollbarWidth
    readonly property bool isHorizontal: orientation === Qt.Horizontal
    // Room a view leaves at its edge so the bar sits beside the content, not over it.
    readonly property real reserve: thickness + Theme.layout.spacingSmall
    property bool trackless: false
    // Fades out unless hovered, dragged or `active`.
    property bool autoHide: false
    // The second set of colors, for bars over the list's and the sidebars' backgrounds, where the regular handle vanishes.
    property bool onList: false
    property color trackColor: Theme.controls.scrollbarTrack
    property color handleColor: onList ? Theme.list.scrollbarHandle : Theme.controls.scrollbarHandle
    property color handleHoverColor: onList ? Theme.list.scrollbarHandleHover : Theme.controls.scrollbarHandleHover
    // For a width that depends on the bar. It follows `visible` a moment later: during one layout pass
    // a view's height lags its content's, and a width that follows at once changes both again, in a loop.
    property bool shown: false
    function syncShown() { shown = visible }

    policy: ScrollBar.AlwaysOn
    visible: size < 1
    onVisibleChanged: Qt.callLater(root.syncShown)
    // A bar that is visible from the start (a view created with its rows already there) never changes `visible`, so `shown` would stay false.
    Component.onCompleted: Qt.callLater(root.syncShown)
    padding: 0
    minimumSize: 0.05
    hoverEnabled: true
    opacity: autoHide && !(pressed || hovered || active) ? 0 : 1
    Behavior on opacity { enabled: root.autoHide && Motion.fades; NumberAnimation { duration: 200 } }

    background: Item {
        implicitWidth: root.isHorizontal ? 0 : root.thickness
        implicitHeight: root.isHorizontal ? root.thickness : 0

        Rectangle {
            anchors {
                fill: parent
                leftMargin: root.leftPadding; rightMargin: root.rightPadding
                topMargin: root.topPadding; bottomMargin: root.bottomPadding
            }
            radius: (root.isHorizontal ? height : width) / 2
            color: root.trackless ? "transparent" : root.trackColor
        }
    }

    function glide(fromY, duration) {
        handle.offset = fromY - contentItem.y
        handleGlide.duration = duration
        handleGlide.restart()
    }

    // The control places contentItem from C++, which a Behavior can't intercept, so the handle
    // is drawn inside it with an offset that can be animated.
    contentItem: Item {
        implicitWidth: root.isHorizontal ? 0 : root.thickness
        implicitHeight: root.isHorizontal ? root.thickness : 0

        Rectangle {
            id: handle
            property real offset: 0
            x: root.isHorizontal ? offset : 0
            y: root.isHorizontal ? 0 : offset
            width: parent.width
            height: parent.height
            radius: (root.isHorizontal ? height : width) / 2
            color: root.pressed || root.hovered ? root.handleHoverColor
                 : root.handleColor

            Behavior on color { enabled: Motion.fades; MotionColor {} }
        }
    }

    NumberAnimation {
        id: handleGlide
        target: handle
        property: "offset"
        to: 0
        easing.type: Motion.easingType
        easing.bezierCurve: Motion.easingCurve
    }
}
