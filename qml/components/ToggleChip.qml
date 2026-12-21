pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AbstractButton {
    id: chip

    property bool selected: false
    property string detail
    property bool leftAligned: detail !== ""
    property string tip
    property bool showCheck: false
    // clicked() turns the choice on or off, rightClicked() excludes it; the owner sets selected/excluded.
    property bool triState: false
    property bool excluded: false

    signal rightClicked()

    readonly property bool offersExclude: triState && !excluded && (hovered || excludeButton.hovered)
    z: offersExclude ? 1 : 0
    Keys.onPressed: event => {
        event.accepted = chip.triState && event.key === Qt.Key_Minus
            && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
        if (event.accepted)
            chip.rightClicked()
    }

    Item {
        id: dip
        property real press: chip.pressed || rightArea.pressed ? Theme.motion.pressScale : 1
        Behavior on press { enabled: Motion.on; MotionNumber {} }
        Binding { target: chip; property: "scale"; value: dip.press }
    }

    implicitHeight: Theme.filters.sortHeight
    leftPadding: Theme.layout.spacing
    rightPadding: Theme.layout.spacing
    focusPolicy: Qt.StrongFocus
    hoverEnabled: true

    HoverHandler { cursorShape: Qt.PointingHandCursor }
    MouseArea {
        id: rightArea
        anchors.fill: parent
        enabled: chip.triState
        acceptedButtons: Qt.RightButton
        onClicked: chip.rightClicked()
    }
    ToolTip.visible: hovered && (chip.tip !== "" || nameLabel.truncated)
    ToolTip.delay: Theme.tooltip.delay
    ToolTip.text: chip.tip !== "" ? chip.tip : chip.text

    background: Rectangle {
        radius: Theme.filters.sortRadius
        color: chip.excluded ? Theme.filters.excludedBackground
             : chip.selected ? Qt.alpha(Theme.filters.sortSelected, Theme.frost.enabled ? Theme.frost.selectedOpacity : 1)
             : Theme.frost.enabled ? Theme.frost.control : Theme.filters.sortBackground
        border.color: Theme.filters.excludedBorder
        border.width: chip.excluded ? Theme.filters.excludedBorderWidth : 0

        // A layer of its own, so only the hover fades and a pick still changes color at once.
        Rectangle {
            anchors.fill: parent
            radius: parent.radius
            color: Theme.frost.enabled ? Theme.frost.controlHover : Theme.filters.sortHover
            visible: !chip.selected && !chip.excluded
            opacity: chip.hovered ? 1 : 0
            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true; speed: "normal"; linear: true } }
        }
    }
    contentItem: RowLayout {
        spacing: Theme.layout.spacing

        ExcludeMark { visible: chip.excluded }
        Label {
            id: nameLabel
            Layout.fillWidth: true
            text: chip.text
            horizontalAlignment: chip.leftAligned ? Text.AlignLeft : Text.AlignHCenter
            elide: Text.ElideRight
            font.weight: chip.selected ? Theme.font.onAccentWeight : Font.Normal
            color: chip.excluded ? Theme.filters.excludedText
                 : chip.selected ? Theme.filters.sortSelectedText : Theme.filters.hintColor
        }
        Label {
            id: detailLabel
            visible: chip.detail !== ""
            text: chip.detail
            font.weight: Theme.font.emphasisWeight
            color: chip.excluded ? Theme.filters.excludedMark : Theme.filters.hintColor
            opacity: excludeButton.morphed ? 0 : chip.selected ? 0.75 : 1
            transform: Scale { origin.y: detailLabel.height / 2; yScale: excludeButton.squash }
            // On the selected color the muted text would vanish, so it follows the selected text instead.
            Binding on color { when: chip.selected; value: Theme.filters.sortSelectedText }
        }
        MarkPop {
            shown: chip.showCheck && chip.selected
            implicitWidth: checkIcon.implicitWidth
            implicitHeight: checkIcon.implicitHeight
            Icon {
                id: checkIcon
                path: Icons.check
                size: Theme.filters.headingFontSize + 3
                color: Theme.filters.sortSelectedText
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        anchors.margins: -3
        radius: Theme.filters.sortRadius + 3
        color: "transparent"
        border.color: Theme.filters.focusRing
        border.width: Theme.filters.focusRingWidth
        visible: chip.visualFocus
    }

    ExcludeButton {
        id: excludeButton
        shown: chip.offersExclude
        inCount: chip.detail !== ""
        countCenter: chip.leftPadding + detailLabel.x + detailLabel.width / 2
        countWidth: detailLabel.width
        countHeight: inCount ? detailLabel.height : 0
        ink: chip.selected && inCount ? Theme.filters.sortSelectedText : Theme.filters.excludeButtonColor
        onClicked: chip.rightClicked()
    }
}
