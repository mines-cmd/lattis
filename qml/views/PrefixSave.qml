pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Item {
    id: root

    // The Save goes on: {moved} after a move, {copied: <folder>} after a copy, else empty.
    signal ready(var done)
    // The Save stops here, with the change still pending; `error` is for the editor's error line.
    signal abandoned(string error)
    signal message(string text)

    // {id, title, folder ("" = Steam's), kind, source, launchOptions, adding}
    property var plan: ({})
    property var question: ({})
    readonly property bool busy: ask.visible || progress.visible || result.visible
    // "move" or "copy" while the job is ours.
    property string job
    property bool waiting: false // for Steam to close
    property bool closedSteam: false
    property bool steamRunning: false
    property string steamGame // the one that keeps Steam from being closed
    property string closeError

    function begin(what) {
        plan = what
        job = ""
        waiting = false
        closedSteam = false
        closeError = ""
        question = what.adding ? ({ ask: "" })
                 : Library.prefixQuestion(what.id, what.folder, what.kind === "copy" || what.kind === "asis",
                                          what.launchOptions)
        if (question.ask === "") {
            proceed()
            return
        }
        if (question.ask === "move")
            Library.prefixMove.measure(question.from, question.to, !question.sameDrive)
        lookAtSteam()
        ask.open()
    }

    function close() {
        if (waiting)
            cancelQuestion()
        ask.close()
        result.close()
    }

    function lookAtSteam() {
        steamRunning = !plan.adding && Library.prefixNeedsSteam(plan.id) && GameRunner.steamRunning()
        steamGame = steamRunning ? GameRunner.steamGameRunning() : ""
    }

    // Everything but a move: the Wine prefix is copied or linked first.
    function proceed() {
        if (plan.kind === "copy") {
            run("copy", () => Library.copyPrefix(plan.source, plan.folder))
        } else if (plan.kind === "asis") {
            const error = Library.prepareWinePrefix(plan.source)
            if (error !== "")
                abandoned(error)
            else
                ready({})
        } else {
            ready({})
        }
    }

    function run(what, start) {
        job = what
        const error = start()
        if (error !== "")
            finished({ ok: false, cancelled: false, error: error, left: "" })
        else if (Library.prefixMove.running)
            progress.show()
    }

    function move() {
        closeError = ""
        lookAtSteam()
        if (!steamRunning) {
            startMove()
            return
        }
        waiting = true
        closeError = GameRunner.closeSteamForMove()
        if (closeError !== "")
            waiting = false
    }

    function startMove() {
        ask.close()
        run("move", () => Library.movePrefix(plan.id, plan.folder, plan.launchOptions))
    }

    function keep() {
        ask.close()
        proceed()
    }

    function keepForScreenshot() {
        if (ask.visible)
            keep()
    }

    // The question's Cancel, or the progress dialog's.
    function cancelForScreenshot() {
        if (progress.visible)
            Library.prefixMove.cancel()
        else
            cancelQuestion()
    }

    function cancelQuestion() {
        if (waiting) {
            waiting = false
            GameRunner.cancelCloseSteamForMove()
        }
        ask.close()
        abandoned("")
    }

    function restartSteam() {
        if (closedSteam) {
            closedSteam = false
            GameRunner.startSteamAgain()
        }
    }

    function finished(outcome) {
        const copying = job === "copy"
        job = ""
        progress.close()
        if (outcome.cancelled) {
            restartSteam()
            if (!copying)
                message(qsTr("Move of %1's prefix cancelled").arg(plan.title))
            abandoned("")
        } else if (!outcome.ok) {
            restartSteam()
            result.show(copying ? qsTr("The prefix wasn't copied") : qsTr("%1's prefix wasn't moved").arg(plan.title),
                        outcome.error,
                        copying ? qsTr("The original is untouched, and the setting didn't change.")
                                : qsTr("The prefix is still here, and the setting didn't change:"),
                        copying ? "" : GameRunner.shownPath(question.from), null)
            abandoned("")
        } else if (copying) {
            ready({ copied: plan.folder })
        } else if (outcome.left !== "") {
            result.show(qsTr("Prefix moved"), "",
                        qsTr("%1 uses the new folder. The old one couldn't go to the trash, so it's still here:").arg(plan.title),
                        GameRunner.shownPath(outcome.left), () => moved())
        } else {
            moved()
        }
    }

    // Steam starts again once the rest of the Save is written too.
    function moved() {
        ready({ moved: true })
        restartSteam()
    }

    Connections {
        target: Library.prefixMove
        enabled: root.job !== ""
        function onFinished(outcome) { root.finished(outcome) }
    }

    Connections {
        target: GameRunner
        enabled: root.waiting
        function onSteamClosedForMove() {
            root.waiting = false
            root.closedSteam = true
            root.startMove()
        }
        // Steam didn't close in time (the message says so): the buttons come back. When it did close,
        // steamClosedForMove() follows at once.
        function onClosingSteamChanged() {
            if (!GameRunner.closingSteam)
                Qt.callLater(() => {
                    if (root.waiting) {
                        root.waiting = false
                        root.lookAtSteam()
                    }
                })
        }
    }

    Timer {
        interval: 1000
        repeat: true
        running: ask.visible && !root.waiting
        onTriggered: root.lookAtSteam()
    }

    AppDialog {
        id: ask

        readonly property bool moving: root.question.ask === "move"
        // The old prefix is other games' too: it stays, and only the new folder is on offer.
        readonly property bool shared: root.question.ask === "shared"
        // It holds what isn't this game's, or launch options name a folder in it: it stays too.
        readonly property bool blocked: root.question.ask === "blocked"
        readonly property string noRoom: moving ? Library.prefixMove.noRoom : ""
        readonly property var managers: root.question.managers ?? []
        readonly property string movedTo: root.question.toSteam ? qsTr("Steam's folder") : ""

        carded: false
        scrim: false
        title: moving ? qsTr("Move %1's prefix?").arg(root.plan.title ?? "")
             : shared || blocked ? qsTr("Use another prefix?") : qsTr("Use the other prefix?")
        closePolicy: Popup.NoAutoClose
        guarded: true
        onCloseRequested: root.cancelQuestion()
        onOpened: (moveButton.visible && moveButton.enabled ? moveButton : keepButton).forceActiveFocus()

        GridLayout {
            Layout.fillWidth: true
            columns: 2
            columnSpacing: Theme.gameEditor.rowSpacing
            rowSpacing: Theme.layout.spacingSmall

            Label {
                Layout.alignment: Qt.AlignBaseline
                text: qsTr("From")
                color: Theme.gameEditor.labelColor
            }
            DialogPathHint {
                indented: false
                Layout.preferredWidth: 0
                Layout.alignment: Qt.AlignBaseline
                textFormat: Text.PlainText
                text: GameRunner.shownPath(root.question.from ?? "")
            }
            Label {
                Layout.alignment: Qt.AlignBaseline
                text: qsTr("To")
                color: Theme.gameEditor.labelColor
            }
            Label {
                visible: ask.movedTo !== ""
                Layout.alignment: Qt.AlignBaseline
                text: ask.movedTo
                color: Theme.gameEditor.headingColor
                font.pixelSize: Theme.gameEditor.hintFontSize
            }
            Item {
                visible: ask.movedTo !== ""
                implicitWidth: 1
                implicitHeight: 1
            }
            DialogPathHint {
                indented: false
                Layout.preferredWidth: 0
                Layout.alignment: Qt.AlignBaseline
                textFormat: Text.PlainText
                text: GameRunner.shownPath(root.question.to ?? "")
            }
        }

        Label {
            visible: !ask.moving
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            textFormat: Text.PlainText
            text: ask.blocked
                ? qsTr("%1, so it can't be moved. The old prefix stays where it is, and this game starts without its saves.")
                      .arg(root.question.why ?? "")
                : !ask.shared
                ? qsTr("The new folder already holds a prefix, so the old one can't be moved into it. The old one stays where it is, and the game sees only the new one's saves.")
                : (root.question.sharerCount === 1
                   ? qsTr("%1 uses the old prefix too, so it can't be moved. It stays where it is, and this game starts without its saves.")
                   : qsTr("%1 use the old prefix too, so it can't be moved. It stays where it is, and this game starts without its saves."))
                  .arg(root.question.sharers ?? "")
        }

        ChoiceList {
            visible: ask.moving
            choices: [
                { name: qsTr("Move it (recommended):"),
                  text: root.question.sameDrive ? qsTr("its saves and settings come along.")
                      : qsTr("its saves and settings come along. It's copied to the other drive (%1), checked, and the old folder goes to the trash.")
                            .arg(Library.prefixMove.size || qsTr("Adding up…")) },
                { name: qsTr("Use the new folder as it is:"),
                  text: qsTr("the old prefix stays where it is, and the game starts without its saves.") }
            ]
        }

        DialogHint {
            indented: false
            visible: ask.managers.length > 0
            textFormat: Text.PlainText
            text: (ask.managers.length === 1 ? qsTr("%1 uses this prefix and follows the game.")
                                             : qsTr("%1 use this prefix and follow the game."))
                      .arg(ask.managers.join(qsTr(" and ")))
        }

        DialogHint {
            indented: false
            visible: ask.moving && root.steamRunning && root.steamGame === ""
            color: Theme.gameEditor.pendingColor
            text: qsTr("Steam is running. A move needs it closed: Lattis closes it, moves the prefix, writes the change and starts Steam again.")
        }

        PlainLabel {
            visible: text !== ""
            Layout.fillWidth: true
            Layout.preferredWidth: 0
            wrapMode: Text.Wrap
            color: Theme.gameEditor.warningColor
            text: !ask.moving ? ""
                : root.closeError !== "" ? root.closeError
                : ask.noRoom !== "" ? ask.noRoom
                : root.steamRunning && root.steamGame !== ""
                  ? qsTr("Close Steam to move the prefix. %1 is running, so Lattis won't close it for you.").arg(root.steamGame)
                : ""
        }

        footer: [
            SettingsButton {
                text: qsTr("Cancel")
                onClicked: root.cancelQuestion()
            },
            SettingsButton {
                id: keepButton
                text: qsTr("Use the new folder as it is")
                primary: !ask.moving
                enabled: !root.waiting
                onClicked: root.keep()
            },
            SettingsButton {
                id: moveButton
                visible: ask.moving
                text: root.waiting ? qsTr("Closing Steam")
                    : root.steamRunning && root.steamGame === "" ? qsTr("Close Steam and move") : qsTr("Move it")
                primary: true
                enabled: !root.waiting && ask.noRoom === "" && !(root.steamRunning && root.steamGame !== "")
                onClicked: root.move()
            }
        ]
    }

    AppDialog {
        id: progress

        // Kept while the dialog fades out, after the job is over.
        property bool copying: false
        property string status
        property string file
        property real done: 0
        property bool cancelling: false
        property bool cancellable: true

        function show() {
            copying = Library.prefixMove.copyOnly
            read()
            open()
        }
        function read() {
            if (!Library.prefixMove.running)
                return
            status = Library.prefixMove.status
            file = Library.prefixMove.file
            done = Library.prefixMove.progress
            cancelling = Library.prefixMove.cancelling
            cancellable = Library.prefixMove.cancellable
        }

        carded: false
        scrim: false
        title: copying ? qsTr("Copying the prefix") : qsTr("Moving %1's prefix").arg(root.plan.title ?? "")
        closePolicy: Popup.NoAutoClose
        guarded: true
        onCloseRequested: Library.prefixMove.cancel()
        onOpened: cancelButton.forceActiveFocus()

        Connections {
            target: Library.prefixMove
            enabled: progress.visible
            function onChanged() { progress.read() }
        }

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            text: progress.status
        }
        InstallProgress {
            Layout.fillWidth: true
            progress: progress.done
        }
        DialogHint {
            indented: false
            visible: !progress.copying && progress.file !== ""
            Layout.preferredWidth: 0
            wrapMode: Text.NoWrap
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: progress.file
        }
        DialogHint {
            indented: false
            text: progress.copying ? qsTr("The original isn't touched.")
                                   : qsTr("The old prefix stays as it is until the copy is checked.")
        }

        footer: [
            SettingsButton {
                id: cancelButton
                text: progress.cancelling ? qsTr("Cancelling") : qsTr("Cancel")
                enabled: progress.cancellable
                onClicked: Library.prefixMove.cancel()
            }
        ]
    }

    AppDialog {
        id: result

        property string reason
        property string note
        property string path
        property var then: null

        function show(heading, why, explained, folder, after) {
            title = heading
            reason = why
            note = explained
            path = folder
            then = after
            open()
        }

        carded: false
        scrim: false
        onOpened: closeButton.forceActiveFocus()
        onClosed: {
            const after = then
            then = null
            if (after)
                after()
        }

        PlainLabel {
            visible: result.reason !== ""
            Layout.fillWidth: true
            Layout.preferredWidth: 0
            wrapMode: Text.Wrap
            color: Theme.gameEditor.warningColor
            text: result.reason
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            textFormat: Text.PlainText
            color: Theme.gameEditor.labelColor
            text: result.note
        }
        DialogPathHint {
            indented: false
            visible: result.path !== ""
            textFormat: Text.PlainText
            text: result.path
        }

        footer: [
            SettingsButton {
                id: closeButton
                text: qsTr("Close")
                primary: true
                onClicked: result.close()
            }
        ]
    }
}
