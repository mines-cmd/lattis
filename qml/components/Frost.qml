pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Loader {
    id: root

    required property int radius
    // For what floats above the page (popups, menus, toasts, the toolbar), which can sample all of it.
    property bool overlay: false

    readonly property Item source: !Theme.frost.enabled ? null
        : (overlay ? Window.window?.frostSource : Window.window?.frostBackdrop) ?? null
    // What the host multiplies its own fill's alpha by.
    readonly property real tint: source === null ? 1 : overlay ? Theme.frost.tint : Theme.frost.cardTint
    property point origin

    function track() {
        origin = mapToItem(source, 0, 0)
    }

    anchors.fill: parent
    // Under the host's own fill.
    z: -1
    active: source !== null
    onLoaded: track()

    // Scrolling and popup transitions move the host without changing anything a binding could follow.
    Connections {
        target: root.active ? root.Window.window : null
        function onAfterAnimating() { root.track() }
    }

    sourceComponent: FrostLayer {
        source: root.source
        origin: root.origin
        radius: root.radius
    }
}
