pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: false
    size: "medium"
    title: qsTr("Export save backups")

    readonly property var plan: Backups.saveBackupsPlan
    readonly property bool measured: plan.measured ?? false
    property bool newestOnly: false
    property bool strangers: true
    property string path

    readonly property var strangerFigures: plan.strangers ?? ({ games: 0, bytes: 0 })
    readonly property var every: strangers ? plan.every : plan.ownEvery
    readonly property var newest: strangers ? plan.newest : plan.ownNewest
    readonly property var chosen: (newestOnly ? newest : every) ?? ({ backups: 0, games: 0, named: 0, bytes: 0 })
    readonly property var where: path === "" ? ({ free: -1, place: "", exists: false }) : Backups.target(path)
    readonly property bool noRoom: where.free >= 0 && measured && chosen.bytes > where.free
    readonly property bool ready: measured && chosen.backups > 0 && path !== "" && !noRoom && !Backups.running

    // The dialog says what it does; the toast and the result come from the window, as the job outlives it.
    function ask(newestFirst = false, withStrangers = true) {
        newestOnly = newestFirst
        strangers = withStrangers
        error.text = ""
        path = Backups.defaultFile("save-backups").toString().replace(/^file:\/\//, "")
        pathField.revert()
        Backups.planSaveBackups()
        open()
    }

    function localPath(url) {
        return decodeURIComponent(url.toString().replace(/^file:\/\//, ""))
    }

    function start() {
        const file = Qt.url("file://" + path.split("/").map(encodeURIComponent).join("/"))
        error.text = Backups.start("save-backups", file, { newestOnly: newestOnly, strangers: strangers })
        if (error.text === "")
            close()
    }

    function sizeText(bytes) {
        return Backups.sizeText(bytes)
    }

    function everyText() {
        if (!measured)
            return qsTr("Reading the backup folder…")
        return qsTr("%n backup(s) of %1 · %2", "", every.backups).arg(qsTr("%n game(s)", "", every.games)).arg(sizeText(every.bytes))
    }

    function newestText() {
        if (!measured)
            return ""
        const size = sizeText(newest.bytes)
        return newest.named > 0
               ? qsTr("%n backup(s), plus the %1 you named · %2", "", newest.backups - newest.named).arg(newest.named).arg(size)
               : qsTr("%n backup(s) · %1", "", newest.backups).arg(size)
    }

    FileDialog {
        id: saveDialog
        title: qsTr("Export save backups")
        fileMode: FileDialog.SaveFile
        nameFilters: [qsTr("Backups (*.tar.zst)")]
        defaultSuffix: "tar.zst"
        onAccepted: root.path = root.localPath(selectedFile)
    }

    PlainLabel {
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        text: qsTr("One file with the backups Lattis keeps, to store on another drive or bring back after reinstalling. Import puts them back in the backup folder.")
    }

    DialogHeading {
        Layout.topMargin: Theme.layout.spacingSmall
        text: qsTr("What to include")
    }
    PickList {
        Layout.fillWidth: true
        selectable: true
        monoDetail: false
        rowHeight: Theme.gameEditor.exportOptionHeight
        rowSpacing: Theme.layout.spacingSmall
        rowRadius: Theme.radius.small
        rowHighlight: "transparent"
        rowBorder: Theme.controls.inputBorder
        chosenBorder: Theme.palette.accent
        visibleRows: 2
        selectedIndex: root.newestOnly ? 1 : 0
        model: [
            { title: qsTr("Every backup"), detail: root.everyText() },
            { title: qsTr("The newest of each game"), detail: root.newestText() }
        ]
        onPicked: index => root.newestOnly = index === 1
    }
    SettingsCheckBox {
        visible: root.strangerFigures.games > 0
        text: qsTr("Include the %n game(s) not in your library (%1)", "", root.strangerFigures.games)
                  .arg(root.sizeText(root.strangerFigures.bytes))
        checked: root.strangers
        onToggled: root.strangers = checked
    }

    RowLayout {
        Layout.fillWidth: true
        Layout.topMargin: Theme.layout.spacingSmall
        spacing: Theme.layout.spacing

        DialogHeading { text: qsTr("Save to") }
        PlainLabel {
            text: root.measured ? root.sizeText(root.chosen.bytes) : ""
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    }
    PathField {
        id: pathField
        Layout.fillWidth: true
        path: root.path
        keepTail: true
        editable: true
        kind: "file"
        mayBeMissing: true
        fontSize: Theme.gameEditor.pathFontSize
        missingText: qsTr("Choose a file")
        onCommitted: path => root.path = path

        SettingsButton {
            flat: true
            iconPath: Icons.folder
            tip: qsTr("Choose where to save")
            onClicked: {
                const slash = root.path.lastIndexOf("/")
                saveDialog.currentFolder = Qt.url("file://" + root.path.slice(0, slash).split("/").map(encodeURIComponent).join("/"))
                saveDialog.selectedFile = Qt.url("file://" + root.path.split("/").map(encodeURIComponent).join("/"))
                saveDialog.open()
            }
        }
    }
    DialogHint {
        indented: false
        visible: text !== ""
        color: root.noRoom ? Theme.gameEditor.errorColor : Theme.gameEditor.hintColor
        text: root.noRoom
              ? qsTr("Not enough room on %1: it needs %2 and %3 is free.").arg(root.where.place)
                    .arg(root.sizeText(root.chosen.bytes)).arg(root.sizeText(root.where.free))
              : root.where.exists ? qsTr("A file with this name is there; Export replaces it.")
              : root.where.free >= 0 ? qsTr("%1 free on %2.").arg(root.sizeText(root.where.free)).arg(root.where.place)
              : ""
    }

    Label {
        id: error
        visible: text !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            primary: true
            text: qsTr("Export")
            enabled: root.ready
            onClicked: root.start()
        }
    ]
}
