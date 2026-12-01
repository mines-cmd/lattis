pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // As Library.prefixBatch's finished() gives it.
    required property var outcome
    property var openRows: ({}) // the skipped games showing their details, by id

    signal message(string text)

    readonly property var moved: outcome.moved
    readonly property var skipped: outcome.skipped
    readonly property var leftovers: outcome.left
    readonly property string cancelledText: !outcome.cancelled ? ""
        : moved.length === 0 ? qsTr("No prefixes were moved before you cancelled.")
        : moved.length === 1
          ? qsTr("1 prefix was moved before you cancelled: %1. The others are still where they were.").arg(names(moved))
          : qsTr("%1 prefixes were moved before you cancelled: %2. The others are still where they were.")
                .arg(moved.length).arg(names(moved))

    spacing: Theme.gameEditor.prefixResultSpacing

    onOutcomeChanged: openRows = ({})

    function names(rows) {
        const titles = rows.map(r => r.title)
        return titles.length < 2 ? titles.join("")
            : qsTr("%1 and %2").arg(titles.slice(0, -1).join(", ")).arg(titles[titles.length - 1])
    }

    function toggle(id) {
        const next = Object.assign({}, openRows)
        next[id] = !next[id]
        openRows = next
    }

    function openFolder(path) {
        const error = GameRunner.openPath(path)
        if (error !== "")
            message(error)
    }

    // Everything the rows leave out, for a bug report.
    function details(title) {
        const parts = [title]
        if (cancelledText !== "")
            parts.push(cancelledText)
        if (skipped.length > 0) {
            parts.push(skipped.length === 1
                ? qsTr("This one wasn't moved. Its prefix is still where it was, and its setting didn't change:")
                : qsTr("These weren't moved. Their prefixes are still where they were, and their settings didn't change:"))
            for (const row of skipped)
                parts.push([row.title, row.why, row.from].filter(line => line !== "").join("\n"))
        }
        if (leftovers.length > 0) {
            parts.push(qsTr("The games use their new folders. These old ones couldn't go to the trash, so they're still here:"))
            for (const row of leftovers)
                parts.push(row.title + "\n" + row.path)
        }
        return parts.join("\n\n")
    }

    component Legend: RowLayout {
        id: legend
        required property color dot
        required property int count
        required property string text

        spacing: 0

        Rectangle {
            Layout.rightMargin: Theme.gameEditor.labelSpacing
            implicitWidth: Theme.gameEditor.prefixResultDotSize
            implicitHeight: Theme.gameEditor.prefixResultDotSize
            radius: Theme.radius.pill
            color: legend.dot
        }
        Label {
            text: legend.count
            color: Theme.gameEditor.headingColor
            font.pixelSize: Theme.gameEditor.hintFontSize
            font.weight: Theme.font.emphasisWeight
        }
        Label {
            text: " " + legend.text
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.gameEditor.hintFontSize
        }
    }

    component Section: ColumnLayout {
        id: section
        required property string title
        required property int count
        required property string note
        default property alias rows: card.rows

        visible: count > 0
        Layout.fillWidth: true
        spacing: Theme.gameEditor.labelSpacing

        RowLayout {
            spacing: Theme.layout.spacing

            CaptionLabel {
                Layout.alignment: Qt.AlignBaseline
                text: section.title
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
            }
            Label {
                Layout.alignment: Qt.AlignBaseline
                text: section.count
                color: Theme.gameEditor.hintColor
                font.pixelSize: Theme.gameEditor.hintFontSize
            }
        }
        DialogHint {
            indented: false
            Layout.preferredWidth: 0
            text: section.note
        }
        RowCard {
            id: card
            padding: Theme.layout.spacingSmall
            radius: Theme.gameEditor.prefixResultBoxRadius
            fill: "transparent"
            fillEnd: "transparent"
            border.color: Theme.gameEditor.prefixResultBoxBorder
            border.width: Theme.gameEditor.borderWidth
        }
    }

    component RowBackground: Rectangle {
        property bool lit: false

        radius: Theme.gameEditor.prefixResultRowRadius
        color: lit ? Theme.gameEditor.prefixResultRowHover : "transparent"
        Behavior on color { enabled: Motion.fades; MotionColor {} }
    }

    component RowTitle: PlainLabel {
        color: Theme.gameEditor.headingColor
        font.weight: Theme.font.emphasisWeight
        elide: Text.ElideRight
    }

    component DetailKey: DialogHint {
        indented: false
        Layout.fillWidth: false
        Layout.alignment: Qt.AlignBaseline
        wrapMode: Text.NoWrap
        textFormat: Text.PlainText
    }

    component DetailPath: DialogPathHint {
        indented: false
        Layout.preferredWidth: 0
        Layout.alignment: Qt.AlignBaseline
        textFormat: Text.PlainText
        color: Theme.gameEditor.headingColor
    }

    component SkippedRow: ColumnLayout {
        id: skippedRow
        required property var modelData
        readonly property bool open: root.openRows[modelData.id] === true
        // An error that names no file is told as the whole sentence.
        readonly property bool namesFile: modelData.file !== ""

        Layout.fillWidth: true
        spacing: 0

        AbstractButton {
            id: header
            Layout.fillWidth: true
            implicitHeight: Theme.gameEditor.prefixResultRowHeight
            leftPadding: Theme.gameEditor.prefixResultRowSpacing
            rightPadding: Theme.layout.spacing
            hoverEnabled: true
            Accessible.name: skippedRow.modelData.title + ", " + skippedRow.modelData.reason
            onClicked: root.toggle(skippedRow.modelData.id)
            Keys.onReturnPressed: clicked()
            Keys.onEnterPressed: clicked()

            HoverHandler { cursorShape: Qt.PointingHandCursor }

            background: RowBackground {
                lit: header.hovered

                PopoverFocusRing {
                    control: header
                    radius: Theme.gameEditor.prefixResultRowRadius + 3
                }
            }

            contentItem: RowLayout {
                spacing: Theme.gameEditor.prefixResultRowSpacing

                Icon {
                    path: Icons.chevronRight
                    size: Theme.gameEditor.prefixResultSmallIconSize
                    color: Theme.gameEditor.hintColor
                    rotation: skippedRow.open ? 90 : 0
                    Behavior on rotation {
                        id: turn
                        enabled: Motion.on
                        MotionNumber {
                            duration: Motion.duration(turn.targetValue > 0 ? Theme.gameEditor.prefixResultOpenDuration
                                                                          : Theme.gameEditor.prefixResultCloseDuration)
                        }
                    }
                }
                RowTitle {
                    Layout.fillWidth: true
                    text: skippedRow.modelData.title
                }
                Icon {
                    path: Icons.alertTriangleLine
                    size: Theme.gameEditor.prefixResultWarningIconSize
                    color: Theme.gameEditor.warningColor
                }
                PlainLabel {
                    Layout.maximumWidth: header.width / 2
                    text: skippedRow.modelData.reason
                    elide: Text.ElideRight
                    color: Theme.gameEditor.warningColor
                    font.pixelSize: Theme.gameEditor.hintFontSize
                }
            }
        }

        Unfold {
            Layout.fillWidth: true
            open: skippedRow.open
            openDuration: Motion.duration(Theme.gameEditor.prefixResultOpenDuration)
            closeDuration: Motion.duration(Theme.gameEditor.prefixResultCloseDuration)
            leftPadding: Theme.gameEditor.prefixResultRowSpacing * 2 + Theme.gameEditor.prefixResultSmallIconSize
                         + Theme.layout.ringWidth
            bottomPadding: Theme.layout.spacingSmall

            lazyContent: Item {
                implicitHeight: grid.implicitHeight + 2 * Theme.layout.spacing

                Rectangle {
                    width: Theme.layout.ringWidth
                    height: parent.height
                    color: Theme.gameEditor.warningColor
                    opacity: Theme.gameEditor.prefixResultDetailBarOpacity
                }
                GridLayout {
                    id: grid
                    anchors.fill: parent
                    anchors.topMargin: Theme.layout.spacing
                    anchors.bottomMargin: Theme.layout.spacing
                    anchors.leftMargin: Theme.layout.ringWidth + Theme.gameEditor.prefixResultRowSpacing
                    anchors.rightMargin: Theme.gameEditor.prefixResultRowSpacing
                    columns: 2
                    columnSpacing: Theme.gameEditor.rowSpacing
                    rowSpacing: Theme.layout.spacingSmall

                    DetailKey {
                        text: skippedRow.namesFile ? skippedRow.modelData.action : qsTr("Error")
                    }
                    DetailPath {
                        visible: skippedRow.namesFile
                        text: skippedRow.modelData.file
                    }
                    DialogHint {
                        visible: !skippedRow.namesFile
                        indented: false
                        Layout.preferredWidth: 0
                        Layout.alignment: Qt.AlignBaseline
                        textFormat: Text.PlainText
                        color: Theme.gameEditor.headingColor
                        text: skippedRow.modelData.why
                    }
                    DetailKey {
                        visible: skippedRow.modelData.from !== ""
                        text: qsTr("Prefix")
                    }
                    DetailPath {
                        visible: skippedRow.modelData.from !== ""
                        text: skippedRow.modelData.from
                    }
                    SettingsButton {
                        visible: skippedRow.modelData.from !== ""
                        Layout.column: 1
                        Layout.row: 2
                        Layout.topMargin: Theme.layout.spacingSmall
                        implicitHeight: Theme.gameEditor.prefixResultButtonSize
                        leftPadding: Theme.gameEditor.prefixResultRowSpacing
                        rightPadding: Theme.gameEditor.prefixResultRowSpacing
                        font.pixelSize: Theme.gameEditor.hintFontSize
                        iconPath: Icons.openExternal
                        iconSize: Theme.gameEditor.prefixResultSmallIconSize
                        iconSpacing: Theme.gameEditor.labelSpacing
                        text: qsTr("Open prefix")
                        onClicked: root.openFolder(skippedRow.modelData.from)
                    }
                }
            }
        }
    }

    component LeftRow: Item {
        id: leftRow
        required property var modelData

        Layout.fillWidth: true
        implicitHeight: Theme.gameEditor.prefixResultRowHeight

        HoverHandler { id: rowHover }

        RowBackground {
            anchors.fill: parent
            lit: rowHover.hovered
        }
        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: Theme.gameEditor.prefixResultRowSpacing
            anchors.rightMargin: Theme.layout.spacing
            spacing: Theme.gameEditor.prefixResultRowSpacing

            Icon {
                path: Icons.folder
                size: Theme.gameEditor.prefixResultIconSize
                color: Theme.gameEditor.hintColor
            }
            RowTitle {
                Layout.maximumWidth: leftRow.width / 2
                text: leftRow.modelData.title
            }
            DialogPathHint {
                indented: false
                Layout.preferredWidth: 0
                horizontalAlignment: Text.AlignRight
                wrapMode: Text.NoWrap
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                text: leftRow.modelData.path

                HoverHandler { id: pathHover }
                ToolTip.visible: pathHover.hovered
                ToolTip.delay: Theme.tooltip.delay
                ToolTip.text: leftRow.modelData.path
            }
            IconButton {
                id: openButton
                activeFocusOnTab: true
                implicitWidth: Theme.gameEditor.prefixResultButtonSize
                implicitHeight: Theme.gameEditor.prefixResultButtonSize
                radius: Theme.gameEditor.prefixResultRowRadius
                fill: hovered ? Theme.gameEditor.prefixResultButtonHover : "transparent"
                fillEnd: fill
                border.width: 0
                icon: Icons.openExternal
                iconSize: Theme.gameEditor.prefixResultIconSize
                iconColor: hovered || activeFocus ? Theme.gameEditor.headingColor : Theme.gameEditor.hintColor
                tip: qsTr("Open in the file manager")
                Accessible.name: tip
                onClicked: root.openFolder(leftRow.modelData.path)
            }
        }
    }

    Label {
        visible: text !== ""
        Layout.fillWidth: true
        Layout.preferredWidth: 0
        wrapMode: Text.WordWrap
        textFormat: Text.PlainText
        color: Theme.gameEditor.labelColor
        text: root.cancelledText
    }

    // One piece per game.
    ColumnLayout {
        id: tally
        readonly property int total: root.moved.length + root.skipped.length

        visible: !root.outcome.cancelled && root.skipped.length > 0
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Row {
            id: bar
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.gameEditor.prefixResultBarHeight
            // A very long batch gives up its gaps before its pieces.
            spacing: Math.min(Theme.gameEditor.prefixResultBarGap, width / Math.max(1, 2 * tally.total))

            Repeater {
                model: tally.total

                Rectangle {
                    required property int index

                    width: (bar.width - (tally.total - 1) * bar.spacing) / tally.total
                    height: bar.height
                    radius: Theme.radius.pill
                    color: index < root.moved.length ? Theme.gameEditor.prefixMovedColor : Theme.gameEditor.warningColor
                }
            }
        }
        RowLayout {
            spacing: Theme.gameEditor.prefixResultSpacing

            Legend {
                dot: Theme.gameEditor.prefixMovedColor
                count: root.moved.length
                text: qsTr("moved")
            }
            Legend {
                dot: Theme.gameEditor.warningColor
                count: root.skipped.length
                text: qsTr("not moved")
            }
        }
    }

    Flickable {
        id: results
        visible: root.skipped.length > 0 || root.leftovers.length > 0
        Layout.fillWidth: true
        // The title, bar and footer around it take about eight rows of fields, so a low window keeps them in view.
        Layout.preferredHeight: Math.min(contentHeight,
                                         Math.max(3 * Theme.gameEditor.prefixResultRowHeight,
                                                  (root.Window.window?.height ?? 0) - 8 * Theme.controls.inputHeight))
        contentHeight: sections.implicitHeight
        clip: interactive
        interactive: contentHeight > height + 0.5
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: SettingsScrollBar { id: resultsBar; trackless: true }

        ColumnLayout {
            id: sections
            width: results.width - (resultsBar.shown ? resultsBar.reserve : 0)
            spacing: Theme.gameEditor.prefixResultSpacing

            Section {
                title: qsTr("Not moved")
                count: root.skipped.length
                note: qsTr("Still where they were, settings unchanged.")

                Repeater {
                    model: root.skipped
                    SkippedRow {}
                }
            }
            Section {
                title: qsTr("Old folders left")
                count: root.leftovers.length
                note: qsTr("The games use their new folders. The trash refused these, so delete them when you like.")

                Repeater {
                    model: root.leftovers
                    LeftRow {}
                }
            }
        }
    }
}
