pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
DialogCard {
    id: root

    default property alias fields: column.data
    property alias spacing: column.spacing
    property real padding: Theme.gameEditor.cardPadding

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 2 * padding

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.margins: root.padding
        spacing: Theme.gameEditor.rowSpacing
    }
}
