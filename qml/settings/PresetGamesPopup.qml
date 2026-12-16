pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
MotionPopup {
    id: root

    property string presetId
    property string name
    property string platform
    property var games: []
    property var ticked: []

    // A tick, Turn on in all or Turn off in all went through; `failed` says when it didn't.
    signal changed()
    signal failed(string error)

    readonly property string platformName: platform === "steam" ? qsTr("Steam") : platform === "proton" ? qsTr("Proton")
                                           : platform === "epic" ? qsTr("Epic") : qsTr("Linux")

    function reload() {
        games = Library.presetGames(platform, presetId)
        ticked = games.filter(g => g.on).map(g => g.id)
    }

    function apply(ids, on) {
        const error = ids.length === games.length
            ? Library.setPresetForAll(platform, presetId, on) : Library.setPresetForGames(platform, presetId, ids, on)
        if (error !== "") {
            failed(error)
            // What the files say now, so a refused change doesn't stay ticked. A new model only here: it would
            // otherwise put the list back to its top after each tick.
            reload()
        } else {
            ticked = on ? ticked.concat(ids.filter(id => !ticked.includes(id))) : ticked.filter(id => !ids.includes(id))
        }
        changed()
    }

    property Item anchor

    function openFor(preset, platform, anchor) {
        presetId = preset.id
        name = preset.name
        root.platform = platform
        root.anchor = anchor
        reload()
        open()
    }

    // True once the popup has shown and its list has settled; the side it opens on is chosen then and kept, so a
    // search that shortens the list doesn't flip it from below the chip to above it.
    property bool above: false
    property bool settled: false

    // Under the chip with its left edges on the popup's, or above it where the window has no room below.
    function place() {
        const overlay = Overlay.overlay
        const at = anchor.mapToItem(overlay, 0, 0)
        const gap = Theme.layout.spacing / 2
        const h = Math.max(height, column.implicitHeight + topPadding + bottomPadding)
        if (!settled) {
            const room = overlay.height - at.y - anchor.height - gap - margins
            above = h > room && room < at.y
        }
        x = Math.max(gap, Math.min(at.x, overlay.width - width - gap))
        y = above ? Math.max(gap, at.y - h - gap) : at.y + anchor.height + gap
    }
    onAboutToShow: {
        settled = false
        place()
        settleTimer.restart()
    }
    Timer { id: settleTimer; interval: 150; onTriggered: root.settled = true }
    onHeightChanged: if (visible) place()

    parent: Overlay.overlay
    margins: Theme.layout.spacing
    width: Theme.popover.listWidth
    padding: Theme.menu.dialogPadding
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: PopoverBackground {}

    ColumnLayout {
        id: column
        width: parent.width
        onImplicitHeightChanged: if (root.visible) root.place()
        spacing: Theme.layout.spacing

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            PlainLabel {
                Layout.fillWidth: true
                text: qsTr("%1 in %2 games").arg(root.name).arg(root.platformName)
                color: Theme.controls.labelColor
                font.weight: Theme.font.strongWeight
                elide: Text.ElideRight
            }
            SettingsNote {
                Layout.fillWidth: true
                text: qsTr("%1 of %2 have it on").arg(root.ticked.length).arg(root.games.length)
            }
        }

        CheckList {
            Layout.fillWidth: true
            model: root.games
            ticked: root.ticked
            searchable: true
            thinBar: true
            maxListHeight: Theme.popover.listHeight
            emptyText: qsTr("No games")
            onToggled: id => root.apply([id], !root.ticked.includes(id))
            onToggledMany: (ids, on) => root.apply(ids, on)
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Item { Layout.fillWidth: true }
            SettingsButton {
                text: qsTr("Turn on in all")
                enabled: root.ticked.length < root.games.length
                onClicked: root.apply(root.games.map(g => g.id), true)
            }
            SettingsButton {
                text: qsTr("Turn off in all")
                enabled: root.ticked.length > 0
                onClicked: root.apply(root.games.map(g => g.id), false)
            }
        }
    }
}
