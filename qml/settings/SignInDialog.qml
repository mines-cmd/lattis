pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    default property alias above: column.data
    property string message
    // The message says something went wrong.
    property bool problem: false
    // The filled button after Cancel; none while empty.
    property string actionText
    signal action()
    // False drops what is above the message, and its room.
    property bool showsAbove: true

    carded: false
    size: "small"
    scrim: false

    width: Math.min(Theme.gameEditor.signInWidth, parent.width - 2 * Theme.gameEditor.padding)

    onOpened: cancelButton.forceActiveFocus()

    ColumnLayout {
        id: column
        visible: root.showsAbove
        Layout.fillWidth: true
        // A layout is otherwise no wider than its widest child that does not fill.
        Layout.maximumWidth: Number.POSITIVE_INFINITY
        spacing: Theme.gameEditor.rowSpacing
    }

    PlainLabel {
        Layout.fillWidth: true
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: root.problem ? Theme.controls.problemsText : Theme.gameEditor.labelColor
        text: root.message
    }

    footer: [
        SettingsButton {
            id: cancelButton
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            visible: root.actionText !== ""
            text: root.actionText
            primary: true
            onClicked: root.action()
        }
    ]
}
