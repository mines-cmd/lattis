pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // Entries of Problems.entries.
    property var problems: []
    readonly property var removable: problems.map(p => p.message)
                                             .filter(m => Theme.unknownSetting(m).setting !== undefined)

    signal message(string text, var link)

    function removeUnknown(list) {
        const first = Theme.unknownSetting(list[0])
        const result = Theme.removeUnknownSettings(list)
        const undo = result.removed === 0 ? null : {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                const error = Theme.undoRemoveUnknownSettings()
                if (error !== "")
                    root.message(qsTr("Could not undo: %1").arg(error), null)
            }
        }
        if (result.error !== "")
            root.message(qsTr("Could not delete %1").arg(result.error), undo)
        else if (list.length === 1)
            root.message(qsTr("Deleted %1 from %2").arg(first.setting).arg(first.file), undo)
        else
            root.message(qsTr("Deleted %n unknown setting(s)", "", result.removed), undo)
    }

    function open(file) {
        const failed = GameRunner.openFile(file)
        openError.text = failed === "" ? "" : qsTr("Could not open — path: %1").arg(failed)
    }

    spacing: Theme.layout.spacingSmall

    // Above the list, so a long one can't push it off the window.
    SettingsButton {
        visible: root.removable.length > 1
        Layout.alignment: Qt.AlignRight
        // In line with the rows' buttons, which leave the scroll bar its room.
        Layout.rightMargin: scrollBar.reserve
        danger: true
        text: qsTr("Delete %n unknown setting(s)", "", root.removable.length)
        onClicked: root.removeUnknown(root.removable)
    }

    Flickable {
        id: flick
        Layout.fillWidth: true
        Layout.preferredHeight: Math.min(contentHeight, Theme.settingsWindow.problemsMaxHeight)
        clip: true
        contentHeight: rows.implicitHeight
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: SettingsScrollBar { id: scrollBar }

        ColumnLayout {
            id: rows
            width: flick.width - scrollBar.reserve
            spacing: Theme.layout.spacingSmall

            Repeater {
                model: root.problems

                RowLayout {
                    id: row
                    required property var modelData
                    readonly property var unknown: Theme.unknownSetting(modelData.message)
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    PlainLabel {
                        Layout.fillWidth: true
                        text: row.modelData.message
                        color: Theme.controls.problemsText
                        wrapMode: Text.Wrap
                        font.pixelSize: Theme.controls.descriptionFontSize
                    }
                    IconButton {
                        visible: row.unknown.setting !== undefined
                        Layout.alignment: Qt.AlignVCenter
                        plain: true
                        implicitWidth: Theme.settingsWindow.problemsButtonSize
                        implicitHeight: Theme.settingsWindow.problemsButtonSize
                        iconSize: Theme.settingsWindow.problemsIconSize
                        iconColor: Theme.controls.problemsText
                        icon: Icons.deleteBin6Line
                        tip: qsTr("Delete %1 from %2").arg(row.unknown.setting ?? "").arg(row.unknown.file ?? "")
                        onClicked: root.removeUnknown([row.modelData.message])
                    }
                    IconButton {
                        visible: row.modelData.file !== ""
                        Layout.alignment: Qt.AlignVCenter
                        plain: true
                        implicitWidth: Theme.settingsWindow.problemsButtonSize
                        implicitHeight: Theme.settingsWindow.problemsButtonSize
                        iconSize: Theme.settingsWindow.problemsIconSize
                        iconColor: Theme.controls.problemsText
                        icon: Icons.openExternal
                        tip: qsTr("Open the file")
                        onClicked: root.open(row.modelData.file)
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
