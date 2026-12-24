import QtQuick
import QtQuick.Effects

// The marks drawn over a game's cover art: a date pill at the bottom center and a New badge at the top
// center, each able to sit across the cover's edge. Fill the cover with it. `style` is the theme section
// that holds the values (`Theme.grid`, or `Theme.overview`, which follows the grid's until set).
Item {
    id: root

    property var style: Theme.grid
    property string text
    property bool isNew: false
    // Something sits right under the cover (the grid's titles), so the pill can't hang below it.
    property bool keepInside: false

    anchors.fill: parent
    enabled: false

    Rectangle {
        id: badge
        visible: root.isNew
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: root.style.datePillInset - Math.round(height * root.style.newBadgeOverlap)
        width: Math.min(badgeText.implicitWidth + 2 * root.style.newBadgePaddingX, parent.width)
        height: badgeText.implicitHeight + 2 * root.style.newBadgePaddingY
        radius: root.style.newBadgeRadius
        color: root.style.newBadgeBackground

        PillShadow { radius: badge.radius; style: root.style }

        PlainLabel {
            id: badgeText
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 2 * root.style.newBadgePaddingX)
            text: qsTr("New to library")
            color: root.style.newBadgeText
            font.pixelSize: root.style.newBadgeFontSize
            font.weight: Theme.font.strongWeight
            font.capitalization: root.style.newBadgeUppercase ? Font.AllUppercase : Font.MixedCase
            font.letterSpacing: root.style.newBadgeLetterSpacing
            elide: Text.ElideRight
        }
    }

    Rectangle {
        visible: root.text !== ""
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: root.style.datePillInset
            - (root.keepInside ? 0 : Math.round(height * root.style.datePillOverlap))
        width: Math.min(pillText.implicitWidth + 2 * root.style.datePillPaddingX, parent.width)
        height: pillText.implicitHeight + 2 * root.style.datePillPaddingY
        radius: root.style.datePillRadius
        color: root.style.datePillBackground

        PillShadow { radius: parent.radius; style: root.style }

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

    component PillShadow: RectangularShadow {
        property var style
        z: -1
        visible: style.pillShadowSize > 0
        anchors.fill: parent
        offset.y: style.pillShadowSize / 4
        blur: style.pillShadowSize
        color: style.pillShadowColor
    }
}
