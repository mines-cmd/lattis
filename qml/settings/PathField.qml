pragma ComponentBehavior: Bound
import QtCore
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    property string path
    // What editing starts from, where that is less than what the box shows.
    property string editPath: path
    property string missingText
    property color missingColor: Theme.controls.descriptionColor
    property int fontSize: Theme.controls.pathFontSize
    property bool copyable: true
    property string copyTip: qsTr("Copy the full path")
    // Can be more than `path`: an empty editable box offers to copy this.
    property string copyValue: path
    property bool editable: false
    property string kind: "folder"
    property bool mayBeMissing: false
    // Cuts the front of a long path, never its last two folders (the ones that name it).
    property bool keepTail: false
    // At the left inside the box (an Icons path), and a muted note at the right (a size).
    property string iconPath
    property string trailingText
    // A pill at the right inside the box saying where the path came from.
    property string badge
    property color badgeTint: Theme.controls.descriptionColor
    // The folders before the last two are drawn in the muted color (needs `keepTail`).
    property bool dimLead: false
    // A close button after the copy button; `removed()` is its click.
    property bool removable: false
    property string removeTip: qsTr("Remove")
    // A folder button inside the box, after the copy button; `pickRequested()` is its click.
    property bool pickable: false
    property string pickTip: qsTr("Choose a folder")
    // The line before the copy button.
    property bool divider: true
    // The buttons at the right sit at `controls.skipped_opacity` until the pointer is over the box.
    property bool faintTools: false
    default property alias actions: row.data

    spacing: Theme.layout.spacingSmall

    signal copied()
    signal committed(string path)
    signal removed()
    signal pickRequested()

    property bool editing: false
    readonly property alias text: field.text
    property string error
    // Set while focus goes back to the box after Enter or Esc, so that it doesn't start editing again.
    property bool holding: false

    function edit() {
        if (!editable || !enabled)
            return
        if (!editing) {
            field.text = editPath
            editing = true
        }
        field.forceActiveFocus()
        field.selectAll()
    }

    function revert() {
        editing = false
        error = ""
        field.text = editPath
    }

    // For a Save that must not drop what was typed: commits it, and returns false if it was rejected.
    function keep() {
        if (!editing || field.text === editPath)
            return true
        commit(false)
        return error === ""
    }

    function leaveField() {
        holding = true
        if (path !== "")
            box.forceActiveFocus()
        else
            root.forceActiveFocus()
        holding = false
    }

    function commit(refocus) {
        if (!editing)
            return
        // Untouched text is not checked: tabbing past a path that has gone missing must not complain,
        // nor pin a path that was found automatically.
        const result = field.text === editPath ? { path: "", error: "" }
                                           : PathInput.check(field.text, kind, mayBeMissing)
        if (result.error !== "") {
            error = result.error
            return
        }
        revert()
        if (refocus)
            leaveField()
        if (result.path !== "" && result.path !== editPath)
            committed(result.path)
    }

    onEditPathChanged: revert()

    readonly property string home: StandardPaths.writableLocation(StandardPaths.HomeLocation)
                                       .toString().replace(/^file:\/\//, "")
    readonly property string shownPath: path.startsWith(home + "/") ? "~" + path.slice(home.length) : path

    component CopyButton: AbstractButton {
        id: copyButton
        property bool copied: false
        readonly property string tip: root.copyTip
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        ToolTip.visible: hovered
        ToolTip.delay: Theme.tooltip.delay
        ToolTip.text: copied ? qsTr("Copied") : tip
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: null
        property bool copyShown: true
        property bool markShown: false
        onCopiedChanged: {
            if (copied) copyShown = false
            else markShown = false
            handoff.interval = Motion.duration(Motion.speedMs("normal"))
            handoff.restart()
        }
        Timer {
            id: handoff
            onTriggered: {
                if (copyButton.copied) copyButton.markShown = true
                else copyButton.copyShown = true
            }
        }
        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                path: Icons.copy
                layered: true
                size: Theme.controls.iconSize
                color: copyButton.hovered ? Theme.controls.inputText
                                          : Theme.controls.descriptionColor
                opacity: copyButton.copyShown ? 1 : 0

                Behavior on color { enabled: Motion.fades; MotionColor {} }
                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true; speed: "normal" } }
            }
            MarkPop {
                anchors.centerIn: parent
                width: Theme.controls.iconSize
                height: width
                shown: copyButton.markShown
                speed: "normal"
                popSpeed: "normal"
                hiddenScale: 0
                overshoot: Theme.motion.markOvershoot * 2

                Icon {
                    anchors.fill: parent
                    path: Icons.check
                    size: Theme.controls.iconSize
                    color: Theme.controls.inputText
                }
            }
        }
        onClicked: {
            clipboard.text = root.copyValue
            clipboard.selectAll()
            clipboard.copy()
            copied = true
            copiedTimer.restart()
            root.copied()
        }
        // Copies through a hidden text field: QML has no clipboard API of its own.
        TextEdit {
            id: clipboard
            visible: false
        }
        Timer {
            id: copiedTimer
            interval: 1500
            onTriggered: copyButton.copied = false
        }
    }

    component RemoveButton: AbstractButton {
        id: removeButton
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        ToolTip.visible: hovered
        ToolTip.delay: Theme.tooltip.delay
        ToolTip.text: root.removeTip
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: null
        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                path: Icons.close
                layered: true
                size: Theme.controls.iconSize
                color: removeButton.hovered ? Theme.controls.inputText : Theme.controls.descriptionColor

                Behavior on color { enabled: Motion.fades; MotionColor {} }
            }
        }
        onClicked: root.removed()
    }

    component PickButton: AbstractButton {
        id: pickButton
        hoverEnabled: true
        focusPolicy: Qt.NoFocus
        ToolTip.visible: hovered
        ToolTip.delay: Theme.tooltip.delay
        ToolTip.text: root.pickTip
        HoverHandler { cursorShape: Qt.PointingHandCursor }
        background: null
        contentItem: Item {
            Icon {
                anchors.centerIn: parent
                path: Icons.folder
                layered: true
                size: Theme.controls.iconSize
                color: pickButton.hovered ? Theme.controls.inputText : Theme.controls.descriptionColor

                Behavior on color { enabled: Motion.fades; MotionColor {} }
            }
        }
        onClicked: root.pickRequested()
    }

    // Assigned by name: unnamed children would go to the caller's actions.
    children: [
        RowLayout {
            id: row
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Item {
                Layout.fillWidth: true
                implicitHeight: Theme.controls.inputHeight

                SettingsTextField {
                    id: field
                    anchors.fill: parent
                    visible: root.editable && (root.editing || root.path === "")
                    leftPadding: Theme.layout.spacing + Theme.controls.inputBorderWidth
                                 + (root.iconPath !== "" ? Theme.controls.iconSize + Theme.layout.spacing : 0)
                    placeholderText: root.missingText
                    placeholderColor: root.missingColor
                    invalid: root.error !== ""
                    font.family: text === "" ? Theme.font.family : Theme.font.monoFamily
                    font.pixelSize: text === "" ? Theme.font.size : root.fontSize
                    rightPadding: emptyCopy.visible ? emptyCopy.width : leftPadding

                    onActiveFocusChanged: {
                        if (activeFocus)
                            root.editing = true
                        else if (focusReason !== Qt.PopupFocusReason && focusReason !== Qt.ActiveWindowFocusReason)
                            root.commit(false)
                    }
                    onTextEdited: {
                        // An empty box can keep the focus past a commit, which ended the edit.
                        root.editing = true
                        root.error = ""
                    }
                    Keys.onReturnPressed: root.commit(true)
                    Keys.onEnterPressed: root.commit(true)
                    // Both: without the override, a dialog around the box closes on Esc.
                    Keys.onShortcutOverride: event => event.accepted = event.key === Qt.Key_Escape
                    Keys.onEscapePressed: {
                        root.revert()
                        root.leaveField()
                    }

                    Icon {
                        visible: root.iconPath !== ""
                        x: Theme.layout.spacing + Theme.controls.inputBorderWidth
                        anchors.verticalCenter: parent.verticalCenter
                        path: root.iconPath
                        size: Theme.controls.iconSize
                        color: Theme.controls.descriptionColor
                    }

                    Row {
                        id: emptyCopy
                        readonly property bool showCopy: root.copyable && field.text === "" && root.copyValue !== ""
                        visible: root.path === "" && (showCopy || root.pickable)
                        anchors.right: parent.right
                        height: parent.height

                        Rectangle {
                            visible: emptyCopy.showCopy
                            anchors.verticalCenter: parent.verticalCenter
                            width: Math.max(1, Theme.controls.inputBorderWidth)
                            height: parent.height / 2
                            color: Theme.controls.inputBorder
                        }
                        CopyButton {
                            visible: emptyCopy.showCopy
                            width: height
                            height: parent.height
                        }
                        PickButton {
                            visible: root.pickable
                            width: height
                            height: parent.height
                        }
                    }
                }

                Rectangle {
                    id: box
                    anchors.fill: parent
                    visible: !field.visible && root.path !== ""
                    radius: Theme.controls.inputRadius
                    color: Theme.controls.inputBackground
                    border.color: activeFocus ? Theme.controls.inputBorderFocus : Theme.controls.inputBorder
                    border.width: activeFocus ? Theme.controls.inputBorderFocusWidth : Theme.controls.inputBorderWidth
                    activeFocusOnTab: root.editable
                    readonly property real toolsOpacity: root.faintTools && !boxHover.hovered ? Theme.controls.skippedOpacity : 1
                    onActiveFocusChanged: if (activeFocus && !root.holding) root.edit()
                    Keys.onReturnPressed: root.edit()
                    Keys.onEnterPressed: root.edit()
                    Keys.onSpacePressed: root.edit()

                    HoverHandler { id: boxHover }
                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Theme.layout.spacing
                        anchors.margins: box.border.width
                        spacing: 0

                        Icon {
                            visible: root.iconPath !== ""
                            Layout.rightMargin: Theme.layout.spacing
                            path: root.iconPath
                            size: Theme.controls.iconSize
                            color: Theme.controls.descriptionColor
                        }
                        TailPath {
                            id: keptPath
                            visible: root.keepTail
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.rightMargin: Theme.layout.spacing
                            text: root.shownPath
                            pixelSize: root.fontSize
                            headColor: root.dimLead ? Theme.controls.descriptionColor : color

                            HoverHandler { id: keptHover }
                            ToolTip.visible: keptHover.hovered && keptPath.truncated
                            ToolTip.delay: Theme.tooltip.delay
                            ToolTip.text: root.path

                            MouseArea {
                                anchors.fill: parent
                                enabled: root.editable
                                visible: root.editable
                                cursorShape: Qt.IBeamCursor
                                onClicked: root.edit()
                            }
                        }
                        Label {
                            id: pathLabel
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.rightMargin: Theme.layout.spacing
                            verticalAlignment: Text.AlignVCenter
                            visible: !root.keepTail
                            text: root.shownPath
                            color: Theme.controls.inputText
                            font.family: Theme.font.monoFamily
                            font.pixelSize: root.fontSize
                            elide: Text.ElideMiddle

                            HoverHandler { id: pathHover }
                            ToolTip.visible: pathHover.hovered && pathLabel.truncated
                            ToolTip.delay: Theme.tooltip.delay
                            ToolTip.text: root.path

                            // A MouseArea, not a TapHandler: the Settings window takes the focus back from a
                            // tap on anything it counts as empty space.
                            MouseArea {
                                anchors.fill: parent
                                enabled: root.editable
                                visible: root.editable
                                cursorShape: Qt.IBeamCursor
                                onClicked: root.edit()
                            }
                        }
                        Label {
                            visible: root.trailingText !== ""
                            Layout.rightMargin: Theme.layout.spacing
                            text: root.trailingText
                            color: Theme.controls.descriptionColor
                            font.pixelSize: Theme.controls.descriptionFontSize
                        }
                        StatusPill {
                            visible: root.badge !== ""
                            Layout.rightMargin: Theme.layout.spacing
                            text: root.badge
                            tint: root.badgeTint
                        }
                        Rectangle {
                            visible: root.copyable && root.divider
                            Layout.preferredWidth: Math.max(1, Theme.controls.inputBorderWidth)
                            Layout.preferredHeight: box.height / 2
                            color: Theme.controls.inputBorder
                        }
                        CopyButton {
                            visible: root.copyable
                            Layout.fillHeight: true
                            Layout.preferredWidth: box.height
                            opacity: box.toolsOpacity

                            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                        }
                        PickButton {
                            visible: root.pickable
                            Layout.fillHeight: true
                            Layout.preferredWidth: box.height
                            opacity: box.toolsOpacity

                            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                        }
                        RemoveButton {
                            visible: root.removable
                            Layout.fillHeight: true
                            Layout.preferredWidth: box.height
                            opacity: box.toolsOpacity

                            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                        }
                    }
                }
                Label {
                    anchors.fill: parent
                    visible: !root.editable && root.path === ""
                    verticalAlignment: Text.AlignVCenter
                    text: root.missingText
                    color: root.missingColor
                }
            }
        },
        PlainLabel {
            visible: root.error !== ""
            Layout.fillWidth: true
            text: root.error
            color: Theme.controls.problemsText
            font.pixelSize: Theme.controls.descriptionFontSize
            wrapMode: Text.WordWrap
        }
    ]
}
