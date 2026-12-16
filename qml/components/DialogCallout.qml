pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Rectangle {
    id: root

    // "warning" (what stops something), "safe" (what is kept safe or done) or "note" (only informs: no outline).
    property string kind: "warning"
    // The first words, in bold; then the rest.
    property string lead
    property string text
    // Items declared inside (a button) sit at the right of the text.
    default property alias trailing: row.data
    // Hiding fades it out; it keeps what it said meanwhile.
    property bool shown: true

    property string heldLead
    property string heldText
    Binding { target: root; property: "heldLead"; value: root.lead; when: root.shown }
    Binding { target: root; property: "heldText"; value: root.text; when: root.shown }

    readonly property bool safe: kind === "safe"
    readonly property bool note: kind === "note"
    readonly property color tint: note ? Theme.gameEditor.calloutNoteColor : safe ? Theme.gameEditor.calloutSafeColor : Theme.gameEditor.calloutWarningColor

    // The text is drawn as styled text for its bold start, so what came from outside (a game's title) is escaped.
    function escaped(s) {
        return s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;")
    }

    Layout.fillWidth: true
    visible: shown || opacity > 0
    opacity: shown ? 1 : 0
    implicitHeight: row.implicitHeight + 2 * Theme.gameEditor.calloutPaddingY
    radius: Theme.gameEditor.calloutRadius
    color: Qt.alpha(tint, Theme.gameEditor.calloutFillOpacity)
    border.color: Qt.alpha(tint, Theme.gameEditor.calloutBorderOpacity)
    border.width: note ? 0 : Theme.layout.hairlineWidth

    Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.leftMargin: Theme.gameEditor.calloutPaddingX
        anchors.rightMargin: Theme.gameEditor.calloutPaddingX
        anchors.topMargin: Theme.gameEditor.calloutPaddingY
        anchors.bottomMargin: Theme.gameEditor.calloutPaddingY
        spacing: Theme.gameEditor.calloutGap

        Icon {
            Layout.alignment: Qt.AlignTop
            path: root.note ? Icons.informationLine : root.safe ? Icons.shieldCheckLine : Icons.alertTriangleLine
            size: Theme.controls.iconSize
            color: root.tint
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            textFormat: Text.StyledText
            color: root.note ? Theme.gameEditor.calloutNoteText : root.safe ? Theme.gameEditor.calloutSafeText : Theme.gameEditor.calloutWarningText
            text: (root.heldLead === "" ? "" : "<font color=\"" + Theme.gameEditor.calloutStrongColor + "\"><b>"
                   + root.escaped(root.heldLead) + "</b></font> ") + root.escaped(root.heldText)
        }
    }
}
