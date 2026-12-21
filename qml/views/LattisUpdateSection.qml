pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// Lattis's own update, first in the Release notes window: the notification center's tinted card as a header that
// stays at the top of the scrolling area, its release notes on the plain surface below it. See docs/code/qml.md.
Item {
    id: root

    // How far the window's list has scrolled past the top of this section.
    property real scrollY: 0
    // The notes show; the window opened for one other update starts with them closed.
    property bool notesOpen: true
    // Kept clear right of the notes while the window's scroll bar is hidden, so they wrap the same either way.
    property real notesEndInset: 0

    signal updateSettingsRequested()
    signal restartFailed(string title, string error)

    readonly property bool downloading: AppUpdate.state === "downloading"
    readonly property bool ready: AppUpdate.state === "ready"
    readonly property bool failedState: AppUpdate.state === "failed"
    readonly property bool canReplaceApp: AppUpdate.canReplace && !AppUpdate.noChecksum
    readonly property bool hasNotes: AppUpdate.notes.trim() !== ""
    readonly property int changes: (AppUpdate.notes.match(/^\s*(?:[-*+]|\d+\.)\s+/gm) ?? []).length
    // The header's height: what the window keeps clear above the row it scrolls to.
    readonly property real pinnedHeight: band.height
    readonly property real overlap: Theme.settingsWindow.cardRadius
    readonly property real notesPadding: Theme.settingsWindow.rowPadding * 1.5

    property bool showAll: false
    readonly property bool overflows: notes.implicitHeight > Theme.gameEditor.releaseNotesHeight + 1

    implicitHeight: box.y + box.height

    NotesSectionHeading {
        id: heading
        heading: qsTr("Lattis")
    }

    Item {
        id: box
        y: heading.height
        width: root.width
        height: band.height + (panel.visible ? panel.height - root.overlap : 0)
        // Above the list that follows, which the pinned header slides over.
        z: 1

        Rectangle {
            id: panel
            visible: root.notesOpen
            y: band.height - root.overlap
            width: parent.width
            height: root.overlap + root.notesPadding * 2 + inner.implicitHeight
            radius: Theme.settingsWindow.cardRadius
            color: Theme.settingsWindow.cardBackground
            border.color: Theme.settingsWindow.cardBorder
            border.width: Theme.settingsWindow.cardBorderWidth

            ColumnLayout {
                id: inner
                x: root.notesPadding
                y: root.overlap + root.notesPadding
                width: parent.width - 2 * root.notesPadding - root.notesEndInset
                spacing: Theme.layout.spacingSmall

                Item {
                    visible: root.hasNotes
                    Layout.fillWidth: true
                    Layout.preferredHeight: root.showAll ? notes.implicitHeight
                                                         : Math.min(notes.implicitHeight, Theme.gameEditor.releaseNotesHeight)
                    clip: true

                    ReleaseNotes {
                        id: notes
                        width: parent.width
                        markdown: AppUpdate.notes
                        releaseUrl: AppUpdate.releasePage
                    }
                    Rectangle {
                        visible: root.overflows && !root.showAll
                        anchors.left: parent.left
                        anchors.right: parent.right
                        anchors.bottom: parent.bottom
                        height: Math.min(Theme.gameEditor.releaseNotesFade, parent.height)
                        gradient: Gradient {
                            GradientStop { position: 0; color: Qt.alpha(Theme.settingsWindow.cardBackground, 0) }
                            GradientStop { position: 1; color: Theme.settingsWindow.cardBackground }
                        }
                    }
                }
                NotificationButton {
                    visible: root.hasNotes && root.overflows
                    // Never widens the column: while the window first lays out narrow, it widened it until the notes
                    // no longer overflowed, which hid it and narrowed the column again, endlessly.
                    Layout.minimumWidth: 0
                    Layout.maximumWidth: parent.width
                    quiet: true
                    pullStart: true
                    text: root.showAll ? qsTr("Show less")
                        : root.changes > 0 ? qsTr("Show all · %n change(s)", "", root.changes) : qsTr("Show all")
                    onClicked: root.showAll = !root.showAll
                }
                Label {
                    visible: !root.hasNotes
                    Layout.fillWidth: true
                    text: qsTr("No release notes for this version.")
                    color: Theme.controls.descriptionColor
                    font.pixelSize: Theme.controls.descriptionFontSize
                }
            }
        }

        // Slides down over everything below as the list scrolls, so Update stays in reach.
        Item {
            id: band
            z: 1
            width: parent.width
            height: row.implicitHeight
            y: Math.max(0, root.scrollY - box.y)

            Rectangle {
                anchors.fill: parent
                radius: Theme.settingsWindow.cardRadius
                bottomLeftRadius: root.notesOpen ? 0 : radius
                bottomRightRadius: bottomLeftRadius
                color: Theme.settingsWindow.cardBackground
            }
            NotificationRow {
                id: row
                width: parent.width
                card: true
                cardRadius: Theme.settingsWindow.cardRadius
                openBottom: root.notesOpen
                actionsShown: !root.downloading
                title: qsTr("Lattis %1").arg(AppUpdate.latestVersion)
                detail: root.ready ? qsTr("Downloaded. Restart Lattis to finish.")
                      : root.downloading ? (AppUpdate.progress >= 0 ? qsTr("Downloading… %1%").arg(Math.round(AppUpdate.progress * 100))
                                                                      : qsTr("Downloading…"))
                      : root.failedState && AppUpdate.error !== "" ? AppUpdate.error
                      : root.canReplaceApp ? qsTr("You have %1 · restarts to finish").arg(Qt.application.version)
                      : qsTr("You have %1").arg(Qt.application.version)
                detailColor: root.failedState ? Theme.notifications.dangerColor : Theme.notifications.mutedText
                progress: root.downloading ? Math.max(0, AppUpdate.progress) : -1
                detailWithBar: true
                tileContent: Component {
                    DogLogo {
                        radius: Theme.notifications.tileRadius
                    }
                }
                actions: RowLayout {
                    spacing: Theme.layout.spacingSmall / 2

                    MoreButton {
                        id: more
                        visible: !root.ready
                        onClicked: menu.toggle(more, more.width - menu.width, more.height + Theme.layout.spacingSmall)
                    }
                    NotificationButton {
                        visible: !root.notesOpen && !root.ready
                        quiet: true
                        text: qsTr("Show notes")
                        onClicked: root.notesOpen = true
                    }
                    NotificationButton {
                        visible: !root.ready
                        primary: true
                        text: !root.canReplaceApp ? qsTr("Open release page") : root.failedState ? qsTr("Try again") : qsTr("Update")
                        onClicked: root.canReplaceApp ? AppUpdate.update() : GameRunner.openUrl(AppUpdate.releasePage)
                    }
                    NotificationButton {
                        visible: root.ready
                        primary: true
                        text: qsTr("Restart now")
                        enabled: AppUpdate.runningGame === ""
                        tip: AppUpdate.runningGame !== "" ? qsTr("Close %1 first.").arg(AppUpdate.runningGame) : ""
                        onClicked: {
                            AppUpdate.restart()
                            if (AppUpdate.error !== "")
                                root.restartFailed(qsTr("Couldn't restart Lattis"), AppUpdate.error)
                        }
                    }
                }
            }
        }
    }

    SettingsMenu {
        id: menu

        minWidth: Theme.notifications.menuMinWidth
        pops: true
        popDirection: "below"

        SettingsMenuItem {
            want: AppUpdate.releasePage !== ""
            text: UpdateInfo.pageText(AppUpdate.releasePage)
            onTriggered: GameRunner.openUrl(AppUpdate.releasePage)
        }
        SettingsMenuItem {
            text: qsTr("Skip this version")
            hint: qsTr("Until a newer one is out")
            onTriggered: AppUpdate.skip()
        }
        SettingsMenuItem {
            text: qsTr("Update settings…")
            onTriggered: Qt.callLater(() => root.updateSettingsRequested())
        }
    }
}
