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
    // Rename and Delete as icon buttons with tooltips; false writes their names.
    property bool iconActions: true
    // The date, name and size side by side on one line, as in the Library overview's list, instead of
    // the name (or date) over its details.
    property bool columns: false
    // The actions dim until the row is hovered or has focus.
    property bool faintActions: false
    // Restore first and plain with an icon, then the icon buttons, as in the Library overview's list; the game page
    // puts the filled Restore last.
    property bool restoreFirst: false
    // As the Saves page's Backups card draws it: a Latest pill on the newest and a Kept one on a named backup,
    // one ⋯ menu (Rename…, Show in folder, Delete) in place of the icon buttons, a line over every row, the
    // row under the pointer tinted, and "Show N older backups" as one row instead of the count and button.
    property bool card: false
    // The card's corner radius, for the tint of the last row to follow it.
    property real cornerRadius: 0
    // The newest this many archives; the rest wait behind "Show all". 0 shows every one.
    property int limit: 0
    // Where the list stops and scrolls; 0 lets it grow with its rows.
    property real maxHeight: 0
    // How faint the actions are while `faintActions` holds them back; the card sets its own from the theme.
    property real faintOpacity: Theme.controls.skippedOpacity
    readonly property bool restoring: Backups.importing
    property bool showAll: false
    readonly property var shown: limit > 0 && !showAll ? backups.slice(0, limit) : backups
    readonly property int older: backups.length - shown.length
    readonly property real olderBytes: backups.slice(shown.length).reduce((sum, b) => sum + (b.bytes ?? 0), 0)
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

    TextMetrics {
        id: dateWidest
        font.pixelSize: Theme.gameEditor.hintFontSize
        text: qsTr("00/00/0000, 00:00")
    }
    TextMetrics {
        id: sizeWidest
        font.pixelSize: Theme.gameEditor.hintFontSize
        text: qsTr("000.0 MB")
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
        interactive: root.maxHeight > 0 && contentHeight > height
        ScrollBar.vertical: SettingsScrollBar {}

        footer: Item {
            width: ListView.view.width
            visible: root.older > 0
            implicitHeight: visible ? (root.card ? foldRow.implicitHeight : olderRow.implicitHeight) + 2 * Theme.gameEditor.rowSpacing : 0
            height: implicitHeight

            Rectangle {
                width: parent.width
                height: 1
                color: Theme.settingsWindow.rowDivider
            }
            Rectangle {
                anchors.fill: parent
                anchors.topMargin: 1
                readonly property color tint: Theme.controls.hover
                color: root.card && (foldHover.hovered || foldKeys.activeFocus) ? tint : Qt.alpha(tint, 0)
                Behavior on color { enabled: root.card && Motion.fades; MotionColor {} }
                bottomLeftRadius: root.cornerRadius
                bottomRightRadius: root.cornerRadius
            }
            HoverHandler {
                id: foldHover
                enabled: root.card
                cursorShape: Qt.PointingHandCursor
            }
            TapHandler {
                enabled: root.card
                onTapped: root.showAll = true
            }
            FocusScope {
                id: foldKeys
                activeFocusOnTab: root.card
                Keys.onReturnPressed: root.showAll = true
                Keys.onSpacePressed: root.showAll = true
            }
            RowLayout {
                id: foldRow
                visible: root.card
                anchors.centerIn: parent
                spacing: Theme.layout.spacing

                Icon {
                    path: Icons.arrowDown
                    size: Theme.controls.iconSize
                    color: Theme.gameEditor.hintColor
                }
                Label {
                    text: (qsTr("Show %n older backup(s)", "", root.older))
                          + (root.olderBytes > 0 ? " · " + Library.sizeText(root.olderBytes) : "")
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                }
            }
            RowLayout {
                id: olderRow
                visible: !root.card
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: Theme.gameEditor.cardPadding
                anchors.rightMargin: Theme.gameEditor.cardPadding
                spacing: Theme.layout.spacing

                Label {
                    Layout.fillWidth: true
                    text: qsTr("%n older", "", root.older)
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                }
                Label {
                    visible: root.olderBytes > 0
                    text: Library.sizeText(root.olderBytes)
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                }
                SettingsButton {
                    text: qsTr("Show all")
                    flat: true
                    onClicked: root.showAll = true
                }
            }
        }

        delegate: Item {
            id: backupRow
            required property var modelData
            required property int index
            width: ListView.view.width
            implicitHeight: rowContent.implicitHeight + 2 * Theme.gameEditor.rowSpacing
            height: implicitHeight

            property bool renaming: false
            property bool confirming: false
            readonly property bool named: modelData.name !== ""
            readonly property bool idle: !renaming && !confirming
            property bool renameAfterMenu: false
            readonly property bool actionsLit: !root.faintActions || rowHover.hovered || backupRow.index === root.current
                || restoreButton.activeFocus || renameButton.activeFocus || deleteButton.activeFocus
                || moreButton.activeFocus || moreMenu.opened
            readonly property bool lastRow: backupRow.index === root.shown.length - 1 && root.older === 0
            // Below the last of a longer list the menu would cover what follows the card (the Save locations header).
            readonly property bool menuAbove: root.card && backupRow.index === root.shown.length - 1 && backupRow.index >= 2

            HoverHandler { id: rowHover }

            Rectangle {
                readonly property color tint: root.card ? Theme.controls.hover : Theme.overview.savesRowHover
                anchors.fill: parent
                anchors.topMargin: root.card ? 1 : 0
                color: backupRow.index === root.current || (root.card && (rowHover.hovered || moreMenu.opened)) ? tint : Qt.alpha(tint, 0)
                Behavior on color { enabled: root.card && Motion.fades; MotionColor {} }
                bottomLeftRadius: backupRow.lastRow ? root.cornerRadius : 0
                bottomRightRadius: bottomLeftRadius
            }
            Rectangle {
                visible: backupRow.index > 0 || root.card
                width: parent.width
                height: 1
                color: Theme.settingsWindow.rowDivider
            }
            RowLayout {
                id: rowContent
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.leftMargin: Theme.gameEditor.cardPadding
                anchors.rightMargin: Theme.gameEditor.cardPadding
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
                            visible: root.card && backupRow.index === 0
                            text: qsTr("Latest")
                            tint: Theme.notice.tint
                        }
                        StatusPill {
                            visible: root.card && backupRow.named
                            iconPath: Icons.pinLine
                            text: qsTr("Kept")
                            tint: Theme.notice.warningTint
                        }
                        Icon {
                            visible: backupRow.named && !root.card
                            path: Icons.save2Line
                            size: Theme.controls.iconSize
                            color: Theme.gameEditor.hintColor
                            ToolTip.visible: pinHover.hovered
                            ToolTip.delay: Theme.tooltip.delay
                            ToolTip.text: qsTr("A backup with a name is always kept")
                            HoverHandler { id: pinHover }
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
                Label {
                    visible: backupRow.idle && root.columns
                    Layout.preferredWidth: dateWidest.width
                    text: backupRow.modelData.when
                    color: Theme.palette.text
                    font.pixelSize: Theme.gameEditor.hintFontSize
                    elide: Text.ElideRight
                }
                RowLayout {
                    visible: backupRow.idle && root.columns
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing

                    Icon {
                        visible: backupRow.named
                        path: Icons.save2Line
                        size: Theme.controls.iconSize
                        color: Theme.gameEditor.hintColor
                        ToolTip.visible: columnPinHover.hovered
                        ToolTip.delay: Theme.tooltip.delay
                        ToolTip.text: qsTr("A backup with a name is always kept")
                        HoverHandler { id: columnPinHover }
                    }
                    PlainLabel {
                        Layout.fillWidth: true
                        text: backupRow.named ? backupRow.modelData.name : qsTr("Automatic")
                        color: backupRow.named ? Theme.palette.text : Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                        elide: Text.ElideRight
                    }
                }
                Label {
                    visible: backupRow.idle && root.columns
                    Layout.preferredWidth: sizeWidest.width
                    horizontalAlignment: Text.AlignRight
                    text: backupRow.modelData.size
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                }
                SettingsTextField {
                    id: nameField
                    visible: backupRow.renaming
                    Layout.fillWidth: true
                    placeholderText: qsTr("Name")
                    text: backupRow.modelData.name
                    onVisibleChanged: if (visible) forceActiveFocus()
                    onAccepted: backupRow.renaming = false
                    Keys.onEscapePressed: event => {
                        text = backupRow.modelData.name
                        backupRow.renaming = false
                        event.accepted = true
                    }
                    onActiveFocusChanged: if (!activeFocus && backupRow.renaming) backupRow.renaming = false
                    onEditingFinished: {
                        if (text.trim() !== backupRow.modelData.name)
                            root.rename(backupRow.modelData.path, text)
                    }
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
                GridLayout {
                    visible: backupRow.idle
                    rows: 1
                    flow: GridLayout.TopToBottom
                    columnSpacing: Theme.layout.spacing
                    opacity: backupRow.actionsLit || root.card ? 1 : root.faintOpacity
                    Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

                    SettingsButton {
                        id: renameButton
                        visible: !root.card
                        Layout.column: root.restoreFirst ? 1 : 0
                        iconPath: root.iconActions ? Icons.editLine : ""
                        text: root.iconActions ? "" : qsTr("Rename")
                        flat: true
                        tip: root.iconActions ? qsTr("Rename") : ""
                        onClicked: backupRow.renaming = true
                    }
                    SettingsButton {
                        id: deleteButton
                        visible: !root.card
                        Layout.column: root.restoreFirst ? 2 : 1
                        iconPath: root.iconActions ? Icons.deleteBin6Line : ""
                        text: root.iconActions ? "" : qsTr("Delete")
                        flat: true
                        tip: root.iconActions ? qsTr("Delete") : ""
                        onClicked: root.remove(backupRow.modelData.path)
                    }
                    SettingsButton {
                        id: restoreButton
                        Layout.column: root.restoreFirst ? 0 : 2
                        iconPath: root.restoreFirst ? Icons.undo : ""
                        flat: root.restoreFirst
                        text: qsTr("Restore")
                        enabled: !root.restoring
                        onClicked: backupRow.confirming = true
                    }
                    SettingsButton {
                        id: moreButton
                        visible: root.card
                        Layout.column: 3
                        implicitHeight: Theme.controls.buttonHeight
                        leftPadding: Theme.layout.spacing
                        rightPadding: Theme.layout.spacing
                        iconPath: Icons.more
                        opacity: backupRow.actionsLit ? 1 : root.faintOpacity
                        tip: moreMenu.opened ? "" : qsTr("More")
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
