pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects

// See docs/code/qml.md.
MultiEffect {
    id: root

    required property Item backdrop
    // The whole effect runs this much smaller than the window: the blur hides it.
    readonly property int shrink: 4

    width: Math.ceil(backdrop.width / shrink)
    height: Math.ceil(backdrop.height / shrink)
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
        textureSize: Qt.size(root.width, root.height)
        smooth: true
    }
    autoPaddingEnabled: false
    blurEnabled: Theme.frost.blur > 0
    blur: 1
    blurMax: Math.max(2, Math.round(Theme.frost.blur / shrink))
    saturation: Theme.frost.saturation
}
