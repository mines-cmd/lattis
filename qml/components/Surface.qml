pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Rectangle {
    id: root

    property color fill
    property color fillEnd: fill
    property string direction: "down"
    // Scales the fill's alpha, not the content on it.
    property real fillOpacity: 1

    function faded(c) {
        return Qt.rgba(c.r, c.g, c.b, c.a * fillOpacity)
    }

    color: faded(fill)

    // A Rectangle paints no fill under its border, so a see-through border over frost would show the raw blur.
    Loader {
        anchors.fill: parent
        z: -0.5
        active: root.fillOpacity < 1 && root.border.width > 0
        sourceComponent: Rectangle {
            color: "transparent"
            radius: root.radius
            border.width: root.border.width
            border.color: root.faded(root.fill)
        }
    }
    // A square, unantialiased rectangle that switches between gradient and flat can stay in an
    // opaque batch and write alpha 0 for a transparent fill, punching a hole to the desktop.
    antialiasing: true
    gradient: Qt.colorEqual(fill, fillEnd) ? null : grad

    Gradient {
        id: grad
        orientation: root.direction === "right" || root.direction === "left"
                     ? Gradient.Horizontal : Gradient.Vertical
        GradientStop {
            position: 0
            color: root.direction === "up" || root.direction === "left" ? root.faded(root.fillEnd) : root.faded(root.fill)
        }
        GradientStop {
            position: 1
            color: root.direction === "up" || root.direction === "left" ? root.faded(root.fill) : root.faded(root.fillEnd)
        }
    }
}
