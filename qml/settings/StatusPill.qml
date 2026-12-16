pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// A short state beside a name: tinted fill, text in the tint.
Rectangle {
    id: root

    property alias text: label.text
    property color tint: Theme.controls.ownTagText

    implicitWidth: label.implicitWidth + 2 * Theme.layout.spacing
    implicitHeight: label.implicitHeight + Theme.layout.spacingSmall
    radius: Theme.radius.pill
    color: Qt.alpha(tint, Theme.controls.ownTagOpacity)

    Label {
        id: label
        anchors.centerIn: parent
        color: root.tint
        font.pixelSize: Theme.settingsWindow.markerFontSize
    }
}
