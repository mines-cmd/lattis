# Finding games

Lattis opens on the game you had selected when you last closed it. If that game is gone or hidden by a filter, it opens on the first game in the list.

## Search

Start typing anywhere in the main window, or press Ctrl+F or /, to search. The search matches titles:

- ignoring case, accents and punctuation: `pokemon` finds "Pokémon Ultra Sun", `baldurs` finds "Baldur's Gate 3";
- with every word in any order: `zelda tears` finds "The Legend of Zelda: Tears of the Kingdom";
- while you're still typing a word: `zel` already finds it.

The search also finds games that aren't installed while **Installed only** is on: they follow the other matches under a **Not installed** header, dimmed, which a click collapses. Clearing the search hides them again; the filter itself never changes.

Press Enter to launch the first match. Escape leaves the search box and keeps the results; Escape again clears the search, as does the × at the end of the box while it has text.

## The rail

The rail picks the platform: **All games**, or one platform. With more platforms than fit, the platform buttons scroll with the mouse wheel while the logo, All games and the buttons at the bottom stay in place; choosing a platform with the keys scrolls it into view. Right-click a platform button for its menu: **Edit platform** opens it in Settings → Platforms, and **Hide from the rail** takes it out of the rail (the toast that follows has an Undo, and Ctrl+Z works while it shows). Its games stay in All games, and Settings → Platforms → Show in the rail brings it back. Right-click an empty part of the rail for a menu of every platform and of the buttons at the bottom (Add game, Play statistics, Settings): click one to show or hide it in the rail. The menu stays open, so you can change several at once. Their shortcuts work either way. Ctrl+1 is All games, Ctrl+2 the first platform, and so on; Ctrl+Tab moves to the next. To reorder the rail, press a platform button, hold still for a moment (400 ms; `drag_hold` in the theme's `[rail]` changes it, 0 turns the wait off) until it fades and grows, then drag it up or down; the other buttons move aside to show where it will land. Esc, or letting go outside the rail, cancels. A click or a quick swipe never moves one. Ctrl+2, Ctrl+3… follow the new order. The buttons at the bottom (Add game, Play statistics, Settings) reorder the same way, among themselves, and the rail's menu and the logo's menu list them in that order; the order is kept as `rail_button_order` in `[general]` of `settings.toml`.

Collections you pin to the rail sit under the platforms (see [Pinned collections](#pinned-collections)).

To get the room back, hide the rail: **Hide rail** in the logo's menu, under Fullscreen. The rail fades out, pinned collections included, only the logo stays, and the game list grows left into the space. The rail's shortcuts (Ctrl+1, Ctrl+2…, Ctrl+Tab, Ctrl+N, F9, Ctrl+,) keep working, and so does the platform you had picked. If you picked several in the filter panel while it was hidden, showing it goes back to All games, since the rail picks one at a time. The same entry, now **Show rail**, brings it back, and so does **Show rail** in Settings → General. It stays hidden, also after a restart, until you show it (`rail_hidden` in `[general]` of `settings.toml`). To bind a key to it, look for "Show or hide the rail" in Settings → Keyboard. With the rail hidden, the filter panel lists the platforms (see Filters below).

## Filters

The filter button beside the search box (Ctrl+Shift+F) opens the filter panel:

- **Installed only** (on at first): leaves out games that aren't installed, like a ROM whose file is missing or a Steam game that isn't installed. A Steam game that Steam is installing, or has queued to install, stays in the list. They're counted at the end of the list ("2 not installed · Show"), so they're never lost, and a search lists its matches among them (see [Search](#search)).
- **Favorites only** (Ctrl+Shift+D).
- **Hidden games**: shows hidden games too, dimmed.
- **Platforms**, only while the rail is hidden: **All**, then every platform that has games, each with its count. Click as many as you like to list the games of any of them; click a picked one to drop it, or All to drop them all. The panel scrolls when the window is too short.
- **Status**: Playing, Backlog, Finished, Completed, Dropped or No status; a game matching any of the ones you pick is shown.
- **Tags**: a game with any of the picked tags, or with all of them when "Match all selected tags" is on. The section starts open, with a **Search tags** field at the top that shows how many tags there are. Type to narrow them (case and accents don't matter, like the game search); tags you've picked stay shown even when they don't match. Escape clears the field, and a second Escape closes the panel. The heading shows how many tags are picked, so a tag filter stays visible while folded. Click the heading to open or fold it; Lattis remembers which.

**More filters** (at the bottom of the panel) widens it with a second column, and **Fewer** narrows it again; Lattis remembers which you left it on:

- **Release year**: drag the two handles (or use the arrow keys) over a chart of how many games each year has. Games with no year are left out while a range is set.
- **Rating**: a minimum in half stars, over a chart of the ratings. Unrated games are left out while it is set.
- **Play time**: Never, Under 2 h, 2–10 h, 10–50 h, 50–100 h or Over 100 h, each with its count; pick any.
- **Last played**: Any, This week, This month, This year, Over a year ago or Never; pick one.
- **Achievements**: Not started, In progress, Completed or None to earn, each with its count; pick any. Only Steam games have achievements, so every other game is in None to earn.

Hover a bar of a chart to see its count.

**All or any.** The **Match** toggle under Show decides how the sections below it combine, More filters included. **All filters** (the usual) lists games that meet every section you've picked something in. **Any filter** lists games that meet at least one of them: say, the status Playing or the tag RPG. Installed, Favorites, Hidden, the search, the platforms and everything you've excluded still narrow the list either way. The tags' own "Match all selected tags" is separate and covers the picked tags only. While Any filter is on, a **Match any** chip shows under the search box.

**Leaving games out.** In Status, Steam, Tags, Play time and Achievements, hover a choice and click the minus button that appears to exclude it: it gets a minus before its name and a color of its own, and games that have it are left out. Right-click does the same. One click on an included or excluded choice turns it off. With the keyboard, Space turns a choice on or off and the minus key excludes it.

Filters add up: a game is listed only when it passes every one.

Each filter you've turned on shows as a chip under the search box; an excluded one reads "Not …". Click × on a chip to turn it off, or **Clear filters** (Ctrl+Shift+Backspace) to turn them all off. The search and the sort stay as they are, and so does the platform, unless the rail is hidden: then each picked platform shows as a chip at the front, × drops that one, Clear filters returns to All, and the dot lights. A dot on the filter button means a filter is on, so a short list always tells you why.

## Collections

A collection is a named group of games: ones you pick by hand, ones that match saved filters, or both. The bookmarks button beside the filter button (Ctrl+Shift+C) opens a popup that lists them A to Z, each with its game count; click one to open it. The list then shows only its games, uninstalled ones too, with a bar above it giving the name and count and an × to leave. Search, sort, grouping and the other filters work inside it, and **Clear filters** goes back to the collection's full list. The × puts back the filters and platforms from before. One collection is open at a time, and Lattis reopens it after a restart.

- **New collection** (at the bottom left of the popup, under your collections, which scroll only when the window is too short for them) opens the same dialog as **Edit** (below), empty. Type a name, set it up and press **Create**.
- Right-click the selected game or games, then **Collections**: each collection has a check, on when every selected game is in it, a dash when some are. Click to add them all, or to take them all out. **New collection** there opens the dialog with the selection already in it. This works on one game too.
- Inside a collection, uncheck it under **Collections** in the game's menu to take the game out. The game stays in your library.
- **Save as collection** (above Clear filters, shown while filters are on; with the rail hidden, a picked platform counts) opens the dialog with its rules set to the filters you have now: the picked platforms, Installed, Favorites, status, tags (and match all), Steam ownership and the More filters (release year, rating, play time, last played, achievements), what you've excluded, and All or Any filter. It then keeps itself up to date: a game you tag or favorite later joins it. Opening it shows its games as a fixed list, and its rules never appear in the filter panel, so using the filters inside it only narrows what you see. A collection that uses Completed, In progress or the other achievements choices has Lattis read your Steam achievements at startup, so it may look empty for a moment. Renaming a tag updates the rules of the collections that use it, and Undo puts the old name back everywhere. If you delete a tag that is the only tag of a collection's rule, the collection holds no games from its rules (the ones you added by hand stay) and Edit collection marks the tag "tag deleted"; Undo brings the tag back, or remove the chip in Edit collection.
- Right-click a collection (or press the Menu key on it) for **Edit**, **Pin to rail** (or **Unpin from rail**), **Icon** and **Delete**. Delete removes only the collection, never its games; Undo brings it back, pin and all.
- **Icon** offers 20 icons to give the collection, which the popup shows beside its name and its pin shows too; one without a choice has the bookmarks icon.
- **Pin to rail** puts the collection's icon on the rail, under the platforms (see [Pinned collections](#pinned-collections)).
- **Edit** opens a dialog with the collection's name as its title (click it or the pencil to rename; Enter keeps the new name, Escape puts the old one back, and **Save** writes it) and an **Add games by rules** switch at the right (hover it for what it does). Under the header, **Sort** and **Group by** pick how the collection is ordered and grouped while it is open (Ascending or Descending for the sort). The collection's Group by applies in List and Grid view alike. **Keep current** leaves whatever the view uses (each view keeps its own grouping); the views go back to their own sort and grouping when you close the collection. With Add games by rules on, three tabs sit under the header:
  - **Rules** holds the filters in three groups. **Library**: Platform (a chip for each; pick any number, and a game on any of them matches), Installed and Favorites as chips, **Match** (All filters or Any filter, which works as in the filter panel on everything below it) and Steam (Owned, Family). **Progress**: Status, Play time, Last played (Any time, Week, Month, Year, Older, Never) and Achievements, each a row of chips; hover the info mark beside Achievements for what they mean. **Details**: Released (two year fields, "from" and "to"; hover the label for how games with no year are treated), Rating (Any, 0+, 0.5+ … 5; a step no game in your library is rated in is hidden unless the collection already uses it, and 0+ means any rated game) and Tags. Click a chip to turn it on, click again to turn it off; in Platform, Steam, Status, Play time, Achievements and Tags the minus button on hover (or a right-click) excludes it, as in the filter panel. Tab moves between rows, the arrow keys within a row, Space does what a click does and the minus key excludes.
  - **Added by hand (n)** and **Left out (n)** list the games you put in yourself and the ones you took out of the rules, each with a hint under it. Uncheck a game to drop that exception, or type in the search above the list to find any game in your library and tick it in (a game moves out of the other list when you do); while you search, **Select all** ticks every game found, and **Selected** shows only the ones you've checked, and Shift-click ticks a range; a game that isn't in your library shows as "Steam app N". The number is how many are still checked.
- **Tags** (on the Rules tab) shows the tags you chose as chips with a search field under them. Click a chip or its × (or Tab to it and press Space) to remove it; the minus button on hover, a right-click or the minus key excludes its tag. Type to list the tags that match, then click one or press Up/Down and Return to add it, or use its minus button (or right-click it) to add it excluded. With two or more included, **Match Any | All** decides whether a game needs one of them or every one. A tag you deleted later stays as a chip marked "tag deleted".
- With Add games by rules off, the collection has no rules, so the tabs give way to one **Games** list of the games you added by hand. Your rules are kept while the dialog is open, so switching Add games by rules back on shows them again.
- At the bottom, **N games match · Clear rules**: the first is how many games the collection would hold if you saved it now (rules and exceptions together); it updates a moment after each change, and **Clear rules** (shown while any rule is set) sets every rule back to "any" without saving, so Cancel still undoes it. **Save** applies everything as one Undo step.
- **Import from Steam** (at the bottom right of the popup, shown when Lattis finds Steam) brings in the collections you made in Steam. Pick the account if there are several, then tick the collections to import (**Select all** ticks or clears them, and the button says how many it will import); all are ticked to start with, except empty ones, which are dimmed and can't be ticked. Collections Steam fills by its own rules ("dynamic" ones) can't be copied, since Lattis can't run Steam's rules and Steam doesn't say which games they match; they are left out and counted. Steam's own Favorites and Hidden aren't offered either (Lattis has its own), and the collections Steam made from its old categories are offered like any other, under Steam's name. When it's done, a summary lists what was added, what was skipped, and the games that aren't in your library; they join their collection if you add them later. Importing again updates the collections from before to Steam's lists and adds new ones, and keeps any name you changed. Games you added to an imported collection in Lattis are removed by that, which the dialog says before it runs. If you already have a collection of the same name, Steam's arrives as "Name (Steam)". Lattis only reads Steam's file; nothing is changed in Steam, and Steam's favorites aren't copied into Lattis's Favorites.

Each change is one step with **Undo** in the message that follows. Collections are kept in `library/collections.toml`, so a backup of the library has them.

### Pinned collections

A collection you go back to often can have a button of its own on the rail. Right-click it in the collections popup and choose **Pin to rail**. The button carries the collection's icon, and hovering it shows the name. Click it to open the collection and click it again to close it; while the collection is open, its button is the selected one.

A pinned collection is a place to go, like a platform. While one is open and its pin is showing, clicking All games or a platform (or using their shortcuts) closes the collection and shows that instead, however you opened it. A collection with no pin showing stays open, and the platform only narrows it.

Pins sit under the last platform, after a short line, and scroll with the platforms. A new pin goes last. Drag pins up or down among themselves as you do platforms (see [The rail](#the-rail)); platforms keep their own order and shortcuts. Hiding the rail hides its pins too.

Right-click a pin for **Edit**, **Icon** and **Unpin**. Pinning, unpinning, changing the icon and moving a pin each show a message with **Undo**.

## Sorting and grouping

Also in the filter panel:

- **Sort** by title, last played, play time, rating, release year, date added, achievements, size or platform, either way; the direction button names the way each order goes ("Highest first", "Newest first", "Most complete first", "Largest first"). Ctrl+Shift+S goes to the next of title, last played and play time. Sorted by anything but title or platform, each row shows the value ("3 days ago", "12 h", "4.5", "2017", "4/50", the date added, the size). Turn off **Last played on rows** (or **Play time on rows**, **Rating on rows** and so on) under Show in the filter panel to hide it. A Steam game is dated the day it came into your library, family games included, and games added the same day keep Steam's order, when your account is in a Steam Family (Steam only tells family members); other games you added or a sync found are dated the day they appeared, and older ones the date their game file was created. Games with no value (never played, no rating, no year, no achievements) go last. Sorting by platform follows the rail's order, with games by title inside each.
- **Group by** platform (the default), status (Playing first), year (newest first), rating (5, 4 – 4.5, 3 – 3.5, Under 3, Unrated), last played (This week, This month, This year, Older, Never), collection (one group per collection, A to Z, with games in none last under No collection; a game in several collections is listed in each, and selecting it highlights every copy), or None, which gives one list across every platform. Grouped by platform, a list with several platforms picked has a header for each; with only one picked there are none. With None and "last played", your most recently played game is at the top whatever its platform. Grouped by the field the list is also sorted by, the sort's direction orders the groups too (oldest year first, say); games with no value stay last. Grid view has a Group by of its own, which starts at None: choosing one there groups the covers and leaves the list's grouping as it was, and the other way round.
- Achievements are read from Steam. Sorting by them reads every Steam game's progress once, so the order fills in a moment after you choose it; Steam games not read yet, and every other game, go last.

Click a group's header to collapse it (or press Left; Right expands; in Grid view, where Left and Right move between covers, press Ctrl+Left and Ctrl+Right). Searching or changing a filter opens every group, so nothing that matches is out of sight; you can collapse them again afterwards.

Lattis remembers the sort, the grouping and the filters, the platforms you had picked and which groups you had collapsed, and opens the way you left it.

## Grid view

Grid view shows your games as a wall of covers, for browsing a large library by sight. Switch to it with the view button in the toolbar (it shows the other view's icon), **Grid view** in the app menu, Ctrl+G, or the **Library view** choice in Settings → General and in the setup guide's Look step. The same switch takes you back to **List view**. With the Gallery, Play statistics or Library overview page open, the switch closes the page to show the view you chose. Your search, filters, selection and current game carry over both ways, and Lattis remembers the view you used last.

- **Covers:** every game in one wall, with no group headers until you pick a Group by in the filter panel; the sort order runs across all platforms. Grouped, each group starts on a new line under a header with its name and count, which a click collapses, so a group's last line may be short. Up and Down skip the headers and keep the column (landing on a shorter line's last cover), Left and Right go from cover to cover across groups, and Ctrl+Up and Ctrl+Down go to the previous and next group. A game without a cover shows its title on a colored tile. A star, an update arrow or a play mark in the corner shows a favorite, a game with an update waiting or a running game. Uninstalled and hidden games are dimmed. The cover under the pointer gets a wash, which can be a two-color gradient (`[grid] hover_overlay`, `hover_overlay_end`, `hover_gradient_direction`). `[grid] play_button` (`off`, `center` or `corner`; `corner` by default) adds a round Play button to it that launches the game at once, and `platform_icon` (`off`, `hover` or `always`; `hover` by default) shows the game's platform icon at the cover's top left. Hover a cover for its title, or turn on titles under the covers in `[general] grid_show_titles`.
- **Search and filters:** the same search box and buttons as the list. Active filters show as a badge on the filter button, not as chips, and an open collection's banner sits beside the buttons.
- **Size:** the slider at the bottom, Ctrl+scroll, or Ctrl+= and Ctrl+- make the covers bigger or smaller. The columns stretch to fill the width, and Lattis keeps the size.
- **Selecting:** click a cover to select it, Ctrl+click and Shift+click to select several (a bar with the count replaces the slider), double-click to launch, right-click for the game's menu. The arrow keys move between covers (Up and Down by a row), Page Up, Page Down, Home and End jump, Enter launches, and typing starts a search.
- **The side panel:** the current game's logo, **Launch**, **Properties** and **Actions** (the game's menu), its chips, and its panels (the info panel by default, and Friends, Achievements and tags if you add them). Hide or show it with the button left of the window controls, or Ctrl+B. While it is hidden, clicking a cover shows it again. Right-click the chips or a panel to choose what shows, or use Settings → Game page and pick **Grid view** at the top: the Grid view keeps its own lists. The panel's colors, cards and the blurred backdrop are in `[grid]` (see [Themes](themes.md)).
- **Details** under the panel (or Ctrl+Enter, or **Open game page** in a game's menu) shows the game's full page over the grid; **Back to games** or Escape returns to the same place in the grid.

## Selecting several games

- **Ctrl+click** adds a game to the selection or takes it out. **Shift+click** selects every game from the last one you clicked to this one (headers and collapsed groups are skipped); Ctrl+Shift+click adds that range. **Shift+Up** and **Shift+Down** grow or shrink the range from the keyboard, and **Ctrl+A** selects every listed game.
- A bar under the list says "4 selected", with an × that clears it. Esc clears the selection too (a second Esc clears the search). A plain click, or any change to the search, the filters or the picked platforms, also clears it, so you never act on games you can't see.
- The details show the game you clicked last. Right-click one of the selected games for a menu that acts on all of them (right-clicking another game acts on that game alone). The Menu key and Shift+F10 open it under the current row.

The selection's menu has:

- **Add to favorites** or **Remove from favorites**: Remove when every one is a favorite.
- **Tags**: each tag has a check that is on (all have it), off (none do) or half (some do). Click an off or half tag to add it to all of them, an on tag to remove it from all. The menu stays open, so you can set several tags in a row. **New tag** adds a tag and puts it on all of them.
- **Emulator**: when they're all ROM games on one platform, pins an emulator for all of them, or **Platform default** to clear the pin. With mixed platforms the entry is greyed out and says why.
- **Collections**: the same checks as in a single game's menu (see above).
- **Hide** or **Unhide**: Hide when any is visible, Unhide when all are hidden.

Each change is one step with **Undo** in the message that follows ("4 games hidden"). The menu leaves out what is about one game: Launch, Open in Steam, Open game folder, Open save folder, Play history, Properties and Uninstall.
