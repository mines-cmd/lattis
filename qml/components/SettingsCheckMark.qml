pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Rectangle {
    id: root

    property bool checked: false
    property bool partial: false
    property bool hovered: false
    property bool focused: false
    property bool bordered: true

    implicitWidth: Theme.controls.checkboxSize
    implicitHeight: Theme.controls.checkboxSize
    radius: Theme.controls.checkboxRadius
    color: root.checked || root.partial ? Theme.controls.checkboxOn
         : root.hovered ? Theme.controls.buttonHoverBackground : Theme.controls.inputBackground
    border.color: root.focused ? Theme.controls.inputBorderFocus : Theme.controls.inputBorder
    border.width: root.focused || (!root.checked && !root.partial && (root.bordered || root.hovered)) ? Math.max(1, Theme.controls.inputBorderWidth) : 0

    Behavior on color { enabled: Motion.fades; MotionColor {} }
    Behavior on border.color { enabled: Motion.fades; MotionColor {} }

    BoxBump { value: root.checked || root.partial }

    MarkPop {
        anchors.fill: parent
        shown: root.checked || root.partial
        hiddenScale: 0
        overshoot: Theme.motion.markOvershoot * 1.3

        Icon {
            anchors.centerIn: parent
            path: root.partial && !root.checked ? Icons.minimize : Icons.check
            size: parent.width - 4
            color: Theme.controls.checkboxMark
        }
    }
}
