import QtQuick

// How far a CoverPill's date pill reaches below the cover and its New badge above it, for the space
// between rows of covers. `style` is the same theme section the CoverPill uses.
Item {
    id: root

    property var style: Theme.grid

    readonly property int below: Math.max(0, Math.ceil((pillMetrics.height + 2 * style.datePillPaddingY)
        * style.datePillOverlap) - style.datePillInset)
    readonly property int above: Math.max(0, Math.ceil((badgeMetrics.height + 2 * style.newBadgePaddingY)
        * style.newBadgeOverlap) - style.datePillInset)

    visible: false

    FontMetrics { id: pillMetrics; font.pixelSize: root.style.datePillFontSize }
    FontMetrics { id: badgeMetrics; font.pixelSize: root.style.newBadgeFontSize }
}
