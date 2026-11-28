pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Item {
    id: row

    property string text
    property alias textFormat: label.textFormat
    property bool checked
    property bool partial: false
    property Component leading: null
    signal toggled()

    implicitHeight: Theme.menu.itemHeight
    implicitWidth: content.implicitWidth + 20

    Rectangle {
        anchors.fill: parent
        radius: Theme.menu.itemRadius
        color: hover.hovered ? Theme.controls.hover : "transparent"
    }
    RowLayout {
        id: content
        anchors.fill: parent
        anchors.leftMargin: Theme.menu.itemPadding
        anchors.rightMargin: Theme.menu.itemPadding
        spacing: Theme.menu.itemSpacing

        Item {
            implicitWidth: 16
            Layout.fillHeight: true
            Icon {
                anchors.centerIn: parent
                visible: row.checked
                path: Icons.check
                size: 16
                color: Theme.controls.inputText
            }
            Rectangle {
                anchors.centerIn: parent
                visible: row.partial
                width: 8
                height: 2
                color: Theme.controls.inputText
            }
        }
        Loader {
            active: row.leading !== null
            visible: active
            sourceComponent: row.leading
        }
        Label {
            id: label
            Layout.fillWidth: true
            Layout.fillHeight: true
            text: row.text
            color: Theme.controls.inputText
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
    }
    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        onTapped: row.toggled()
    }
}
