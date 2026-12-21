pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects

// See docs/code/qml.md.
Item {
    id: root

    required property Item source
    // This layer's top left corner in the source's coordinates.
    required property point origin
    property int radius: 0

    // The blur reads past its own edges, so capture and blur more than is shown, then mask.
    readonly property int pad: Theme.frost.blur

    ShaderEffectSource {
        id: capture
        x: -root.pad
        y: -root.pad
        width: root.width + 2 * root.pad
        height: root.height + 2 * root.pad
        visible: false
        sourceItem: root.source
        sourceRect: Qt.rect(root.origin.x - root.pad, root.origin.y - root.pad, width, height)
        // Half size: the blur hides the difference and costs a quarter.
        textureSize: Qt.size(Math.ceil(width / 2), Math.ceil(height / 2))
        smooth: true
    }

    Item {
        id: mask
        anchors.fill: capture
        visible: false
        layer.enabled: true

        Rectangle {
            anchors.fill: parent
            anchors.margins: root.pad
            radius: root.radius
        }
    }

    MultiEffect {
        anchors.fill: capture
        source: capture
        autoPaddingEnabled: false
        blurEnabled: Theme.frost.blur > 0
        blur: 1
        blurMax: Math.max(2, Theme.frost.blur)
        saturation: Theme.frost.saturation
        maskEnabled: true
        maskSource: mask
        maskThresholdMin: 0.5
        maskSpreadAtMin: 1
    }

    ShaderEffect {
        anchors.fill: parent
        visible: Theme.frost.grain > 0
        property size size: Qt.size(width, height)
        property real radius: root.radius
        property real amount: Theme.frost.grain
        fragmentShader: "qrc:/qt/qml/Launcher/qml/shaders/frostgrain.frag.qsb"
    }
}
