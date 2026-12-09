pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

// See docs/code/qml.md.
RowLayout {
    id: root

    property string title
    property int count
    property bool collapsed
    property bool hovered
    // Off for a reused delegate taking another group's header, so it doesn't turn or fade from the old one.
    property bool animated: true

    property color textColor: Theme.list.headerText
    property color hoverTextColor: Theme.list.headerHoverText
    property int fontSize: Theme.list.headerFontSize
    property bool uppercase: Theme.list.headerUppercase
    property bool showCount: Theme.list.showCounts

    property color shownColor: hovered ? hoverTextColor : textColor
    Behavior on shownColor { enabled: Motion.fades && root.animated; MotionColor {} }

    spacing: Theme.layout.spacingSmall

    Icon {
        path: Icons.chevronRight
        size: root.fontSize + 3
        color: root.shownColor
        rotation: root.collapsed ? 0 : 90
        Behavior on rotation { enabled: Motion.on && root.animated; MotionNumber {} }
    }
    PlainLabel {
        Layout.fillWidth: true
        text: root.uppercase ? root.title.toUpperCase() : root.title
        elide: Text.ElideRight
        color: root.shownColor
        font.weight: Theme.font.strongWeight
        font.pixelSize: root.fontSize
        font.letterSpacing: root.uppercase ? 0.8 : 0
    }
    PlainLabel {
        visible: root.showCount
        text: root.count
        color: root.shownColor
        font.pixelSize: root.fontSize
    }
}
