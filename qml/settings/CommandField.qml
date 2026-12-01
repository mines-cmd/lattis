pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A command to run in a terminal, in a box with Copy.
RowLayout {
    id: root

    property string command

    Layout.fillWidth: true
    spacing: Theme.controls.controlSpacing

    Rectangle {
        Layout.fillWidth: true
        implicitHeight: commandText.implicitHeight + 12
        radius: Theme.controls.inputRadius
        color: Theme.controls.inputBackground
        border.color: Theme.controls.inputBorder
        border.width: Theme.controls.inputBorderWidth

        TextEdit {
            id: commandText
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.verticalCenter: parent.verticalCenter
            anchors.margins: Theme.layout.spacing
            text: root.command
            textFormat: TextEdit.PlainText
            readOnly: true
            selectByMouse: true
            wrapMode: TextEdit.WrapAnywhere
            color: Theme.controls.inputText
            selectionColor: Theme.controls.inputBorderFocus
            font.pixelSize: Theme.controls.descriptionFontSize
        }
    }
    SettingsButton {
        text: qsTr("Copy")
        tip: qsTr("Copy the command, to run it in a terminal")
        onClicked: {
            commandText.selectAll()
            commandText.copy()
            commandText.deselect()
        }
    }
}
