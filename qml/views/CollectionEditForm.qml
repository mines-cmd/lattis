pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Layouts
import "../components/TagSearch.js" as TagSearch

// See docs/code/qml.md.
ColumnLayout {
    id: root

    // Empty makes a new collection, starting with `ids` or, with `fromFilters`, the filters now on.
    property string collectionId
    property var ids: []
    property bool fromFilters: false
    readonly property bool creating: collectionId === ""
    spacing: Theme.gameEditor.rowSpacing
    // Closes the dialog; the text is what Library.editCollection failed with, if anything.
    signal finished(string error)
    signal cancelled()

    property string name
    property bool renaming: false
    property string nameError
    property bool rulesOn: false
    property string tab: "rules"
    property var platforms: []
    property var excludedPlatforms: []
    property bool installedOnly: false
    property bool favoritesOnly: false
    property var statuses: []
    property var tags: []
    property var deletedTags: []
    property bool matchAllTags: false
    property var steam: []
    property int yearFrom: 0
    property int yearTo: 0
    property real minRating: -1
    property real savedRating: -1
    property var playTimes: []
    property string lastPlayed: ""
    property var achievements: []
    property var excludedStatuses: []
    property var excludedTags: []
    property var excludedSteam: []
    property var excludedPlayTimes: []
    property var excludedAchievements: []
    property bool matchAny: false
    // The tag chips in the order they were chosen: it only changes when one comes or goes, so a chip
    // keeps its place and its keyboard focus while it changes state.
    property var chosenTags: []
    property var added: []
    property var removed: []
    property var dropAdded: []
    property var dropRemoved: []
    property var takeAdded: []
    property var takeRemoved: []
    property int generation: 0
    property int matches: 0
    property string sort: ""
    property bool sortDescending: false
    property string groupBy: ""

    readonly property var sortChoices: [
        { id: "", name: qsTr("Keep current") },
        { id: "title", name: qsTr("Title") },
        { id: "last_played", name: qsTr("Last played") },
        { id: "play_time", name: qsTr("Play time") },
        { id: "rating", name: qsTr("Rating") },
        { id: "year", name: qsTr("Release") },
        { id: "added", name: qsTr("Added") },
        { id: "achievements", name: qsTr("Achievements") },
        { id: "size", name: qsTr("Size") },
        { id: "platform", name: qsTr("Platform") },
    ]
    readonly property var groupChoices: [
        { id: "", name: qsTr("Keep current") },
        { id: "platform", name: qsTr("Platform") },
        { id: "status", name: qsTr("Status") },
        { id: "year", name: qsTr("Year") },
        { id: "rating", name: qsTr("Rating") },
        { id: "last_played", name: qsTr("Last played") },
        { id: "installed", name: qsTr("Installed") },
        { id: "collection", name: qsTr("Collection") },
        { id: "none", name: qsTr("None") },
    ]
    readonly property var directionChoices: [
        { id: false, name: qsTr("Ascending") },
        { id: true, name: qsTr("Descending") },
    ]

    readonly property var rules: ({
        sort: sort, sortDescending: sortDescending, groupBy: groupBy,
        enabled: rulesOn, platforms: platforms, excludedPlatforms: excludedPlatforms, installedOnly: installedOnly, favoritesOnly: favoritesOnly,
        statuses: statuses, tags: tags, matchAllTags: matchAllTags && tags.length >= 2, steam: steam,
        yearFrom: yearFrom, yearTo: yearTo, minRating: minRating, playTimes: playTimes,
        lastPlayed: lastPlayed, achievements: achievements, matchAny: matchAny,
        excludedStatuses: excludedStatuses, excludedTags: excludedTags, excludedSteam: excludedSteam,
        excludedPlayTimes: excludedPlayTimes, excludedAchievements: excludedAchievements
    })
    readonly property bool hasRules: platforms.length > 0 || excludedPlatforms.length > 0 || installedOnly || favoritesOnly || statuses.length > 0
        || tags.length > 0 || steam.length > 0 || yearFrom > 0 || yearTo > 0 || minRating >= 0
        || playTimes.length > 0 || lastPlayed !== "" || achievements.length > 0 || matchAny
        || excludedStatuses.length > 0 || excludedTags.length > 0 || excludedSteam.length > 0
        || excludedPlayTimes.length > 0 || excludedAchievements.length > 0

    // A platform the loaded rules name keeps its chip while off, even with no game on it.
    property var savedPlatforms: []
    // A string only notifies when it differs, so a library change doesn't rebuild the chips under the keyboard.
    readonly property string platformsKey: {
        const choices = Library.gameCounts.map(p => ({ id: p.id, name: p.name }))
        for (const id of savedPlatforms) {
            if (!choices.some(c => c.id === id))
                choices.push({ id: id, name: id })
        }
        return JSON.stringify(choices)
    }
    readonly property var platformChoices: JSON.parse(platformsKey)

    readonly property var onlyChoices: [
        { id: "installed", name: qsTr("Installed") },
        { id: "favorites", name: qsTr("Favorites") },
    ]
    readonly property var steamChoices: [
        { id: "owned", name: qsTr("Owned") },
        { id: "family", name: qsTr("Family") },
    ]
    readonly property var onlyPicked: {
        const on = []
        if (installedOnly)
            on.push("installed")
        if (favoritesOnly)
            on.push("favorites")
        return on
    }

    readonly property var playTimeNames: ({
        never: qsTr("Never"), under_2h: qsTr("< 2 h"), "2_10h": qsTr("2–10"), "10_50h": qsTr("10–50"),
        "50_100h": qsTr("50–100"), over_100h: qsTr("100 h +")
    })
    readonly property var playTimeModel: Library.playTimeChoices.map(c => ({ id: c.id, name: playTimeNames[c.id] ?? c.name }))

    readonly property var lastPlayedChoices: [
        { id: "", name: qsTr("Any time") },
        { id: "week", name: qsTr("Week") },
        { id: "month", name: qsTr("Month") },
        { id: "year", name: qsTr("Year") },
        { id: "older", name: qsTr("Older"), tip: qsTr("Over a year ago") },
        { id: "never", name: qsTr("Never"), tip: qsTr("Never played") },
    ]

    // A half step nobody's game is rated in only shows while the collection has it saved.
    readonly property var ratingChoices: {
        const histogram = Library.ratingHistogram
        const choices = [{ id: -1, name: qsTr("Any") }]
        for (let step = 0; step <= 10; step++) {
            const r = step / 2
            if (r !== savedRating && r !== minRating && (histogram[step]?.games ?? 0) === 0)
                continue
            choices.push({ id: r, name: step === 10 ? "5" : qsTr("%1+").arg(r),
                           tip: step === 0 ? qsTr("Any game that has a rating") : "" })
        }
        return choices
    }

    // Chosen tags are chips above the field, so the matches only offer the others.
    property int tagHighlight: 0
    readonly property var tagMatches: TagSearch.matching(
        Library.tags.filter(t => t.games > 0 && !chosenTags.includes(t.name)), tagSearch.text, Library.matchesSearch, [])

    function tagColor(name) {
        const palette = Theme.tags.palette
        const tag = Library.tags.find(t => t.name === name)
        return palette.length > 0 && tag ? palette[tag.color % palette.length] : "transparent"
    }

    function addTag(name, state = Library.FilterIncluded) {
        if (!name || chosenTags.includes(name))
            return
        chosenTags = chosenTags.concat([name])
        setState("tags", "excludedTags", name, state)
        tagHighlight = 0
        tagSearch.forceActiveFocus()
    }

    function toggled(list, value) {
        const next = list.slice()
        const i = next.indexOf(value)
        if (i >= 0)
            next.splice(i, 1)
        else
            next.push(value)
        return next
    }

    function removeTag(name) {
        setState("tags", "excludedTags", name, Library.FilterOff)
        // The chip is about to go; without this the focus, and Escape with it, would go too.
        form.forceActiveFocus()
        chosenTags = chosenTags.filter(t => t !== name)
    }

    function stateOf(included, excluded, value) {
        return root[excluded].includes(value) ? Library.FilterExcluded
             : root[included].includes(value) ? Library.FilterIncluded : Library.FilterOff
    }

    // `included` and `excluded` name the two list properties of one rule.
    function setState(included, excluded, value, state) {
        const place = (list, on) => on === list.includes(value) ? list
            : on ? list.concat([value]) : list.filter(v => v !== value)
        root[included] = place(root[included], state === Library.FilterIncluded)
        root[excluded] = place(root[excluded], state === Library.FilterExcluded)
    }

    function toggle(included, excluded, value) {
        setState(included, excluded, value, stateOf(included, excluded, value) === Library.FilterOff
                 ? Library.FilterIncluded : Library.FilterOff)
    }

    function exclude(included, excluded, value) {
        setState(included, excluded, value, stateOf(included, excluded, value) === Library.FilterExcluded
                 ? Library.FilterOff : Library.FilterExcluded)
    }

    function excludeTag(name) {
        if (stateOf("tags", "excludedTags", name) === Library.FilterExcluded)
            removeTag(name)
        else
            exclude("tags", "excludedTags", name)
    }

    function pickOnly(id) {
        if (id === "installed")
            installedOnly = !installedOnly
        else
            favoritesOnly = !favoritesOnly
    }

    function load() {
        const d = creating ? Library.collectionDraft(ids, fromFilters) : Library.collectionDetails(collectionId)
        name = d.name ?? ""
        rulesOn = d.enabled ?? false
        tab = "rules"
        sort = d.sort ?? ""
        sortDescending = d.sortDescending ?? false
        groupBy = d.groupBy ?? ""
        platforms = d.platforms ?? []
        excludedPlatforms = d.excludedPlatforms ?? []
        savedPlatforms = platforms.concat(excludedPlatforms)
        installedOnly = d.installedOnly ?? false
        favoritesOnly = d.favoritesOnly ?? false
        statuses = d.statuses ?? []
        tags = d.tags ?? []
        deletedTags = d.deletedTags ?? []
        matchAllTags = d.matchAllTags ?? false
        steam = d.steam ?? []
        yearFrom = d.yearFrom ?? 0
        yearTo = d.yearTo ?? 0
        minRating = d.minRating ?? -1
        savedRating = minRating
        playTimes = d.playTimes ?? []
        lastPlayed = d.lastPlayed ?? ""
        achievements = d.achievements ?? []
        excludedStatuses = d.excludedStatuses ?? []
        excludedTags = d.excludedTags ?? []
        excludedSteam = d.excludedSteam ?? []
        excludedPlayTimes = d.excludedPlayTimes ?? []
        excludedAchievements = d.excludedAchievements ?? []
        matchAny = d.matchAny ?? false
        chosenTags = tags.concat(excludedTags.filter(t => !tags.includes(t)))
        added = creating ? [] : d.added ?? []
        removed = d.removed ?? []
        dropAdded = []
        dropRemoved = []
        takeAdded = creating ? d.added : []
        takeRemoved = []
        generation++
        recount()
        nameError = ""
        renaming = false
        if (creating)
            editName()
        else
            root.forceActiveFocus()
    }

    function editName() {
        renaming = true
        nameField.text = name
        nameField.selectAll()
        nameField.forceActiveFocus()
    }

    // A new collection has no name to fall back to, so an empty field stays open.
    function commitName() {
        if (!renaming)
            return
        const typed = nameField.text.trim()
        if (typed !== "") {
            name = typed
            nameError = Library.collectionNameError(collectionId, typed)
        } else if (name === "") {
            return
        }
        renaming = false
    }

    function clearRules() {
        platforms = []
        excludedPlatforms = []
        installedOnly = false
        favoritesOnly = false
        statuses = []
        tags = []
        matchAllTags = false
        steam = []
        yearFrom = 0
        yearTo = 0
        minRating = -1
        playTimes = []
        lastPlayed = ""
        achievements = []
        excludedStatuses = []
        excludedTags = []
        excludedSteam = []
        excludedPlayTimes = []
        excludedAchievements = []
        matchAny = false
        chosenTags = []
    }

    function recount() {
        recountTimer.stop()
        matches = Library.countCollectionMatches(collectionId, rules, dropAdded, dropRemoved,
                                                 idsOf(takeAdded), idsOf(takeRemoved))
    }

    function submit() {
        commitName()
        nameError = Library.collectionNameError(collectionId, name)
        if (nameError !== "") {
            editName()
            return
        }
        finished(Library.editCollection(collectionId, Object.assign({ name: name }, rules), dropAdded, dropRemoved,
                                        idsOf(takeAdded), idsOf(takeRemoved)))
    }

    Keys.onReturnPressed: if (creating) submit()
    Keys.onEnterPressed: if (creating) submit()

    TapHandler {
        onTapped: eventPoint => {
            if (root.renaming && !nameField.contains(nameField.mapFromItem(root, eventPoint.position))) {
                root.commitName()
                if (!root.renaming)
                    root.forceActiveFocus()
            }
        }
    }

    onRulesChanged: recountTimer.restart()
    onDropAddedChanged: recountTimer.restart()
    onDropRemovedChanged: recountTimer.restart()
    onTakeAddedChanged: recountTimer.restart()
    onTakeRemovedChanged: recountTimer.restart()

    Timer {
        id: recountTimer
        interval: 100
        onTriggered: root.recount()
    }

    // A game that isn't in the library has only its id: Steam's are shown as the app they name.
    function gameRows(games) {
        return games.map(g => {
            const missing = g.title === g.id
            return {
                id: g.id,
                title: !missing ? g.title
                    : g.id.startsWith("steam-") ? qsTr("Steam app %1").arg(g.id.slice(6)) : g.id,
                info: missing ? qsTr("Not in your library") : ""
            }
        })
    }

    function kept(games, drops) {
        return games.map(g => g.id).filter(id => !drops.includes(id))
    }

    // What a tick on `id` does in a list of `own` games (`extra` are the ones ticked in from the library,
    // `otherExtra` the other list's): an own game is dropped or given back, an extra one is taken out again.
    function pick(own, drops, extra, otherExtra, id, title) {
        const without = list => list.filter(g => g.id !== id)
        if (own.some(g => g.id === id)) {
            if (otherExtra.some(g => g.id === id))
                return { drops, extra, otherExtra: without(otherExtra) }
            return { drops: toggled(drops, id), extra, otherExtra }
        }
        if (extra.some(g => g.id === id))
            return { drops, extra: without(extra), otherExtra }
        return { drops, extra: extra.concat([{ id, title }]), otherExtra: without(otherExtra) }
    }

    function pickAdded(id, title) {
        const r = pick(added, dropAdded, takeAdded, takeRemoved, id, title)
        dropAdded = r.drops
        takeAdded = r.extra
        takeRemoved = r.otherExtra
    }

    function pickRemoved(id, title) {
        const r = pick(removed, dropRemoved, takeRemoved, takeAdded, id, title)
        dropRemoved = r.drops
        takeRemoved = r.extra
        takeAdded = r.otherExtra
    }

    function idsOf(games) {
        return games.map(g => g.id)
    }

    function heldCount(games, drops, extra, otherExtra) {
        return kept(games, drops.concat(idsOf(otherExtra))).length + extra.length
    }

    // A tab of games with a tick each, and a search that lists the library's games to tick in. It takes
    // the page's height when the tabs are there; without them it is as tall as its list, which the page
    // then sizes the dialog by.
    component ListPage: ColumnLayout {
        id: page
        property var games: []
        property var drops: []
        property var extra: []
        property var otherExtra: []
        property string empty
        property string hint
        property string searchHint
        signal toggled(string id, string title)

        readonly property string query: list.query
        readonly property var found: query === "" ? [] : Library.findGames(query, 200)
        readonly property var rows: query === ""
            ? root.gameRows(games).concat(root.gameRows(extra))
            : found.map(g => ({ id: g.id, title: g.title, info: g.platformName }))
        readonly property var members: root.kept(games, drops.concat(root.idsOf(otherExtra))).concat(root.idsOf(extra))

        Layout.preferredHeight: root.rulesOn ? 0 : implicitHeight
        spacing: Theme.layout.spacing

        Connections {
            target: root
            function onGenerationChanged() { list.clearSearch() }
        }

        CheckList {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            fill: true
            label: root.rulesOn ? "" : qsTr("Games")
            labelColor: Theme.gameEditor.headingColor
            noun: qsTr("%n game(s)", "", page.rows.length)
            searchable: true
            customSearch: true
            searchPlaceholder: qsTr("Search your library")
            withSelectAll: query !== ""
            emptyText: page.empty
            model: page.rows
            ticked: page.members
            maxListHeight: root.rulesOn ? page.height : Theme.collections.editListHeight
            onToggled: id => page.toggled(id, page.rows.find(r => r.id === id)?.title ?? id)
            onToggledMany: (ids, on) => {
                for (const id of ids)
                    page.toggled(id, page.rows.find(r => r.id === id)?.title ?? id)
            }
        }
        DialogHint {
            indented: false
            font.pixelSize: Theme.font.size
            visible: page.rows.length > 0
            text: page.query === "" ? page.hint : page.searchHint
        }
        Item { Layout.fillHeight: true }
    }

    component Group: ColumnLayout {
        property string title
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            Label {
                text: parent.parent.title
                color: Theme.collections.editSectionHeading
                opacity: Theme.collections.editSectionHeadingOpacity
                font.weight: Theme.font.strongWeight
                font.pixelSize: Theme.filters.headingFontSize
            }
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: 1
                color: Theme.collections.editSectionRule
            }
        }
    }

    // The name in a column of its own, the controls beside it; `tip` adds an info mark that explains the rule.
    component Rule: RowLayout {
        id: rule
        property string label
        property string tip
        property real labelHeight: Theme.filters.sortHeight
        default property alias content: body.data

        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        RowLayout {
            Layout.alignment: Qt.AlignTop
            Layout.preferredWidth: Theme.collections.editLabelWidth
            Layout.minimumWidth: Theme.collections.editLabelWidth
            Layout.maximumWidth: Theme.collections.editLabelWidth
            Layout.preferredHeight: rule.labelHeight
            spacing: Theme.layout.spacing / 2

            Label {
                id: ruleLabel
                Layout.fillWidth: true
                text: rule.label
                elide: Text.ElideRight
                color: Theme.gameEditor.hintColor
            }
            Icon {
                visible: rule.tip !== ""
                path: Icons.informationLine
                size: Theme.filters.headingFontSize + 3
                color: Theme.gameEditor.hintColor
            }
            HoverHandler { id: ruleHover }
            ToolTip.visible: rule.tip !== "" && ruleHover.hovered
            ToolTip.delay: Theme.tooltip.delay
            ToolTip.text: rule.tip
        }
        ColumnLayout {
            id: body
            Layout.fillWidth: true
            Layout.alignment: Qt.AlignTop
            spacing: Theme.layout.spacing
        }
    }

    ColumnLayout {
        Layout.fillWidth: true
        spacing: Theme.layout.spacing / 2

        Label {
            text: root.creating ? qsTr("New collection") : qsTr("Edit collection")
            color: Theme.gameEditor.hintColor
            font.pixelSize: Theme.font.smallSize
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.layout.spacing

            // The title is as tall as the field, so the rows below don't move when it opens.
            RowLayout {
                visible: !root.renaming
                Layout.fillWidth: true
                Layout.preferredHeight: Theme.controls.inputHeight
                spacing: Theme.layout.spacing / 2

                Label {
                    // Layouts round to whole pixels, and a fraction under the text's width elides it.
                    Layout.maximumWidth: Math.ceil(implicitWidth)
                    Layout.fillWidth: true
                    textFormat: Text.PlainText
                    text: root.name
                    elide: Text.ElideRight
                    color: Theme.gameEditor.headingColor
                    font.weight: Theme.font.strongWeight
                    font.pixelSize: Theme.gameEditor.headingFontSize

                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                    TapHandler {
                        gesturePolicy: TapHandler.ReleaseWithinBounds
                        onTapped: root.editName()
                    }
                }
                IconButton {
                    implicitWidth: Theme.controls.inputHeight
                    implicitHeight: Theme.controls.inputHeight
                    icon: Icons.editLine
                    plain: true
                    activeFocusOnTab: true
                    tip: qsTr("Rename")
                    onClicked: root.editName()
                }
                Item { Layout.fillWidth: true }
            }
            SettingsTextField {
                id: nameField
                visible: root.renaming
                Layout.fillWidth: true
                placeholderText: qsTr("Name of the collection")
                font.pixelSize: text === "" ? Theme.font.size : Theme.gameEditor.headingFontSize
                font.weight: text === "" ? Font.Normal : Theme.font.strongWeight
                invalid: root.nameError !== ""
                onTextEdited: root.nameError = ""
                onActiveFocusChanged: if (!activeFocus) root.commitName()
                onAccepted: {
                    root.commitName()
                    if (!root.renaming)
                        root.forceActiveFocus()
                }
                // Return would otherwise reach the form and create the collection.
                Keys.onReturnPressed: event => { accepted(); event.accepted = true }
                Keys.onEnterPressed: event => { accepted(); event.accepted = true }
                Keys.onEscapePressed: event => {
                    event.accepted = root.name !== ""
                    if (!event.accepted)
                        return
                    root.renaming = false
                    root.nameError = ""
                    root.forceActiveFocus()
                }
            }
            Label {
                text: qsTr("Add games by rules")
                color: Theme.gameEditor.hintColor

                HoverHandler { id: rulesHover }
                ToolTip.visible: rulesHover.hovered
                ToolTip.delay: Theme.tooltip.delay
                ToolTip.text: qsTr("On: games that match the rules join the collection by themselves, alongside the ones you add by hand. Off: only the games you add by hand.")
            }
            SettingsSwitch {
                checked: root.rulesOn
                onToggled: root.rulesOn = checked
            }
        }
        Label {
            visible: root.nameError !== ""
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: root.nameError
            color: Theme.controls.inputBorderInvalid
            font.pixelSize: Theme.font.smallSize
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Theme.layout.spacing

        Label {
            text: qsTr("Sort")
            color: Theme.gameEditor.hintColor
        }
        SettingsComboBox {
            Layout.fillWidth: true
            model: root.sortChoices.map(c => c.name)
            currentIndex: Math.max(0, root.sortChoices.findIndex(c => c.id === root.sort))
            onActivated: index => {
                const id = root.sortChoices[index].id
                root.sort = id
                root.sortDescending = id !== "" && id !== "title" && id !== "platform"
            }
        }
        SettingsComboBox {
            visible: root.sort !== ""
            model: root.directionChoices.map(c => c.name)
            currentIndex: root.sortDescending ? 1 : 0
            onActivated: index => root.sortDescending = index === 1
        }
        Label {
            text: qsTr("Group by")
            color: Theme.gameEditor.hintColor
        }
        SettingsComboBox {
            Layout.fillWidth: true
            model: root.groupChoices.map(c => c.name)
            currentIndex: Math.max(0, root.groupChoices.findIndex(c => c.id === root.groupBy))
            onActivated: index => root.groupBy = root.groupChoices[index].id
        }
    }

    TabRow {
        visible: root.rulesOn
        Layout.fillWidth: true
        model: [
            { id: "rules", name: qsTr("Rules") },
            { id: "added", name: qsTr("Added by hand"),
              count: root.heldCount(root.added, root.dropAdded, root.takeAdded, root.takeRemoved) },
            { id: "removed", name: qsTr("Left out"),
              count: root.heldCount(root.removed, root.dropRemoved, root.takeRemoved, root.takeAdded) },
        ]
        current: root.tab
        onPicked: id => root.tab = id
    }

    // The page sizes the dialog by the Rules page; with the rules off it is the list's own size.
    StackLayout {
        Layout.fillWidth: true
        Layout.fillHeight: true
        currentIndex: !root.rulesOn ? 1 : root.tab === "added" ? 1 : root.tab === "removed" ? 2 : 0

        Flickable {
            id: form
            Layout.preferredHeight: root.rulesOn ? formColumn.implicitHeight : 0
            contentHeight: formColumn.implicitHeight
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: SettingsScrollBar { id: formBar; trackless: true }
            Keys.onEscapePressed: root.cancelled()

            ColumnLayout {
                id: formColumn
                width: form.width - (formBar.visible ? formBar.thickness + Theme.layout.spacing : 0)
                spacing: Theme.collections.editSectionGap

                ColumnLayout {
                    visible: root.rulesOn
                    Layout.fillWidth: true
                    spacing: Theme.collections.editSectionGap

                    Group {
                        title: qsTr("Library")

                        Rule {
                            label: qsTr("Platform")
                            visible: root.platformChoices.length > 0
                            ChoiceChips {
                                Layout.fillWidth: true
                                multiple: true
                                triState: true
                                model: root.platformChoices
                                current: root.platforms
                                excluded: root.excludedPlatforms
                                onPicked: id => root.toggle("platforms", "excludedPlatforms", id)
                                onRightPicked: id => root.exclude("platforms", "excludedPlatforms", id)
                            }
                        }
                        Rule {
                            label: qsTr("Only")
                            ChoiceChips {
                                Layout.fillWidth: true
                                multiple: true
                                model: root.onlyChoices
                                current: root.onlyPicked
                                onPicked: id => root.pickOnly(id)
                            }
                        }
                        // Everything from here down is what Match covers; Platform and Only always narrow.
                        Rule {
                            label: qsTr("Match")
                            labelHeight: Theme.filters.matchHeight
                            SegmentedToggle {
                                Layout.preferredHeight: Theme.filters.matchHeight
                                tabStops: true
                                accessibleName: qsTr("Match")
                                choices: [{ id: "all", text: qsTr("All filters"), tip: qsTr("Games that meet every section below") },
                                          { id: "any", text: qsTr("Any filter"),
                                            tip: qsTr("Games that meet at least one section below") }]
                                current: root.matchAny ? "any" : "all"
                                onPicked: id => root.matchAny = id === "any"
                            }
                        }
                        Rule {
                            label: qsTr("Steam")
                            ChoiceChips {
                                Layout.fillWidth: true
                                multiple: true
                                triState: true
                                model: root.steamChoices
                                current: root.steam
                                excluded: root.excludedSteam
                                onPicked: id => root.toggle("steam", "excludedSteam", id)
                                onRightPicked: id => root.exclude("steam", "excludedSteam", id)
                            }
                        }
                    }
                    Group {
                        title: qsTr("Progress")

                        Rule {
                            label: qsTr("Status")
                            ChoiceChips {
                                Layout.fillWidth: true
                                multiple: true
                                model: Library.statuses
                                triState: true
                                current: root.statuses
                                excluded: root.excludedStatuses
                                onPicked: id => root.toggle("statuses", "excludedStatuses", id)
                                onRightPicked: id => root.exclude("statuses", "excludedStatuses", id)
                            }
                        }
                        Rule {
                            label: qsTr("Play time")
                            ChoiceChips {
                                Layout.fillWidth: true
                                multiple: true
                                model: root.playTimeModel
                                triState: true
                                current: root.playTimes
                                excluded: root.excludedPlayTimes
                                onPicked: id => root.toggle("playTimes", "excludedPlayTimes", id)
                                onRightPicked: id => root.exclude("playTimes", "excludedPlayTimes", id)
                            }
                        }
                        Rule {
                            label: qsTr("Last played")
                            ChoiceChips {
                                Layout.fillWidth: true
                                model: root.lastPlayedChoices
                                current: root.lastPlayed
                                onPicked: id => root.lastPlayed = id
                            }
                        }
                        Rule {
                            label: qsTr("Achievements")
                            tip: qsTr("Achievements are read from Steam; other games have none to earn.")
                            ChoiceChips {
                                Layout.fillWidth: true
                                multiple: true
                                model: Library.achievementChoices
                                triState: true
                                current: root.achievements
                                excluded: root.excludedAchievements
                                onPicked: id => root.toggle("achievements", "excludedAchievements", id)
                                onRightPicked: id => root.exclude("achievements", "excludedAchievements", id)
                            }
                        }
                    }
                    Group {
                        title: qsTr("Details")

                        Rule {
                            label: qsTr("Released")
                            tip: qsTr("Games with no year are left out while a year is set.")
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: Theme.layout.spacing

                                SettingsTextField {
                                    Layout.preferredWidth: Theme.collections.editYearWidth
                                    placeholderText: qsTr("From")
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    validator: RegularExpressionValidator { regularExpression: /[0-9]{0,4}/ }
                                    text: root.yearFrom > 0 ? String(root.yearFrom) : ""
                                    onTextEdited: root.yearFrom = text === "" ? 0 : parseInt(text)
                                }
                                Label {
                                    text: qsTr("to")
                                    color: Theme.gameEditor.hintColor
                                }
                                SettingsTextField {
                                    Layout.preferredWidth: Theme.collections.editYearWidth
                                    placeholderText: qsTr("To")
                                    inputMethodHints: Qt.ImhDigitsOnly
                                    validator: RegularExpressionValidator { regularExpression: /[0-9]{0,4}/ }
                                    text: root.yearTo > 0 ? String(root.yearTo) : ""
                                    onTextEdited: root.yearTo = text === "" ? 0 : parseInt(text)
                                }
                                Item { Layout.fillWidth: true }
                            }
                        }
                        Rule {
                            label: qsTr("Rating")
                            ChoiceChips {
                                Layout.fillWidth: true
                                model: root.ratingChoices
                                current: root.minRating
                                onPicked: id => root.minRating = id
                            }
                        }
                        Rule {
                            label: qsTr("Tags")
                            visible: Library.tags.length > 0 || root.chosenTags.length > 0

                            Flow {
                                visible: root.chosenTags.length > 0
                                Layout.fillWidth: true
                                spacing: Theme.layout.spacing

                                Repeater {
                                    model: root.chosenTags

                                    FilterChip {
                                        required property string modelData
                                        text: root.deletedTags.includes(modelData) ? qsTr("%1 · tag deleted").arg(modelData) : modelData
                                        excluded: root.excludedTags.includes(modelData)
                                        excludeMark: excluded
                                        tagColor: excluded ? "transparent" : root.tagColor(modelData)
                                        tabStop: true
                                        onClicked: root.removeTag(modelData)
                                        onRightClicked: root.excludeTag(modelData)
                                        onRemoved: root.removeTag(modelData)
                                    }
                                }
                            }
                            SettingsSearchField {
                                id: tagSearch
                                Layout.fillWidth: true
                                Layout.preferredHeight: Theme.filters.tagSearchHeight
                                placeholderText: qsTr("Search tags to add")
                                onTextChanged: root.tagHighlight = 0
                                Keys.onDownPressed: root.tagHighlight = Math.min(root.tagMatches.length - 1, root.tagHighlight + 3)
                                Keys.onUpPressed: root.tagHighlight = Math.max(0, root.tagHighlight - 3)
                                Keys.onReturnPressed: root.addTag(root.tagMatches[root.tagHighlight]?.name)
                                Keys.onEnterPressed: root.addTag(root.tagMatches[root.tagHighlight]?.name)
                                Keys.onEscapePressed: event => {
                                    event.accepted = text !== ""
                                    if (event.accepted)
                                        clear()
                                }
                            }
                            Label {
                                visible: tagSearch.text.trim() !== "" && root.tagMatches.length === 0
                                Layout.fillWidth: true
                                wrapMode: Text.WordWrap
                                text: qsTr("No other tag called \"%1\".").arg(tagSearch.text.trim())
                                color: Theme.gameEditor.hintColor
                            }
                            GridLayout {
                                visible: (tagSearch.activeFocus || tagSearch.text.trim() !== "") && root.tagMatches.length > 0
                                Layout.fillWidth: true
                                columns: 3
                                rowSpacing: Theme.filters.tagSpacing
                                columnSpacing: Theme.filters.tagSpacing

                                Repeater {
                                    model: parent.visible ? root.tagMatches : []

                                    AbstractButton {
                                        id: pick
                                        required property var modelData
                                        required property int index

                                        Layout.fillWidth: true
                                        Layout.preferredWidth: 1
                                        implicitHeight: Theme.tags.height
                                        focusPolicy: Qt.NoFocus
                                        hoverEnabled: true
                                        onClicked: root.addTag(modelData.name)
                                        ToolTip.visible: hovered && chip.truncated
                                        ToolTip.delay: Theme.tooltip.delay
                                        ToolTip.text: modelData.name
                                        HoverHandler { cursorShape: Qt.PointingHandCursor }
                                        MouseArea {
                                            anchors.fill: parent
                                            acceptedButtons: Qt.RightButton
                                            onClicked: root.addTag(pick.modelData.name, Library.FilterExcluded)
                                        }

                                        background: null
                                        contentItem: TagChip {
                                            id: chip
                                            name: pick.modelData.name
                                            spread: true
                                            plus: false
                                            detail: pick.modelData.games
                                            textColor: Qt.hsla(chip.tagColor.hslHue, chip.tagColor.hslSaturation, Theme.filters.tagTextLightness, 1)
                                            detailColor: Qt.alpha(textColor, Theme.filters.tagCountOpacity)
                                            colorIndex: pick.modelData.color
                                            outlined: true
                                            outlineWidth: Theme.filters.tagBorderWidth
                                            fillOpacity: pick.hovered || pick.index === root.tagHighlight ? Theme.filters.tagHoverOpacity : Theme.filters.tagOffOpacity
                                            lit: pick.hovered || pick.index === root.tagHighlight
                                            raised: pick.hovered
                                            raiseBy: Theme.filters.tagHoverLift
                                            offersExclude: pick.hovered
                                            onExcludeClicked: root.addTag(pick.modelData.name, Library.FilterExcluded)
                                        }
                                    }
                                }
                            }
                            RowLayout {
                                visible: root.tags.length >= 2
                                Layout.fillWidth: true
                                spacing: Theme.layout.spacing

                                Label {
                                    text: qsTr("Match")
                                    color: Theme.gameEditor.hintColor
                                }
                                ChoiceChips {
                                    model: [{ id: "any", name: qsTr("Any") }, { id: "all", name: qsTr("All") }]
                                    current: root.matchAllTags ? "all" : "any"
                                    onPicked: id => root.matchAllTags = id === "all"
                                }
                            }
                        }
                    }
                }
            }
        }

        ListPage {
            games: root.added
            drops: root.dropAdded
            extra: root.takeAdded
            otherExtra: root.takeRemoved
            empty: root.rulesOn ? qsTr("No games were added by hand.") : qsTr("No games.")
            hint: qsTr("Uncheck a game to take it out of the collection.")
            searchHint: qsTr("Tick a game to add it to the collection.")
            onToggled: (id, title) => root.pickAdded(id, title)
        }
        ListPage {
            games: root.removed
            drops: root.dropRemoved
            extra: root.takeRemoved
            otherExtra: root.takeAdded
            empty: qsTr("No games are left out.")
            hint: qsTr("Uncheck a game to let the rules include it again.")
            searchHint: qsTr("Tick a game to keep the rules from including it.")
            onToggled: (id, title) => root.pickRemoved(id, title)
        }
    }

    Rectangle {
        Layout.fillWidth: true
        Layout.preferredHeight: footer.implicitHeight + Theme.gameEditor.rowSpacing
        color: Theme.collections.editFooterBackground

        RowLayout {
            id: footer
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            spacing: Theme.layout.spacing

            Label {
                // Only the number keeps the heading color; the rest of the sentence is muted.
                readonly property string sentence: root.matches === 1 ? qsTr("1 game matches") : qsTr("%n game(s) match", "", root.matches)
                textFormat: Text.StyledText
                text: sentence.replace(/^(\d+)/, "<font color=\"" + Theme.gameEditor.headingColor + "\"><b>$1</b></font>")
                color: Theme.collections.editFooterText
                Accessible.name: sentence
            }
            Label {
                visible: root.rulesOn && root.hasRules
                text: "·"
                color: Theme.collections.editFooterText
            }
            AbstractButton {
                id: clearButton
                visible: root.rulesOn && root.hasRules
                text: qsTr("Clear rules")
                padding: 0
                hoverEnabled: true
                onClicked: root.clearRules()
                HoverHandler { cursorShape: Qt.PointingHandCursor }

                background: null
                contentItem: Label {
                    text: clearButton.text
                    color: clearButton.hovered ? Theme.gameEditor.headingColor : Theme.collections.editFooterText
                    Behavior on color { enabled: Motion.fades; MotionColor {} }
                }
            }
            Item { Layout.fillWidth: true }
            SettingsButton {
                text: qsTr("Cancel")
                onClicked: root.cancelled()
            }
            SettingsButton {
                primary: true
                text: root.creating ? qsTr("Create") : qsTr("Save")
                enabled: !root.creating || (root.renaming ? nameField.text.trim() : root.name) !== ""
                onClicked: root.submit()
            }
        }
    }
}
