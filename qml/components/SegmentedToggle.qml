pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
Rectangle {
    id: root

    property var choices: []
    property string current
    property string accessibleName
    property bool tabStops: false
    // Segments as wide as their own label plus this much on each side; 0 gives them all the widest one's width.
    property real labelPadding: 0
    // The indicator eases to the picked segment instead of springing, and the labels fade to their colors.
    property bool slides: false
    property bool outlined: true
    property color trackColor: Frosting.on(root) ? Theme.frost.control : Theme.segmented.background
    property real inset: Theme.layout.spacing / 2 + Theme.iconButton.borderWidth

    signal picked(string id)

    // Measured by the probes rather than bound: itemAt() isn't a dependency (made by an asynchronous Loader,
    // the count changes before the labels exist), and reading a label's implicitWidth in the binding can
    // change it mid-evaluation, a binding loop.
    property var labelWidths: []
    readonly property real widestLabel: labelWidths.reduce((a, b) => Math.max(a, b), 0)
    // Every segment as wide as the widest bold label, so checking one doesn't resize it.
    readonly property real segmentWidth: widestLabel + 4 * Theme.layout.spacing
    readonly property var segmentWidths: choices.map((c, i) => labelPadding > 0 ? (labelWidths[i] ?? 0) + 2 * labelPadding
                                                                                : segmentWidth)

    function measure() {
        const widths = []
        for (let i = 0; i < probes.count; ++i)
            widths.push(probes.itemAt(i)?.implicitWidth ?? 0)
        labelWidths = widths
    }

    implicitWidth: segmentWidths.reduce((a, b) => a + b, 0) + 2 * inset
    implicitHeight: Theme.layout.toolbarHeight
    radius: Theme.iconButton.radius
    color: Qt.alpha(trackColor, trackColor.a * frost.tint)
    border.color: Theme.iconButton.border
    border.width: outlined ? Theme.iconButton.borderWidth : 0
    Accessible.role: Accessible.RadioButton
    Accessible.name: accessibleName

    CardFrost {
        id: frost
        radius: root.radius
        fill: root.trackColor
        borderWidth: root.border.width
    }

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

    // It moves in segments, not pixels, so a resize moves it without a bounce; hence the spring's fine epsilon.
    Rectangle {
        id: indicator

        readonly property int index: root.choices.findIndex(c => c.id === root.current)
        property real sprung: index
        property real slid: index
        readonly property real place: Math.max(0, root.slides ? slid : sprung)
        readonly property var widths: {
            const asked = root.segmentWidths.reduce((a, b) => a + b, 0)
            return root.segmentWidths.map(w => asked > 0 ? w * row.width / asked : 0)
        }
        // The place between two segments, and past the ends (a spring overshoots), in pixels.
        function between(values) {
            if (values.length < 2)
                return values[0] ?? 0
            const low = Math.max(0, Math.min(values.length - 2, Math.floor(place)))
            return values[low] + (place - low) * (values[low + 1] - values[low])
        }
        readonly property var starts: widths.map((w, i) => widths.slice(0, i).reduce((a, b) => a + b, 0))

        visible: index >= 0 && root.choices.length > 0
        width: between(widths)
        x: row.x + between(starts)
        y: row.y
        height: row.height
        radius: Theme.segmented.checkedRadius
        color: Qt.alpha(Theme.segmented.checkedBackground, Theme.segmented.checkedOpacity)
        border.color: Qt.alpha(Theme.segmented.checkedText, 0.35)
        border.width: root.outlined ? Theme.iconButton.borderWidth : 0

        Behavior on sprung { enabled: Motion.on; MotionSpring { epsilon: 0.001 } }
        Behavior on slid { enabled: Motion.on; MotionNumber { speed: "normal" } }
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
                required property int index
                readonly property bool checked: root.current === modelData.id
                readonly property bool pickable: modelData.enabled ?? true

                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: root.segmentWidths[index] ?? 0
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

                    Behavior on color { enabled: root.slides && Motion.fades; MotionColor {} }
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
