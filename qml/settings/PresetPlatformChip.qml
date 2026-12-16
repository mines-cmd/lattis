pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// One platform's use of a preset, a button that opens its games: icon, name, "2 of 8" or "none", a chevron.
// See docs/code/qml.md.
AbstractButton {
    id: root

    property string iconPath
    property string name
    property int on
    property int total
    // Its games popover is open.
    property bool opened: false

    readonly property bool lit: hovered || opened || visualFocus

    implicitHeight: Theme.controls.inputHeight - 8
    implicitWidth: row.implicitWidth + leftPadding + rightPadding
    leftPadding: Theme.layout.spacing
    rightPadding: Theme.layout.spacing
    hoverEnabled: true
    Accessible.name: qsTr("%1: %2 games").arg(name).arg(total)

    HoverHandler { cursorShape: Qt.PointingHandCursor }

    contentItem: RowLayout {
        id: row
        spacing: Theme.layout.spacingSmall

        Icon {
            path: root.iconPath
            size: Theme.controls.iconSize
            color: root.lit ? Theme.controls.labelColor : Theme.controls.descriptionColor
        }
        Label {
            text: root.name
            color: root.lit ? Theme.controls.labelColor : Theme.controls.descriptionColor
            font.pixelSize: Theme.controls.descriptionFontSize
        }
        Label {
            text: root.on > 0 ? qsTr("%1 of %2").arg(root.on).arg(root.total) : qsTr("none")
            color: root.on > 0 || root.lit ? Theme.controls.labelColor : Theme.controls.descriptionColor
            font.pixelSize: Theme.controls.descriptionFontSize
        }
        Icon {
            path: Icons.chevronDown
            size: Theme.controls.descriptionFontSize
            color: root.lit ? Theme.controls.labelColor : Theme.controls.descriptionColor
        }
    }

    // A platform with nothing on is quiet text until pointed at, so only the ones in use are filled.
    readonly property bool quiet: on === 0 && !lit

    background: Surface {
        radius: Theme.radius.pill
        opacity: root.quiet ? 0 : 1
        fill: root.lit ? Theme.controls.buttonHoverBackground : Theme.controls.buttonBackground
        fillEnd: root.lit ? Theme.controls.buttonHoverBackgroundEnd : Theme.controls.buttonBackgroundEnd

        Behavior on opacity { enabled: Motion.fades; MotionNumber {} }
        direction: Theme.controls.gradientDirection

        Behavior on fill { enabled: Motion.fades; MotionColor {} }
        Behavior on fillEnd { enabled: Motion.fades; MotionColor {} }
    }
}
