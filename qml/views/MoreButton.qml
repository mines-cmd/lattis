import QtQuick

// The ⋯ beside a row's buttons in the notification center and the Release notes window. See docs/code/qml.md.
IconButton {
    plain: true
    implicitWidth: Theme.notifications.headerButtonSize - Theme.layout.spacingSmall
    implicitHeight: implicitWidth
    hoverTint: Theme.controls.buttonHoverBackground
    iconSize: Theme.notifications.tileIconSize - 2
    iconColor: Theme.notifications.mutedText
    activeFocusOnTab: true
    icon: Icons.more
    tip: qsTr("More")
}
