pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// A several-line SettingsTextField.
TextArea {
    id: root

    property bool invalid: false
    // How many lines tall it is when empty.
    property int minimumLines: 2

    implicitHeight: Math.max(Theme.controls.inputHeight + (minimumLines - 1) * fontMetrics.lineSpacing,
                             contentHeight + topPadding + bottomPadding)
    wrapMode: TextEdit.WrapAnywhere
    selectByMouse: true
    color: Theme.controls.inputText
    placeholderTextColor: Theme.controls.placeholderColor
    font.family: Theme.font.monoFamily
    font.pixelSize: Theme.controls.descriptionFontSize
    topPadding: Theme.layout.spacing
    bottomPadding: Theme.layout.spacing
    leftPadding: Theme.layout.spacing * 1.5
    rightPadding: Theme.layout.spacing * 1.5

    FontMetrics { id: fontMetrics; font: root.font }

    HoverHandler { id: pointer }
    ContextMenu.menu: TextContextMenu { field: root; pointer: pointer }

    background: Rectangle {
        radius: Theme.controls.inputRadius
        color: Theme.frost.enabled ? Theme.frost.control : Theme.controls.inputBackground
        border.color: root.invalid ? Theme.controls.inputBorderInvalid
                      : root.activeFocus ? Theme.controls.inputBorderFocus : Theme.controls.inputBorder
        border.width: root.activeFocus || root.invalid ? Theme.controls.inputBorderFocusWidth : Theme.controls.inputBorderWidth

        Behavior on border.color { enabled: Motion.fades; MotionColor {} }
    }
}
