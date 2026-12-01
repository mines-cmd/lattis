pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

CheckBox {
    id: root

    padding: 0
    spacing: Theme.layout.spacing
    hoverEnabled: true
    property bool bordered: true
    property bool partial: false
    property color textColor: Theme.controls.labelColor
    // As SettingsButton dims.
    opacity: enabled ? 1 : 0.45

    HoverHandler { cursorShape: Qt.PointingHandCursor }
    // checkState, not checked: a click on a partial tick changes only the first.
    onCheckStateChanged: FailedSaves.reread(root, ["checkState", "checked"])

    indicator: SettingsCheckMark {
        x: root.leftPadding
        y: root.topPadding + (root.availableHeight - height) / 2
        checked: root.checked
        partial: root.partial
        hovered: root.hovered
        focused: root.visualFocus
        bordered: root.bordered
    }

    contentItem: Label {
        leftPadding: root.indicator.width + root.spacing
        text: root.text
        color: root.textColor
        font.pixelSize: Theme.controls.labelFontSize
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
}
