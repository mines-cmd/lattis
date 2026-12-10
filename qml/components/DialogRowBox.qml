pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// A box of DialogRows, one under another with a line between; see docs/code/qml.md.
Rectangle {
    id: root

    default property alias rows: column.data

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 2 * border.width
    radius: Theme.gameEditor.factsRadius
    color: Theme.gameEditor.factsBackground
    border.color: Theme.gameEditor.factsBorder
    border.width: Theme.layout.hairlineWidth

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: root.border.width
        spacing: 0
    }
}
