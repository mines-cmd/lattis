pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
ShaderEffect {
    required property FrostBlur blurred
    // This slice's top left corner in the blurred backdrop.
    required property point origin
    property real radius: 0

    property var source: blurred
    property rect slice: Qt.rect(origin.x / blurred.backdrop.width, origin.y / blurred.backdrop.height,
                                 width / blurred.backdrop.width, height / blurred.backdrop.height)
    property size size: Qt.size(width, height)
    property real amount: Theme.frost.grain

    fragmentShader: "qrc:/qt/qml/Launcher/qml/shaders/frostslice.frag.qsb"
}
