pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Surface {
    id: root

    fill: Theme.palette.background
    fillEnd: Theme.palette.backgroundEnd
    direction: Theme.palette.gradientDirection

    Loader {
        anchors.fill: parent
        active: Theme.backdrop.pages
        sourceComponent: ShaderEffectSource {
            readonly property var host: root.Window.window
            sourceItem: host?.frostBackdrop ?? null
        }
    }
}
