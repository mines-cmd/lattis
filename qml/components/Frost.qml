pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Loader {
    id: root

    required property int radius
    // For what floats above the page (popups, menus, toasts, the toolbar), which can sample all of it.
    property bool overlay: false

    // What floats over a large dialog would show the window behind it rather than the dialog.
    readonly property Item source: !Theme.frost.enabled || (overlay && !largeDialog && Frosting.solidIn(Overlay.overlay)) ? null
        : (overlay ? Window.window?.frostSource : Window.window?.frostBackdrop) ?? null
    // What the host multiplies its own fill's alpha by.
    readonly property real tint: source === null ? 1 : largeDialog ? Theme.frost.dialogTint : overlay ? Theme.frost.tint : Theme.frost.cardTint
    // The large dialog's own background, which frosts although what it holds and what floats over it do not.
    property bool largeDialog: false
    property point origin
    // Cards share the window's one blur of the backdrop; what floats above the page blurs its own.
    readonly property FrostBlur blurred: overlay ? null : (Window.window?.frostBlurred as FrostBlur) ?? null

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

    sourceComponent: root.blurred ? slice : layer

    Component {
        id: slice
        FrostSlice {
            blurred: root.blurred
            origin: root.origin
            radius: root.radius
        }
    }
    Component {
        id: layer
        FrostLayer {
            source: root.source
            origin: root.origin
            radius: root.radius
        }
    }
}
