pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

// See docs/code/qml.md.
Item {
    id: root

    property real size: Theme.controls.iconSize
    property real thickness: Theme.layout.ringWidth
    property color color: Theme.accent
    property color ringColor: "transparent"

    implicitWidth: size
    implicitHeight: size

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        component Arc: ShapePath {
            id: arc
            property real start
            property real sweep

            fillColor: "transparent"
            strokeWidth: root.thickness
            capStyle: ShapePath.FlatCap

            PathAngleArc {
                centerX: root.size / 2
                centerY: root.size / 2
                radiusX: (root.size - root.thickness) / 2
                radiusY: radiusX
                startAngle: arc.start
                sweepAngle: arc.sweep
            }
        }

        Arc {
            strokeColor: root.ringColor
            sweep: 360
        }
        Arc {
            strokeColor: root.color
            start: 225
            sweep: 90
        }

        RotationAnimation on rotation {
            running: root.visible && Motion.on
            from: 0
            to: 360
            duration: Theme.iconButton.spinDuration
            loops: Animation.Infinite
        }
    }
}
