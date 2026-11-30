pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
SettingsMenuItem {
    checkRow: true
    keepOpen: true
    // Most of what these rows name comes from a file: a tag, a collection, a platform.
    textFormat: Text.PlainText
    // AbstractButton's own toggled(): Qt emits it only when it toggles the item itself, which keepOpen prevents.
    onActivated: toggled()
}
