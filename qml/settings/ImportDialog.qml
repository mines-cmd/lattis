pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Dialogs
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: true
    size: "medium"
    // The plan is gone once done: what was imported names it then.
    readonly property string kind: root.done !== "" ? root.done : (root.plan.kind ?? "")
    title: kind === "library" ? qsTr("Import library") : kind === "saves" ? qsTr("Import saves")
         : kind === "game-saves" ? qsTr("Import game saves") : kind === "save-backups" ? qsTr("Import save backups")
         : qsTr("Import")
    closable: !busy && done !== "library"

    readonly property var plan: Backups.importPlan
    readonly property bool library: plan.kind === "library"
    readonly property bool gameSaves: plan.kind === "game-saves"
    readonly property bool saveBackups: plan.kind === "save-backups"
    readonly property var parts: plan.parts ?? []
    readonly property bool busy: Backups.importing
    property string done: ""
    property Window hostWindow: null
    // Archives go into a folder no game writes to.
    readonly property string blocked: (GameRunner.running, saveBackups ? "" : Backups.gamesRunning())

    function pick() {
        const hook = Backups.screenshotImport()
        if (hook.file !== undefined) {
            ask(hook.file)
            if (hook.start && error.text === "")
                start()
            return
        }
        fileDialog.currentFolder = Backups.importFolder()
        fileDialog.open()
    }

    function ask(file) {
        done = ""
        error.text = Backups.openImport(file)
        open()
    }

    function start() {
        error.text = Backups.startImport()
    }

    function now(target) {
        if (target.problem !== "")
            return ""
        if (!target.exists)
            return qsTr("nothing there now")
        return target.bytes < 0 ? "" : qsTr("%1 now").arg(Backups.sizeText(target.bytes))
    }

    height: Math.min(implicitHeight, parent.height - 2 * Theme.gameEditor.padding)
    closePolicy: root.busy || root.done === "library" ? Popup.NoAutoClose : Popup.CloseOnEscape

    Connections {
        target: Backups
        function onImportFinished(kind, message) {
            if (message === "")
                root.done = kind
            else if (message !== qsTr("Cancelled"))
                error.text = message
        }
    }

    FileDialog {
        id: fileDialog
        parentWindow: root.hostWindow
        title: qsTr("Import")
        fileMode: FileDialog.OpenFile
        nameFilters: [qsTr("Backups (*.tar.zst)"), qsTr("All files (*)")]
        onAccepted: root.ask(selectedFile)
    }

    component PartRow: ColumnLayout {
        id: partRow
        required property var modelData
        readonly property var part: modelData
        readonly property var fine: part.targets.filter(t => t.problem === "")
        readonly property var notFine: part.targets.filter(t => t.problem !== "")

        Layout.fillWidth: true
        spacing: 2
        opacity: part.restorable ? 1 : Theme.gameEditor.readOnlyOpacity

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing
            SettingsCheckBox {
                Layout.fillWidth: true
                text: partRow.part.kind === "besideRoms"
                      ? qsTr("%1, next to %n ROM(s)", "", partRow.part.targets.length).arg(partRow.part.name)
                      : partRow.part.name
                checked: partRow.part.checked
                enabled: partRow.part.restorable && !root.busy
                onToggled: Backups.checkImportPart(partRow.part.index, checked)
            }
            Label {
                visible: (partRow.part.kind === "proton" || partRow.part.kind === "gameSaves" || partRow.part.kind === "saveBackups") && partRow.part.bytes >= 0
                text: Backups.sizeText(partRow.part.bytes)
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
            }
        }
        DialogHint {
            visible: text !== ""
            text: partRow.part.problem
        }
        DialogHint {
            visible: text !== ""
            text: partRow.part.installText
        }
        DialogHint {
            visible: partRow.part.kind === "saveBackups" && partRow.part.problem === ""
            text: (partRow.part.already > 0 ? qsTr("%1 already there; they stay as they are. ").arg(partRow.part.already) : "")
                  + qsTr("A backup you named keeps its name.")
        }
        Repeater {
            model: partRow.part.problem === "" && (partRow.part.kind === "saves" || partRow.part.kind === "keys" || partRow.part.kind === "gameSaves") ? partRow.fine : []
            DialogPathHint {
                required property var modelData
                text: modelData.label + (root.now(modelData) === "" ? "" : "  (" + root.now(modelData) + ")")
            }
        }
        DialogHint {
            visible: partRow.part.problem === "" && partRow.part.kind === "proton" && partRow.fine.length > 0
            text: partRow.fine.length > 0 ? (root.now(partRow.fine[0]) === "" ? qsTr("Over its prefix in Steam.")
                                             : qsTr("Over its prefix in Steam (%1).").arg(root.now(partRow.fine[0])))
                                          : ""
        }
        DialogHint {
            visible: partRow.part.problem === "" && partRow.part.kind === "besideRoms" && partRow.fine.length > 0
            text: partRow.fine.map(t => t.label).join(", ")
        }
        Repeater {
            model: partRow.part.problem === "" ? partRow.notFine : []
            DialogHint {
                required property var modelData
                text: qsTr("%1: %2").arg(modelData.label).arg(modelData.problem)
            }
        }
    }
    component PartGroup: ColumnLayout {
        id: group
        property string title
        property var kinds: []
        readonly property var members: root.parts.filter(p => group.kinds.includes(p.kind))

        visible: members.length > 0
        Layout.fillWidth: true
        spacing: Theme.gameEditor.rowSpacing

        DialogHeading { text: group.title }
        DialogColumnCard {
            Repeater {
                model: group.members
                PartRow {}
            }
        }
    }

    Flickable {
        id: flick
        visible: root.plan.kind !== undefined && !root.busy && root.done === ""
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: content.implicitHeight
        contentHeight: content.implicitHeight
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: SettingsScrollBar { id: scrollBar }

        ColumnLayout {
            id: content
            width: flick.width - (scrollBar.shown ? scrollBar.width + Theme.layout.spacing : 0)
            spacing: Theme.gameEditor.rowSpacing

            DialogColumnCard {
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing
                    Label {
                        Layout.fillWidth: true
                        text: root.plan.file ?? ""
                        color: Theme.gameEditor.labelColor
                        elide: Text.ElideMiddle
                    }
                    Label {
                        visible: root.library && (root.parts[0]?.bytes ?? -1) >= 0
                        text: Backups.sizeText(root.parts[0]?.bytes ?? 0)
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                    }
                }
                DialogHint {
                    indented: false
                    text: root.library && (root.plan.games ?? -1) >= 0
                          ? qsTr("%n game(s), made %1", "", root.plan.games).arg(root.plan.made ?? "")
                          : qsTr("Made %1").arg(root.plan.made ?? "")
                }
                DialogHint {
                    indented: false
                    visible: !root.gameSaves && !root.saveBackups
                    text: root.plan.sameLibrary ? qsTr("From this library.")
                        : root.library ? qsTr("From another library.")
                        : qsTr("From another library: saves of games that aren't in yours stay in the backup. Import its library first to restore them.")
                }
                Label {
                    visible: text !== ""
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: Theme.gameEditor.warningColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                    text: root.plan.warning ?? ""
                }
            }

            DialogHeading { visible: root.library; text: qsTr("Replaces your library") }
            DialogColumnCard {
                visible: root.library
                RowLayout {
                    Layout.fillWidth: true
                    spacing: Theme.layout.spacing
                    Label {
                        Layout.fillWidth: true
                        text: qsTr("%n game(s) now", "", root.plan.gamesNow ?? 0)
                        color: Theme.gameEditor.labelColor
                    }
                    Label {
                        text: root.library && root.parts.length > 0 ? root.now(root.parts[0].targets[0]) : ""
                        color: Theme.gameEditor.hintColor
                        font.pixelSize: Theme.gameEditor.hintFontSize
                    }
                }
                DialogPathHint {
                    indented: false
                    text: root.plan.dataDir ?? ""
                }
                DialogHint {
                    indented: false
                    visible: (root.plan.carriedOver ?? []).length > 0
                    text: qsTr("Kept, as the backup doesn't have them: %1.").arg((root.plan.carriedOver ?? []).join(", "))
                }
            }

            PartGroup {
                visible: members.length > 0
                title: qsTr("Game saves")
                kinds: ["gameSaves"]
            }
            PartGroup {
                visible: members.length > 0
                title: qsTr("Save backups")
                kinds: ["saveBackups"]
            }
            PartGroup {
                visible: !root.library && members.length > 0
                title: qsTr("Emulator saves")
                kinds: ["saves", "besideRoms"]
            }
            PartGroup {
                visible: !root.library && members.length > 0
                title: qsTr("Keys and firmware")
                kinds: ["keys"]
            }
            PartGroup {
                visible: !root.library && members.length > 0
                title: qsTr("Proton games' saves")
                kinds: ["proton"]
            }
            DialogHint {
                indented: false
                visible: !root.library && root.parts.length === 0
                text: qsTr("This backup holds no saves.")
            }

            DialogHint {
                indented: false
                text: root.saveBackups ? qsTr("Nothing in your backup folder is replaced or removed: only the backups it doesn't have are added.")
                    : root.library ? qsTr("What you have now is moved aside, not deleted: %1. The app restarts when it's done.").arg(root.plan.aside ?? "")
                                   : qsTr("What you have now is moved aside, not deleted, next to where it is.")
            }
        }
    }

    ColumnLayout {
        visible: root.busy
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            Layout.fillWidth: true
            text: Backups.importTotal > 0 ? qsTr("Importing: %1 of %2").arg(Backups.sizeText(Backups.importBytes)).arg(Backups.sizeText(Backups.importTotal))
                                          : qsTr("Importing: %1").arg(Backups.sizeText(Backups.importBytes))
            color: Theme.gameEditor.labelColor
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: Theme.gameEditor.progressHeight
            radius: Theme.gameEditor.progressRadius
            color: Theme.gameEditor.progressTrack
            Rectangle {
                height: parent.height
                radius: parent.radius
                width: Backups.importTotal > 0 ? parent.width * Math.min(1, Backups.importBytes / Backups.importTotal) : 0
                color: Theme.gameEditor.progressFill
            }
        }
        DialogHint { indented: false; text: qsTr("Nothing changes until all of it is in; Cancel leaves everything as it was.") }
    }

    Label {
        visible: root.done !== "" && !root.busy
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.done === "library" ? qsTr("Imported. Restarting…")
                                      : root.done === "save-backups" ? qsTr("Imported. The backups are in your backup folder; the notice on the main window says how many.")
                                      : qsTr("Imported. The notice on the main window shows where what you had went.")
        color: Theme.gameEditor.labelColor
    }

    Label {
        id: error
        visible: text !== ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
    }
    Label {
        visible: root.blocked !== "" && root.plan.kind !== undefined && !root.busy && root.done === ""
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
        text: root.blocked
    }
    DialogHint {
        indented: false
        visible: !root.library && !root.saveBackups && root.plan.kind !== undefined && !root.busy && root.done === ""
        text: root.gameSaves ? qsTr("Close the game first.") : qsTr("Close any emulator you started outside the launcher first.")
    }

    footerStart: [
        Label {
            Layout.fillWidth: true
            visible: root.plan.kind !== undefined && !root.busy && root.done === ""
            text: (root.plan.bytes ?? 0) > 0 ? qsTr("%1 to restore").arg(Backups.sizeText(root.plan.bytes)) : ""
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    ]

    footer: [
        SettingsButton {
            visible: root.done !== "library"
            text: root.busy ? qsTr("Cancel") : root.done !== "" || root.plan.kind === undefined ? qsTr("Close") : qsTr("Cancel")
            onClicked: root.busy ? Backups.cancelImport() : root.close()
        },
        SettingsButton {
            visible: root.plan.kind !== undefined && !root.busy && root.done === ""
            primary: true
            text: root.library ? qsTr("Import and restart") : qsTr("Import")
            enabled: root.blocked === "" && !Backups.running && (root.plan.anyChecked ?? false)
            onClicked: root.start()
        }
    ]
}
