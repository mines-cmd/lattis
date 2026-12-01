pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    signal message(string text)

    // Closing Steam or moving: whatever holds the dialog must live until it ends.
    readonly property bool busy: waiting || screen === "moving"

    property string screen: "list" // then "moving", then "result"
    property string folder // the default one, as shown
    property var candidates: []
    property var choices: ({}) // the ticks the user changed, by id
    property var measured: ({}) // the ids moveSize() was asked about
    property double free: -1

    property bool waiting: false // for Steam to close
    property bool closedSteam: false
    property bool steamRunning: false
    property string steamGame // the one that keeps Steam from being closed
    property string closeError

    readonly property var sizes: Library.prefixBatch.sizes
    readonly property var byId: {
        const map = {}
        for (const c of candidates)
            map[c.id] = c
        return map
    }
    readonly property var chosen: candidates.filter(c => c.state !== "blocked" && (choices[c.id] ?? tickedAtFirst(c)))
    readonly property var ticked: chosen.map(c => c.id)
    readonly property var chosenMoves: chosen.filter(c => c.state === "move")
    readonly property var copies: chosenMoves.filter(c => c.otherDrive)
    readonly property bool measuringChosen: chosenMoves.some(c => sizes[c.id] === undefined)
    readonly property double needed: sum(copies)
    readonly property string noRoom: free >= 0 && needed > free
        ? qsTr("Not enough room on that drive: %1 needed, %2 free. Untick some games or free up %3.")
              .arg(bytesText(needed)).arg(freeText(free)).arg(bytesText(needed - free))
        : ""
    readonly property string warning: closeError !== "" ? closeError
        : noRoom !== "" ? noRoom
        : steamRunning && steamGame !== ""
          ? qsTr("Close Steam to move the prefixes. %1 is running, so Lattis won't close it for you.").arg(steamGame)
          : ""
    readonly property string summary: {
        if (measuringChosen)
            return qsTr("Measuring the prefixes…")
        if (chosenMoves.length === 0)
            return ""
        const total = bytesText(sum(chosenMoves))
        if (copies.length === 0)
            return qsTr("%1, all on this drive: each prefix is renamed, nothing is copied.").arg(total)
        const room = free < 0 ? "" : " " + qsTr("(%1 free)").arg(freeText(free))
        if (copies.length === chosenMoves.length)
            return qsTr("%1, copied to another drive%2. Each is checked before its old folder goes to the trash.")
                .arg(total).arg(room)
        return qsTr("%1: %2 renamed on this drive, %3 copied to another%4.")
            .arg(total).arg(bytesText(sum(chosenMoves) - needed)).arg(bytesText(needed)).arg(room)
    }

    // The batch in the order it runs, and what it is doing; kept while the screen fades out.
    property var order: []
    property int at
    property int count
    property string current
    property bool sized: false
    property double doneBytes
    property double totalBytes
    property double batchProgress
    property bool cancelling: false
    property bool cancellable: true
    readonly property bool copying: order[at - 1]?.otherDrive ?? false
    property string status
    property string file
    property real fileProgress

    property var outcome: ({ cancelled: false, moved: [], skipped: [], left: [] })

    function tickedAtFirst(c) {
        return c.state === "assign" || c.fromSteam || c.madeHere
    }

    function sum(rows) {
        return rows.reduce((total, c) => total + Math.max(0, sizes[c.id] ?? 0), 0)
    }

    // The number and its unit stay on one line.
    function bytesText(bytes, precision = 1) {
        return Library.sizeText(bytes, precision).replace(" ", "\u00a0")
    }

    function freeText(bytes) {
        return bytesText(bytes, bytes >= 100 * 1024 * 1024 * 1024 ? 0 : 1)
    }

    function infoOf(id) {
        const c = byId[id]
        if (c === undefined)
            return ""
        if (c.state === "blocked")
            return c.why
        if (c.state === "assign")
            return qsTr("No prefix yet")
        const where = c.fromSteam ? qsTr("Steam's folder") : c.from
        const bytes = sizes[id]
        return bytes === undefined ? where + " · …" : bytes < 0 ? where : where + " · " + bytesText(bytes)
    }

    function names(rows) {
        const titles = rows.map(r => r.title)
        return titles.length < 2 ? titles.join("")
            : qsTr("%1 and %2").arg(titles.slice(0, -1).join(", ")).arg(titles[titles.length - 1])
    }

    function ask() {
        choices = {}
        measured = {}
        candidates = []
        waiting = false
        closedSteam = false
        closeError = ""
        folder = GameRunner.shownPath(Library.prefixFolderState(Library.steam.prefixFolder).path)
        list.clearSearch()
        swap("list")
        lookAtSteam()
        reload()
        open()
    }

    function reload() {
        const next = Library.prefixMoveCandidates()
        free = Library.prefixFolderFree()
        // The rows are made anew only when something changed, so the list stays where it was scrolled.
        if (JSON.stringify(next) !== JSON.stringify(candidates))
            candidates = next
        const movable = next.filter(c => c.state !== "blocked").map(c => c.id)
        if (movable.some(id => !measured[id])) {
            const asked = {}
            for (const id of movable)
                asked[id] = true
            measured = asked
            Library.moveSize(movable)
        }
    }

    function lookAtSteam() {
        const running = GameRunner.steamRunning()
        const game = running ? GameRunner.steamGameRunning() : ""
        const changed = running !== steamRunning || game !== steamGame
        steamRunning = running
        steamGame = game
        return changed
    }

    function setTicked(ids, on) {
        const next = Object.assign({}, choices)
        for (const id of ids)
            next[id] = on
        choices = next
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
        const rows = chosen
        order = rows.filter(c => c.state !== "assign").concat(rows.filter(c => c.state === "assign"))
        at = 0
        status = ""
        file = ""
        fileProgress = 0
        const error = Library.movePrefixes(ticked)
        if (error !== "") {
            closeError = error
            restartSteam()
            return
        }
        readBatch()
        swap("moving")
    }

    function restartSteam() {
        if (closedSteam) {
            closedSteam = false
            GameRunner.startSteamAgain()
        }
    }

    function readBatch() {
        const batch = Library.prefixBatch
        if (!batch.running)
            return
        if (batch.index !== at) {
            at = batch.index
            status = ""
            file = ""
            fileProgress = 0
        }
        count = batch.count
        current = batch.current
        doneBytes = batch.doneBytes
        totalBytes = batch.totalBytes
        batchProgress = batch.progress
        cancelling = batch.cancelling
        cancellable = batch.cancellable
        sized = order.every(c => batch.sizes[c.id] >= 0)
    }

    function readJob() {
        const job = Library.prefixMove
        if (!job.running)
            return
        status = job.status
        file = job.file
        fileProgress = job.progress
    }

    function finished(result) {
        restartSteam()
        const nothingToTell = result.skipped.length === 0 && result.left.length === 0
        if (result.cancelled && result.moved.length === 0 && nothingToTell) {
            close()
            message(qsTr("Move cancelled. No prefixes were moved."))
        } else if (!result.cancelled && nothingToTell) {
            close()
            message(result.moved.length === 1 ? qsTr("1 prefix moved to %1").arg(folder)
                    : qsTr("%1 prefixes moved to %2").arg(result.moved.length).arg(folder))
        } else {
            outcome = result
            swap("result")
        }
    }

    function swap(to) {
        movingScreen.side = to === "result" ? -1 : 1
        screens.sliding = opened
        screen = to
        settle.restart()
        if (opened)
            Qt.callLater(focusFooter)
    }

    function focusFooter() {
        const button = screen === "moving" ? stopButton : screen === "result" ? closeButton
                     : moveButton.enabled ? moveButton : cancelButton
        button.forceActiveFocus()
    }

    function screenshotStep(step) {
        const [what, value] = step.split("=")
        if (what === "tick")
            setTicked([value], !ticked.includes(value))
        else if (what === "search")
            list.focusSearch(value)
        else if (what === "move")
            move()
        else if (what === "cancel" && screen === "moving")
            Library.prefixBatch.cancel()
    }

    carded: false
    size: "medium"
    title: screen === "list" ? qsTr("Move prefixes to the default folder")
         : screen === "moving" ? qsTr("Moving prefixes")
         : outcome.cancelled ? qsTr("Moving stopped")
         : outcome.skipped.length === 0
           ? (outcome.moved.length === 1 ? qsTr("1 prefix moved")
                                         : qsTr("%1 prefixes moved").arg(outcome.moved.length))
         : outcome.moved.length === 0 ? qsTr("No prefixes moved")
         : qsTr("%1 of %2 prefixes moved").arg(outcome.moved.length)
               .arg(outcome.moved.length + outcome.skipped.length)
    closable: screen === "list"
    closePolicy: screen === "moving" ? Popup.NoAutoClose : Popup.CloseOnEscape
    onOpened: focusFooter()
    onClosed: {
        if (waiting) {
            waiting = false
            GameRunner.cancelCloseSteamForMove()
        }
    }

    Connections {
        target: Library.prefixBatch
        enabled: root.screen === "moving"
        function onChanged() { root.readBatch() }
        function onFinished(result) { root.finished(result) }
    }

    Connections {
        target: Library.prefixMove
        enabled: root.screen === "moving"
        function onChanged() { root.readJob() }
    }

    Connections {
        target: GameRunner
        enabled: root.visible && root.screen === "list"
        function onRunningChanged() { root.reload() }
    }

    Connections {
        target: GameRunner
        enabled: root.waiting
        function onSteamClosedForMove() {
            root.waiting = false
            root.closedSteam = true
            root.startMove()
        }
        function onMessage(text) { root.message(text) }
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

    // Steam starting, stopping or running a game isn't signalled.
    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.screen === "list" && !root.waiting
        onTriggered: {
            if (root.lookAtSteam())
                root.reload()
            else
                root.free = Library.prefixFolderFree()
        }
    }

    component Line: Label {
        Layout.fillWidth: true
        Layout.preferredWidth: 0
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        color: Theme.gameEditor.labelColor
    }

    component Warning: PlainLabel {
        Layout.fillWidth: true
        Layout.preferredWidth: 0
        wrapMode: Text.Wrap
        color: Theme.gameEditor.warningColor
    }

    // A game the result lists: its title, what happened, and the folder that is still there.
    component ResultRow: ColumnLayout {
        id: row
        required property var modelData

        Layout.fillWidth: true
        spacing: 0

        PlainLabel {
            Layout.fillWidth: true
            text: row.modelData.title
            elide: Text.ElideRight
            color: Theme.gameEditor.headingColor
            font.weight: Theme.font.strongWeight
        }
        Warning {
            visible: text !== ""
            text: row.modelData.why ?? ""
        }
        DialogPathHint {
            indented: false
            visible: text !== ""
            Layout.preferredWidth: 0
            textFormat: Text.PlainText
            text: row.modelData.path ?? row.modelData.from
        }
    }

    Item {
        id: screens

        readonly property Item shownScreen: root.screen === "list" ? listScreen
                                          : root.screen === "moving" ? movingScreen : resultScreen
        property bool sliding: false

        Layout.fillWidth: true
        clip: sliding

        // A screen that isn't visible yet has no height; the old one is kept until it has.
        Binding on implicitHeight {
            when: screens.shownScreen.implicitHeight > 0
            value: screens.shownScreen.implicitHeight
            restoreMode: Binding.RestoreNone
        }
        Behavior on implicitHeight { enabled: screens.sliding && Motion.on; MotionNumber {} }

        Timer {
            id: settle
            interval: Motion.duration(Theme.motion.normal) + 50
            onTriggered: screens.sliding = false
        }

        ScreenSwap {
            id: listScreen
            anchors.fill: undefined
            width: parent.width
            shown: root.screen === "list"
            side: -1
            spacing: Theme.gameEditor.rowSpacing

            Line {
                text: qsTr("Each ticked game's prefix goes into its own folder, named after the game, in:")
            }
            DialogPathHint {
                indented: false
                Layout.preferredWidth: 0
                textFormat: Text.PlainText
                text: root.folder
            }
            CheckList {
                id: list
                Layout.fillWidth: true
                enabled: !root.waiting
                withSelectAll: true
                noun: qsTr("%n game(s)", "", root.candidates.length)
                // Shorter in a low window, so the footer stays inside it: the rest of the dialog is about 13 rows high.
                maxListHeight: Math.min(Theme.gameEditor.prefixMoveListHeight,
                                        Math.max(3, root.parent.height / Theme.collections.checklistRowHeight - 13)
                                            * Theme.collections.checklistRowHeight)
                model: root.candidates.map(c => ({ id: c.id, title: c.title, enabled: c.state !== "blocked" }))
                infoOf: id => root.infoOf(id)
                infoFontSize: Theme.controls.descriptionFontSize
                ticked: root.ticked
                hint: root.candidates.some(c => c.state !== "blocked" && !root.tickedAtFirst(c))
                      ? qsTr("Folders Lattis didn't make start unticked: another launcher, such as Lutris, "
                             + "may still use them, and moving one breaks its entry there.")
                      : ""
                onToggled: id => root.setTicked([id], !root.ticked.includes(id))
                onToggledMany: (ids, on) => root.setTicked(ids, on)
            }
            Line {
                visible: text !== "" && root.warning === ""
                text: root.summary
            }
            DialogHint {
                indented: false
                visible: root.steamRunning && root.steamGame === "" && root.warning === ""
                Layout.preferredWidth: 0
                color: Theme.gameEditor.pendingColor
                text: qsTr("Steam is running. Moving needs it closed: Lattis closes it, moves the prefixes, "
                           + "writes the changes and starts Steam again.")
            }
            Warning {
                visible: text !== ""
                text: root.warning
            }
        }

        ScreenSwap {
            id: movingScreen
            anchors.fill: undefined
            width: parent.width
            shown: root.screen === "moving"
            spacing: Theme.gameEditor.rowSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.gameEditor.rowSpacing

                Label {
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.alignment: Qt.AlignBaseline
                    textFormat: Text.PlainText
                    elide: Text.ElideRight
                    color: Theme.gameEditor.labelColor
                    text: qsTr("%1 of %2 · %3").arg(root.at).arg(root.count).arg(root.current)
                }
                Label {
                    visible: root.sized && root.totalBytes > 0
                    Layout.alignment: Qt.AlignBaseline
                    color: Theme.gameEditor.hintColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                    text: qsTr("%1 of %2").arg(root.bytesText(root.doneBytes)).arg(root.bytesText(root.totalBytes))
                }
            }
            InstallProgress {
                Layout.fillWidth: true
                implicitHeight: Theme.gameEditor.prefixMoveBarHeight
                fillColor: Theme.gameEditor.prefixMoveBarFill
                progress: root.batchProgress
            }
            Line {
                visible: root.copying
                text: root.status
            }
            InstallProgress {
                visible: root.copying
                Layout.fillWidth: true
                progress: root.fileProgress
            }
            DialogHint {
                indented: false
                visible: root.copying && root.file !== ""
                Layout.preferredWidth: 0
                wrapMode: Text.NoWrap
                elide: Text.ElideRight
                textFormat: Text.PlainText
                text: root.file
            }
            DialogHint {
                indented: false
                Layout.preferredWidth: 0
                text: qsTr("Each prefix stays as it is until its copy is checked. If you cancel, the ones "
                           + "already moved stay moved.")
            }
        }

        ScreenSwap {
            id: resultScreen
            anchors.fill: undefined
            width: parent.width
            shown: root.screen === "result"
            spacing: Theme.gameEditor.rowSpacing

            Line {
                readonly property var moved: root.outcome.moved
                visible: root.outcome.cancelled
                text: moved.length === 0 ? qsTr("No prefixes were moved before you cancelled.")
                    : moved.length === 1
                      ? qsTr("1 prefix was moved before you cancelled: %1. The others are still where they were.")
                            .arg(root.names(moved))
                      : qsTr("%1 prefixes were moved before you cancelled: %2. The others are still where they were.")
                            .arg(moved.length).arg(root.names(moved))
            }

            Flickable {
                id: results
                visible: root.outcome.skipped.length > 0 || root.outcome.left.length > 0
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(contentHeight, Theme.gameEditor.prefixMoveListHeight)
                contentHeight: resultColumn.implicitHeight
                clip: interactive
                interactive: contentHeight > height
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: SettingsScrollBar { id: resultsBar; trackless: true }

                ColumnLayout {
                    id: resultColumn
                    width: results.width - (resultsBar.shown ? resultsBar.reserve : 0)
                    spacing: Theme.gameEditor.rowSpacing

                    Line {
                        visible: root.outcome.skipped.length > 0
                        text: root.outcome.skipped.length === 1
                            ? qsTr("This one wasn't moved. Its prefix is still where it was, and its setting didn't change:")
                            : qsTr("These weren't moved. Their prefixes are still where they were, and their settings didn't change:")
                    }
                    ColumnLayout {
                        visible: root.outcome.skipped.length > 0
                        Layout.fillWidth: true
                        spacing: Theme.layout.spacing
                        Repeater {
                            model: root.outcome.skipped
                            ResultRow {}
                        }
                    }
                    Line {
                        visible: root.outcome.left.length > 0
                        text: qsTr("The games use their new folders. These old ones couldn't go to the trash, so they're still here:")
                    }
                    ColumnLayout {
                        visible: root.outcome.left.length > 0
                        Layout.fillWidth: true
                        spacing: Theme.layout.spacing
                        Repeater {
                            model: root.outcome.left
                            ResultRow {}
                        }
                    }
                }
            }
        }
    }

    footer: [
        SettingsButton {
            id: cancelButton
            visible: root.screen === "list"
            text: qsTr("Cancel")
            onClicked: root.close()
        },
        SettingsButton {
            id: moveButton
            visible: root.screen === "list"
            primary: true
            text: root.waiting ? qsTr("Closing Steam")
                : root.steamRunning && root.steamGame === "" ? qsTr("Close Steam and move")
                : root.ticked.length === 0 ? qsTr("Move prefixes")
                : root.ticked.length === 1 ? qsTr("Move 1 prefix")
                : qsTr("Move %1 prefixes").arg(root.ticked.length)
            enabled: !root.waiting && root.ticked.length > 0 && root.noRoom === ""
                     && !(root.steamRunning && root.steamGame !== "")
                     && !root.copies.some(c => root.sizes[c.id] === undefined)
            onClicked: root.move()
        },
        SettingsButton {
            id: stopButton
            visible: root.screen === "moving"
            text: root.cancelling ? qsTr("Cancelling") : qsTr("Cancel")
            enabled: root.cancellable
            onClicked: Library.prefixBatch.cancel()
        },
        SettingsButton {
            id: closeButton
            visible: root.screen === "result"
            primary: true
            text: qsTr("Close")
            onClicked: root.close()
        }
    ]
}
