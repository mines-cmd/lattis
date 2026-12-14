pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Rectangle {
    id: root

    property bool checked: false
    property bool hovered: false
    property bool focused: false

    implicitWidth: Theme.controls.checkboxSize
    implicitHeight: Theme.controls.checkboxSize
    radius: width / 2
    color: hovered && !checked ? Theme.controls.buttonHoverBackground : Theme.controls.inputBackground
    border.color: focused ? Theme.controls.inputBorderFocus
                : checked ? Theme.controls.checkboxOn : Theme.controls.inputBorder
    border.width: Math.max(1, Theme.controls.inputBorderWidth)

    Behavior on color { enabled: Motion.fades; MotionColor {} }
    Behavior on border.color { enabled: Motion.fades; MotionColor {} }

    MarkPop {
        anchors.fill: parent
        shown: root.checked

        // About half the circle, with a whole-pixel gap all round: centering on a half pixel
        // puts it off center.
        Rectangle {
            readonly property int inset: Math.round(parent.width / 4)
            x: inset
            y: inset
            width: parent.width - 2 * inset
            height: width
            radius: width / 2
            color: Theme.controls.checkboxOn
        }
    }
}
