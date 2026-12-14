pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    property string version: ""
    property string notes: ""
    // Replaces the "What's new in Lattis" title, e.g. for emulator updates.
    property string heading: ""
    // [{title, notes}]: when set, each one is shown under its own title instead of `notes`.
    property var sections: []

    carded: true
    size: "medium"
    title: heading !== "" ? heading : qsTr("What's new in Lattis %1").arg(version)
    width: Math.min(Theme.gameEditor.whatsNewWidth, parent.width - 2 * Theme.gameEditor.padding)
    height: Math.min(implicitHeight, Math.round(parent.height * Theme.gameEditor.whatsNewHeightPercent / 100))

    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: notesView.contentHeight + 2 * notesView.anchors.margins
        color: root.sections.length === 0 ? Theme.gameEditor.updateNotesBackground : "transparent"
        radius: Theme.gameEditor.updateNotesRadius
        border.color: root.sections.length === 0 ? Theme.settingsWindow.cardBorder : "transparent"
        border.width: Theme.settingsWindow.cardBorderWidth
        clip: true

        Flickable {
            id: notesView
            anchors.fill: parent
            anchors.margins: root.sections.length === 0 ? Theme.gameEditor.updateNotesPadding : 0
            contentWidth: width
            contentHeight: column.implicitHeight
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: SettingsScrollBar { id: bar }

            // The notes keep this room whether or not the bar shows: a picture shrinking with them would hide
            // the bar, grow back and show it again, forever.
            readonly property real barRoom: Theme.layout.spacing * 2

            ColumnLayout {
                id: column
                width: notesView.width - (bar.shown ? notesView.barRoom : 0)
                spacing: root.sections.length === 0 ? 0 : Theme.layout.spacing

                ReleaseNotes {
                    Layout.fillWidth: true
                    Layout.rightMargin: bar.shown ? 0 : notesView.barRoom
                    visible: root.sections.length === 0
                    markdown: root.notes
                }

                Repeater {
                    model: root.sections

                    Rectangle {
                        id: sectionCard
                        required property var modelData
                        Layout.fillWidth: true
                        implicitHeight: card.implicitHeight + 2 * Theme.gameEditor.updateNotesPadding
                        color: Theme.gameEditor.updateNotesBackground
                        radius: Theme.gameEditor.updateNotesRadius
                        border.color: Theme.settingsWindow.cardBorder
                        border.width: Theme.settingsWindow.cardBorderWidth

                        ColumnLayout {
                            id: card
                            anchors.fill: parent
                            anchors.margins: Theme.gameEditor.updateNotesPadding
                            spacing: Theme.layout.spacing

                            PlainLabel {
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                font.bold: true
                                font.pixelSize: Theme.font.size * 1.8
                                color: Theme.gameEditor.updateNotesText
                                text: sectionCard.modelData.title
                            }

                            ReleaseNotes {
                                Layout.fillWidth: true
                                Layout.rightMargin: bar.shown ? 0 : notesView.barRoom
                                markdown: sectionCard.modelData.notes
                            }
                        }
                    }
                }
            }
        }
    }
}
