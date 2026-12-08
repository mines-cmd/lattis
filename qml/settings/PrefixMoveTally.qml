pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // One per game, in the order they run: "moved", "skipped", "current" or "waiting"; before the move,
    // one per ticked game: "ticked", or "short" when there's no room for them.
    property var gameStates: []
    property real fraction: 0 // of the current one
    property bool stopping: false
    property int at // the current one, from 1; 0 = none to tell
    property string bytes // at the right
    property bool warns: false // that one is a warning

    // Before the move the legend tells what is ticked.
    property bool selecting: false
    property string size
    property string note
    property bool animated: false

    readonly property int movedCount: gameStates.filter(s => s === "moved").length
    readonly property int skippedCount: gameStates.filter(s => s === "skipped").length

    spacing: Theme.layout.spacing

    component LegendText: Label {
        color: Theme.gameEditor.hintColor
        font.pixelSize: Theme.gameEditor.hintFontSize
        font.features: { "tnum": 1 }
    }

    component Legend: RowLayout {
        id: legend
        property color dot: "transparent"
        required property int count
        required property string text

        spacing: 0

        Rectangle {
            visible: legend.dot.a > 0
            Layout.rightMargin: Theme.gameEditor.labelSpacing
            implicitWidth: Theme.gameEditor.prefixResultDotSize
            implicitHeight: Theme.gameEditor.prefixResultDotSize
            radius: Theme.radius.pill
            color: legend.dot
        }
        LegendText {
            text: legend.count
            color: Theme.gameEditor.headingColor
            font.weight: Theme.font.emphasisWeight
        }
        LegendText { text: " " + legend.text }
    }

    // One piece per game. A piece added or dropped grows or shrinks while the others make room.
    Row {
        id: bar
        property real count: root.gameStates.length
        readonly property int pieces: Math.ceil(count - 0.001)
        readonly property real unit: count > 0 ? (width - Math.max(0, pieces - 1) * spacing) / count : 0

        Layout.fillWidth: true
        Layout.preferredHeight: Theme.gameEditor.prefixResultBarHeight
        // A very long batch gives up its gaps before its pieces.
        spacing: Math.min(Theme.gameEditor.prefixResultBarGap, width / Math.max(1, 2 * pieces))

        Behavior on count {
            enabled: root.animated && Motion.on
            MotionNumber { duration: Motion.duration(Theme.gameEditor.prefixSelectPieceDuration) }
        }

        Repeater {
            model: bar.pieces

            Rectangle {
                id: piece
                required property int index
                readonly property string what: root.gameStates[index] ?? root.gameStates[root.gameStates.length - 1] ?? "ticked"
                readonly property real part: Math.max(0, Math.min(1, bar.count - index))
                readonly property real strength: what === "ticked" ? Theme.gameEditor.prefixSelectPieceOpacity
                    : what === "short" ? Theme.gameEditor.prefixSelectShortOpacity
                    : what === "current" && root.stopping ? Theme.gameEditor.prefixProgressStoppingOpacity : 1

                width: bar.unit * part
                height: bar.height
                radius: Theme.radius.pill
                opacity: strength * part
                color: what === "moved" ? Theme.gameEditor.prefixMovedColor
                     : what === "skipped" || what === "short" ? Theme.gameEditor.warningColor
                     : what === "ticked" ? Theme.gameEditor.prefixProgressFill : Theme.gameEditor.prefixProgressEmpty

                Rectangle {
                    id: fill
                    readonly property bool now: piece.what === "current"

                    visible: now && width > 0
                    // Empty until the piece is the current one, or it would shrink from the last game's fill.
                    width: now ? piece.width * Math.max(0, Math.min(1, root.fraction)) : 0
                    height: piece.height
                    radius: piece.radius
                    color: Theme.gameEditor.prefixProgressFill

                    Behavior on width { enabled: Motion.on && fill.now; MotionNumber {} }
                }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.gameEditor.prefixResultSpacing

        Legend {
            visible: root.selecting
            count: root.gameStates.length
            text: root.gameStates.length === 1 ? qsTr("game") : qsTr("games")
        }
        LegendText {
            visible: root.selecting && text !== ""
            text: root.size
            color: Theme.gameEditor.headingColor
            font.weight: Theme.font.emphasisWeight
        }
        LegendText {
            visible: root.selecting && text !== ""
            text: root.note
        }
        Legend {
            visible: !root.selecting
            dot: Theme.gameEditor.prefixMovedColor
            count: root.movedCount
            text: qsTr("moved")
        }
        Legend {
            visible: root.skippedCount > 0
            dot: Theme.gameEditor.warningColor
            count: root.skippedCount
            text: qsTr("not moved")
        }
        Legend {
            visible: root.at > 0
            dot: Theme.gameEditor.prefixProgressFill
            count: root.at
            text: qsTr("of %1").arg(root.gameStates.length)
        }
        Item { Layout.fillWidth: true }
        LegendText {
            visible: text !== ""
            text: root.bytes
            color: root.warns ? Theme.gameEditor.warningColor : Theme.gameEditor.hintColor
        }
    }
}
