pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    carded: false
    size: "medium"
    ownWidth: Theme.gameEditor.moveWidth
    title: progressing ? (back ? qsTr("Moving your library home") : qsTr("Moving your library"))
         : back ? qsTr("Move back to default")
         : again ? qsTr("Move again")
         : qsTr("Move data folder")
    closable: !progressing
    closePolicy: progressing ? Popup.NoAutoClose : Popup.CloseOnEscape

    readonly property bool busy: DataMove.running
    property bool moved: false
    // Busy, or done and about to restart: the progress view.
    readonly property bool progressing: busy || moved
    // Moving the data back from where the link leads, into the data folder itself: no folder to choose.
    property bool back: false
    // Moving it again: it is already in another folder.
    readonly property bool again: !back && DataMove.movedTo !== ""
    property string folder
    property var result: ({})
    property string error
    // Set by hand: a compiled binding drops a read of GameRunner.running made only to depend on it.
    property var blocked: DataMove.busy()
    readonly property bool isBlocked: blocked.lead !== undefined
    readonly property bool choosing: back || folder !== ""
    readonly property bool checking: back ? result.ok === undefined : folder !== "" && result.folder !== folder
    readonly property bool ready: choosing && !checking && result.ok === true
    readonly property bool noRoom: choosing && !checking && result.noRoom === true
    // What the table shows: the new place and the space, once the target is known to be fit or only short of room.
    readonly property bool hasFacts: ready || noRoom

    Connections {
        target: GameRunner
        function onRunningChanged() { root.blocked = DataMove.busy() }
    }

    function askBack(startNow) {
        blocked = DataMove.busy()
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
        blocked = DataMove.busy()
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
        error = ""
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

    // Copy, Check, Switch, Restart.
    readonly property int stageIndex: moved ? 3
        : DataMove.stage === "switching" ? 2
        : DataMove.stage === "verifying" ? 1 : 0
    readonly property bool copying: stageIndex === 0 && !DataMove.cancelling
    readonly property real copyFraction: DataMove.total > 0 ? Math.min(1, DataMove.done / DataMove.total) : 0
    // The whole bar: the copy is the first part of it, the check slides, the switch is nearly the end.
    readonly property real barFraction: stageIndex === 0 ? copyFraction * Theme.gameEditor.moveCopyShare
        : stageIndex === 1 ? -1
        : stageIndex === 2 ? Theme.gameEditor.moveSwitchShare : 1
    readonly property string headline: {
        if (DataMove.cancelling)
            return qsTr("Removing the copy")
        switch (stageIndex) {
        case 0: return DataMove.total > 0 ? qsTr("%1%").arg(Math.round(copyFraction * 100)) : qsTr("Starting")
        case 1: return qsTr("Checking the copy")
        case 2: return qsTr("Switching to it")
        }
        return qsTr("Restarting…")
    }
    readonly property string timeLeft: {
        const s = DataMove.secondsLeft
        return s < 0 ? "" : s < 60 ? qsTr("%1 s left").arg(s) : qsTr("%1 min left").arg(Math.ceil(s / 60))
    }
    readonly property string progressNote: {
        if (DataMove.cancelling)
            return ""
        if (stageIndex === 0 && DataMove.total > 0) {
            const amount = qsTr("%1 of %2").arg(DataMove.sizeText(DataMove.done)).arg(DataMove.sizeText(DataMove.total))
            return timeLeft !== "" ? amount + " · " + timeLeft : amount
        }
        return stageIndex === 1 ? qsTr("Comparing with the original") : ""
    }

    // The state the content is in: a change of it fades the dialog's content in again.
    readonly property string viewKey: [progressing ? "p" + stageIndex + DataMove.cancelling : "f",
                                       back, folder === "", checking, result.ok, result.noRoom,
                                       isBlocked, error !== ""].join("/")
    onViewKeyChanged: swapContent()

    readonly property string spaceText: {
        const needed = result.needed ?? 0
        const free = result.free ?? -1
        if (result.sameDrive)
            return free >= 0 ? qsTr("Moves at once · %1 free").arg(DataMove.sizeText(free)) : qsTr("Moves at once")
        return free >= 0 ? qsTr("%1 needed · %2 free").arg(DataMove.sizeText(needed)).arg(DataMove.sizeText(free))
                         : qsTr("%1 needed").arg(DataMove.sizeText(needed))
    }
    readonly property var factRows: {
        const rows = []
        if (!back)
            rows.push({ label: qsTr("New location"), value: DataMove.shown(result.target ?? ""), path: true })
        rows.push({ label: qsTr("Space"), value: spaceText, bad: noRoom })
        return rows
    }
    readonly property real spaceFraction: {
        if (back || result.sameDrive)
            return -1
        const needed = result.needed ?? 0
        const free = result.free ?? -1
        return noRoom ? 1 : free > 0 ? Math.max(Theme.gameEditor.factsBarMinimum, Math.min(1, needed / free)) : -1
    }

    // What stops the move, in the one place under the facts: a failed start, a game running, no room, or the
    // check's own refusal.
    readonly property string refusalLead: {
        if (error === "" && isBlocked)
            return blocked.lead
        return error === "" && noRoom ? qsTr("%1 short.").arg(DataMove.sizeText(result.shortBy ?? 0)) : ""
    }
    readonly property string refusalText: {
        if (error !== "")
            return error
        if (isBlocked)
            return blocked.advice
        if (noRoom)
            return back ? qsTr("Free up some room there first.") : qsTr("Choose another folder.")
        return choosing && !checking && result.ok === false ? (result.text ?? "") : ""
    }

    AnimatedHeight {
        Layout.fillWidth: true

        // The form: where to, what it needs, what stops it.
        ColumnLayout {
            visible: !root.progressing
            Layout.fillWidth: true
            spacing: 0

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.leadColor
                text: root.back
                      ? qsTr("Back to the default folder, without the link. The copy in the other folder goes to the trash once the new one is checked.")
                      : root.again
                        ? qsTr("The old folder goes to the trash once the new copy is checked.")
                        : qsTr("Moves Lattis’s own data (settings, themes, art, game info) to a folder you choose. Your games and ROMs stay where they are.")
            }

            ColumnLayout {
                visible: root.again || root.back
                Layout.fillWidth: true
                Layout.topMargin: Theme.gameEditor.rowSpacing
                spacing: 0

                DialogFieldLabel {
                    Layout.bottomMargin: Theme.gameEditor.labelSpacing
                    color: Theme.gameEditor.leadColor
                    text: qsTr("From")
                }
                PathField {
                    Layout.fillWidth: true
                    path: DataMove.movedTo
                    keepTail: true
                    copyable: false
                    iconPath: Icons.hardDrive2Line
                    fontSize: Theme.gameEditor.pathFontSize
                }
                Item {
                    Layout.fillWidth: true
                    implicitHeight: Theme.controls.iconSize + Theme.layout.spacing
                    Icon {
                        anchors.centerIn: parent
                        path: Icons.arrowDown
                        size: Theme.controls.iconSize * 7 / 8
                        color: Theme.gameEditor.hintColor
                    }
                }
            }

            DialogFieldLabel {
                visible: !root.back
                Layout.topMargin: root.again ? 0 : Theme.gameEditor.rowSpacing
                Layout.bottomMargin: Theme.gameEditor.labelSpacing
                color: Theme.gameEditor.leadColor
                text: root.again ? qsTr("To") : qsTr("Move to")
            }
            DialogFieldLabel {
                visible: root.back
                Layout.bottomMargin: Theme.gameEditor.labelSpacing
                color: Theme.gameEditor.leadColor
                text: qsTr("To")
            }
            PathField {
                visible: root.back
                Layout.fillWidth: true
                path: DataMove.path
                keepTail: true
                copyable: false
                iconPath: Icons.folder
                fontSize: Theme.gameEditor.pathFontSize
            }
            PathField {
                id: field
                visible: !root.back
                Layout.fillWidth: true
                path: root.folder
                keepTail: true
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

            // One region for everything that follows a choice, so the dialog doesn't jump.
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumHeight: root.again || root.back ? 0 : Theme.gameEditor.moveRegionHeight
                spacing: Theme.gameEditor.rowSpacing

                DialogHint {
                    visible: !root.choosing
                    indented: false
                    Layout.topMargin: Theme.gameEditor.rowSpacing / 2
                    textFormat: Text.RichText
                    text: qsTr("Lattis puts it in a folder called %1 inside it.")
                          .arg("<span style=\"font-family:" + Theme.font.monoFamily + "\">lattis</span>")
                }
                DialogHint {
                    visible: root.choosing && root.checking
                    indented: false
                    text: qsTr("Checking…")
                }
                DialogFacts {
                    visible: root.hasFacts && !root.checking
                    Layout.topMargin: Theme.gameEditor.rowSpacing
                    rows: root.factRows
                    fraction: root.spaceFraction
                    barBad: root.noRoom
                }
                DialogCallout {
                    id: refusal
                    Layout.topMargin: root.hasFacts && !root.checking ? 0 : Theme.gameEditor.rowSpacing
                    shown: root.refusalLead !== "" || root.refusalText !== ""
                    lead: root.refusalLead
                    text: root.refusalText
                }
                Item { Layout.fillHeight: true }
            }
        }

        // The move under way.
        ColumnLayout {
            visible: root.progressing
            Layout.fillWidth: true
            spacing: 0

            StageSteps {
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.gameEditor.rowSpacing
                stages: [qsTr("Copy"), qsTr("Check"), qsTr("Switch"), qsTr("Restart")]
                current: root.stageIndex
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.layout.spacing
                spacing: Theme.layout.spacing

                Label {
                    text: root.headline
                    color: Theme.gameEditor.headingColor
                    font.pixelSize: Theme.font.headingSize
                    font.weight: Theme.font.strongWeight
                    font.features: { "tnum": 1 }
                }
                Item { Layout.fillWidth: true }
                PlainLabel {
                    text: root.progressNote
                    color: Theme.gameEditor.hintColor
                    font.features: { "tnum": 1 }
                }
            }
            InstallProgress {
                Layout.fillWidth: true
                implicitHeight: Theme.gameEditor.moveBarHeight
                radius: Theme.radius.tiny
                progress: root.barFraction
                tickDuration: Theme.gameEditor.moveBarTick
                slideDuration: Theme.gameEditor.moveSlideDuration
            }
            DialogPathHint {
                visible: root.stageIndex < 3
                indented: false
                Layout.topMargin: Theme.layout.spacing
                color: Theme.gameEditor.hintColor
                text: root.copying && DataMove.file !== "" ? DataMove.file : " "
                wrapMode: Text.NoWrap
                elide: Text.ElideMiddle
                maximumLineCount: 1
            }
            DialogCallout {
                Layout.topMargin: Theme.gameEditor.rowSpacing
                kind: root.moved && root.leftAt !== "" ? "warning" : "safe"
                lead: root.stageIndex >= 3 ? qsTr("Done.")
                    : root.stageIndex === 2 ? qsTr("Copy checked.")
                    : qsTr("Nothing has changed yet.")
                text: root.stageIndex >= 3
                      ? (root.leftAt === "" ? qsTr("Restarting…")
                                            : qsTr("The old folder couldn’t go to the trash and is still at %1. Restarting…")
                                                  .arg(DataMove.shown(root.leftAt)))
                      : root.stageIndex === 2 ? qsTr("Switching can’t be cancelled.")
                      : DataMove.cancelling ? qsTr("Removing the partial copy.")
                      : qsTr("Cancel removes the partial copy.")
            }
        }
    }

    footer: [
        SettingsButton {
            text: qsTr("Cancel")
            enabled: root.progressing ? DataMove.cancellable : true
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
            visible: !root.progressing
            primary: true
            text: root.back ? qsTr("Move back and restart") : qsTr("Move and restart")
            enabled: root.ready && !root.isBlocked
            onClicked: root.begin()
        }
    ]
}
