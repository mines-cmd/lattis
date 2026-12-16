pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

ColumnLayout {
    property alias title: heading.text
    property alias actions: actionsSlot.data
    // Space between the card's children, where a page lays out a header and rows of its own.
    property alias cardSpacing: card.spacing
    readonly property real cardTop: card.y
    default property alias fields: card.fields

    Layout.fillWidth: true
    Layout.fillHeight: false
    spacing: Theme.gameEditor.cardTitleSpacing

    RowLayout {
        visible: heading.text !== ""
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            id: heading
            Layout.fillWidth: true
            color: Theme.gameEditor.cardTitleColor
            font.pixelSize: Theme.gameEditor.cardTitleFontSize
            font.weight: Theme.font.strongWeight
        }
        Item {
            id: actionsSlot
            implicitWidth: childrenRect.width
            implicitHeight: childrenRect.height
        }
    }
    DialogColumnCard {
        id: card
    }
}
