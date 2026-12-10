pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

AbstractButton {
    id: root

    property string iconPath
    property real iconRotation: 0
    property int iconSize: Theme.controls.iconSize
    property int iconSpacing: Theme.controls.controlSpacing
    property bool flat: false
    property bool bordered: false
    property bool primary: false
    property bool danger: false
    // No fill, an outline: for the extra actions at a footer's left.
    property bool outlined: false
    // An outlined red button that opens the way to something that removes, not the confirm itself.
    property bool dangerOutline: false
    // The icon after the text, for a chevron.
    property bool iconTrailing: false
    // A quiet extra action: no fill, muted text that lights up under the pointer, aligned to its left edge.
    property bool ghost: false
    // A spinner in place of the icon, for a button whose action is under way (the caller disables it).
    property bool busy: false
    property color fillOverride: "transparent"
    property string tip
    // Looks disabled and doesn't press, but still shows its tip; the caller ignores the click.
    property bool unavailable: false
    property int cornerRadius: Theme.controls.inputRadius
    property color borderColor: dangerOutline ? Theme.controls.buttonDangerOutlineBorder : Theme.controls.inputBorder
    property int borderWidth: Theme.controls.inputBorderWidth

    readonly property color foreground: dangerOutline ? Theme.controls.buttonDangerOutlineText
                                        : primary ? Theme.controls.buttonPrimaryText
                                        : danger ? Theme.controls.buttonDangerText
                                        : ghost ? (lit ? Theme.gameEditor.headingColor : Theme.gameEditor.hintColor)
                                        : Theme.controls.buttonText
    readonly property bool filled: primary || danger
    readonly property bool outlineLook: outlined || dangerOutline
    property color textColor: foreground

    implicitHeight: text === "" ? Theme.controls.inputHeight : Theme.controls.buttonHeight
    implicitWidth: content.implicitWidth + leftPadding + rightPadding
    leftPadding: ghost ? 0 : 2 * Theme.layout.spacing
    rightPadding: 2 * Theme.layout.spacing

    ToolTip.visible: tip !== "" && hovered
    ToolTip.delay: Theme.tooltip.delay
    ToolTip.text: tip
    opacity: enabled && !unavailable ? 1 : 0.45
    hoverEnabled: true
    // The dip scales what's drawn, not the button: a popup follows its parent's scale, so a menu
    // opened from the button would shift as it springs back.
    property real dip: down && !unavailable ? Theme.motion.pressScale : 1
    readonly property bool lit: hovered && !unavailable
    Behavior on dip { enabled: Motion.on; MotionNumber {} }
    Binding { target: root.contentItem; property: "scale"; value: root.dip }

    HoverHandler { cursorShape: root.unavailable ? Qt.ArrowCursor : Qt.PointingHandCursor }

    contentItem: Item {
        implicitWidth: content.implicitWidth
        implicitHeight: content.implicitHeight

        RowLayout {
            id: content
            anchors.centerIn: parent
            spacing: root.iconSpacing
            layoutDirection: root.iconTrailing ? Qt.RightToLeft : Qt.LeftToRight

            Spinner {
                visible: root.busy
                size: root.iconSize
                color: root.textColor
                ringColor: Qt.alpha(root.textColor, 0.33)
            }
            Icon {
                visible: root.iconPath !== "" && !root.busy
                path: root.iconPath
                size: root.iconSize
                color: root.textColor
                rotation: root.iconRotation

                Behavior on rotation { enabled: Motion.on; MotionNumber {} }
            }
            Label {
                visible: root.text !== ""
                text: root.text
                color: root.textColor
                font.family: root.font.family
                font.pixelSize: root.font.pixelSize
                font.weight: root.primary ? Theme.font.onAccentWeight : root.font.weight
            }
        }
    }

    background: Surface {
        scale: root.dip
        radius: root.cornerRadius
        fill: root.flat || root.ghost || (root.outlineLook && !root.lit) ? "transparent"
            : root.fillOverride.a > 0 ? root.fillOverride
            : root.primary ? Theme.controls.buttonPrimaryBackground
            : root.danger ? Theme.controls.buttonDangerBackground
            : root.lit ? Theme.controls.buttonHoverBackground
            : Theme.controls.buttonBackground
        fillEnd: root.flat || root.ghost || (root.outlineLook && !root.lit) ? "transparent"
               : root.fillOverride.a > 0 ? root.fillOverride
               : root.primary ? Theme.controls.buttonPrimaryBackgroundEnd
               : root.danger ? Theme.controls.buttonDangerBackground
               : root.lit ? Theme.controls.buttonHoverBackgroundEnd
               : Theme.controls.buttonBackgroundEnd
        direction: Theme.controls.gradientDirection
        border.color: root.borderColor
        border.width: root.filled || root.flat || root.ghost || !(root.bordered || root.outlineLook) ? 0
                                                                                  : root.outlineLook ? Math.max(root.borderWidth, Theme.layout.hairlineWidth) : root.borderWidth

        Behavior on fill { enabled: Motion.fades; MotionColor {} }
        Behavior on fillEnd { enabled: Motion.fades; MotionColor {} }

        Rectangle {
            visible: root.filled || root.flat || root.fillOverride.a > 0
            opacity: root.lit ? 1 : 0
            anchors.fill: parent
            radius: parent.radius
            color: Theme.palette.hoverOverlay

            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
        }
    }
}
