pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Rectangle {
    id: root

    // [{name, text}], plain text both: a button's label and what it does.
    property var choices: []

    // A path or a title may hold what StyledText reads as markup.
    function escaped(text) {
        return String(text).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    Layout.fillWidth: true
    Layout.preferredWidth: 0
    implicitHeight: column.height
    color: "transparent"
    radius: Theme.radius.small
    border.color: Theme.controls.inputBorder
    border.width: Theme.layout.borderWidth

    Column {
        id: column
        width: parent.width

        Repeater {
            model: root.choices

            Column {
                id: choice
                required property var modelData
                required property int index
                width: column.width

                Rectangle {
                    visible: choice.index > 0
                    width: parent.width
                    height: Theme.layout.borderWidth
                    color: Theme.controls.inputBorder
                }

                Label {
                    x: 2 * Theme.layout.spacing
                    width: choice.width - 4 * Theme.layout.spacing
                    topPadding: Theme.layout.spacing
                    bottomPadding: Theme.layout.spacing
                    wrapMode: Text.Wrap
                    textFormat: Text.StyledText
                    color: Theme.gameEditor.hintColor
                    text: "<font color='%1'>%2</font> %3".arg(Theme.gameEditor.headingColor)
                              .arg(root.escaped(choice.modelData.name)).arg(root.escaped(choice.modelData.text))
                }
            }
        }
    }
}
