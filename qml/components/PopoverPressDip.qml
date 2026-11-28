pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Item {
    id: dip
    property bool pressed
    property real press: pressed ? Theme.motion.pressScale : 1
    Behavior on press { enabled: Motion.on; MotionNumber {} }
    Binding { target: dip.parent; property: "scale"; value: dip.press }
}
