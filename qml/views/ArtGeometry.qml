import QtQuick
import QtQuick.Controls.Basic

// Sizes of the hero / cover / logo (/ icon) arrangement shared by the Properties images card and the art browser's Steam tab: the hero and logo row stacked on the left, the cover as tall as both on the right.
Item {
    id: root

    property bool hasIcon: true

    readonly property real heroAspect: 3
    readonly property real coverAspect: 2 / 3
    readonly property real logoAspect: 2.5
    readonly property real iconAspect: 1
    // Without an icon the logo takes the whole row, so it is wide rather than 2.5:1.
    readonly property real wideLogoAspect: 6
    readonly property real spacing: Theme.gameEditor.artSpacing
    readonly property real gap: Theme.layout.spacing / 2
    readonly property real header: nameMetrics.implicitHeight + gap
    readonly property real smallAspect: hasIcon ? logoAspect + iconAspect : wideLogoAspect
    readonly property real smallGap: hasIcon ? spacing : 0
    readonly property real leftWidth: Math.max(0, (width - spacing - coverAspect * (spacing - smallGap / smallAspect + header))
                                                  / (1 + coverAspect * (1 / heroAspect + 1 / smallAspect)))
    readonly property real heroHeight: leftWidth / heroAspect
    readonly property real smallHeight: Math.max(0, (leftWidth - smallGap) / smallAspect)
    readonly property real logoWidth: hasIcon ? smallHeight * logoAspect : leftWidth
    readonly property real coverHeight: heroHeight + spacing + header + smallHeight
    readonly property real coverWidth: coverHeight * coverAspect
    readonly property real rowY: header + heroHeight + spacing

    implicitHeight: header + coverHeight

    Label {
        id: nameMetrics
        visible: false
        text: "Hg"
    }
}
