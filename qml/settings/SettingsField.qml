pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    id: field
    property alias label: name.text
    property bool marked: false
    property string markerText: qsTr("found automatically")

    Layout.fillWidth: true
    Layout.topMargin: Theme.layout.spacing
    spacing: Theme.layout.spacing / 2

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            id: name
            color: Theme.controls.labelColor
            font.pixelSize: Theme.controls.labelFontSize
        }
        Label {
            visible: field.marked
            Layout.fillWidth: true
            text: field.markerText
            color: Theme.settingsWindow.markerColor
            font.pixelSize: Theme.settingsWindow.markerFontSize
            elide: Text.ElideRight
        }
        Item {
            visible: !field.marked
            Layout.fillWidth: true
        }
    }
}
