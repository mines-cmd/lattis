pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// The bell's badge: the number of things that need you and of friends who wrote, in the warning color (blue when it
// counts only friends who wrote), or else a dot
// while an update waits or an Import set folders aside. See docs/code/qml.md.
Item {
    id: root

    // Which keys place it at its parent's top right: "rail", "toolbar" or "logo"; "menu" sits at the right of the
    // logo menu's entry, centered up and down.
    property string place
    // Not before the first frame: the numbers come from Notifications, which touches the updaters.
    property bool started: false
    // A ring in the bar's color around the badge; the logo cuts the badge out of itself instead.
    property bool ring: true

    readonly property int count: started ? Notifications.needsCount + Notifications.messagesCount : 0
    // Blue, not the warning color, when nothing needs you and the number is only friends who wrote.
    readonly property bool messagesOnly: started && Notifications.needsCount === 0 && Notifications.messagesCount > 0
    readonly property bool dot: started && count === 0 && (Notifications.updatesWaiting || Notifications.importCount > 0)
    readonly property bool shown: count > 0 || dot
    readonly property bool counting: count > 0
    readonly property real ringWidth: ring ? Theme.notifications.ringWidth : 0

    readonly property real insetTop: place === "rail" ? (counting ? Theme.notifications.railCountTop : Theme.notifications.railDotTop)
                              : place === "toolbar" ? (counting ? Theme.notifications.toolbarCountTop : Theme.notifications.toolbarDotTop)
                              : (counting ? Theme.notifications.logoCountTop : Theme.notifications.logoDotTop)
    readonly property real insetRight: place === "rail" ? (counting ? Theme.notifications.railCountRight : Theme.notifications.railDotRight)
                                : place === "toolbar" ? (counting ? Theme.notifications.toolbarCountRight : Theme.notifications.toolbarDotRight)
                                : (counting ? Theme.notifications.logoCountRight : Theme.notifications.logoDotRight)
    // The badge's own box, without the ring: what the logo cuts out around.
    readonly property real boxWidth: counting ? Math.max(Theme.notifications.countSize, label.implicitWidth + 2 * Theme.notifications.countPadding)
                                              : Theme.notifications.dotSize
    readonly property real boxHeight: counting ? Theme.notifications.countSize : Theme.notifications.dotSize

    width: boxWidth
    height: boxHeight
    x: (parent?.width ?? 0) - width - (place === "menu" ? (counting ? 0 : Theme.notifications.menuDotRight) : insetRight)
    y: place === "menu" ? ((parent?.height ?? 0) - height) / 2 : insetTop
    opacity: shown ? 1 : 0
    visible: opacity > 0

    Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

    Rectangle {
        anchors.fill: parent
        anchors.margins: -root.ringWidth
        visible: root.ringWidth > 0
        radius: Math.min(width, height) / 2
        color: Theme.notifications.ringColor
    }
    Rectangle {
        anchors.fill: parent
        radius: Math.min(width, height) / 2
        color: root.counting ? (root.messagesOnly ? Theme.notifications.messageCountBackground : Theme.notifications.countBackground)
                             : Theme.notifications.dotColor
    }
    Label {
        id: label
        anchors.centerIn: parent
        visible: root.counting
        text: root.count > 99 ? qsTr("99+") : String(root.count)
        textFormat: Text.PlainText
        color: root.messagesOnly ? Theme.notifications.messageCountText : Theme.notifications.countText
        font.pixelSize: Theme.notifications.countFontSize
        font.weight: Theme.font.strongWeight
    }
}
