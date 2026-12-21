pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// A button of the notification center: smaller than a dialog's. `quiet` has no fill and muted text (Show, Skip this
// version, What's new); `warning` has no fill and the warning color (Close Steam). See docs/code/qml.md.
SettingsButton {
    id: root

    property bool quiet: false
    property bool warning: false

    flat: quiet || warning
    implicitHeight: Theme.notifications.buttonHeight
    leftPadding: Theme.notifications.buttonPadding
    rightPadding: Theme.notifications.buttonPadding
    cornerRadius: Theme.radius.small
    font.pixelSize: Theme.notifications.buttonSize
    font.weight: warning ? Theme.font.emphasisWeight : Font.Normal
    textColor: warning ? Theme.notifications.warningColor
             : quiet ? (lit ? Theme.controls.buttonText : Theme.notifications.mutedText)
             : foreground
}
