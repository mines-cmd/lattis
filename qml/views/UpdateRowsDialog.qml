pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
AppDialog {
    id: root

    // [{id, name, from, version, size, notes, url?, icon?}]: one is shown as plain notes, several as a list of rows. `icon`
    // is an image URL; a row without one shows the vector path `rowIcon(row)` gives.
    property var rows: []
    property string openId: ""
    // {status, progress, step, error} of a row: `status` is pending, waiting, active, failed, done or skipped.
    property var stateOf: id => ({ status: "pending", progress: -1, step: "", error: "" })
    // Replaces the versions and size under the title when there is one row.
    property string subtitle: ""
    property bool showNotes: true
    // Rows get a Skip this version button, and a skipped row Update anyway and Unskip.
    property bool canSkip: false
    // Only reads the notes: no Update, Skip or Try again on the rows, and the dialog's own footer says Close.
    property bool readOnly: false

    // The Release notes window: always a list, even of one row, and what `preface` holds comes before it.
    property bool notesWindow: false
    // Made above the list (inside what scrolls); `prefaceScroll` is how far the list has scrolled past its top.
    property Component preface: null
    // The heading over the list when there is a preface ("Other updates").
    property string listHeading: ""
    // The row the window was opened for: marked with an accent edge.
    property string focusId: ""
    // Kept clear above the row `scrollToRow` brings up, for what the preface pins (set by the preface).
    property real pinnedHeight: 0

    readonly property bool single: rows.length === 1 && !notesWindow
    readonly property real prefaceScroll: view.contentY - prefaceLoader.y
    readonly property var prefaceItem: prefaceLoader.item
    // Space the scroll bar would take while it is hidden: notes in the list pad their right side by it, so they keep one
    // width whether the list scrolls or not. Otherwise rewrapped notes change the height that decides whether it scrolls.
    readonly property real barSpace: view.scrolls ? 0 : bar.reserve
    property var rowIcon: row => ""

    signal updateRequested(string id)
    signal skipRequested(string id)
    signal unskipRequested(string id)
    // The ⋯ menu's "Go to <name>".
    signal goToRequested(var row)

    function kindName(row) {
        return row.kind === "emulator" ? qsTr("Emulator") : row.kind === "manager" ? qsTr("Mod manager")
             : row.kind === "game" ? qsTr("Game") : ""
    }

    // For the screenshot hooks.
    function scrollForScreenshot(y) {
        view.contentY = y
    }

    // Brings a row to the top of the list, under what the preface pins.
    function scrollToRow(id) {
        const index = rows.findIndex(r => r.id === id)
        const item = index >= 0 ? rowsRepeater.itemAt(index) : null
        if (!item)
            return
        const y = item.mapToItem(content, 0, 0).y - pinnedHeight - Theme.layout.spacing
        view.contentY = Math.max(0, Math.min(y, view.contentHeight - view.height))
    }

    // The one row's icon sits left of the title.
    header: single ? singleHeader : null

    Component {
        id: singleHeader

        RowLayout {
            spacing: Theme.layout.spacing

            GameIcon {
                source: root.rows[0].icon ?? ""
                title: root.rows[0].name
                glyph: root.rowIcon(root.rows[0])
                size: Theme.controls.iconSize * 2
            }
            Label {
                Layout.fillWidth: true
                textFormat: Text.PlainText
                text: root.title
                color: Theme.gameEditor.headingColor
                font.pixelSize: root.windowLike ? Theme.gameEditor.headingFontSize : Theme.font.headingSize
                font.weight: Theme.font.strongWeight
                wrapMode: Text.WordWrap
            }
        }
    }

    carded: true
    size: "medium"
    width: Math.min(Theme.gameEditor.updateWidth, parent.width - 2 * Theme.gameEditor.padding)
    height: Math.min(implicitHeight, Math.round(parent.height * Theme.gameEditor.whatsNewHeightPercent / 100))

    function megabytes(bytes) {
        return qsTr("%1 MB").arg(Math.max(1, Math.round(bytes / 1e6)))
    }

    function sizeVersions(row) {
        const versions = row.from !== "" ? qsTr("%1 → %2").arg(row.from).arg(row.version) : row.version
        return row.size > 0 ? qsTr("%1 · %2").arg(versions).arg(megabytes(row.size)) : versions
    }

    RowLayout {
        visible: root.single
        Layout.fillWidth: true
        // Level with the icon above and the card below, which sit inside the dialog's edge.
        Layout.leftMargin: Theme.layout.spacingSmall
        Layout.rightMargin: Theme.layout.spacing
        spacing: Theme.layout.spacing

        Label {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            text: !root.single ? ""
                : root.subtitle !== "" ? root.subtitle
                : root.stateOf(root.rows[0].id).status === "done" ? qsTr("Updated to %1").arg(root.rows[0].version)
                : root.sizeVersions(root.rows[0])
        }
        TextLink {
            visible: root.single && (root.rows[0].url ?? "") !== ""
            text: qsTr("Open release page")
            trailingIcon: Icons.openExternal
            padding: 0
            leftPadding: 0
            rightPadding: 0
            onClicked: GameRunner.openUrl(root.rows[0].url)
        }
    }

    InstallProgress {
        visible: root.single && root.stateOf(root.rows[0].id).status === "active"
        Layout.fillWidth: true
        progress: root.single ? root.stateOf(root.rows[0].id).progress : -1
    }

    Flickable {
        id: view
        visible: root.rows.length > 0 || root.preface !== null
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredHeight: content.implicitHeight
        contentWidth: width
        contentHeight: content.implicitHeight
        boundsBehavior: Flickable.StopAtBounds
        clip: true
        ScrollBar.vertical: SettingsScrollBar { id: bar }

        // Set from the handlers, not bound: the notes wrap, so their height depends on the width the bar takes.
        // It settles: a narrower card is only taller, and the notes, whose pictures would get shorter with it,
        // keep one width either way.
        property bool scrolls: false
        function recheck() { scrolls = content.implicitHeight > height + 1 }
        onHeightChanged: recheck()

        Connections {
            target: content
            function onImplicitHeightChanged() { view.recheck() }
        }

        ColumnLayout {
            id: content
            width: view.width - (view.scrolls ? bar.reserve : 0)
            spacing: 0

            Loader {
                id: prefaceLoader
                active: root.preface !== null
                visible: active
                z: 10
                Layout.fillWidth: true
                Layout.bottomMargin: Theme.layout.spacing
                sourceComponent: root.preface
            }
            NotesSectionHeading {
                visible: root.listHeading !== "" && root.preface !== null && root.rows.length > 0
                heading: root.listHeading
                count: root.rows.length
            }

            // The Platforms page's list: one card, its rows told apart by lines, the open one on a darker panel.
            Rectangle {
                id: card
                visible: root.rows.length > 0
                Layout.fillWidth: true
                implicitHeight: cardColumn.implicitHeight + Theme.settingsWindow.cardPadding * 2
                radius: Theme.settingsWindow.cardRadius
                color: Theme.settingsWindow.cardBackground
                border.color: Theme.settingsWindow.cardBorder
                border.width: Theme.settingsWindow.cardBorderWidth

                ColumnLayout {
                    id: cardColumn
                    anchors.fill: parent
                    anchors.margins: Theme.settingsWindow.cardPadding
                    spacing: 0

                    Repeater {
                        id: rowsRepeater
                        model: root.rows

                        ColumnLayout {
                            id: row

                            required property var modelData
                            required property int index

                            readonly property var current: root.stateOf(modelData.id)
                            readonly property bool skipped: current.status === "skipped"
                            readonly property bool hasNotes: row.modelData.notes !== undefined && row.modelData.notes !== ""
                            readonly property bool expanded: root.single || root.openId === modelData.id
                            // A row of a list that has no notes says so on its line, and has nothing to open.
                            readonly property bool listed: !root.single && !root.readOnly
                            readonly property bool firstInCard: index === 0
                            readonly property bool lastInCard: index === root.rows.length - 1
                            readonly property real cardCornerRadius: Math.max(Theme.settingsWindow.rowRadius,
                                                                              Theme.settingsWindow.cardRadius - Theme.settingsWindow.cardPadding)

                            Layout.fillWidth: true
                            spacing: 0

                            // The row the window was opened for, marked along the open row's edge.
                            Item {
                                z: 1
                                Layout.preferredWidth: 0
                                Layout.preferredHeight: 0

                                // Inside the row and short of its ends: on the card's edge it ran past the rounded corners.
                                Rectangle {
                                    visible: root.focusId === row.modelData.id
                                    x: Theme.gameEditor.releaseNotesEdge
                                    y: Theme.settingsWindow.rowPadding
                                    width: Theme.gameEditor.releaseNotesEdge
                                    height: Math.max(0, row.height - 2 * Theme.settingsWindow.rowPadding)
                                    radius: width / 2
                                    color: Theme.gameEditor.releaseNotesEdgeColor
                                }
                            }

                            Rectangle {
                                id: header
                                visible: !root.single
                                Layout.fillWidth: true
                                implicitHeight: headerRow.implicitHeight + Theme.settingsWindow.rowPadding * 2
                                radius: Theme.settingsWindow.rowRadius
                                topLeftRadius: row.firstInCard ? row.cardCornerRadius : radius
                                topRightRadius: topLeftRadius
                                bottomLeftRadius: details.progress > 0 ? 0 : row.lastInCard ? row.cardCornerRadius : radius
                                bottomRightRadius: bottomLeftRadius
                                readonly property bool lit: headerHover.hovered
                                color: "transparent"
                                activeFocusOnTab: true

                                function toggle() {
                                    if (row.hasNotes)
                                        root.openId = row.expanded ? "" : row.modelData.id
                                }

                                Keys.onReturnPressed: toggle()
                                Keys.onEnterPressed: toggle()
                                Keys.onSpacePressed: toggle()

                                HoverHandler { id: headerHover; cursorShape: Qt.PointingHandCursor }
                                TapHandler {
                                    onTapped: { header.forceActiveFocus(); header.toggle() }
                                }

                                OpenRowCard {
                                    row: row
                                    progress: details.progress
                                    lit: header.lit
                                    firstInCard: row.firstInCard
                                    lastInCard: row.lastInCard
                                }

                                RowLayout {
                                    id: headerRow
                                    anchors.left: parent.left
                                    anchors.right: parent.right
                                    anchors.verticalCenter: parent.verticalCenter
                                    anchors.margins: Theme.settingsWindow.rowPadding
                                    spacing: Theme.layout.spacing

                                    Icon {
                                        path: Icons.chevronRight
                                        size: Theme.controls.iconSize
                                        color: Theme.controls.iconColor
                                        rotation: row.expanded ? 90 : 0
                                        opacity: row.hasNotes ? 1 : 0
                                        Behavior on rotation { enabled: Motion.on; MotionNumber {} }
                                    }
                                    Item {
                                        visible: (row.modelData.icon ?? "") !== "" || root.rowIcon(row.modelData) !== ""
                                        implicitWidth: Theme.controls.iconSize * 1.5
                                        implicitHeight: implicitWidth

                                        Image {
                                            id: rowImage
                                            anchors.fill: parent
                                            visible: status === Image.Ready
                                            source: row.modelData.icon ?? ""
                                            sourceSize.width: width
                                            sourceSize.height: height
                                            fillMode: Image.PreserveAspectFit
                                            asynchronous: true
                                        }
                                        Icon {
                                            anchors.centerIn: parent
                                            visible: !rowImage.visible
                                            path: root.rowIcon(row.modelData)
                                            size: Theme.controls.iconSize
                                            color: Theme.controls.iconColor
                                        }
                                    }
                                    ColumnLayout {
                                        Layout.fillWidth: true
                                        spacing: 2
                                        opacity: row.skipped ? Theme.controls.skippedOpacity : 1

                                        PlainLabel {
                                            Layout.fillWidth: true
                                            text: row.modelData.name
                                            color: Theme.controls.labelColor
                                            font.pixelSize: Theme.controls.labelFontSize
                                            elide: Text.ElideRight
                                        }
                                        Label {
                                            Layout.fillWidth: true
                                            text: (row.skipped ? qsTr("Skipped · ") : "")
                                                + (row.listed && root.kindName(row.modelData) !== "" ? qsTr("%1 · ").arg(root.kindName(row.modelData)) : "")
                                                + root.sizeVersions(row.modelData)
                                                + (row.listed && !row.hasNotes ? qsTr(" · no release notes") : "")
                                            color: Theme.controls.descriptionColor
                                            font.pixelSize: Theme.controls.descriptionFontSize
                                            elide: Text.ElideRight
                                        }
                                    }
                                    Item {
                                        implicitWidth: Math.max(update.implicitWidth + (skip.visible ? skip.implicitWidth + Theme.layout.spacingSmall : 0)
                                                                + (more.visible ? more.implicitWidth + Theme.layout.spacingSmall : 0),
                                                                waiting.implicitWidth, progress.implicitWidth,
                                                                done.implicitWidth, retry.implicitWidth)
                                        implicitHeight: Math.max(update.implicitHeight, retry.implicitHeight)

                                        SettingsButton {
                                            id: update
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: row.skipped ? qsTr("Update anyway") : qsTr("Update")
                                            opacity: !root.readOnly && (row.current.status === "pending" || row.skipped) ? 1 : 0
                                            visible: opacity > 0
                                            Behavior on opacity { enabled: Motion.on; MotionNumber {} }
                                            onClicked: root.updateRequested(row.modelData.id)
                                        }
                                        SettingsButton {
                                            id: skip
                                            anchors.right: update.left
                                            anchors.rightMargin: Theme.layout.spacingSmall
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Unskip")
                                            tip: qsTr("Show it as an update again")
                                            opacity: root.canSkip && !root.readOnly && row.skipped ? 1 : 0
                                            visible: opacity > 0
                                            Behavior on opacity { enabled: Motion.on; MotionNumber {} }
                                            onClicked: root.unskipRequested(row.modelData.id)
                                        }
                                        MoreButton {
                                            id: more
                                            anchors.right: update.left
                                            anchors.rightMargin: Theme.layout.spacingSmall
                                            anchors.verticalCenter: parent.verticalCenter
                                            opacity: root.canSkip && !root.readOnly && row.current.status === "pending" && !row.skipped ? 1 : 0
                                            visible: opacity > 0
                                            Behavior on opacity { enabled: Motion.on; MotionNumber {} }
                                            onClicked: {
                                                rowMenu.row = row.modelData
                                                rowMenu.toggle(more, more.width - rowMenu.width, more.height + Theme.layout.spacingSmall)
                                            }
                                        }
                                        Label {
                                            id: waiting
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            color: Theme.controls.descriptionColor
                                            font.pixelSize: Theme.controls.descriptionFontSize
                                            text: qsTr("Waiting")
                                            opacity: row.current.status === "waiting" ? 1 : 0
                                            visible: opacity > 0
                                            Behavior on opacity { enabled: Motion.on; MotionNumber {} }
                                        }
                                        ColumnLayout {
                                            id: progress
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            width: 12 * Theme.layout.spacing
                                            spacing: Theme.layout.spacingSmall
                                            opacity: row.current.status === "active" ? 1 : 0
                                            visible: opacity > 0
                                            Behavior on opacity { enabled: Motion.on; MotionNumber {} }

                                            Label {
                                                Layout.alignment: Qt.AlignRight
                                                color: Theme.controls.descriptionColor
                                                font.pixelSize: Theme.controls.descriptionFontSize
                                                text: row.current.step
                                            }
                                            InstallProgress {
                                                Layout.fillWidth: true
                                                progress: row.current.progress
                                            }
                                        }
                                        RowLayout {
                                            id: done
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            spacing: Theme.layout.spacingSmall
                                            opacity: row.current.status === "done" ? 1 : 0
                                            visible: opacity > 0
                                            Behavior on opacity { enabled: Motion.on; MotionNumber {} }

                                            Icon {
                                                path: Icons.check
                                                size: Theme.controls.iconSize
                                                color: Theme.settingsWindow.installProgressFill
                                            }
                                            Label {
                                                color: Theme.controls.descriptionColor
                                                font.pixelSize: Theme.controls.descriptionFontSize
                                                text: qsTr("Updated")
                                            }
                                        }
                                        SettingsButton {
                                            id: retry
                                            anchors.right: parent.right
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: qsTr("Try again")
                                            opacity: !root.readOnly && row.current.status === "failed" ? 1 : 0
                                            visible: opacity > 0
                                            Behavior on opacity { enabled: Motion.on; MotionNumber {} }
                                            onClicked: root.updateRequested(row.modelData.id)
                                        }
                                    }
                                }
                            }

                            PlainLabel {
                                visible: row.current.status === "failed" && row.current.error !== ""
                                Layout.fillWidth: true
                                Layout.leftMargin: root.single ? 0 : Theme.settingsWindow.rowPadding * 2 + Theme.controls.iconSize
                                Layout.rightMargin: Theme.settingsWindow.rowPadding
                                Layout.bottomMargin: Theme.settingsWindow.rowPadding
                                wrapMode: Text.WordWrap
                                color: Theme.controls.problemsText
                                font.pixelSize: Theme.controls.descriptionFontSize
                                text: row.current.error
                            }

                            Unfold {
                                id: details
                                // A row without notes says so at once: there is nothing to open.
                                open: (row.hasNotes ? row.expanded : !row.listed) && root.showNotes
                                Layout.fillWidth: true
                                leftPadding: Theme.settingsWindow.rowPadding
                                rightPadding: Theme.settingsWindow.rowPadding + root.barSpace
                                topPadding: Theme.settingsWindow.rowPadding * 1.5
                                bottomPadding: Theme.settingsWindow.rowPadding * 1.5
                                lazyContent: row.hasNotes ? notesView : noNotes
                            }

                            Component {
                                id: notesView

                                ReleaseNotes {
                                    markdown: row.modelData.notes
                                    releaseUrl: row.modelData.url ?? ""
                                }
                            }
                            Component {
                                id: noNotes

                                Label {
                                    // Under the name, past the arrow and the icon.
                                    leftPadding: Theme.controls.iconSize * 2.5 + Theme.layout.spacing * 2
                                    text: qsTr("No release notes for this version.")
                                    color: Theme.controls.descriptionColor
                                    font.pixelSize: Theme.controls.descriptionFontSize
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    SettingsMenu {
        id: rowMenu
        property var row: ({})

        minWidth: Theme.notifications.menuMinWidth
        pops: true
        popDirection: "below"

        SettingsMenuItem {
            want: String(rowMenu.row.url ?? "") !== ""
            text: UpdateInfo.pageText(rowMenu.row.url)
            onTriggered: GameRunner.openUrl(rowMenu.row.url)
        }
        SettingsMenuItem {
            text: qsTr("Skip this version")
            hint: qsTr("Until a newer one is out")
            onTriggered: root.skipRequested(rowMenu.row.id)
        }
        SettingsMenuItem {
            text: qsTr("Go to %1").arg(rowMenu.row.name ?? "")
            onTriggered: Qt.callLater(() => root.goToRequested(rowMenu.row))
        }
    }
}
