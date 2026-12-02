pragma Singleton
import QtQuick

// See docs/code/qml.md.
QtObject {
    // The overlay of every window that has a modal dialog showing, once per dialog.
    property var overlays: []

    function enter(overlay) { overlays = [...overlays, overlay] }

    function leave(overlay) {
        const at = overlays.indexOf(overlay)
        if (at >= 0)
            overlays = overlays.filter((_, i) => i !== at)
    }

    function showingIn(overlay): bool { return overlay !== null && overlays.includes(overlay) }
}
