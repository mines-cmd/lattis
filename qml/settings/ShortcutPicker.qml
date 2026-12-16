pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AppDialog {
    id: root

    carded: true
    size: "medium"
    title: choosing ? qsTr("Choose a Steam shortcut") : qsTr("Add existing shortcuts")

    property var shortcuts: []
    property var checked: ({})
    property bool addNow: true
    property bool choosing: false

    signal done()
    signal chosen(var appIds)
    signal choice(var shortcut)

    function openFresh(picked) {
        shortcuts = Library.steamShortcuts().filter(s => !choosing || s.canManage)
        const c = {}
        for (const s of shortcuts)
            c[s.appId] = picked ? picked.includes(s.appId) : s.checked
        checked = c
        error.text = ""
        open()
    }

    readonly property var picked: shortcuts.filter(s => checked[s.appId]).map(s => s.appId)

    function add() {
        if (!addNow) {
            chosen(picked)
            close()
            return
        }
        error.text = Library.addSteamShortcuts(picked)
        if (error.text === "") {
            close()
            done()
        }
    }

    width: Math.min(Theme.settingsWindow.pickerWidth, parent.width - 2 * Theme.gameEditor.padding)
    height: Math.min(implicitHeight, parent.height - 2 * Theme.gameEditor.padding)

    Label {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.labelColor
        text: root.choosing
              ? (root.shortcuts.length === 0
                 ? qsTr("Steam has no Windows non-Steam games outside the library.")
                 : qsTr("%n Windows program(s) Steam has as non-Steam games and the library doesn't. "
                        + "It keeps its shortcut, Proton version and Wine prefix.", "", root.shortcuts.length))
              : root.shortcuts.length === 0
              ? qsTr("Every non-Steam game Steam has is in the library already.")
              : qsTr("Your non-Steam games in Steam that aren't in the library. They come in as Proton games "
                     + "and keep their shortcut, so their play time, art and Wine prefix stay with them. "
                     + "Uncheck what isn't a game.")
    }

    ListView {
        id: list
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: contentHeight
        visible: root.shortcuts.length > 0
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        model: root.shortcuts
        spacing: Theme.layout.spacing
        ScrollBar.vertical: SettingsScrollBar { id: bar }

        delegate: RowLayout {
            id: row
            required property var modelData
            width: ListView.view.width - (bar.shown ? bar.reserve : 0)
            spacing: Theme.layout.spacing

            SettingsCheckBox {
                visible: !root.choosing
                checked: root.checked[row.modelData.appId] ?? false
                onToggled: {
                    const c = Object.assign({}, root.checked)
                    c[row.modelData.appId] = checked
                    root.checked = c
                }
            }
            Rectangle {
                Layout.preferredWidth: Theme.settingsWindow.pickerArtSize
                Layout.preferredHeight: Theme.settingsWindow.pickerArtSize
                radius: Theme.radius.small
                color: Theme.settingsWindow.cardBackground
                clip: true
                Image {
                    anchors.fill: parent
                    visible: row.modelData.art !== ""
                    source: row.modelData.art
                    sourceSize.width: Theme.settingsWindow.pickerArtSize * 2
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing
                    PlainLabel {
                        Layout.fillWidth: true
                        text: row.modelData.name
                        color: Theme.controls.labelColor
                        font.pixelSize: Theme.controls.labelFontSize
                        elide: Text.ElideRight
                    }
                    Label {
                        text: row.modelData.tool !== "" ? row.modelData.tool : qsTr("runs natively")
                        color: row.modelData.tool !== "" ? Theme.settingsWindow.markerColor
                                                         : Theme.controls.descriptionColor
                        font.pixelSize: Theme.settingsWindow.markerFontSize
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: row.modelData.target
                    color: Theme.controls.descriptionColor
                    font.family: Theme.font.monoFamily
                    font.pixelSize: Theme.controls.descriptionFontSize
                    elide: Text.ElideMiddle
                }
            }
            SettingsButton {
                visible: row.modelData.canManage
                text: root.choosing ? qsTr("Choose") : qsTr("Add as mod manager")
                onClicked: {
                    if (root.choosing) {
                        root.choice(row.modelData)
                        root.close()
                        return
                    }
                    const problem = Library.addSteamShortcutAsModManager(row.modelData.appId)
                    if (problem !== "") {
                        error.text = problem
                        return
                    }
                    root.openFresh(root.picked.filter(id => id !== row.modelData.appId))
                }
            }
        }
    }

    Label {
        id: error
        visible: text !== ""
        Layout.fillWidth: true
        color: Theme.controls.problemsText
        wrapMode: Text.WordWrap
    }

    footer: [
        SettingsButton {
            text: root.shortcuts.length === 0 ? qsTr("Close") : qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            visible: root.shortcuts.length > 0 && !root.choosing
            text: root.picked.length === 0 ? qsTr("Add none")
                  : root.picked.length === 1 ? qsTr("Add 1 game") : qsTr("Add %1 games").arg(root.picked.length)
            primary: true
            enabled: root.picked.length > 0 || !root.addNow
            onClicked: root.add()
        }
    ]
}
