pragma ComponentBehavior: Bound
import QtQuick

SettingsTextField {
    id: root

    property color iconColor: Theme.controls.iconColor
    property color clearHoverBackground: "transparent"

    implicitHeight: Theme.settingsWindow.toolbarHeight
    leftPadding: Theme.controls.iconSize + 22
    rightPadding: text !== "" ? Theme.controls.iconSize + 22 : 12

    Icon {
        anchors.left: parent.left
        anchors.leftMargin: Theme.layout.spacing
        anchors.verticalCenter: parent.verticalCenter
        path: Icons.search
        size: Theme.controls.iconSize
        color: root.iconColor
    }

    Rectangle {
        anchors.centerIn: clearIcon
        width: Theme.controls.iconSize + 6
        height: width
        radius: Theme.radius.tiny
        visible: clearIcon.visible && clearMouse.containsMouse
        color: root.clearHoverBackground
    }

    Icon {
        id: clearIcon
        visible: root.text !== ""
        anchors.right: parent.right
        anchors.rightMargin: Theme.layout.spacing
        anchors.verticalCenter: parent.verticalCenter
        path: Icons.close
        size: Theme.controls.iconSize
        color: clearMouse.containsMouse ? root.textColor : root.iconColor

        MouseArea {
            id: clearMouse
            anchors.fill: parent
            anchors.margins: -6
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.clear()
        }
    }
}
