pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Effects
import QtQuick.Layouts

// See docs/code/qml.md.
Item {
    id: root

    property var currentGame: ({})
    // Set before Component.onCompleted picks a game, or the first game's backdrop flashes at startup.
    property string selectedId: WindowState.selectedGame()
    readonly property bool allCollapsed: grid.count > 0 && currentGame.id === undefined

    signal launchRequested()
    signal message(string text)
    signal failed(string title, string error)
    signal gameAction(string name, var game)
    signal gamesAction(string name, var ids)
    signal modManagerRequested(string id)
    signal stopRequested()
    signal emulatorMessage(string title, string text, string gameId)
    signal editRequested()
    signal historyRequested()
    signal customizeRequested()
    signal pageRequested()

    property var selection: ({})
    readonly property int selectionCount: Object.keys(selection).length
    property string anchorId

    property int coverWidth: General.gridCoverWidth
    property real toolbarLeft: -1
    // Level with the top of the hero in the list view.
    readonly property real contentTop: Theme.layout.margin + Theme.layout.toolbarHeight + Theme.details.marginTop
    // Covers off the device-pixel grid are resampled by their corner mask and look blurry.
    readonly property real dpr: Screen.devicePixelRatio
    function snap(v: real): real { return Math.floor(v * dpr) / dpr }
    readonly property real leftEdge: snap(General.railHidden ? (Theme.rail.width - Theme.rail.logoSize + Theme.list.padding) / 2 : Math.max(0, Theme.grid.margin - Theme.rail.containerMargin))
    // The scrollbar sits in the right margin, centered in it, so it touches neither the covers nor the panel.
    readonly property real barGap: Math.max(0, (Theme.grid.margin - gridBar.thickness) / 2)
    readonly property real usable: grid.width - leftEdge - (Theme.grid.margin - barGap) + Theme.grid.gap
    readonly property int wantedColumns: Math.max(1, Math.floor(usable / (coverWidth + Theme.grid.gap)))
    readonly property real wantedCellW: snap(usable / wantedColumns)
    // The layout the covers are drawn at, taken from the wanted one in one step (applyLayout), so a reflow can note
    // where each cover was before the lines regroup. The initial bindings give way to applyLayout at completion.
    property int columns: wantedColumns
    property real cellW: wantedCellW
    onWantedColumnsChanged: Qt.callLater(applyLayout)
    onWantedCellWChanged: Qt.callLater(applyLayout)
    property bool keepCurrent: false
    function applyLayout() {
        if (reflowing && columns !== wantedColumns)
            notePlaces()
        cellW = wantedCellW
        columns = wantedColumns
        if (keepCurrent) {
            keepCurrent = false
            showIndex(currentRow)
        }
    }
    // Where each cover in sight is drawn, by Library row: a cover that shows another game after the lines regroup
    // slides from that game's old place, or fades in when it was on another line. A line is known by its group and
    // its place there, as an earlier group gaining a line moves every index after it.
    property var places: ({})
    function notePlaces() {
        const noted = {}
        const shown = grid.contentItem.children
        for (let i = 0; i < shown.length; ++i) {
            const line = shown[i]
            if (line.coverAt === undefined || line.inPool)
                continue
            for (let column = 0; column < line.covers.length; ++column) {
                const cover = line.coverAt(column)
                if (cover !== null && cover.row >= 0)
                    noted[cover.row] = { x: cover.x + cover.shiftX, y: line.y + cover.shiftY, group: line.group, place: line.place }
            }
        }
        places = noted
    }
    readonly property real coverW: cellW - Theme.grid.gap
    readonly property real coverH: Math.round(coverW * 1.5 * dpr) / dpr
    // Decoded at the exact size on screen, or the GPU shrinks it and blurs it; while shown covers
    // change size, only once it settles, so a slider drag doesn't redecode every cover each frame.
    property size coverDecode: Qt.size(0, 0)
    // Sources are set only after the size: an Image given its source first starts decoding the
    // whole picture at once, before its sourceSize binding catches up.
    property bool coversArmed: false
    function settleDecode() {
        if (coverW > 0) {
            coverDecode = Qt.size(Math.round(coverW * dpr), Math.round(coverH * dpr))
            coversArmed = true
        }
    }
    onCoverHChanged: {
        // Covers still loading would restart anyway, and waiting would leave their placeholders up.
        if (ready && coversLoaded())
            decodeSettle.restart()
        else
            settleDecode()
    }
    Timer { id: decodeSettle; interval: 250; onTriggered: root.settleDecode() }
    readonly property real titleH: General.gridShowTitles ? Math.ceil(Theme.grid.titleSize * 1.4) + Theme.layout.spacingSmall : 0
    readonly property real cellH: coverH + titleH + Math.max(Theme.grid.gap, pillGap)
    // Room for a date pill hanging below one cover and a New badge above the next, sorted by date added.
    readonly property real pillGap: Library.sort === "added" && titleH === 0
        ? pillHang.below + pillHang.above + Theme.layout.spacingSmall : 0

    readonly property CoverPillHang pillHang: CoverPillHang {}
    readonly property real pillHeight: Theme.grid.pillButtonSize + 2 * Theme.layout.spacingSmall
    property bool ready: false
    // Off while the view switch hides the grid until its covers are in, so they show whole.
    property bool coverFades: true

    // The covers in sight and the panel's logo have loaded.
    function artReady(): bool {
        return !(panel.visible && panel.logoLoading) && coversLoaded()
    }

    function coversLoaded(): bool {
        const top = grid.contentY
        const bottom = top + grid.height
        const shown = grid.contentItem.children
        for (let i = 0; i < shown.length; ++i) {
            const line = shown[i]
            if (line.coverAt === undefined || !line.visible || line.y + line.height <= top || line.y >= bottom)
                continue
            for (let column = 0; column < line.covers.length; ++column) {
                if (line.coverAt(column)?.coverLoading === true)
                    return false
            }
        }
        return true
    }

    // The panel hides without changing the saved setting when there is no game to show.
    readonly property bool panelWanted: General.gridPanel && currentGame.id !== undefined
    property real slide: panelWanted ? 1 : 0
    Behavior on slide { enabled: Motion.on && root.ready; MotionNumber { speed: "normal" } }

    // The grid takes or frees the panel's space as the slide starts, so the covers reflow in one step
    // while the panel moves.
    signal coversResized(real ratio)
    property real shownCoverW: 0
    property bool shownPanel: panelWanted
    // Only a panel toggle grows the covers: a live resize or zoom follows the pointer and changes them at once.
    onCoverWChanged: {
        if (ready && Motion.on && shownCoverW > 0 && panelWanted !== shownPanel)
            coversResized(shownCoverW / coverW)
        shownCoverW = coverW
    }
    onPanelWantedChanged: {
        reflow()
        // Not at once: a toggle changes coverW twice, first with the new width and the old column count.
        Qt.callLater(() => shownPanel = panelWanted)
    }

    // Cells slide to their new places on a panel toggle or a zoom, not when the model reorders or
    // filters, nor when the window resizes (they'd trail the drag, and the window settles at launch).
    property bool reflowing: false
    function reflow() {
        if (ready && Motion.on) {
            reflowing = true
            reflowTimer.restart()
        }
    }
    Timer {
        id: reflowTimer
        interval: Motion.duration(Motion.speedMs("normal"))
        onTriggered: {
            root.reflowing = false
            root.places = ({})
        }
    }

    // The current game's Library row; covers, selection and clicks are all in Library rows, not lines.
    property int currentRow: -1
    // Instant: keys repeat too often to animate a scroll.
    onCurrentRowChanged: {
        if (!syncing)
            pickFirst = false
        updateCurrent()
        if (!keepScroll)
            showIndex(currentRow)
    }
    // A header click moves the current game's row without moving the game: the view stays on the clicked group, as the list's does.
    property bool keepScroll: false
    function toggleGroupInPlace(group: string) {
        startReveal = false
        keepScroll = true
        Library.toggleGroup(group)
        // Queued after the syncSelection that the row changes queued.
        Qt.callLater(() => { keepScroll = false })
    }

    function rowCount(): int { return Library.rowCount() }

    // The cover of a Library row, or null when its line has no delegate.
    function coverItem(row: int): Item {
        const line = lineItem(lines.lineOfRow(row))
        return line === null ? null : line.coverAt(lines.columnOfRow(row))
    }
    // Untyped, as itemAtIndex() gives a plain Item, which has no coverAt.
    function lineItem(index) { return grid.itemAtIndex(index) }

    // A temporary view starts on its first game. Held until the user moves: the switch into the
    // grid regroups the games after the view starts, and the first game before it is somewhere down the grid.
    property bool pickFirst: false
    property bool syncing: false

    function syncSelection() {
        let row = pickFirst ? -1 : Library.rowOfGame(selectedId)
        if (row < 0)
            row = Library.nextGameRow(-1, 1)
        syncing = true
        currentRow = row
        syncing = false
        if (row < 0)
            currentGame = ({})
        else
            updateCurrent()
        if (selectionCount > 0)
            setSelection(Object.keys(selection).filter(id => Library.rowOfGame(id) >= 0))
    }

    function updateCurrent() {
        const id = Library.gameIdAt(root.currentRow)
        if (id === "")
            return
        Library.setCurrentRow(root.currentRow)
        selectedId = id
        currentGame = Library.gameAt(root.currentRow)
        Library.copyHeroesNear(root.currentRow)
        if (selectionCount === 0)
            anchorId = id
    }

    function selectedIds() {
        return selectionCount > 0 ? Object.keys(selection) : (selectedId !== "" ? [selectedId] : [])
    }

    function setSelection(ids) {
        if (ids.length < 2 || !ids.includes(selectedId)) {
            clearSelection()
            return
        }
        const set = {}
        for (const id of ids)
            set[id] = true
        selection = set
    }

    function clearSelection() {
        if (selectionCount > 0)
            selection = ({})
        anchorId = selectedId
    }

    function idsBetween(a, b) {
        const ids = []
        for (let r = Math.min(a, b); r <= Math.max(a, b); ++r) {
            const id = Library.gameIdAt(r)
            if (id !== "")
                ids.push(id)
        }
        return ids
    }

    function anchorRow() {
        const row = Library.rowOfGame(anchorId)
        return row >= 0 ? row : root.currentRow
    }

    function clickRow(row, modifiers) {
        const id = Library.gameIdAt(row)
        const ctrl = (modifiers & Qt.ControlModifier) !== 0
        const base = selectedIds()
        if ((modifiers & Qt.ShiftModifier) !== 0) {
            const from = anchorRow()
            const fromId = Library.gameIdAt(from)
            root.currentRow = row
            setSelection(idsBetween(from, row).concat(ctrl ? base : []))
            anchorId = fromId
        } else if (ctrl && base.includes(id)) {
            if (base.length === 1)
                return
            const rest = base.filter(other => other !== id)
            if (id === selectedId)
                root.currentRow = rest.map(other => Library.rowOfGame(other)).reduce((a, b) => Math.abs(b - row) < Math.abs(a - row) ? b : a)
            setSelection(rest)
            anchorId = id
        } else if (ctrl) {
            root.currentRow = row
            setSelection(base.concat([id]))
            anchorId = id
        } else {
            clearSelection()
            root.currentRow = row
            anchorId = id
        }
    }

    function extendTo(row) {
        if (row < 0 || row === root.currentRow)
            return
        const from = anchorRow()
        const fromId = Library.gameIdAt(from)
        root.currentRow = row
        setSelection(idsBetween(from, row))
        anchorId = fromId
    }

    function neighborOutside(ids) {
        for (const step of [1, -1]) {
            let row = Library.rowOfGame(selectedId)
            while ((row = Library.nextGameRow(row, step)) >= 0) {
                if (!ids.includes(Library.gameIdAt(row)))
                    return Library.gameIdAt(row)
            }
        }
        return ""
    }

    function neighborOf(id) {
        const row = Library.rowOfGame(id)
        let next = Library.gameIdAt(Library.nextGameRow(row, 1))
        if (next === "" || next === id)
            next = Library.gameIdAt(Library.nextGameRow(row, -1))
        return next === id ? "" : next
    }

    // Moves by lines of covers, past headers: Up and Down keep the column, and a shorter line takes its last cover.
    function rowBy(delta) {
        const current = root.currentRow
        const line = lines.lineOfRow(current)
        if (line < 0)
            return rowCount() > 0 ? current : -1
        const column = lines.columnOfRow(current)
        const step = delta > 0 ? 1 : -1
        let left = Math.abs(delta)
        let reached = -1
        for (let at = line + step; left > 0 && at >= 0 && at < grid.count; at += step) {
            if (lines.rowAt(at, 0) < 0)
                continue
            reached = at
            --left
        }
        if (left === 0)
            return lines.rowAt(reached, column)
        if (delta > 0 && reached >= 0)
            return Library.nextGameRow(rowCount(), -1)
        return current
    }

    // In lines.
    function pageSize() {
        return Math.max(1, Math.floor(grid.height / cellH))
    }

    function select(row) {
        if (row >= 0)
            root.currentRow = row
    }

    readonly property var navigationActions: ["previous_game", "next_game", "page_up", "page_down", "first_game",
                                              "last_game", "previous_group", "next_group", "collapse_group", "expand_group"]

    readonly property var coveredActions: navigationActions.concat(["extend_previous", "extend_next", "select_all", "clear_selection"])

    function run(name) {
        if (navigationActions.includes(name)) {
            focusList()
            clearSelection()
        }
        switch (name) {
        case "extend_previous": focusList(); extendTo(rowBy(-1)); break
        case "extend_next": focusList(); extendTo(rowBy(1)); break
        case "select_all":
            focusList()
            setSelection(idsBetween(0, rowCount() - 1))
            break
        case "clear_selection": clearSelection(); break
        case "previous_game": select(rowBy(-1)); break
        case "next_game": select(rowBy(1)); break
        case "page_up": select(rowBy(-pageSize())); break
        case "page_down": select(rowBy(pageSize())); break
        case "first_game": select(Library.nextGameRow(-1, 1)); break
        case "last_game": select(Library.nextGameRow(rowCount(), -1)); break
        case "previous_group": select(Library.nextGroupRow(root.currentRow, -1)); break
        case "next_group": select(Library.nextGroupRow(root.currentRow, 1)); break
        case "collapse_group": select(Library.collapseGroupAt(root.currentRow)); break
        case "expand_group": select(Library.expandGroupNear(root.currentRow)); break
        case "focus_search": searchRow.focusSearch(); break
        case "open_filters": searchRow.openFilters(); break
        case "open_collections": searchRow.openCollections(); break
        case "toggle_favorites_filter": Library.favoritesOnly = !Library.favoritesOnly; break
        case "clear_filters":
            Library.clearFilters()
            if (General.railHidden)
                Library.platformFilter = []
            break
        case "cycle_sort": {
            const orders = ["title", "last_played", "play_time"]
            Library.sort = orders[(orders.indexOf(Library.sort) + 1) % orders.length]
            message(sortNames[Library.sort])
            break
        }
        case "grid_bigger": resize(1); break
        case "grid_smaller": resize(-1); break
        }
    }

    readonly property var sortNames: ({
        title: qsTr("Sorted by title"),
        last_played: qsTr("Sorted by last played"),
        play_time: qsTr("Sorted by play time"),
    })

    // One column count per step: the count is a whole number, so a width step inside one count changes nothing on
    // screen. The width is not held to the slider's range, or the last steps up would stick and the way back be uneven.
    function resize(direction) {
        const wanted = Math.max(1, columns - direction)
        coverWidth = Math.max(80, Math.min(600, Math.floor(usable / wanted - Theme.grid.gap)))
        saveTimer.restart()
    }

    function setCoverWidth(width) {
        coverWidth = Math.max(Theme.grid.minCoverWidth, Math.min(Theme.grid.maxCoverWidth, Math.round(width)))
    }

    // The view keeps the current game on screen while the cells change size under it.
    onCoverWidthChanged: {
        reflow()
        // After the new layout is applied, or the current cover would be found at its old place.
        keepCurrent = true
        Qt.callLater(applyLayout)
    }

    Timer {
        id: saveTimer
        interval: 400
        onTriggered: {
            const error = General.setGridCoverWidth(root.coverWidth)
            if (error !== "")
                root.failed(qsTr("Couldn't save the setting"), error)
        }
    }

    function focusList() { grid.forceActiveFocus() }

    function askCollection(mode, id, ids) { searchRow.askCollection(mode, id, ids) }
    function collectionMenuForScreenshot(which) { searchRow.collectionMenuForScreenshot(which) }
    function searchForScreenshot(text) { searchRow.field.text = text }

    function selectGame(id) {
        selectedId = id
        syncSelection()
        root.showIndex(root.currentRow)
    }

    function revealGame(id) {
        if ((Library.gameWithId(id).id ?? "") === "")
            return
        if (Library.expandToGame(id) < 0 && !Library.gameWithId(id).installed)
            Library.installedOnly = false
        if (Library.expandToGame(id) < 0) {
            Library.clearFilters()
            Library.platformFilter = []
        }
        if (Library.expandToGame(id) < 0 && Library.collectionId !== "")
            Library.closeCollection()
        Library.expandToGame(id)
        selectGame(id)
    }

    function selectGames(ids) {
        selectGame(ids[0])
        for (const id of ids.slice(1))
            clickRow(Library.rowOfGame(id), Qt.ControlModifier)
    }

    function openMenuSubmenu(which) {
        gameMenu.item.openSubmenu(which)
    }

    function scrollThrough(pixelsPerSecond) {
        const distance = grid.contentHeight - grid.height
        if (distance <= 0)
            return
        const animation = Qt.createQmlObject(
            "import QtQuick; NumberAnimation { property: \"contentY\"; easing.type: Easing.Linear }", grid)
        animation.target = grid
        animation.from = grid.originY
        animation.to = grid.originY + distance
        animation.duration = Math.round(distance / pixelsPerSecond * 1000)
        animation.start()
    }

    property int menuRow: -1

    function prepareMenu(row) {
        const game = Library.gameAt(row)
        if (game.id === undefined)
            return null
        gameMenu.active = true
        gameMenu.item.game = game
        gameMenu.item.games = selection[game.id] === true
            ? Object.keys(selection).map(id => Library.gameAt(Library.rowOfGame(id))) : []
        menuRow = row
        return gameMenu.item
    }

    function openMenu(row, x, y) {
        const menu = prepareMenu(row)
        if (menu === null)
            return
        gameMenu.button = null
        let below
        if (x === undefined) {
            root.showIndex(row)
            const item = root.coverItem(row)
            if (item === null)
                return
            gameMenu.under = item
            gameMenu.underTop = 0
            gameMenu.underBottom = root.coverH
            gameMenu.underRight = NaN
            below = root.coverH
            menu.popup(item, 8, below)
        } else {
            below = y
            menu.popup(grid, x, y)
        }
        // Near the window's bottom the menu flips above the point it was asked to open at, but only
        // once it has laid out its entries, after popup() returns.
        menu.popDirection = Qt.binding(() => menu.y < below ? "up" : "down")
    }

    // Right-aligned under the item, as a menu dropping from a button.
    function openMenuBelow(row, item) {
        // The press on the button closes the menu as a press outside it, before the click that would open it again.
        if (gameMenu.closedBy === item && Date.now() - gameMenu.closedAt < 1000) {
            gameMenu.closedBy = null
            return
        }
        if (gameMenu.item?.opened && gameMenu.button === item) {
            gameMenu.item.close()
            return
        }
        const menu = prepareMenu(row)
        if (menu === null)
            return
        // The button's menu is not the cover's: its hover effects stay off.
        menuRow = -1
        gameMenu.button = item
        gameMenu.under = item.parent
        gameMenu.underTop = item.y - Theme.menu.buttonGap
        gameMenu.underBottom = item.y + item.height + Theme.menu.buttonGap
        gameMenu.underRight = item.x + item.width
        menu.popup(item.parent, item.x + item.width - menu.width, gameMenu.underBottom)
        menu.popDirection = Qt.binding(() => menu.y < gameMenu.underBottom ? "above" : "below")
    }

    Loader {
        id: gameMenu
        property Item under: null
        property real underTop: 0
        property real underBottom: 0
        property real underRight: NaN
        property Item button: null
        property Item closedBy: null
        property real closedAt: 0
        active: false
        source: "GameMenu.qml"
    }
    Connections {
        target: gameMenu.item
        function onChosen(name) {
            if (gameMenu.item.multi)
                root.gamesAction(name, gameMenu.item.games.map(g => g.id))
            else
                root.gameAction(name, gameMenu.item.game)
        }
        function onFailed(title, error) { root.failed(title, error) }
        function onManagerChosen(id) { root.modManagerRequested(id) }
        function onNewTagRequested(ids) { root.askNewTag(ids) }
        function onNewCollectionRequested(ids) { searchRow.askCollection("new", "", ids) }
        function onOpened() { root.placeMenu() }
        function onHeightChanged() { root.placeMenu() }
        function onWidthChanged() { root.placeMenu() }
        function onAboutToHide() {
            gameMenu.closedBy = gameMenu.button?.hovered ? gameMenu.button : null
            gameMenu.closedAt = Date.now()
        }
        function onClosed() {
            root.menuRow = -1
            gameMenu.under = null
            gameMenu.button = null
        }
    }
    // Above the cover (or button) when there's no room below, so it doesn't cover it.
    function placeMenu() {
        const menu = gameMenu.item
        const under = gameMenu.under
        if (!menu.visible || under === null)
            return
        menu.y = under.mapToItem(null, 0, gameMenu.underBottom).y + menu.height > root.Window.height
            ? gameMenu.underTop - menu.height : gameMenu.underBottom
        if (!isNaN(gameMenu.underRight))
            menu.x = gameMenu.underRight - menu.width
    }

    function askNewTag(ids) {
        newTag.active = true
        newTag.item.ids = ids
        newTag.item.open()
    }
    Loader {
        id: newTag
        active: false
        source: "NewTagPrompt.qml"
    }
    Connections {
        target: newTag.item
        function onFailed(title, error) { root.failed(title, error) }
        function onClosed() { root.focusList() }
    }

    Component.onCompleted: {
        // A temporary view starts at its top. Scrolling to the selected game, far down a 2000-game
        // list, made hundreds of covers on the way and froze View all for ~330 ms.
        if (Library.temporaryView !== "")
            startReveal = false
        applyLayout()
        // A size known at creation sends no change signal.
        settleDecode()
        syncSelection()
        grid.forceActiveFocus()
        Qt.callLater(() => { ready = true })
    }

    // The grid's size, margins and rows settle over several frames at startup (and the library may
    // reload), so the restored game is scrolled into view again on each change until the user scrolls.
    property bool startReveal: true
    function revealStart() {
        if (startReveal && cellH > 0 && grid.height > 0 && root.currentRow >= 0)
            showIndex(root.currentRow)
    }

    // ListView.Contain ignores topMargin and bottomMargin: it scrolls a first-line cover up into the
    // top margin and lets a cover end under the zoom pill.
    function showIndex(row) {
        const line = lines.lineOfRow(row)
        if (line < 0)
            return
        grid.positionViewAtIndex(line, ListView.Contain)
        const item = grid.itemAtIndex(line)
        if (item === null)
            return
        // A group's first line brings its header into sight with it.
        const above = line > 0 && lines.rowAt(line - 1, 0) < 0 ? grid.itemAtIndex(line - 1) : null
        const top = (above !== null ? above.y : item.y) - grid.topMargin
        const bottom = item.y + item.height + grid.bottomMargin - grid.height
        const lowest = grid.originY - grid.topMargin
        const highest = Math.max(lowest, grid.contentHeight + grid.originY + grid.bottomMargin - grid.height)
        let y = grid.contentY
        if (bottom > y)
            y = bottom
        if (top < y)
            y = top
        grid.contentY = Math.max(lowest, Math.min(highest, y))
    }
    onCellHChanged: Qt.callLater(revealStart)

    property real contentYBeforeReset: 0

    Connections {
        target: Library
        function onModelAboutToBeReset() { root.contentYBeforeReset = grid.contentY }
        // The kept selection, far down the view, would scroll there.
        function onTemporaryViewChanged() {
            if (Library.temporaryView === "")
                return
            root.selection = ({})
            root.pickFirst = true
            root.syncSelection()
            grid.contentY = grid.originY
        }
        function onModelReset() { Qt.callLater(root.syncSelection) }
        function onRowsInserted() { Qt.callLater(root.syncSelection) }
        function onRowsRemoved() { Qt.callLater(root.syncSelection) }
        function onRowsMoved() { Qt.callLater(root.syncSelection) }
        function onReloaded() {
            if (root.startReveal) {
                Qt.callLater(root.revealStart)
                return
            }
            grid.contentY = Math.min(root.contentYBeforeReset,
                                     Math.max(grid.originY, grid.contentHeight - grid.height + grid.originY))
        }
        function onDataChanged(topLeft, bottomRight) {
            const row = Library.rowOfGame(root.selectedId)
            if (row >= 0 && row !== root.currentRow) {
                root.currentRow = row
                return
            }
            if (root.currentRow >= topLeft.row && root.currentRow <= bottomRight.row)
                root.updateCurrent()
        }
        function onSearchChanged() { root.clearSelection() }
        function onPlatformFilterChanged() { root.clearSelection() }
        function onFiltersChanged() { root.clearSelection() }
    }

    LibrarySearchRow {
        id: searchRow
        x: Math.max(0, Theme.grid.margin - Theme.rail.containerMargin)
        y: Theme.layout.margin
        // The banner shrinks to stay clear of the toolbar.
        width: !bannerShown ? inlineWidth
               : Math.max(inlineWidth, Math.min(2 * inlineWidth + Theme.layout.spacing,
                                                (root.toolbarLeft < 0 ? Infinity : root.toolbarLeft - Theme.layout.spacing) - x))
        ready: root.ready
        showChips: false
        inlineWidth: Theme.list.width - 2 * Theme.list.padding + Theme.rail.containerMargin
        onFailed: (title, error) => root.failed(title, error)
        onFocusRequested: root.focusList()
    }

    Label {
        anchors.centerIn: parent
        visible: grid.count === 0 && (Library.loading || Library.gameCount === 0)
        opacity: visible ? 1 : 0
        Behavior on opacity { enabled: Motion.fades && root.ready; MotionNumber { fade: true; speed: "normal" } }
        text: Library.loading ? qsTr("Loading library…") : qsTr("No games yet")
        color: Theme.palette.textMuted
    }

    // Outside the ListView, whose declared children scroll with its content.
    Rectangle {
        id: gridFadeMask
        visible: false
        layer.enabled: true
        layer.textureSize: Qt.size(Math.ceil(width * root.dpr), Math.ceil(height * root.dpr))
        width: grid.width
        height: grid.height
        gradient: Gradient {
            GradientStop { position: 0; color: grid.fadeTop > 0 ? "transparent" : "white" }
            GradientStop { position: grid.height > 0 ? grid.fadeTop / grid.height : 0; color: "white" }
            GradientStop { position: grid.height > 0 ? 1 - grid.fadeBottom / grid.height : 1; color: "white" }
            GradientStop { position: 1; color: grid.fadeBottom > 0 ? "transparent" : "white" }
        }

        // The bar is a child of the list, so the fade would dim it too.
        Rectangle {
            x: parent.width - gridBar.width
            width: gridBar.width
            height: parent.height
            color: "white"
        }
    }

    // While the panel slides, the grid is cut at the panel's edge: the covers reflow under it, and
    // its background is translucent.
    Item {
        id: gridClip
        x: General.railHidden ? -Theme.rail.width : 0
        width: (panel.visible ? panel.x : root.width) - x
        height: root.height
        clip: root.slide > 0 && root.slide < 1

        GridLines {
            id: lines
            columns: root.columns
            // No lines until the grid has a width: lines of no height at one column each would have the view make a
            // delegate for every game at startup.
            source: root.cellW > 0 ? Library : null
        }

        ListView {
            id: grid

            // Whole device pixels: the fade layer is a texture, and one at a fraction blurs the covers in it.
            y: root.snap(searchRow.y + searchRow.height)
            width: root.snap(root.width - gridClip.x - (root.panelWanted ? Theme.grid.panelWidth + Theme.grid.panelMargin : 0) - root.barGap)
            height: root.snap(root.height - y - Theme.grid.panelMargin)
            clip: true
            model: lines
            reuseItems: true
            keyNavigationEnabled: false
            // The current game is root.currentRow; the view's own current line would only scroll it.
            currentIndex: -1
            boundsBehavior: Flickable.StopAtBounds
            leftMargin: root.leftEdge
            rightMargin: Theme.grid.margin - root.barGap - Theme.grid.gap
            topMargin: Math.max(0, root.contentTop - y)
            bottomMargin: root.pillHeight + 2 * Theme.grid.margin
            // cellH is negative until the grid has a width.
            cacheBuffer: Math.max(0, root.cellH)

            readonly property real fadeTop: !Theme.grid.edgeFadeTop ? 0 : Math.min(Theme.grid.edgeFade,
                Math.max(0, contentY - originY + topMargin))
            readonly property real fadeBottom: Math.min(Theme.grid.edgeFade,
                Math.max(0, contentHeight + originY + bottomMargin - contentY - height))
            layer.enabled: fadeTop > 0 || fadeBottom > 0
            layer.textureSize: Qt.size(Math.ceil(width * root.dpr), Math.ceil(height * root.dpr))
            layer.effect: MultiEffect {
                maskEnabled: true
                maskSource: gridFadeMask
                maskThresholdMin: 0.5
                maskSpreadAtMin: 1
            }

            // Headers and cover lines differ in height and only the lines near the view exist, so contentHeight is
            // an estimate that moves as lines are made (wildly when most groups are collapsed). This bar measures
            // in pixels worked out from the model, and drags to the line at that offset.
            SettingsScrollBar {
                id: gridBar

                // Bumped when the lines change, which the span reads through the model's invokables.
                property int revision: 0
                readonly property real span: {
                    revision
                    return grid.topMargin + lines.offsetOfLine(grid.count, Theme.grid.headerHeight, Theme.grid.groupGap, root.cellH)
                           + grid.bottomMargin
                }

                // Distance from the top of the top margin to the top of the view.
                function viewOffset() {
                    const y = grid.contentY + grid.topMargin
                    const at = grid.indexAt(0, y)
                    const item = at >= 0 ? grid.itemAtIndex(at) : null
                    if (!item)
                        return grid.contentY - grid.originY + grid.topMargin
                    return lines.offsetOfLine(at, Theme.grid.headerHeight, Theme.grid.groupGap, root.cellH)
                           + y - item.y + grid.topMargin
                }

                function follow() {
                    if (pressed || size >= 1)
                        return
                    position = Math.max(0, Math.min(1 - size, viewOffset() / span))
                }

                parent: grid
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                orientation: Qt.Vertical
                topPadding: grid.topMargin
                thin: true
                trackless: true
                onList: true
                size: span > 0 ? Math.min(1, grid.height / span) : 1

                onSizeChanged: follow()
                onPressedChanged: {
                    if (pressed)
                        root.startReveal = false
                    else
                        follow()
                }
                onPositionChanged: {
                    if (!pressed || grid.count === 0 || size >= 1)
                        return
                    const offset = position / (1 - size) * (span - grid.height) - grid.topMargin
                    const at = lines.lineAtOffset(offset, Theme.grid.headerHeight, Theme.grid.groupGap, root.cellH)
                    grid.positionViewAtIndex(at, ListView.Beginning)
                    const item = grid.itemAtIndex(at)
                    if (item)
                        grid.contentY = item.y - grid.topMargin
                                        + offset - lines.offsetOfLine(at, Theme.grid.headerHeight, Theme.grid.groupGap, root.cellH)
                }

                Connections {
                    target: grid
                    function onContentYChanged() { gridBar.follow() }
                }
                Connections {
                    target: lines
                    function onLinesChanged() {
                        gridBar.revision++
                        Qt.callLater(gridBar.follow)
                    }
                }
            }

            onHeightChanged: Qt.callLater(root.revealStart)
            onTopMarginChanged: Qt.callLater(root.revealStart)
            onContentHeightChanged: Qt.callLater(root.revealStart)
            onMovementStarted: root.startReveal = false

            WheelHandler {
                acceptedModifiers: Qt.ControlModifier
                onWheel: event => root.resize(event.angleDelta.y > 0 ? 1 : -1)
            }

            // Left and Right move between covers here, ahead of the list's collapse_group and expand_group keys.
            Keys.onShortcutOverride: event => event.accepted = (event.key === Qt.Key_Left || event.key === Qt.Key_Right)
                                                               && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier))
            Keys.onPressed: event => {
                const shift = (event.modifiers & Qt.ShiftModifier) !== 0
                if ((event.key === Qt.Key_Left || event.key === Qt.Key_Right)
                        && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier))) {
                    const row = Library.nextGameRow(root.currentRow, event.key === Qt.Key_Left ? -1 : 1)
                    if (row >= 0) {
                        if (shift)
                            root.extendTo(row)
                        else {
                            root.clearSelection()
                            root.currentRow = row
                        }
                    }
                    event.accepted = true
                } else if (event.key === Qt.Key_Backspace) {
                    if (searchRow.field.text !== "") {
                        searchRow.field.forceActiveFocus()
                        searchRow.field.remove(searchRow.field.length - 1, searchRow.field.length)
                    }
                    event.accepted = true
                } else if (event.key === Qt.Key_Escape) {
                    if (root.selectionCount > 0)
                        root.clearSelection()
                    else if (searchRow.field.text === "" && Library.temporaryView !== "")
                        Library.endTemporaryView()
                    else
                        searchRow.field.clear()
                    event.accepted = true
                } else if (event.text.length === 1 && event.text > " " && event.text !== "\x7f"
                           && !(event.modifiers & (Qt.ControlModifier | Qt.AltModifier))) {
                    searchRow.field.forceActiveFocus()
                    searchRow.field.insert(searchRow.field.length, event.text)
                    event.accepted = true
                }
            }

            // A group's header, or a line of covers; its covers keep their delegates while the games on them change.
            delegate: Item {
                id: line

                required property int index
                required property var covers
                required property bool isHeader
                required property string group
                required property int place
                required property string title
                required property int count
                required property bool collapsed

                readonly property real headerGap: isHeader && index > 0 ? Theme.grid.groupGap : 0
                width: root.columns * root.cellW
                height: isHeader ? Theme.grid.headerHeight + headerGap : root.cellH

                // Off from when a line is pooled until it shows its new group, so its chevron doesn't turn from the old one.
                property bool fading: false
                function startFading() { fading = true }
                Component.onCompleted: {
                    fit()
                    Qt.callLater(line.startFading)
                }
                onReused: Qt.callLater(line.startFading)
                onPooled: fading = false

                GroupHeader {
                    visible: line.isHeader
                    anchors.fill: parent
                    anchors.topMargin: line.headerGap
                    anchors.rightMargin: Theme.grid.gap
                    title: line.title
                    count: line.count
                    collapsed: line.collapsed
                    hovered: headerMouse.containsMouse
                    animated: line.fading
                    textColor: Theme.grid.headerText
                    hoverTextColor: Theme.grid.headerHoverText
                    fontSize: Theme.grid.headerFontSize
                    uppercase: Theme.grid.headerUppercase
                    showCount: Theme.grid.showCounts
                }
                MouseArea {
                    id: headerMouse
                    visible: line.isHeader
                    anchors.fill: parent
                    anchors.topMargin: line.headerGap
                    anchors.rightMargin: Theme.grid.gap
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.toggleGroupInPlace(line.group)
                        grid.forceActiveFocus()
                    }
                }

                property bool inPool: false
                signal pooled()
                signal reused()
                ListView.onPooled: { inPool = true; pooled() }
                ListView.onReused: { inPool = false; reused() }

                function coverAt(column: int): Item { return coverRepeater.itemAt(column) }

                // A count as the model would remake every cover when the line grows or shrinks; this adds or
                // removes only the covers at its end, so the others slide to their new games in a reflow.
                ListModel { id: slots }
                function fit() {
                    const wanted = covers.length
                    while (slots.count < wanted)
                        slots.append({ slot: slots.count })
                    if (slots.count > wanted)
                        slots.remove(wanted, slots.count - wanted)
                }
                onCoversChanged: fit()

                Repeater {
                    id: coverRepeater
                    model: slots

                    delegate: Item {
                        id: cell

                        required property int index
                        readonly property var info: line.covers[index] ?? ({})
                        readonly property int row: info.row ?? -1
                        readonly property string gameId: info.gameId ?? ""
                        readonly property string title: info.title ?? ""
                        readonly property bool installed: info.installed ?? false
                        readonly property bool hidden: info.hidden ?? false
                        readonly property bool updating: info.updating ?? false
                        readonly property bool favorite: info.favorite ?? false
                        readonly property string platformIcon: info.platformIcon ?? ""
                        readonly property real hue: info.hue ?? 0
                        readonly property string sortValue: info.sortValue ?? ""
                        readonly property bool isNew: info.isNew ?? false
                        readonly property url coverUrl: info.coverUrl ?? ""

                        readonly property bool running: GameRunner.running.includes(gameId)
                        readonly property bool current: root.currentRow === row
                        readonly property bool selected: root.selection[gameId] === true
                        // The current game's other copies, when it is listed in several groups.
                        readonly property bool copy: gameId !== "" && gameId === root.selectedId
                        readonly property bool hovered: mouse.containsMouse || playMouse.containsMouse || root.menuRow === row
                        readonly property bool coverLoading: image.status === Image.Loading

                        x: index * root.cellW
                        width: root.cellW
                        height: root.cellH

                        // A cover the view just created or reused takes its first position without sliding there.
                        property bool settled: false
                        // A method, not an arrow function: callLater() drops a call to a destroyed object's method.
                        function settle() { settled = true }
                        Component.onCompleted: {
                            shownX = x
                            shownY = lineY
                            // A cover made for a regrouped line fades in, as its game came from another line.
                            if (root.reflowing && root.places[row] !== undefined)
                                arrive.restart()
                            Qt.callLater(cell.settle)
                        }
                        Connections {
                            target: line
                            function onPooled() {
                                cell.settled = false
                                slide.stop()
                                grow.stop()
                                arrive.stop()
                                cell.enterScale = 1
                                cell.shiftX = 0
                                cell.shiftY = 0
                                cell.growFrom = 1
                                cell.opacity = 1
                            }
                            function onReused() { Qt.callLater(cell.settle) }
                        }

                        // The view places lines from C++, which a Behavior on y never sees: a cover that moves while the
                        // layout changes size is drawn at its old place and slides to the new one.
                        readonly property real lineY: line.y
                        property real shownX: 0
                        property real shownY: 0
                        property real shiftX: 0
                        property real shiftY: 0
                        function follow(dx: real, dy: real) {
                            if (!root.reflowing || !settled || arrive.running)
                                return
                            slide.stop()
                            shiftX += dx
                            shiftY += dy
                            slide.restart()
                        }
                        onXChanged: { follow(shownX - x, 0); shownX = x }
                        onLineYChanged: { follow(0, shownY - lineY); shownY = lineY }
                        // A reflow regroups the lines: this cover now shows another game, which slides from where it was
                        // drawn on this line, or fades in when it comes from another line.
                        onRowChanged: {
                            const was = root.places[row]
                            if (!root.reflowing || !settled || was === undefined)
                                return
                            slide.stop()
                            if (was.group !== line.group || was.place !== line.place) {
                                // Sliding from another line would cross the other covers on a diagonal.
                                shiftX = 0
                                shiftY = 0
                                arrive.restart()
                            } else {
                                shiftX = was.x - shownX
                                shiftY = was.y - shownY
                                slide.restart()
                            }
                        }
                        // Moving to another line: grows from motion.reflow_scale about its centre as it fades in.
                        property real enterScale: 1
                        ParallelAnimation {
                            id: arrive
                            MotionNumber { target: cell; property: "opacity"; from: 0; to: 1; fade: true; speed: "normal" }
                            MotionNumber { target: cell; property: "enterScale"; from: Theme.motion.reflowScale; to: 1; speed: "normal" }
                        }
                        ParallelAnimation {
                            id: slide
                            MotionNumber { target: cell; property: "shiftX"; to: 0; speed: "normal" }
                            MotionNumber { target: cell; property: "shiftY"; to: 0; speed: "normal" }
                        }

                        // Starts drawn at the old cover size and grows or shrinks to the new one as it slides.
                        // Scaling the whole cell keeps the Play button, badges and title on the cover.
                        property real growFrom: 1
                        transform: [
                            Scale { origin.x: cell.width / 2; origin.y: cell.height / 2; xScale: cell.enterScale; yScale: cell.enterScale },
                            Scale { xScale: cell.growFrom; yScale: cell.growFrom },
                            Translate { x: cell.shiftX; y: cell.shiftY }
                        ]
                        MotionNumber { id: grow; target: cell; property: "growFrom"; to: 1; speed: "normal" }
                        Connections {
                            target: root
                            function onCoversResized(ratio) {
                                if (!cell.settled)
                                    return
                                grow.stop()
                                // From the size on screen, so a toggle mid-animation doesn't jump.
                                cell.growFrom *= ratio
                                grow.restart()
                            }
                        }

                        Item {
                            id: card
                            width: root.coverW
                            height: root.coverH + root.titleH
                            scale: mouse.pressed ? Theme.motion.pressScale : 1
                            Behavior on scale { enabled: Motion.on; MotionNumber {} }

                            Item {
                                id: face
                                width: parent.width
                                height: root.coverH
                                opacity: (cell.installed || (Library.temporaryView !== "" && Library.sort === "added")) && !cell.hidden ? 1 : Theme.list.uninstalledOpacity

                                Item {
                                    id: art
                                    anchors.fill: parent
                                    layer.enabled: true
                                    // The default texture comes out short of the device pixels and blurs the cover.
                                    layer.textureSize: Qt.size(Math.ceil(width * root.dpr), Math.ceil(height * root.dpr))
                                    layer.effect: MultiEffect {
                                        maskEnabled: true
                                        maskSource: artMask
                                        maskThresholdMin: 0.5
                                        maskSpreadAtMin: 1.0
                                    }

                                    // The picture grows inside the cover's clip, so the cell, ring and badges stay put.
                                    Item {
                                        anchors.fill: parent
                                        scale: cell.hovered && Motion.on ? Theme.grid.hoverZoom : 1
                                        Behavior on scale { enabled: Motion.on; MotionNumber { speed: "normal" } }

                                        ArtPlaceholder {
                                            anchors.fill: parent
                                            hue: cell.hue
                                            visible: image.status !== Image.Ready || image.arriving

                                            Label {
                                                anchors.fill: parent
                                                anchors.margins: Theme.layout.spacing
                                                // Only for a game without a cover: a loading one would flash its title.
                                                visible: cell.coverUrl.toString() === "" || image.status === Image.Error
                                                horizontalAlignment: Text.AlignHCenter
                                                verticalAlignment: Text.AlignVCenter
                                                wrapMode: Text.Wrap
                                                elide: Text.ElideRight
                                                text: cell.title
                                                color: Theme.palette.text
                                                font.pixelSize: Theme.grid.titleSize
                                                font.weight: Theme.font.strongWeight
                                            }
                                        }

                                        FadeImage {
                                            id: image
                                            anchors.fill: parent
                                            source: root.coversArmed ? cell.coverUrl : ""
                                            sourceSize: root.coverDecode
                                            fillMode: Image.PreserveAspectCrop
                                            smooth: true
                                            cache: true
                                            retainOnResize: true
                                            fades: root.coverFades
                                        }
                                    }

                                    Surface {
                                        anchors.fill: parent
                                        fill: Theme.grid.hoverOverlay
                                        fillEnd: Theme.grid.hoverOverlayEnd
                                        direction: Theme.grid.hoverGradientDirection
                                        opacity: cell.hovered ? 1 : 0
                                        Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                                    }
                                }

                                Rectangle {
                                    id: artMask
                                    anchors.fill: parent
                                    radius: Theme.grid.radius
                                    visible: false
                                    layer.enabled: true
                                }
                            }

                            Rectangle {
                                visible: cell.current || cell.selected || cell.copy
                                anchors.fill: face
                                anchors.margins: -(Theme.grid.ringGap + Theme.grid.ringWidth)
                                radius: Theme.grid.radius + Theme.grid.ringGap + Theme.grid.ringWidth
                                color: "transparent"
                                border.width: Theme.grid.ringWidth
                                border.color: Theme.grid.ringColor
                                opacity: cell.current ? 1 : Theme.grid.selectedOpacity
                            }

                            CoverPill {
                                readonly property bool dated: ["added", "last_played", "play_time"].includes(Library.sort)
                                anchors.fill: face
                                opacity: face.opacity
                                text: dated ? cell.sortValue : ""
                                isNew: Library.sort === "added" && cell.isNew
                                keepInside: root.titleH > 0
                            }

                            Badge {
                                id: platformBadge
                                visible: Theme.grid.platformIcon !== "off" && opacity > 0
                                opacity: Theme.grid.platformIcon === "always" || cell.hovered ? face.opacity : 0
                                Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                                anchors.top: face.top
                                anchors.left: face.left
                                anchors.margins: Theme.grid.platformIconMargin
                                width: Theme.grid.platformIconSize
                                iconPath: Icons.forPlatform(cell.platformIcon)
                            }

                            Row {
                                anchors.top: face.top
                                anchors.right: face.right
                                anchors.margins: Theme.grid.badgeMargin
                                spacing: Theme.layout.spacingSmall
                                layoutDirection: Qt.RightToLeft

                                Badge {
                                    visible: cell.favorite
                                    iconPath: Icons.star
                                }
                                Badge {
                                    visible: cell.updating
                                    iconPath: Icons.arrowDown
                                }
                                Badge {
                                    visible: cell.running
                                    Rectangle {
                                        anchors.centerIn: parent
                                        width: parent.width / 3
                                        height: width
                                        radius: width / 2
                                        color: Theme.list.runningColor
                                    }
                                }
                            }

                            Label {
                                visible: General.gridShowTitles
                                anchors.top: face.bottom
                                anchors.topMargin: Theme.layout.spacingSmall
                                width: parent.width
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                                text: cell.title
                                color: Theme.list.text
                                font.pixelSize: Theme.grid.titleSize
                                opacity: face.opacity
                            }
                        }

                        Surface {
                            id: playButton
                            z: 1
                            readonly property bool shown: Theme.grid.playButton !== "off" && cell.hovered && !cell.running
                            visible: opacity > 0
                            opacity: shown ? 1 : 0
                            Behavior on opacity { enabled: Motion.fades; MotionNumber { fade: true } }
                            x: card.x + (Theme.grid.playButton === "center" ? (root.coverW - width) / 2
                                                                            : root.coverW - width - Theme.grid.playButtonMargin)
                            y: Theme.grid.playButton === "center" ? (root.coverH - height) / 2
                                                                  : root.coverH - height - Theme.grid.playButtonMargin
                            width: Theme.grid.playButtonLabel === "" ? height : playRow.implicitWidth + height / 2
                            height: Theme.grid.playButtonSize
                            radius: height / 2
                            fill: Theme.grid.playButtonBackground
                            fillEnd: Theme.grid.playButtonBackgroundEnd
                            direction: Theme.layout.gradientDirection
                            scale: playMouse.pressed ? Theme.motion.pressScale : 1
                            Behavior on scale { enabled: Motion.on; MotionNumber {} }

                            Row {
                                id: playRow
                                anchors.centerIn: parent
                                spacing: Theme.layout.spacingSmall

                                Icon {
                                    anchors.verticalCenter: parent.verticalCenter
                                    path: Icons.playFill
                                    size: playButton.height * 0.5
                                    color: Theme.grid.playButtonIconColor
                                }
                                Label {
                                    visible: text !== ""
                                    anchors.verticalCenter: parent.verticalCenter
                                    text: Theme.grid.playButtonLabel
                                    color: Theme.grid.playButtonIconColor
                                    font.pixelSize: Theme.grid.playButtonFontSize
                                    font.bold: Theme.launchButton.bold
                                }
                            }

                            MouseArea {
                                id: playMouse
                                anchors.fill: parent
                                enabled: playButton.shown
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: {
                                    root.clickRow(cell.row, 0)
                                    grid.forceActiveFocus()
                                    root.launchRequested()
                                }
                            }
                        }

                        MouseArea {
                            id: mouse
                            x: card.x
                            width: root.coverW
                            height: root.coverH + root.titleH
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            acceptedButtons: Qt.LeftButton | Qt.RightButton

                            ToolTip.visible: containsMouse && !General.gridShowTitles
                            ToolTip.delay: Theme.tooltip.delay
                            ToolTip.text: cell.title

                            onClicked: mouse => {
                                if (mouse.button === Qt.RightButton) {
                                    const p = mapToItem(grid, mouse.x, mouse.y)
                                    root.openMenu(cell.row, p.x, p.y)
                                    return
                                }
                                root.clickRow(cell.row, mouse.modifiers)
                                grid.forceActiveFocus()
                                if (!General.gridPanel && !(mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier))) {
                                    const error = General.setGridPanel(true)
                                    if (error !== "")
                                        root.failed(qsTr("Couldn't save the setting"), error)
                                }
                            }
                            onDoubleClicked: mouse => {
                                if (mouse.button === Qt.LeftButton && !(mouse.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)))
                                    root.launchRequested()
                            }
                        }
                    }
                }
            }
        }

        component Badge: Rectangle {
            property string iconPath
            default property alias content: slot.data

            width: Theme.grid.badgeSize
            height: width
            radius: width / 2
            color: Theme.grid.badgeBackground

            Icon {
                anchors.centerIn: parent
                visible: parent.iconPath !== ""
                path: parent.iconPath
                size: parent.width * 0.6
                color: Theme.grid.badgeIconColor
            }
            Item {
                id: slot
                anchors.fill: parent
            }
        }
    }

    // The grid's width jumps as a panel toggle starts, so the pill glides to its new middle with the slide
    // instead. A window resize follows the grid at once.
    readonly property real pillX: gridClip.x + (grid.width - sizePill.width) / 2
    property real pillGlideX: pillX
    // Started here rather than through a Behavior: its `enabled` binding may not have caught up with the toggle yet.
    MotionNumber { id: pillGlide; target: root; property: "pillGlideX"; speed: "normal" }
    onPillXChanged: {
        if (ready && Motion.on && panelWanted !== shownPanel) {
            pillGlide.to = pillX
            pillGlide.restart()
        } else {
            pillGlide.stop()
            pillGlideX = pillX
        }
    }

    PopoverBackground {
        id: sizePill
        visible: root.selectionCount === 0
        x: root.pillGlideX
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.grid.margin
        width: pillRow.implicitWidth + 2 * Theme.layout.spacing
        height: root.pillHeight
        radius: Theme.radius.pill

        Row {
            id: pillRow
            anchors.centerIn: parent
            spacing: Theme.layout.spacingSmall

            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                plain: true
                width: Theme.grid.pillButtonSize
                height: width
                icon: Icons.minimize
                tip: Actions.tip(qsTr("Smaller covers"), Actions.keys.grid_smaller)
                onClicked: { root.resize(-1); root.focusList() }
            }
            SettingsSlider {
                id: sizeSlider
                anchors.verticalCenter: parent.verticalCenter
                width: Theme.grid.sliderWidth
                from: Theme.grid.minCoverWidth
                to: Theme.grid.maxCoverWidth
                stepSize: 1
                value: root.coverWidth
                onMoved: root.setCoverWidth(value)
                onPressedChanged: if (!pressed) saveTimer.restart()
            }
            IconButton {
                anchors.verticalCenter: parent.verticalCenter
                plain: true
                width: Theme.grid.pillButtonSize
                height: width
                icon: Icons.add
                tip: Actions.tip(qsTr("Bigger covers"), Actions.keys.grid_bigger)
                onClicked: { root.resize(1); root.focusList() }
            }
        }
    }

    Rectangle {
        visible: root.selectionCount > 0
        x: root.pillGlideX
        anchors.bottom: parent.bottom
        anchors.bottomMargin: Theme.grid.margin
        width: sizePill.width
        height: root.pillHeight
        radius: Theme.radius.pill
        color: Theme.popover.background
        border.color: Theme.popover.border
        border.width: Theme.popover.borderWidth

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 2 * Theme.layout.spacing
            anchors.rightMargin: 2 * Theme.layout.spacing
            spacing: Theme.layout.spacing

            Label {
                Layout.fillWidth: true
                text: qsTr("%1 selected").arg(root.selectionCount)
                color: Theme.list.selectionBarText
                elide: Text.ElideRight
            }
            Icon {
                Layout.rightMargin: Theme.layout.spacingSmall
                path: Icons.close
                size: Theme.list.sortValueFontSize + 2
                color: Theme.list.selectionBarText
                opacity: clearMouse.containsMouse ? 1 : 0.7

                MouseArea {
                    id: clearMouse
                    anchors.fill: parent
                    anchors.margins: -6
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.clearSelection()

                    ToolTip.visible: containsMouse
                    ToolTip.delay: Theme.tooltip.delay
                    ToolTip.text: qsTr("Clear the selection")
                }
            }
        }
    }

    GridPanel {
        id: panel
        visible: root.slide > 0
        x: root.width - root.slide * (width + Theme.grid.panelMargin)
        y: grid.y + grid.topMargin
        height: root.height - y - Theme.grid.panelMargin
        game: root.currentGame
        onLaunchRequested: root.launchRequested()
        onStopRequested: root.stopRequested()
        onFailed: (title, error) => root.failed(title, error)
        onEmulatorMessage: (title, text, gameId) => root.emulatorMessage(title, text, gameId)
        onEditRequested: root.editRequested()
        onMenuRequested: button => root.openMenuBelow(Library.rowOfGame(root.currentGame.id), button)
        onHistoryRequested: root.historyRequested()
        onCustomizeRequested: root.customizeRequested()
        onPageRequested: root.pageRequested()
    }

    function openInstallDialog() {
        panel.openInstallDialog()
    }

    function openPanelMenu() {
        panel.openMenu()
    }

    function pageMenuForScreenshot(place) {
        panel.pageMenuForScreenshot(place)
    }
}
