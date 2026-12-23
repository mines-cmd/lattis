pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
SettingsMenu {
    id: root

    property string card
    property string shelf
    property bool canLeft: false
    property bool canRight: false
    property bool canUp: false
    property bool canDown: false
    property bool canBelow: false
    property bool canAbove: false

    signal shelfRequested(string mode)
    signal hideRequested()
    signal leftRequested()
    signal rightRequested()
    signal upRequested()
    signal downRequested()
    signal belowRequested()
    signal aboveRequested()
    signal customizeRequested()

    atPointer: true
    checkColumn: card === "continue_playing"

    SettingsMenuItem {
        want: root.card === "continue_playing"
        text: qsTr("Continue playing")
        checkable: true
        checked: root.shelf !== "recently_added"
        onTriggered: root.shelfRequested("continue_playing")
    }
    SettingsMenuItem {
        want: root.card === "continue_playing"
        text: qsTr("Recently added")
        checkable: true
        checked: root.shelf === "recently_added"
        onTriggered: root.shelfRequested("recently_added")
    }
    SettingsMenuSeparator { visible: root.card === "continue_playing" }
    SettingsMenuItem { text: qsTr("Hide card"); onTriggered: root.hideRequested() }
    SettingsMenuItem { want: root.canLeft; text: qsTr("Move to left column"); onTriggered: root.leftRequested() }
    SettingsMenuItem { want: root.canRight; text: qsTr("Move to right column"); onTriggered: root.rightRequested() }
    SettingsMenuItem { want: root.canUp; text: qsTr("Move up"); onTriggered: root.upRequested() }
    SettingsMenuItem { want: root.canDown; text: qsTr("Move down"); onTriggered: root.downRequested() }
    SettingsMenuItem { want: root.canBelow; text: qsTr("Move below the cards"); onTriggered: root.belowRequested() }
    SettingsMenuItem { want: root.canAbove; text: qsTr("Move above the cards"); onTriggered: root.aboveRequested() }
    SettingsMenuItem { text: qsTr("Customize overview"); onTriggered: root.customizeRequested() }
}
