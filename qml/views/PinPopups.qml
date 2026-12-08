pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
Item {
    id: root

    required property Item host
    property string popDirection: "right"

    readonly property var iconPopup: picker.item
    readonly property string openId: (menu.popup?.visible ?? false) ? menu.popup.pin.id
                                     : (iconPopup?.visible ?? false) ? iconPopup.collection.id : ""

    signal editRequested(string id)
    signal unpinRequested(string id)
    signal failed(string title, string error)

    function openMenu(pin, x, y) {
        iconPopup?.close()
        menu.openAt(host, pin, x, y)
    }

    function openIconPicker(pin, x, y) {
        picker.active = true
        const popup = iconPopup
        popup.collection = pin
        popup.x = x
        popup.y = y
        popup.open()
    }

    ReopeningMenu {
        id: menu
        key: "pin"
        // Opened once the menu is gone: the menu hands the focus back as it goes, which would take it
        // from the picker.
        property var iconFor: null
        source: "PinMenu.qml"
        onLoaded: item.popDirection = root.popDirection
    }
    Connections {
        target: menu.item
        function onClosed() {
            const then = menu.iconFor
            menu.iconFor = null
            menu.reopenNext()
            if (then)
                root.openIconPicker(then.pin, then.x, then.y)
        }
        function onEditRequested(id) { root.editRequested(id) }
        function onIconRequested(id) { menu.iconFor = { pin: menu.popup.pin, x: menu.popup.x, y: menu.popup.y } }
        function onUnpinRequested(id) { root.unpinRequested(id) }
    }

    Loader {
        id: picker
        active: false
        source: "../components/CollectionIconPicker.qml"
        onLoaded: item.parent = root.host
    }
    Connections {
        target: picker.item
        function onFailed(title, error) { root.failed(title, error) }
    }
}
