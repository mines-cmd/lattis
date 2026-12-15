pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
MotionPopup {
    id: root

    property string presetId
    property string name
    property int total
    property var games: []
    property var ticked: []

    signal turnOffRequested(string id, var ids)

    function toggled(id) {
        ticked = ticked.includes(id) ? ticked.filter(t => t !== id) : ticked.concat([id])
    }

    property Item anchor

    function openFor(preset, total, anchor) {
        presetId = preset.id
        name = preset.name
        root.total = total
        games = Library.steamPresetGames(preset.id)
        ticked = []
        root.anchor = anchor
        open()
    }

    // True once the popup has shown and its list has settled; the side it opens on is chosen then and kept, so a
    // search that shortens the list doesn't flip it from above the count to below it.
    property bool above: false
    property bool settled: false

    // Under the count with its right edge on the popup's, or above it where the window has no room below.
    function place() {
        const overlay = Overlay.overlay
        const at = anchor.mapToItem(overlay, 0, 0)
        const gap = Theme.layout.spacing / 2
        const h = Math.max(height, column.implicitHeight + topPadding + bottomPadding)
        if (!settled) {
            const room = overlay.height - at.y - anchor.height - gap - margins
            above = h > room && room < at.y
        }
        x = Math.max(gap, Math.min(at.x + anchor.width - width, overlay.width - width - gap))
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

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacingSmall

            PlainLabel {
                Layout.maximumWidth: parent.width / 2
                text: root.name
                color: Theme.controls.labelColor
                font.weight: Theme.font.strongWeight
                elide: Text.ElideRight
            }
            Label {
                Layout.fillWidth: true
                text: qsTr("is on in %1 of %2 games").arg(root.games.length).arg(root.total)
                color: Theme.controls.labelColor
                elide: Text.ElideRight
            }
        }

        CheckList {
            Layout.fillWidth: true
            model: root.games
            ticked: root.ticked
            withSelectAll: true
            thinBar: true
            maxListHeight: Theme.popover.listHeight
            onToggled: id => root.toggled(id)
            onToggledMany: (ids, on) => root.ticked = on ? root.ticked.concat(ids.filter(id => !root.ticked.includes(id)))
                                                         : root.ticked.filter(id => !ids.includes(id))
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            SettingsNote {
                Layout.fillWidth: true
                text: root.ticked.length === 0 ? qsTr("Tick the games to turn it off in") : ""
            }
            SettingsButton {
                text: root.ticked.length === 0 ? qsTr("Turn off in all")
                                               : qsTr("Turn off in %n selected", "", root.ticked.length)
                onClicked: {
                    root.close()
                    root.turnOffRequested(root.presetId, root.ticked)
                }
            }
        }
    }
}
