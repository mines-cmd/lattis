pragma ComponentBehavior: Bound
import QtQuick

// See docs/code/qml.md.
SettingsMenuItem {
    checkRow: true
    keepOpen: true
    // AbstractButton's own toggled(): Qt emits it only when it toggles the item itself, which keepOpen prevents.
    onActivated: toggled()
}
