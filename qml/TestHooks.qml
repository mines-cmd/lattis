import QtQuick

// What the LATTIS_* hooks call (src/app/testhooks.cpp). Main.qml makes it only for a run that has one.
Item {
    function dragPlatformForScreenshot(spec) {
        const [id, offset] = spec.split(":")
        rail.dragForScreenshot(id, parseInt(offset))
    }

    function dragToolbarForScreenshot(spec) {
        const [name, offset] = spec.split(":")
        toolbar.dragForScreenshot(name, parseInt(offset))
    }

    function dragPlatformInSettings(spec) {
        const [id, offset] = spec.split(":")
        settingsWindow.dragPlatformForScreenshot(id, parseInt(offset))
    }

    function themeDialogInSettings(kind) {
        settingsWindow.themeDialogForScreenshot(kind)
    }

    function makeUndoableChange(kind) {
        const game = browser.currentGame
        switch (kind) {
        case "hide": hideGame(game); break
        case "save": Library.saveGame(game.id, { description: "Changed for the screenshot" }); break
        case "delete_game": Library.removeGame(game.id, true); break
        case "delete_tag": Library.removeTag(game.tags[0].name); break
        case "move_platform": Library.movePlatform(Library.platforms[1].id, -1); break
        }
    }

    function collectionDialogForScreenshot(id) {
        browser.askCollection("edit", id, "", [])
    }

    function playHistoryForScreenshot(id) {
        browser.selectGame(id)
        openPlayHistory(browser.currentGame)
    }

    // "1" opens the page; "viewer" or "viewer/<n>" also opens the n-th item (the first), "menu" the first tile's menu; ";"-joined "filter:<section>=<keys>" and "panel" set filters and open the narrow window's panel.
    function galleryForScreenshot(spec) {
        setGalleryOpen(true)
        galleryPage.item.autoOpen = spec
    }

    // "edit" also turns on edit mode; "edit/<card>:<dx>:<dy>" shows that card held and dragged that far.
    function overviewForScreenshot(mode) {
        setOverviewOpen(true)
        if (mode.startsWith("edit"))
            overviewPage.item.editForScreenshot(mode.split("/")[1] ?? "")
    }

    function statsForScreenshot(spec) {
        setStatsOpen(true)
        const [period, suffix] = spec.split("/")
        const parts = period.split("-")
        if (parts.length === 2)
            statsPage.item.pick(parseInt(parts[0]), parseInt(parts[1]))
        else if (/^\d{4}$/.test(period))
            statsPage.item.pickYear(parseInt(period))
        if (suffix === "picker")
            statsPage.item.pickerPending = true
    }

    function selectGame(id) {
        browser.selectGame(id)
    }

    function scrollList(pixelsPerSecond) {
        browser.scrollThrough(pixelsPerSecond)
    }

    function selectAndLaunch(id) {
        browser.selectGame(id)
        launch(Library.gameAt(Library.rowOfGame(id)))
    }

    function openSetupAt(n) {
        const step = parseInt(n) - 1
        const pending = Library.setupPending
        openSetup(step)
        if (pending && step === setupGuide.item.doneStep)
            setupGuide.item.finish()
    }

    function emulatorNotesForScreenshot(mode) {
        const notes = qsTr("## Highlights\n\n- Faster shader compilation\n- Fixed crash on startup with some controllers\n- New **Vulkan** renderer option\n\nSee the [full changelog](https://example.com).")
        emulatorUpdated("Eden", "v0.2.1", notes)
        if (mode === "many")
            emulatorUpdated("DuckStation", "0.1-9000", "")
        if (mode !== "toast")
            openEmulatorNotes()
    }

    function openFindRomFoldersForScreenshot(path) {
        setupGuide.item?.page?.openFindDialogForScreenshot?.(path)
    }

    function expandSetupRowForScreenshot(platformId) {
        setupGuide.item?.page?.expandForScreenshot?.(platformId)
    }

    function testMetadataKeyForScreenshot() {
        setupGuide.item?.page?.testForScreenshot?.()
    }

    // The screenshot hook's "<game id>[/general|images|launch|saves]".
    function selectAndEdit(spec) {
        const [id, tab] = spec.split("/")
        browser.selectGame(id)
        editGame(id, Math.max(0, ["general", "images", "launch", "saves"].indexOf(tab)))
    }

    function lookUpInEditor() {
        editorLoader.item?.lookUp()
    }

    function uninstallInEditor() {
        editorLoader.item?.uninstall()
    }

    function tabInEditor(tab) {
        if (editorLoader.item)
            editorLoader.item.tab = tab
    }

    function copyChangesInEditor(spec) {
        const editor = editorLoader.item
        if (!editor)
            return
        for (const part of spec.split(",")) {
            const [op, id] = part.split(":")
            if (op === "link")
                editor.addCopy(id)
            else if (op === "unlink")
                editor.toggleCopyUnlink(id)
            else if (op === "main")
                editor.setCopyMain(id)
        }
    }

    function mediaFoldersInEditor() {
        editorLoader.item?.openMediaFolders()
    }

    function installDialogForScreenshot() {
        if (gridView)
            browser.openInstallDialog()
        else
            details?.openInstallDialog()
    }

    function logoForScreenshot(mode) {
        details?.logoForScreenshot(mode)
    }

    function gameMenuForScreenshot(spec) {
        const [id, submenu] = spec.split("/")
        if (id === "page" && gridView)
            browser.openPanelMenu()
        else if (id === "page")
            details?.openMenu()
        else
            browser.openMenu(Library.rowOfGame(id))
        if (submenu !== undefined)
            browser.openMenuSubmenu(submenu)
    }

    function gamePageMenuForScreenshot(spec) {
        const [place, submenu] = spec.split("/")
        if (gridView)
            browser.pageMenuForScreenshot(place === "chips" ? "grid_chips" : "grid_panels")
        else
            details?.pageMenuForScreenshot(place, submenu)
    }

    function clipForScreenshot(spec) {
        details?.clipForScreenshot(spec)
    }

    function selectGamesForScreenshot(ids) {
        browser.selectGames(ids.split(","))
    }

    function platformMenuForScreenshot(id) {
        rail.openPlatformMenuForScreenshot(id)
    }

    function railMenuForScreenshot(which) {
        if (which === "friends")
            rail.openStatusMenuForScreenshot()
        else
            rail.openRailMenu(rail.height / 2)
    }

    function toolbarMenuForScreenshot() {
        toolbar.openMenu(toolbar.width / 2, toolbar.height)
    }

    function appMenuForScreenshot(mode) {
        rail.openMenu()
        if (mode !== "menu")
            rail.openSubmenuForScreenshot(mode)
    }

    function detailedLookupInEditor(name) {
        editorLoader.item?.openDetailedLookup(name === "1" ? "" : name, name !== "1")
    }

    function useDetailedLookupInEditor() {
        editorLoader.item?.useDetailedLookup()
    }

    function browseArtInEditor(kind) {
        editorLoader.item?.browseArt(kind)
    }

    function openBulkLookupForScreenshot(mode, replace, size) {
        openBulkLookup(window, mode.startsWith("tags"))
        if (replace)
            bulkLookupWindow.setReplaceExisting(true)
        const wh = size.split("x")
        if (wh.length === 2) {
            bulkLookupWindow.width = Number(wh[0])
            bulkLookupWindow.height = Number(wh[1])
        }
        const [action, ids] = mode.split(":")
        if (action.endsWith("look_up") && ids)
            bulkLookupWindow.lookUpOnly(ids.split(","))
        else if (action.endsWith("look_up"))
            bulkLookupWindow.lookUp()
    }

    function bulkFilterForScreenshot(state) {
        bulkLookupWindow?.filterResults(state)
    }

    function bulkTagsForScreenshot(search) {
        bulkLookupWindow?.openTags(search)
    }

    // Stands in for the Add session dialog until it exists: a date field to try the calendar on.
    function dateFieldForScreenshot(spec) {
        const parts = spec.split("/")
        dateFieldHost.active = true
        dateFieldHost.y = parts.includes("bottom") ? height - dateFieldHost.height - 40 : 80
        const when = parts[0].match(/^(\d+)-(\d+)-(\d+) (\d+):(\d+)$/)
        if (when)
            dateFieldHost.item.field.value = new Date(+when[1], +when[2] - 1, +when[3], +when[4], +when[5])
        const limit = parts.find(part => part.startsWith("max="))?.slice(4).split("-")
        if (limit)
            dateFieldHost.item.field.maximumDate = new Date(+limit[0], +limit[1] - 1, +limit[2])
        if (parts.includes("open"))
            dateFieldHost.item.field.openCalendar()
    }

    Loader {
        id: dateFieldHost
        active: false
        anchors.horizontalCenter: parent.horizontalCenter
        source: "components/DateFieldHost.qml"
    }
}
