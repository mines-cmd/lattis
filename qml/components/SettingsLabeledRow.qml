pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

RowLayout {
    id: row

    property alias label: name.text
    property alias note: noteLabel.text
    property alias noteColor: noteLabel.color
    // What the label means, as a tooltip on a ? after it, for a setting whose note would be too long to keep on show.
    property alias help: helpTip.text
    property alias labelFormat: name.textFormat
    // A muted line at the right, before the controls ("Updated 2 days ago").
    property alias status: statusLabel.text
    property alias statusColor: statusLabel.color
    signal linkActivated(string link)

    Layout.fillWidth: true
    spacing: Theme.layout.spacing

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 2
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacingSmall

            Label {
                id: name
                Layout.fillWidth: !helpTip.visible
                color: Theme.controls.labelColor
                font.pixelSize: Theme.controls.labelFontSize
                wrapMode: Text.WordWrap
            }
            HelpTip {
                id: helpTip
                target: name
            }
            Item {
                visible: helpTip.visible
                Layout.fillWidth: true
            }
        }
        SettingsNote {
            id: noteLabel
            Layout.fillWidth: true
            visible: text !== ""
            linkColor: Theme.gameEditor.linkColor
            onLinkActivated: link => row.linkActivated(link)
        }
    }
    Label {
        id: statusLabel
        visible: text !== ""
        textFormat: Text.PlainText
        Layout.alignment: Qt.AlignVCenter
        // A long state (a failure's reason) wraps instead of pushing the label and controls aside.
        Layout.maximumWidth: row.width * 0.4
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignRight
        color: Theme.controls.descriptionColor
        font.pixelSize: Theme.controls.descriptionFontSize
    }
}
