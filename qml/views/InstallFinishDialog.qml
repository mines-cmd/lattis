pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Finish installing <game>": the programs the installer made, best first, to pick the game's from; Browse…, running
// the installer again and cancelling the install. Also what says "Nothing was installed". Loaded on first use.
AppDialog {
    id: root

    property var game: ({})
    property var result: ({})
    property var candidates: []
    property string error: ""
    property int selected: 0

    readonly property bool nothing: candidates.length === 0
    readonly property string outcome: result.outcome ?? ""
    readonly property string installer: (game.installer ?? "").split("/").pop()
    readonly property string message: {
        if (outcome === "nothing")
            return qsTr("The installer ended and left no program to run. Run it again, or browse for the game's "
                        + "program if it went somewhere Lattis doesn't look.")
        if ((result.text ?? "") !== "")
            return result.text
        if (nothing)
            return qsTr("The installer's program isn't known yet. Browse for the game's program, or run the installer again.")
        return qsTr("Pick the program that starts the game.")
    }

    signal picked(string id, string trashError)
    signal runAgain(string id)
    signal cancelInstall(string id)

    function ask(g) {
        game = g
        result = GameRunner.installResult(g.id)
        candidates = GameRunner.installCandidates(g.id)
        error = ""
        trashBox.checked = false
        selected = 0
        open()
    }

    function use(candidate) {
        const r = Library.finishInstall(game.id, candidate, trashBox.checked)
        if (r.error) {
            error = r.error
            return
        }
        close()
        picked(game.id, r.trashError ?? "")
    }

    carded: false
    size: "medium"
    title: nothing && outcome === "nothing" ? qsTr("Nothing was installed") : qsTr("Finish installing %1").arg(game.title ?? "")

    Loader {
        id: browser
        active: false
        sourceComponent: RomFileDialog {
            title: qsTr("Locate the program of %1").arg(root.game.title ?? "")
            nameFilters: [qsTr("Windows programs (*.exe)"), qsTr("All files (*)")]
            onPicked: file => root.use({ exe: decodeURIComponent(file.replace(/^file:\/\//, "")), startDir: "", arguments: "" })
            onClosed: browser.active = false
        }
    }

    PlainLabel {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.headingColor
        text: root.message
    }

    PlainLabel {
        visible: (root.result.details ?? "") !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        text: root.result.details ?? ""
    }

    ColumnLayout {
        visible: !root.nothing
        Layout.fillWidth: true
        spacing: Theme.layout.spacingSmall

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: list.implicitHeight
            color: Theme.controls.inputBackground
            radius: Theme.controls.inputRadius
            border.color: Theme.controls.inputBorder
            border.width: Theme.controls.inputBorderWidth

            PickList {
                id: list
                anchors.fill: parent
                model: root.candidates.map(c => ({
                    title: c.exe.split("/").pop(),
                    iconUrl: "image://exeicon/" + encodeURIComponent(c.exe),
                    detail: GameRunner.shownPath(c.exe.slice(0, c.exe.lastIndexOf("/"))),
                    tag: c.shortcut ? qsTr("shortcut") : GameRunner.sizeText(c.size)
                }))
                detailed: true
                keyboard: true
                visibleRows: 5
                rowHeight: Theme.gameEditor.appRowHeight
                padding: Theme.layout.spacingSmall
                rowRadius: Theme.controls.inputRadius
                rowHighlight: Theme.gameEditor.appRowHighlight
                rowPressed: Theme.gameEditor.appRowPressed
                titleColor: Theme.controls.labelColor
                selectable: true
                selectedIndex: root.selected
                onPicked: index => root.selected = index
            }
        }
    }

    RowLayout {
        visible: root.installer !== "" && !root.nothing
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        SettingsCheckBox {
            id: trashBox
            text: qsTr("Move the installer to the trash")
        }
        Item { Layout.fillWidth: true }
        PlainLabel {
            text: qsTr("Otherwise kept for a reinstall")
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    }

    PlainLabel {
        visible: root.error !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
        text: root.error
    }

    Item { Layout.preferredHeight: Theme.gameEditor.rowSpacing }

    footerStart: SettingsButton {
        text: qsTr("Cancel the install")
        ghost: true
        textColor: Theme.gameEditor.errorColor
        onClicked: {
            root.close()
            root.cancelInstall(root.game.id)
        }
    }

    footer: [
        SettingsButton {
            text: qsTr("Browse…")
            onClicked: browser.active = true
        },
        SettingsButton {
            text: qsTr("Run the installer again")
            primary: root.nothing
            onClicked: {
                root.close()
                root.runAgain(root.game.id)
            }
        },
        SettingsButton {
            visible: !root.nothing
            text: qsTr("Use this program")
            primary: true
            onClicked: root.use(root.candidates[root.selected])
        }
    ]
}
