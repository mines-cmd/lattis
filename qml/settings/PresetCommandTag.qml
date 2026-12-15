pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A preset's command as a small chip; a tooltip shows it whole when it is cut. See docs/code/qml.md.
Rectangle {
    id: tag

    required property string adds
    readonly property string command: adds.replace(/ %command%$/, "")

    Layout.minimumWidth: 0
    implicitWidth: commandText.implicitWidth + 2 * Theme.layout.spacing
    implicitHeight: commandText.implicitHeight + Theme.layout.spacingSmall
    radius: Theme.controls.inputRadius / 2
    color: Theme.controls.inputBackground

    Label {
        id: commandText
        anchors.fill: parent
        anchors.leftMargin: Theme.layout.spacing
        anchors.rightMargin: Theme.layout.spacing
        verticalAlignment: Text.AlignVCenter
        text: tag.command
        textFormat: Text.PlainText
        color: Theme.controls.descriptionColor
        font.family: Theme.font.monoFamily
        font.pixelSize: Theme.controls.descriptionFontSize
        elide: Text.ElideRight
    }
    HoverHandler { id: commandHover }
    ToolTip {
        visible: commandText.truncated && commandHover.hovered
        delay: Theme.tooltip.delay
        text: tag.adds
    }
}
