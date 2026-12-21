pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A line of text with an icon in a tinted strip, inside a settings card. See docs/code/qml.md.
Rectangle {
    id: root

    property string text
    property string iconPath: Icons.informationLine
    // The amber look, for something that holds an action back.
    property bool warning: false
    // The outline; off for a strip that is only a quiet note.
    property bool outlined: true
    property int textFormat: Text.PlainText
    default property alias actions: actionRow.data

    Layout.fillWidth: true
    implicitHeight: content.implicitHeight + 2 * Theme.layout.spacingSmall
    radius: Theme.notice.radius
    color: Qt.alpha(warning ? Theme.notice.warningTint : Theme.notice.neutralTint, Theme.notice.tintOpacity)
    border.color: warning ? Theme.notice.warningBorder : Theme.notice.neutralBorder
    border.width: outlined ? Theme.notice.borderWidth : 0

    RowLayout {
        id: content
        anchors.fill: parent
        anchors.leftMargin: Theme.notice.padding
        anchors.rightMargin: Theme.notice.padding
        spacing: Theme.layout.spacing

        Icon {
            Layout.alignment: Qt.AlignVCenter
            path: root.iconPath
            size: Theme.controls.descriptionFontSize + 2
            color: root.warning ? Theme.notice.warningIcon : Theme.notice.neutralIcon
        }
        Label {
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.WordWrap
            textFormat: root.textFormat
            text: root.text
            color: root.warning ? Theme.notice.warningText : Theme.notice.neutralText
            font.pixelSize: Theme.controls.descriptionFontSize
        }
        RowLayout {
            id: actionRow
            spacing: Theme.layout.spacing
        }
    }
}
