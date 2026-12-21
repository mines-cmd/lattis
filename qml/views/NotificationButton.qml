pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// A button of the notification center: smaller than a dialog's. `quiet` has no fill and muted text (Show, Skip this
// version, What's new); `tint` fills it with the tone of the card it is on (Close Heroic, Open file). See
// docs/code/qml.md.
SettingsButton {
    id: root

    property bool quiet: false
    // "warning" or "danger": filled with that color, drawn in it.
    property string tint: ""
    // Quiet, turning red under the pointer (Delete).
    property bool dangerOnHover: false
    // A quiet button first in its group pulls left by its padding, one last in its row pulls right, so its text lines
    // up with the titles and the right edges with the filled buttons and the time.
    property bool pullStart: false
    property bool pullEnd: false
    // The row it is on is under the pointer: a plain button lightens so the row's hover fill doesn't swallow it.
    property bool rowLit: false

    readonly property color tintColor: tint === "danger" ? Theme.notifications.dangerColor : Theme.notifications.warningColor
    readonly property bool reddening: dangerOnHover && lit

    flat: quiet && !reddening
    fillOverride: tint !== "" ? Qt.alpha(tintColor, Theme.notifications.buttonTintOpacity)
                : reddening ? Qt.alpha(Theme.notifications.dangerColor, Theme.notifications.buttonTintOpacity)
                : rowLit && !quiet && !primary ? Qt.lighter(lit ? Theme.controls.buttonHoverBackground : Theme.controls.buttonBackground,
                                                            Theme.notifications.buttonRowHoverLighten)
                : "transparent"
    implicitHeight: Theme.notifications.buttonHeight
    leftPadding: Theme.notifications.buttonPadding
    rightPadding: Theme.notifications.buttonPadding
    cornerRadius: Theme.radius.small
    font.pixelSize: Theme.notifications.buttonSize
    font.weight: tint !== "" ? Theme.font.emphasisWeight : Font.Normal
    textColor: tint !== "" ? tintColor
             : reddening ? Theme.notifications.dangerColor
             : quiet ? (lit ? Theme.controls.buttonText : Theme.notifications.mutedText)
             : foreground

    Layout.leftMargin: pullStart ? -leftPadding : 0
    Layout.rightMargin: pullEnd ? -rightPadding : 0
}
