pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    // Where the library is missing from, as shown.
    property string target
    // "idle", "checking", "still" (checked: not there) or "found". A screenshot can start in any of them.
    property string phase: "idle"
    // A screenshot's phase: nothing is checked and Lattis doesn't open the library.
    property bool staged: false

    signal quitRequested()
    signal continued()

    function ask(shownTarget, stagedPhase) {
        target = shownTarget
        staged = (stagedPhase ?? "") !== ""
        phase = staged ? stagedPhase : "idle"
        open()
    }

    function check() {
        phase = "checking"
        answered = false
        connected = false
        minimum.restart()
        DataMove.checkLibrary()
    }

    // The spinner shows for a while even when the answer is quick.
    property bool answered: false
    property bool connected: false
    function settle() {
        if (!answered || minimum.running)
            return
        phase = connected ? "found" : "still"
        if (connected)
            reopening.restart()
    }

    Connections {
        target: DataMove
        function onLibraryChecked(isConnected) {
            root.connected = isConnected
            root.answered = true
            root.settle()
        }
    }
    Timer { id: minimum; interval: Motion.duration(Theme.gameEditor.checkMinDuration); onTriggered: root.settle() }
    Timer { id: reopening; interval: Motion.duration(Theme.gameEditor.checkMinDuration); onTriggered: if (!root.staged) DataMove.reopen() }

    readonly property bool working: phase === "checking" || phase === "found"

    carded: false
    title: qsTr("Your library isn’t connected")
    // Only the buttons answer it: nothing behind it is the library. Escape is Quit.
    closePolicy: Popup.NoAutoClose
    onOpened: checkButton.forceActiveFocus()
    onPhaseChanged: swapContent()

    Shortcut {
        sequence: "Escape"
        enabled: root.opened && root.phase !== "found"
        onActivated: root.quitRequested()
    }

    AnimatedHeight {
        Layout.fillWidth: true

        ColumnLayout {
            Layout.fillWidth: true
            spacing: 0

            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                color: Theme.gameEditor.leadColor
                text: qsTr("Your library is on a drive that isn’t connected.")
            }
            PathField {
                Layout.fillWidth: true
                Layout.topMargin: Theme.gameEditor.rowSpacing - 2
                path: root.target
                keepTail: true
                copyable: false
                iconPath: Icons.hardDrive2Line
                fontSize: Theme.gameEditor.pathFontSize
            }
            DialogCallout {
                Layout.topMargin: Theme.gameEditor.rowSpacing
                kind: root.phase === "still" ? "warning" : "safe"
                lead: root.phase === "still" ? qsTr("Still not connected.")
                    : root.phase === "found" ? qsTr("Found it.")
                    : qsTr("Nothing has been changed.")
                text: root.phase === "found" ? qsTr("Opening your library…") : ""
            }
            DialogHint {
                indented: false
                Layout.topMargin: Theme.gameEditor.rowSpacing
                text: qsTr("An empty library is deleted when Lattis closes.")
            }
        }
    }

    footerStart: [
        SettingsButton {
            ghost: true
            text: qsTr("Use an empty library")
            enabled: !root.working
            onClicked: {
                root.close()
                root.continued()
            }
        }
    ]
    footer: [
        SettingsButton {
            text: qsTr("Quit")
            enabled: root.phase !== "found"
            onClicked: root.quitRequested()
        },
        SettingsButton {
            id: checkButton
            primary: true
            text: root.phase === "checking" ? qsTr("Checking…") : qsTr("Check again")
            busy: root.phase === "checking"
            enabled: !root.working
            onClicked: root.check()
        }
    ]
}
