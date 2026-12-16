pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A short state beside a name: tinted fill, text in the tint.
Rectangle {
    id: root

    property alias text: label.text
    property color tint: Theme.controls.ownTagText
    // A small icon before the text.
    property string iconPath: ""

    implicitWidth: content.implicitWidth + 2 * Theme.layout.spacing
    implicitHeight: label.implicitHeight + Theme.layout.spacingSmall
    radius: Theme.radius.pill
    color: Qt.alpha(tint, Theme.controls.ownTagOpacity)

    RowLayout {
        id: content
        anchors.centerIn: parent
        spacing: Theme.layout.spacingSmall

        Icon {
            visible: root.iconPath !== ""
            path: root.iconPath
            size: Theme.settingsWindow.markerFontSize
            color: root.tint
        }
        Label {
            id: label
            color: root.tint
            font.pixelSize: Theme.settingsWindow.markerFontSize
        }
    }
}
