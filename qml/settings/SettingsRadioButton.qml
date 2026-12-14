pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

RadioButton {
    id: root

    padding: 0
    spacing: Theme.layout.spacing
    hoverEnabled: true

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    indicator: SettingsRadioMark {
        x: root.leftPadding
        y: root.topPadding + (root.availableHeight - height) / 2
        checked: root.checked
        hovered: root.hovered
        focused: root.visualFocus
    }

    contentItem: Label {
        leftPadding: root.indicator.width + root.spacing
        text: root.text
        color: Theme.controls.labelColor
        font.pixelSize: Theme.controls.labelFontSize
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
