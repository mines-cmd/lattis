pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
MotionPopup {
    id: root

    property var names: []
    property string current
    property int columns: 6
    property var pathOf: name => ""
    property var labelOf: name => name
    signal picked(string name)

    function focusButton(index, reason) {
        buttons.itemAt(Math.max(0, Math.min(buttons.count - 1, index)))?.forceActiveFocus(reason)
    }

    padding: Theme.layout.spacing
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: PopoverBackground {}
    onOpened: focusButton(names.indexOf(current), Qt.PopupFocusReason)

    contentItem: Grid {
        columns: root.columns
        spacing: Theme.layout.spacingSmall

        Repeater {
            id: buttons
            model: root.names

            SettingsButton {
                id: button
                required property string modelData
                required property int index

                cornerRadius: Math.max(0, Theme.popover.radius - root.padding)
                leftPadding: (implicitHeight - Theme.controls.iconSize) / 2
                rightPadding: leftPadding
                iconPath: root.pathOf(modelData)
                primary: root.current === modelData
                tip: root.labelOf(modelData)
                onClicked: {
                    root.close()
                    if (!primary)
                        root.picked(modelData)
                }

                Keys.onReturnPressed: clicked()
                Keys.onEnterPressed: clicked()
                Keys.onLeftPressed: root.focusButton(index - 1, Qt.TabFocusReason)
                Keys.onRightPressed: root.focusButton(index + 1, Qt.TabFocusReason)
                Keys.onUpPressed: if (index >= root.columns) root.focusButton(index - root.columns, Qt.TabFocusReason)
                Keys.onDownPressed: if (index + root.columns < buttons.count) root.focusButton(index + root.columns, Qt.TabFocusReason)

                PopoverFocusRing {
                    control: button
                    radius: Math.max(0, Theme.popover.radius - root.padding - anchors.margins)
                }
            }
        }
    }
}
