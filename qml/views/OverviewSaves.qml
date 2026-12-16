pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
OverviewCard {
    id: root

    property var overview: ({})
    property real regrow: 1
    property bool barsGrown: false
    property bool unfolded: false
    // The list is being read or shown, so GameSaves keeps it current.
    property bool listOpen: false

    readonly property var stats: overview.saves ?? ({})
    readonly property int played: stats.played ?? 0
    readonly property int backedUp: stats.backedUp ?? 0
    readonly property int keyCount: stats.keys ?? 0
    readonly property bool empty: (stats.archives ?? 0) === 0

    // The unfolded list's height once it has grown, which is what the page lays the other cards out by while
    // the card is still growing to it.
    readonly property real regionTarget: unfolded
        ? (listLoader.item?.implicitHeight
           ?? Theme.controls.buttonHeight + Theme.settingsWindow.toolbarHeight + 3 * Theme.layout.spacing
              + Math.min(Theme.overview.savesListHeight, keyCount * rowFull))
        : 0
    readonly property real rowFull: Math.max(Theme.overview.savesRowHeight, Theme.overview.savesIconSize + 2 * Theme.layout.spacing)
    property real regionHeight: regionTarget
    // Space a shown region takes beside its own height: the card's spacing and the region's top margin.
    readonly property real regionGap: 0.5 * Theme.layout.spacing
    // The height without the list, measured while nothing is growing: the layout's own height lags a change by
    // a frame, and the page deals the other cards by this one the moment the card folds or unfolds.
    property real foldedHeight: 0
    readonly property real settledHeight: foldedHeight + (unfolded ? regionTarget + regionGap : 0)

    function remeasure() {
        if (!toggling.running)
            foldedHeight = implicitHeight - (unfolded || regionHeight > 0 ? regionHeight + regionGap : 0)
    }

    property real grow: barsGrown ? 1 : 0
    Behavior on grow { enabled: Motion.on; MotionNumber { speed: "slow" } }
    Behavior on regionHeight { enabled: Motion.on && toggling.running; MotionNumber { speed: "normal" } }

    signal undoOffered(string text, var link)
    signal failed(string title, string error)
    signal propertiesRequested(string id)
    // The card folded or unfolded: the page deals the cards after it again.
    signal redealRequested()
    // The list has grown after an unfold, for the page to bring into view.
    signal listShown()

    onOverviewChanged: if (overview.games === undefined) barsGrown = false
    onEmptyChanged: {
        if (empty && unfolded)
            close()
        else
            restore()
    }
    onKeyCountChanged: restore()
    onRegionHeightChanged: if (listOpen && !unfolded && regionHeight === 0) closeList()

    function closeList() {
        listOpen = false
        GameSaves.closeAll()
    }

    function unfold() {
        if (unfolded || empty)
            return
        Library.savesUnfolded = true
        toggling.restart()
        open()
        shownTimer.restart()
    }

    function fold() {
        if (!unfolded)
            return
        Library.savesUnfolded = false
        toggling.restart()
        close()
    }

    function open() {
        listOpen = true
        GameSaves.loadAll(listLoader.item?.order ?? "size")
        unfolded = true
        redealRequested()
    }

    function close() {
        shownTimer.stop()
        unfolded = false
        redealRequested()
    }

    // What was left open comes back at once, with no growing, once there is something to list.
    function restore() {
        if (Library.savesUnfolded && !unfolded && !empty && keyCount > 0)
            open()
    }

    // The page opened again: back to the folded card at once, as it was first, unless it was left unfolded.
    function reset() {
        if (Library.savesUnfolded) {
            toggling.stop()
            restore()
            return
        }
        if (!unfolded && regionHeight === 0)
            return
        toggling.stop()
        unfolded = false
        listLoader.item?.reset()
        redealRequested()
        closeList()
    }

    function listArea(): rect {
        return listLoader.item ? mapFromItem(listLoader.item, listLoader.item.listArea()) : Qt.rect(0, 0, 0, 0)
    }

    function openKey(key: string) {
        listLoader.item?.openKey(key)
    }

    function deleteBackup() {
        listLoader.item?.deleteCurrent()
    }

    // The Export all backups dialog; what it starts runs on in Backups, which the window shows as a toast.
    function askExport(newestFirst = false, withStrangers = true) {
        exporter.active = true
        exporter.item.ask(newestFirst, withStrangers)
    }

    function openFolder() {
        const error = GameRunner.openPath(stats.folder ?? "")
        if (error !== "")
            failed(qsTr("Couldn't open the folder"), error)
    }

    // Every backup of a key goes to the trash, which one Undo brings back.
    function deleteAll(key) {
        const id = key.gameId !== "" ? key.gameId : key.key
        const removed = []
        for (const backup of key.backups) {
            const error = GameSaves.remove(id, backup.path)
            if (error !== "") {
                failed(qsTr("Couldn't delete the backup"), error)
                break
            }
            removed.push(backup.path)
        }
        if (removed.length === 0)
            return
        undoOffered(qsTr("%n backup(s) of %1 moved to the trash", "", removed.length).arg(key.title), {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                let problem = ""
                for (const path of removed.slice().reverse())
                    problem = GameSaves.undoRemove(id, path) || problem
                if (problem !== "")
                    SettingUndo.failed(qsTr("Couldn't undo"), problem)
                return problem === ""
            }
        })
    }

    onImplicitHeightChanged: remeasure()
    Component.onCompleted: remeasure()

    Timer {
        id: toggling
        interval: Motion.duration(Motion.speedMs("normal")) + 50
        onTriggered: root.remeasure()
    }

    Timer {
        id: shownTimer
        interval: Motion.duration(Motion.speedMs("normal")) + 20
        onTriggered: root.listShown()
    }

    RowLayout {
        Layout.fillHeight: false
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        OverviewCardTitle {
            Layout.fillWidth: true
            text: qsTr("Save backups")
        }
        SettingsButton {
            visible: !root.empty
            flat: true
            iconPath: Icons.download
            tip: qsTr("Export all backups…")
            onClicked: root.askExport()
        }
        SettingsButton {
            flat: true
            iconPath: Icons.upload
            tip: qsTr("Import a backup…")
            onClicked: {
                importer.active = true
                importer.item.pick()
            }
        }
        SettingsButton {
            flat: true
            iconPath: Icons.folder
            tip: qsTr("Open backups folder")
            onClicked: root.openFolder()
        }
        SettingsButton {
            primary: root.empty
            text: GameSaves.working ? qsTr("Backing up") : qsTr("Back up now")
            tip: qsTr("Back up the saves of every game you've played")
            enabled: !GameSaves.working
            onClicked: GameSaves.backUpAll()
        }
    }

    RowLayout {
        Layout.fillHeight: false
        Layout.fillWidth: true
        visible: root.empty
        spacing: Theme.layout.spacing * 1.5

        Rectangle {
            Layout.preferredWidth: Theme.overview.attentionIconTile
            Layout.preferredHeight: Theme.overview.attentionIconTile
            radius: Theme.overview.savesTileRadius
            color: Theme.overview.savesIconBackground

            Icon {
                anchors.centerIn: parent
                size: Theme.overview.attentionIconSize
                color: Theme.overview.savesIcon
                path: Icons.shieldCheckLine
            }
        }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Label {
                Layout.fillWidth: true
                text: root.played > 0 ? qsTr("%n played game(s), no backups", "", root.played) : qsTr("Nothing backed up yet")
                color: Theme.palette.text
                elide: Text.ElideRight
            }
            OverviewQuiet {
                Layout.fillWidth: true
                visible: root.played > 0
                wrapMode: Text.WordWrap
                text: qsTr("Saves stay safe if a prefix breaks or a game updates.")
            }
        }
    }

    ColumnLayout {
        Layout.fillHeight: false
        Layout.fillWidth: true
        visible: !root.empty && root.played > 0
        spacing: Theme.layout.spacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing / 2

            Label {
                text: root.backedUp
                color: Theme.palette.text
                font.pixelSize: Theme.overview.cardTitleSize * 1.5
                font.weight: Theme.font.strongWeight
            }
            OverviewQuiet {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignBaseline
                text: qsTr("of %n played game(s)", "", root.played)
            }
            OverviewQuiet { text: root.percentText(root.backedUp, root.played) }
        }
        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.overview.barHeight
            radius: Theme.overview.barRadius
            color: Theme.overview.barTrack

            Rectangle {
                width: root.backedUp > 0 ? Math.max(Theme.overview.barHeight, parent.width * root.backedUp / root.played * root.grow * root.regrow) : 0
                height: parent.height
                radius: parent.radius
                color: Theme.overview.barFill
            }
        }
        Component.onCompleted: {
            root.barsGrown = true
        }
    }

    RowLayout {
        Layout.fillHeight: false
        Layout.fillWidth: true
        visible: !root.empty
        spacing: Theme.layout.spacing * 1.5

        Repeater {
            model: [
                { label: qsTr("Last backup"), value: root.stats.lastText ?? "" },
                { label: qsTr("Backups"), value: root.stats.archives > 0 ? String(root.stats.archives) : "" },
                { label: qsTr("Space used"), value: root.stats.archives > 0 ? Library.sizeText(root.stats.bytes) : "" }
            ]

            Rectangle {
                required property var modelData
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                visible: modelData.value !== ""
                implicitHeight: tile.implicitHeight + 2 * Theme.layout.spacing * 1.5
                radius: Theme.overview.savesTileRadius
                color: Theme.overview.savesTileBackground

                ColumnLayout {
                    id: tile
                    anchors.fill: parent
                    anchors.margins: Theme.layout.spacing * 1.5
                    spacing: 0

                    OverviewQuiet { text: parent.parent.modelData.label }
                    PlainLabel {
                        Layout.fillWidth: true
                        text: parent.parent.modelData.value
                        color: Theme.palette.text
                        font.weight: Theme.font.emphasisWeight
                        elide: Text.ElideRight
                    }
                }
            }
        }
    }

    Item {
        id: region
        Layout.fillWidth: true
        Layout.leftMargin: -root.padding
        Layout.rightMargin: -root.padding
        Layout.topMargin: Theme.layout.spacing / 2
        Layout.preferredHeight: root.regionHeight
        visible: root.unfolded || root.regionHeight > 0
        clip: true

        Loader {
            id: listLoader
            width: parent.width
            active: region.visible
            sourceComponent: OverviewSavesList {
                expectedKeys: root.keyCount
                onUndoOffered: (text, link) => root.undoOffered(text, link)
                onFailed: (title, error) => root.failed(title, error)
                onPropertiesRequested: id => root.propertiesRequested(id)
                onDeleteAllRequested: key => {
                    confirm.active = true
                    confirm.item.ask(key)
                }
            }
        }
    }

    Item { Layout.fillHeight: true }

    // The footer line: a divider across the card and the one text button that folds and unfolds it.
    ColumnLayout {
        visible: !root.empty && root.keyCount > 0
        Layout.fillWidth: true
        Layout.topMargin: root.unfolded ? -2 * Theme.layout.spacing : 0
        Layout.leftMargin: -root.padding
        Layout.rightMargin: -root.padding
        Layout.bottomMargin: -root.padding
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.layout.borderWidth
            color: Theme.overview.cardBorder
        }
        SettingsButton {
            Layout.leftMargin: root.padding
            Layout.topMargin: Theme.layout.spacing * 1.25
            Layout.bottomMargin: Theme.layout.spacing * 1.25
            ghost: true
            iconTrailing: true
            iconPath: Icons.chevronDown
            iconRotation: root.unfolded ? 180 : 0
            text: root.unfolded ? qsTr("Show less") : qsTr("Show backups of all %n game(s)", "", root.keyCount)
            onClicked: root.unfolded ? root.fold() : root.unfold()
        }
    }

    Loader {
        id: importer
        parent: root
        active: false
        visible: false
        sourceComponent: ImportDialog { hostWindow: importer.Window.window }
    }

    Loader {
        id: exporter
        parent: root
        active: false
        visible: false
        source: "OverviewSavesExport.qml"
    }

    Loader {
        id: confirm
        parent: root
        active: false
        visible: false
        sourceComponent: AppDialog {
            id: dialog

            property var key: ({})

            carded: false
            size: "small"
            title: qsTr("Delete every backup of %1?").arg(key.title ?? "")

            function ask(k) {
                key = k
                open()
            }

            PlainLabel {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.labelColor
                text: qsTr("%n backup(s), %1, go to the trash.", "", dialog.key.count ?? 0).arg(dialog.key.size ?? "")
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
                text: qsTr("Named backups go too.")
            }

            footer: [
                SettingsButton {
                    text: qsTr("Cancel")
                    onClicked: dialog.close()
                },
                SettingsButton {
                    text: qsTr("Delete all")
                    danger: true
                    onClicked: {
                        dialog.close()
                        root.deleteAll(dialog.key)
                    }
                }
            ]
        }
    }
}
