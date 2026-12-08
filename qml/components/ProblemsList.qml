pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // Entries of Problems.entries.
    property var problems: []
    // In a dialog the list sits on a card.
    property bool inDialog: false
    readonly property var removable: problems.map(p => p.message)
                                             .filter(m => Theme.unknownSetting(m).setting !== undefined)

    signal message(string text, var link)
    signal failed(string title, string error, var link)

    function removeUnknown(list) {
        const first = Theme.unknownSetting(list[0])
        const result = Theme.removeUnknownSettings(list)
        const undo = result.removed === 0 ? null : {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                const error = Theme.undoRemoveUnknownSettings(result.token)
                if (error !== "")
                    root.failed(qsTr("Couldn't undo"), error, null)
                return error === ""
            }
        }
        if (result.error !== "")
            root.failed(qsTr("Couldn't delete the setting"), qsTr("Could not delete %1").arg(result.error), undo)
        else if (list.length === 1)
            root.message(qsTr("Deleted %1").arg(first.setting), undo)
        else
            root.message(qsTr("Deleted %n unknown setting(s)", "", result.removed), undo)
    }

    function removeRomFolder(missing) {
        // From the file, not platformSettings, which catches up a moment after a write.
        const folders = () => Array.from(Library.writtenValue("platform", missing.platform, "rom_folders") ?? [])
        const before = folders()
        const at = before.indexOf(missing.folder)
        if (at < 0)
            return
        const problem = Library.setPlatformValue(missing.platform, "rom_folders",
                                                 before.filter(f => f !== missing.folder))
        if (problem !== "") {
            root.failed(qsTr("Couldn't remove the folder"), problem, null)
            return
        }
        root.message(qsTr("Removed a ROM folder from %1").arg(missing.name), {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                const now = folders()
                if (now.includes(missing.folder))
                    return true
                now.splice(Math.min(at, now.length), 0, missing.folder)
                const error = Library.setPlatformValue(missing.platform, "rom_folders", now)
                if (error !== "")
                    root.failed(qsTr("Couldn't undo"), qsTr("Could not undo: %1").arg(error), null)
                return error === ""
            }
        })
    }

    function open(file) {
        const failed = GameRunner.openFile(file)
        openError.text = failed === "" ? "" : qsTr("Could not open — path: %1").arg(failed)
    }

    spacing: Theme.layout.spacingSmall

    DialogCard {
        id: card

        readonly property real inset: root.inDialog ? Theme.settingsWindow.cardPadding : 0

        Layout.fillWidth: true
        Layout.preferredHeight: content.implicitHeight + 2 * inset
        fill: root.inDialog ? Theme.gameEditor.cardBackground : "transparent"
        fillEnd: root.inDialog ? Theme.gameEditor.cardBackgroundEnd : "transparent"
        border.width: root.inDialog ? Theme.gameEditor.cardBorderWidth : 0

        ColumnLayout {
            id: content

            anchors.fill: parent
            anchors.margins: card.inset
            spacing: 0

            // Above the list, so a long one can't push it off the window.
            RowLayout {
                id: deleteAll
                visible: root.removable.length > 1
                Layout.fillWidth: true
                Layout.margins: Theme.settingsWindow.rowPadding
                // In line with the rows' buttons.
                Layout.rightMargin: flick.endPadding
                spacing: Theme.layout.spacing

                PlainLabel {
                    Layout.fillWidth: true
                    text: qsTr("Delete %n unknown setting(s)?", "", root.removable.length)
                    color: Theme.controls.labelColor
                    wrapMode: Text.Wrap
                    font.pixelSize: Theme.controls.labelFontSize
                }
                SettingsButton {
                    danger: true
                    text: qsTr("Delete")
                    onClicked: root.removeUnknown(root.removable)
                }
            }

            SettingsDivider {
                visible: Theme.settingsWindow.rowDividers && deleteAll.visible
                Layout.leftMargin: Theme.settingsWindow.rowPadding
                Layout.rightMargin: flick.endPadding
            }

            Flickable {
                id: flick

                // The scroll bar is drawn over this padding.
                readonly property real endPadding: scrollBar.shown
                    ? Math.max(Theme.settingsWindow.rowPadding, scrollBar.reserve) : Theme.settingsWindow.rowPadding

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredHeight: Math.min(rows.implicitHeight, Theme.settingsWindow.problemsMaxHeight)
                clip: true
                contentHeight: rows.implicitHeight
                boundsBehavior: Flickable.StopAtBounds

                ScrollBar.vertical: SettingsScrollBar { id: scrollBar }

                ColumnLayout {
                    id: rows
                    width: flick.width
                    spacing: 0

                    Repeater {
                        model: root.problems

                        ColumnLayout {
                            id: entry
                            required property var modelData
                            required property int index
                            readonly property var unknown: Theme.unknownSetting(modelData.message)
                            readonly property var missing: Library.missingRomFolder(modelData.message)
                            Layout.fillWidth: true
                            spacing: 0

                            SettingsDivider {
                                visible: Theme.settingsWindow.rowDividers && entry.index > 0
                                Layout.leftMargin: Theme.settingsWindow.rowPadding
                                Layout.rightMargin: flick.endPadding
                            }

                            RowLayout {
                                Layout.fillWidth: true
                                Layout.margins: Theme.settingsWindow.rowPadding
                                Layout.rightMargin: flick.endPadding
                                spacing: Theme.layout.spacing

                                Icon {
                                    path: Icons.alertTriangleLine
                                    size: Theme.settingsWindow.problemsIconSize
                                    color: Theme.controls.problemsText
                                }
                                ColumnLayout {
                                    Layout.fillWidth: true
                                    spacing: 2

                                    PlainLabel {
                                        Layout.fillWidth: true
                                        text: entry.modelData.text
                                        color: Theme.controls.labelColor
                                        wrapMode: Text.Wrap
                                        font.pixelSize: Theme.controls.labelFontSize
                                    }
                                    PlainLabel {
                                        visible: entry.modelData.path !== ""
                                        Layout.fillWidth: true
                                        text: qsTr("%1 · line %2").arg(entry.modelData.path).arg(entry.modelData.line)
                                        color: Theme.controls.descriptionColor
                                        wrapMode: Text.Wrap
                                        font.pixelSize: Theme.controls.descriptionFontSize
                                    }
                                }
                                IconButton {
                                    visible: entry.unknown.setting !== undefined || entry.missing.folder !== undefined
                                    Layout.alignment: Qt.AlignVCenter
                                    plain: true
                                    implicitWidth: Theme.settingsWindow.problemsButtonSize
                                    implicitHeight: Theme.settingsWindow.problemsButtonSize
                                    iconSize: Theme.settingsWindow.problemsIconSize
                                    iconColor: Theme.menu.dangerText
                                    icon: Icons.deleteBin6Line
                                    tip: entry.missing.folder !== undefined
                                         ? qsTr("Remove %1 from %2").arg(entry.missing.folder).arg(entry.missing.name)
                                         : qsTr("Delete %1 from %2").arg(entry.unknown.setting ?? "")
                                                                    .arg(entry.unknown.file ?? "")
                                    onClicked: {
                                        if (entry.missing.folder !== undefined)
                                            root.removeRomFolder(entry.missing)
                                        else
                                            root.removeUnknown([entry.modelData.message])
                                    }
                                }
                                IconButton {
                                    visible: entry.modelData.file !== ""
                                    Layout.alignment: Qt.AlignVCenter
                                    plain: true
                                    implicitWidth: Theme.settingsWindow.problemsButtonSize
                                    implicitHeight: Theme.settingsWindow.problemsButtonSize
                                    iconSize: Theme.settingsWindow.problemsIconSize
                                    icon: Icons.openExternal
                                    tip: qsTr("Open the file")
                                    onClicked: root.open(entry.modelData.file)
                                }
                                IconButton {
                                    visible: entry.modelData.dismissable === true
                                    Layout.alignment: Qt.AlignVCenter
                                    plain: true
                                    implicitWidth: Theme.settingsWindow.problemsButtonSize
                                    implicitHeight: Theme.settingsWindow.problemsButtonSize
                                    iconSize: Theme.settingsWindow.problemsIconSize
                                    icon: Icons.close
                                    tip: qsTr("Dismiss")
                                    onClicked: Problems.dismiss(entry.modelData.message)
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    PlainLabel {
        id: openError
        visible: text !== ""
        Layout.fillWidth: true
        color: Theme.controls.problemsText
        wrapMode: Text.Wrap
        font.pixelSize: Theme.controls.descriptionFontSize
    }
}
