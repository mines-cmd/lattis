pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes

// See docs/code/qml.md.
Item {
    id: root

    property string path
    property color color: Theme.text
    property real size: 20
    property int fillRule: ShapePath.WindingFill

    property real strokeWidth: Theme.layout.iconStroke
    readonly property bool stroked: path.startsWith("stroke:")

    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 24
        height: 24
        scale: root.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer

        // A translucent stroke draws twice where subpaths overlap; one opaque pass faded as a whole doesn't.
        readonly property bool evenFade: root.stroked && root.color.a < 1
        opacity: evenFade ? root.color.a : 1
        layer.enabled: evenFade
        layer.textureSize: Qt.size(Math.ceil(root.size * Screen.devicePixelRatio), Math.ceil(root.size * Screen.devicePixelRatio))

        ShapePath {
            fillColor: root.stroked ? "transparent" : root.color
            fillRule: root.fillRule
            strokeColor: root.stroked ? Qt.rgba(root.color.r, root.color.g, root.color.b, 1) : "transparent"
            strokeWidth: root.stroked ? root.strokeWidth : 0
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin

            PathSvg { path: root.stroked ? root.path.slice(7) : root.path }
        }
    }
}
