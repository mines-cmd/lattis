pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Why a game that was started isn't playing yet: umu-launcher is downloading Proton and its runtime (first run only).
PlainLabel {
    required property var game

    visible: GameRunner.starting.includes(game.id ?? "")
    Layout.fillWidth: true
    wrapMode: Text.WordWrap
    color: Theme.palette.accent
    font.pixelSize: Theme.font.smallSize
    text: qsTr("Starting: umu is downloading Proton and its runtime (first run only, can take minutes)…")
}
