pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

Rectangle {
    id: root

    property var choices: []
    property string current
    property string accessibleName
    property bool tabStops: false

    signal picked(string id)

    readonly property real inset: Theme.layout.spacing / 2 + Theme.iconButton.borderWidth

    // Measured by the probes rather than bound: itemAt() isn't a dependency (made by an asynchronous Loader,
    // the count changes before the labels exist), and reading a label's implicitWidth in the binding can
    // change it mid-evaluation, a binding loop.
    property real widestLabel: 0
    // Every segment as wide as the widest bold label, so checking one doesn't resize it.
    readonly property real segmentWidth: widestLabel + 4 * Theme.layout.spacing

    function measure() {
        let widest = 0
        for (let i = 0; i < probes.count; ++i)
            widest = Math.max(widest, probes.itemAt(i)?.implicitWidth ?? 0)
        widestLabel = widest
    }

    implicitWidth: root.choices.length * segmentWidth + 2 * inset
    implicitHeight: Theme.layout.toolbarHeight
    radius: Theme.iconButton.radius
    color: Theme.segmented.background
    border.color: Theme.iconButton.border
    border.width: Theme.iconButton.borderWidth
    Accessible.role: Accessible.RadioButton
    Accessible.name: accessibleName

    Repeater {
        id: probes
        model: root.choices
        Label {
            required property var modelData
            visible: false
            text: modelData.text
            font.weight: Theme.font.emphasisWeight
            Component.onCompleted: Qt.callLater(root.measure)
            onImplicitWidthChanged: Qt.callLater(root.measure)
        }
    }

    // It springs in segments, not pixels, so a resize moves it without a bounce; hence the fine epsilon.
    Rectangle {
        readonly property int index: root.choices.findIndex(c => c.id === root.current)
        property real place: index

        visible: index >= 0 && root.choices.length > 0
        width: root.choices.length > 0 ? row.width / root.choices.length : 0
        x: row.x + place * width
        y: row.y
        height: row.height
        radius: Theme.segmented.checkedRadius
        color: Qt.alpha(Theme.segmented.checkedBackground, Theme.segmented.checkedOpacity)
        border.color: Qt.alpha(Theme.segmented.checkedText, 0.35)
        border.width: Theme.iconButton.borderWidth

        Behavior on place { enabled: Motion.on; MotionSpring { epsilon: 0.001 } }
    }

    RowLayout {
        id: row
        anchors.fill: parent
        anchors.margins: root.inset
        spacing: 0

        Repeater {
            model: root.choices

            Item {
                id: segment
                required property var modelData
                readonly property bool checked: root.current === modelData.id
                readonly property bool pickable: modelData.enabled ?? true

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.segmentWidth
                opacity: pickable ? 1 : Theme.segmented.disabledOpacity
                // The mouse never focuses a segment, so focus is always the keyboard's.
                activeFocusOnTab: root.tabStops && pickable
                Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Space
                Keys.onSpacePressed: root.picked(modelData.id)

                PopoverFocusRing {
                    radius: Theme.segmented.checkedRadius + 3
                    visible: segment.activeFocus
                }

                Label {
                    id: segmentLabel
                    anchors.centerIn: parent
                    // Narrower than its text only where the toggle is given less than its own width.
                    width: Math.min(implicitWidth, Math.max(0, segment.width - 2 * Theme.layout.spacingSmall))
                    // Only then: eliding draws text that fits a shade differently.
                    elide: width < implicitWidth ? Text.ElideRight : Text.ElideNone
                    text: segment.modelData.text
                    color: segment.checked ? Qt.lighter(Theme.segmented.checkedText, Theme.segmented.lightBrightness)
                                           : segmentMouse.containsMouse ? Theme.palette.text : Theme.segmented.text
                    font.weight: segment.checked ? Theme.font.emphasisWeight : Font.Normal
                }
                MouseArea {
                    id: segmentMouse
                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: segment.pickable ? Qt.PointingHandCursor : Qt.ArrowCursor
                    onClicked: if (segment.pickable) root.picked(segment.modelData.id)
                    readonly property string tip: segment.modelData.tip ?? ""
                    ToolTip.visible: (containsMouse || segment.activeFocus) && (tip !== "" || segmentLabel.truncated)
                    ToolTip.delay: Theme.tooltip.delay
                    ToolTip.text: tip !== "" ? tip : segment.modelData.text
                }
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.text
                Accessible.checked: checked
            }
        }
    }
}
