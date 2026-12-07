pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

// See docs/code/qml.md.
Surface {
    id: root

    property string text
    property color tagColor: "transparent"
    readonly property bool isTag: tagColor.a > 0
    property bool excluded: false
    // The minus before the name, for a chip that doesn't read "Not …".
    property bool excludeMark: false
    property bool tabStop: false
    readonly property color base: excluded ? Theme.filters.excludedBackground : Theme.filters.chipBackground
    readonly property color baseEnd: excluded ? Theme.filters.excludedBackground : Theme.filters.chipBackgroundEnd

    signal clicked()
    signal rightClicked()
    signal removed()

    readonly property real markSpace: excludeMark ? mark.implicitWidth + Theme.layout.spacing : 0

    implicitWidth: markSpace + label.implicitWidth + close.width + 4 + 2 * Theme.filters.chipPadding
    implicitHeight: Theme.filters.chipHeight
    radius: Theme.filters.chipRadius
    activeFocusOnTab: tabStop
    Keys.onShortcutOverride: event => event.accepted = tabStop && event.key === Qt.Key_Space
    Keys.onSpacePressed: event => {
        event.accepted = tabStop
        if (tabStop)
            clicked()
    }
    Keys.onPressed: event => {
        event.accepted = tabStop && event.key === Qt.Key_Minus
            && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
        if (event.accepted)
            rightClicked()
    }
    Accessible.role: Accessible.Button
    Accessible.name: text
    Accessible.onPressAction: clicked()

    fill: isTag ? tagColor
                : body.containsMouse ? Qt.lighter(base, Theme.filters.chipHoverBrightness) : base
    fillEnd: isTag ? tagColor
                   : body.containsMouse ? Qt.lighter(baseEnd, Theme.filters.chipHoverBrightness) : baseEnd
    direction: Theme.filters.gradientDirection
    border.color: Theme.filters.excludedBorder
    border.width: excluded ? Theme.filters.excludedBorderWidth : 0

    Behavior on fill { enabled: Motion.fades; MotionColor {} }
    Behavior on fillEnd { enabled: Motion.fades; MotionColor {} }

    MouseArea {
        id: body
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: event => event.button === Qt.RightButton ? root.rightClicked() : root.clicked()
    }

    PopoverFocusRing {
        radius: root.radius + 3
        visible: root.activeFocus
    }

    ExcludeButton {
        id: excludeButton
        shown: root.tabStop && !root.excluded && (body.containsMouse || hovered)
        atLeft: true
        onClicked: root.rightClicked()
    }

    ExcludeMark {
        id: mark
        visible: root.excludeMark
        anchors.verticalCenter: parent.verticalCenter
        x: Theme.filters.chipPadding
    }

    Label {
        id: label
        anchors.verticalCenter: parent.verticalCenter
        x: Theme.filters.chipPadding + root.markSpace
        text: root.text
        color: root.excluded ? Theme.filters.excludedText
             : !root.isTag ? Theme.filters.chipText
             : Theme.tags.textStyle === "custom" ? Theme.tags.text
             : Qt.hsla(root.tagColor.hslHue, root.tagColor.hslSaturation,
                       Theme.tags.textStyle === "light" ? Theme.tags.lightTextLightness : Theme.tags.darkTextLightness, 1)
        font.pixelSize: Theme.filters.chipFontSize
        font.weight: !root.isTag ? Theme.font.emphasisWeight
                   : Theme.tags.fontWeight === "thin" ? Font.Thin
                   : Theme.tags.fontWeight === "semibold" ? Font.DemiBold
                   : Theme.tags.fontWeight === "bold" ? Font.Bold : Font.Normal
    }

    Icon {
        id: close
        anchors.verticalCenter: parent.verticalCenter
        anchors.right: parent.right
        anchors.rightMargin: Theme.filters.chipPadding - 3
        size: Theme.filters.chipFontSize + 3
        path: Icons.close
        color: label.color
        opacity: closeMouse.containsMouse ? 1 : 0.7

        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

        MouseArea {
            id: closeMouse
            anchors.fill: parent
            anchors.margins: -4
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.removed()
        }

        ToolTip.visible: closeMouse.containsMouse
        ToolTip.delay: Theme.tooltip.delay
        ToolTip.text: qsTr("Turn off")
    }
}
