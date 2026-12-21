pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
UpdateRowsDialog {
    id: root

    // Ids waiting for their turn: one update runs at a time.
    property var queue: []
    property bool pumping: false

    readonly property int pendingCount: rows.filter(r => ["pending", "failed"].includes(statusOf(r.id))).length
    readonly property bool busy: queue.length > 0 || rows.some(r => statusOf(r.id) === "active")
    readonly property bool onlyFailed: pendingCount > 0 && rows.filter(r => statusOf(r.id) === "pending").length === 0

    // Rows whose release lists no checksum: the notice is their error, and the primary button says Install anyway.
    readonly property bool anyUnchecked: rows.some(r => statusOf(r.id) === "failed" && (infoOf(r)?.unchecked ?? false))

    // The one game this was opened on (its chip, info row or menu entry); empty: every update.
    property string onlyGame: ""

    // Opened from the notification center: Update and Update all go back there to run, and the rows are one update
    // or the waiting ones, as they were when it opened.
    property bool fromCenter: false
    // The title of the read-only notes (readOnly): "<name> <version>".
    property string readOnlyTitle: ""

    // Lattis's own update shows first (the notification center's card shows it too) and is done last.
    readonly property bool appShown: fromCenter && AppUpdate.available
        && (AppUpdate.notify || AppUpdate.state === "downloading" || AppUpdate.state === "ready")
    readonly property bool appPending: appShown && AppUpdate.canReplace && !AppUpdate.noChecksum
        && AppUpdate.state !== "downloading" && AppUpdate.state !== "ready"
    readonly property int waitingCount: rows.length + (appShown ? 1 : 0)
    readonly property int toDoCount: pendingCount + (appPending ? 1 : 0)

    // The notification center is to do these updates, and Lattis's after them.
    signal handOff(var ids, bool withApp)
    signal updateSettingsRequested()
    signal restartFailed(string title, string error)

    notesWindow: fromCenter
    preface: appShown ? lattisSection : null
    listHeading: qsTr("Other updates")
    subheader: fromCenter && !readOnly ? waitingLine : null

    Component {
        id: lattisSection

        LattisUpdateSection {
            scrollY: root.prefaceScroll
            notesOpen: root.focusId === ""
            onPinnedHeightChanged: root.pinnedHeight = pinnedHeight
            Component.onCompleted: root.pinnedHeight = pinnedHeight
            Component.onDestruction: root.pinnedHeight = 0
            onUpdateSettingsRequested: {
                root.close()
                root.updateSettingsRequested()
            }
            onRestartFailed: (title, error) => root.restartFailed(title, error)
        }
    }

    Component {
        id: waitingLine

        Label {
            text: qsTr("%n update(s) waiting", "", root.waitingCount)
            color: Theme.gameEditor.labelColor
        }
    }

    title: root.readOnly ? root.readOnlyTitle : fromCenter ? qsTr("Release notes") : rows.length === 0 ? qsTr("Updates")
         : single ? qsTr("Update %1 to %2").arg(rows[0].name).arg(rows[0].version)
         : rows.every(r => r.kind === "game") ? qsTr("Update %1 games").arg(rows.length)
         : rows.every(r => r.kind === "emulator") ? qsTr("Update %1 emulators").arg(rows.length)
         : rows.every(r => r.kind === "manager") ? qsTr("Update %1 mod managers").arg(rows.length)
         : qsTr("Updates")
    rowIcon: row => root.readOnly ? Icons.cpu : Icons.gamepadLine
    canSkip: true

    // Skipped updates are listed only when asked for; the choice isn't remembered.
    property bool showSkipped: false
    readonly property var skippedRows: Installer.skippedUpdates
        .filter(u => onlyGame === "" || u.gameId === onlyGame).map(rowOf)
    readonly property bool singleSkipped: single && statusOf(rows[0].id) === "skipped"

    function infoOf(row) {
        return row.kind === "emulator" ? Installer.emulators[row.id] : Installer.games[row.gameId]
    }

    function iconOf(u) {
        if (u.kind === "emulator")
            return Library.emulatorIcon(u.id)
        if (u.kind === "manager")
            return Library.modManagers.find(m => "mod-manager:" + m.id === u.gameId)?.icon ?? ""
        return Library.gameWithId(u.gameId).iconUrl ?? ""
    }

    // Opening while updates are still running keeps the rows and the queue as they are.
    function rowOf(u) {
        return { id: u.id, kind: u.kind, gameId: u.gameId, name: u.name, version: u.version, from: u.from,
                 size: u.size, notes: u.notes, url: u.url,
                 icon: iconOf(u) }
    }

    function show(gameId) {
        if (!busy) {
            onlyGame = gameId ?? ""
            fromCenter = false
            focusId = ""
            readOnly = false
            showSkipped = false
            rows = Installer.updates.filter(u => onlyGame === "" || u.gameId === onlyGame).map(rowOf)
            queue = []
            openId = rows.length > 0 ? rows[0].id : ""
        }
        open()
    }

    // Every waiting update, from the notification center: `id` is the one it was opened for (scrolled to, open and
    // marked, with Lattis's notes closed); empty, the first with notes is open unless Lattis's are showing.
    function showFromCenter(id) {
        if (!busy) {
            onlyGame = ""
            fromCenter = true
            readOnly = false
            showSkipped = false
            rows = Installer.updates.map(rowOf)
            queue = []
            focusId = id
            openId = id !== "" ? id : appShown ? "" : rows.find(r => (r.notes ?? "").trim() !== "")?.id ?? ""
        }
        open()
        if (focusId !== "")
            Qt.callLater(() => scrollToRow(focusId))
    }

    // A Recent entry's notes: {id, notesRef: "<name>|<version>", notes, notesUrl, when}. Nothing to update or skip.
    function showReadOnly(entry) {
        const at = entry.notesRef.lastIndexOf("|")
        const name = entry.notesRef.slice(0, at)
        const version = entry.notesRef.slice(at + 1)
        readOnly = true
        fromCenter = false
        focusId = ""
        readOnlyTitle = qsTr("%1 %2").arg(name).arg(version)
        subtitle = qsTr("Updated %1").arg(entry.when.toLowerCase())
        rows = [{ id: entry.id, name, from: "", version, size: 0, notes: entry.notes, url: entry.notesUrl}]
        queue = []
        openId = entry.id
        open()
    }

    // Skipped rows sort last; hiding them again keeps a row that is updating.
    function setShowSkipped(on) {
        showSkipped = on
        if (on)
            rows = rows.concat(skippedRows.filter(r => !rowById(r.id)))
        else
            rows = rows.filter(r => statusOf(r.id) !== "skipped" || infoOf(r)?.state === "downloading")
    }

    function skip(id) {
        Installer.skipUpdate(id)
        if (!showSkipped) {
            rows = rows.filter(r => r.id !== id)
            if (rows.length === 0 && !appShown && (onlyGame !== "" || fromCenter))
                close()
        } else {
            rows = rows.filter(r => statusOf(r.id) !== "skipped").concat(rows.filter(r => statusOf(r.id) === "skipped"))
        }
    }

    function unskip(id) {
        Installer.unskipUpdate(id)
        rows = rows.filter(r => statusOf(r.id) !== "skipped").concat(rows.filter(r => statusOf(r.id) === "skipped"))
    }

    function rowById(id) {
        return rows.find(r => r.id === id)
    }

    function statusOf(id) {
        const info = infoOf(rowById(id) ?? { id })
        if (info && info.state !== "idle" && info.state !== "failed")
            return "active"
        if (queue.includes(id))
            return "waiting"
        if (info && info.state === "failed")
            return "failed"
        return info && info.updateVersion !== "" ? (info.skipped ? "skipped" : "pending") : "done"
    }

    stateOf: id => {
        const info = infoOf(rowById(id) ?? { id })
        const status = statusOf(id)
        const step = !info ? ""
            : info.state === "checking" ? qsTr("Checking")
            : info.state === "downloading" && info.progress >= 0 ? qsTr("Downloading %1%").arg(Math.round(info.progress * 100))
            : info.state === "downloading" ? qsTr("Downloading")
            : qsTr("Installing")
        return { status, progress: info ? info.progress : -1, step, error: info && status === "failed" && !info.unchecked ? info.error : "" }
    }
    onUpdateRequested: id => enqueue([id])
    onSkipRequested: id => skip(id)
    onUnskipRequested: id => unskip(id)

    function enqueue(ids) {
        queue = queue.concat(ids.filter(id => !queue.includes(id)))
        pump()
    }

    function updateAll() {
        const ids = rows.map(r => r.id).filter(id => ["pending", "failed"].includes(statusOf(id)))
        if (fromCenter && ids.length === 0) {
            if (appPending)
                AppUpdate.update()
        } else if (fromCenter) {
            handOff(ids, appPending)
            close()
        } else {
            enqueue(ids)
        }
    }

    function cancelAll() {
        queue = []
        rows.filter(r => statusOf(r.id) === "active").forEach(r => Installer.cancel(r.id))
    }

    // Installer.update() answers through emulatorsChanged, which lands back here.
    function pump() {
        if (pumping)
            return
        pumping = true
        while (queue.length > 0 && !rows.some(r => statusOf(r.id) === "active")) {
            const id = queue[0]
            queue = queue.slice(1)
            if (infoOf(rowById(id) ?? { id })?.unchecked)
                Installer.installAnyway(id)
            else
                Installer.update(id)
        }
        pumping = false
    }

    Connections {
        target: Installer
        function onEmulatorsChanged() { root.pump() }
    }

    ColumnLayout {
        visible: root.rows.length === 0 && !root.appShown
        Layout.fillWidth: true
        Layout.topMargin: Theme.font.titleSize
        Layout.bottomMargin: Theme.font.size
        spacing: Theme.font.smallSize / 2

        Rectangle {
            Layout.alignment: Qt.AlignHCenter
            Layout.bottomMargin: Theme.font.smallSize / 2
            implicitWidth: Theme.font.titleSize * 2.6
            implicitHeight: implicitWidth
            radius: width / 2
            color: Qt.alpha(Theme.toast.successIcon, 0.12)
            border.width: Theme.layout.borderWidth
            border.color: Qt.alpha(Theme.toast.successIcon, 0.35)

            Icon {
                anchors.centerIn: parent
                path: Icons.check
                size: Theme.font.titleSize * 1.2
                color: Theme.toast.successIcon
            }
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            color: Theme.palette.text
            font.pixelSize: Theme.font.headingSize
            font.weight: Theme.font.emphasisWeight
            text: root.onlyGame !== "" ? qsTr("This game is up to date") : qsTr("Everything is up to date")
        }

        Label {
            Layout.alignment: Qt.AlignHCenter
            Layout.fillWidth: true
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WordWrap
            color: Theme.gameEditor.labelColor
            text: root.onlyGame !== "" ? qsTr("No newer version is available.") : qsTr("No newer versions of your games or emulators.")
        }
    }

    Label {
        visible: root.anyUnchecked
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
        color: Theme.gameEditor.warningColor
        text: qsTr("This release has no checksum. Lattis can't check the download.")
    }

    footerStart: [
        SettingsButton {
            visible: root.skippedRows.length > 0 && !root.busy && !root.readOnly && !root.fromCenter
            flat: true
            text: root.showSkipped ? qsTr("Hide skipped (%1)").arg(root.skippedRows.length)
                                   : qsTr("Show skipped (%1)").arg(root.skippedRows.length)
            onClicked: root.setShowSkipped(!root.showSkipped)
        },
        Label {
            // Only with something else to do first: alone, Lattis's own Update says the rest.
            visible: root.appPending && root.pendingCount > 0 && !root.busy
            text: qsTr("Lattis updates last and asks before it restarts.")
            color: Theme.gameEditor.labelColor
        }
    ]

    footer: [
        SettingsButton {
            visible: root.single && !root.readOnly && !root.busy && root.statusOf(root.rows[0].id) === "pending"
            text: qsTr("Skip this version")
            onClicked: root.skip(root.rows[0].id)
        },
        SettingsButton {
            visible: root.singleSkipped && !root.busy
            text: qsTr("Unskip")
            onClicked: root.unskip(root.rows[0].id)
        },
        SettingsButton {
            visible: root.singleSkipped && !root.busy
            primary: true
            text: qsTr("Update anyway")
            onClicked: root.updateRequested(root.rows[0].id)
        },
        SettingsButton {
            visible: !root.readOnly && !root.busy && root.toDoCount > 0
            text: qsTr("Later")
            onClicked: root.close()
        },
        SettingsButton {
            visible: root.busy
            text: qsTr("Cancel")
            onClicked: root.cancelAll()
        },
        SettingsButton {
            visible: !root.readOnly && !root.busy && root.toDoCount > 0
            primary: true
            text: root.anyUnchecked ? qsTr("Install anyway") : root.onlyFailed && !root.appPending ? qsTr("Try again") : root.toDoCount === 1 ? qsTr("Update") : qsTr("Update all")
            onClicked: root.updateAll()
        },
        SettingsButton {
            visible: !root.readOnly && !root.busy && root.toDoCount === 0
            primary: !root.singleSkipped
            text: qsTr("Done")
            onClicked: root.close()
        },
        SettingsButton {
            visible: root.readOnly
            text: qsTr("Close")
            onClicked: root.close()
        }
    ]
}
