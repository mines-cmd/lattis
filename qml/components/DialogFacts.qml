pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Rectangle {
    id: root

    // [{ label, value, path (the value is a path: its front is cut, not its end), bad (drawn as a warning) }]
    property var rows: []
    // A thin bar under the rows, 0 to 1; below 0 there is none.
    property real fraction: -1
    property bool barBad: false

    Layout.fillWidth: true
    implicitHeight: column.implicitHeight + 2 * Theme.gameEditor.factsPaddingY
    radius: Theme.gameEditor.factsRadius
    color: Theme.gameEditor.factsBackground
    border.color: Theme.gameEditor.factsBorder
    border.width: Theme.layout.hairlineWidth

    ColumnLayout {
        id: column
        anchors.fill: parent
        anchors.leftMargin: Theme.gameEditor.factsPaddingX
        anchors.rightMargin: Theme.gameEditor.factsPaddingX
        anchors.topMargin: Theme.gameEditor.factsPaddingY
        anchors.bottomMargin: Theme.gameEditor.factsPaddingY
        spacing: Theme.gameEditor.factsRowGap

        Repeater {
            model: root.rows

            RowLayout {
                id: factRow
                required property var modelData
                Layout.fillWidth: true
                spacing: Theme.gameEditor.factsColumnGap

                Label {
                    text: factRow.modelData.label
                    color: Theme.gameEditor.hintColor
                }
                Item {
                    Layout.fillWidth: true
                    implicitHeight: Math.max(valueLabel.implicitHeight, valuePath.implicitHeight)

                    PlainLabel {
                        id: valueLabel
                        visible: !factRow.modelData.path
                        anchors.right: parent.right
                        width: Math.min(implicitWidth, parent.width)
                        elide: Text.ElideRight
                        text: factRow.modelData.value
                        color: factRow.modelData.bad ? Theme.gameEditor.warningColor : Theme.gameEditor.headingColor

                        Behavior on color { enabled: Motion.fades; MotionColor {} }
                    }
                    TailPath {
                        id: valuePath
                        visible: !!factRow.modelData.path
                        anchors.right: parent.right
                        width: Math.min(implicitWidth, parent.width)
                        text: factRow.modelData.path ? factRow.modelData.value : ""
                        color: Theme.gameEditor.headingColor
                        pixelSize: Theme.gameEditor.pathFontSize
                    }
                }
            }
        }
        InstallProgress {
            visible: root.fraction >= 0
            Layout.fillWidth: true
            implicitHeight: Theme.gameEditor.factsBarHeight
            radius: Theme.radius.tiny
            progress: Math.max(0, root.fraction)
            fillColor: root.barBad ? Theme.gameEditor.warningColor : Theme.settingsWindow.installProgressFill
            tickDuration: Theme.gameEditor.moveBarTick
        }
    }
}
