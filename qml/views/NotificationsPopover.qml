pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// The notification center: what needs the user, what is waiting to update and what finished lately, in a panel that
// opens under the bell. Its rows are live conditions, rebuilt from the state they read; only Recent is stored. See
// docs/code/qml.md.
Popup {
    id: root

    // What it opens from (the bell's button; in the toolbar, the toolbar's width), in the overlay's coordinates and
    // without any press dip, and the place the bell is in
    // ("toolbar", "rail" or "logo"): where the panel opens and which corner it grows from.
    property rect anchorRect: Qt.rect(0, 0, 0, 0)
    property string place: "toolbar"
    // Opened or closed with the shortcut: no animation.
    property bool instant: false
    // A check for updates is running (the window's).
    property bool checking: false

    signal failed(string title, string error)
    // A game to go to (Show on a waiting row).
    signal gameRequested(string id)
    // Go to an update's emulator, game or mod manager.
    signal goToRequested(var update)
    // Release notes: "one" for an update row (`update`), "all" for the Updates header's (Lattis's included), "recent"
    // for a Recent row (`entry`).
    signal notesRequested(string kind, var item)
    signal problemsRequested()
    // Settings at the Backup card (a scheduled backup's "Open settings").
    signal backupSettingsRequested()
    signal undoRequested()
    // Settings at the Lattis update card (the Lattis card's "Update settings…").
    signal updateSettingsRequested()
    signal checkRequested()

    // Updates being done one at a time, as the Updates dialog does them.
    property var queue: []
    property bool pumping: false
    // Updates that just finished, by id, for the moment their row says "Updated to ..." before it folds away.
    property var finishing: ({})
    // Updates seen running, by id, so one that leaves the list unskipped counts as finished.
    property var running: ({})
    property bool expanded: false
    // Screenshot hook: {steam, heroic, readOnly, problems, backups, crashed} shown in place of the real waiting games, read-only notice and
    // serious problems.
    property var sample: null
    // Screenshot hook: everything that shows on hover or focus shows (the cross, the dots).
    property bool revealAll: false
    // Bumped when it opens, so the times in it are worked out again.
    property int shownCount: 0

    readonly property var updates: Installer.updates
    readonly property bool canReplaceApp: AppUpdate.canReplace && !AppUpdate.noChecksum
    // Set by hand: the compiled binding drops reads made only to depend on them, so it never ran again.
    property string checkedText: Notifications.checkedText()

    // The row built from the state each time it changes (see build()); the list's model follows it.
    readonly property var built: build()
    onBuiltChanged: sync(built)
    Component.onCompleted: sync(built)

    function infoOf(u) {
        return u.kind === "emulator" ? Installer.emulators[u.id] : Installer.games[u.gameId]
    }

    function stateOf(u) {
        if (root.finishing[u.id] !== undefined)
            return "done"
        const info = infoOf(u)
        if (info && info.state !== "idle" && info.state !== "failed")
            return "running"
        if (root.queue.includes(u.id))
            return "queued"
        return info && info.state === "failed" ? "failed" : "idle"
    }

    function kindName(u) {
        return u.kind === "emulator" ? qsTr("Emulator") : u.kind === "manager" ? qsTr("Mod manager") : qsTr("Game")
    }

    function kindIcon(u) {
        return u.kind === "manager" ? Icons.puzzle : Icons.gamepadLine
    }

    function snippet(u) {
        return { id: u.id, kind: u.kind, gameId: u.gameId, name: u.name, version: u.version, from: u.from,
                 hasNotes: (u.notes ?? "").trim() !== "", icon: UpdateInfo.icon(u), url: String(u.url ?? "") }
    }

    // The updates shown: those Installer lists, and those that just finished while their row folds away.
    function updateRows() {
        const list = root.updates.map(snippet)
        const ids = list.map(u => u.id)
        for (const id of Object.keys(root.finishing)) {
            if (!ids.includes(id))
                list.push(root.finishing[id])
        }
        return list
    }

    readonly property string appState: sample?.appState ?? AppUpdate.state
    readonly property real appProgress: sample?.appProgress ?? AppUpdate.progress
    readonly property bool appShown: AppUpdate.available && (AppUpdate.notify || root.appState === "downloading" || root.appState === "ready")

    function problemEntries(serious) {
        return Problems.entries.filter(p => p.serious === serious)
    }

    function waitingRow(launcher, games) {
        return { key: "waiting:" + launcher, type: "waiting", launcher,
                 games: games.map(g => ({ id: g.id, title: g.title, changes: g.changes ?? "", launcher })) }
    }

    function build() {
        void root.shownCount
        const out = []
        const needs = []
        const steam = sample?.steam ?? Library.steamWaiting
        const heroic = sample?.heroic ?? Library.heroicWaiting
        const readOnly = sample?.readOnly ?? (Library.readOnly ? Library.readOnlyShort : "")
        if (steam.length > 0)
            needs.push(waitingRow("Steam", steam))
        if (heroic.length > 0)
            needs.push(waitingRow("Heroic", heroic))
        if (readOnly !== "")
            needs.push({ key: "readonly", type: "readonly", detail: readOnly,
                         tip: sample ? "" : Library.readOnlyNotice })
        for (const f of sample?.backups ?? Notifications.backupFailures)
            needs.push({ key: "backup:" + f.key, type: "backup", title: f.title, detail: f.detail, kind: f.kind, retry: f.retry })
        const crashed = sample?.crashed ?? Notifications.crashedLogName
        if (crashed !== "")
            needs.push({ key: "crash", type: "crash", detail: crashed })
        for (const p of sample?.problems ?? problemEntries(true))
            needs.push({ key: "problem:" + p.message, type: "problem", path: p.path, line: p.line, text: p.text, file: p.file })
        if (needs.length > 0)
            out.push({ key: "head:needs", type: "head", title: qsTr("Needs you") }, ...needs)

        const messages = Notifications.messages
        if (messages.length > 0) {
            out.push({ key: "head:messages", type: "head", title: qsTr("Messages"), chat: true })
            for (const m of messages) {
                out.push({ key: "message:" + m.steamId, type: "message",
                           message: { steamId: m.steamId, name: m.name, avatar: m.avatar, presence: m.presence, text: m.text, count: m.count,
                                      when: Notifications.when(m.at) } })
            }
        }

        const ups = updateRows()
        const idle = ups.filter(u => stateOf(u) === "idle")
        const appIdle = appShown && root.appState !== "downloading" && root.appState !== "ready"
        if (appShown || ups.length > 0) {
            out.push({ key: "head:updates", type: "head", title: qsTr("Updates"), notes: true,
                       all: idle.length + (appIdle ? 1 : 0) >= 2 })
            if (appShown)
                out.push({ key: "app", type: "app" })
            if (ups.length === 1) {
                out.push({ key: "up:" + ups[0].id, type: "update", update: ups[0] })
            } else if (ups.length > 1) {
                const running = ups.filter(u => stateOf(u) !== "idle").length
                out.push({ key: "group", type: "group", count: ups.length, running,
                           names: ups.map(u => u.name).join(", ") })
                for (const u of ups)
                    out.push({ key: "kid:" + u.id, type: "kid", update: u })
            }
        }

        const notices = Backups.notices
        const quiet = problemEntries(false)
        if (needs.length === 0 && messages.length === 0 && !appShown && ups.length === 0 && notices.length === 0)
            out.push({ key: "calm", type: "calm" })

        if (notices.length > 0 || quiet.length > 0)
            out.push({ key: "head:also", type: "head", title: qsTr("Also") })
        for (const n of notices) {
            out.push({ key: "import:" + n.index, type: "import", notice: { index: n.index, title: n.title, detail: n.detail,
                                                                            places: n.places, size: n.size ?? "",
                                                                            folder: n.folder.toString(), canDelete: n.canDelete } })
        }
        if (quiet.length > 0)
            out.push({ key: "problems", type: "problems", count: quiet.length })

        const recent = Notifications.recent
        if (recent.length > 0) {
            out.push({ key: "head:recent", type: "head", title: qsTr("Recent"), clear: true })
            for (const r of recent) {
                out.push({ key: "recent:" + r.id, type: "recent", entry: { id: r.id, kind: r.kind, icon: r.icon, image: r.image, title: r.title, strong: r.strong,
                                                                           detail: r.detail, notesRef: r.notesRef,
                                                                           notes: r.notes, notesUrl: r.notesUrl,
                                                                           when: Notifications.when(r.at) } })
            }
        }
        if (out[out.length - 1]?.type === "calm")
            out[out.length - 1].alone = true
        return out
    }

    // Brings the model to `rows` with the fewest changes: a row that went is removed (its delegate folds away), one
    // that changed is set again, and a new one is inserted.
    function sync(rows) {
        const keep = new Set(rows.map(r => r.key))
        for (let i = model.count - 1; i >= 0; --i) {
            if (!keep.has(model.get(i).key))
                model.remove(i)
        }
        for (let i = 0; i < rows.length; ++i) {
            const row = rows[i]
            const sig = JSON.stringify(row)
            let at = -1
            for (let k = i; k < model.count; ++k) {
                if (model.get(k).key === row.key) {
                    at = k
                    break
                }
            }
            if (at < 0) {
                model.insert(i, { key: row.key, sig, row })
            } else {
                if (at !== i)
                    model.move(at, i, 1)
                if (model.get(i).sig !== sig)
                    model.set(i, { key: row.key, sig, row })
            }
        }
    }

    // What leaves the list without being skipped, having run, is done: its row says so a moment, then folds away.
    function trackFinished() {
        const now = {}
        const skipped = new Set(Installer.skippedUpdates.map(u => u.id))
        const seen = Object.assign({}, root.running)
        for (const u of root.updates) {
            const info = infoOf(u)
            if (info && info.state !== "idle" && info.state !== "failed")
                seen[u.id] = snippet(u)
            else if (seen[u.id] !== undefined)
                seen[u.id] = snippet(u)
            now[u.id] = true
        }
        let done = null
        for (const id of Object.keys(seen)) {
            if (now[id] === true)
                continue
            if (!skipped.has(id)) {
                done = done ?? Object.assign({}, root.finishing)
                done[id] = Object.assign({ until: Date.now() + Theme.notifications.finishedHold }, seen[id])
            }
            delete seen[id]
        }
        root.running = seen
        if (done)
            root.finishing = done
    }
    onUpdatesChanged: trackFinished()

    Timer {
        interval: 100
        repeat: true
        running: Object.keys(root.finishing).length > 0
        onTriggered: {
            const left = {}
            for (const id of Object.keys(root.finishing)) {
                if (root.finishing[id].until > Date.now())
                    left[id] = root.finishing[id]
            }
            if (Object.keys(left).length !== Object.keys(root.finishing).length)
                root.finishing = left
        }
    }

    // For the screenshot hook: the first update's menu, under that row's right end.
    property bool menuAsked: false
    Timer {
        running: root.menuAsked
        interval: 300
        repeat: true
        onTriggered: root.menuForScreenshot()
    }

    function menuForScreenshot() {
        menuAsked = true
        for (let i = 0; i < model.count; ++i) {
            const row = model.get(i).row
            if (row.type !== "update" && row.type !== "kid")
                continue
            const cell = list.itemAtIndex(i)
            if (!cell)
                return
            menuAsked = false
            const at = cell.mapToItem(root.contentItem, 0, 0)
            rowMenu.row = row.update
            rowMenu.popup(root.contentItem, root.width - rowMenu.width - 2 * Theme.layout.spacing * 3, at.y + cell.height)
            return
        }
    }

    // For the screenshot hook: the first Import row's menu.
    function importMenuForScreenshot() {
        for (let i = 0; i < model.count; ++i) {
            const row = model.get(i).row
            if (row.type !== "import")
                continue
            const cell = list.itemAtIndex(i)
            if (!cell)
                return
            const at = cell.mapToItem(root.contentItem, 0, 0)
            importMenu.notice = row.notice
            importMenu.popup(root.contentItem, root.width - importMenu.width - 2 * Theme.layout.spacing * 3, at.y + cell.height)
            return
        }
    }

    // For the screenshot hook: the crash card's menu.
    // The sample's row lands a few frames after the popover opens, so it tries again until it is there.
    function crashMenuForScreenshot(tries = 30) {
        for (let i = 0; i < model.count; ++i) {
            if (model.get(i).row.type !== "crash")
                continue
            const cell = list.itemAtIndex(i)
            if (!cell)
                break
            const at = cell.mapToItem(root.contentItem, 0, 0)
            crashMenu.popup(root.contentItem, root.width - crashMenu.width - 2 * Theme.layout.spacing * 3, at.y + cell.height)
            return
        }
        if (tries > 0)
            Qt.callLater(() => crashMenuForScreenshot(tries - 1))
    }

    // For the screenshot hook: the Lattis card's menu.
    function appMenuForScreenshot() {
        for (let i = 0; i < model.count; ++i) {
            if (model.get(i).row.type !== "app")
                continue
            const cell = list.itemAtIndex(i)
            if (!cell)
                return
            const at = cell.mapToItem(root.contentItem, 0, 0)
            appMenu.popup(root.contentItem, root.width - appMenu.width - 2 * Theme.layout.spacing * 3, at.y + cell.height)
            return
        }
    }

    // Lattis's own update waits for the others: it ends in a restart (which it asks for first).
    property bool appAfter: false

    function enqueue(ids, thenApp = false) {
        root.queue = root.queue.concat(ids.filter(id => !root.queue.includes(id)))
        if (thenApp)
            root.appAfter = true
        pump()
    }

    // Installer.update() answers through emulatorsChanged, which lands back here.
    function pump() {
        if (pumping)
            return
        pumping = true
        while (root.queue.length > 0 && !root.updates.some(u => stateOf(u) === "running")) {
            const id = root.queue[0]
            root.queue = root.queue.slice(1)
            if (infoOf(root.updates.find(u => u.id === id) ?? { id })?.unchecked)
                Installer.installAnyway(id)
            else
                Installer.update(id)
        }
        if (root.appAfter && root.queue.length === 0 && !root.updates.some(u => stateOf(u) === "running")) {
            root.appAfter = false
            AppUpdate.update()
        }
        pumping = false
    }

    Connections {
        target: Installer
        function onEmulatorsChanged() { root.pump() }
    }

    function updateAll() {
        root.expanded = true
        enqueue(root.updates.filter(u => ["idle", "failed"].includes(stateOf(u))).map(u => u.id),
                root.appShown && root.appState !== "downloading" && root.appState !== "ready" && root.canReplaceApp)
    }

    function closeSteam() {
        const e = GameRunner.closeSteamAndApply()
        if (e !== "")
            root.failed(qsTr("Couldn't apply the Steam changes"), e)
    }

    function closeHeroic() {
        const e = GameRunner.closeHeroicAndApply()
        if (e !== "")
            root.failed(qsTr("Couldn't apply the Heroic changes"), e)
    }

    function openFile(file) {
        const bad = GameRunner.openFile(file)
        if (bad !== "")
            root.failed(qsTr("Couldn't open the file"), qsTr("Could not open — path: %1").arg(bad))
    }

    // A friend's chat (a Messages row, or the whole list with no id) in Steam, which starts if it is closed.
    function openChat(steamId = "") {
        const e = steamId === "" ? SteamStatus.openFriends() : SteamStatus.openChat(steamId)
        if (e !== "")
            root.failed(qsTr("Couldn't open Steam"), e)
    }

    function restart() {
        AppUpdate.restart()
        if (AppUpdate.error !== "")
            root.failed(qsTr("Couldn't restart Lattis"), AppUpdate.error)
    }

    function toneOf(entry) {
        return entry.kind === "failed" ? "danger" : ["updated", "steam", "heroic", "backup"].includes(entry.kind) ? "success" : ""
    }

    function recentIcon(name) {
        return { check: Icons.check, save: Icons.save2Line, chip: Icons.cpu, warning: Icons.alertTriangleLine,
                 folder: Icons.folder, game: Icons.gamepadLine, manager: Icons.puzzle }[name] ?? Icons.check
    }

    // Where it opens. The press that closes it on a click outside lands before the click on the bell, which would
    // open it again: closedAt lets the window tell that click from a real one.
    property double closedAt: 0
    readonly property real edge: Theme.layout.margin
    readonly property int listMax: Theme.notifications.popoverMaxHeight - header.implicitHeight

    parent: Overlay.overlay
    width: Theme.notifications.popoverWidth
    padding: 0
    focus: true
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    x: {
        const a = anchorRect
        const wanted = place === "toolbar" ? a.x + (a.width - width) / 2
                     : a.x + a.width + Theme.notifications.gapBesideRail
        return Math.max(edge, Math.min(wanted, (parent?.width ?? width) - width - edge))
    }
    y: {
        const a = anchorRect
        const wanted = place === "rail" ? a.y + a.height + Theme.notifications.railOverhang - height
                     : place === "logo" ? a.y : a.y + a.height + Theme.notifications.gapBelowToolbar
        return Math.max(edge, Math.min(wanted, (parent?.height ?? height) - height - edge))
    }
    transformOrigin: place === "rail" ? Popup.BottomLeft : place === "logo" ? Popup.TopLeft : Popup.Top

    enter: Transition {
        NumberAnimation {
            property: "opacity"; from: 0; to: 1
            duration: root.instant ? 0 : Motion.fadeDuration(Theme.notifications.openDuration)
            easing.type: Motion.easingType; easing.bezierCurve: Motion.easingCurve
        }
        NumberAnimation {
            property: "scale"; from: Theme.notifications.openScale; to: 1
            duration: root.instant ? 0 : Motion.duration(Theme.notifications.openDuration)
            easing.type: Motion.easingType; easing.bezierCurve: Motion.easingCurve
        }
    }
    exit: Transition {
        NumberAnimation {
            property: "opacity"; to: 0
            duration: root.instant ? 0 : Motion.fadeDuration(Theme.notifications.closeDuration)
            easing.type: Motion.easingType; easing.bezierCurve: Motion.easingCurve
        }
        NumberAnimation {
            property: "scale"; to: Theme.notifications.openScale
            duration: root.instant ? 0 : Motion.duration(Theme.notifications.closeDuration)
            easing.type: Motion.easingType; easing.bezierCurve: Motion.easingCurve
        }
    }

    function spinCheckIcon() {
        if (checking && visible && !turn.running)
            turn.start()
    }
    onCheckingChanged: {
        checkedText = Notifications.checkedText()
        spinCheckIcon()
    }

    onAboutToShow: {
        root.shownCount += 1
        root.checkedText = Notifications.checkedText()
        list.positionViewAtBeginning()
        // Who is online is only as fresh as the last look; it looks at most once a minute.
        FriendsActivity.refreshPlaying()
    }
    onOpened: {
        root.forceActiveFocus(Qt.PopupFocusReason)
        spinCheckIcon()
    }
    onClosed: {
        closedAt = Date.now()
        rowMenu.close()
        appMenu.close()
        crashMenu.close()
        importMenu.close()
    }

    background: PopoverBackground {}

    // The window's shortcuts don't fire while this popup has the focus, so F6 closes it from in here.
    Shortcut {
        readonly property string action: "notifications"
        sequences: Actions.keys[action] ?? []
        enabled: root.visible && !Actions.recording
        onActivated: {
            root.instant = true
            root.close()
        }
    }

    // A text link beside a section's heading.
    component SectionLink: Item {
        id: link
        property string text
        // The last of the heading's links pulls right by its padding, so its text ends where the rows' buttons do.
        property bool pullEnd: false
        signal clicked()

        implicitWidth: label.implicitWidth + 2 * Theme.layout.spacingSmall + 2
        implicitHeight: label.implicitHeight + Theme.layout.spacingSmall
        Layout.rightMargin: pullEnd ? -(Theme.layout.spacingSmall + 1) : 0

        PlainLabel {
            id: label
            anchors.centerIn: parent
            text: link.text
            color: mouse.containsMouse ? Qt.lighter(Theme.notifications.linkText, Theme.notifications.linkHoverLighten)
                                       : Theme.notifications.linkText

            Behavior on color { enabled: Motion.fades; MotionColor {} }
            font.pixelSize: Theme.notifications.linkSize
        }
        MouseArea {
            id: mouse
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: link.clicked()
        }
    }

    // The small icon button at a row's right (the cross). Tab reaches it, which also shows what only shows on focus.
    component RowIcon: IconButton {
        plain: true
        implicitWidth: Theme.notifications.headerButtonSize - Theme.layout.spacingSmall
        implicitHeight: implicitWidth
        hoverTint: Theme.controls.buttonHoverBackground
        iconSize: Theme.notifications.tileIconSize - 2
        iconColor: Theme.notifications.mutedText
        activeFocusOnTab: true
    }

    // A row's ⋯: there while the pointer is over the row or it has the focus (`shown`), else only on its own focus.
    component MoreButton: RowIcon {
        property bool shown: false

        icon: Icons.more
        opacity: shown || activeFocus ? 1 : 0
        tip: qsTr("More")

        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
    }

    // The same press as the Lattis card's Update, after bringing the card into view.
    function updateApp() {
        for (let i = 0; i < model.count; ++i) {
            if (model.get(i).row.type === "app") {
                list.positionViewAtIndex(i, ListView.Contain)
                break
            }
        }
        if (canReplaceApp)
            AppUpdate.update()
        else
            GameRunner.openUrl(AppUpdate.releasePage)
    }

    ListModel {
        id: model
        dynamicRoles: true
    }

    contentItem: ColumnLayout {
        spacing: 0

        RowLayout {
            id: header
            Layout.fillWidth: true
            Layout.topMargin: Theme.notifications.headerTop
            Layout.leftMargin: Theme.notifications.headerLeft
            Layout.rightMargin: Theme.notifications.headerRight
            Layout.bottomMargin: Theme.notifications.headerBottom
            spacing: Theme.layout.spacingSmall

            PlainLabel {
                Layout.fillWidth: true
                text: qsTr("Notifications")
                color: Theme.palette.text
                font.pixelSize: Theme.font.headingSize
                font.weight: Theme.font.emphasisWeight
            }
            PlainLabel {
                text: root.checking ? qsTr("Checking…")
                    : root.checkedText !== "" ? root.checkedText
                    : qsTr("Not checked yet")
                color: Theme.notifications.timeText
                opacity: Theme.notifications.recentTimeOpacity
                font.pixelSize: Theme.notifications.detailSize
            }
            IconButton {
                plain: true
                implicitWidth: Theme.notifications.headerButtonSize
                implicitHeight: Theme.notifications.headerButtonSize
                hoverTint: Theme.controls.buttonHoverBackground
                tip: qsTr("Check for updates now")
                onClicked: root.checkRequested()

                Icon {
                    id: checkIcon
                    anchors.centerIn: parent
                    path: Icons.refresh
                    size: Theme.notifications.tileIconSize
                    color: Theme.notifications.timeText
                    opacity: parent.hovered ? 1 : Theme.notifications.recentTimeOpacity

                    // One turn at a time, so the icon finishes the turn it is in when the check ends.
                    RotationAnimator {
                        id: turn
                        target: checkIcon
                        from: 0
                        to: 360
                        duration: 700
                        onFinished: root.spinCheckIcon()
                    }
                }
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            // Where the rows are drawn, not contentHeight: that one drops only once a removed row has finished
            // collapsing, so the panel would hold its height and then jump.
            Layout.preferredHeight: Math.min(contentItem.childrenRect.y + contentItem.childrenRect.height + bottomMargin,
                                             root.listMax)
            clip: true
            model: model
            cacheBuffer: 100000
            bottomMargin: Theme.layout.spacing
            boundsBehavior: Flickable.StopAtBounds
            reuseItems: false

            // A removed row's collapse leaves contentHeight and the view's height one layout apart, so the bar
            // stays until the next scroll relayouts the view.
            onContentHeightChanged: settle.restart()
            Timer {
                id: settle
                interval: Motion.duration(Theme.notifications.collapseDuration) + 50
                onTriggered: list.forceLayout()
            }

            ScrollBar.vertical: SettingsScrollBar {
                id: bar
                thin: true
                onList: true
                trackless: true
                // Padding shrinks the track inside the bar, so the bar itself stays at the view's edge
                // and the handle ends clear of the panel's rounded corners.
                rightPadding: Theme.notifications.scrollbarInset
                topPadding: Theme.notifications.scrollbarEndInset
                bottomPadding: Theme.notifications.scrollbarEndInset
            }

            displaced: Transition {
                enabled: root.opened
                NumberAnimation {
                    property: "y"
                    duration: Motion.duration(Theme.notifications.collapseDuration)
                    easing.type: Easing.BezierSpline
                    easing.bezierCurve: [0.77, 0, 0.175, 1, 1, 1]
                }
            }

            delegate: Item {
                id: cell
                required property int index
                required property string key
                required property var row

                readonly property real gapTop: row.type === "app" ? Theme.layout.spacingSmall / 2 : 0
                readonly property real gapBottom: row.type === "app" ? Theme.layout.spacingSmall
                                                : row.type === "waiting" || row.type === "readonly" || row.type === "problem" || row.type === "backup" || row.type === "crash"
                                                  ? Theme.notifications.needsSpacing : 0
                readonly property real inset: Theme.notifications.listPadding

                width: ListView.view.width
                height: row.type === "kid" && !root.expanded ? 0
                        : content.item ? (content.item as Item).implicitHeight + gapTop + gapBottom : 0
                clip: true
                // The updates inside the group fade in as it opens.
                opacity: row.type === "kid" && !root.expanded ? 0 : 1

                Behavior on opacity {
                    enabled: cell.row.type === "kid" && Motion.fades
                    NumberAnimation {
                        duration: Motion.fadeDuration(Theme.notifications.groupDuration)
                        easing.type: Motion.easingType
                        easing.bezierCurve: Motion.easingCurve
                    }
                }

                Behavior on height {
                    enabled: cell.row.type === "kid" && Motion.on
                    NumberAnimation {
                        duration: Motion.duration(Theme.notifications.groupDuration)
                        easing.type: Motion.easingType
                        easing.bezierCurve: Motion.easingCurve
                    }
                }

                // A closed panel keeps its model changes until it opens: they land at once rather than play then.
                ListView.onRemove: {
                    if (root.opened)
                        removal.start()
                }

                SequentialAnimation {
                    id: removal
                    PropertyAction { target: cell; property: "ListView.delayRemove"; value: true }
                    ParallelAnimation {
                        NumberAnimation {
                            target: cell; property: "height"; to: 0
                            duration: Motion.duration(Theme.notifications.collapseDuration)
                            easing.type: Easing.BezierSpline
                            easing.bezierCurve: [0.77, 0, 0.175, 1, 1, 1]
                        }
                        NumberAnimation {
                            target: cell; property: "opacity"; to: 0
                            duration: Motion.fadeDuration(Theme.notifications.collapseDuration * 0.75)
                        }
                    }
                    PropertyAction { target: cell; property: "ListView.delayRemove"; value: false }
                }

                Loader {
                    id: content
                    x: cell.inset
                    y: cell.gapTop
                    // Beside the bar, not SettingsScrollBar.reserve: the panel is narrow, and the bar has as much room on
                    // its left as on its right.
                    width: cell.width - cell.inset - (bar.shown ? bar.thickness + 2 * Theme.notifications.scrollbarInset
                                                                : cell.inset)
                    sourceComponent: {
                        switch (cell.row.type) {
                        case "head": return headRow
                        case "waiting": return waitingRow
                        case "readonly": return readOnlyRow
                        case "problem": return problemRow
                        case "backup": return backupRow
                        case "crash": return crashRow
                        case "app": return appRow
                        case "message": return messageRow
                        case "update": return updateRow
                        case "group": return groupRow
                        case "kid": return updateRow
                        case "import": return importRow
                        case "calm": return calmRow
                        case "problems": return problemsRow
                        case "recent": return recentRow
                        }
                        return null
                    }
                }

                Component {
                    id: headRow

                    Item {
                        id: head
                        implicitHeight: Theme.notifications.sectionHeight

                        RowLayout {
                            anchors.fill: parent
                            anchors.leftMargin: Theme.notifications.sectionPadding
                            anchors.rightMargin: Theme.notifications.sectionPadding
                            anchors.bottomMargin: Theme.layout.spacingSmall
                            spacing: Theme.layout.spacingSmall

                            PlainLabel {
                                Layout.fillWidth: true
                                Layout.alignment: Qt.AlignBottom
                                text: Theme.font.labelUppercase ? cell.row.title.toUpperCase() : cell.row.title
                                color: Theme.notifications.sectionText
                                font.pixelSize: Theme.notifications.sectionSize
                                font.weight: Theme.font.emphasisWeight
                                font.letterSpacing: Theme.font.labelLetterSpacing
                            }
                            SectionLink {
                                Layout.alignment: Qt.AlignBottom
                                visible: cell.row.chat === true
                                pullEnd: true
                                text: qsTr("Open Steam chat")
                                onClicked: root.openChat()
                            }
                            SectionLink {
                                Layout.alignment: Qt.AlignBottom
                                visible: cell.row.notes === true
                                pullEnd: cell.row.all !== true
                                text: qsTr("Release notes")
                                onClicked: root.notesRequested("all", null)
                            }
                            SectionLink {
                                Layout.alignment: Qt.AlignBottom
                                visible: cell.row.all === true
                                pullEnd: true
                                text: qsTr("Update all")
                                onClicked: root.updateAll()
                            }
                            SectionLink {
                                Layout.alignment: Qt.AlignBottom
                                visible: cell.row.clear === true
                                pullEnd: true
                                text: qsTr("Clear")
                                onClicked: Notifications.clearRecent()
                            }
                        }
                    }
                }

                Component {
                    id: waitingRow

                    NotificationRow {
                        id: wait
                        readonly property bool steam: cell.row.launcher === "Steam"
                        readonly property bool closing: steam ? GameRunner.closingSteam : GameRunner.closingHeroic
                        needs: true
                        tone: "warning"
                        iconPath: steam ? Icons.steam : Icons.heroic
                        title: steam ? qsTr("Close Steam to apply changes") : qsTr("Close Heroic to apply changes")
                        detail: cell.row.games.map(g => g.title).join(", ")
                        actions: RowLayout {
                            spacing: Theme.layout.spacingSmall / 2

                            NotificationButton {
                                id: show
                                quiet: true
                                text: qsTr("Show")
                                tip: cell.row.games.length === 1 ? qsTr("Go to the game") : qsTr("Pick a game to go to, with what changed")
                                onClicked: {
                                    if (cell.row.games.length === 1) {
                                        root.gameRequested(cell.row.games[0].id)
                                    } else {
                                        waitingMenu.games = cell.row.games
                                        waitingMenu.toggle(show, 0, show.height)
                                    }
                                }
                            }
                            NotificationButton {
                                quiet: true
                                text: qsTr("Undo")
                                tip: wait.steam ? qsTr("Drops the changes waiting for Steam and keeps what Steam has")
                                                : qsTr("Drops the changes waiting for Heroic and keeps what Heroic has")
                                onClicked: root.undoRequested()
                            }
                            NotificationButton {
                                tint: "warning"
                                text: wait.closing ? (wait.steam ? qsTr("Closing Steam…") : qsTr("Closing Heroic…"))
                                                   : (wait.steam ? qsTr("Close Steam") : qsTr("Close Heroic"))
                                enabled: !wait.closing
                                tip: wait.steam ? qsTr("Closes Steam, writes these changes to it, and starts Steam again")
                                                : qsTr("Closes Heroic and writes these changes to it. Not while an Epic game runs.")
                                onClicked: wait.steam ? root.closeSteam() : root.closeHeroic()
                            }
                        }
                    }
                }

                Component {
                    id: readOnlyRow

                    NotificationRow {
                        needs: true
                        tone: "warning"
                        iconPath: Icons.lock
                        title: qsTr("Library opened read-only")
                        detail: cell.row.detail
                        tip: cell.row.tip
                        actionsShown: AppUpdate.available && root.appState !== "downloading" && root.appState !== "ready"
                        actions: NotificationButton {
                            tint: "warning"
                            text: qsTr("Update Lattis")
                            onClicked: root.updateApp()
                        }
                    }
                }

                Component {
                    id: backupRow

                    NotificationRow {
                        needs: true
                        tone: "danger"
                        iconPath: Icons.archiveLine
                        title: cell.row.title
                        detail: cell.row.detail
                        actions: RowLayout {
                            spacing: Theme.layout.spacingSmall / 2

                            NotificationButton {
                                quiet: true
                                text: qsTr("Open settings")
                                onClicked: root.backupSettingsRequested()
                            }
                            NotificationButton {
                                visible: cell.row.retry
                                tint: "danger"
                                text: qsTr("Try again")
                                onClicked: Notifications.retryBackup(cell.row.kind)
                            }
                        }
                    }
                }

                Component {
                    id: crashRow

                    NotificationRow {
                        id: crash
                        reveal: root.revealAll
                        needs: true
                        tone: "danger"
                        iconPath: Icons.alertTriangleLine
                        title: qsTr("Lattis closed unexpectedly last time")
                        detail: cell.row.detail
                        actions: RowLayout {
                            spacing: Theme.layout.spacingSmall / 2

                            MoreButton {
                                id: crashMore
                                shown: crash.active || crashMenu.visible
                                onClicked: crashMenu.toggle(crashMore, crashMore.width - crashMenu.width,
                                                            crashMore.height + Theme.layout.spacingSmall)
                            }
                            NotificationButton {
                                quiet: true
                                text: qsTr("Copy report")
                                onClicked: Notifications.copyCrashReport()
                            }
                            NotificationButton {
                                tint: "danger"
                                text: qsTr("Open log")
                                onClicked: root.openFile(Notifications.crashedLogPath)
                            }
                        }
                    }
                }

                Component {
                    id: problemRow

                    NotificationRow {
                        id: problem
                        readonly property string path: cell.row.path
                        readonly property int slash: path.lastIndexOf("/")
                        // toml++'s "Error while parsing key-value pair: " says what the parser was doing, not what is wrong.
                        readonly property string message: cell.row.text.replace(/^Error while parsing [a-z -]+:\s*/i, "")
                        needs: true
                        tone: "danger"
                        iconPath: Icons.fileAlert
                        title: path !== "" ? qsTr("%1 can't be read").arg(path.slice(slash + 1))
                                           : qsTr("Something is wrong with your files")
                        detail: path === "" ? cell.row.text
                              : [slash > 0 ? path.slice(0, slash) : "",
                                 cell.row.line > 0 ? qsTr("Line %1: %2").arg(cell.row.line).arg(message) : message]
                                    .filter(part => part !== "").join(" · ")
                        actions: RowLayout {
                            spacing: Theme.layout.spacingSmall / 2

                            NotificationButton {
                                visible: cell.row.file !== ""
                                tint: "danger"
                                text: qsTr("Open file")
                                onClicked: root.openFile(cell.row.file)
                            }
                            NotificationButton {
                                visible: cell.row.file === ""
                                quiet: true
                                pullEnd: true
                                text: qsTr("Show")
                                onClicked: root.problemsRequested()
                            }
                        }
                    }
                }

                Component {
                    id: appRow

                    NotificationRow {
                        id: app
                        readonly property bool downloading: root.appState === "downloading"
                        readonly property bool ready: root.appState === "ready"
                        readonly property bool failedState: root.appState === "failed"
                        card: true
                        reveal: root.revealAll
                        actionsShown: !downloading
                        title: qsTr("Lattis %1").arg(AppUpdate.latestVersion)
                        detail: ready ? qsTr("Downloaded. Restart Lattis to finish.")
                              : downloading ? (root.appProgress >= 0 ? qsTr("Downloading… %1%").arg(Math.round(root.appProgress * 100))
                                                                       : qsTr("Downloading…"))
                              : failedState && AppUpdate.error !== "" ? AppUpdate.error
                              : qsTr("You have %1").arg(Qt.application.version)
                        detailColor: failedState ? Theme.notifications.dangerColor : Theme.notifications.mutedText
                        progress: downloading ? Math.max(0, root.appProgress) : -1
                        detailWithBar: true
                        tileContent: Component {
                            DogLogo {
                                radius: Theme.notifications.tileRadius
                            }
                        }
                        actions: RowLayout {
                            spacing: Theme.layout.spacingSmall / 2

                            MoreButton {
                                id: appMore
                                visible: !app.ready
                                shown: app.active || appMenu.visible
                                onClicked: appMenu.toggle(appMore, appMore.width - appMenu.width, appMore.height + Theme.layout.spacingSmall)
                            }
                            NotificationButton {
                                visible: !app.ready
                                primary: true
                                text: !root.canReplaceApp ? qsTr("Open release page") : app.failedState ? qsTr("Try again") : qsTr("Update")
                                onClicked: root.canReplaceApp ? AppUpdate.update() : GameRunner.openUrl(AppUpdate.releasePage)
                            }
                            NotificationButton {
                                visible: app.ready
                                primary: true
                                text: qsTr("Restart now")
                                enabled: AppUpdate.runningGame === ""
                                tip: AppUpdate.runningGame !== "" ? qsTr("Close %1 first.").arg(AppUpdate.runningGame) : ""
                                onClicked: root.restart()
                            }
                        }
                    }
                }

                Component {
                    id: messageRow

                    NotificationRow {
                        id: message
                        readonly property var m: cell.row.message
                        // The text can be off or still on its way: then the line says how many.
                        readonly property bool hasText: m.text !== ""
                        readonly property bool pilled: hasText && m.count > 1
                        reveal: root.revealAll
                        clickable: true
                        tip: qsTr("Open the chat in Steam")
                        onClicked: root.openChat(m.steamId)
                        iconPath: m.avatar === "" ? Icons.mail : ""
                        presence: m.presence
                        tileContent: m.avatar !== "" ? avatarFace : null
                        title: m.name
                        detail: hasText ? m.text : qsTr("%n new message(s)", "", m.count)
                        stamp: m.when
                        actions: Item {
                            // 0: the time or the count at the right. 1: it has made room there for the cross.
                            property real shift: message.active ? 1 : 0
                            Behavior on shift { enabled: Motion.on; MotionNumber {} }

                            implicitWidth: (message.pilled ? count.implicitWidth + Theme.layout.spacingSmall : 0) + cross.implicitWidth
                            implicitHeight: cross.implicitHeight

                            PlainLabel {
                                id: count
                                x: parent.width - width - parent.shift * (cross.width + Theme.layout.spacingSmall)
                                anchors.verticalCenter: parent.verticalCenter
                                visible: message.pilled
                                text: qsTr("%n new", "", message.m.count)
                                color: Theme.notifications.messageNewText
                                font.pixelSize: Theme.notifications.timeSize
                            }
                            RowIcon {
                                id: cross
                                x: parent.width - width
                                opacity: message.active ? 1 : 0
                                visible: opacity > 0
                                enabled: message.active
                                scale: Motion.on ? 0.8 + 0.2 * parent.shift : 1
                                icon: Icons.close
                                tip: qsTr("Hide until they write again")
                                onClicked: Notifications.dismissMessage(message.m.steamId)

                                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                            }
                        }
                    }
                }

                Component {
                    id: avatarFace

                    ArtThumb {
                        aspect: 1
                        cornerRadius: Theme.notifications.tileRadius
                        color: Theme.notifications.tileBackground
                        source: cell.row.message?.avatar ?? ""
                        iconWhenEmpty: false
                    }
                }

                Component {
                    id: updateRow

                    NotificationRow {
                        id: line
                        readonly property var u: cell.row.update
                        readonly property bool kidRow: cell.row.type === "kid"
                        readonly property string status: root.stateOf(u)
                        readonly property var info: root.infoOf(u)
                        readonly property bool openable: status === "idle" && u.hasNotes
                        kid: kidRow
                        reveal: root.revealAll
                        iconPath: root.kindIcon(u)
                        tileImage: u.icon ?? ""
                        title: u.name
                        detail: status === "done" ? qsTr("Updated to %1").arg(u.version)
                              : status === "queued" ? qsTr("Waiting")
                              : status === "failed" ? (info?.error ?? qsTr("The update failed"))
                              : (kidRow ? "" : root.kindName(u) + " · ") + (u.from !== "" ? u.from + " → " : "") + u.version
                        detailColor: status === "done" ? Theme.notifications.successColor
                                   : status === "failed" ? Theme.notifications.dangerColor : Theme.notifications.mutedText
                        progress: status === "running" ? Math.max(0, info?.progress ?? 0) : -1
                        percent: status === "running" ? Math.round(Math.max(0, info?.progress ?? 0) * 100) + "%" : ""
                        clickable: openable
                        tip: openable ? qsTr("Release notes for %1").arg(u.version) : ""
                        onClicked: root.notesRequested("one", u)
                        actions: RowLayout {
                            spacing: Theme.layout.spacingSmall / 2

                            MoreButton {
                                id: more
                                visible: line.status === "idle" || line.status === "failed"
                                shown: line.active || rowMenu.visible && rowMenu.row.id === line.u.id
                                onClicked: {
                                    rowMenu.row = line.u
                                    rowMenu.toggle(more, more.width - rowMenu.width, more.height + Theme.layout.spacingSmall)
                                }
                            }
                            NotificationButton {
                                rowLit: line.active
                                visible: line.status === "idle" || line.status === "failed"
                                text: line.status === "failed" ? qsTr("Try again") : qsTr("Update")
                                onClicked: root.enqueue([line.u.id])
                            }
                            Icon {
                                visible: line.status === "done"
                                path: Icons.check
                                size: Theme.notifications.tileIconSize
                                color: Theme.notifications.successColor
                            }
                        }
                    }
                }

                Component {
                    id: groupRow

                    NotificationRow {
                        id: group
                        tone: "accent"
                        iconPath: Icons.download
                        title: qsTr("%n update(s)", "", cell.row.count)
                        detail: cell.row.running > 0 ? qsTr("Updating %1 of %2…").arg(cell.row.running).arg(cell.row.count) : cell.row.names
                        clickable: true
                        onClicked: root.expanded = !root.expanded
                        actions: Icon {
                            path: Icons.chevronDown
                            size: Theme.notifications.tileIconSize
                            color: Theme.notifications.mutedText
                            rotation: root.expanded ? 180 : 0

                            Behavior on rotation { enabled: Motion.on; NumberAnimation { duration: Motion.duration(Theme.notifications.groupDuration); easing.type: Motion.easingType; easing.bezierCurve: Motion.easingCurve } }
                        }
                    }
                }

                Component {
                    id: importRow

                    NotificationRow {
                        id: imported
                        readonly property var n: cell.row.notice
                        reveal: root.revealAll
                        iconPath: Icons.folder
                        title: n.title
                        detail: n.detail
                        wrapDetail: true
                        actions: RowLayout {
                            spacing: Theme.layout.spacingSmall / 2

                            MoreButton {
                                id: importMore
                                shown: imported.active || importMenu.visible && importMenu.notice.index === imported.n.index
                                onClicked: {
                                    importMenu.notice = imported.n
                                    importMenu.toggle(importMore, importMore.width - importMenu.width,
                                                      importMore.height + Theme.layout.spacingSmall)
                                }
                            }
                            NotificationButton {
                                rowLit: imported.active
                                visible: imported.n.folder !== ""
                                text: qsTr("Show")
                                onClicked: GameRunner.openUrl(imported.n.folder)
                            }
                        }
                    }
                }

                Component {
                    id: calmRow

                    ColumnLayout {
                        spacing: Theme.layout.spacingSmall

                        Item { Layout.preferredHeight: Theme.notifications.calmPadding + Theme.layout.spacingSmall }
                        Rectangle {
                            Layout.alignment: Qt.AlignHCenter
                            Layout.bottomMargin: Theme.layout.spacingSmall
                            implicitWidth: Theme.notifications.calmTileSize
                            implicitHeight: Theme.notifications.calmTileSize
                            radius: Theme.notifications.calmTileRadius
                            color: Qt.alpha(Theme.notifications.successColor, Theme.notifications.tileOpacity)

                            Icon {
                                anchors.centerIn: parent
                                path: Icons.bellCheck
                                size: Theme.notifications.calmIconSize
                                color: Theme.notifications.successColor
                            }
                        }
                        PlainLabel {
                            Layout.alignment: Qt.AlignHCenter
                            text: qsTr("All caught up")
                            color: Theme.palette.text
                            font.pixelSize: Theme.notifications.calmTitleSize
                            font.weight: Theme.font.emphasisWeight
                        }
                        PlainLabel {
                            Layout.alignment: Qt.AlignHCenter
                            // With nothing under it, as much room below as there is above the tile, header included.
                            Layout.bottomMargin: cell.row.alone === true
                                ? header.height + header.Layout.topMargin + header.Layout.bottomMargin + Theme.notifications.calmPadding
                                  + 2 * Theme.layout.spacingSmall - list.bottomMargin
                                : Theme.notifications.calmPadding - Theme.layout.spacingSmall
                            text: qsTr("Nothing needs your attention.")
                            color: Theme.notifications.mutedText
                            font.pixelSize: Theme.notifications.detailSize
                        }
                    }
                }

                Component {
                    id: problemsRow

                    NotificationRow {
                        id: minor
                        iconPath: Icons.alertTriangleLine
                        title: qsTr("%n line(s) skipped", "", cell.row.count)
                        detail: qsTr("Nothing is blocked")
                        clickable: true
                        onClicked: root.problemsRequested()
                        actions: Icon {
                            path: Icons.chevronRight
                            size: Theme.notifications.tileIconSize
                            color: minor.hovered ? Theme.palette.text : Theme.notifications.timeText
                            opacity: minor.hovered ? 1 : Theme.notifications.timeOpacity
                        }
                    }
                }

                Component {
                    id: recentRow

                    NotificationRow {
                        id: recent
                        readonly property var e: cell.row.entry
                        reveal: root.revealAll
                        titleColor: Theme.notifications.recentTitle
                        titleWeight: Theme.notifications.recentTextWeight
                        clickable: e.notes !== "" && e.notesRef !== ""
                        tip: clickable ? qsTr("Release notes for %1").arg(e.notesRef.slice(e.notesRef.lastIndexOf("|") + 1)) : ""
                        onClicked: root.notesRequested("recent", e)
                        tone: root.toneOf(e)
                        iconPath: root.recentIcon(e.icon)
                        tileImage: e.image
                        title: e.title
                        strong: e.strong
                        detail: e.detail
                        stamp: e.when
                        actions: Item {
                            implicitWidth: cross.implicitWidth
                            implicitHeight: cross.implicitHeight

                            RowIcon {
                                id: cross
                                x: parent.width - width
                                opacity: recent.active ? 1 : 0
                                visible: opacity > 0
                                enabled: recent.active
                                scale: Motion.on ? 0.8 + 0.2 * opacity : 1
                                icon: Icons.close
                                tip: qsTr("Remove")
                                onClicked: Notifications.dismissRecent(recent.e.id)

                                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                            }
                        }
                    }
                }
            }
        }
    }

    WaitingGamesMenu {
        id: waitingMenu
        onGameRequested: id => root.gameRequested(id)
    }

    SettingsMenu {
        id: appMenu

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

    SettingsMenu {
        id: rowMenu
        property var row: ({})

        minWidth: Theme.notifications.menuMinWidth
        pops: true
        popDirection: "below"

        SettingsMenuItem {
            want: rowMenu.row.hasNotes === true
            text: qsTr("Release notes for %1").arg(rowMenu.row.version ?? "")
            onTriggered: Qt.callLater(() => root.notesRequested("one", rowMenu.row))
        }
        SettingsMenuItem {
            want: (rowMenu.row.url ?? "") !== ""
            text: UpdateInfo.pageText(rowMenu.row.url)
            onTriggered: GameRunner.openUrl(rowMenu.row.url)
        }
        SettingsMenuItem {
            text: qsTr("Go to %1").arg(rowMenu.row.name ?? "")
            onTriggered: Qt.callLater(() => root.goToRequested(rowMenu.row))
        }
        SettingsMenuItem {
            text: qsTr("Skip this version")
            hint: qsTr("Until a newer one is out")
            onTriggered: Installer.skipUpdate(rowMenu.row.id)
        }
    }

    SettingsMenu {
        id: crashMenu

        minWidth: Theme.notifications.menuMinWidth
        pops: true
        popDirection: "below"

        SettingsMenuItem {
            text: qsTr("Hide this notice")
            onTriggered: Notifications.dismissCrash()
        }
    }

    SettingsMenu {
        id: importMenu
        property var notice: ({})

        minWidth: Theme.notifications.menuMinWidth
        pops: true
        popDirection: "below"

        SettingsMenuItem {
            text: qsTr("Hide this notice")
            hint: qsTr("The folders stay")
            onTriggered: Backups.dismissNotice(importMenu.notice.index)
        }
        SettingsMenuItem {
            want: importMenu.notice.canDelete === true
            danger: true
            text: qsTr("Delete…")
            onTriggered: Qt.callLater(() => deletePrompt.ask(importMenu.notice))
        }
    }

    ImportDeletePrompt {
        id: deletePrompt
        onFailed: (title, error) => root.failed(title, error)
        onDeleted: notice => Notifications.addRecent({
            kind: "imports",
            icon: "folder",
            title: qsTr("Moved %1 set aside by an import to the trash").arg(notice.places),
            detail: notice.size !== "" ? qsTr("%1 freed").arg(notice.size) : ""
        })
    }
}
