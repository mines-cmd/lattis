pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Loader {
    id: root

    required property int radius
    // For what floats above the page (popups, menus, toasts, the toolbar), which can sample all of it.
    property bool overlay: false
    // The host's fill and outline: a Rectangle doesn't paint its fill under its border, so a
    // see-through outline would ring the host with untinted blur.
    property color fill: "transparent"
    property int borderWidth: 0
    // Frosts although the theme has frost off.
    property bool forced: false

    // What floats over a large dialog would show the window behind it rather than the dialog.
    readonly property Item sampled: !(Theme.frost.enabled || forced) || (overlay && !largeDialog && Frosting.solidIn(Overlay.overlay)) ? null
        : Window.window !== Frosting.window ? null : overlay ? Frosting.source : Frosting.backdrop
    // What the host multiplies its own fill's alpha by.
    property real tint: sampled === null ? 1 : largeDialog ? Theme.frost.dialogTint : overlay ? Theme.frost.tint : Theme.frost.cardTint
    // The large dialog's own background, which frosts although what it holds and what floats over it do not.
    property bool largeDialog: false
    property point origin
    // Cards share the window's one blur of the backdrop; what floats above the page blurs its own.
    readonly property FrostBlur blurred: overlay || Window.window !== Frosting.window ? null : Frosting.blurred

    function track() {
        origin = mapToItem(sampled, 0, 0)
    }

    anchors.fill: parent
    // Under the host's own fill.
    z: -1
    active: sampled !== null
    onLoaded: track()

    // Scrolling and popup transitions move the host without changing anything a binding could follow.
    Connections {
        target: root.active ? root.Window.window : null
        function onAfterAnimating() { root.track() }
    }

    sourceComponent: root.blurred ? slice : layer

    component Rim: Rectangle {
        anchors.fill: parent
        radius: root.radius
        color: "transparent"
        border.width: root.borderWidth
        border.color: Qt.alpha(root.fill, root.fill.a * root.tint)
    }

    Component {
        id: slice
        FrostSlice {
            blurred: root.blurred
            origin: root.origin
            radius: root.radius
            Rim {}
        }
    }
    Component {
        id: layer
        FrostLayer {
            source: root.sampled
            origin: root.origin
            radius: root.radius
            Rim {}
        }
    }
}
