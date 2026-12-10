pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One row of a DialogRowBox: a name at the left (a tick when `tickable`) and a size or a fact at the right.
// See docs/code/qml.md.
Item {
    id: root

    property string text
    property string value
    property bool tickable: false
    property alias checked: box.checked
    // Ticked and unchangeable, because something else decides it (a tooltip says what).
    property bool locked: false
    // Shown under the pointer: where the row's folder is.
    property string tip

    signal toggled()

    // Whether a visible row sits above this one, which then draws the line between them.
    readonly property bool lined: {
        const siblings = parent?.children ?? []
        for (const row of siblings) {
            if (row === root)
                return false
            if (row.visible && row instanceof DialogRow)
                return true
        }
        return false
    }

    Layout.fillWidth: true
    implicitHeight: content.implicitHeight + 2 * Theme.gameEditor.factsPaddingY

    Rectangle {
        visible: root.lined
        width: parent.width
        height: Theme.layout.hairlineWidth
        color: Theme.gameEditor.divider
    }

    RowLayout {
        id: content
        anchors.fill: parent
        anchors.leftMargin: Theme.gameEditor.factsPaddingX
        anchors.rightMargin: Theme.gameEditor.factsPaddingX
        spacing: Theme.gameEditor.factsColumnGap

        SettingsCheckBox {
            id: box
            visible: root.tickable
            enabled: !root.locked
            Layout.fillWidth: true
            text: root.text
            onToggled: root.toggled()
        }
        Label {
            visible: !root.tickable
            Layout.fillWidth: true
            elide: Text.ElideMiddle
            text: root.text
            color: Theme.controls.labelColor
            font.pixelSize: Theme.controls.labelFontSize
        }
        Label {
            visible: root.value !== ""
            text: root.value
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
            font.features: { "tnum": 1 }
        }
    }

    HoverHandler { id: hover }
    ToolTip.visible: root.tip !== "" && hover.hovered
    ToolTip.delay: Theme.tooltip.delay
    ToolTip.text: root.tip
}
