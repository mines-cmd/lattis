pragma ComponentBehavior: Bound
import QtQuick

// The frame of a card on Play statistics and Library overview.
Surface {
    id: frame

    radius: Theme.stats.cardRadius
    fill: Theme.stats.cardBackground
    fillEnd: Theme.stats.cardBackgroundEnd
    direction: Theme.layout.gradientDirection
    border.color: Theme.stats.cardBorder
    border.width: Theme.stats.cardBorderWidth
    fillOpacity: frost.tint

    CardFrost {
        id: frost
        radius: frame.radius
        fill: frame.fill.a > 0 ? frame.fill : frame.fillEnd
        borderWidth: frame.border.width
    }
}
