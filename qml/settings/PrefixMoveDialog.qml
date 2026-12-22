pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    signal message(string text)
    signal failed(string title, string error)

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
    readonly property bool noRoom: free >= 0 && needed > free
    readonly property string warning: closeError !== "" ? closeError
        : steamRunning && steamGame !== ""
          ? qsTr("Close Steam to move the prefixes. %1 is running, so Lattis won't close it for you.").arg(steamGame)
          : ""
    readonly property string roomText: free < 0 ? ""
        : noRoom ? qsTr("Needs %1, %2 free").arg(bytesText(needed)).arg(freeText(free))
        : qsTr("%1 free").arg(freeText(free))

    property var outcome: ({ cancelled: false, moved: [], skipped: [], left: [] })
    readonly property bool stopping: screen === "moving" && progress.cancelling
    // The bar's pieces once it ends, in the order the games ran.
    readonly property var outcomeStates: {
        const skipped = outcome.skipped.map(row => row.id)
        return progress.items.map(item => skipped.includes(item.id) ? "skipped" : "moved")
    }
    // Where the dialog's top stays from the move on, so the title and bar don't shift as the rest changes.
    // -1 = centered, as the list is.
    property real heldTop: -1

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
        return c.fromSteam ? qsTr("Steam's folder") : c.from
    }

    function sizeOf(id) {
        if (byId[id]?.state !== "move")
            return ""
        const bytes = sizes[id]
        return bytes === undefined ? "…" : bytes < 0 ? "" : bytesText(bytes)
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
        const running = ticked.some(id => byId[id]?.needsSteam ?? true) && GameRunner.steamRunning()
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
        const error = Library.movePrefixes(ticked)
        if (error !== "") {
            closeError = error
            restartSteam()
            return
        }
        progress.start()
        swap("moving")
    }

    function restartSteam() {
        if (closedSteam) {
            closedSteam = false
            GameRunner.startSteamAgain()
        }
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
        if (to === "list")
            heldTop = -1
        else if (heldTop < 0)
            heldTop = y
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
        else if (what === "expand")
            result.toggle(value)
    }

    carded: false
    size: "medium"
    y: Math.round(heldTop < 0 ? (parent.height - height) / 2
                  : Math.max(0, Math.min(heldTop, parent.height - height - Theme.gameEditor.padding)))
    title: screen === "list" ? qsTr("Move prefixes")
         : stopping ? qsTr("Stopping…")
         : screen === "moving" ? qsTr("Moving prefixes")
         : outcome.cancelled ? qsTr("Moving stopped")
         : outcome.skipped.length === 0
           ? (outcome.moved.length === 1 ? qsTr("1 prefix moved")
                                         : qsTr("%1 prefixes moved").arg(outcome.moved.length))
         : outcome.moved.length === 0 ? qsTr("No prefixes moved")
         : qsTr("%1 of %2 prefixes moved").arg(outcome.moved.length)
               .arg(outcome.moved.length + outcome.skipped.length)
    subheader: stopping ? takingBack : screen === "result" && outcome.cancelled ? null : destination
    sectionSpacing: Theme.gameEditor.prefixResultSpacing
    closable: screen !== "moving"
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
        function onFinished(result) { root.finished(result) }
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
        function onMessage(text, title) {
            if (title !== "")
                root.failed(title, text)
            else
                root.message(text)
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

    component Warning: PlainLabel {
        Layout.fillWidth: true
        Layout.preferredWidth: 0
        wrapMode: Text.Wrap
        color: Theme.gameEditor.warningColor
    }

    Component {
        id: destination

        RowLayout {
            spacing: 0

            Label {
                // The space is part of the label: a layout gap would not match the font's.
                text: qsTr("to") + " "
                Layout.alignment: Qt.AlignBaseline
                color: Theme.gameEditor.hintColor
            }
            DialogPathHint {
                indented: false
                Layout.preferredWidth: 0
                Layout.alignment: Qt.AlignBaseline
                wrapMode: Text.NoWrap
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                color: Theme.gameEditor.headingColor
                text: root.folder
            }
        }
    }

    Component {
        id: takingBack

        Label {
            textFormat: Text.PlainText
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.hintColor
            text: progress.stoppingText
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: 0

        // Outside the screens, so it stays put while the list under it turns into the next one.
        Unfold {
            Layout.fillWidth: true
            open: root.screen !== "result" || (!root.outcome.cancelled && root.outcome.skipped.length > 0)
            openDuration: root.opened ? Motion.duration(Theme.motion.normal) : 0
            bottomPadding: Theme.gameEditor.prefixResultSpacing

            PrefixMoveTally {
                readonly property bool done: root.screen === "result" && !root.outcome.cancelled

                Layout.fillWidth: true
                selecting: root.screen === "list"
                animated: root.opened && selecting
                gameStates: selecting ? root.ticked.map(() => root.noRoom ? "short" : "ticked")
                      : done ? root.outcomeStates : progress.gameStates
                fraction: progress.fraction
                stopping: root.stopping
                at: selecting || done || root.stopping ? 0 : progress.at
                size: root.measuringChosen || root.chosenMoves.length === 0
                      ? "" : root.bytesText(root.sum(root.chosenMoves))
                note: root.measuringChosen ? qsTr("Measuring…")
                    : root.needed > 0 ? qsTr("%1 to another drive").arg(root.bytesText(root.needed)) : ""
                bytes: selecting ? root.roomText : done ? "" : progress.bytes
                warns: selecting && root.noRoom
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

                CheckList {
                    id: list
                    Layout.fillWidth: true
                    enabled: !root.waiting
                    withSelectAll: true
                    noun: qsTr("%n game(s)", "", root.candidates.length)
                    // Shorter in a low window, so the footer stays inside it: the rest of the dialog is about 10 rows high.
                    maxListHeight: Math.min(Theme.gameEditor.prefixMoveListHeight,
                                            Math.max(3, root.parent.height / rowHeight - 10) * rowHeight)
                    model: root.candidates.map(c => ({ id: c.id, title: c.title, enabled: c.state !== "blocked" }))
                    infoOf: id => root.infoOf(id)
                    detailOf: id => root.sizeOf(id)
                    infoFontSize: Theme.controls.descriptionFontSize
                    ticked: root.ticked
                    hint: {
                        const own = qsTr("Each goes into its own folder, named after the game.")
                        return root.candidates.some(c => c.state !== "blocked" && !root.tickedAtFirst(c))
                            ? own + "\n" + qsTr("Folders Lattis didn't make start unticked: another launcher, such as "
                                                + "Lutris, may still use them, and moving one breaks its entry there.")
                            : own
                    }
                    onToggled: id => root.setTicked([id], !root.ticked.includes(id))
                    onToggledMany: (ids, on) => root.setTicked(ids, on)
                    spacing: Theme.gameEditor.labelSpacing
                    rowHeight: Theme.gameEditor.prefixResultRowHeight
                    rowRadius: Theme.gameEditor.prefixResultRowRadius
                    rowHover: Theme.gameEditor.prefixResultRowHover
                    boxColor: "transparent"
                    boxBorderColor: Theme.gameEditor.prefixResultBoxBorder
                    boxBorderWidth: Theme.gameEditor.borderWidth
                    boxRadius: Theme.gameEditor.prefixResultBoxRadius
                    boxPadding: Theme.layout.spacingSmall
                    selectAllColor: Theme.gameEditor.hintColor
                    separatorInset: Theme.gameEditor.labelSpacing
                    separatorMargin: 2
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

                PrefixMoveProgress {
                    id: progress
                    Layout.fillWidth: true
                    live: root.screen === "moving"
                    sizeText: bytes => root.bytesText(bytes)
                }
            }

            ScreenSwap {
                id: resultScreen
                anchors.fill: undefined
                width: parent.width
                shown: root.screen === "result"

                PrefixMoveResult {
                    id: result
                    Layout.fillWidth: true
                    outcome: root.outcome
                    onMessage: text => root.message(text)
                    onFailed: (title, error) => root.failed(title, error)
                }
            }
        }
    }

    footerStart: [
        SettingsButton {
            visible: root.screen === "result"
                     && (root.outcome.skipped.length > 0 || root.outcome.left.length > 0)
            iconPath: Icons.copy
            iconSize: Theme.gameEditor.prefixResultIconSize
            text: qsTr("Copy details")
            onClicked: {
                clipboard.text = result.details(root.title + (root.outcome.cancelled ? ""
                                                    : " " + qsTr("to") + " " + root.folder))
                clipboard.selectAll()
                clipboard.copy()
            }

            TextEdit { id: clipboard; visible: false }
        },
        RowLayout {
            visible: root.screen === "list" && root.steamRunning && root.steamGame === ""
            spacing: Theme.gameEditor.labelSpacing

            Icon {
                path: Icons.alertLine
                size: Theme.gameEditor.prefixResultWarningIconSize
                color: Theme.gameEditor.hintColor
            }
            DialogHint {
                indented: false
                Layout.fillWidth: false
                wrapMode: Text.NoWrap
                text: qsTr("Steam is running. Lattis restarts it after.")
            }
        },
        DialogHint {
            visible: root.screen === "moving" && !root.stopping
            indented: false
            Layout.fillWidth: false
            wrapMode: Text.NoWrap
            text: qsTr("A game keeps its prefix until the copy is checked.")
        }
    ]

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
            enabled: !root.waiting && root.ticked.length > 0 && !root.noRoom
                     && !(root.steamRunning && root.steamGame !== "")
                     && !root.copies.some(c => root.sizes[c.id] === undefined)
            onClicked: root.move()
        },
        SettingsButton {
            id: stopButton
            visible: root.screen === "moving"
            text: qsTr("Cancel")
            enabled: progress.cancellable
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
