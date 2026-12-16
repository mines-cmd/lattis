pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts

// See docs/code/qml.md.
FocusScope {
    id: root

    property real dragReserve: 0
    property var overview: ({})
    property bool achievementsRead: false
    // The app ids ProtonDB is still to be asked about, one at a time at the pace ProtonDb keeps.
    property var protonQueue: []
    property bool protonAsking: false
    readonly property bool loaded: overview.games !== undefined
    // Replacing `overview` remakes every card, ~40 ms on the main thread, so the results are kept between
    // opens and a refresh that shows nothing new is dropped; one that does waits for the rise to end.
    property string overviewKey: ""
    property var pendingOverview: null
    property bool revealed: false
    readonly property bool revealedCards: loaded && revealed
    property real barsGrow: 1

    // Three columns of cards, two below compactWidth, one below narrowWidth.
    readonly property int columns: Theme.overview.compactWidth > 0 && width < Theme.overview.compactWidth
        ? (Theme.overview.narrowWidth > 0 && width < Theme.overview.narrowWidth ? 1 : 2) : 3
    readonly property real sideMargin: 2 * Theme.layout.margin
    readonly property real contentWidth: Math.min(Theme.overview.maxWidth, width - 2 * sideMargin)
    readonly property var continuePlaying: overview.continuePlaying ?? []

    onLoadedChanged: if (!loaded) stacks.reset()

    function cardShown(name: string): bool {
        return !General.overviewHidden.includes(name)
    }

    // The full-width cards sit in rows 0-1 above the columns (row 2) and 3-4 below them.
    function rowOf(name: string): int {
        const above = General.overviewAbove.indexOf(name)
        return above >= 0 ? above : 3 + General.overviewBelow.indexOf(name)
    }

    function rowVisible(name: string): bool {
        return cardShown(name) && (name !== "continue_playing" || continuePlaying.length > 0)
    }

    // The entry next to `name` in `order` that is on screen (a hidden or empty card in between is skipped), or "".
    function neighbour(order, name: string, step: int, isShown): string {
        for (let i = order.indexOf(name) + step; i >= 0 && i < order.length; i += step)
            if (isShown(order[i]))
                return order[i]
        return ""
    }

    function swapped(order, a: string, b: string) {
        const out = order.slice()
        out[order.indexOf(a)] = b
        out[order.indexOf(b)] = a
        return out
    }

    function report(error: string) {
        if (error !== "")
            failed(qsTr("Couldn't save the layout"), error)
    }

    // The first change fixes the columns to where the cards are on screen now, so nothing else moves.
    function fixColumns(): var {
        const lists = stacks.currentLists()
        if (General.overviewAutomatic)
            report(General.setOverviewColumns(lists.left, lists.right))
        return lists
    }

    function openCardMenu(name: string, item: Item, position: point) {
        if (editing)
            return
        cardMenu.active = true
        const menu = cardMenu.item
        const isRow = name === "tiles" || name === "continue_playing"
        menu.card = name
        menu.canLeft = menu.canRight = menu.canBelow = menu.canAbove = false
        if (isRow) {
            const order = General.overviewAbove.includes(name) ? General.overviewAbove : General.overviewBelow
            menu.canUp = neighbour(order, name, -1, rowVisible) !== ""
            menu.canDown = neighbour(order, name, 1, rowVisible) !== ""
            menu.canBelow = General.overviewAbove.includes(name)
            menu.canAbove = !menu.canBelow
        } else {
            const lists = stacks.currentLists()
            const order = stacks.count === 1 ? lists.left.concat(lists.right)
                : lists.left.includes(name) ? lists.left : lists.right
            menu.canUp = neighbour(order, name, -1, stacks.isShown) !== ""
            menu.canDown = neighbour(order, name, 1, stacks.isShown) !== ""
            if (stacks.count === 2) {
                menu.canLeft = !lists.left.includes(name)
                menu.canRight = !menu.canLeft
            }
        }
        menu.popup(item, position.x, position.y)
    }

    function hideCard(name: string) {
        if (name !== "tiles" && name !== "continue_playing")
            fixColumns()
        report(General.setOverviewHidden(General.overviewHidden.concat(name)))
    }

    function moveCard(name: string, step: int) {
        if (name === "tiles" || name === "continue_playing") {
            const above = General.overviewAbove.includes(name)
            const order = above ? General.overviewAbove : General.overviewBelow
            const other = neighbour(order, name, step, rowVisible)
            if (other === "")
                return
            const next = swapped(order, name, other)
            report(General.setOverviewRows(above ? next : General.overviewAbove, above ? General.overviewBelow : next))
            return
        }
        const lists = fixColumns()
        const joined = stacks.count === 1
        const order = joined ? lists.left.concat(lists.right) : lists.left.includes(name) ? lists.left : lists.right
        const other = neighbour(order, name, step, stacks.isShown)
        if (other === "")
            return
        const next = swapped(order, name, other)
        if (joined)
            report(General.setOverviewColumns(next.slice(0, lists.left.length), next.slice(lists.left.length)))
        else if (order === lists.left)
            report(General.setOverviewColumns(next, lists.right))
        else
            report(General.setOverviewColumns(lists.left, next))
    }

    function moveToColumn(name: string, side: int) {
        const lists = fixColumns()
        const from = side === 0 ? lists.right : lists.left
        const to = side === 0 ? lists.left : lists.right
        from.splice(from.indexOf(name), 1)
        to.splice(stacks.slotIn(to, name), 0, name)
        report(General.setOverviewColumns(lists.left, lists.right))
    }

    function moveRowCard(name: string, above: bool) {
        const rows = [General.overviewAbove.filter(n => n !== name), General.overviewBelow.filter(n => n !== name)]
        // Next to the columns, so the card stays where it was in relation to them.
        if (above)
            rows[0].push(name)
        else
            rows[1].unshift(name)
        report(General.setOverviewRows(rows[0], rows[1]))
    }

    // Edit mode: the cards show whether or not they have anything, each with a grip and an eye.
    property bool editing: false
    property point dragScene
    property string rowDrag: ""
    property real rowGrab: 0
    property real rowDy: 0
    property bool rowSettling: false
    property var rowTarget: null
    property bool rowDropped: false
    property real rowLineY: 0
    property real rowFinalY: 0
    readonly property bool dragging: stacks.dragName !== "" || (rowDrag !== "" && !rowSettling)
    readonly property real scrollEdge: 48
    readonly property real scrollSpeed: 14

    Behavior on rowDy { enabled: Motion.on && root.rowSettling; MotionNumber { speed: "normal" } }

    function isRow(name: string): bool {
        return name === "tiles" || name === "continue_playing"
    }

    function startEditing() {
        editing = true
        forceActiveFocus()
    }

    function editForScreenshot(spec: string) {
        startEditing()
        const [name, dx, dy] = spec.split(":")
        if (!name)
            return
        const item = isRow(name) ? rowItem(name) : stacks.cardNamed(name)
        const center = item.mapToItem(null, item.width / 2, item.height / 2)
        dragStart(name, center)
        dragMove(name, Qt.point(center.x + parseInt(dx), center.y + parseInt(dy)))
    }

    // After unfolding Save backups: the page scrolls just enough to show the list's first rows, never past the card's top.
    function showSavesList() {
        const area = savesCard.listArea()
        const at = savesCard.mapToItem(flick.contentItem, area.x, area.y).y
        const cardTop = savesCard.mapToItem(flick.contentItem, 0, 0).y
        const want = at + area.height - (flick.contentY + flick.height - Theme.layout.margin - Theme.layout.spacing)
        if (want <= 0)
            return
        scrollTo.stop()
        scrollTo.to = Math.min(flick.contentY + want, cardTop - Theme.layout.margin,
                               Math.max(0, flick.contentHeight - flick.height))
        scrollTo.restart()
    }

    function deleteBackup() {
        if (visible && !editing)
            savesCard.deleteBackup()
    }

    // Each shown card's column, place and height, one line, for comparing the page before and after the Save backups card unfolds.
    function cardPlaces(): string {
        const places = []
        for (let i = 0; i < stacks.children.length; ++i) {
            const card = stacks.children[i]
            if (card.visible)
                places.push("%1:%2@%3,%4/%5".arg(card.name).arg(card.column).arg(Math.round(card.x)).arg(Math.round(card.y)).arg(Math.round(card.height)))
        }
        return places.join(" ")
    }

    // "<key>" opens that key's row; ";place=<n|last>" moves the card to that place among the shown ones in the deal order;
    // ";cycle" unfolds it, folds it again and logs where every card is at each step (the window's screenshot is of the end);
    // ";scroll" scrolls the page to its end after unfolding; ";folded" only logs.
    function savesForScreenshot(spec: string) {
        const [head, ...options] = spec.split(";")
        const key = head.split("/")[1] ?? ""
        const option = name => options.find(o => o.startsWith(name))?.slice(name.length)
        const place = option("place=")
        // Once the page has its results, so that the cards that are shown are known.
        const placeCard = () => {
            // The children are in the deal order, which only putting them back one after the other changes.
            const reveal = stacks.cardNamed("saves")
            const others = Array.from(stacks.children).filter(card => card !== reveal)
            const shown = others.filter(card => card.visible)
            const index = place === "last" ? shown.length : Math.max(0, parseInt(place) - 1)
            const at = index >= shown.length ? others.length : others.indexOf(shown[index])
            others.splice(at, 0, reveal)
            for (const card of others) {
                card.parent = null
                card.parent = stacks
            }
            stacks.reset()
        }
        const steps = place !== undefined ? [placeCard] : []
        const log = label => console.info("overview %1: %2".arg(label).arg(cardPlaces()))
        const unfold = () => {
            savesCard.unfold()
            if (key !== "")
                Qt.callLater(() => savesCard.openKey(key))
        }
        if (options.includes("cycle")) {
            steps.push(() => log("folded"), unfold, () => log("unfolded"), () => savesCard.fold(), () => log("folded again"))
        } else if (options.includes("folded")) {
            const seeCard = () => {
                const top = savesCard.mapToItem(flick.contentItem, 0, 0).y - Theme.layout.margin
                flick.contentY = Math.max(0, Math.min(top, flick.contentHeight - flick.height))
            }
            // The page settles for a few seconds (answers arrive, cards re-deal), so ask more than once.
            steps.push(() => log("folded"), seeCard, seeCard, seeCard)
        } else {
            // The list has no rows until the folder is read: ask for the key again once it has.
            steps.push(unfold, () => key !== "" && savesCard.openKey(key), () => log("unfolded"))
            if (options.includes("scroll"))
                steps.push(() => { flick.contentY = Math.max(0, flick.contentHeight - flick.height) })
        }
        // ";export" opens the Export all backups dialog; ";export=newest,nostrangers" with the other choices.
        const exportOption = options.find(o => o === "export" || o.startsWith("export="))
        if (exportOption !== undefined) {
            const choices = exportOption.slice(7).split(",")
            steps.push(() => savesCard.askExport(choices.includes("newest"), !choices.includes("nostrangers")))
        }
        savesTimer.steps = steps
        savesTimer.restart()
    }

    function stopEditing() {
        cancelDrag()
        editing = false
        forceActiveFocus()
    }

    function toggleHidden(name: string) {
        if (General.overviewHidden.includes(name))
            report(General.setOverviewHidden(General.overviewHidden.filter(n => n !== name)))
        else
            hideCard(name)
    }

    function layoutNow(): var {
        return {
            automatic: General.overviewAutomatic,
            left: Array.from(General.overviewLeft),
            right: Array.from(General.overviewRight),
            hidden: Array.from(General.overviewHidden),
            above: Array.from(General.overviewAbove),
            below: Array.from(General.overviewBelow)
        }
    }

    function resetLayout() {
        cancelDrag()
        const before = layoutNow()
        const error = General.resetOverviewLayout()
        report(error)
        stacks.reset()
        const left = JSON.stringify(layoutNow())
        if (error !== "" || left === JSON.stringify(before))
            return
        undoOffered(qsTr("Overview layout reset"), {
            text: qsTr("Undo"),
            isUndo: true,
            run: () => {
                if (JSON.stringify(layoutNow()) !== left) {
                    failed(qsTr("Couldn't undo"), qsTr("The layout has changed since, so it was left as it is"))
                    return false
                }
                const problem = (before.automatic ? "" : General.setOverviewColumns(before.left, before.right))
                    || General.setOverviewHidden(before.hidden)
                    || General.setOverviewRows(before.above, before.below)
                report(problem)
                stacks.reset()
                return problem === ""
            }
        })
    }

    function dragStart(name: string, scene: point) {
        dragScene = scene
        if (isRow(name))
            rowDragStart(name)
        else
            stacks.startDrag(name, scene)
    }

    function dragMove(name: string, scene: point) {
        dragScene = scene
        if (isRow(name))
            rowDragMove()
        else
            stacks.moveDrag(scene)
    }

    function dragEnd(name: string, drop: bool) {
        if (isRow(name))
            rowDragEnd(drop)
        else
            stacks.endDrag(drop)
    }

    function cancelDrag() {
        if (stacks.dragName !== "")
            stacks.endDrag(false)
        if (rowDrag !== "") {
            rowSettleTimer.stop()
            rowSettling = false
            rowDy = 0
            rowDrag = ""
            rowTarget = null
        }
    }

    function rowItem(name: string): Item {
        return name === "tiles" ? tilesSlot : continueReveal
    }

    function rowDragStart(name: string) {
        const item = rowItem(name)
        rowGrab = board.mapFromItem(null, dragScene.x, dragScene.y).y - item.y
        rowSettling = false
        rowDy = 0
        rowDrag = name
        rowDragMove()
    }

    // Where the dragged row would land among the others, by its center against theirs.
    function rowDragMove() {
        if (rowDrag === "" || rowSettling)
            return
        const item = rowItem(rowDrag)
        rowDy = board.mapFromItem(null, dragScene.x, dragScene.y).y - rowGrab - item.y
        const center = item.y + rowDy + item.height / 2
        const above = General.overviewAbove.filter(n => n !== rowDrag)
        const below = General.overviewBelow.filter(n => n !== rowDrag)
        const onScreen = n => rowItem(n).visible
        const slots = above.filter(onScreen).concat(["stacks"], below.filter(onScreen))
        const itemOf = n => n === "stacks" ? stacks : rowItem(n)
        let index = 0
        while (index < slots.length && center >= itemOf(slots[index]).y + itemOf(slots[index]).height / 2)
            ++index
        const aboveCount = slots.indexOf("stacks")
        // A name's place in the full list, which also holds hidden and empty cards: before the next one on screen.
        const place = (list, next) => next === undefined ? list.length : list.indexOf(next)
        const target = { above: above.slice(), below: below.slice() }
        if (index <= aboveCount)
            target.above.splice(place(above, slots[index] === "stacks" ? undefined : slots[index]), 0, rowDrag)
        else
            target.below.splice(place(below, slots[index]), 0, rowDrag)
        rowTarget = target
        rowFinalY = 0
        for (let i = 0; i < index; ++i)
            rowFinalY += itemOf(slots[i]).height + Theme.overview.sectionSpacing
        rowLineY = index === 0 ? itemOf(slots[0]).y - Theme.overview.sectionSpacing / 2
            : itemOf(slots[index - 1]).y + itemOf(slots[index - 1]).height + Theme.overview.sectionSpacing / 2
    }

    function rowDragEnd(drop: bool) {
        if (rowDrag === "" || rowSettling)
            return
        const changed = drop && rowTarget !== null
            && (rowTarget.above.join() !== General.overviewAbove.join() || rowTarget.below.join() !== General.overviewBelow.join())
        rowDropped = changed
        rowDy = changed ? rowFinalY - rowItem(rowDrag).y : 0
        rowSettling = true
        rowSettleTimer.interval = Motion.duration(Motion.speedMs("normal"))
        rowSettleTimer.restart()
    }

    function finishRowDrag() {
        const target = rowTarget
        const changed = rowDropped
        rowSettling = false
        rowDy = 0
        rowDrag = ""
        rowTarget = null
        rowDropped = false
        if (changed)
            report(General.setOverviewRows(target.above, target.below))
    }

    // A drag held near the top or bottom of the view scrolls it, faster the closer it gets.
    function autoScroll() {
        const y = flick.mapFromItem(null, dragScene.x, dragScene.y).y
        const edge = Math.min(scrollEdge, flick.height / 4)
        let step = 0
        if (y < edge)
            step = -scrollSpeed * Math.min(1, (edge - y) / edge)
        else if (y > flick.height - edge)
            step = scrollSpeed * Math.min(1, (y - flick.height + edge) / edge)
        const target = Math.max(0, Math.min(flick.contentHeight - flick.height, flick.contentY + step))
        if (step === 0 || target === flick.contentY)
            return
        flick.contentY = target
        const name = stacks.dragName !== "" ? stacks.dragName : rowDrag
        dragMove(name, dragScene)
    }

    signal failed(string title, string error)
    signal undoOffered(string text, var link)
    signal attentionRequested(string kind)
    signal closeRequested()
    signal filterRequested(string platform, var statuses, var tags)
    signal yearRequested(int year)
    signal allBySizeRequested()
    signal gameRequested(string id)
    signal playRequested(string id)
    signal propertiesRequested(string id)
    signal statsRequested()

    function warmUp() {
        if (!loaded)
            Library.overview()
    }

    function start() {
        savesCard.reset()
        stopAskingProtonDb()
        Library.overview()
        revealed = false
        revealed = true
        if (loaded) {
            regrowIn.running = false
            regrowIn.running = true
        }
        sinkOut.running = false
        riseIn.running = false
        riseIn.running = true
        forceActiveFocus()
    }

    // Free space moves with every write to the drive; only what the Storage card prints counts.
    function keyOf(result): string {
        return JSON.stringify(result, (key, value) => key === "free" ? Library.sizeText(value) : value)
    }

    function applyOverview(result) {
        pendingOverview = null
        const key = keyOf(result)
        if (key === overviewKey)
            return
        overviewKey = key
        overview = result
    }

    function stopAskingProtonDb() {
        protonQueue = []
        protonAsking = false
        askWatchdog.stop()
        protonRefresh.stop()
    }

    function askProtonDb() {
        while (protonQueue.length > 0) {
            const appId = protonQueue.shift()
            if (ProtonDb.request(appId)) {
                protonAsking = true
                askWatchdog.restart()
                return
            }
        }
        protonAsking = false
        askWatchdog.stop()
    }

    function leave() {
        cancelDrag()
        editing = false
        stopAskingProtonDb()
        riseIn.running = false
        sinkOut.running = false
        sinkOut.running = true
    }

    function hoursText(minutes: int): string {
        return minutes <= 0 ? qsTr("0 min") : Library.shortPlayTime(minutes)
    }

    function daysText(minutes: int): string {
        return minutes < 1440 ? qsTr("Less than a day of your life") : qsTr("%1 days of your life").arg((minutes / 1440).toFixed(1))
    }

    function openTile(target: string) {
        if (target === "stats")
            statsRequested()
        else if (target === "steam")
            filterRequested("steam", [], [])
        else
            filterRequested("", target === "backlog" ? ["not_started"] : [], [])
    }

    // Steam is the only source with achievements, so the tile says it covers Steam games and not the library.
    function achievementsTile(o): var {
        const a = o.achievements
        const tile = { label: qsTr("Achievements"), icon: Icons.medal, color: Theme.palette.text, target: "steam" }
        if (a === undefined)
            return Object.assign(tile, { value: "…", sub: qsTr("Reading Steam games") })
        if (a.total <= 0)
            return Object.assign(tile, { value: "–", sub: qsTr("No achievements in Steam games") })
        return Object.assign(tile, { value: qsTr("%1%").arg(Math.floor(100 * a.unlocked / a.total)),
                                     sub: qsTr("%n perfect · Steam games", "", a.perfect) })
    }

    readonly property var tiles: {
        const o = overview
        if (!loaded)
            return []
        return [
            { label: qsTr("Games"), value: String(o.games), icon: Icons.stackLine, color: Theme.palette.text,
              sub: qsTr("%1 installed on %n platform(s)", "", o.platforms).arg(o.installed), target: "all" },
            { label: qsTr("Hours played"), value: hoursText(o.minutes), icon: Icons.timeLine, color: Theme.overview.tilePrimaryValue,
              sub: daysText(o.minutes), target: "stats" },
            { label: qsTr("Backlog"), value: String(o.backlog), icon: Icons.calendarCheckLine, color: Theme.palette.text,
              sub: o.games > 0 ? qsTr("%1% of the library").arg(Math.round(100 * o.backlog / o.games)) : qsTr("Nothing in the library"), target: "backlog" },
            achievementsTile(o)
        ]
    }

    Keys.onEscapePressed: {
        if (root.dragging || root.rowDrag !== "")
            root.cancelDrag()
        else if (root.editing)
            root.stopEditing()
        else
            root.closeRequested()
    }
    Keys.onPressed: event => {
        const page = flick.height - Theme.layout.margin
        const line = Theme.overview.sectionSpacing * 4
        const steps = { [Qt.Key_Down]: line, [Qt.Key_Up]: -line, [Qt.Key_PageDown]: page, [Qt.Key_PageUp]: -page }
        const top = Math.max(0, flick.contentHeight - flick.height)
        if (event.key === Qt.Key_Home)
            flick.contentY = 0
        else if (event.key === Qt.Key_End)
            flick.contentY = top
        else if (event.key in steps)
            flick.contentY = Math.max(0, Math.min(top, flick.contentY + steps[event.key]))
        else
            return
        event.accepted = true
    }

    OverviewPlatformInfo {
        id: platformInfo
        platformList: root.overview.platformList ?? []
    }

    Connections {
        target: Library
        function onOverviewReady(result) {
            if (root.loaded && riseIn.running)
                root.pendingOverview = result
            else
                root.applyOverview(result)
            root.protonQueue = result.protonDbPending ?? []
            if (!askWatchdog.running && root.visible)
                root.askProtonDb()
            // The pass can end before the first answer lands, which then has no achievements.
            if (root.achievementsRead && result.achievements === undefined)
                Library.overview()
        }
        function onOverviewAchievementsRead() {
            root.achievementsRead = true
            // Also while hidden, so the results kept for the next open have them.
            if (root.loaded)
                Library.overview()
        }
        function onGamesChanged() {
            if (root.visible && root.loaded)
                Library.overview()
        }
    }

    Connections {
        target: GameSaves
        function onBackupsChanged() {
            if (root.loaded)
                Library.overview()
        }
    }

    // The singleton is only built when the page asks, and only listened to while it does.
    Connections {
        target: root.protonAsking ? ProtonDb : null
        function onChanged() {
            if (!protonRefresh.running)
                protonRefresh.start()
            root.askProtonDb()
        }
    }

    // Another part of the app can take the one request ProtonDb holds, which leaves no answer to wait for.
    Timer {
        id: askWatchdog
        interval: 15000
        onTriggered: root.askProtonDb()
    }

    // The card fills in over a minute or two; it is worked out again now and then, not for each answer.
    Timer {
        id: protonRefresh
        interval: 8000
        onTriggered: if (root.visible && root.loaded) Library.overview()
    }

    MotionNumber {
        id: riseIn
        target: rise
        property: "y"
        from: Theme.overview.pageOffset
        to: 0
        speed: "slow"
        onStopped: if (root.pendingOverview && rise.y === 0) root.applyOverview(root.pendingOverview)
    }

    MotionNumber {
        id: regrowIn
        target: root
        property: "barsGrow"
        from: 0
        to: 1
        speed: "slow"
    }

    // Not riseIn reversed: that saves its movement for the end, when the page has all but faded.
    MotionNumber {
        id: sinkOut
        target: rise
        property: "y"
        to: Theme.overview.pageOffset
        speed: "normal"
    }

    Surface {
        anchors.fill: parent
        fill: Theme.palette.background
        fillEnd: Theme.palette.backgroundEnd
        direction: Theme.palette.gradientDirection
    }

    Item {
        width: parent.width - root.dragReserve
        height: Theme.layout.margin + Theme.layout.toolbarHeight + Theme.layout.spacing

        DragHandler {
            target: null
            enabled: !(root.Window.window?.toolbarHovered ?? false)
            grabPermissions: PointerHandler.CanTakeOverFromAnything
            onActiveChanged: if (active) root.Window.window.startSystemMove()
        }
    }

    ChromeButton {
        x: Theme.layout.margin
        y: Theme.layout.margin
        icon: Icons.arrowUp
        iconRotation: -90
        label: qsTr("Back to games")
        tip: qsTr("Back to games (Esc)")
        onClicked: root.closeRequested()
    }

    Flickable {
        id: flick

        y: Theme.layout.margin + Theme.layout.toolbarHeight + Theme.layout.spacing
        width: parent.width
        height: parent.height - y
        clip: true
        contentWidth: width
        contentHeight: content.implicitHeight + 2 * root.sideMargin
        boundsBehavior: Flickable.StopAtBounds

        ColumnLayout {
            id: content
            transform: Translate { id: rise }

            x: (flick.width - width) / 2
            width: root.contentWidth
            spacing: Theme.overview.sectionSpacing

            RowLayout {
                Layout.fillWidth: true
                spacing: Theme.layout.spacing

                Label {
                    text: qsTr("Library overview")
                    color: Theme.palette.text
                    font.pixelSize: Theme.overview.titleSize
                    font.weight: Theme.font.emphasisWeight
                }
                Item { Layout.fillWidth: true }
                ChromeButton {
                    visible: !root.editing
                    icon: Icons.layoutMasonryLine
                    label: qsTr("Customize")
                    tip: qsTr("Hide cards and choose where they go")
                    onClicked: root.startEditing()
                }
                ChromeButton {
                    visible: root.editing
                    icon: Icons.undo
                    label: qsTr("Reset layout")
                    tip: qsTr("Show every card and place them automatically")
                    onClicked: root.resetLayout()
                }
                ChromeButton {
                    visible: root.editing
                    icon: Icons.check
                    label: qsTr("Done")
                    tip: qsTr("Done (Esc)")
                    onClicked: root.stopEditing()
                }
                ChromeButton {
                    icon: Icons.barChartFill
                    label: qsTr("Play statistics")
                    tip: qsTr("Play statistics")
                    onClicked: root.statsRequested()
                }
            }

            GridLayout {
                id: board
                visible: root.loaded
                Layout.fillWidth: true
                columns: 1
                rowSpacing: Theme.overview.sectionSpacing

                Item {
                    id: tilesSlot
                    visible: root.editing || root.cardShown("tiles")
                    Layout.row: root.rowOf("tiles")
                    Layout.fillWidth: true
                    implicitHeight: tilesGrid.implicitHeight
                    z: root.rowDrag === "tiles" ? 10 : 0
                    transform: Translate { y: root.rowDrag === "tiles" ? root.rowDy : 0 }

                GridLayout {
                    id: tilesGrid
                    width: parent.width
                    opacity: root.editing ? (root.rowDrag === "tiles" ? Theme.overview.editDragOpacity
                        : !root.cardShown("tiles") ? Theme.overview.editHiddenOpacity : 1) : 1
                    columns: root.columns === 3 ? Math.max(1, root.tiles.length) : root.columns === 2 ? 2 : 1
                    columnSpacing: Theme.overview.sectionSpacing
                    rowSpacing: Theme.overview.sectionSpacing
                    uniformCellWidths: true

                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: point => root.openCardMenu("tiles", parent, point.position)
                    }

                    Repeater {
                        // A count, not the array: a new array would rebuild the tiles and fade them in again.
                        model: root.tiles.length

                        OverviewReveal {
                            id: tileReveal
                            shown: root.revealedCards
                            required property int index
                            readonly property var modelData: root.tiles[index]
                            Layout.fillWidth: true
                            order: index

                            OverviewCard {
                                id: tileCard
                                Layout.fillWidth: true
                                horizontalPadding: Theme.overview.tilePaddingX
                                watermark: tileReveal.modelData.icon
                                scale: tap.pressed ? Theme.motion.pressScale : 1

                                Behavior on scale { enabled: Motion.on; MotionNumber {} }

                                TapHandler {
                                    id: tap
                                    onTapped: root.openTile(tileReveal.modelData.target)
                                }
                                HoverHandler { id: tileHover; cursorShape: Qt.PointingHandCursor }

                                Rectangle {
                                    parent: tileCard
                                    anchors.fill: parent
                                    radius: tileCard.radius
                                    color: Theme.overview.tileHoverTint
                                    opacity: tileHover.hovered ? 1 : 0

                                    Behavior on opacity { MotionNumber { fade: true } }
                                }

                                CardLabel {
                                    text: tileReveal.modelData.label
                                    color: Theme.overview.textMuted
                                }
                                PlainLabel {
                                    text: tileReveal.modelData.value
                                    color: tileReveal.modelData.color
                                    font.pixelSize: Theme.overview.tileValueSize
                                    font.weight: Theme.font.strongWeight
                                }
                                OverviewQuiet {
                                    Layout.fillWidth: true
                                    text: tileReveal.modelData.sub
                                    elide: Text.ElideRight
                                }
                            }
                        }
                    }
                }

                    OverviewEditFrame {
                        anchors.fill: parent
                        editing: root.editing
                        title: qsTr("the tiles")
                        hiddenCard: !root.cardShown("tiles")
                        canDrag: stacks.count === 2
                        onEyeClicked: root.toggleHidden("tiles")
                        onDragStarted: scene => root.dragStart("tiles", scene)
                        onDragMoved: scene => root.dragMove("tiles", scene)
                        onDragEnded: dropped => root.dragEnd("tiles", dropped)
                    }
                }

                OverviewReveal {
                    id: continueReveal
                    shown: root.revealedCards
                    name: "continue_playing"
                    title: qsTr("Continue playing")
                    Layout.row: root.rowOf("continue_playing")
                    Layout.fillWidth: true
                    has: root.continuePlaying.length > 0
                    editing: root.editing
                    canDrag: stacks.count === 2
                    dragged: root.rowDrag === "continue_playing"
                    transform: Translate { y: root.rowDrag === "continue_playing" ? root.rowDy : 0 }
                    order: root.tiles.length
                    onMenuRequested: position => root.openCardMenu("continue_playing", continueReveal, position)
                    onEyeClicked: root.toggleHidden("continue_playing")
                    onDragStarted: scene => root.dragStart("continue_playing", scene)
                    onDragMoved: scene => root.dragMove("continue_playing", scene)
                    onDragEnded: dropped => root.dragEnd("continue_playing", dropped)

                    OverviewCard {
                        Layout.fillWidth: true

                        OverviewCardTitle { text: qsTr("Continue playing") }

                        Flickable {
                            id: coverStrip
                            Layout.fillWidth: true
                            Layout.preferredHeight: coverRow.implicitHeight
                            contentWidth: coverRow.implicitWidth
                            contentHeight: coverRow.implicitHeight
                            clip: true
                            boundsBehavior: Flickable.StopAtBounds
                            flickableDirection: Flickable.HorizontalFlick
                            ScrollBar.horizontal: SettingsScrollBar { thin: true }

                            // The covers share the card's width, so a few games don't leave it mostly empty.
                            readonly property real coverWidth: {
                                const count = Math.max(1, root.continuePlaying.length)
                                const share = (width - (count - 1) * Theme.overview.coverSpacing) / count
                                return Math.max(Theme.overview.coverWidth, Math.min(Theme.overview.coverMaxWidth, share))
                            }

                            Row {
                                id: coverRow
                                spacing: Theme.overview.coverSpacing

                                Repeater {
                                    model: root.continuePlaying

                                    Item {
                                        id: entry
                                        required property var modelData
                                        readonly property bool hovered: hover.hovered

                                        width: coverStrip.coverWidth
                                        implicitHeight: cover.height + caption.implicitHeight + Theme.layout.spacing

                                        ArtThumb {
                                            id: cover
                                            width: parent.width
                                            height: Math.round(width * Theme.overview.coverRatio)
                                            cornerRadius: Theme.overview.coverRadius
                                            color: Theme.overview.coverPlaceholder
                                            iconWhenEmpty: true
                                            source: entry.modelData.coverUrl
                                            zoom: entry.hovered ? Theme.overview.coverHoverZoom : 1
                                            Behavior on zoom { enabled: Motion.on; MotionNumber {} }

                                            MouseArea {
                                                anchors.fill: parent
                                                cursorShape: Qt.PointingHandCursor
                                                onClicked: root.gameRequested(entry.modelData.id)
                                            }

                                            Rectangle {
                                                anchors.fill: parent
                                                radius: cover.radius
                                                gradient: Gradient {
                                                    GradientStop { position: 0; color: "transparent" }
                                                    GradientStop { position: 1; color: Theme.overview.coverHoverOverlay }
                                                }
                                                opacity: entry.hovered ? 1 : 0
                                                visible: opacity > 0
                                                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }

                                                Rectangle {
                                                    id: playButton
                                                    anchors.right: parent.right
                                                    anchors.bottom: parent.bottom
                                                    anchors.margins: Theme.overview.coverPlayInset
                                                    width: Theme.overview.coverPlaySize
                                                    height: width
                                                    radius: width / 2
                                                    color: playMouse.containsMouse ? Theme.overview.coverPlayHoverBackground
                                                                                   : Theme.overview.coverPlayBackground
                                                    scale: playMouse.pressed ? Theme.motion.pressScale : 1
                                                    Behavior on color { enabled: Motion.fades; MotionColor {} }
                                                    Behavior on scale { enabled: Motion.on; MotionNumber {} }

                                                    Icon {
                                                        anchors.centerIn: parent
                                                        size: Theme.overview.coverPlayIconSize
                                                        color: Theme.overview.coverPlayIcon
                                                        path: Icons.playFill
                                                    }
                                                    MouseArea {
                                                        id: playMouse
                                                        anchors.fill: parent
                                                        hoverEnabled: true
                                                        cursorShape: Qt.PointingHandCursor
                                                        onClicked: root.playRequested(entry.modelData.id)
                                                    }
                                                    Accessible.role: Accessible.Button
                                                    Accessible.name: qsTr("Play")
                                                }
                                            }
                                        }

                                        HoverHandler { id: hover }

                                        Column {
                                            id: caption
                                            anchors.top: cover.bottom
                                            anchors.topMargin: Theme.layout.spacing
                                            width: parent.width

                                            PlainLabel {
                                                width: parent.width
                                                text: entry.modelData.title
                                                color: Theme.palette.text
                                                font.weight: Theme.font.emphasisWeight
                                                elide: Text.ElideRight
                                            }
                                            OverviewQuiet {
                                                width: parent.width
                                                text: entry.modelData.lastPlayedText !== "" ? entry.modelData.lastPlayedText
                                                                                            : qsTr("Not played yet")
                                                elide: Text.ElideRight
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                // Cards differ in height and come and go with the library, so no fixed pairing or split keeps
                // both columns level. Each card, in this order, goes in the shorter column. A card that has
                // been on screen keeps its column, so a refresh doesn't move cards around while they are read;
                // the ones below the view are dealt again, since cards above them grow as answers arrive
                // (Compatibility as ProtonDB answers) and the first deal no longer levels the columns.
                Item {
                    id: stacks

                    property real stackHeight: 0
                    // The card the columns are dealt again after, asked for by the card's fold and unfold only.
                    property string pendingRedeal: ""
                    // True while the cards slide after such a deal; a card that changed column fades in at its place.
                    property bool reflowing: false
                    property int arriveDelay: 0
                    Behavior on stackHeight { enabled: Motion.on && stacks.reflowing; MotionNumber { speed: "normal" } }
                    // While a card is dragged: the columns as a drop now would leave them, and the lists from before.
                    property var preview: null
                    property var origin: null
                    property string dragName: ""
                    property point grab
                    readonly property int count: root.columns === 1 ? 1 : 2
                    readonly property real gap: Theme.overview.sectionSpacing
                    readonly property real columnWidth: (width - (count - 1) * gap) / count

                    Layout.row: 2
                    Layout.fillWidth: true
                    Layout.preferredHeight: stackHeight

                    function cardNamed(name) {
                        for (let i = 0; i < children.length; ++i)
                            if (children[i].name === name)
                                return children[i]
                        return null
                    }

                    function isShown(name) {
                        return cardNamed(name)?.visible ?? false
                    }

                    // Each column's cards top to bottom, the ones not on screen too. Automatic dealing is read off
                    // the screen; a single column has no right side, so it all goes left.
                    function currentLists() {
                        if (!General.overviewAutomatic)
                            return { left: General.overviewLeft.slice(), right: General.overviewRight.slice() }
                        const shown = []
                        for (let i = 0; i < children.length; ++i)
                            if (children[i].visible && children[i].column >= 0)
                                shown.push(children[i])
                        shown.sort((a, b) => a.y - b.y)
                        const lists = { left: [], right: [] }
                        for (const card of shown)
                            (count === 1 || card.column === 0 ? lists.left : lists.right).push(card.name)
                        return lists
                    }

                    // Where a card moved into `names` goes so it stays level with where it was.
                    function slotIn(names, name) {
                        const y = cardNamed(name).y
                        for (let i = 0; i < names.length; ++i) {
                            const other = cardNamed(names[i])
                            if (other?.visible && other.y > y)
                                return i
                        }
                        return names.length
                    }

                    function startDrag(name, scene) {
                        const card = cardNamed(name)
                        const at = mapFromItem(null, scene.x, scene.y)
                        grab = Qt.point(at.x - card.x, at.y - card.y)
                        origin = currentLists()
                        preview = { left: origin.left.slice(), right: origin.right.slice() }
                        dragName = name
                        card.dragged = true
                    }

                    // The card follows the pointer; the columns are dealt again with it in the slot its center is over,
                    // judged against the other cards where they would be without it, so a card sliding aside can't flip the slot back.
                    function moveDrag(scene) {
                        if (dragName === "")
                            return
                        const card = cardNamed(dragName)
                        const at = mapFromItem(null, scene.x, scene.y)
                        card.x = Math.max(0, Math.min(width - card.width, at.x - grab.x))
                        card.y = Math.max(0, Math.min(Math.max(0, stackHeight - card.height), at.y - grab.y))
                        const lists = { left: preview.left.filter(n => n !== dragName), right: preview.right.filter(n => n !== dragName) }
                        const names = count === 1 || card.x + card.width / 2 < width / 2 ? lists.left : lists.right
                        const center = card.y + card.height / 2
                        let y = 0
                        let slot = 0
                        for (; slot < names.length; ++slot) {
                            const other = cardNamed(names[slot])
                            if (!other?.visible)
                                continue
                            if (center < y + other.implicitHeight / 2)
                                break
                            y += other.implicitHeight + gap
                        }
                        names.splice(slot, 0, dragName)
                        if (JSON.stringify(lists) !== JSON.stringify(preview)) {
                            preview = lists
                            relayout()
                        }
                    }

                    function endDrag(drop) {
                        if (dragName === "")
                            return
                        const card = cardNamed(dragName)
                        const lists = preview
                        const moved = drop && JSON.stringify(lists) !== JSON.stringify(origin)
                        dragName = ""
                        preview = null
                        origin = null
                        card.dragged = false
                        // The card settles into its slot from where it was let go.
                        if (moved)
                            root.report(General.setOverviewColumns(lists.left, lists.right))
                        Qt.callLater(relayout)
                    }

                    function reset() {
                        for (let i = 0; i < children.length; ++i) {
                            children[i].column = -1
                            children[i].seen = false
                        }
                        Qt.callLater(relayout)
                    }

                    function markSeen() {
                        if (!root.revealedCards)
                            return
                        const viewBottom = mapFromItem(flick, 0, flick.height).y
                        for (let i = 0; i < children.length; ++i) {
                            const card = children[i]
                            if (card.visible && card.column >= 0 && card.y < viewBottom)
                                card.seen = true
                        }
                    }

                    // The cards after `name` are dealt again, in order, into the shorter column, seen or not: what
                    // makes the columns level when the card changes height by hundreds of pixels, and puts every
                    // card back where it was when it folds. Nothing else deals a seen card again.
                    function redeal(name, folding) {
                        pendingRedeal = name
                        arriveDelay = folding ? Math.round(Motion.duration(Motion.speedMs("normal")) * 2 / 3) : 0
                        reflowing = Motion.fades
                        reflowTimer.restart()
                        Qt.callLater(relayout)
                    }

                    Timer {
                        id: reflowTimer
                        interval: Motion.duration(Motion.speedMs("normal")) + stacks.arriveDelay + 100
                        onTriggered: stacks.reflowing = false
                    }

                    function relayout(after) {
                        const redealAfter = after ?? pendingRedeal
                        pendingRedeal = ""
                        markSeen()
                        const bottoms = new Array(count).fill(0)
                        const last = new Array(count).fill(null)
                        const kept = []
                        const dealt = []
                        const fixed = preview !== null || !General.overviewAutomatic
                        const lists = preview ?? { left: General.overviewLeft, right: General.overviewRight }
                        const byName = {}
                        let reached = redealAfter === ""
                        for (let i = 0; i < children.length; ++i) {
                            const card = children[i]
                            if (!card.visible)
                                continue
                            byName[card.name] = card
                            const placed = card.column >= 0 && card.column < count
                            // Up to and including the card the deal is after, whatever has been seen stays.
                            const stays = redealAfter !== "" ? !reached && placed : card.seen && placed
                            if (card.name === redealAfter)
                                reached = true
                            if (!fixed && stays)
                                kept.push(card)
                            else if (!fixed)
                                dealt.push(card)
                        }
                        if (fixed) {
                            // Left column first, so a single column reads the left one then the right one.
                            for (const [side, names] of [[0, lists.left], [1, lists.right]]) {
                                for (const name of names) {
                                    const card = byName[name]
                                    if (!card)
                                        continue
                                    card.column = count === 1 ? 0 : side
                                    kept.push(card)
                                    delete byName[name]
                                }
                            }
                            dealt.push(...Object.values(byName))
                        }
                        // Seen cards go first: an unseen card dealt above one would push it down in view.
                        for (const card of kept.concat(dealt)) {
                            const was = card.column
                            if (dealt.includes(card))
                                card.column = bottoms.indexOf(Math.min(...bottoms))
                            // A card that changes column doesn't slide across the page: it is at its new place at once
                            // and fades in there.
                            const moved = reflowing && was >= 0 && was !== card.column && !card.dragged && preview === null
                            if (!card.dragged) {
                                card.jumping = moved
                                card.x = card.column * (columnWidth + gap)
                                card.y = bottoms[card.column]
                                card.jumping = false
                                if (moved)
                                    card.arrive(arriveDelay)
                            }
                            card.width = columnWidth
                            card.height = card.implicitHeight
                            card.stretch = false
                            bottoms[card.column] += card.implicitHeight + gap
                            last[card.column] = card
                        }
                        stackHeight = Math.max(0, Math.max(...bottoms) - gap)
                        // Dealt, so every card on the page counts as seen: the relayouts the card's growing and its
                        // list bring keep every column.
                        if (redealAfter !== "") {
                            for (const card of kept.concat(dealt))
                                card.seen = true
                        }
                        if (count === 2) {
                            const shorter = bottoms[0] < bottoms[1] ? 0 : 1
                            const difference = Math.abs(bottoms[0] - bottoms[1])
                            if (difference > 0 && difference <= Theme.overview.columnStretch && last[shorter]) {
                                last[shorter].height += difference
                                last[shorter].stretch = true
                            }
                        }
                    }

                    onCountChanged: reset()
                    onWidthChanged: relayout()

                    Connections {
                        target: flick
                        function onContentYChanged() { stacks.markSeen() }
                    }
                    Connections {
                        target: root
                        function onRevealedCardsChanged() { stacks.markSeen() }
                    }
                    Connections {
                        target: General
                        function onOverviewChanged() { Qt.callLater(stacks.relayout) }
                    }
                    Component.onCompleted: {
                        for (let i = 0; i < children.length; ++i) {
                            const card = children[i]
                            card.implicitHeightChanged.connect(() => Qt.callLater(relayout))
                            card.visibleChanged.connect(() => Qt.callLater(relayout))
                            card.reflowing = Qt.binding(() => stacks.reflowing)
                            card.menuRequested.connect(position => root.openCardMenu(card.name, card, position))
                            card.editing = Qt.binding(() => root.editing)
                            card.canDrag = Qt.binding(() => count === 2)
                            card.eyeClicked.connect(() => root.toggleHidden(card.name))
                            card.dragStarted.connect(scene => root.dragStart(card.name, scene))
                            card.dragMoved.connect(scene => root.dragMove(card.name, scene))
                            card.dragEnded.connect(dropped => root.dragEnd(card.name, dropped))
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "storage"
                        title: qsTr("Storage")
                        has: storage.hasContent
                        order: root.tiles.length + 1

                        OverviewStorage {
                            regrow: root.barsGrow
                            id: storage
                            Layout.fillWidth: true
                            overview: root.overview
                            info: platformInfo
                            stacked: true
                            onGameRequested: id => root.gameRequested(id)
                            onAllBySizeRequested: root.allBySizeRequested()
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "platforms"
                        title: qsTr("Games by platform")
                        has: ((root.overview.platformCounts ?? []).length > 0)
                        order: root.tiles.length + 2

                        OverviewPlatforms {
                            regrow: root.barsGrow
                            Layout.fillWidth: true
                            overview: root.overview
                            info: platformInfo
                            onFilterRequested: platform => root.filterRequested(platform, [], [])
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "statuses"
                        title: qsTr("Status")
                        has: ((root.overview.statusCounts ?? []).length > 0)
                        order: root.tiles.length + 3

                        OverviewStatuses {
                            regrow: root.barsGrow
                            Layout.fillWidth: true
                            overview: root.overview
                            onFilterRequested: status => root.filterRequested("", [status], [])
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "attention"
                        title: qsTr("Needs attention")
                        has: ((root.overview.attention ?? []).length > 0)
                        order: root.tiles.length + 4

                        OverviewAttention {
                            Layout.fillWidth: true
                            overview: root.overview
                            onActionRequested: kind => root.attentionRequested(kind)
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "backlog"
                        title: qsTr("From your backlog")
                        has: ((root.overview.backlogPicks ?? []).length > 0)
                        order: root.tiles.length + 5

                        OverviewBacklog {
                            Layout.fillWidth: true
                            overview: root.overview
                            info: platformInfo
                            onGameRequested: id => root.gameRequested(id)
                            onPlayRequested: id => root.playRequested(id)
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "nearly_done"
                        title: qsTr("Nearly done")
                        has: ((root.overview.nearlyDone ?? []).length > 0)
                        order: root.tiles.length + 6

                        OverviewNearlyDone {
                            regrow: root.barsGrow
                            Layout.fillWidth: true
                            overview: root.overview
                            onGameRequested: id => root.gameRequested(id)
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "tags"
                        title: qsTr("Top tags")
                        has: ((root.overview.topTags ?? []).length > 0)
                        order: root.tiles.length + 7

                        OverviewTags {
                            regrow: root.barsGrow
                            Layout.fillWidth: true
                            overview: root.overview
                            onFilterRequested: tag => root.filterRequested("", [], [tag])
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "years"
                        title: qsTr("Release years")
                        has: ((root.overview.years ?? []).length > 0)
                        order: root.tiles.length + 8

                        OverviewYears {
                            regrow: root.barsGrow
                            Layout.fillWidth: true
                            overview: root.overview
                            onYearRequested: year => root.yearRequested(year)
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "compatibility"
                        title: qsTr("Compatibility")
                        has: compatibility.hasContent
                        order: root.tiles.length + 9

                        OverviewCompatibility {
                            regrow: root.barsGrow
                            id: compatibility
                            readonly property bool hasContent: games > 0 || (stats.native ?? 0) + (stats.proton ?? 0) > 0
                            Layout.fillWidth: true
                            overview: root.overview
                            asking: root.protonAsking
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "saves"
                        title: qsTr("Save backups")
                        has: root.overview.saves !== undefined
                        order: root.tiles.length + 10

                        OverviewSaves {
                            id: savesCard
                            regrow: root.barsGrow
                            Layout.fillWidth: true
                            // The slot is its settled height at once while the card grows to it; centred, it would
                            // start low and rise instead of expanding downwards.
                            Layout.alignment: Qt.AlignTop
                            overview: root.overview
                            onUndoOffered: (text, link) => root.undoOffered(text, link)
                            onFailed: (title, error) => root.failed(title, error)
                            onPropertiesRequested: id => root.propertiesRequested(id)
                            onRedealRequested: stacks.redeal("saves", !savesCard.unfolded)
                            onListShown: root.showSavesList()
                        }
                    }

                    OverviewReveal {
                        shown: root.revealedCards
                        name: "facts"
                        title: qsTr("Fun facts")
                        has: true
                        order: root.tiles.length + 11

                        OverviewFacts {
                            Layout.fillWidth: true
                            overview: root.overview
                            onGameRequested: id => root.gameRequested(id)
                            onSteamRequested: root.filterRequested("steam", [], [])
                        }
                    }
                }
            }
        }
    }

    // Not the Flickable's attached bar: Qt pins that one to the Flickable's edge, and this one sits beside the content.
    SettingsScrollBar {
        id: pageBar
        x: flick.x + content.x + content.width + Theme.layout.spacing
        // From the top of the tiles (Achievements is the last of them) to the bottom of the last card as the page
        // rests at either end; hidden cards take no room in either.
        readonly property real spanTop: content.y + board.y + (tilesSlot.visible ? tilesSlot.y : stacks.y)
        readonly property real spanBottom: content.y + board.y + stacks.y + stacks.height
        y: flick.y + spanTop
        height: Math.max(0, flick.y + flick.height - (flick.contentHeight - spanBottom) - y)
        trackless: true
        size: flick.visibleArea.heightRatio
        position: flick.visibleArea.yPosition
        onPositionChanged: if (pressed) flick.contentY = position * flick.contentHeight
    }

    Rectangle {
        parent: flick.contentItem
        visible: root.rowDrag !== "" && !root.rowSettling
        x: content.x + board.x
        y: content.y + board.y + root.rowLineY - height / 2
        width: board.width
        height: Theme.overview.editDropIndicatorWidth
        radius: height / 2
        color: Theme.overview.editDropIndicator
        z: 20
    }

    Timer {
        interval: 16
        repeat: true
        running: root.dragging
        onTriggered: root.autoScroll()
    }

    Timer {
        id: rowSettleTimer
        onTriggered: root.finishRowDrag()
    }

    MotionNumber {
        id: scrollTo
        target: flick
        property: "contentY"
        speed: "normal"
    }

    // The steps of a screenshot hook, a second and a half apart so each one has settled.
    Timer {
        id: savesTimer
        property var steps: []
        interval: 1500
        repeat: true
        onTriggered: {
            const step = steps.shift()
            if (step)
                step()
            if (steps.length === 0)
                stop()
        }
    }

    Loader {
        id: cardMenu
        active: false
        source: "OverviewCardMenu.qml"
    }
    Connections {
        target: cardMenu.item
        function onClosed() { root.forceActiveFocus() }
        function onHideRequested() { root.hideCard(cardMenu.item.card) }
        function onLeftRequested() { root.moveToColumn(cardMenu.item.card, 0) }
        function onRightRequested() { root.moveToColumn(cardMenu.item.card, 1) }
        function onUpRequested() { root.moveCard(cardMenu.item.card, -1) }
        function onDownRequested() { root.moveCard(cardMenu.item.card, 1) }
        function onBelowRequested() { root.moveRowCard(cardMenu.item.card, false) }
        function onAboveRequested() { root.moveRowCard(cardMenu.item.card, true) }
        function onCustomizeRequested() { root.startEditing() }
    }
}
