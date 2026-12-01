pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// "Run with": Steam or umu-launcher, for a Proton game in Add a game and on the Launch tab.
EditorField {
    id: root

    property string current: "steam"
    // Steam is there to run it with; without it umu-launcher is the only choice.
    property bool steamAvailable: true
    // Why umu-launcher can't be used; empty when it can.
    property string missing

    signal picked(string id)

    label: qsTr("Run with")
    help: qsTr("Steam runs the game as a Steam shortcut with Steam's Proton, and Steam counts the play time. "
               + "umu-launcher runs Proton in the same container without Steam, so Steam needn't be installed or "
               + "running. Without Steam you lose the overlay, Steam Input and controller layouts, recordings and "
               + "screenshots, and friends seeing what you play.")

    SegmentedToggle {
        Layout.alignment: Qt.AlignLeft
        accessibleName: qsTr("Run with")
        choices: [{ id: "steam", text: qsTr("Steam"), enabled: root.steamAvailable },
                  { id: "umu", text: qsTr("umu-launcher") }]
        current: root.current
        onPicked: id => root.picked(id)
    }
    EditorHint {
        open: !root.steamAvailable
        text: qsTr("Steam isn't installed, so umu-launcher is the only choice.")
    }
    EditorHint {
        open: root.current === "umu" && root.missing !== ""
        color: Theme.gameEditor.warningColor
        text: root.missing
    }
}
