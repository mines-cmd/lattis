pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Rectangle {
    id: root

    // One game's (or emulator's) backups, newest first: [{path, when, name, size}].
    property var backups: []
    // The backup key the archives belong to: what GameSaves renames, removes and undoes by.
    property string gameId
    property bool cloudSync: false
    // The Library overview's lines: the name (or date), its pills and the other one in a single row, flat, with Restore
    // an outline that shows once the row is lit, instead of the name (or date) over its details.
    property bool columns: false
    // Where the text starts and how far from the right edge the actions end; the overview lines the backups up with the
    // game's title, while the row's fills run to the edge.
    property real leftInset: Theme.gameEditor.cardPadding
    property real rightInset: Theme.gameEditor.cardPadding
    // The actions dim until the row is hovered or has focus.
    property bool faintActions: false
    // A line over the first row too; the overview's box has its border there.
    property bool topDivider: true
    // The card's corner radius, for the tint of the last row to follow it.
    property real cornerRadius: 0
    // The newest this many archives; the rest wait behind "Show all". 0 shows every one.
    property int limit: 0
    // Where the list stops and scrolls; 0 lets it grow with its rows.
    property real maxHeight: 0
    // How faint the actions are while `faintActions` holds them back.
    property real faintOpacity: Theme.controls.skippedOpacity
    readonly property bool restoring: Backups.importing
    property bool showAll: false
    // The latest, then the named ones, then the rest; each group newest first.
    readonly property var ordered: backups.length < 2 ? backups : [backups[0],
        ...backups.slice(1).filter(b => b.name !== ""), ...backups.slice(1).filter(b => b.name === "")]
    readonly property var shown: limit > 0 && !showAll ? ordered.slice(0, limit) : ordered
    readonly property int older: backups.length - shown.length
    readonly property real olderBytes: ordered.slice(shown.length).reduce((sum, b) => sum + (b.bytes ?? 0), 0)
    // The line the keys are on (-1: none), drawn like a hovered one.
    property int current: -1
    readonly property int count: shown.length

    signal undoOffered(string text, var link)
    signal failed(string title, string error)

    function restore(archive) {
        const error = Backups.restoreGameSaves(archive)
        if (error !== "")
            failed(qsTr("Couldn't restore the backup"), error)
    }

    function rename(archive, name) {
        const error = GameSaves.rename(gameId, archive, name)
        if (error !== "")
            failed(qsTr("Couldn't rename the backup"), error)
    }

    function removeCurrent() {
        if (current >= 0 && current < shown.length)
            remove(shown[current].path)
    }

    function showInFolder(archive) {
        const error = GameRunner.openPath(archive.substring(0, archive.lastIndexOf("/")))
        if (error !== "")
            failed(qsTr("Couldn't open the folder"), error)
    }

    function remove(archive) {
        // Held here: the row is gone once the backup is.
        const id = gameId
        const error = GameSaves.remove(id, archive)
        if (error !== "") {
            failed(qsTr("Couldn't delete the backup"), error)
            return
        }
        undoOffered(qsTr("Backup deleted"), {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                const problem = GameSaves.undoRemove(id, archive)
                if (problem !== "")
                    SettingUndo.failed(qsTr("Couldn't undo"), problem)
                return problem === ""
            }
        })
    }

    visible: backups.length > 0
    Layout.fillWidth: true
    Layout.preferredHeight: maxHeight > 0 ? Math.min(list.contentHeight, maxHeight) : list.contentHeight
    implicitHeight: Layout.preferredHeight
    radius: Theme.controls.inputRadius
    color: Theme.gameEditor.background
    border.color: Theme.gameEditor.cardBorder
    border.width: Theme.gameEditor.cardBorderWidth
    clip: true

    ListView {
        id: list
        anchors.fill: parent
        spacing: 0
        clip: true
        model: root.shown
        boundsBehavior: Flickable.StopAtBounds
        // The Flickable passes the wheel on once it hits an end; the WheelHandler below scrolls instead and keeps it.
        interactive: false
        ScrollBar.vertical: SettingsScrollBar { id: bar }

        // At the end of the list the wheel would otherwise reach the page behind it.
        MouseArea {
            parent: list
            anchors.fill: parent
            z: 1
            enabled: list.contentHeight > list.height
            acceptedButtons: Qt.NoButton
            onWheel: wheel => {
                const dy = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y : wheel.angleDelta.y / 2
                list.contentY = Math.max(0, Math.min(list.contentHeight - list.height, list.contentY - dy))
                wheel.accepted = true
            }
        }

        footer: Item {
            width: ListView.view.width
            visible: root.older > 0
            implicitHeight: visible ? fold.implicitHeight : 0
            height: implicitHeight

            FoldFooter {
                id: fold
                anchors.fill: parent
                cornerRadius: root.cornerRadius
                text: qsTr("Show %n more backup(s)", "", root.older)
                      + (root.olderBytes > 0 ? " · " + Library.sizeText(root.olderBytes) : "")
                onClicked: root.showAll = true
            }
        }

        delegate: Item {
            id: backupRow
            required property var modelData
            required property int index
            width: ListView.view.width - (bar.shown ? bar.reserve : 0)
            implicitHeight: rowContent.implicitHeight + 2 * Theme.gameEditor.rowSpacing
            height: implicitHeight

            property bool renaming: false
            property bool confirming: false
            readonly property bool named: modelData.name !== ""
            readonly property bool idle: !renaming && !confirming
            property bool renameAfterMenu: false
            readonly property bool actionsLit: !root.faintActions || rowHover.hovered || backupRow.index === root.current
                || restoreButton.activeFocus || moreButton.activeFocus || moreMenu.opened
            readonly property bool lastRow: backupRow.index === root.shown.length - 1 && root.older === 0
            // Below the last of a longer list the menu would cover what follows the card (the Save locations header).
            readonly property bool menuAbove: backupRow.index === root.shown.length - 1 && backupRow.index >= 2

            function finishRename() {
                if (!renaming)
                    return
                renaming = false
                if (nameField.text.trim() !== modelData.name)
                    root.rename(modelData.path, nameField.text)
            }

            function cancelRename() {
                nameField.text = modelData.name
                renaming = false
            }

            HoverHandler { id: rowHover }

            Rectangle {
                readonly property color tint: Theme.controls.hover
                anchors.fill: parent
                anchors.topMargin: 1
                color: backupRow.index === root.current ? tint
                     : rowHover.hovered || moreMenu.opened ? Qt.alpha(tint, tint.a * Theme.gameEditor.rowHoverStrength)
                     : Qt.alpha(tint, 0)
                Behavior on color { enabled: Motion.fades; MotionColor {} }
                bottomLeftRadius: backupRow.lastRow ? root.cornerRadius : 0
                bottomRightRadius: bottomLeftRadius
            }
            Rectangle {
                visible: root.columns && backupRow.index === root.current
                width: Theme.overview.savesCursorWidth
                height: parent.height - 1
                y: 1
                color: Theme.palette.accent
            }
            Rectangle {
                visible: backupRow.index > 0 || root.topDivider
                width: parent.width
                height: 1
                color: Theme.settingsWindow.rowDivider
            }
            RowLayout {
                id: rowContent
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: root.leftInset
                anchors.rightMargin: root.rightInset
                spacing: Theme.layout.spacing

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: backupRow.idle && !root.columns
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Theme.layout.spacing

                        PlainLabel {
                            Layout.maximumWidth: backupRow.width / 2
                            text: backupRow.named ? backupRow.modelData.name : backupRow.modelData.when
                            color: Theme.palette.text
                            elide: Text.ElideRight
                        }
                        StatusPill {
                            visible: backupRow.index === 0
                            text: qsTr("Latest")
                            tint: Theme.notice.tint
                        }
                        StatusPill {
                            visible: backupRow.named
                            iconPath: Icons.pinLine
                            text: qsTr("Kept")
                            tint: Theme.notice.warningTint
                        }
                        Item { Layout.fillWidth: true }
                    }
                    Label {
                        Layout.fillWidth: true
                        text: backupRow.named ? qsTr("%1 · %2").arg(backupRow.modelData.when).arg(backupRow.modelData.size)
                            : backupRow.modelData.size
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                        elide: Text.ElideRight
                    }
                }
                RowLayout {
                    visible: backupRow.idle && root.columns
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    PlainLabel {
                        Layout.maximumWidth: backupRow.width / 2
                        text: backupRow.named ? backupRow.modelData.name : backupRow.modelData.when
                        color: Theme.palette.text
                        elide: Text.ElideRight
                    }
                    StatusPill {
                        visible: backupRow.index === 0
                        text: qsTr("Latest")
                        tint: Theme.notice.tint
                    }
                    StatusPill {
                        visible: backupRow.named
                        iconPath: Icons.pinLine
                        text: qsTr("Kept")
                        tint: Theme.notice.warningTint
                    }
                    PlainLabel {
                        Layout.fillWidth: true
                        text: backupRow.named ? backupRow.modelData.when : qsTr("Automatic")
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                        elide: Text.ElideRight
                    }
                }
                Label {
                    visible: backupRow.idle && root.columns
                    horizontalAlignment: Text.AlignRight
                    text: backupRow.modelData.size
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                    opacity: backupRow.actionsLit ? 1 : root.faintOpacity
                    Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                }
                SettingsTextField {
                    id: nameField
                    visible: backupRow.renaming
                    Layout.fillWidth: true
                    placeholderText: qsTr("Name")
                    text: backupRow.modelData.name
                    onVisibleChanged: if (visible) forceActiveFocus()
                    onAccepted: backupRow.finishRename()
                    Keys.onEscapePressed: event => {
                        backupRow.cancelRename()
                        event.accepted = true
                    }
                    onActiveFocusChanged: if (!activeFocus && backupRow.renaming) backupRow.finishRename()
                }
                // No focus of their own, so pressing one leaves the field focused and its loss of focus doesn't save first.
                SettingsButton {
                    visible: backupRow.renaming
                    text: qsTr("Cancel")
                    flat: true
                    focusPolicy: Qt.NoFocus
                    onClicked: backupRow.cancelRename()
                }
                SettingsButton {
                    visible: backupRow.renaming
                    text: qsTr("Save")
                    primary: true
                    focusPolicy: Qt.NoFocus
                    onClicked: backupRow.finishRename()
                }
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: backupRow.confirming
                    spacing: 0

                    Label {
                        text: qsTr("Replace your current saves?")
                        color: Theme.gameEditor.labelColor
                    }
                    Label {
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("They're moved aside next to where they are first.")
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                    }
                    Label {
                        visible: root.cloudSync
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                        text: qsTr("Heroic syncs this game's saves with Epic; turn sync off in Heroic first or it may overwrite this.")
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                    }
                }
                RowLayout {
                    visible: backupRow.idle
                    spacing: Theme.layout.spacing

                    SettingsButton {
                        id: restoreButton
                        visible: !root.columns
                        text: qsTr("Restore")
                        enabled: !root.restoring
                        onClicked: backupRow.confirming = true
                    }
                    SettingsButton {
                        id: moreButton
                        implicitHeight: Theme.controls.buttonHeight
                        leftPadding: Theme.layout.spacing
                        rightPadding: Theme.layout.spacing
                        iconPath: Icons.more
                        opacity: backupRow.actionsLit ? 1 : root.faintOpacity
                        tip: qsTr("More")
                        tipSuppressed: moreMenu.visible
                        onClicked: moreMenu.opened ? moreMenu.close() : moreMenu.open()
                        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

                        SettingsMenu {
                            id: moreMenu
                            x: moreButton.width - width
                            y: backupRow.menuAbove ? -height : moreButton.height
                            pops: true
                            popDirection: backupRow.menuAbove ? "above" : "below"
                            // The button toggles it; a press on it must not close and reopen it.
                            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent
                            // The name field takes focus when it shows; the menu would take it back as it closes.
                            onClosed: {
                                if (backupRow.renameAfterMenu) {
                                    backupRow.renameAfterMenu = false
                                    backupRow.renaming = true
                                }
                            }

                            // The overview's lines have no button of their own for it.
                            SettingsMenuItem {
                                want: root.columns
                                text: qsTr("Restore…")
                                enabled: !root.restoring
                                onTriggered: backupRow.confirming = true
                            }
                            SettingsMenuSeparator { visible: root.columns }
                            SettingsMenuItem {
                                text: qsTr("Rename…")
                                keys: backupRow.named ? "" : qsTr("Names it, so it's kept")
                                onTriggered: backupRow.renameAfterMenu = true
                            }
                            SettingsMenuItem {
                                text: qsTr("Show in folder")
                                onTriggered: root.showInFolder(backupRow.modelData.path)
                            }
                            SettingsMenuSeparator {}
                            SettingsMenuItem {
                                danger: true
                                text: qsTr("Delete")
                                onTriggered: {
                                    const archive = backupRow.modelData.path
                                    Qt.callLater(() => root.remove(archive))
                                }
                            }
                        }
                    }
                }
                SettingsButton {
                    visible: backupRow.confirming
                    text: qsTr("Cancel")
                    flat: true
                    onClicked: backupRow.confirming = false
                }
                SettingsButton {
                    visible: backupRow.confirming
                    text: qsTr("Restore")
                    primary: true
                    enabled: !root.restoring
                    onClicked: {
                        backupRow.confirming = false
                        root.restore(backupRow.modelData.path)
                    }
                }
            }
        }
    }
}
