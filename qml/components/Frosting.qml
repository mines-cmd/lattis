pragma Singleton
import QtQuick

// See docs/code/qml.md.
QtObject {
    // The overlay of every window that has a large dialog showing, once per dialog.
    property var solidOverlays: []

    // The main window's layers that Frost samples, set by it; other windows have none.
    property Window window: null
    property Item source: null
    property Item backdrop: null
    property FrostBlur blurred: null

    function enterSolid(overlay) { solidOverlays = [...solidOverlays, overlay] }

    function leaveSolid(overlay) {
        const at = solidOverlays.indexOf(overlay)
        if (at >= 0)
            solidOverlays = solidOverlays.filter((_, i) => i !== at)
    }

    function solidIn(overlay): bool { return overlay !== null && solidOverlays.includes(overlay) }

    // False inside a large dialog, whose background alone frosts: its cards and controls take their solid colors.
    // Under a page that shows the backdrop, where `backdrop.pages` frosts cards and buttons.
    function onPage(item): bool {
        for (let at = item; at; at = at.parent)
            if (at.backdropPage === true)
                return true
        return false
    }

    function on(item): bool {
        if (!Theme.frost.enabled)
            return false
        for (let at = item; at; at = at.parent)
            if (at.frostSolid === true)
                return false
        return true
    }
}
