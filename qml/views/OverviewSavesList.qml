pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // How many keys the folded card counted, to size the list before the folder has been read.
    property int expectedKeys: 0
    readonly property var listing: GameSaves.backupList
    readonly property var allKeys: listing.keys ?? []
    readonly property bool loaded: listing.keys !== undefined
    property string order: "size"
    property string query: ""
    // Which rows are open, by key; kept while the list is rebuilt and not across opens of the page.
    property var openKeys: ({})
    property int cursor: -1
    property int archiveCursor: -1
    readonly property real pad: Theme.overview.cardPadding
    readonly property real rowFull: Math.max(Theme.overview.savesRowHeight, Theme.overview.savesIconSize + 2 * Theme.layout.spacing)
    // Before the folder is read: as many rows as the folded card counted, up to the cap.
    readonly property real listHeight: loaded ? Math.min(Theme.overview.savesListHeight, list.contentHeight)
                                              : Math.min(Theme.overview.savesListHeight, expectedKeys * rowFull)
    readonly property bool focused: list.activeFocus
    // What the content keeps clear of at the right: the bar floats over the row fills, which run to the card's edge.
    readonly property real reserve: bar.shown ? bar.reserve + Theme.overview.savesScrollbarGap : 0
    // Where a game's title starts: the backups under it start there too.
    readonly property real textLeft: pad + Theme.overview.savesIconSize + Theme.layout.spacing * 1.5 + Theme.overview.savesInset

    readonly property var shownKeys: {
        const wanted = fold(query.trim())
        return wanted === "" ? allKeys : allKeys.filter(key => fold(key.title).includes(wanted))
    }
    // Rows and the heading over the orphans, flat, for one ListView.
    readonly property var rows: {
        const out = []
        let heading = false
        for (const key of shownKeys) {
            if (key.kind === "stranger" && !heading) {
                out.push({ heading: true })
                heading = true
            }
            out.push({ heading: false, key: key })
        }
        return out
    }

    signal undoOffered(string text, var link)
    signal failed(string title, string error)
    signal deleteAllRequested(var key)
    signal propertiesRequested(string id)

    spacing: Theme.layout.spacing

    function fold(text: string): string {
        return text.normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase()
    }

    function hueOf(text: string): real {
        let sum = 0
        for (let i = 0; i < text.length; ++i)
            sum = (sum * 31 + text.charCodeAt(i)) % 360
        return sum / 360
    }

    function setOrder(name: string) {
        order = name
        GameSaves.sortAll(name)
    }

    function toggle(key: string) {
        const next = Object.assign({}, openKeys)
        if (next[key])
            delete next[key]
        else
            next[key] = true
        openKeys = next
    }

    function isOpen(key: string): bool {
        return openKeys[key] === true
    }

    function openable(index: int): bool {
        const entry = rows[index]
        return entry !== undefined && !entry.heading && !entry.key.nothingFound
    }

    function step(delta: int) {
        let at = cursor
        const open = at >= 0 && isOpen(rows[at].key.key) && list.itemAtIndex(at)?.archives > 0
        if (open) {
            const count = list.itemAtIndex(at).archives
            const next = archiveCursor + delta
            if (next >= 0 && next < count) {
                archiveCursor = next
                list.positionViewAtIndex(at, ListView.Contain)
                return
            }
            if (delta < 0 && archiveCursor === 0) {
                archiveCursor = -1
                return
            }
        }
        for (at += delta; at >= 0 && at < rows.length; at += delta) {
            if (!rows[at].heading) {
                cursor = at
                archiveCursor = -1
                // Going up into an open row lands on its last line.
                if (delta < 0 && isOpen(rows[at].key.key) && list.itemAtIndex(at)?.archives > 0)
                    archiveCursor = list.itemAtIndex(at).archives - 1
                list.positionViewAtIndex(at, ListView.Contain)
                return
            }
        }
    }

    function openCursor(open: bool) {
        if (cursor < 0 || !openable(cursor))
            return
        const key = rows[cursor].key.key
        if (open && !isOpen(key))
            toggle(key)
        else if (!open && archiveCursor >= 0)
            archiveCursor = -1
        else if (!open && isOpen(key))
            toggle(key)
    }

    function deleteCurrent(): bool {
        if (!list.activeFocus || cursor < 0 || archiveCursor < 0)
            return false
        list.itemAtIndex(cursor)?.removeCurrent()
        return true
    }

    // The first rows the page should bring into view after unfolding: the list's top, and how much of it.
    function listArea(): rect {
        const top = mapFromItem(list, 0, 0).y
        return Qt.rect(0, top, width, Math.min(list.height, 5 * rowFull))
    }

    function reset() {
        search.clear()
        openKeys = ({})
        cursor = -1
        archiveCursor = -1
        order = "size"
    }

    function focusList() {
        if (cursor < 0)
            for (let i = 0; i < rows.length; ++i)
                if (!rows[i].heading) {
                    cursor = i
                    break
                }
        list.forceActiveFocus()
    }

    // Opens a key's row, for a screenshot.
    function openKey(key: string) {
        const next = Object.assign({}, openKeys)
        next[key] = true
        openKeys = next
        for (let i = 0; i < rows.length; ++i)
            if (!rows[i].heading && rows[i].key.key === key)
                list.positionViewAtIndex(i, ListView.Beginning)
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.leftMargin: root.pad
        Layout.rightMargin: root.pad
        spacing: Theme.layout.spacing

        CardLabel {
            text: qsTr("By game")
        }
        OverviewQuiet {
            Layout.fillWidth: true
            text: root.query.trim() !== "" ? qsTr("%1 of %2 shown").arg(root.shownKeys.length).arg(root.allKeys.length) : ""
        }
        SettingsButton {
            id: sortButton
            ghost: true
            iconTrailing: true
            iconPath: Icons.chevronDown
            iconSize: Theme.controls.iconSize
            text: root.order === "title" ? qsTr("Title") : root.order === "last" ? qsTr("Newest first") : qsTr("Largest first")
            onClicked: sortMenu.opened ? sortMenu.close() : sortMenu.open()

            SettingsMenu {
                id: sortMenu
                x: sortButton.width - width
                y: sortButton.height
                pops: true
                popDirection: "below"
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutsideParent

                SettingsMenuItem {
                    text: qsTr("Title")
                    checkable: true
                    checked: root.order === "title"
                    onTriggered: root.setOrder("title")
                }
                SettingsMenuItem {
                    text: qsTr("Last backup")
                    checkable: true
                    checked: root.order === "last"
                    onTriggered: root.setOrder("last")
                }
                SettingsMenuItem {
                    text: qsTr("Size")
                    checkable: true
                    checked: root.order === "size"
                    onTriggered: root.setOrder("size")
                }
            }
        }
    }

    SettingsSearchField {
        id: search
        Layout.fillWidth: true
        Layout.leftMargin: root.pad
        Layout.rightMargin: root.pad
        placeholderText: qsTr("Search backups")
        onTextChanged: root.query = text
        Keys.onDownPressed: root.focusList()
        Keys.onEscapePressed: event => {
            if (text !== "") {
                clear()
                event.accepted = true
            } else {
                event.accepted = false
            }
        }
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.topMargin: Theme.layout.spacing
        Layout.preferredHeight: root.listHeight
        clip: true
        model: root.rows
        // The Flickable passes the wheel on once it hits an end; the WheelHandler below scrolls instead and keeps it.
        interactive: false
        boundsBehavior: Flickable.StopAtBounds
        activeFocusOnTab: true
        reuseItems: false
        // Every row exists, so contentHeight is measured: an estimate from the rows made so far shifts when a row opens.
        cacheBuffer: 1000000
        ScrollBar.vertical: SettingsScrollBar { id: bar; trackless: true; thin: true; rightPadding: Theme.overview.savesScrollbarGap }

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

        // A rebuilt model starts at the top; the rows the user was on stay in view.
        onModelChanged: {
            const y = contentY
            Qt.callLater(() => { contentY = Math.min(y, Math.max(0, contentHeight - height)) })
        }

        onActiveFocusChanged: if (activeFocus && root.cursor < 0) root.focusList()

        Keys.onPressed: event => {
            const keys = {
                [Qt.Key_Down]: () => root.step(1),
                [Qt.Key_Up]: () => root.step(-1),
                [Qt.Key_Right]: () => root.openCursor(true),
                [Qt.Key_Return]: () => root.openCursor(true),
                [Qt.Key_Enter]: () => root.openCursor(true),
                [Qt.Key_Left]: () => root.openCursor(false),
            }
            if (!(event.key in keys))
                return
            keys[event.key]()
            event.accepted = true
        }

        delegate: Item {
            id: entry

            required property var modelData
            required property int index
            readonly property bool heading: modelData.heading
            readonly property var key: modelData.key ?? ({})
            readonly property bool open: !heading && root.isOpen(key.key)
            readonly property bool nothing: !heading && key.nothingFound
            readonly property bool current: root.focused && root.cursor === index
            readonly property var game: !heading && (key.gameId ?? "") !== "" ? Library.gameWithId(key.gameId) : ({})
            // The archives the inset shows, for the keys.
            readonly property int archives: insetLoader.item?.archiveList.count ?? 0
            property real progress: open ? 1 : 0

            function removeCurrent() {
                insetLoader.item?.archiveList.removeCurrent()
            }

            width: ListView.view.width
            height: heading ? headingRow.height : headerRow.height + body.height

            Behavior on progress { enabled: Motion.on; MotionNumber { speed: "normal" } }

            RowLayout {
                id: headingRow
                visible: entry.heading
                x: root.pad
                width: parent.width - 2 * root.pad - root.reserve
                height: implicitHeight + 2 * Theme.layout.spacing
                spacing: Theme.layout.spacing

                CardLabel {
                    Layout.alignment: Qt.AlignBottom
                    Layout.bottomMargin: Theme.layout.spacingSmall
                    text: qsTr("Not in your library")
                    color: Theme.overview.savesOrphanHeading
                }
                OverviewQuiet {
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignBottom
                    Layout.bottomMargin: Theme.layout.spacingSmall
                    text: qsTr("Kept until you delete them")
                }
            }

            Item {
                id: headerRow
                visible: !entry.heading
                width: parent.width
                height: Math.max(Theme.overview.savesRowHeight, rowContent.implicitHeight + 2 * Theme.layout.spacing)

                Rectangle {
                    anchors.fill: parent
                    color: Theme.settingsWindow.openRowHeaderBackground
                    opacity: entry.progress
                }
                Rectangle {
                    anchors.fill: parent
                    color: Theme.overview.savesRowHover
                    opacity: rowHover.hovered && !entry.nothing || entry.current ? 1 : 0
                    Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                }
                // The cursor is the hover fill a step stronger, and a bar on the edge.
                Rectangle {
                    anchors.fill: parent
                    color: Theme.overview.savesRowHover
                    opacity: entry.current && root.archiveCursor < 0 ? 1 : 0
                }
                Rectangle {
                    visible: entry.current && root.archiveCursor < 0
                    width: Theme.overview.savesCursorWidth
                    height: parent.height
                    color: Theme.palette.accent
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: Theme.layout.hairlineWidth
                    color: Theme.settingsWindow.rowDivider
                    opacity: entry.progress
                }

                HoverHandler { id: rowHover; cursorShape: entry.nothing ? Qt.ArrowCursor : Qt.PointingHandCursor }
                TapHandler {
                    enabled: !entry.nothing
                    onTapped: {
                        root.cursor = entry.index
                        root.archiveCursor = -1
                        list.forceActiveFocus()
                        root.toggle(entry.key.key)
                    }
                }

                RowLayout {
                    id: rowContent
                    anchors.left: parent.left
                    anchors.right: parent.right
                    anchors.verticalCenter: parent.verticalCenter
                    anchors.leftMargin: root.pad
                    anchors.rightMargin: root.pad + root.reserve
                    spacing: Theme.layout.spacing * 1.5

                    GameIcon {
                        size: Theme.overview.savesIconSize
                        radius: Theme.radius.small
                        source: entry.game.iconUrl ?? ""
                        title: entry.key.title ?? ""
                        hue: root.hueOf(entry.key.title ?? "")
                        glyph: entry.key.untitled ? Icons.folder : ""
                    }
                    ColumnLayout {
                        Layout.fillWidth: true
                        spacing: 0

                        PlainLabel {
                            Layout.fillWidth: true
                            text: entry.key.title ?? ""
                            color: entry.nothing ? Theme.overview.textMuted : Theme.palette.text
                            font.weight: Theme.font.emphasisWeight
                            elide: Text.ElideRight
                        }
                        OverviewQuiet {
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                            text: {
                                const k = entry.key
                                if (entry.heading)
                                    return ""
                                if (k.nothingFound)
                                    return qsTr("No save files found · checked %1").arg(k.checked)
                                const parts = [k.newest]
                                if (k.kind === "emulator" && k.games > 0)
                                    parts.push(k.platform !== "" ? qsTr("saves of %n %1 game(s)", "", k.games).arg(k.platform)
                                                                 : qsTr("saves of %n game(s)", "", k.games))
                                if (k.untitled)
                                    parts.push(qsTr("no title in its backups"))
                                return parts.join(" · ")
                            }
                        }
                    }
                    OverviewQuiet {
                        visible: !entry.nothing
                        Layout.preferredWidth: Theme.overview.savesIconSize * 2.5
                        horizontalAlignment: Text.AlignRight
                        text: qsTr("%n backup(s)", "", entry.key.count ?? 0)
                    }
                    PlainLabel {
                        visible: !entry.nothing
                        Layout.preferredWidth: Theme.overview.savesIconSize * 2
                        text: entry.key.size ?? ""
                        horizontalAlignment: Text.AlignRight
                        color: Theme.palette.text
                        font.pixelSize: Theme.font.smallSize
                    }
                    Item {
                        visible: !entry.nothing
                        Layout.preferredWidth: Theme.controls.iconSize
                        Layout.preferredHeight: Theme.controls.iconSize

                        Icon {
                            anchors.centerIn: parent
                            size: Theme.controls.iconSize
                            path: Icons.chevronRight
                            color: Theme.overview.textMuted
                            rotation: 90 * entry.progress
                        }
                    }
                }
            }

            Item {
                id: body
                y: headerRow.height
                width: parent.width
                height: insetLoader.item ? entry.progress * (insetLoader.item.height + Theme.layout.hairlineWidth) : 0
                visible: height > 0
                clip: true

                Rectangle {
                    anchors.fill: parent
                    color: Qt.darker(Theme.settingsWindow.openRowBackground, Theme.settingsWindow.openRowDarkness)
                }
                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: Theme.layout.hairlineWidth
                    color: Theme.settingsWindow.rowDivider
                }

                Loader {
                    id: insetLoader
                    active: entry.open || entry.progress > 0
                    anchors.left: parent.left
                    anchors.right: parent.right
                    opacity: entry.progress
                    transform: Translate { y: (entry.progress - 1) * Theme.layout.spacingSmall }

                    // The Loader sizes its item to itself, so the lines sit in an item that it can.
                    sourceComponent: Item {
                        id: holder
                        property alias archiveList: backups

                        height: backups.height + actionLine.height + actionBar.height

                        SavesBackupList {
                            id: backups
                            anchors.top: actionLine.bottom
                            width: parent.width
                            color: "transparent"
                            border.width: 0
                            radius: 0
                            gameId: entry.key.gameId !== "" ? entry.key.gameId : entry.key.key
                            backups: entry.key.backups
                            columns: true
                            topDivider: false
                            faintActions: true
                            faintOpacity: Theme.overview.savesActionOpacity
                            leftInset: root.textLeft
                            rightInset: root.pad + root.reserve
                            limit: 3
                            current: root.cursor === entry.index ? root.archiveCursor : -1
                            cloudSync: false
                            onUndoOffered: (text, link) => root.undoOffered(text, link)
                            onFailed: (title, error) => root.failed(title, error)
                        }
                        Rectangle {
                            id: actionLine
                            anchors.top: actionBar.bottom
                            width: parent.width
                            height: Theme.layout.hairlineWidth
                            color: Theme.settingsWindow.rowDivider
                        }
                        ColumnLayout {
                            id: actionBar
                            y: 0
                            width: parent.width - root.reserve
                            height: implicitHeight
                            spacing: 0

                            RowLayout {
                                Layout.alignment: Qt.AlignHCenter
                                Layout.topMargin: Theme.layout.spacing
                                Layout.bottomMargin: Theme.layout.spacing
                                spacing: Theme.layout.spacing * 2

                                SettingsButton {
                                    readonly property string target: entry.key.kind === "game" ? entry.key.gameId ?? ""
                                                                    : entry.key.kind === "emulator" ? entry.key.backUpVia ?? "" : ""
                                    visible: target !== ""
                                    cornerRadius: Theme.controls.buttonHeight / 2
                                    fillOverride: hovered ? Theme.overview.savesButtonHoverBackground : Theme.overview.savesButtonBackground
                                    iconPath: Icons.save2Line
                                    text: GameSaves.working ? qsTr("Backing up") : qsTr("Back up now")
                                    enabled: !GameSaves.working
                                    onClicked: GameSaves.backUpNow(target)
                                }
                                SettingsButton {
                                    visible: entry.key.kind === "game" && entry.key.gameId !== ""
                                    cornerRadius: Theme.controls.buttonHeight / 2
                                    fillOverride: hovered ? Theme.overview.savesButtonHoverBackground : Theme.overview.savesButtonBackground
                                    iconPath: Icons.gear
                                    text: qsTr("Properties")
                                    onClicked: root.propertiesRequested(entry.key.gameId)
                                }
                                SettingsButton {
                                    cornerRadius: Theme.controls.buttonHeight / 2
                                    fillOverride: hovered ? Theme.overview.savesButtonHoverBackground : Theme.overview.savesButtonBackground
                                    iconPath: Icons.folderOpenLine
                                    text: qsTr("Open folder")
                                    onClicked: backups.showInFolder(entry.key.backups[0].path)
                                }
                                SettingsButton {
                                    cornerRadius: Theme.controls.buttonHeight / 2
                                    fillOverride: hovered ? Theme.overview.savesButtonHoverBackground : Theme.overview.savesButtonBackground
                                    iconPath: Icons.deleteBin6Line
                                    text: qsTr("Delete all")
                                    textColor: Theme.menu.dangerText
                                    onClicked: root.deleteAllRequested(entry.key)
                                }
                            }
                            OverviewQuiet {
                                Layout.fillWidth: true
                                Layout.leftMargin: root.pad
                                Layout.rightMargin: root.pad
                                Layout.bottomMargin: Theme.layout.spacing
                                visible: text !== ""
                                horizontalAlignment: Text.AlignHCenter
                                wrapMode: Text.WordWrap
                                text: entry.key.kind === "emulator" ? qsTr("Restore puts back the saves of all its games.")
                                    : entry.key.kind === "stranger" ? qsTr("Restore works without the game: it uses the paths in the backup.")
                                    : ""
                            }
                        }
                    }
                }
            }
        }
    }

    Label {
        visible: root.loaded && root.rows.length === 0 && root.query.trim() !== ""
        Layout.fillWidth: true
        Layout.margins: root.pad
        horizontalAlignment: Text.AlignHCenter
        text: qsTr("No backups match “%1”").arg(root.query.trim())
        color: Theme.overview.textMuted
        textFormat: Text.PlainText
    }
}
