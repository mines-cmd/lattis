pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Why a game that was started isn't playing yet: something else has to close in its prefix, or umu-launcher is
// downloading Proton and its runtime (first run only).
PlainLabel {
    required property var game

    readonly property string waitingFor: GameRunner.waiting[game.id ?? ""] ?? ""

    visible: waitingFor !== "" || GameRunner.starting.includes(game.id ?? "")
    Layout.fillWidth: true
    wrapMode: Text.WordWrap
    color: Theme.palette.accent
    font.pixelSize: Theme.font.smallSize
    text: waitingFor !== "" ? qsTr("Starts once %1 closes").arg(waitingFor)
        : qsTr("Starting: umu is downloading Proton and its runtime (first run only, can take minutes)…")
}
