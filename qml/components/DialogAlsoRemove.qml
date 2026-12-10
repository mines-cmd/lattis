pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// The line under an Uninstall dialog's rows: a divider and the tick "Also remove it from Lattis" with what it
// does. See docs/code/qml.md.
ColumnLayout {
    id: root

    property alias checked: box.checked
    property string hint
    property bool busy: false

    Layout.fillWidth: true
    spacing: Theme.gameEditor.rowSpacing

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: Theme.layout.hairlineWidth
        color: Theme.gameEditor.divider
    }
    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2

        SettingsCheckBox {
            id: box
            enabled: !root.busy
            text: qsTr("Also remove it from Lattis")
        }
        DialogHint {
            text: root.hint
        }
    }
}
