pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Move the folders an Import set aside to the trash?" The notification center's row asks it before it deletes. See
// docs/code/qml.md.
MotionPopup {
    id: root

    // The notice being asked about (an entry of Backups.notices).
    property var notice: ({})

    signal failed(string title, string error)
    // The folders went to the trash.
    signal deleted(var notice)

    function ask(notice) {
        root.notice = notice
        open()
    }

    parent: Overlay.overlay
    anchors.centerIn: parent
    width: Math.min(Theme.gameEditor.confirmWidth, parent.width - 2 * Theme.gameEditor.padding)
    modal: true
    focus: true
    padding: Theme.gameEditor.padding
    Overlay.modal: Scrim {}
    background: Surface {
        radius: Theme.gameEditor.radius
        fill: Theme.gameEditor.background
        fillEnd: Theme.gameEditor.backgroundEnd
        direction: Theme.gameEditor.gradientDirection
        border.color: Theme.gameEditor.border
        border.width: Theme.gameEditor.borderWidth
    }

    onOpened: cancelButton.forceActiveFocus()

    contentItem: ColumnLayout {
        spacing: Theme.gameEditor.rowSpacing

        Label {
            Layout.fillWidth: true
            text: qsTr("Move %1 to the trash?").arg(root.notice.places ?? "")
            color: Theme.gameEditor.headingColor
            font.weight: Theme.font.strongWeight
            wrapMode: Text.WordWrap
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            text: qsTr("What you had before the import. What was restored stays.")
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Item { Layout.fillWidth: true }
            SettingsButton {
                id: cancelButton
                text: qsTr("Cancel")
                onClicked: root.close()
            }
            SettingsButton {
                text: qsTr("Move to trash")
                danger: true
                onClicked: {
                    root.close()
                    const notice = root.notice
                    const e = Backups.deleteMovedAside(notice.index)
                    if (e !== "")
                        root.failed(qsTr("Couldn't move to the trash"), e)
                    else
                        root.deleted(notice)
                }
            }
        }
    }
}
