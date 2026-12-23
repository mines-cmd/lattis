import QtQuick

// The marks drawn over a game's cover art: a date pill at the bottom center and a New badge at the top
// center. Fill the cover with it. `style` is the theme section that holds the values (`Theme.grid`, or
// `Theme.overview`, which follows the grid's until set).
Item {
    id: root

    property var style: Theme.grid
    property string text
    property bool isNew: false

    anchors.fill: parent
    enabled: false

    Rectangle {
        id: badge
        visible: root.isNew
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: root.style.datePillInset
        width: Math.min(badgeText.implicitWidth + 2 * root.style.datePillPaddingX, parent.width - 2 * root.style.datePillInset)
        height: badgeText.implicitHeight + 2 * root.style.datePillPaddingY
        radius: root.style.newBadgeRadius
        color: root.style.newBadgeBackground

        PlainLabel {
            id: badgeText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 2 * root.style.datePillPaddingX)
            text: qsTr("New")
            color: root.style.newBadgeText
            font.pixelSize: root.style.newBadgeFontSize
            font.weight: Theme.font.emphasisWeight
            elide: Text.ElideRight
        }
    }

    Rectangle {
        visible: root.text !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.style.datePillInset
        width: Math.min(pillText.implicitWidth + 2 * root.style.datePillPaddingX, parent.width - 2 * root.style.datePillInset)
        height: pillText.implicitHeight + 2 * root.style.datePillPaddingY
        radius: root.style.datePillRadius
        color: root.style.datePillBackground

        PlainLabel {
            id: pillText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 2 * root.style.datePillPaddingX)
            text: root.text
            color: root.style.datePillText
            font.pixelSize: root.style.datePillFontSize
            elide: Text.ElideRight
        }
    }
}
