pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

ScrollBar {
    id: root

    property int thickness: Theme.controls.scrollbarWidth
    // Room a view leaves at its edge so the bar sits beside the content, not over it.
    readonly property real reserve: thickness + Theme.layout.spacingSmall
    property bool trackless: false
    property color handleColor: Theme.controls.scrollbarHandle
    property color handleHoverColor: Theme.controls.scrollbarHandleHover
    // For a width that depends on the bar. It follows `visible` a moment later: during one layout pass
    // a view's height lags its content's, and a width that follows at once changes both again, in a loop.
    property bool shown: false
    function follow() { shown = visible }

    policy: ScrollBar.AlwaysOn
    visible: size < 1
    onVisibleChanged: Qt.callLater(root.follow)
    padding: 0
    minimumSize: 0.05
    hoverEnabled: true

    background: Rectangle {
        implicitWidth: root.thickness
        radius: width / 2
        color: root.trackless ? "transparent" : Theme.controls.scrollbarTrack
    }

    function glide(fromY, duration) {
        handle.offset = fromY - contentItem.y
        handleGlide.duration = duration
        handleGlide.restart()
    }

    // The control places contentItem from C++, which a Behavior can't intercept, so the handle
    // is drawn inside it with an offset that can be animated.
    contentItem: Item {
        implicitWidth: root.thickness

        Rectangle {
            id: handle
            property real offset: 0
            y: offset
            width: parent.width
            height: parent.height
            radius: width / 2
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
