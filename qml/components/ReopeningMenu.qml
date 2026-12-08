pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Loader {
    id: root

    // The menu's property that holds what it is about.
    required property string key
    property double closedAt: 0
    property var next: null

    // Untyped: the menus differ.
    readonly property var popup: item

    active: false

    function openAt(parentItem, entry, x, y) {
        active = true
        const menu = popup
        if (menu.visible) {
            // The right press outside the menu has already started closing it by the time it reaches
            // the button, and popup() during the exit transition only moves the closing menu.
            next = entry.id === menu[key].id ? null : { parentItem, entry, x, y }
            menu.close()
            return
        }
        if (entry.id === menu[key].id && Date.now() - closedAt < 200)
            return
        menu[key] = entry
        menu.popup(parentItem, x, y)
    }

    // For the menu's closed(), through a Connections: a connected function would outlive its context.
    function reopenNext() {
        closedAt = Date.now()
        const then = next
        next = null
        // Later: right after closed(), Popup restores the opacity and scale the exit transition
        // changed, which would show the reopened menu whole for a frame before it springs in.
        if (then)
            Qt.callLater(root.openAt, then.parentItem, then.entry, then.x, then.y)
    }
}
