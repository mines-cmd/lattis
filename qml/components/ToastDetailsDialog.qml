pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    // A toast with `details`, as ToastStack had it when "Show" was pressed.
    property var entry: ({})
    readonly property var action: entry.action ?? null

    // The action's button was pressed.
    signal acted(var entry)

    function openFor(toast) {
        entry = toast
        open()
    }

    carded: false
    title: entry.text ?? ""

    onOpened: closeButton.forceActiveFocus()

    // A message with a long path or a list of files stays inside the window and scrolls.
    Flickable {
        id: view
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: message.implicitHeight
        Layout.maximumHeight: Math.max(0, (root.parent?.height ?? 0) / 2)
        contentWidth: width
        contentHeight: message.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: SettingsScrollBar { id: bar }

        PlainLabel {
            id: message
            width: view.width - (bar.shown ? bar.reserve : 0)
            text: root.entry.details ?? ""
            // A path has no spaces to break at.
            wrapMode: Text.Wrap
            color: Theme.gameEditor.labelColor
        }
    }

    footer: [
        SettingsButton {
            id: closeButton
            text: qsTr("Close")
            primary: root.action === null
            onClicked: root.close()
        },
        SettingsButton {
            visible: root.action !== null
            text: root.action?.text ?? ""
            primary: true
            onClicked: {
                root.close()
                root.acted(root.entry)
            }
        }
    ]
}
