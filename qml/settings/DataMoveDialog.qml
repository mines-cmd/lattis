pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: false
    size: "medium"
    title: back ? qsTr("Move back to default") : qsTr("Move data folder")
    closable: !busy && !moved
    closePolicy: busy || moved ? Popup.NoAutoClose : Popup.CloseOnEscape

    readonly property bool busy: DataMove.running
    property bool moved: false
    // Moving the data back from where the link leads, into the data folder itself: no folder to choose.
    property bool back: false
    property string folder
    property var result: ({})
    property string error
    readonly property string blocked: (GameRunner.running, DataMove.busyText())
    readonly property bool checking: back ? result.ok === undefined : folder !== "" && result.folder !== folder
    readonly property bool ready: (back || folder !== "") && !checking && result.ok === true

    function askBack(startNow) {
        back = true
        moved = false
        error = ""
        leftAt = ""
        autoStart = startNow ?? false
        folder = ""
        result = ({})
        DataMove.checkBack()
        open()
    }

    function ask(folderToCheck, startNow) {
        back = false
        moved = false
        error = ""
        leftAt = ""
        autoStart = startNow ?? false
        pick(folderToCheck ?? "")
        open()
    }

    function pick(path) {
        folder = path
        result = ({})
        if (path !== "")
            DataMove.check(path)
    }

    function begin() {
        error = back ? DataMove.startBack() : DataMove.start(folder)
    }

    Connections {
        target: DataMove
        function onChecked(checkedFolder, checkedResult) {
            if (checkedFolder !== root.folder)
                return
            root.result = checkedResult
            if (root.autoStart && root.ready)
                root.begin()
            root.autoStart = false
        }
        function onFinished(message, leftAt) {
            if (message !== "")
                root.error = message
            else if (!root.cancelled) {
                root.leftAt = leftAt
                root.moved = true
            }
            root.cancelled = false
        }
    }
    property bool cancelled: false
    property string leftAt
    // The screenshot hook: start as soon as the target is checked.
    property bool autoStart: false

    LazyFolderDialog {
        id: folderDialog
        title: qsTr("Choose the folder to move the data folder into")
        onPicked: path => root.pick(path)
    }

    readonly property string stageText: {
        const stage = DataMove.stage
        if (DataMove.cancelling)
            return qsTr("Removing the copy")
        if (stage === "copying")
            return DataMove.total > 0
                   ? qsTr("Copying: %1 of %2").arg(DataMove.sizeText(DataMove.done)).arg(DataMove.sizeText(DataMove.total))
                   : qsTr("Copying")
        if (stage === "verifying")
            return DataMove.total > 0 ? qsTr("Checking: %1 of %n file(s)", "", DataMove.total).arg(DataMove.done)
                                      : qsTr("Checking")
        return qsTr("Switching to the new folder")
    }

    DialogHint {
        indented: false
        visible: !root.busy && !root.moved
        text: root.back
              ? qsTr("Copies your library from %1 back to %2. What is stored in %1 goes to the trash once the copy is checked, and Lattis restarts.")
                    .arg(DataMove.movedTo).arg(DataMove.path)
              : root.blocked !== "" || DataMove.movedTo === ""
              ? qsTr("Moves your games, art, themes and settings to a folder you choose, on another drive, say. "
                     + "Lattis restarts when it's done, and what was there goes to the trash once the new copy is checked.")
              : qsTr("Moves the library again. What is stored in %1 goes to the trash once the new copy is checked, and Lattis restarts.")
                    .arg(DataMove.movedTo)
    }

    ColumnLayout {
        visible: !root.busy && !root.moved
        Layout.fillWidth: true
        spacing: Theme.layout.spacing / 2

        DialogFieldLabel { visible: !root.back; text: qsTr("Move to") }
        PathField {
            id: field
            visible: !root.back
            Layout.fillWidth: true
            path: root.folder
            editable: true
            copyable: false
            fontSize: Theme.gameEditor.pathFontSize
            missingText: qsTr("Choose a folder")
            onCommitted: path => root.pick(path)

            SettingsButton {
                text: qsTr("Choose…")
                iconPath: Icons.folder
                onClicked: folderDialog.active = true
            }
        }
        DialogPathHint {
            indented: false
            visible: root.ready && !root.back
            text: qsTr("Stored in %1").arg(DataMove.shown(root.result.target ?? ""))
        }
        DialogHint {
            indented: false
            visible: root.ready
            text: root.result.sameDrive
                  ? qsTr("%1 on the same drive: it moves at once.").arg(DataMove.sizeText(root.result.bytes ?? 0))
                  : (root.result.free ?? -1) >= 0
                    ? qsTr("Needs %1 on that drive, %2 free.").arg(DataMove.sizeText(root.result.needed ?? 0))
                                                              .arg(DataMove.sizeText(root.result.free))
                    : qsTr("Needs %1 on that drive.").arg(DataMove.sizeText(root.result.needed ?? 0))
        }
        DialogHint {
            indented: false
            visible: root.checking && (root.back || root.folder !== "")
            text: qsTr("Checking…")
        }
    }

    ColumnLayout {
        visible: root.busy
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            Layout.fillWidth: true
            text: root.stageText
            color: Theme.gameEditor.labelColor
        }
        InstallProgress {
            Layout.fillWidth: true
            progress: DataMove.stage === "copying" && DataMove.total > 0 ? DataMove.done / DataMove.total
                    : DataMove.stage === "verifying" && DataMove.total > 0 ? DataMove.done / DataMove.total : -1
        }
        DialogPathHint {
            indented: false
            visible: DataMove.stage === "copying" && DataMove.file !== ""
            text: DataMove.file
            elide: Text.ElideMiddle
            maximumLineCount: 1
        }
        DialogHint {
            indented: false
            text: qsTr("Nothing changes until all of it is copied and checked; Cancel leaves everything as it was.")
        }
    }

    Label {
        visible: root.moved
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        text: root.leftAt === "" ? qsTr("Moved. Restarting…")
                                 : qsTr("Moved. The old folder couldn't go to the trash and is still at %1. Restarting…")
                                       .arg(DataMove.shown(root.leftAt))
        color: Theme.gameEditor.labelColor
    }

    Label {
        visible: text !== "" && !root.busy && !root.moved
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.errorColor
        textFormat: Text.PlainText
        text: root.error !== "" ? root.error
            : root.blocked !== "" ? root.blocked
            : (root.back || root.folder !== "") && !root.checking && root.result.noRoom
              ? qsTr("There isn't enough room on that drive: %1 needed, %2 free.")
                    .arg(DataMove.sizeText(root.result.needed ?? 0)).arg(DataMove.sizeText(root.result.free ?? 0))
            : (root.back || root.folder !== "") && !root.checking && root.result.ok === false ? (root.result.text ?? "") : ""
    }

    footer: [
        SettingsButton {
            visible: !root.moved
            text: qsTr("Cancel")
            enabled: !DataMove.cancelling
            onClicked: {
                if (root.busy) {
                    root.cancelled = true
                    DataMove.cancel()
                } else {
                    root.close()
                }
            }
        },
        SettingsButton {
            visible: !root.moved && !root.busy
            primary: true
            text: root.back ? qsTr("Move back and restart") : qsTr("Move and restart")
            enabled: root.ready && root.blocked === "" && !root.busy
            onClicked: root.begin()
        }
    ]
}
