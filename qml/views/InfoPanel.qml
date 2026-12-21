pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Surface {
    id: root

    required property GameFields fields
    readonly property var rows: fields.shown(General.gamePageInfoRows).map(name => fields.all[name])

    signal historyRequested()

    implicitHeight: column.implicitHeight + 2 * Theme.infoPanel.verticalPadding
    radius: Theme.infoPanel.radius
    fill: Theme.infoPanel.background
    fillEnd: Theme.infoPanel.backgroundEnd
    direction: Theme.infoPanel.gradientDirection
    border.color: Theme.infoPanel.border
    border.width: Theme.infoPanel.borderWidth
    fillOpacity: frost.tint

    Frost { id: frost; radius: root.radius; fill: root.fill; borderWidth: root.border.width }

    ColumnLayout {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: Theme.infoPanel.verticalPadding
                  leftMargin: Theme.infoPanel.padding; rightMargin: Theme.infoPanel.padding }
        spacing: 0

        Repeater {
            model: root.rows

            Item {
                id: infoRow

                required property var modelData
                required property int index

                readonly property bool clickable: (modelData.filterPlatform ?? "") !== "" || (modelData.history ?? false)
                    || (modelData.action ?? "") !== ""
                readonly property bool tinted: (modelData.attention ?? false) || modelData.iconTint !== undefined
                readonly property string hoverText: modelData.hoverTip ?? (clickable ? modelData.tip ?? ""
                                                                         : valueLabel.truncated ? modelData.value : "")
                readonly property color valueColor: modelData.muted ?? false ? Theme.infoPanel.labelColor
                    : !clickable ? Theme.infoPanel.valueColor
                    : rowClick.containsMouse ? Theme.infoPanel.valueHoverColor
                    : Theme.infoPanel.valueColor

                Layout.fillWidth: true
                implicitHeight: Theme.infoPanel.rowHeight

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: Theme.infoPanel.rowPadding
                    anchors.rightMargin: Theme.infoPanel.rowPadding
                    spacing: Theme.infoPanel.labelSpacing

                    Label {
                        Layout.fillWidth: true
                        text: infoRow.modelData.label
                        color: Theme.infoPanel.labelColor
                    }
                    RowLayout {
                        spacing: Theme.infoPanel.labelSpacing
                        transformOrigin: Item.Right
                        scale: infoRow.clickable && rowClick.pressed ? Theme.motion.pressScale : 1
                        Behavior on scale { enabled: Motion.on; MotionNumber {} }

                        Icon {
                            visible: (infoRow.modelData.valueIcon ?? false) || infoRow.tinted
                            path: infoRow.modelData.icon
                            size: Theme.infoPanel.iconSize
                            color: infoRow.modelData.attention ? (infoRow.modelData.attentionColor ?? Theme.notice.icon)
                                 : infoRow.modelData.iconTint !== undefined ? infoRow.modelData.iconTint
                                 : infoRow.valueColor
                            Behavior on color { enabled: Motion.fades; MotionColor {} }
                        }
                        PlainLabel {
                            id: valueLabel
                            Layout.maximumWidth: infoRow.width * 0.6
                            elide: Text.ElideRight
                            visible: infoRow.modelData.stars === undefined
                            text: infoRow.modelData.value
                            color: infoRow.valueColor
                            Behavior on color { enabled: Motion.fades; MotionColor {} }
                        }
                    }
                    Stars {
                        visible: infoRow.modelData.stars !== undefined
                        value: infoRow.modelData.stars ?? -1
                        starSize: Theme.infoPanel.starSize
                        spacing: Theme.infoPanel.starSpacing
                        color: Theme.infoPanel.star
                        emptyColor: Theme.infoPanel.starEmpty

                        HoverHandler {
                            id: starsHover
                        }
                        ToolTip.visible: starsHover.hovered && visible
                        ToolTip.delay: Theme.tooltip.delay
                        ToolTip.text: qsTr("%1 out of 5").arg((infoRow.modelData.stars ?? 0).toFixed(1))
                    }
                }

                MouseArea {
                    id: rowClick
                    anchors.fill: parent
                    enabled: infoRow.clickable
                    cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor
                    hoverEnabled: true
                    onClicked: {
                        if (infoRow.modelData.history ?? false)
                            root.historyRequested()
                        else if (infoRow.modelData.action === "url")
                            GameRunner.openUrl(infoRow.modelData.url)
                        else if (infoRow.modelData.action === "update")
                            Installer.review(root.fields.game.id)
                        else if (infoRow.modelData.action === "unskip")
                            Installer.unskipUpdate("game:" + root.fields.game.id)
                        else
                            Library.showPlatform(infoRow.modelData.filterPlatform)
                    }

                    ToolTip {
                        id: tip
                        visible: infoRow.hoverText !== "" && rowClick.containsMouse
                        delay: Theme.tooltip.delay
                        text: infoRow.hoverText
                        x: rowClick.width - width - Theme.infoPanel.rowPadding / 2
                        y: -height
                    }
                }

                Rectangle {
                    visible: Theme.infoPanel.showDividers && infoRow.index < root.rows.length - 1
                    anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: Theme.infoPanel.rowPadding; rightMargin: Theme.infoPanel.rowPadding }
                    height: Theme.infoPanel.dividerWidth
                    color: Theme.infoPanel.divider
                }
            }
        }
    }
}
