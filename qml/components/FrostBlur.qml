pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects

// See docs/code/qml.md.
MultiEffect {
    id: root

    required property Item backdrop

    // Drawn only as a texture, for the slices.
    visible: false
    layer.enabled: true
    layer.smooth: true
    layer.textureSize: capture.textureSize
    source: ShaderEffectSource {
        id: capture
        parent: root
        visible: false
        anchors.fill: parent
        sourceItem: root.backdrop
        textureSize: Qt.size(Math.ceil(width / 2), Math.ceil(height / 2))
        smooth: true
    }
    autoPaddingEnabled: false
    blurEnabled: Theme.frost.blur > 0
    blur: 1
    blurMax: Math.max(2, Theme.frost.blur)
    saturation: Theme.frost.saturation
}
