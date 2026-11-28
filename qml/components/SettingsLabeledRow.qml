pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

RowLayout {
    property alias label: name.text
    property alias note: noteLabel.text
    property alias labelFormat: name.textFormat

    Layout.fillWidth: true
    spacing: Theme.layout.spacing

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        Label {
            id: name
            Layout.fillWidth: true
            color: Theme.controls.labelColor
            font.pixelSize: Theme.controls.labelFontSize
            wrapMode: Text.WordWrap
        }
        SettingsNote {
            id: noteLabel
            Layout.fillWidth: true
            visible: text !== ""
        }
    }
}
