pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The line at the bottom of a card that shows or hides the rest of its rows: a divider above, a centered arrow and
// text, a faint wash under the pointer. See docs/code/qml.md.
Item {
    id: root

    property string text
    property bool open: false
    property real cornerRadius: 0
    readonly property bool lit: hover.hovered || keys.activeFocus

    signal clicked

    implicitHeight: content.implicitHeight + 2 * Theme.gameEditor.rowSpacing

    Rectangle {
        width: parent.width
        height: 1
        color: Theme.settingsWindow.rowDivider
    }
    Rectangle {
        readonly property color tint: Theme.controls.hover
        anchors.fill: parent
        anchors.topMargin: 1
        color: root.lit ? Qt.alpha(tint, tint.a * Theme.gameEditor.rowHoverStrength) : Qt.alpha(tint, 0)
        bottomLeftRadius: root.cornerRadius
        bottomRightRadius: root.cornerRadius

        Behavior on color { enabled: Motion.fades; MotionColor {} }
    }
    HoverHandler {
        id: hover
        cursorShape: Qt.PointingHandCursor
    }
    TapHandler {
        onTapped: root.clicked()
    }
    FocusScope {
        id: keys
        activeFocusOnTab: true
        Keys.onReturnPressed: root.clicked()
        Keys.onSpacePressed: root.clicked()
    }
    RowLayout {
        id: content
        anchors.centerIn: parent
        spacing: Theme.layout.spacing

        Icon {
            path: root.open ? Icons.arrowUp : Icons.arrowDown
            size: Theme.controls.iconSize
            color: Theme.gameEditor.hintColor
        }
        Label {
            text: root.text
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    }
}
