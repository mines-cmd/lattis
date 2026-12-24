# The library (`src/library/`)

The library code turns the files in the data dir into the game list the user sees, and turns the user's edits back into those files. It owns everything about games themselves: where they come from, how they're merged, which are installed, how the list is sorted and filtered, and how a game is added, edited, hidden or uninstalled. Launching lives in `src/launch/`, the Steam file formats in `src/steam/` and metadata lookups in `src/metadata/`; they all work through the library.

What the files hold is described for users in the guide's [data folder](../guide/data-folder.md) page, and every key in the `reference.toml` files the app writes. This page is about the code.

## Contents

- [Where games come from](#where-games-come-from)
- [From files to the list](#from-files-to-the-list)
- [Writing changes](#writing-changes)
- [Undo](#undo)
- [The game list](#the-game-list)
- [ROM folders](#rom-folders)
- [Emulators](#emulators)
- [Steam, Proton and Linux games](#steam-proton-and-linux-games)
- [Mod managers](#mod-managers)
- [Play history](#play-history)
- [Tags and art](#tags-and-art)
- [Collections](#collections)
- [Uninstalling](#uninstalling)
- [Format versions](#format-versions)
- [Files](#files)
- [QML reference](#qml-reference)

## Where games come from

A game is identified by an **id**, a lowercase ASCII slug like `switch-metroid-dread` or `steam-1145360`. The id names its game file (`library/games/<id>.toml`) and its art folder (`art/<id>/`), so it's restricted to `a-z`, `0-9` and `-`. That way it matches on case-insensitive FAT/exFAT drives and looks the same to every program. An id never changes once it's given, even when the game is renamed (`GameId`, in [core](core.md#ids)).

A game can be known from two kinds of file, and is usually known from both:

- **Source indexes** are written by the app as it discovers games. `library/roms/<platform>.toml` lists the ROMs a folder scan found, keyed by path. `library/steam.toml` lists the Steam games the import found, keyed by app ID. `library/heroic.toml` lists the games found in Heroic, keyed by game id. An index entry holds only what discovery knows: an id and a title (and for ROMs a Switch title ID and a size). A ROM index may also have `dlc`, the paths the user said are DLC. It may also have `ignored`, the paths of games the user removed from the library; the scan skips them (`LibraryContent::romIgnored`, `LibraryStore::ignoreRom` and `restoreRom`) and Settings → Library lists them, with the removed store games, as `Library.removedGames` (`Library.ignoredRoms` is the ROM part).
- **The removed store list** is `library/removed.toml`: a `[steam]` section of app ID = title and an `[epic]` section of Epic app name = title (`LibraryContent::removedStore`, `parseRemovedStore()`). It is what stops a sync bringing back a Steam or Epic game the user removed. `Library::removeGame(id, true)` on such a game calls `LibraryStore::removeStoreGame()`, which writes the list first, then takes the game's line out of `steam.toml` or `heroic.toml`, and then deletes its game file, history and art like any removed game; one Undo entry keeps all of those files. The installed-app import, `SteamWebMerge` and `HeroicMerge` skip a listed id (`Input::removed`), and the Steam play diff leaves it out so its history file doesn't bring it back. `restoreStoreGame(platform, storeId)` takes an id off the list and refreshes; the game returns with that sync. The list is read where the scan already reads the other library files, so startup does no more.
- **Game files** (`library/games/<id>.toml`) hold everything the user or a lookup decided: description, tags, favorite, play time, launch options, art choices. For an indexed game the file holds only these changes, and deleting it simply forgets them. A game added by hand with "+" (a ROM outside the ROM folders, a Windows program, a Linux program) has no index entry, so its file also says what the game is: its `rom` or `exe`, title and platform.

`buildLibrary()` merges the two by id, the file's values winning over the entry's. Either one alone is a game, except a file with neither a `title` nor a `platform`: it only adds to an entry (a sync's `added` stamp, a favorite), so once the entry is gone (a refunded game, a family member who left) it is skipped rather than shown as a game with no name. The result is a list of `Game`s: what the UI shows, with platform names, tag colors and art URLs resolved, and with what no file says filled in from the system (whether it's installed, its size, Steam's play time).

**Platforms** come from `library/platforms.toml`, in the order the rail shows them. A platform names its emulators in order of preference and its ROM folders. Its `id` is permanent once games use it; its `name` is free to change. Games on a platform that isn't defined there still show, under their platform id. The built-in platforms `steam`, `proton` and `linux` are added to the file when they're first needed (`LibraryStore::addBuiltInPlatforms()`), ahead of the emulators' platforms and in that order: each goes right after the last built-in that comes before it, or first when there is none, so a built-in the user moved keeps the later ones next to it.

**Offered defaults.** Every other default platform and default emulator reaches existing libraries through `offered`, a top-level list in `platforms.toml` of the ids Lattis has already offered: platform ids, and `<platform>/<emulator>` for each default emulator. `LibraryStore::addOfferedDefaults()` runs where `addBuiltInPlatforms()` does (not on a read-only store, not on a file that doesn't parse) and calls `OfferedDefaults::apply(text, defaults, bootstrap, &added)` (`offereddefaults.*`, pure: text in, `TomlPatch::Result` out, `added` the ids it added) inside one `patchAndLoad` of `platforms.toml`. Each default platform in neither the file nor `offered` is appended from `resources/platforms.toml` and moved after the nearest default before it that the file has, or first; the user's own order is kept. Each `<platform>/<emulator>` not in `offered`, whose platform is in the file and doesn't list the emulator yet, is appended to that platform's `emulators` (the end, so the user's default emulator doesn't change). Then `offered` becomes the old list plus every default just looked at, added or already there, so each is considered once and a platform the user removes isn't brought back. Nothing is written when nothing changes. A file without `offered` counts as having been offered `bootstrap()`, a frozen list of the defaults before the key existed; never extend it. `resources/platforms.toml` carries `offered` listing everything in it, so a fresh file starts complete.

**Adding a default platform or emulator later:** put the `[[platform]]` block (or the emulator id in an existing block's `emulators`) in `resources/platforms.toml`, add its ids to that file's `offered` list, and add the preset under `resources/emulators/` and in `CMakeLists.txt`. Existing users get it once on the next start. If it needs them, also add the id to `igdbPlatformIds` and the folder-name aliases in `romfoldermatch.cpp`, and the icon name to the file's header comment. Don't touch `bootstrap()`.

## From files to the list

```
 library/*.toml ─┐
 art/<id>/       ├─▶ scanLibrary() ──▶ LibrarySnapshot ──▶ buildLibrary() ──▶ Library (list model) ──▶ QML
 ROM folders     │   (worker thread)    │      ▲
 emulators       │                      ▼      │
 Steam           ┘                    LibraryCache (~/.cache)
```

Three classes carry the library at run time:

- **`LibrarySnapshot`** (`librarycache.h`) is everything parsed, at one point in time: the last good value of every library file with its modification time and size, the art found, the last ROM scan, the emulator installs, and what the Steam import read.
- **`LibraryStore`** (`librarystore.*`) owns the snapshot. It scans, writes, watches the files and keeps the cache.
- **`Library`** (`library.*`) is the QML singleton. It asks the store for the snapshot, builds the games from it, and presents them as a list model with grouping, sorting and filters, plus everything the settings pages show about the library.

### Startup

Startup must reach the first frame within 400 ms, so nothing is parsed before it. `Services` runs `Library::preload()` on a worker thread before the theme loads: it reads the binary snapshot from the cache (`readCache()`), builds the game list from it (`buildLibrary()`, the title sort included) and lists the hero copies. That work grows with the library (about 60 ms for 2000 games), and the theme and settings load meanwhile. The result goes to `Library`'s constructor, which hands the snapshot to `LibraryStore` and makes its rows from the built list. Without one (tests, tools), both constructors do the same work on the calling thread. The title sort uses the default `QLocale`, so `Services` sets the locale from `[general] system_locale` before starting the preload. Once the `Library` exists, another worker calls `QImageReader::supportedImageFormats()`: Qt Quick's first image load calls it, and it loads every image format plugin installed (about 40 ms with KDE's set; the AppImage keeps five), so the worker takes that off the QML load. Only after the first frame does `Library::startRefresh()` start the first scan.

The cache (`librarycache.*`) is disposable. It's keyed to the data dir, and anything unexpected (a missing or unreadable file, another format version, another Qt version, another data dir) means no cache, and the library is parsed from scratch. On a first start without a cache, `Library.loading` is true and the list stays empty until the first scan ends. Bump `LibraryCache::kFormatVersion` whenever what's stored, or how, changes. Every field of a struct that the cache holds is streamed, in the same order in its `operator<<` and `operator>>` (written next to each other); a field that is left out is lost on the next start, because a scan only re-reads files whose stamp changed. `librarycache_test` sets every field of the structs it checks to a non-default value and has a `static_assert` on their `sizeof`: a new field fails the build until it is streamed and set there. The header holds a SHA-256 of the body (the data dir and the snapshot). A file whose checksum fails, or whose body makes Qt throw (a damaged count), loads as "no cache" and is removed, so a damaged file never aborts a start and is never used.

Before anything reads the library, `LibraryVersion::prepare()` checks its format version (see [Format versions](#format-versions)).

### Scanning

`scanLibrary()` brings a snapshot up to date. It runs on a worker thread and touches no model, only files:

1. It lists every library file with its stamp and compares them with the snapshot's (`LibraryCache::diff()`). Only the new and changed files are parsed. A warm start with nothing changed parses nothing; `filesParsed()` lets the tests check that.
2. It lists the art folders, one directory listing per game rather than a stat per possible file name.
3. On a snapshot's first scan, when `platforms.toml` or `emulators.toml` changed, or when the user asks ("Scan now"), it looks for emulator installs and scans the ROM folders.
4. It runs the Steam import, which re-reads only the Steam files that changed, and the Steam sync.

A file that no longer parses (the user is halfway through editing it) keeps its last good value, with the error among its warnings, and is marked `ok = false`. The app never writes to a file in that state.

Warnings about a whole file that can't be opened or parsed light the app menu's red dot ([core](core.md#the-red-dot)), so the snapshot keeps them apart: `CachedFile::unreadable` for the library's files, and an `unreadable` subset of `warnings` in `SteamState` (Steam's text and binary VDF files, and a manifest that is none) and `HeroicListing` (Heroic's JSON files, and a settings.toml its `[heroic]` can't be read from). `LibrarySnapshot::unreadableWarnings()` gathers them, and all of it is in the cache.

The scan doesn't write library files itself. What needs writing (new ROM index entries, new Steam games, values the sync took from Steam) comes back in the `ScanResult`, and the store writes it on the main thread when the scan finishes. The one exception is Steam's art, which the scan copies into `art/<id>/` under a hidden name and then renames, so another scan never sees half a file.

### Watching

After the first scan the store watches the library and art folders and rescans when they change. Editors save either by writing in place or by replacing the file, and one save can arrive as several events, so the store waits for them to settle. Steam's files and `settings.toml` have their own watcher with a longer wait, because Steam writes several files at once.

### Outdated scans

The user can change something while a scan is running. Every change made on the main thread bumps the store's generation counter. When a scan finishes with an older generation, its result is out of date and is thrown away, and another scan runs. The one thing kept from an outdated result is the list of grid files it wrote into Steam, because the sync record has to know about those.

Edits made outside the store don't bump the counter, so a result also carries a second check. Before the store writes an index from a scan result (the ROM indexes, the Steam web index and the Heroic index, which a scan rewrites from its own copy), `writesAreStale()` compares each file's stamp on disk with the one the scan recorded in `result.snapshot.files`. If any differs (the user fixed a title while the scan waited for a name database, say), the result is out of date for the same reason and is handled the same way: thrown away, and another scan runs. Nothing is written from it, so the edit stays.

## Writing changes

Every write goes through `LibraryStore`, and every method that writes returns an error message to show, or an empty string when it worked. Writes follow the same pattern:

1. **Patch, don't rewrite.** Files are edited in place with `TomlPatch` (`src/core/tomlpatch.*`), which changes only the keys involved and keeps the user's comments and formatting byte for byte.
2. **Read it straight back.** The written file goes into the snapshot at once with its new stamp, so the UI shows the change immediately and the watcher's next scan sees the file as already up to date.
3. **Announce it.** `changedHere()` bumps the generation, emits `changed()` and schedules a cache save. `Library` rebuilds its rows on `changed()`.

Writing many games at once (a bulk metadata lookup, a tag rename) is wrapped in `beginBatch()` and `endBatch()`, so the list rebuilds once at the end instead of once per file.

Game file values are checked against `GameFields`, the table in `gamefile.cpp` that lists every valid key with its type, range and description. The validation, the writer and the user docs all follow that table. Clearing a value (an empty string, an empty list, `false`, or JS `null` from QML) removes its line rather than writing an empty value. A game file left empty for a game an index still has is deleted, since it only held changes and they're all undone. The logo's keys are `logo_scale`, `logo_position`, `logo_offset_x` and `logo_offset_y` (its size and place) and three for what darkens the art behind it: `logo_scrim` (`gradient`, `shadow` or `none`; unset follows the theme), `logo_scrim_side` (`auto`, `top`, `bottom`, `left`, `right`, `full`; unset follows the theme) and `logo_scrim_strength` (0 to 2, 1 unset). `logo_scrim` was a Bool before: a leftover `false` reads as `none` and `true` as unset. They go through `GameFile`, `Game`, the cache and `Library::gameAt()` (`logoScrim`, `logoScrimSide`, `logoScrimStrength`); the three are saved together in one `saveGame()` by Reset to theme.

Nothing is written when:

- the library is **read-only** (saved by a newer version of the app, or an upgrade failed), or
- the file has a syntax error, since the user is editing it,
- the file is a new one and something is already at its path. `writeNewGameFile()` (every way of adding a game) and `addModManager()` refuse when the path exists, and the id they pick counts the files on disk as taken (`takenIdsForNewGame()`, from `listLibraryFiles()`), not only the games the snapshot parsed: a file with a syntax error, or one the watcher hasn't scanned yet, still has its id. So a new "Foo" gets `linux-foo-2` beside a half-written `linux-foo.toml`, or
- a library Import is replacing the data dir. `hold(true)` stops scans and writes until the restore is done: it cancels the scan that is running and returns only when that scan has ended, so nothing it was copying (Steam and Heroic art) is written afterwards. A scan whose result was cut short is thrown away and run again after the hold.

**Scans and quit.** `ScanOptions::cancel` points at a flag in the store. `~LibraryStore` and `hold(true)` set it and wait; `scanLibrary()` checks it between its stages, `scanRomFolders()` between platforms and before each file it opens, the art copies before each game, and the name database download every 50 ms (`RomDbFetch::download` aborts its reply; `RomDbOptions::cancelled` carries the check). A scan that saw the flag sets `ScanResult::cancelled`, and `onScanFinished()` ignores its result. Quitting during a scan that waits for a server therefore takes milliseconds, not 20 s per database.

## Undo

`LibraryUndo` (`libraryundo.*`, owned by `Library`) keeps up to 10 recent changes, each undone on its own, in any order, with no Redo. A change records the files it is about to touch (`start()`, `keepCopy()`, `keepMove()`), then `commit()` keeps the record as the newest entry; an 11th pushes the oldest out. Only one recording is pending at a time. A record of files, not of operations, so each change type needs no code of its own to be undone: `restore()` puts the files back byte for byte and `LibraryStore::reloadFiles()` reads them again.

- **What each change keeps:**
  - an editor Save: the game file, and `art/<id>/` when the editor called `beginEditUndo(id)` first (its Save does, then applies the art and the link changes before `saveGame()`, which takes the entry; `discardEditUndo()` drops a started one). A `saveGame()` that refuses (a program that isn't one, a ROM it can't move, a failed write) rolls the entry back (`rollBackEdit()`: commit and restore), so the art and the links the editor had already written are put back and the editor, which still holds them, can Save again;
  - deleting a game: the game file, `art/<id>/` and, for a game only its file makes, its history file. The file is changed first; the art is moved into the undo folder only after that worked, so a delete that fails leaves the art where it is. `removeGame` refuses an empty, malformed or unknown id;
  - deleting a tag: `tags.toml` and the file of every game that had it, plus the tag filter (`m_afterUndo`, by token, also used by a tag rename);
  - moving a platform: `platforms.toml`.
- **No Undo** when nothing the entry kept differs from what's there after the change, or when a Save changes a ROM (it may merge another game into this one) or a Linux game's program (it is made executable); the entry is dropped only once such a change has gone through, not before it is checked. `undoOffered(0, text, "")` says so.
- **Where:** `<state dir>/undo/<n>/data/<path in the data dir>`, set with `Library::setUndoDir()`; an empty folder turns Undo off. There is one folder per kept entry (up to 10), plus the pending recording's. A folder goes when its entry is pushed out, restored or expired (each 60 s from its own commit, which outlasts the toast's 15 s so a hovered toast still works; a toast paused longer than that loses its Undo), at quit and, after the first frame, at startup (`startRefresh()`). A deleted game's art and history are really gone only then.
- **Conflicts.** `commit()` records what the change left at each path (nothing, or a hash; a folder's covers its names and contents). `restore()` writes nothing if any differs now, and says `<name> has changed since, so it was left as it is`, plus `Undo the newer change first.` when a newer kept entry has that path. `<name>` is the game's title (`setNamer()`), else the file's name. The entry stays, so it works once the newer one is undone.
- **A refused Save** goes back through `rollBack()`, which never becomes an entry and so pushes none out.
- **Putting files back.** One helper moves every kept file: a rename, and when that crosses file systems (the undo folder is under the state dir, the library may be on another drive) a copy and then the removal of the source. `keepMove`, `discard()` (a file that couldn't go back keeps its folder) and `restore()` use it. `restore()` copies the kept file next to the current one first, removes the current one and renames the copy into place, so a kept file that can't be read leaves both files. An item that failed stays kept (the token stays valid until it expires) and is named in the error.
- **Signals:** `undoOffered(token, text, failure)` after a change (`failure` is a short title where `text` is an error, as when Update names can't write, else empty), `undoDropped(token)` once that token undoes nothing (it was pushed out, used or cleared, or its time ran out). `Library.undo(token)` returns an error message (`Nothing to undo` for a dropped token) or `""`.
- **A lookup's saves** (`saveGames()`) send `undoOffered` once, for the last game written, and keep only that entry (`commit(replaces)`), so a lookup doesn't push out other Undos.
- **Hide** keeps the game file too ("<title> is hidden"). A bulk change keeps each game's file in one entry.

## The game list

`Library` is a `QAbstractListModel` whose rows are games and group headers. How the rows are built:

1. `m_games` holds every game, hidden ones too, in title order: case ignored, numbers by value ("Game 2" before "Game 10"), then by id (`titleBefore()`).
2. The filters pick the games to list. They combine, so a game is listed only when it passes every one:
   - the picked platforms (`platformFilter`, none meaning all of them): a game on any of them passes. The rail picks one at a time; the filter panel, which lists them while the rail is hidden, can pick several. `onlyPlatform` is the id when exactly one is picked,
   - the search: every word must appear in the title, in any order, ignoring case, accents and punctuation (`SearchText`, in [core](core.md#search-text)),
   - installed only (on by default). While there is a search, the games it leaves out that match are not counted in `notInstalledHidden` but listed last under a header of their own (group `\x1f not_installed`, "Not installed"), grouped or not,
   - favorites only,
   - tags (any, or all with "match all"),
   - statuses,
   - whether hidden games show.
3. The sort orders them: `title`, `last_played`, `play_time`, `rating`, `year`, `achievements` (unlocked / total from the shared achievement pass; a game with none to earn or not read yet has no value), `added` (the `added` date in the game's file, which hand-added games and games a sync first finds get; a game without one uses `GameFile::fileDate`, its file's birth time, set in `parseEntry()` and kept when a save replaces the file; a Steam game takes `rt_time_acquired` from the family shared-library answer over both, `SteamWebApp::acquired`, and `Game::addedTime` orders games of the same day by it), `size` (`sizeBytes`) or `platform` (the rail's order, `m_allPlatforms`). A stable sort over the title-ordered list keeps ties, and games without the value, in title order. Games without a value always go last. A sort by achievements starts the pass (as the achievements filter does) and recomputes the order when it ends.
4. Grouping puts a header row above each group: one per platform (with All or several platforms picked; with exactly one the list is flat), status, release year (newest first, group `none` = "No year" last), rating band (`5`, `4`, `3`, `under_3`, `unrated`) or last played (`week`, `month`, `year`, `older`, `never`: the narrowest of the Last played filter's periods, from `groupLastPlayed`), or none. A game is in exactly one group. The list and the Grid view each have their own grouping (`groupBy` below), and the rows follow the one of the view showing. When the sort is the same field as the grouping and runs the other way, the group order reverses, with "No year", Unrated and Never staying last.

A group can be collapsed. Collapsed groups are remembered per grouping, so the two views share them when both group the same way. They and the picked platforms (`platforms`; an older file's single `platform` is still read) are saved (a moment after a change, and on quit) in `view-<key>.json` in the state dir (`setViewStateFile()`, `saveViewState()`) and restored at the next start; the platforms are applied once the platforms are first listed, those that no longer exist are dropped, and several are restored only while the rail is hidden. While searching or filtering, every group shows expanded, so a match is never hidden.

The sort, the filters (`year_from`, `year_to`, `min_rating`, `play_times`, `last_played`, `achievements` among them, and `excluded_statuses`, `excluded_tags`, `excluded_play_times`, `excluded_achievements` for what is left out, and `match_any`), the list's grouping (`group_by`) and the grid's (`grid_group_by`, `none` by default, so a grid looks as it always did until it is grouped), `show_sort_value` and `more_open` are saved in `[list]` of `settings.toml` (`listsettings.*`), and only the keys that changed are written. The file is watched, so a hand edit applies at once. A tag filter naming a tag that doesn't exist (any more) is ignored, and so is an unknown status.

When the games are reloaded from disk but the rows stay the same (a description was edited), the rows update in place so nothing moves. When a few games came or went and nothing else moved (at most six, the rest of the rows in the same order), the rows are inserted or removed, so the list can animate them. When exactly one game moved (a rename, a new platform, a sort that now puts it elsewhere) and nothing else changed, it is one `rowsMoved`. Collapsing or expanding a group (`toggleGroup`, `collapseGroupAt`, `expandGroupNear`) is one `rowsRemoved` or `rowsInserted` for the group's games, however many there are, and a `dataChanged` for its header's `collapsed`. `groupChange` (`{start, rows}`: the first changed row, and the count, negative when removed) tells the view which rows a collapse or expand just removed or inserted so it can animate them; it is empty a moment later. Any other change resets the model and emits `reloaded()`, so the view keeps its scroll position rather than jumping to the top as it does for a new search.

### Grid lines

A grid can't lay `Library`'s rows out itself: a header has to span the grid's width, and the covers after it start a new line. `GridLines` (`gridlines.*`, a QML element) is a list model over `Library`, or any model with its role names, whose rows are the grid's lines: a header line for each header row, and cover lines holding up to `columns` games of one group. A group's last line can be short; a collapsed group is its header line alone. Lines are built from the source's rows only (`isHeader`, `group`, `count`, `collapsed`, `title`, `gameId`), so a game listed in several groups (grouping by collection) is a cover in each group's lines, each copy its own row. `GameGrid` lays the grid out as a `ListView` over it ([qml.md](qml.md)). Every line's height follows from the model (a header line is the header height plus the group gap unless it is the first; a cover line is the cover height), so `offsetOfLine` and `lineAtOffset` give exact positions from a prefix count of headers, and `linesChanged` says they moved. The view's own `contentHeight` is only an estimate from the lines made, so the grid's scroll bar sizes and places its handle from these offsets and a drag jumps to the line at the offset.

A cover delegate can't read `Library`'s roles by row, so a cover line hands its covers over in the `covers` role: one map per cover with its `row` and the fields a cover shows (`gameId`, `title`, `installed`, `hidden`, `updating`, `favorite`, `hue`, `coverUrl`, `platformIcon`, `sortValue`, `isNew`; those the source has).

The model never resets, so the view keeps its place and its delegates. A line is known by its group and its place in it (the third line of Zeta), not by the games on it. On any change of the source's rows, and when `columns` changes, the lines are built again and compared with the old ones in order: lines known on both sides stay (a `dataChanged` when what is on them changed) and the rest are removed or inserted, so a narrower grid inserts a line at the end of each group rather than moving every cover. A source `dataChanged` reaches only the lines holding those rows. After a source reset every line also gets a `dataChanged`, since anything on it may differ.

| Property, role or method | |
|---|---|
| `source`, `columns` | The model the lines are made of, and the covers on a full line (at least 1) |
| `isHeader`, `group`, `title`, `count`, `collapsed` | A header line's group id, name, game count and collapsed state. A cover line has its group's id, `count` is the covers on it, and `title` is empty |
| `firstRow`, `covers` | The source row of the line's first cover (a header's own row), and the covers' maps (empty on a header) |
| `place` | A cover line's place in its group (0 for the first line after the header), −1 for a header. With `group` it names the same line across a reflow, while the line's index shifts as earlier groups gain or lose lines |
| `lineOfRow(row)`, `columnOfRow(row)` | The line a source row is on, and its column there; −1 for a row with no line, and a header's column is −1 |
| `rowAt(line, column)` | The source row at that place, with the column clamped to the line's last cover, so moving down onto a short line lands on its last cover; −1 for a header line or a line that doesn't exist |

## ROM folders

The ROM scan (`romscan.*`) walks each platform's ROM folders, recursively. It skips hidden files and doesn't enter symlinked folders. It picks up files with one of the platform's emulators' extensions for that platform (`EmulatorDef::extensionsFor(platform id)`: its `platform_extensions` entry when it has one, else `extensions`), or matching one of their `files` (`eboot.bin` for PS4, `code/*.rpx` for Wii U; `Emulators::matchesFile`). A known file costs one stat. Files new to the index are also opened for the name inside them (see **Names from the file**).

**Titles** come from the file name (`RomName`), unless the file names itself. The extension, bracketed groups (`[0100152000022000]`, `(USA)`, `{…}`) and underscores go, as do trailing tags (`decrypted`, `encrypted`, `trimmed`, `MultiN`, language lists like `En,Fr,De` or `EN+FR`, and the bare words `USA`, `EUR`, `JPN`, `PAL`, `NTSC`, `CIA`, `3DS`), so `Mario Kart 8 Deluxe [0100152000022000][v0].nsp` becomes `Mario Kart 8 Deluxe`. A leading 4-digit release number below 4000 and its dash go on 3DS and DS only (`0699 - Professor Layton…`; `parse`, `cleanTitle` and `cleanName` take the platform id for this). A trailing article moves to the front (`Legend of Zelda, The - Tri Force Heroes` becomes `The Legend of Zelda: Tri Force Heroes`; also `, A` and `, An`), and the first ` - ` becomes `: `, so `Legend of Zelda - TriForce Heroes, The Multi5 Decrypted.3ds` becomes `The Legend of Zelda: TriForce Heroes`. Scene-style names with dots for spaces are handled too. A title in all capitals or all lowercase gets each word capitalized, keeping Roman numerals up to XXXIX in capitals; a mixed-case title is left as it is.

**Names from the file** (`rominfo.*`, `RomInfoReader`). `read(path, platform)` returns the `RomInfo` (`title`, `titleId`) a file says about itself, and `readFolder(folder, platform)` a PS3, PS4 or Wii U folder game's; both return empty fields when the file says nothing, can't be opened or doesn't parse, and log a debug line (`lattis.rominfo`). `reads(platform, extension)` and `readsPlatform(platform)` say which files and platforms have a parser. The formats:

| Platform | Files | Where the name is |
|---|---|---|
| 3DS | `.3ds`, `.cci` | NCSD, partition 0 (an NCCH), its ExeFS file `icon` (the SMDH) |
| 3DS | `.cxi`, or a `.3ds` that starts with an NCCH | the NCCH from offset 0, as above (some dumps named `.3ds` are the game partition alone) |
| 3DS | `.cia` | the meta section's SMDH (offset 0x400), unencrypted even in an encrypted CIA |
| 3DS | `.3dsx` | the extended header's SMDH |
| DS | `.nds`, `.dsi`, `.srl` | the banner at the offset in the header at 0x68 |
| PSP | `.iso` | ISO 9660 → `PSP_GAME/PARAM.SFO`, `TITLE` |
| PSP | `.pbp` | the first section, `PARAM.SFO` |
| PS3, PS4 | folder | `PS3_GAME/PARAM.SFO` or `PARAM.SFO`; `sce_sys/param.sfo` or `sce_sys/param.json` |
| Wii U | folder | `meta/meta.xml`: `longname_en` (else `shortname_en`) and `title_id` |
| PS1, PS2 | `.iso`, `.bin` | ISO 9660 (plain, or raw sectors of 2352 bytes with a 16 or 24 byte header) → `SYSTEM.CNF`, `BOOT`/`BOOT2`: the serial (`SLUS-20312`); no name |
| GameCube, Wii | `.iso`, `.gcm`, `.rvz`, `.wia`, `.wbfs` | the disc header (at 0, after the RVZ/WIA header, or in the WBFS's first disc sector): game ID and the internal name at 0x20 |
| Switch | `.nsp` | the PFS0 file list: a `.tik` file's name starts with the title ID (a base game's ticket wins over the others); no name |
| GBA, Nintendo 64 | `.gba`, `.z64`, `.v64`, `.n64` | no name: the CRC32 of the whole file (a Nintendo 64 ROM as its big-endian `.z64` form, whatever the dump's byte order) |
| NES | `.nes`, `.fds` | no name: the CRC32 without a 16-byte header (`NES\x1a` on `.nes`, `FDS\x1a` on `.fds`), and with it as `crc32WithHeader` when there was one |
| SNES | `.sfc`, `.smc` | no name: the CRC32 without a 512-byte copier header (when the size is 512 over a multiple of 1024), with it as `crc32WithHeader` when there was one |
| Genesis, Game Boy, Game Boy Color, Master System, Game Gear | `.md`, `.gen`, `.bin`; `.gb`; `.gbc`; `.sms`; `.gg` | no name: the CRC32 of the whole file (up to 32 MB) |
| the cartridge platforms above | `.zip` | no name: the CRC32 the zip's central directory stores for its only file, read without unpacking (empty for a zip of several files, a zip64 or a damaged one). It covers the file as zipped, so a copier header stays in it and the lookup can't skip it |
| Arcade | `.zip`, `.7z` | no name: the file's base name (`sf2`), the machine name |

The SMDH has a title per language: English (long, then short), else the first language with one. A line break in a title is sometimes a subtitle (`The Legend of Zelda` / `Tri Force Heroes`) and sometimes only wrapping (`Professor Layton` / `and the Azran Legacy`): lines join with a space when either already has a colon, the next starts lowercase or the first ends in a linking word (`vs`, `and`, `of`, `the`…), and with `: ` otherwise. A DS banner is title, subtitle and publisher: the first two are joined, the publisher dropped. An encrypted 3DS dump has no readable ExeFS, so it gives no title (its program ID still comes back as `titleId`). What a file can't name itself goes to the **name databases** (below) by what it does carry: `RomInfo` also holds a `serial` (a 3DS or DS game code, a PlayStation serial, a GameCube/Wii game ID), a `crc32` (cartridges; `crc32WithHeader` when `crc32` skipped a header, tried second), a `fallbackTitle` (a GameCube/Wii disc's internal name, used only when no database name is found) and `fromDatabase`. Wii U images (`.wua`, a ZArchive; `.wud`, `.wux`), `.xci`, compressed images (`.chd`, `.cso`, `.gcz`, `.ciso`) 7z archives and Dreamcast discs are not read (no parser, or a dependency not worth it) and use the file name.

Limits: a file is opened only when it is new to the index (a rescan reads nothing), only headers are read (a few small reads at fixed offsets, 1 MB per file in total, SFO and SMDH sized by the format; the exception is the checksum of a cartridge ROM, which reads the whole file in 64 KB chunks: a GBA ROM up to 32 MB, a Nintendo 64 ROM up to 64 MB, and any other cartridge platform (NES, SNES, Genesis, Game Boy, Master System, Game Gear) up to 32 MB, twice when a header was skipped), every offset and length is checked against the file's size, and nothing is allocated from a length in the file beyond those caps. The scan reads on its own thread; the game picker (`inspectRomPick`) doesn't read, and names a picked file from its file name (except a Wii U folder game, whose `meta.xml` it reads).

The scan passes what the files said to `updateRomIndex()` (`fromFiles`, keyed by path), so it stays pure. A new entry gets the file's title through `fixCase`, `title_source = "file"` (`"database"` when a name database gave it) and, when the file name had none, the file's title ID; otherwise `title_source = "filename"`. `RomEntry::titleSource` is stored in the index (`title_source`) and the cache. Renames are still matched with the file names' titles, never the file's. The scan logs `<platform>: named N new games from their files` and `… from a name database` when it named any.

**Name databases** (`romdb.*`, `romdbfetch.*`, `tools/romdb.py`). A file with no name of its own is looked up in a list by the key it carries: the Switch base-game title ID (from the file name, else the `.tik` inside), the 3DS/DS game code, the GameCube/Wii game ID, the PS1/PS2 serial, the CRC32 of a cartridge ROM (GBA, Nintendo 64, NES, SNES, Genesis, Game Boy, Game Boy Color, Master System, Game Gear), an arcade zip's base name. `RomDb::name(platform, fileTitleId, &info)` fills `info.title` and `fromDatabase` (the database name goes through `RomName::cleanName`, so `Legend of Zelda, The - Ocarina of Time (USA)` becomes `The Legend of Zelda: Ocarina of Time`), or falls back to the disc's own name. Updates and DLC are never looked up. A database is a file per platform in `<cache dir>/romdb/<file>.tsv` (`RomDb::fileOf`: `switch`, `3ds`, `nds`, `wii` for both GameCube and Wii, `ps1`, `ps2`, `gba`, `n64`, `nes`, `snes`, `genesis`, `gb`, `gbc`, `sms`, `gamegear`, `arcade`; none for Dreamcast, which uses the file name): a `#` comment line with the sources and date, then `<key><TAB><name>` lines. It is loaded the first time a key for its platform comes up, once per scan. If the file isn't there and `RomDbOptions::download` is set, it is fetched first (once per scan, a failure is not retried) with `RomDbFetch::download`, which blocks its caller up to 20 s (less when the scan is cancelled): the scan's thread, never the main one. It asks through [`Http`](core.md#network-requests) and stops a reply once the body passes 16 MB (the largest real database is 2 MB) and keeps nothing. A reply that is a database is written with [`writeAtomically`](core.md#writing-a-file), so two downloads of one file (a scan's and Update names') each put a whole one in place, and a failed write leaves what was there; it also removes a `<file>.tsv.partial` that an earlier version left, which nothing reads. The debug log says why nothing was kept (`lattis.http` for the limit, `lattis.romdb.fetch` for a failed download or write); no failure reaches Problems. Without the file or a download the scan falls back to the file name, and nothing else changes.

The libretro NES list holds each game twice, as `.nes` (with the 16-byte iNES header, whose CRC a zip's stored one matches) and as `.unh` (without), so `nes.tsv` has both and a dump hits either way: the lookup tries the headerless CRC, then the whole file's. A zipped NES dump hits only when its header is the one No-Intro hashed; a zip of a SNES dump with a copier header, which the lists leave out, misses and gets the file name. The Famicom Disk System's `.fds` entries come from its own list (the `.qd` ones aren't kept).

`arcade.tsv` is MAME's `-listxml` reduced to `<machine name><TAB><description>` for machines with a ROM or disk (the only ones with a zip). A BIOS, device or non-runnable machine (`isbios`, `isdevice`, `runnable="no"`) has the name `-`, which is never a name: `RomDb::isNotAGame(platform, path)` is true for those, and the scan leaves such a zip out of the platform's files (it logs `left out N files that are not games`) instead of making it a game. A zip MAME doesn't list is a game named by its file name. Without the file the BIOS zips can't be told apart and show up as games. `RomDbFetch::setEnabled(true)` (in `Services`) is what allows downloads at all, so tests and tools never reach the network; the scan also needs `[metadata] look_up_new_games` on (the same consent as the IGDB lookup), and the Update names button counts as the user's own request. `LATTIS_ROMDB_URL` names another folder URL (`file://` works) and `LATTIS_METADATA_FIXTURES` without it blocks the download.

`tools/romdb.py <out dir> [platform …]` makes the files from the upstream lists: Switch from [blawar/titledb](https://github.com/blawar/titledb) (MIT; base games only), 3DS, DS and Wii/GameCube from [GameTDB](https://www.gametdb.com)'s text lists, PS1 and PS2 serials from libretro-database's Redump DATs, the cartridge CRCs from its No-Intro DATs (CC BY-SA 4.0; the Nintendo 64 list keeps only the `.z64` entries, the form the app hashes; the NES one the `.nes` and `.unh` entries plus the Famicom Disk System's `.fds`; the SNES one only `.sfc`), and arcade names from MAME's `-listxml` (the `mameXXXXlx.zip` release asset; the version is `MAME_LISTXML` in the script). The generator keeps names as the sources write them and has its own tests (`tools/romdb.py --test`, in ctest). The files are published where `RomDbFetch::kDefaultUrl` points (`data/romdb/` on the public repo's `main`); regenerating is running `tools/romdb.py data/romdb` and committing the output. Credits are in the README.

**Update names** (`Library::updateRomNames(platform)`, the button above a platform's ROM folders, shown for platforms where `readsNames()`) renames games added before. `romNameJobs()` picks the index entries to read: every one with no `title` in its game file (the user's own), a file that was found, and a readable format; `readRomNames()` reads them on a worker thread (`updatingNames` is true meanwhile); `applyRomNames()` sets each readable entry's title, `title_source = "file"` and a missing title ID. If any title changed, the index is kept for Undo (`library/roms/<platform>.toml`, one entry) and rewritten through `LibraryStore::setRomEntries()`, and `undoOffered` carries "N games renamed from their files"; otherwise the toast says "No names changed" (entries whose title was already right are still marked `file`). Titles already from a file or a database are read again, so a better reader in a new version renames them too; a second press reads the same files and changes nothing. It doesn't re-clean file-name titles of games it can't read.

**Switch title IDs** tell games from updates and DLC: one ending in `000` whose fourth character from the end is even is a base game (`RomInfoReader::isSwitchBaseId`), `800` its update, anything else DLC. The ID in the file name counts first, then a ticket's (`RomName::applyFileId`). Updates and DLC are counted and skipped, not added as games, and Add game refuses them.

**Files the user is asked about.** With no ID in either place, a Switch file whose name has the word `DLC` could be the DLC or the game (`Game + DLC`), so it is `RomName::Kind::Unsure`. A rename of a listed game is still matched; otherwise the scan puts the entry, without an id, in `LibrarySnapshot::romUnsure` (not cached) and not in the index. `Library::unsureRoms` lists them as `[{id: "<platform>/<path>", fileName, platformName, dlc}]`, `dlc` being the suggested answer (`RomName::looksLikeDlc`: `DLC` is the last word and there is no `+`), and `Library::answerUnsureRoms(asked, dlc)` adds the files not in `dlc` as games and writes the others to the index's `dlc = [...]` list, which the scan leaves out without reading.

**Folder games** (PS3, PS4, Wii U) are a whole folder rather than a file. They're titled after their folder, and their size is the folder's, added up once because it can be thousands of files. shadPS4 keeps a game's update in a `<game>-UPDATE` or `<game>-patch` folder next to it; those are skipped, and entries older scans made for them are dropped. A Wii U game is the folder above `code` (`Emulators::gameFolder`), at any depth. Its update and DLC folders have the same layout, so they're skipped by the title ID's high half (`0005000E`, `0005000C`). Of several programs in `code`, only the one `cos.xml`'s `argstr` names is listed, else the first by name.

**Renames** are recognized, so a renamed ROM keeps its id, play time and edits. When an index entry's file is gone and a new file appears, the new file takes over the entry when they have the same title ID. Without a title ID, they must have the same cleaned title (only tags changed, as in `Zelda (USA).z64` → `Zelda (USA) [!].z64`) or the same size and extension, and no other new file or gone entry may match as well. The scan never guesses. That's why an entry keeps its size while its file is gone.

New files get an id from their title (`GameId::forTitle()`: `<platform>-<slug>`, with `-2`, `-3`… when taken). Ids are handed out in path order, so they're stable.

A ROM picked with "+" goes through the same name handling (`inspectRomPick()`). If it's inside one of its platform's ROM folders it gets an index entry, as the scan would give it; anywhere else it gets a game file with a `rom` key, written with `~` inside the home folder.

The setup guide's "Find from one folder" matches the subfolders of one folder to platforms by name. It uses a built-in table of the names people give ROM folders (`switch`, `3ds`, `ps2`…; `romfoldermatch.*`) and the platform's own id and name, ignoring case and punctuation.

## Emulators

An emulator is defined by a preset built into the app (`resources/emulators/<id>.toml`), by the user's `library/emulators.toml`, or both (`emulators.*`). The merge lists the presets first, then the user's own. A user block with a preset's id changes only the keys it sets. Any other user block needs a `name`, a `command`, and `extensions` or `files` (an empty `extensions = []` counts: the app writes one for a blank emulator it has just added), or it's skipped with a warning; a block that's only a mistyped preset id is caught this way. It needs no install key: until it has one it's just not found. `platform_extensions` is a table of string lists keyed by platform id (`Type::PlatformList`) for an emulator that runs several platforms: each platform scans, and picks the emulator for a file by, only its own list. A user block merges it per platform id into the preset's table, and an id that isn't in the emulator's `platforms` warns and is kept. `EmulatorDef::extensions` stays the union of every list (`build()` adds a platform's extensions that `extensions` lacks), for code that doesn't know the platform, like the file picker's filters. Settings doesn't edit the table, but a copy of a built-in emulator keeps it. Valid keys are listed in `EmulatorFields`, which also generates `library/emulators.reference.toml` for users. `release`, `release_asset`, `release_inside`, `release_prereleases` and `release_unofficial` say where the app downloads an emulator's AppImage from ([install](install.md)); the library only reads and validates them.

Editing an emulator from Settings writes only what differs from the preset: setting a key back to the preset's value removes it, and a block left with just its id goes away. A preset's `path` and `args` can be edited there; a user emulator's `name`, `platforms`, `flatpak`, `path`, `extensions`, `command` and `args`. The other keys stay file-only. `extensions` is normalized on the way in (split on spaces and commas, leading dots dropped, lowercased, no duplicates), and a `command` must hold `{exe}`.

**Adding and removing** (`LibraryStore::addEmulator`, `removeEmulator`). A new emulator's id is `GameId::slug(name)`, checked against the presets and against `emulators.toml` itself rather than the snapshot. A blank one gets `command = ["{exe}", "{args}", "{rom}"]` and `extensions = []`. One started from a preset copies the preset's keys except `name`, the install keys (`flatpak`, `executables`, `appimage`, `release`, `release_asset`, `release_inside`, `release_unofficial`, `path`: the copy would find, or install, the original) and `saves` and `keys` (the original's folders, which a fork renames). The new id is then appended last to the `emulators` list of each platform it runs that's written in `platforms.toml`, so it's used only where nothing earlier is installed. Removing works on user emulators only: the id leaves every platform's list first, so no platform names a missing emulator, then its block goes. Games pinned to it keep their `emulator` value and fall back to their platform's list, so adding it back restores the pin.

**Detection** (`Emulators::detect()`) looks, in order, for:

1. the user's `path`,
2. the Flatpak,
3. an executable on `PATH`,
4. an AppImage in `~/Applications` (AppImageLauncher) or Gear Lever's folder, matching the name case-insensitively and taking the newest version.

A program with the emulator's `portable` file or folder next to it keeps its data there, which changes where its saves and keys are (`installPaths()`, used by backups). Detection only looks at the file system, and installs aren't cached: they change outside the app and are cheap to find.

A **Flatpak** emulator can only read the folders its permissions allow. `flatpakFilesystems()` reads the app's permissions and applies the system and user overrides. `flatpakCanRead()` then checks each ROM folder against them, so the Platforms page can warn about a folder the emulator won't see and show the command that grants it.

Launching picks the game's pinned emulator if it's installed, else the first installed one in the platform's list (`Emulators::choose()`).

## Screenshots of ROM games

`EmulatorScreenshots` (`emulatorscreenshots.*`) finds the screenshots an emulator took of a game. An emulator's `screenshots` patterns (per install type: `{serial}`, `{title}` and `{rom}` stand for the game's ID, title and ROM name; `{romdir}` for the ROM's folder) or its `screenshot_folders` say where to look. `readInfo(game)` opens the ROM for its serial and title, and `list(emulator, install, game, info, sessions, home)` returns the files that match: by the ID in the name or folder, by the title (ignoring punctuation, the ROM's own title first, then the library's), or, when no token names the game (Cemu), by the play sessions the file's time falls in.

`listAll(emulator, install, games, infos, sessions, home)` is the same for all of one emulator's games in a single pass: the folders are listed once however many games look in them (`DirCache`), and each file goes to the first game it matches. `infos` and `sessions` are keyed by game ID; `usesSessions()` tells whether any pattern needs the sessions, so the play history is read only for such emulators. `readInfoCached(game)` is `readInfo` kept for the session by the ROM's path and modified time (a mutex guards it; the Gallery's worker calls it), so listing again doesn't open every ROM. Times come from the file name (several stamp layouts) or the modified time.

## Media folders

A game can list folders in `media_folders` (`~` for the home folder; a ROM game's are added to its emulator's screenshots, and a file the emulator already lists is shown once). `MediaFolders::list(folders, home)` walks each folder and all its subfolders and returns a `Listing`: `files` (path, modified time, whether it is a video), newest first, and `limited`. Pictures are `png`, `jpg`, `jpeg`, `webp`, `bmp`; videos `mp4`, `mkv`, `webm`, `mov`. Whatever the file is called counts: the user chose the folder for this game, so nothing is matched. Hidden files and folders are skipped, and symlinked folders are not followed, which keeps a link back up the tree from looping. A file reached twice (overlapping folders) is listed once, by canonical path; a folder that doesn't exist is skipped. At `kLimit` (2000) files the newest are kept (the whole tree is still walked to know which) and `limited` is true.

`Library::media()` and `allMedia()` call it on their worker threads, never at startup, and there is no watcher. Items that Steam's own lists already hold (a folder pointing into Steam's screenshots, including the `thumbnails/` folder beside them and clip thumbnails) are dropped, then everything is merged newest first. A picture becomes a `screenshot` item with its full path as `id` (the viewer finds an item by `id` and `gameId`, so ids must be unique) and as `thumbnail` and `image`; a video becomes a `video` item with `file` (a file URL the viewer plays as it is, with no ffmpeg step), `thumbnail` and `length`, both "" until known.

`VideoThumbnails` (`videothumbnails.*`) gives video items their thumbnail. `Cache` keeps `<cache>/videothumbs/<key>.<durationMs>.jpg` (the key is a SHA-1 of path, size and modified time, so a changed file is made again) and a `<key>.failed` marker so a file that can't be decoded isn't tried on every open. `VideoThumbnailMaker` makes the missing ones one at a time on the main thread with a `QMediaPlayer` and a `QVideoSink` (Qt Multimedia is now linked into the app for this): a frame about 1 s in, 480 px wide, with a 6 s timeout. `Library` queues them from `media()` and `allMedia()` and announces each with `videoThumbnailReady`; the tile patches itself, so the list isn't rebuilt. Until then (or if it fails) the tile shows a film icon.

Screenshots get a thumbnail the same way, without a player: `screenshotItem()` points `thumbnail` at `<cache>/shotthumbs/<key>.jpg` (the same key) when it exists and at the full file otherwise, and after `allMedia()` has delivered everything, its worker thread writes the missing ones, newest first, 640 px wide (scaled while decoding), through a `.partial` file. So the first Gallery opening still decodes full-size files; later ones read the small copies. Nothing prunes the folder yet.

## Steam, Proton and Linux games

These three kinds of game share a lot of the library's code. Their file formats and the sync are covered in [steam.md](steam.md); here is how the library uses them.

- **Steam games** come from the Steam import during each scan. New ones are added to `steam.toml` (with ids like `steam-<appid>`), and Steam's art is copied into `art/<id>/` unless the game file's `skip_steam_art` lists that kind. A Steam game is installed only when Steam says so. Its play time and last played are Steam's and read-only. A game with an update has `update` (`GameUpdate`, in `gameupdate.h`; Epic games get `Waiting` from Heroic's files, see [heroic.md](heroic.md)), `updateBytes` and `updatePercent` (`-1` unknown), set from its manifest; for a game whose update has started, `Library` overlays what `SteamDownloads` finds (running or paused, the percentage), see [steam.md](steam.md#updates). The selected game's map has `steamUpdate` (the key keeps its name for QML; `"none"`, `"waiting"`, `"downloading"`, `"paused"`, `"queued"`), `steamUpdateText` (the chip's value: "Waiting · 1.2 GB", "Downloading · 45%", "Paused · 45%") and `steamUpdatePercent`; `launchTip` says what the Launch button does in each state. The list model has an `updating` role.
- **The whole Steam library** (owned games that are not installed, and a Steam Family's) is merged into `steam.toml` by the scan, from the Web API's cache (see [steam.md](steam.md#the-whole-library)); see [below](#the-whole-steam-library).
- **Epic games** come from Heroic's files during each scan; see [below](#games-from-heroic).
- **Proton games** are Windows programs run through a non-Steam shortcut in Steam. Each has a game file with its `exe`, `install_dir` and `shortcut` app ID; `protonPrefix(gameId)` is its [prefix folder](#prefix-folders), Steam's or the one [chosen for it](#a-chosen-prefix-folder), or empty while it doesn't exist (the other overload does the same for a mod manager's own). "+" with an `.exe` creates one and queues its shortcut to be added to Steam. "Add existing shortcuts" brings in Steam's own shortcuts as Proton games. Play time comes from Steam's shortcut.
- **Linux games** are native programs (an ELF, an AppImage or a script) the launcher runs directly. Each has a game file with its `exe`, and its play time is recorded like a ROM game's. Whether a file is a Linux program is decided by its content, not its name (`linuxProgramKind()`): an ELF for this computer's processor, an AppImage (marked in its ELF header), or a script starting with `#!`. A PS3 ELF, say, is not one. A program picked that isn't executable yet is made executable.
- **Flatpak games** are Linux games whose game file has `flatpak = "<app id>"` in place of `exe`. `parseGameFile()` clears `exe`, `start_dir` and `install_dir` beside it, and `flatpak` on another platform, each with a warning, so nothing downstream sees them; an id that fails `Flatpak::validAppId()` is kept (the game is still a Flatpak one), warned about, never installed and never launched. `findProgramFiles()` sets `ProgramFiles::flatpakFound` when a Flatpak folder (user or system) has `app/<id>/current`, and `Game::installed` is that alone: `installed = false` doesn't count, `uninstalled` stays false, and the row's `gameNotFound` is false, so Launch reads **Not installed** with no Locate. While a game has `flatpak`, the store watches Flatpak's folders, so it comes back by itself. The list row and the game's map have `flatpak` (empty for other games). One game per app: `LibraryStore::addFlatpakGame()` returns the game `gameWithFlatpak()` finds (by its `flatpak` key, or an `exe` that is the app's exported launcher) instead of writing another.

**Installed apps.** `InstalledApps::list()` is what "+" offers: the Flatpaks and AppImages on the computer, sorted by title, read each time it is asked (never at startup) from the `InstallLocations`' folders (`flatpakDirs`, `menuDirs`, `iconDirs`, `applicationsDirs`, `pathDirs`).

- A Flatpak is an installed app with `exports/share/applications/<app id>.desktop`; the user's installation wins over the system's. Extra entries an app exports (`org.videolan.VLC-opencda`) and entries with `NoDisplay` or `Hidden` are left out.
- An AppImage comes from a menu entry whose `Exec` runs a file that is one by its content (`linuxProgramKind()`), which gives its name, icon and categories, or from a file in `applicationsDirs`, titled by `appImageTitle()`. Both are merged by the file behind them. No AppImage is ever run, `--appimage-extract` included.
- `game` is `Categories` holding `Game` and not `Emulator`, or an AppImage with no menu entry; an AppImage an emulator definition claims is never one.
- Lattis itself is left out.

`exportedLauncherId()` tells a Flatpak's exported launcher script (in `exports/bin`, or the file it links to), so `inspectRom()` makes the same Flatpak game of it as picking the app does.

<a id="linux-games-update-source"></a>**Update source of an AppImage game.** Three game-file keys give where the AppImage's releases are, in the emulators' formats: `update_source` (`github:<owner>/<repo>` or `gitlab:<host>/<group>/<project>`, checked with `ReleaseSources::parse()`), `update_asset` (a file name pattern, no `/`; a trailing `.zsync` is dropped on reading and writing) and `update_prereleases` (`true`; false is the default and removes the key; GitHub only, so a `gitlab:` source with it warns and ignores it). A value that doesn't parse is a warning and is ignored. They are written through `setGameValues()` (so `saveGame()`, one Undo) like any key. `findProgramFiles()` fills `ProgramFiles::updateSource` for a Linux game whose program is an AppImage: the game's own keys when `update_source` is set (`fromAppImage` false), else the AppImage's `.upd_info` read through `AppImageUpdateInfo` (`fromAppImage` true). The AppImage's reading stays in `ProgramFiles::embedded` (for "Use the AppImage's" while own keys are set) and is reused while the file's size and modified time (`exeSize`, `exeModified`) match the previous scan's, so the file is read once per change, on the scan's thread. Both are in the library cache (format 44). A Proton game, a script and an AppImage with no usable info have none.

For Proton and Linux games, the **install folder** is the program's folder, climbing out of generic ones like `bin`, `Binaries/Win64` or `x86_64` (never up to the home folder or `/`): `Game/Binaries/Win64/Game.exe` → `Game`. An AppImage is the whole game and often sits in a folder of other AppImages, so its files are the AppImage alone. Each scan stats the programs, and adds up an install folder's size once, while the folder stays the same.

**Edits for Steam** (launch options, Proton versions, a Proton game's shortcut and prefix folder) can only be written while Steam is closed, since Steam overwrites its files on exit. The store queues them. `applySteamQueue()` writes them when Steam isn't running, and otherwise a `SteamExitWatch` writes them when Steam exits. The queue shows in the UI as `Library.steamWaiting`, and `undoSteamQueue()` drops an entry, leaving Steam as it is.

### Prefix folders

`GamePrefix` (`gameprefix.*`) is the one answer to where a Steam or Proton game's Wine prefix is: the folder that holds `pfx/` or `drive_c/`. Nothing else builds a `compatdata` path.

- `folders(owner, steamLibraries)` is every folder it may be, best first, and `folder()` the first; `Owner` is a game's `id`, `platform`, `shortcut` and `chosen` folder (`owner(game)`), or a mod manager's shortcut with no id. A Proton game's is its `chosen` folder when it has one, else `compatdata/<shortcut>` in the first library; a Steam game's is `compatdata/<app id>`, in any library, so a caller takes the first that has what it needs. Other games have none. These only join paths: nothing touches the disk.
- `customFolder(written, home)` resolves a `prefix_dir` as written (`~` filled in; empty for none or a relative path), without touching the disk. `Game::prefixDir` is that, from the scan.
- `available(folder)` says whether a chosen folder can be used now: it is there, or only it is missing. False with its parent missing too (a drive not mounted), with something else in its place, or under an `unmountedPoint()`: a mount point in `/etc/fstab` that isn't mounted (an automounter alone is asked to mount first). `LATTIS_FSTAB` and `LATTIS_MOUNTINFO` replace the two tables.
- A Proton game without a `prefix_dir` whose launch options set the variable has `Owner::ownVariable`: `chosen` is that folder when it is a plain path (`LaunchOptions::plainPrefix()`), else empty, and it has no folder at all.
- `lookup(steamLibraries)` is `folder()` as a function of a `Game`, which the backup plan and Import take (`BackupPlan::Sources::prefixOf`).
- `layout(folder)` looks at the disk: `Steam` (`pfx/drive_c`, and a folder not made yet), `Umu` (`drive_c`, with `pfx` a link to the folder) or `Wine` (`drive_c`, no `pfx`). `winePrefix(folder)` is the folder that holds `drive_c` and the registry, and `driveC(folder)` its `drive_c`.
- The user folders in `drive_c/users` differ too: Proton's is `steamuser`, a Wine prefix's has the Linux user's name, and one name is often a link to the other (umu's `<name>` → `steamuser`; a linked Wine prefix's `steamuser` → `<name>`). `users(driveC)` lists the real ones (not `Public`; a link to a sibling counts as the sibling; `steamuser` first). `user(driveC, systemUser)` is the one the game uses: where `steamuser` is or leads, else `systemUser`'s, else the first, else `steamuser`. `userFor(driveC, name, systemUser)` is where a restore puts what a backup had in `users/<name>`. `realPath(winePrefix, path)` rewrites a path through umu's `pfx` link or a user-folder link to the real folder, so the same files are never listed twice.

### A chosen prefix folder

A Proton game's file may name its prefix folder, the one holding `pfx/` or `drive_c/`:

| Key | |
|---|---|
| `prefix_dir` | The folder, a full path or `~/…`, without line breaks or `%command%`. Absent = Steam's `compatdata/<shortcut>`. The layout is detected, never stored |
| `prefix_made` | The `prefix_dir` folder Lattis created itself. Written when Lattis makes the folder (on saving the setting, adding the game, moving or copying a prefix to a new place, or before a launch), never for one that was there already, and removed when `prefix_dir` changes or the folder is deleted by Uninstall. It counts only while it names the same folder as `prefix_dir` (`Game::prefixMade`), so a folder typed over it by hand isn't taken for Lattis's |

A Proton game's `run_with` (`steam` or `umu`; absent = Steam) says what runs it; with `umu` the Steam sync leaves the game out, so it has no shortcut ([launch.md](launch.md#running-with-umu-launcher-umu)). The library cache's format version went up for it.

While a game has `prefix_dir`, the Steam sync keeps `STEAM_COMPAT_DATA_PATH` in its shortcut's launch options ([steam.md](steam.md#the-prefix-variable)); `launch_options` never holds it.

**Saving it** goes through `setGameValues()`, so every writer is checked. A changed `prefix_dir` runs `PrefixCheck::check()`; a refusal is the returned error and nothing is written. A missing folder is made, parents included (and taken away again if the file can't be written), and the file gets the checked folder with `~`. A value that names the same folder as before changes nothing and looks at nothing, so a save with the drive unplugged is fine. Also refused: a folder for a game that isn't Proton's, a plain Wine prefix (see below), and a folder together with launch options that set the variable themselves ("Remove STEAM_COMPAT_DATA_PATH from the launch options first").

**A new game.** With `[steam] prefix_folder` set (empty by default), `addProtonGame()` gives a game that has a Proton version `<folder>/<title>` as its own `prefix_dir`: the title made safe as a folder name (`PrefixCheck::folderName()`), with `-2` and so on while the folder is there or another game names it (`newPrefixFolder(title)`). A `prefix_dir` among the values, even an empty one, is the choice instead. None is written when the launch options set the variable. If the default folder isn't there (a drive not mounted), the game still gets the path, but nothing is made: it can't launch until the folder is back. Adopted shortcuts and games already in the library keep their prefix, and changing the default or renaming a game moves nothing.

**Before a launch** `preparePrefix(gameId)` makes the folder when only it is missing (Proton doesn't), and records it in `prefix_made`; with its parent missing it returns "<game>'s prefix folder isn't available: <path>" (`prefixUnavailable(gameId)`, which says whether a launch error is that one) and makes nothing. A game with no Proton version is left alone. A mod manager that shares such a prefix gets the same message, and waits for the game's first run while the folder has no `drive_c`.

**`PrefixCheck`** (`prefixcheck.*`) says whether a folder can be used; a `Context` carries the home, the data dir, Steam's folders, the user, the file system's type and, for the version warning, the Proton version (`LibraryStore::prefixContext(proton)`).

- `check(written, context)` returns `{folder, problem, content, layout, warnings, versionWarned}`. `folder` is absolute, and a picked `pfx` or `drive_c` gives the prefix holding it. `content` is `Missing`, `Empty` or `Prefix` (`isPrefix()`: any of the three layouts). Refused: a relative path, a line break or `%command%`, a file, Steam's own folders (the Steam folder, a library folder and its `steamapps`), the data dir or a folder holding it, a folder inside another prefix, any other non-empty folder, one that can't be read or written, one belonging to another user, a 32-bit prefix, and a drive that fails a trial (a temporary folder is made in it, or in the nearest folder that exists, with a link and a file named `c:`, then removed). Warnings: an NTFS drive that passes (`driveWarning()`), and a prefix whose `version` file differs from what the chosen Proton writes ([`SteamScan::prefixVersion()`](steam.md#the-prefix-variable)), worded differently when it names a newer release (Valve's `major.minor`, or `GE-Proton<major>-<minor>`; another build of the same release isn't newer). The problems and warnings are what the app shows under the row.
- `checkParent()` is the same for `[steam] prefix_folder`, which may hold anything, the data dir included, but mustn't itself be a prefix.
- `Result::wine()`: a plain Wine prefix. Proton would make a new `pfx/` beside its `drive_c`, so it can't be saved until the user has chosen to use it, or a copy; then `linkForProton(folder, user)` makes `pfx` a link to the folder and, with no `users/steamuser`, links that name to the user folder in use (`userToLink()` says which). Nothing calls it without that choice.
- `create()` and `removeCreated()` make a folder with its parents and take back what was made while empty; `freeFolder()` finds a free name.
- `resolved(path)` follows the links in the part of a path that exists, so two names of a folder compare equal; `versionWarning(last, context)` is the warning about another Proton; `removalRefusal(folder)` says what in a folder keeps it from being deleted ([Uninstalling](#uninstalling)).

QML reaches these as `Library.checkPrefix(folder, proton)` and `checkPrefixFolder(folder)`, which return `{folder (with ~), problem, warnings, versionWarned (one of the warnings is about the Proton that used the prefix last), content ("missing", "empty", "prefix"), layout ("steam", "umu", "wine"), wine}`, `prepareWinePrefix(folder)` (`linkForProton()` for the current user; an error or ""), and `newPrefixFolder(title)`. `checkPrefix()` adds `inside` (a `pfx` or `drive_c` was picked), `made` (a game's `prefix_made` names the folder) and `linkUser`. `setSteamValue("prefix_folder", folder)` checks and makes the default folder.

The rest of what Properties and Settings ask is in `libraryprefix.cpp`:

| | |
|---|---|
| `prefixInfo(gameId, folder)` | A row's folder (empty: Steam's for that game): `{path, there, available, warnings}`, and `accessText` and `accessCommand` when a Flatpak Steam may not reach a chosen folder |
| `prefixSharing(gameId, folder, proton)` | The other games that use a folder ([Sharing a prefix](#sharing-a-prefix)): `{names, listed ("A, B and C"), warning, versionText}`; the last two are set when one of them runs it with another Proton than `proton`, worded for the row and for the question |
| `prefixFolderState(folder)` | The default folder: `{path, there, warning}`, with the same two for Flatpak Steam |
| `prefixQuestion(id, folder, becomesPrefix)` | What saving that folder asks about the old prefix: `ask` is `""` (the game has no prefix, the folder is the same, or its own launch options set the variable), `"move"`, `"shared"` (it would be a move, but other games use the old prefix), `"blocked"` (the move is refused, `why` says why; the optional fourth argument is the launch options about to be saved), or `"other"` (the new folder is a prefix, or `becomesPrefix`, as a Wine prefix about to be copied or used); with `from`, `to`, `toSteam`, `sameDrive`, `sharers` and `sharerCount`, and `managers` (the names of the mod managers in the prefix) |
| `movePrefix(id, folder, launchOptions)` | Starts the move on `prefixMove()`, or returns why it can't. A shared prefix is refused, and checked again before the setting changes. The setting is written once the folder is in place (with changed launch options, and `prefix_made` when the target didn't exist); if that fails, the folder is taken back. A move drops the pending Undo, and "Undo the waiting changes" refuses the game while the change still waits for Steam: both would point it at the old place |
| `wineCopyTarget(source, title)` | Where "Use a copy" goes: a new folder in the default one, else `<source>-proton` beside it |
| `copyPrefix(source, target)` | Copies a Wine prefix on `prefixMove()` and runs `linkForProton()` on the copy |
| `setsPrefix(launchOptions)` | Whether they set the variable themselves |
| `prefixMoveCandidates()`, `moveSize(ids)`, `prefixFolderFree()`, `movePrefixes(ids)` | [Moving every prefix](#moving-every-prefix) |
| `prefixManagers(id)`, `setPrefixGuard(guard)`, `setPrefixUse(use)` | For `GameRunner`: the managers in the game's prefix, why a move can't be done now, and what runs in a prefix for a bulk move (`PrefixUse`: `Free`, `Game`, `ModManager`, `Steam`) |

### Sharing a prefix

Several games may name one folder. Who uses it (`prefixGames()`, never counting the game asked for) is: a Proton game whose `prefix_dir` is that folder; a game whose own launch options set `STEAM_COMPAT_DATA_PATH` to it; an installed Epic game whose Heroic settings (or Heroic's default) name it; and a Proton game without either, for its folder in Steam's. Folders are compared with their links followed. Choosing such a folder asks first (the QML's part), and while it is shared it is neither moved nor deleted. Mod managers aren't sharers: they follow their game through a move, but one whose prefix is a chosen folder keeps it from being deleted.

### Moving a prefix

Moving a prefix, or copying a Wine prefix, is two classes: one does the file work and one runs it.

`PrefixMove` (`prefixmove.*`) does the file work, and knows nothing of the library. The drive operations a move depends on go through a `PrefixMove::Files` (`sameDrive`, `freeSpace`, `rename`, `makeFolder`, `makeLink`, `copyFile`, `removeTree`), whose virtual methods tests override to make them fail; the trash is passed in too. A `Move(files, from, to, keepSource)` is one folder going to another place, by `rename()`, or by `copy()`, `place()` and then `removeSource()`:

- `refusal()`: no folder to move, one inside the other, or a target that is neither missing nor an empty folder.
- `rename()`: `Yes`, `OtherDrive` (a different device, or `EXDEV` from a subvolume or bind mount) or `Failed`.
- `copy(cancel, report)`: checks the room, copies into `<to>.lattis-copy` (links as links, never followed; modes and times kept; sockets and pipes left out), then walks both and compares files, sizes and link targets. A failure or a cancel removes the copy and the parents made for it. `report` gets the stage (`Copying` in bytes, `Checking` in files, `Removing`).
- `place()` renames the copy to the target, never over anything but an empty folder. `takeBack()` undoes a rename or a placed copy. `removeSource(trash)` trashes the old folder after a copy (never deleting it for good) and returns it when the trash refused it.
- A folder or target reached through a link is the folder behind it; the link left dangling by a move is removed.

`PrefixMoveJob` (`prefixmovejob.*`, QML `Library.prefixMove`) runs one `Move` at a time: a rename at once, everything else on a worker thread. `Hooks` gives it the `guard` (asked before the rename, and again before a finished copy is placed), the `commit` that writes the setting (its error takes the folder back) and the trash. `finished({ok, cancelled, error, reason, action, file, left})` ends it, `left` being an old folder the trash refused. `reason`, `action` and `file` come from the same `PrefixMove::Failure` as `error`: a few words for a list ("Permission denied"), and, where one file stopped the move, what couldn't be done with which; the guard and the commit return a `Failure` too, which a plain string converts to. Quitting cancels a copy. The job itself changes no path; the library's `commit` rewrites them ([below](#the-paths-a-move-takes-along)). For its dialog: `running`, `copyOnly`, `stage` (`copying`, `checking`, `removing`, `trashing`), `progress`, `status`, `file`, `doneBytes` and `totalBytes` (what is copied, then checked, of the folder's bytes), `cancelling`, `cancellable`, `cancel()`, and `measure(from, to, otherDrive)` with `size` and `noRoom`.

#### The paths a move takes along

`commitPrefixMove()` writes the setting and every stored path into the old folder through `LibraryStore::setValuesTogether()`: game files' `exe`, `start_dir`, `install_dir`, `rom`, `save_paths` (dropping `save_folder`) and `media_folders`, mod managers' `exe` and `start_dir`, and the favorites in `library/media.toml`. On any error the files get their old bytes back and the job takes the folder back. `MovedFolder` says where a path went: textually under the old folder or its canonical path, or reaching into it through a link, which `noteMove()` records while the folder is still there. `movedPath(path)` is that for the editor's unsaved picks.

`prefixMoveRefusal()` refuses (`ask` = `"blocked"`, with `why`) a folder that holds another game's files (`Uninstall::holder()`; managers that follow the game excluded) or that any game's or manager's launch options name, as those aren't rewritten. `prefixHold()` is the same as who is in the way, for the bulk move's shorter wording.

#### Moving every prefix

`prefixMoveCandidates()` lists, by title, the Proton games with a Proton version (hidden ones too) whose prefix isn't directly in `[steam] prefix_folder`; it is empty while that folder is unset or isn't there. A game that isn't installed and has no prefix on disk is left out; with the prefix's drive missing it stays. Each is `{id, title, from, to, state, why, madeHere (Lattis made the folder), fromSteam (from is Steam's own folder), otherDrive}`, paths with `~`. `to` comes from `LibraryStore::newPrefixFolder()`, which also skips the names the games listed before it took. `state` is:

- `"move"`: there is a prefix to move (`prefixQuestion()` answers `"move"`).
- `"assign"`: no prefix yet, so only `prefix_dir` is written.
- `"blocked"`, with `why` and no `to`: its own launch options set the prefix, its drive isn't connected, it or one of its mod managers runs, another game uses the folder, or `prefixHold()` refuses it. A running Steam blocks nothing, since the move starts by closing it.

`moveSize(ids)` adds their prefixes up off the main thread, into `prefixBatch`'s `sizes` (bytes by id: 0 with no prefix yet, -1 unreadable, absent until measured) and `measuring`; a new call starts over, and none is taken while a batch runs. `prefixFolderFree()` is the free space on the default folder's drive.

`movePrefixes(ids)` starts `PrefixBatch` (`prefixbatch.*`, QML `Library.prefixBatch`), or returns why it can't. The batch runs the games one by one, in the order given with those that have no prefix yet last, and always through the event loop, so it never ends before the call returns. Right before each game it asks the library for the candidate again, so what changed since the list is skipped, with its reason worded for the results ("It's running now.", "Now shared with …", "Steam was started."). A move is `movePrefix()`'s own, on `prefixMove()`, with the same rewrites, trash and dropped Undo; its guard asks those questions again before the folder is placed. A failure skips that game and goes on. `cancel()` takes back the copy under way and starts no more (not while an old folder goes to the trash); quitting does the same. It starts nothing itself that the caller hasn't: closing Steam first is the dialog's part.

It reports `running`, `cancelling`, `cancellable`, `index` (from 1), `count`, `current` (the title), `items` (`{id, title}` of every game, in the order they run), `moved` (`{id, title}`), `skipped` (also `why`, its short `reason`, `action` and `file`, and `from`), `left` (also `path`, an old folder the trash refused), and for the overall bar `doneBytes`, `totalBytes` and `progress` (by bytes once every size is known, else by games). `finished({cancelled, moved, skipped, left})` ends it. While it runs, `movePrefix()`, `copyPrefix()`, deleting a prefix and [launching anything](launch.md#prefix-folders-and-moves) are refused (`movingPrefixes()`).

### The game file of an installing game

`GameFile::installer` (`installer`, a full path or `~/…`) and `GameFile::installState` (`install_state`, `installing` or `reinstalling`: the game was in the library before, so cancelling the install keeps it, not installed) are for Proton games; on another platform `libraryfiles.cpp` lists them as ignored, as it does `shortcut`. In `Library::buildGames` a Proton game with `install_state = "installing"` gets `Game::installing`, `Game::installer` (resolved by `findProgramFiles()` into `ProgramFiles::installer`) and `installed = false`, whatever `exe` says. A problem is listed when it has no `installer` or no `shortcut` (with umu too, unlike other umu games); the "no exe" and "no shortcut" problems of other Proton games aren't asked of it.

`shortcutSyncGames()` leaves an installing game out, so `SteamSync` adds no shortcut for it. Its app ID is `SteamShortcuts::newInstallerAppId(installer, title, takenShortcutIds())`, `crc32(installer + title)` with the high bit set and bumped while taken, written as `shortcut` and never changed when the program is picked. `[steam] install_folder` is `SteamSettings::installFolder` (as written; `LibraryStore::installFolder()` is the absolute folder, `~/Games` while unset, from `settings.toml` as it is now); `setSteamValue("install_folder", folder)` writes it without making the folder, and the `steam` map has it as `installFolder`.

### Finding the game an installer made

`installerfind.*` and `winlnk.*` work out which program an installer left behind. They are pure (plain folders in, a ranked list out), and the UI uses them through `GameRunner` (`installCandidates()`) and `Library::finishInstall()`. The command that runs the installer is [`wininstaller.*`](launch.md#running-a-games-installer-wininstaller). Tests: `tests/installerfind_test.cpp` with the `.lnk` stand-ins in `tests/data/installers/`.

`peicon.*` reads the icon out of a Windows program (`PeIcon::load(path, size)`, or from any `QIODevice`): it walks the PE headers to the resource section, takes the first icon group and the icon in it that is the smallest at least `size` wide (the biggest when none is; more colors among equals), and decodes it, a PNG through Qt and a bitmap by hand (1, 4, 8, 24 and 32 bits, cut out by its mask when it has no alpha). Null for anything that is not a PE file, has no icon or is cut short; it reads only the parts it needs, so a multi-gigabyte program is cheap. `ExeIconImageProvider` (`install/exeiconimage.*`, `image://exeicon/<percent-encoded path>`) serves it to QML off the main thread; Finish installing shows it on each program. A Windows game with no icon art gets its program's icon saved as its icon art, once, when its program is set: `Library::adoptProgramIcon()` (called by `addGame()` for a Proton game added without an icon, and by `finishInstall()`) writes it through `programIconFile(exe)`, a PNG in a temporary folder, and `setArt()`. It is ordinary art after that, so removing or replacing it sticks. Properties → Images shows a button over the icon cell (`ArtEditor.programExe`) that picks `programIconFile()` for games added earlier or after a change. Tests: `tests/peicon_test.cpp`, which builds its PE files in memory.

- `WinLnk::parse(bytes)` / `read(path)` read a Windows shortcut (MS-SHLLINK): the **target** from LinkInfo's local base path (ANSI or Unicode), the **working folder** and the **arguments** from the string data. Wine's `.lnk` files have all three (mixed case in the working folder: `z:\…\sky\ScummVM`, so paths are matched without regard to case). Network targets, shell items alone, bytes that aren't a link and links cut short give an invalid `Link`; strings cut off after the target are dropped, the target is kept.
- `InstallerFind::hostPath(driveC, windowsPath)` turns a Windows path into a Linux one, the way Wine finds files (any case; `C:` is `drive_c`, `Z:` the root, other letters the `dosdevices` links); empty when nothing is there.
- `listPrograms(prefixFolder, installFolder)` lists every `.exe` in the prefix's `drive_c` and, when it is elsewhere, in the install folder. It leaves out what Wine and Proton make on a first run (`windows`, `Program Files*/Common Files`, `Internet Explorer`, `Windows *`, `Microsoft*`, `Steam`, `Wine*`, `ProgramData/Package Cache` and `Microsoft`, the users' `AppData` temp and Microsoft folders) and doesn't follow links. It is taken before the installer starts and again after it.
- `candidates(prefixFolder, installFolder, title, before)` is the ranked list for the picker, best first:
  1. **Targets of shortcuts** the installer made: the Start Menu (`ProgramData` and every user's), each user's `Desktop` (`Public` too) and the top of the install folder (`Launch <title>.lnk` sits there). Only `.exe` targets that exist count, so documents (`Manual`, `Walkthrough`) and a Windows folder program are out; a shortcut named like a manual, readme, uninstaller or website ranks a tenth of its score, and several shortcuts to one program count once, by the best-named. Ordered by how close the shortcut's name (without `Launch `/`Play `) or the program's is to the title.
  2. **Programs that weren't in `before`**, ordered by name (the program's own name counts in full, its folder's half), then by size, largest first.

- `installDirFor(exe, gameFolder, prefixFolder)` is the `install_dir` for the picked program: `gameFolder` (the game's own install folder) when the program is inside it; else the first folder under `drive_c/Program Files*`, `GOG Games` or `Games` (the first folder under `drive_c` for any other); else the program's own folder.

  `Candidate` carries the program, the shortcut's working folder (when it exists) and arguments (ScummVM games need theirs), whether a shortcut named it, the score and the size. `excludedName()` leaves out `unins*`, `uninstall*`, installers by the name patterns, `*redist*`, `vcredist*`, `dxsetup*`, `dxwebsetup*` and `*crash*` (Unity's crash handler too); a program in a folder named `*redist*` or `DirectX` is left out as well.

### The installer's UI side

`Library::installerInfo(file)` is the install dialog's start (the title from `WinInstaller::titleFromName`, the installer's kind, `umuChoices()` and `steamChoices()` merged in), `installFolderFor(title, chosen)` the folder it will use (`[steam] install_folder`/`PrefixCheck::folderName(title)`, its `Z:\` form and whether it exists) and `addInstaller(file, title, values)` makes the game through `LibraryStore::addProtonInstaller()`: `installer`, `install_state = "installing"`, `install_dir` and an app ID of its own, whichever way it runs, and no `exe`. `finishInstall(id, pick, trashInstaller)` sets `exe`, `install_dir` (`InstallerFind::installDirFor`), `start_dir` (the shortcut's) and removes `install_state`; a shortcut's arguments go after `%command%` in `launch_options`. A refused trash gives `trashError`; the game is picked anyway. An installing game stays in the list with Installed only on, dimmed, and is not "game not found".

### Games from Heroic

An entry of `heroic.toml` is `<id> = { title = "…", store = "epic", app_name = "…", heroic_minutes = 12 }`. An app name can't be an id (Epic's have capitals), so the id is `GameId::forTitle()`'s and the app name sits beside it. `store` is also the game's platform, and `heroic_minutes` is left out until Heroic's total has been counted. The `epic` platform is added once Heroic is found.

`scanLibrary()` finds Heroic (`[heroic]` in `settings.toml`: `enabled`, `path`, `whole_library`, `check_updates`, on by default), reads its files, and runs `HeroicMerge::merge()`. New games get a line and go out through `gamesAdded`, like Steam's whole library: one batch for the rate-limited lookup, which does nothing without IGDB keys or with `look_up_new_games` off. The file is written whole, as hundreds of patches would take minutes, and not at all while it has an error.

The scan never removes a line or renames a game, so a game that returns has its id and its counted minutes. Leaving the list only puts the id in `HeroicListing::gone`, which `buildLibrary()` skips along with the game's file:

- With the whole library on, a game leaves when a readable, non-empty cache and a readable `installed.json` both lack it. Heroic can blank a cache it can't read, so an empty one says nothing, and an installed game stays whatever the cache says.
- With it off, only the installed games are listed, if `installed.json` could be read.
- With Heroic off or not found, every game in the index stays, not installed.

`HeroicListing` is all the disk cache keeps, so the first frame shows the right list without touching Heroic's files or loading its art URLs. `LibrarySnapshot::heroicScan` stays in memory to save later scans from parsing the library cache; a start's first scan, in the background, parses it again.

A Steam shortcut made by Heroic's "Add to Steam" (`SteamShortcuts::isHeroic()`: `heroic://launch` in its launch options) isn't offered by "Add existing shortcuts", since the game is already here.

Nothing is downloaded for these games. When a scan adds a game, `copyHeroicArt()` copies the images Heroic has already shown into `art/<id>/`: `art_square` as the cover and `art_logo` as the logo, found by `HeroicScan::cachedImage()`. Heroic's copies are named by a hash and have no extension, so the file's content picks one. They're small, and Heroic only keeps what it has shown lately, so most games get their art from the lookup instead, as new games do from any source. Only a game's first import copies, so art the user removes stays removed, and a read-only library copies nothing.

`Game::launcher()` answers "does someone else run this game?": `steam` for Steam and Proton games, `heroic` for Epic games, and empty when Lattis runs it. QML reads it as `game.launcher`. Code that means Steam itself still tests the platform.

The store watches the library cache, `installed.json` and `timestamp.json` (`HeroicState::watchPaths()`), with Steam's files and the same one-second delay. Heroic replaces the cache and `timestamp.json` on save, which drops the watch, so `updateWatches()` adds them again after each scan. A file that doesn't exist yet isn't watched.

During the setup the merge doesn't run, so nothing in the listing changes with what Heroic has. A scan that differs from the last one counts as a change then, which is how `Library.heroic`'s `scanInstalled` and `scanOwned` follow a refresh. They count `HeroicState::games()`, the list the merge reads, so they match what Finish adds unless `heroic.toml` has an error.

#### Play time from Heroic

An Epic game's play time is the launcher's, in its game file, and can be edited like a Linux game's. Heroic's total only feeds it, because Heroic's isn't reliable enough to show as it is. `heroic_minutes` is Heroic's total when it was last counted, and each scan compares the two (`HeroicMerge::countPlay()`):

- **First count** (`heroic_minutes` missing): a game Heroic has played starts from Heroic's total, with no history, as that time isn't a session. A game file that already has play time keeps it, since it outlived its `heroic.toml` line. A game Heroic never ran counts as 0, so what it plays later is growth.
- **The total grew:** the growth is added to `play_minutes` and to the history as a `merged` session ending at Heroic's `lastPlayed`. Only the growth is added, so an edit is never overwritten. `last_played` moves to Heroic's if that's later.
- **The total dropped** (a lost or reset file, or an index restored on another computer): nothing is added, and counting goes on from the new total.

A `timestamp.json` that can't be read counts nothing. A session under a minute adds nothing, since Heroic's total rounds down, and it doesn't touch `last_played` either: that date is only compared when the total grows, which leaves an earlier date the user set alone.

As with Steam's totals, the scan only compares. `LibraryStore::applyHeroicPlay()` writes the game files and the history when the scan is kept, and then the index. A game file that can't be written (it has an error) keeps its old `heroic_minutes`, so the next scan after it's fixed counts it.

### The whole Steam library

An entry of `steam.toml` is either `<appid> = "Title"` or an inline table: `title`, `owned = true`, `shared_by = ["<steamid64>", …]` (a game both owned and shared is only `owned`), `from_api = true` for a game the manifests never had, and `type` (the store's type, 0 a game). `IndexEntry` has the same fields; the plain form is written when none is set. Ids stay `steam-<appid>`, so a game installed later is the same game, with its edits and history.

When `ScanOptions::steamWebCache` is set (the store's `setSteamWebCache()`), `scanLibrary()` runs `SteamWebMerge::merge()` after the manifests' own additions, on the active user's SteamID64. A cache of another account is ignored. The merge:

- adds an owned app only when its store type is a game (or the store has nothing on it); an owned app whose type is not yet known waits for the next fetch; a family app by `app_type` 2 or less. `SteamScan::isBlocked()` apps never come in. It does not offer the new games to the lookup (`gamesAdded`): that is its own step.
- sets `owned` or `shared_by` on the entries the API lists, and leaves an installed game's entry as the manifests made it.
- takes games away only for a part the cache has: an entry marked owned that the owned list no longer has, or a family one the shared list no longer has, is removed when it came from the API alone and is not installed, and otherwise just loses its marks. Its game file, art and history stay. An empty cache (or an empty part) removes nothing.
- with `[steam] whole_library = false`, removes every `from_api` entry that isn't installed and clears the marks of the rest.

The result is written back as a whole (`formatSteamIndex()`, keeping the comment lines above `[games]`), because patching 1500 lines one at a time re-parses the file for each. `SteamState` carries the merged extras for `buildLibrary()`: `web` (per app: install size, and the play time and last played the API gave, used only for a game this Steam has no record of), `webNames` (account id to name) and `webActive`. While `webActive`, a Steam game that has a game file but no index entry and no manifest is not shown.

A game's map has `steamOwnership` (`"owned"`, `"family"` or `""`) and `sharedBy` (the lenders' names).

## Mod managers

A mod manager is not a game: `ModManager` (`modmanagers.*`) is its own struct, read from `library/mod-managers/<id>.toml` into `LibraryContent::modManagers` by the same scan, cache and watcher as game files, and never reaches the game list. `ModManagers::parse()` returns the manager and its warnings (unknown keys with a suggestion, wrong types, a `prefix` other than `game` or `own`); the store sets the id from the file name and uses it as the name when the file has none. An AppImage manager takes the three `update_source`, `update_asset` and `update_prereleases` keys, validated like a game's (`github:`/`gitlab:` through `ReleaseSources::parse()`, a `gitlab:` source with pre-releases warns and ignores them); a key set to null from QML removes it (`Library::managerValue()`). `Library::appImageSource(exe)` says whether a typed program is an AppImage and gives the information inside it (read through `AppImageUpdateInfo`, kept in `m_embeddedSources` while the file's size and time match), and `modManagerUpdates()` lists the managers with a usable source (their own, else the AppImage's) for the Installer. `isProton()` is true for an `.exe`, which is what tells a Proton manager ([run with umu-launcher or as a Steam shortcut](#mod-managers), or the way Heroic runs an Epic game) from a native one.

The file's keys:

| Key | What it is |
|---|---|
| `name` | The manager's name; the file's name when missing |
| `exe` | The program: a path, or a Flatpak app id. An `.exe` makes a Proton manager |
| `start_dir` | Where it starts; absent = the program's folder |
| `launch_options` | Steam's syntax: variables, a wrapper, `%command%`, arguments |
| `games` | The ids of the games it serves |
| `prefix` | Proton only: `game` or `own`. Absent: the game's prefix when it is linked to exactly one game that has one, else its own |
| `prefix_dir` | Proton only: its own prefix folder with umu-launcher, a full path or `~/…`. Written at the first open that has to pick a new folder; Steam's shortcut never uses it |
| `proton` | Proton only: its own Proton version, for its own prefix |
| `shortcut` | Proton only: the app ID of its Steam shortcut. Kept while umu-launcher runs it, since it also names its `compatdata` folder; a manager sharing an Epic game's prefix has none |
| `in_steam` | `false` once its shortcut was deleted in Steam, so the sync doesn't add it back |

`LibraryStore::addModManager()` writes a new file with `formatNew()` (a native manager gets no Proton keys) and picks an id from the name; `setModManagerValues()` validates and patches only the keys given, so comments and order stay, and refuses a file with a syntax error; an empty list is written, an empty text removes the key. `removeModManager(id, fromSteam)` deletes the file; the shortcut is recorded as removed (it goes from Steam with Steam closed, or at the next close) or forgotten (it stays in Steam as it is). `Library::uninstallModManager()` is what Remove calls: it moves the program's folder and the manager's own Wine prefix to the trash first when asked (`modManagerUninstallChoices()` says which are offered; a prefix shared with a game never is, and is refused if asked for), then removes the manager. `removeGameFile()` drops the removed game's id from every manager's `games`.

Without umu-launcher, Proton managers join the Steam sync as shortcut games under the queue key `mod-manager:<id>` (`managerSyncGames()` in `librarystore.cpp`, next to `shortcutSyncGames()`; the queue key never collides with a game id). `sharedPrefix()` decides whether the manager runs in a game's prefix (a Steam or Proton game's `compatdata` folder or [chosen folder](#a-chosen-prefix-folder), or an Epic game's Heroic prefix, read with `HeroicPrefixes::read()`; an Epic game with no prefix named, a native Linux install, or any Epic game under a Flatpak Heroic is no candidate): then that folder is the shortcut's `prefixDir`, so the sync adds [the variable](steam.md#the-prefix-variable) and strips it from Steam's copy, and the game's Proton version replaces the manager's own. `applyManagerCopies()` writes what changed in Steam into the manager's file (`title` → `name`, `installed` → `in_steam`, no `proton` while the prefix is shared); `assignManagerShortcuts()` writes a missing `shortcut`. A manager sharing an Epic game's prefix has no shortcut: Lattis runs it itself, the way Heroic runs the game (see [heroic.md](heroic.md#a-game-prefix-for-a-mod-manager)), so `managerSyncGames()` leaves it out of the Steam sync, or, if it still has a shortcut, lists it as not installed so the sync takes it out of Steam, and `assignManagerShortcuts()` then drops `shortcut` from the file. Switching it to `prefix = "own"` gives it a shortcut through the queue as for any Proton manager. `LibraryStore::modManagerPrefix()` returns the shared prefix (`path`, `gameId`, and `epic`, the `HeroicPrefix`, for an Epic game's). `addShortcutAsModManager()` turns a shortcut already in Steam into a manager with its own prefix and its app ID, recorded as in step with Steam. Managers' app IDs are left out of "Add existing shortcuts", and the play history never reads them.

**umu-launcher.** `ManagerUmu`, in the snapshot (and the cache), says whether Windows managers run with umu. The background scan sets it from `InstallLocations::managerUmuPath`, the `PATH` it looks for `umu-run` on: `Found`, `Missing`, or `Unused` when no `PATH` is given (tests, which then keep the Steam route alone). `InstallLocations::system()` gives the app's own `PATH`. `managerUmuRun()` looks again at each open, so the scan's answer only decides the Steam sync and what the pages show.

- **`Found`:** `managerSyncGames()` leaves the managers out (except one sharing an Epic game's prefix) and `assignManagerShortcuts()` gives out no new `shortcut`. A shortcut already in Steam stays until the user agrees to its removal: `modManagerShortcutsToRemove()` lists those managers, `removeModManagerShortcuts()` queues them in the sync record's `removed`, as [switching a game to umu](steam.md#non-steam-shortcuts) does, and `keepModManagerShortcuts()` remembers a no in the record's `kept`, so they aren't asked about again. The file keeps `shortcut`, which names the manager's `compatdata` folder.
- **`Missing`:** the managers are in the sync again, so one whose shortcut Lattis removed gets it back with the same ID, and a removal still waiting is dropped. One deleted in Steam by the user is marked `in_steam = false` as always. A manager's own `proton` that Steam doesn't have (a build only umu knows) isn't written to `CompatToolMapping`: what Steam has stays. A manager sharing a umu game's prefix whose Proton isn't among Steam's (`ManagerPrefix::needsUmu`) is left out of the sync, as is one whose game has no prefix folder to name: Steam would run it with another Proton, or in a prefix of its own. Opening the first says to install umu-launcher.
- **Sharing a prefix,** with either: a umu Proton game is a candidate without Steam's libraries, and a Proton game with no `prefix_dir` follows the folder its launch options name.
- **Its own prefix:** `modManagerOwnPrefix()` is the manager's `prefix_dir`, else `compatdata/<shortcut>` if it exists, else a folder named after it in the default prefix folder or `~/Games/umu` (`Umu::prefixFolder()`); `remember` marks the last two, for the caller to write to `prefix_dir`. `modManagerOwnProton()` is the Proton umu runs it with there: its `proton`; else, in a `compatdata` folder Steam made, Steam's choice for the shortcut or its default, so the prefix isn't upgraded or downgraded; else umu's own. A `prefix_dir` counts as a used folder: new prefixes avoid it, deleting another folder refuses to take it, a [prefix move](#moving-a-prefix) rewrites it, and Remove offers it as the manager's prefix (checked with `PrefixCheck::removalRefusal()`).

`Library.modManagers` lists the managers by name, each with its `games` (`id`, `title`, `missing`). `ModManagers::linkedGames()` marks a game missing when it isn't in the library, is hidden, isn't installed, or isn't a Steam, Epic, Proton or Linux game (`linkable()`); the links in the file are never rewritten for a missing game. `modManagersFor(gameId)` returns the managers that serve a game. `addModManager(map)`, `setModManagerValue()`, `setModManagerValues(id, map)` (several keys, one write) and `uninstallModManager()` are the writers for QML; they turn a QML list into the `QStringList` the `games` key needs. Each row also has `inSteam`, `shortcutQueued`, `pendingEdits` (`"steam"` for a queued Steam edit or removal, so the page shows "Waiting for Steam to close"; the waiting banner lists it too, through `steamWaiting`), `protonName` (the version it runs, the game's while the prefix is shared; "<Wine build> (from Heroic)" for an Epic game's), `sharedGame` (the title whose prefix it uses), `runner` (what runs a Windows one: `umu`, `steam`, `heroic` for an Epic game's prefix, or `none` when it needs umu-launcher; empty for a native one) and `leftover` (`ask` or `kept` for a shortcut still in Steam that umu makes unneeded). `linkableGames()` lists the Steam, Epic, Proton and Linux games the dialog offers, `epicPrefixInfo(id)` reads one Epic game's Heroic files when the dialog needs them (`shareable`, `sharedDefault`, `flatpak`, `native`), `modManagerChoices(id)` the dialog's `runner` and Proton versions (`Umu::versions()` while umu is there, Steam's otherwise; the first row is the default), `removeModManagerShortcuts()` and `keepModManagerShortcuts()` the answers about leftover shortcuts, `gameTitle(id)` a title for a message.

## Play history

Besides the total in the game file, the library keeps every play session, so the game's page can list them and the statistics page can add them up (`playhistory.*`). The history is separate from the game file: one file per game, `library/history/<id>.toml`, created with its first session. A game file stays small, and a hand edit of it never collides with a session being written.

```toml
[[session]]
end = 2026-10-10T22:41:00+02:00
minutes = 95

[[session]]
end = 2026-10-12T01:10:00+02:00
minutes = 240
merged = true
```

A session stores its end, with the UTC offset it was written with, and its length; the start is the end minus the length. The end is the one time every source knows, since Steam's `LastPlayed` is an end time too. `merged = true` marks an entry that may hold several sessions (see below). `manual = true` marks a session added by hand (below); a session is never both, and a file that says so keeps `merged` and reports it. A history file can also carry a top-level `deleted_minutes` (below). Writes replace the whole file atomically, which at a few hundred sessions is a few KB. Nothing reads a history file at startup or during a scan: a game's file is read when its popup opens, and the statistics page reads them all on a worker thread. A file that doesn't parse is never written to, as with game files; an unreadable entry is skipped and reported but stays in the file. Deleting a session cuts its `[[session]]` block and leaves a comment above the next one; when the sessions are written some other way (an inline `session = [...]` array), the file is rewritten from the parsed sessions and `deleted_minutes` instead, and refused when an entry could not be read (a rewrite would lose it).

**Where sessions come from** depends on who knows the game ran:

- **ROM and Linux games** are run by the launcher. `Library::recordPlaySession()` adds the minutes to `play_minutes` and sets `last_played`, as it always did, and then appends the session to the history. The sessions `GameRunner` drops (too short, quick crash) never get here.
- **Steam and Proton games** are launched through Steam, and their play time is Steam's, so the history comes from Steam's totals instead of the launcher's timer. That one rule covers a game started from Steam as well as from Lattis, and the minutes match Steam's own number. After each scan the store compares every game's `Playtime` with the last total it saw (`PlayHistory::diffSteam()`). A total that went up becomes a session ending at the game's `LastPlayed`. The last totals live in `library/history/steam-seen.toml`, by Steam user and then by game id, rewritten in one write after a scan that changed any. The file is in the data dir rather than the state dir so that a restored backup doesn't treat every game's whole play time as new.
- **A game seen for the first time** (no entry yet, which is every game on the first run) only records its total. Its earlier play time shows as "Before history". A total that goes *down* (another account's data, a reset) only updates the seen total, and so does a changed `[steam] user`, which has a section of its own.
- **Live or merged.** Steam writes `localconfig.vdf` when a game closes, so a change seen while Lattis runs is one session. The first scan after startup may find the play of several sessions made while Lattis was closed; that entry is `merged`, since its length and time mean little, and it counts on the day it ended.
- **Added by hand.** `Library::addSession(id, startIso, minutes)` writes a session the user typed in, for play that didn't go through Lattis. It returns `{error, session, overlaps}`, like `deleteSession()`, and checks everything again (the dialog only previews it): a writable store, a known game, not a Steam or Proton game (Steam counts play outside Lattis, so the Steam diff would add it a second time), a valid start, a length of at least a minute, and an end that is not in the future and not another session's end (a session is found by its end). The end is the start plus the length in the system zone, stored with the offset in force at that end, as for a recorded session, so a DST change in between is counted and the session lands on the day it started. A session that overlaps another one (`PlayHistory::overlapping()`, which skips `merged` entries, as their start means nothing) is still added: the overlapping sessions come back in `overlaps` for a warning. `PlayHistory::hasEnd()` is the duplicate check. The append and the totals are `putSession()`, shared with `restoreSession()`: `play_minutes` goes up, `last_played` moves only when the session ends later, and for a Steam or Proton game only `deleted_minutes` changes. A manual session counts like a recorded one in the totals, the statistics and Before history, `historyFor()` and the session map carry `manual`, and its Undo is `deleteSession()`.
- **Other devices** (`devicesync.*`, `devicesyncsettings.*`). Steam's total already carries every device's play, so the other devices' sessions only *explain* the sessions the Steam diff wrote; nothing is ever added to a total. Each device publishes the Steam sessions its own diff added into a shared folder (`[sync] folder`) and reads the others'. Sync is on when `[sync] enabled` is true and a folder is set (`SyncSettings::on()`); without `enabled`, a folder alone means on, as before the switch.
  - **Windows.** `diffSteam()` takes the scan's time and keeps when it last recorded each game's total (`seen_at`, an inline table `"steam-1" = { minutes = 100, seen_at = … }` in `steam-seen.toml`; a plain number still reads, and gets a time the first scan that sees it unchanged). A session it adds carries `from` = the previous `seen_at`: the span `(from, end]` in which the growth happened. A session without `from` (older, or from a total without a time) is never explained. Live and merged entries alike get one.
  - **`PlayHistory::explain(local, others)`** is pure and runs where history is shown. For each local session with a `from`, the other devices' sessions (`Session::device` = their device id) that ended inside its window are taken from it in order, by their minutes (a remote session's minutes serve one window only, and never more than the local growth); what remains stays, as `merged` if any minutes were taken, and a session reduced to 0 is dropped. Every other device's session is returned whole, so a window with more remote minutes than local growth shows the rest unexplained. "Before history" becomes `total − shown`, clamped at 0 (the UI step).
  - **Device id and name.** The id is a UUID in `<state>/device.toml` (`DeviceSync::deviceId()`; state dir so a copied or restored library isn't a second copy of the device). The name is `[sync] device_name`, else the host name (`localhost` or empty: "This computer"). `[sync] since` is when sync was first turned on; without it nothing is exported. `parseSyncSettings()` reads the section. `displayNames()` gives two devices with one name `name` and `name (2)` (the later id).
  - **The folder.** `<folder>/lattis-sync/<device id>/device.toml` (`name`, `schema = 1`, `written`) and `history/<game id>.toml`, in the history format with no `from`. A device writes only its own folder, atomically. `readOthers()` reads every other device's file for a Steam game (ids `steam-…`; other ids are ignored), skipping a folder whose `device.toml` is unreadable or has another schema, and a history file that doesn't parse (reported in the log, never written to).
  - **Export.** `syncGame(dataDir, stateDir, gameId)` reads the game's history and the others', explains, and writes `exportable()`: the remaining local Steam diff sessions (with a `from`, not manual) that ended at or after `since`, so the other device's minutes are never published back. `LibraryStore::syncHistory(ids)` calls it after the Steam diff appends sessions and after `deleteSession()` / `restoreSession()`; with sync off it does nothing.
  - **Showing it.** `DeviceSync::context(dataDir, stateDir)` reads `[sync]` and the device id (empty folder = off, and no id is made); `shown(context, gameId, local, log)` is `explain()` over `readOthers()` for a Steam game and the history as it is otherwise. `readCopies()` in `library.cpp` calls it for each copy, so the history popup (`Library::historyFor`), the game page's history fields (`pageHistory`) and the statistics (`loadShown()`, on the worker) all count every shown session, and `summary()`'s `before` is the total minus the shown sessions, clamped at 0. A session map has `device` (the id) and, from `historyFor`, `deviceName` (`shownNames()`: every device's name with `(2)` on the later id of two alike, this one included); the popup writes "on <name>" after the time in the muted style, and every session, another device's included, has the delete button and menu item. The statistics page has no device filter: its filter row has no room for a control. Nothing is read at startup: the other devices' files are read when a popup, a page or the statistics are shown.
  - **Deleting another device's session (tombstones).** `Library::deleteDeviceSession(id, device, end)` adds `{device, game, end}` to this device's own `<folder>/lattis-sync/<id>/tombstones.toml` (`[[tombstone]]` with `device`, `game`, `end`; `DeviceSync::addTombstone()`, which also refreshes `device.toml` so the others can see the folder) and returns the session; `restoreDeviceSession()` (Undo) removes it, and the file when it is empty. Nothing in another device's folder is written. `DeviceSync::context()` reads every device's tombstones with the rest, and `shown()` / `syncGame()` hide a session that any of them names (matched by device id, game id and the end to the second): another device's, and this device's own, so the device that played it hides it too and drops it from its next export (`syncGame` runs after the change, on this device only; the laptop's export is rewritten when its own history next changes). A Steam total is never changed: the hidden session's minutes join `deletedMinutes` (for another device's, only up to what it explained of the local growth, so "Before history" doesn't grow). Tests: `tombstonesHideSessionsEverywhere` in `tests/devicesync_test.cpp`.
  - **Settings → Library → Sync with other devices.** `DeviceSyncSettings` (QML singleton, made when the page is first shown; `refresh()` on each show) has `enabled`, `folder`, `deviceName` (as written; empty = host name), `defaultName`, `devices` (name as shown, `updated`, `duplicate`) and `duplicates`, and writes through `setEnabled()` / `setFolder()` / `setDeviceName()` (`DeviceSync::saveEnabled()` / `saveFolder()` / `saveDeviceName()`, TomlPatch into `[sync]`, reported to Problems). The card's switch is `enabled`; off keeps the folder and hides the other rows, and turning it on with no folder opens the picker. The first folder picked also writes `since`, once. The setters write this device's `device.toml` in the folder, so the others list it before a game is played.

**Before history** is a game's total minus its sessions, shown when positive. It covers play from before the feature, hand edits to `play_minutes` and play time Steam restored from its servers. Recording a session changes the total only as it did before, and a hand edit never touches the history.

**Deleting a session** (`Library::deleteSession()`, and `restoreSession()` for the Undo that follows) takes the first entry that ends at the given time out of the file.

- For a ROM or Linux game, the minutes also come off `play_minutes` (never below 0), so a game left running overnight can be fixed, and `last_played` moves to the newest session left. When none is left it stays as it was, since it may predate the history.
- For a Steam or Proton game the total is Steam's and read-only, so it stays. The session only leaves the history and the statistics, and its minutes are added to the file's `deleted_minutes`, so "Before history" doesn't grow to absorb them.

**Copies of one game.** A game file's `same_as` names another game (its main copy) that is the same game from another source, such as a Steam game bought again and run through Proton. Each copy keeps its own play time and history file, and nothing is ever written into another copy's; a Steam or Proton copy's total stays Steam's. `buildLibrary()` checks the links (`linkCopies()`): a `same_as` that names the game itself, a game that isn't in the library, or a game that is itself a copy is reported and ignored, so a group is always one main copy and the games pointing at it. Every game in a group gets `Game::groupId` (the main copy), `linked` (the others) and the group's `groupPlayMinutes` (the sum) and `groupLastPlayed` (the latest); an unlinked game's group values are its own. The list's play time and last played columns and sorts, `gameAt()`'s `playMinutes`, `playTimeText` and `lastPlayedText`, the history popup and the page's history fields all use the group's. The statistics count a group as one game under its main copy (or its first shown copy when the main one is hidden), so it's in the top five once; each copy's sessions still count toward its own platform (`StatsGame::historyId` names whose file to read). Hidden copies count while any copy is shown. A session deleted from a linked game's popup is deleted from its own copy's file.

Removing a game removes its history file with its game file; hiding keeps it. The backup takes `library/history/` with the rest of `library/`.

**Counting days.** A session counts toward the day it started (end minus length, in local time), and a merged entry toward the day it ended. A session isn't split across midnight or weeks. Weeks start on `QLocale().firstDayOfWeek()`.

**The statistics** are computed by `PlayHistory::monthStats()`, a pure function over the games' sessions, so it runs on any thread and is tested directly. `Library::monthStats(year, month)` collects the games (hidden ones only when "Hidden games" is on in the filters), reads their histories and runs it on a worker thread, and `monthStatsReady` delivers the map. The page ignores a result for a month it has since left. Everything is for the one month and from history only, so "Before history" time is in none of it. The previous month's figures are for the whole month, or for the same days when the month is the current one, since a part month always looks like a drop against a whole one.

`PlayHistory::yearStats()` does the same for a calendar year, with `Library::yearStats(year)` and `yearStatsReady(year, stats)`. Both share `periodStats()`, which adds up a date range (platforms, the top five games, the tiles' counts, the longest session, the streak and the average session); the streak walks days across month boundaries but counts only days inside the range, so a year's streak never runs in from the year before. The year's comparison is against the previous year, clipped to the same span (1 January to today's date) for the current year. Both maps carry `historyMonths`, every month with any history, which the title picker uses to dim empty months without asking again. The month strip is the picked month's calendar year, January to December, so a clicked bar never moves.

## Tags and art

**Tags** are `[[tag]]` blocks in `library/tags.toml`, each with a name, a color (an index into the theme's tag palette) and optionally what it stands for on IGDB (`genre:<id>`, `theme:<id>`, `mode:<id>`, `keyword:<slug>`). A game's `tags` name them. Names are case-sensitive. A tag only games use, with no block, still shows, in the palette's first color. Renaming or removing a tag rewrites the `tags` key of every game that has it, and nothing else in those files. A new library starts with the default tags from `resources/tags.toml`. A default tag without its own `igdb` list uses the default's by name, which is how lookups suggest tags.

**Art** lives in `art/<id>/<kind>.<extension>`: a hero, a logo, an icon and a cover, in PNG, JPEG or WebP. Setting art copies the image after checking that it loads. An image larger than the app ever shows that kind is scaled down (heroes to 3840 px, logos to 1280 px, covers to 1800 px, icons to 512 px) on the way (`ArtImage::copy()`): SteamGridDB and Steam art can be enormous (a 13471×6421 logo), which costs memory and time at every decode. A logo also loses its transparent margins (pixels under alpha 4 count as empty, for lossy WebP's specks), trimmed before any scaling, so its size and position on the game's page follow what's drawn rather than the padding SteamGridDB and Steam logos often carry; a logo without margins, or without an alpha channel, is copied untouched. The copy goes in under a hidden name first, so a failed copy leaves the old art in place. Art URLs carry the newest file's modification time, so an image replaced under the same name loads again. A PNG also loses its text chunks (`tEXt`, `zTXt`, `iTXt`) on the way: Qt reads them into memory whenever it opens a PNG, even just for its size, and a few Steam logos carry megabytes of compressed metadata that cost hundreds of MB that way. `ArtImage::readHeader()` reads a PNG's size from its `IHDR` chunk itself for the same reason.

**Art that arrives another way** (a file copied in by hand, a restored backup, a folder synced from another machine, a library from before the limit) is shrunk in place all the same, so every file in `art/` ends up within the limits. The original is discarded, as it is for art set through the app. Two steps keep this off the startup path. The scan finds the files: it reads the header of each art file (`ArtImage::readHeader()`, no decoding) and keeps, per game, an `ArtCheck` in the snapshot: the `ArtSet` it checked and the kinds over `ArtImage::maxSide()`, tall images included, or carrying over `ArtImage::kMaxPngText` (64 KB) of PNG text. Reading every header of a 1000-game library takes about 80 ms, so only folders whose `ArtSet` differs from the stored check are read again; an unchanged library costs nothing. A check counts only while its `ArtSet` equals the game's current one, which is why the places that change art by hand needn't update it. A file swapped in with an older time than the folder's newest one goes unnoticed until the folder changes some other way. The checks are cached, and the cache format changed with them, so the first start after the change checks every folder once.

Logos get trimmed the same way, but finding margins means decoding the image, which the scan can't afford. So a check only marks a folder's logo as unchecked (`ArtCheck::trimLogo`), and the queue below decodes it: `ArtImage::copy()` with its `changed` argument writes nothing for a logo with no margin to trim, and the check just settles. Each logo is decoded once per check. That covers a library's existing logos (the cache format changed with `trimLogo`, so the first start after it checks every logo once), hand-copied ones, and, harmlessly, logos the app has just set: any change to a folder's art makes a new check.

The shrinking happens in the hero copy queue, after the first frame, one file at a time on a worker thread (`LibraryStore::shrinkArt()`). For each game, nearest the selected row first, its oversized files and unchecked logo (`LibraryStore::artToShrink()`) are shrunk before its hero copy is made, so the copy is made from the shrunk file and not twice. `ArtImage::copy()` writes the result under a hidden `.<kind>.shrink` name, and `rename(2)` puts it over the original in one step, so a failure leaves the original. Several things hold a shrink back:

- **The game on screen.** A shrink changes the file's time and so the art's URL, which the hero takes for new art and answers by replaying its whole switch, with the picture unchanged. The queue skips the selected game until the selection moves.
- **A read-only library**, as for copying Steam art.
- **A scan or the first load in progress**; the queue tries again when it ends.
- **A file replaced during the shrink.** The shrunk copy is dropped and the replacement stays; the next scan checks it.
- **A file that can't be shrunk** (unreadable, disk full, a read-only folder) stays as it is and isn't tried again until its folder changes. One warning under `lattis.library` covers all of them.

Each shrink is logged at info under `lattis.library` (`art/<id>/<file>: 3479×2250 → 1280×827`).

**Display copies of heroes.** Decoding a hero takes as long as its format makes it, not its width: a 3840 px hero takes up to 140 ms (a progressive JPEG is the worst case), and even a 1920 px PNG takes about 100 ms, which made switching to such a game late and stalled the window. So the list and the hero decode a copy instead, in `~/.cache/lattis/heroes/<id>-<modified>.jpg`, where `<modified>` is the art's `ArtSet::modified`, so replaced art gets a new name. It is always a baseline JPEG at quality 90 (decoding in a few ms; PNG, WebP and progressive JPEG were all slower), because heroes never use transparency: a source with an alpha channel is painted onto black first. Art wider than 2560 px is scaled to 2560 px; narrower art is copied at its own size, never enlarged. Art 2560 px wide or narrower that already is a baseline JPEG gets no copy: it decodes as fast as a copy would, and re-encoding it would only lose quality. `HeroCache::isBaselineJpeg()` tells by the file's header (the first frame header before the first scan: `FF C0` or `FF C1` is baseline, `FF C2` progressive), not by decoding the picture. Copies in the cache made when PNG was allowed (`.png`) are no longer listed and are pruned, so those heroes get a JPEG copy. The original in `art/` is untouched and is what the editor, the art browser and bulk lookup show; only the `heroUrl` that `gameAt()` returns is the copy, and `heroArt` is always the original.

`HeroCache::make()` writes a copy (through a `.partial` name) and `HeroCache::list()` and `prune()` read and clean the folder. `Library` lists the folder once when it is created, so the first frame already uses the copies that exist. After the first frame (`startRefresh()`) it makes the missing ones in the background, one at a time, starting with the games nearest the selected row (`copyHeroesNear()`), and signals only that game's row when a copy is ready. When none are missing and no scan runs, it deletes the copies of art that is gone. A copy that can't be made leaves the original in use and logs once under `lattis.library`; it isn't tried again until the art changes. Everything in `heroes/` can be deleted: it is made again.

## Collections

A collection is a named group of games: hand-picked, kept up to date by saved rules, or both. They are `[[collection]]` blocks in `library/collections.toml`, which doesn't exist until the first one is saved. `Collection` and its functions are in `collection.*`, with no QML or `Library` in them, so tests reach them directly.

```toml
[[collection]]
id = "uc-1a2b"                 # stable; never shown
name = "Couch co-op"
steam_id = "uc-1a2b"           # only on a collection imported from Steam
icon = "rocket"                # optional; the name Icons.qml knows it by, none = bookmarks
pin_rail = 1                   # optional; its place among the rail's pins, from 1, none = not pinned
sort = "rating"                # optional; a collection without sort / group_by keeps the list's current one
sort_descending = true         # written with sort; without sort it is ignored
group_by = "none"              # optional
rules = true                   # present only on a saved-filter collection; the keys below belong to it
platforms = ["switch", "3ds"]   # the game is on one of them
excluded_platforms = ["steam"]  # the game is on none of them
installed_only = true
favorites_only = true
statuses = ["playing", "none"] # `none` is a game without a status
tags = ["Co-op"]
match_all_tags = true
match_any = true               # a game needs one of the sections below, not all of them
steam = ["owned"]              # Steam ownership: owned, family
year_from = 2015               # release year, both ends included; a game with no year (0) is left out while either is set
year_to = 2023
min_rating = 3.5               # 0-5 in half steps; an unrated game (-1) is left out while it is set
play_times = ["never", "2_10h"]  # the list filter's bands (never, under_2h, 2_10h, 10_50h, 50_100h, over_100h)
last_played = "year"           # week, month, year, older or never, as the list filter
achievements = ["completed"]   # not_started, in_progress, completed, none
added = ["switch-mario-kart-8"]
removed = ["switch-metroid-dread"]
```

A game is in a collection when it is in `added`, or the collection has rules, it matches them and it is not in `removed`. `added` wins over `removed`; with no rules only `added` counts. Hidden games are not the collection's business: the list's Hidden filter decides, as for any list. A linked copy (`same_as`) belongs with its group: an id in `added` or `removed` counts for every copy of that game, so the Switch and Wii U copies of a game are in or out together. Rules are checked on each copy on its own platform.

Ids of games that are no longer in the library stay in `added` and `removed`, so a game that comes back returns to its collections. Nothing prunes them.

- `parseCollections()` reads the file. One bad block never stops the rest: a block with no id or a repeated id is skipped, a wrong type or an unknown key is a warning (with a "did you mean" hint), a missing name becomes the id, and rule keys without `rules = true` are ignored with a warning. A `platform = "…"` from an older file reads as a `platforms` list of one (`platforms` wins when a block has both), and the next save of that collection writes the new key and removes the old one. The year, rating, play time, last played and achievements keys are optional, so a file written before them loads unchanged; a year outside 1–9999, a rating outside 0–5, or a value that isn't one of the choices is a warning and is skipped. They are read and written as `[list]`'s `year_from`, `min_rating` and the others are, and `playTimeBucket()` and `playedWithin()` (in `listsettings.*`) are the one place the bands are decided, for the list and for collections. A file that doesn't parse at all is not ok, so the store keeps the last version that loaded and refuses to write over the user's edit, as for every file.
- `matchesFilters(game, conditions, now, achievementState)` (`filtermatcher.*`) is the one test of a game against filter conditions, a pure function over `FilterConditions`. `CollectionRules` is that struct, and `Library::activeFilters()` fills one from the list's filters and picked platforms, leaving Installed to `computeRows()`. A new filter is added there, once. The `excluded…` lists always narrow: a game with any value in one fails, whatever the included lists say. `collections.toml` has them as `excluded_statuses`, `excluded_tags`, `excluded_steam`, `excluded_play_times` and `excluded_achievements`, left out when empty; a deleted tag in `excluded_tags` is ignored and a renamed one is renamed. `matchAny` (`match_any`, left out when false; `Library.matchAny` for the list) turns the AND between sections into an OR over those that have an included value: status, Steam, year, rating, play time, last played, achievements and tags. With none set, every game passes. The platforms (`platforms` and `excludedPlatforms`), Installed, Favorites and the exclusions narrow either way, and `matchAllTags` still covers the included tags only. A rule whose tags are all deleted counts as a section no game meets.
- `CollectionMatcher` is the membership test for many games: it turns `added` and `removed` into sets once, and with a set of known tags it ignores the rule's tags that aren't in it. `isMember(game, collection)` builds one for a single call. A game's achievements aren't on `Game`, so the matcher takes an optional `AchievementState` function (`Library` passes `achievementStateOf()`); without one, and for a Steam game whose count the shared achievements pass hasn't read yet, the state is `none` and only a rule that lists None to earn matches it, as the list's filter does. `Library` therefore starts that pass at startup when any collection has an achievements rule (`collectionsWantAchievements()`, part of `achievementsWanted()`), and runs `updateCollections()` when it ends so the counts and the open collection catch up; until then a Completed collection reads as empty.
- `LibraryStore::setCollection(collection)` adds the block (at the end) or updates it in place, keeping the other blocks and the user's comments: keys the collection doesn't use (rules it lost, an empty `added`) are removed from the block. `removeCollection(id)` removes the block, never a game. `collections()` returns them in file order. They are part of `LibraryContent`, so they are cached (`LibraryCache`) and re-read when the file changes, like `tags.toml`.
- **Undo and backup.** `LibraryUndo` keeps any file under the data dir, so a change to collections records `library/collections.toml` with `keepCopy()` as `movePlatform()` does `platforms.toml`; a file that didn't exist before is removed again by the undo. A library backup takes everything under `library/` except the regenerated reference files, so `collections.toml` is in it.
- Tags a rule names are handled by `Library`, which knows the tags: see "Tags that go away" below.

### Hand-picking

`Library` changes collections through these calls, each one Undo step (`m_undo` keeps `library/collections.toml`, then `commitUndo()` offers the toast, so the toast, Ctrl+Z and the file restore work as for tags):

- `setCollectionMembers(ids, collectionId, member)` puts games in or takes them out. The copies of one game (`groupId` and `linked`) count together, so every id of the group is dropped from the list being edited. Adding drops the games from `removed` and lists in `added` only those the rules don't already match; removing drops them from `added` and, when the collection's rules still match them, adds them to `removed`. So the same call is a hand-picked collection's checkbox and unchecking a rule-based collection, and a game that is already in (or out) changes nothing and offers no Undo.
- `collectionStates(ids)` answers `{collectionId: 1 | 2}` for a selection: 1 when every game is a member (by `added` or by rules), 2 when some are, and no key when none are. The game menu's checks read it.
- `editCollection()` with an empty id makes a collection. The id is `GameId::slug(name)`, or `collection` when the name has no ASCII letters, with `-2`, `-3` for a clash. `collectionNameError(id, name)` is the refusal for an empty name or one another collection has (case aside), which `editCollection()` returns too.
- `setCollectionRailPin(id, pinned)` writes `pin_rail` (a new pin goes last) or removes it; `moveRailPinBefore(id, beforeId)` renumbers the pins (`LibraryStore::setRailPinOrder`, one write), `""` putting it last. `railPins` lists the pinned collections in that order, with the same entries as `collections` (which carry `pinRail`, 0 when not pinned). Deleting a collection takes its key with it, and Undo restores the file.
- A collection open while the rail shows its pin is a place on the rail, so `showPlatform(id)` (`""` = All games) leaves it for that platform; any other open collection is only narrowed, as by `platformFilter`. Pinning the open collection and showing a hidden rail drop the platform filter for the same reason.
- `setCollectionIcon(id, icon)` sets the `icon` key, or removes it for the empty default. Any name is kept as written; `Icons.forCollection()` draws one it doesn't know as the default.
- Renaming keeps the id, so held references and Steam's later import still find it; `deleteCollection(id)` removes the block only, never a game. Deleting the open collection closes it through `updateCollections()`.

### Saved filters

A collection with rules is a saved filter, a fixed scope when opened: its rules are never copied into the filter panel, so the panel's filters only narrow within it. Rules are the filters of the normal view (platforms, Installed, Favorites, status, tags with match all, Steam ownership, release year, minimum rating, play time, last played, achievements, the excluded values and Match any), not search or Hidden.

- `collectionDraft(ids, fromFilters)` is what a new collection's form starts from, in the shape of `collectionDetails()`: `ids` as `added`, and with `fromFilters` the filters now on as rules (the tags that exist, "match all" only with two or more of them, every picked platform, the excluded values and Match any). Match any alone narrows nothing and doesn't count as a filter. No rules are taken while a collection is open (the working filters then narrow that collection, they aren't a view of the library).
- `collectionDetails(id)` is what Edit collection shows: `name`, `enabled` (the collection has rules), `platforms`, `excludedPlatforms`, `installedOnly`, `favoritesOnly`, `statuses`, `tags` (only tags that exist), `matchAllTags`, `steam`, `yearFrom`, `yearTo`, `minRating`, `playTimes`, `lastPlayed`, `achievements`, `excludedStatuses`, `excludedTags`, `excludedSteam`, `excludedPlayTimes`, `excludedAchievements`, `matchAny`, and `added` and `removed` as `{id, title}` (an id no longer in the library shows as itself).
- `editCollection(id, rules, dropAdded, dropRemoved)` writes the dialog's result as one Undo step (an empty `id` creates): `rules` has the same keys, `name` (absent keeps it) plus `enabled` (false removes the rules, leaving `added`), `dropAdded` and `dropRemoved` are the exceptions the user unchecked, `moreAdded` and `moreRemoved` (optional) games ticked in from the library; a game in one of them leaves the other list. Nothing changed means nothing written and no Undo.
- `findGames(search, limit)` returns the visible games matching the words, by title, as `{id, title, platformName}`, for the pickers.
- `countCollectionMatches(id, rules, dropAdded, dropRemoved, moreAdded, moreRemoved)` takes the same arguments and returns how many games the collection would hold if saved so (rules plus exceptions, hidden games not counted, as in the sidebar), without writing anything. It builds a `CollectionMatcher` and makes one pass over the library, so the dialog can call it after each change; a rule whose tags are all deleted matches no game, and a Steam game whose achievements aren't read yet counts as "none". An unknown `id` gives 0; an empty one counts a new collection. `collectionDetails()` answers every tag of the rules in `tags` and `excludedTags` and the ones that no longer exist in `deletedTags`; the dialog marks those "tag deleted", and saving keeps them until the user removes the chip.
- **Tags that go away.** `CollectionMatcher` takes the library's tag names (`Library::matcherOf()`). A rule's tag that isn't one is ignored while another tag of the rule exists. A rule whose tags are all gone matches no game, so a collection never turns into every game when its tag is deleted; the games added by hand still belong. Deleting a tag (`removeTag()`) leaves its name in the rules, so Undo brings the tag and the rule back together, and the dialog shows the name as deleted. `renameTag()` is one step with one Undo record: the tag, its games (`tags.toml` and the game files) and `collections.toml`, where `renameTagInCollections()` rewrites the name in every rule. If a collection can't be written (the file doesn't parse, the disk is full), the rename stands, the call returns that error, and the rule, which then names a tag that is gone, matches nothing until the user undoes the rename. The tag filter follows the rename both ways (Undo renames it back there too).
- **A collection's own view follows every change to it.** `applyCollectionView()` applies the open collection's sort and grouping (`applyView()` does the changes and signals only what differs), and `updateCollections()` calls it whenever the open collection still exists, so Undo of an edit and a hand edit of `collections.toml` change the list too. A collection with no sort or grouping of its own hands the view back to the list's.

### Importing from Steam

Hand-picked and `from-tag-*` collections of a Steam account become collections with `steam_id` set; the file's format and what the parser leaves out are in [steam.md](steam.md#steams-collections). Three calls, all reading the file again each time, so nothing is cached and the dialog never shows a stale list:

- `steamCollectionAccounts()` is `[{id, name}]` for the accounts that have a collections file: the current user first, then the rest of `loginusers.vdf` (the persona name, else the account name). Empty when Steam is off or not found, which is also when the filter panel hides Import from Steam (`steam.found`).
- `readSteamCollections(accountId)` is what the dialog lists: `collections` as `{steamId, name, games, missing, imported}` (`missing`: games not in the library; `imported`: a collection with that `steamId` exists), `dynamic`, `unreadable`, and `error` (empty when fine). Nothing is written.
- `importSteamCollections(accountId, steamIds)` imports the ticked ones as one Undo step, "N collections imported from Steam", offered only when something changed. It answers `error`, `added` and `updated` (`{name, games, missing}` each), `unchanged`, `dynamic`, `unreadable` and `missingApps` (the app ids of games not in the library, sorted). The account must be digits only, as it goes into a path.

A Steam app id becomes the game `steam-<appid>` (`GameId::forSteamApp`). An id outside a Steam app's range (zero or over 2^31, or negative) is read as a non-Steam shortcut's 32-bit app id and matched with a game's `shortcut`. A game that isn't in the library keeps its `steam-<appid>` in `added` (so it joins when it arrives, as for any collection), but an id that can't name a game isn't stored; both count as `missing`. Linked copies need nothing extra: the matcher already treats them as one.

Importing again finds a collection by `steam_id`, never by name: `added` is replaced by Steam's list, so games added in Lattis are lost (the dialog says so), and the name, rules and `removed` stay, so a rename survives and a collection the user gave rules keeps them. A collection already equal to Steam's counts as `unchanged` and writes nothing. A new one gets Steam's name, or "Name (Steam)", "Name (Steam 2)" when the user has one of that name already (an import never overwrites a collection the user made), and an id from `freeCollectionId()`, shared with `makeCollection()`. A collection deleted in Steam stays in Lattis. Steam's favorites are not read anywhere: they don't reach Lattis's Favorites.

### Opening a collection

`Library` shows one collection at a time as a scope on the list. `collections` is `{id, name, count, icon, pinRail}` per collection, A to Z (the title collator), counted over the games the list could show (hidden ones aside; a linked copy counts as the group does); `updateCollections()` rebuilds it with every reload from the store, so counts follow the games. `openCollection(id)` and `closeCollection()` change `collectionId` and `collection` (the open one's map, empty when none); the banner and the empty message read these.

- **Membership.** While one is open `m_matcher` (a `CollectionMatcher`) is checked first in `passesFilters()`, so search, sort, grouping, the platform and every filter work inside it as usual, and a game hidden stays out unless Hidden is on.
- **Held filters.** Opening moves the normal view's filters (Installed, favorites, tags, match all, status, Steam ownership, Hidden) and its platforms into `m_held`, and the working filters start empty with Installed off and the platform All. Opening another collection keeps the first held copy, so the × always returns to the view from before the first. `leaveCollection()` puts them back (a platform that no longer exists is dropped; `setRailHidden(false)` clears several held ones, as it does the working ones). `listSettings()` returns the held copy while one is open, so `saveListSettings()` never writes a collection's filters into `[list]`; `applyListSettings()` (the watched file) sends the file's filters to the held copy and leaves the working ones. Renaming or deleting a tag updates the held tag filter too.
- **Inside a collection** `filtersActive` treats Installed *on* as the filter, and `clearFilters()` returns to Installed off with the rest cleared, so Clear filters gives the collection's full list. `closeCollection()` leaves, and so does `showPlatform()` for a pinned collection (see Collections), which puts the picked platform in the held copy first. `showFiltered()` (a number on the overview) leaves first, so its list covers the whole library.
- **Own sort and grouping.** `applyCollectionView()` (on open, and when `editCollection()` changes the open one) applies the collection's `sort`, `sort_descending` and `group_by`, each only when set; unset ones inherit the current value. A collection's `group_by` applies to both views; without one (Keep current), each view keeps its own. `m_viewOverridden` says a collection set any, and then the held list's `sort`, `descending`, `groupBy` and `gridGroupBy` are the ones `leaveCollection()` puts back, `listSettings()` saves and `applyListSettings()` updates, so a collection's view never reaches `[list]`. Changing the sort inside such a collection lasts until it closes. In a collection that sets neither, changes are saved as always.
- **Kept across restarts.** `view-<key>.json` gains `collection` and `tagsOpen`; `platforms` are the held ones while one is open (a restart opens the collection on All, as opening did, and the × brings them back). A collection that is gone when the library has loaded is dropped; one deleted while open closes the view (`updateCollections()` leaves without rebuilding, as the reload builds the rows next).
- `tagsOpen` is whether the filter panel's Tags section is open (open by default; a saved state without the key counts as open); it is saved with the view state.
- `savesUnfolded` is whether the Library overview's Save backups card was left unfolded (folded by default); it is saved with the view state, and the card opens it again at once when there is something to list.

## Uninstalling

Uninstalling a Proton or Linux game deletes real folders, so `Uninstall::refusal()` (in [core](core.md#removing-folders)) checks every folder first, and again just before it goes. It refuses:

- a link,
- `/`, the home folder and its Desktop, Documents, Downloads…,
- a Steam library folder or one holding it, and Steam's own folders,
- the data dir or a folder holding it,
- a folder holding another game's files, or another Proton game's chosen prefix (or its `pfx`, `drive_c` or `users`),
- Flatpak's user and system folders, anything in them (`exports/` too, which a game added by its exported launcher script has as `install_dir`) and anything holding them,
- anything not below the home folder or a Steam library, except a game's own chosen prefix that passed the checks below.

Folders go to the trash. Where there's no trash for a folder (another drive, say), the dialog asks before deleting it for good. Every folder is asked first (`Uninstall::systemCanTrash()`: the trash in the data folder's file system takes anything there, another file system needs a writable root), and if any one has no trash the answer is `trashless` with all of them and nothing has been moved; then the folders go, then the game. A folder that is already gone counts as done when the call is repeated. Afterwards the game is kept in the list as "not installed", kept hidden, or removed along with its shortcut. A Proton game's Wine prefix (its saves) can also go on its own, which resets the game. The folder sizes the dialog shows are added up in the background, since a prefix alone is some 750 MB of small files.

**A game installed inside its prefix** (an installer's default folder under `drive_c`) shows the same folder as both Game files and Wine prefix, with the hint that they go together. With both ticked only the prefix is trashed (`uninstallProtonGame()` drops the files' folder from the list when `PrefixCheck::within(dir, prefix)`), so nothing is trashed twice.

**A prefix** is `compatdata/<shortcut>`, or the game's [chosen folder](#a-chosen-prefix-folder), which may be another launcher's or hold anything. `prefixRemovalRefusal()` says why one stays, worded to follow "It stays: ", in this order:

1. The folder isn't there to look at.
2. Another game uses it ([Sharing a prefix](#sharing-a-prefix)); for a chosen folder, also a mod manager.
3. A chosen folder inside another game's prefix.
4. `Uninstall::refusal()`. For a chosen folder `Places::ownPrefix` lifts only the home-and-libraries rule, and the other games' files include mod managers' programs, Epic games and ROMs.
5. For a chosen folder, `PrefixCheck::removalRefusal()`: no `pfx/drive_c`, or a top-level entry that isn't Proton's. Proton's are `config_info`, `gstreamer-1.0/` and `shadercache/` (umu adds them beside `pfx/` too), `pfx/`, `pfx.lock`, `tracked_files`, `upscaler_files` (GE-Proton) and `version`. Where `pfx` is a link to the folder itself (umu, and a Wine prefix linked for Proton) a Wine prefix's own are too: `.update-timestamp`, `creation_sync_guard`, `dosdevices/`, `drive_c/`, `installed_games`, `system.reg`, `system.reg.old`, `user.reg`, `userdef.reg` and `winetricks.log`. A name must be the kind listed, and no link but `pfx` counts.

It runs when the dialog opens, when Uninstall is pressed, and again with nothing between it and the deletion. No prefix is deleted while a move runs, and a chosen folder only when the path the dialog showed is still the game's. Deleting a chosen folder leaves Steam's `compatdata/<shortcut>` alone and removes `prefix_made`. A kept game keeps its `prefix_dir`, and a game removed without its shortcut leaves the shortcut pointing at the deleted folder. The files and the prefix are separate choices, but each takes whatever is inside its folder: the install folder the game's own prefix, and the prefix a game installed in it.

## Format versions

`library/library.toml` holds the library's format version and its id. `LibraryVersion::prepare()` runs before anything reads the library:

- A library without `library.toml` (a new data dir, or one made by hand) gets one, at the current version. A new library also gets the default tags, and in the app `setup = "pending"`, which holds back the ROM scan and the Steam import until the first-start setup ends (`finishSetup()`). Emulators are still looked for, at the start and on `scanNow()`, so the guide sees what is installed.
- An older library is copied to `library/backup-v<old>/` and upgraded one version at a time. If a step fails, it stops there and the library opens read-only. There are no upgrades yet (`upgrades()`).
- A newer library, such as a backup from a newer version, opens read-only, since saving could damage a format this copy doesn't understand.
- A library without an id gets one. The id tells this library from an earlier one at the same path, which the Steam sync record relies on.

## Files

| File | Contents |
|---|---|
| `library.*` | `Library`: the list model and QML singleton |
| `gridlines.*` | `GridLines`: `Library`'s rows as a grid's lines, headers spanning the width ([Grid lines](#grid-lines)) |
| `librarystore.*` | `LibraryStore`: scanning, writing, watching, the cache; `scanLibrary()` |
| `libraryundo.*` | `LibraryUndo`: recent changes' files, kept to put back |
| `librarycache.*` | `LibrarySnapshot`, the binary cache, file change detection |
| `offereddefaults.*` | `OfferedDefaults::apply()`, `bootstrap()`: default platforms and emulators added after a `platforms.toml` was written |
| `collection.*` | `Collection`: `collections.toml` parsing, the keys to write, `CollectionMatcher` and `isMember()` |
| `filtermatcher.*` | `FilterConditions` and `matchesFilters()`, shared by the list and collections |
| `libraryfiles.*` | Parsers for `library.toml`, `platforms.toml`, `tags.toml`, `steam.toml`, `heroic.toml`, ROM indexes; programs' files; `buildLibrary()` |
| `steamwebmerge.*` | `SteamWebMerge::merge()`: the Web API's cache into the `steam.toml` entries |
| `heroicmerge.*` | `HeroicMerge::merge()`: Heroic's games into the `heroic.toml` entries, and which are installed or gone |
| `gamefile.*` | The game file: `GameFields` (the key table), parsing, validation, formatting |
| `gameprefix.*` | `GamePrefix`: a game's Wine prefix folder and its layout |
| `prefixcheck.*` | `PrefixCheck`: whether a folder can be a prefix, making it, linking a Wine prefix for Proton |
| `prefixmove.*` | `PrefixMove`: moving or copying a prefix folder |
| `prefixmovejob.*` | `PrefixMoveJob`: one move or copy at a time, off the main thread, with its progress |
| `prefixbatch.*` | `PrefixBatch`: measuring and moving several games' prefixes, one after another |
| `winlnk.*` | `WinLnk`: reading a Windows `.lnk` shortcut (target, working folder, arguments) |
| `installerfind.*` | `InstallerFind`: the programs an installer left in a prefix, ranked: shortcut targets, then new programs |
| `peicon.*` | `PeIcon::load()`: the icon in a Windows program's resources |
| `libraryprefix.cpp` | `Library`'s methods for choosing, moving and copying a prefix |
| `modmanagers.*` | `ModManager`: parsing and formatting `mod-managers/<id>.toml`, and which linked games are missing |
| `managericon.*` | a manager's icon: the largest image of a Windows program's first icon group (a small PE resource reader, no external tool), or the icon of the `.desktop` entry whose `Exec` starts the program (path, command or Flatpak id); cached as PNG under `<cache>/mod-manager-icons/<id>-<hash of the program>.png`, with a `.none` marker for an hour when there is none. `hasDesktop()` tells whether any entry launches a program; `Library::addModManager` uses it to decide whether an AppImage manager needs `DesktopEntry::make` (run off the UI thread, id `mod-manager-<id>`), and `uninstallModManager` calls `DesktopEntry::removeById`. Its `.desktop` parser (`parseDesktop()`: `Name`, `Icon`, `Exec`, `TryExec`, `Categories`, `NoDisplay`/`Hidden`), `resolveIcon()` and `loadIcon()` are also what the installed apps are read with |
| `installedapps.*` | `InstalledApps`: the Flatpaks and AppImages on the computer, a Flatpak's exported launcher, a title from an AppImage's file name |
| `game.h` | `Game`: a game as the UI shows it |
| `emulators.*` | Emulator presets, `emulators.toml`, the merge, detection, Flatpak permissions |
| `emulatorscreenshots.*` | An emulator's screenshots of a game, or of all its games in one pass; ROM info kept for the session |
| `mediafolders.*` | The pictures and videos in a game's own media folders |
| `videothumbnails.*` | Thumbnails and lengths of plain video files: the cache and the maker (Qt Multimedia) |
| `romscan.*` | ROM file names, the ROM index update, the folder scan, "+"'s inspection of a ROM |
| `romfoldermatch.*` | Matching folder names to platforms |
| `listsettings.*` | `[list]` in `settings.toml` |
| `artimage.*` | Copying art, shrinking it when too large |
| `herocache.*` | The display copies of heroes in the cache: their names, making, listing and pruning, and the baseline JPEG check |
| `playhistory.*` | Play history: the session files, the Steam diff and its seen totals and times, `explain()`, a game's summary, the month statistics |
| `devicesync.*` | Sync with other devices (core): `[sync]` settings, the device id and name, the shared folder's files, publishing a Steam game's sessions and reading the others' |
| `libraryversion.*` | The format version check and upgrades |
| `lookupgame.h` | What "Look up missing info" needs to know about a game |

The parsing and merging files (`libraryfiles`, `gamefile`, `emulators` apart from detection, `romscan`'s name handling, `romfoldermatch`, `listsettings`) are pure functions: bytes or names in, values and warnings out. They run on any thread and are tested directly. Warnings read `<file>:<line>: …`.

## QML reference

Everything QML uses from `Library`. Methods that change something return an error message to show, or `""` when it worked. Paths from QML may be `file:` URLs from a FileDialog.

### Properties

**The list**

| Property | |
|---|---|
| `platformFilter`, `onlyPlatform`, `search` | The picked platforms (empty is All; the rail picks one, the filter panel's list shows while the rail is hidden), the picked one when there is exactly one (`""` otherwise, which is what the rail marks as selected), and the search text. `Services` passes `[general] rail_hidden` to `setRailHidden()`: showing the rail with several picked goes back to All |
| `collections`, `railPins`, `collectionId`, `collection` | The collections (`{id, name, count, icon, pinRail}`, A to Z), the ones pinned to the rail in its order, the open one's id (`""` when none) and its map. `openCollection(id)` opens one (replacing an open one), `closeCollection()` leaves it with the old filters and platform back, and `showPlatform(id)` is what the rail and its shortcuts call (see Collections). `tagsOpen` is the filter panel's Tags section, open or collapsed; `matchesSearch(text, search)` is the game search's matching (case, accents and punctuation folded, every word) for any text, which the panel's tag search uses |
| `groupBy` | `"platform"`, `"status"`, `"year"`, `"rating"`, `"last_played"`, `"collection"` or `"none"`: the grouping of the view showing, the list's (`group_by`) or, while `gridView` is on, the grid's (`grid_group_by`). Setting it changes and saves that view's value only, so the filter panel binds to it alone |
| `gridView` | The Grid view is showing; not saved. `Main.qml` sets it. Switching it rebuilds the rows only when the two views group differently |
| `setNewDays(days)` | `[library] new_days`, set by `Services` at start and whenever `General::overviewChanged` fires. It feeds the `isNew` role (the grid's New badge) and the overview's `isNew`, so both follow the Settings → Library row; 0 = nothing is new |
| `sort`, `sortDescending` | `"title"`, `"last_played"`, `"play_time"`, `"rating"`, `"year"`, `"achievements"`, `"added"`, `"size"` or `"platform"`. Choosing an order sets its usual direction: A to Z (title, platform), otherwise the high end first (most recent, most played, highest, newest, most complete, largest) |
| `installedOnly`, `favoritesOnly`, `tagFilter`, `tagMatchAll`, `statusFilter`, `showHidden` | The filters. `statusFilter` takes the ids from `statuses`, with `"none"` for games without a status |
| `excludedStatuses`, `excludedSteam`, `excludedTags`, `excludedPlayTimes`, `excludedAchievements`, `setFilterState(kind, value, state)` | The values left out. `setFilterState` moves one value of `"status"`, `"steam"`, `"tag"`, `"playTime"` or `"achievement"` to `FilterOff`, `FilterIncluded` or `FilterExcluded`, in one rebuild and one save |
| `steamFilter` | `"owned"`, `"family"` or `""`: only the games of that Steam ownership. Session only; counts as an active filter, and Clear filters resets it. `steam` has `familyGames`, `ownedGames` and `wholeLibrary` for the panel |
| `showSortValue` | Whether the rows show what they're sorted by (last played, play time, rating, year, `4/50` achievements, date added, size; not title or platform); saved as `show_sort_value`. The theme's `list.show_sort_value` can turn it off too |
| `filtersActive` | A filter differs from its default |
| `notInstalledHidden` | How many games `installedOnly` is leaving out right now |

**The library**

| Property | |
|---|---|
| `loading` | First start without a cache: the list is empty until the first scan ends |
| `scanning` | A scan is running or queued |
| `readOnly`, `readOnlyNotice` | The library is never written, and why |
| `setupPending` | The first-start setup is open |
| `gameCount` | Games in the library, hidden ones aside |
| `problems` | Warnings from reading the library, shown on Settings → Library; in [`Problems`](core.md#problems) as `library`, beside the writes that failed |
| `platforms` | `{id, name, icon}` for each platform with games, in rail order |
| `gameCounts` | `{id, name, count}` per platform, hidden games aside (the setup's Done step) |
| `statuses` | `{id, name, games}` per status, `"none"` last |
| `yearFrom`, `yearTo`, `minRating`, `playTimeFilter`, `lastPlayedFilter`, `achievementFilter` | The advanced filters (`moreOpen` is the filter panel's wider column, saved but not a filter). `yearFrom`/`yearTo` 0 = no bound; a set bound leaves out games with no year. `minRating` is 0–5 in half steps, -1 = off; a set one leaves out unrated games (0 keeps every rated one). `playTimeFilter` takes `never`, `under_2h`, `2_10h`, `10_50h`, `50_100h`, `over_100h`, read from a linked group's total. `lastPlayedFilter` is one of `week`, `month`, `year` (these nest, counted in 24-hour days: under 7, 30, 365) or `older` (365 days or more); a game never played matches none, and it reads the group's last play. `achievementFilter` takes `not_started`, `in_progress`, `completed`, `none`. Clear filters turns them all off |
| `playTimeChoices`, `achievementChoices` | `{id, name, games}` per choice, shown games only |
| `yearHistogram`, `gamesWithoutYear` | `{year, games}` for every year from the first to the last with a game (empty years 0), and the games with no year |
| `ratingHistogram`, `gamesWithoutRating` | `{rating, games}` for the eleven half steps 0 to 5 (a rating counts in the half step at or below it, as `minRating` reads it), and the unrated games |
| `tags` | `{name, color, games, listed}`: tags.toml's in file order, then those only games use |
| `missingDefaultTags` | Default tags the library has no tag for |
| `hiddenGames` | `{id, title, platformName}`, by title |
| `ignoredRoms` | `{platform, platformName, path}`: the files removed from the library |
| `removedGames` | every removed game, ROMs and store games, for Settings → Library's Removed games: `{kind: "rom"\|"store", platform, platformName, key, title}`; `key` is the ROM's path or the store id, `title` the file name for a ROM |
| `emulators` | Every emulator, for Settings → Emulators (below) |
| `platformSettings` | Every platform, for Settings → Platforms (below) |
| `steam` | Settings → Steam and Settings → Proton (below) |
| `steamWaiting` | Games with edits waiting for Steam (below) |
| `prefixMove` | The `PrefixMoveJob` that moves or copies a prefix ([Moving a prefix](#moving-a-prefix)) |
| `prefixBatch` | The `PrefixBatch` that moves every prefix to the default folder ([Moving every prefix](#moving-every-prefix)) |
| `heroicWaiting` | Epic games with edits waiting for Heroic to close: `id`, `title`, `changes` |
| `download` | The game downloading now, for the download bar: `gameId`, `name`, `icon`, `state` (`"downloading"` or `"paused"`), `percent` (`-1` unknown), `installing`, `epic` and, for an Epic game, its `appName`; empty when none. Steam runs one download at a time: the running game, else the first paused one in library order. Steam's comes first; without one the bar shows the Epic game whose Legendary job runs (`LegendaryJobs` runs one at a time). `setEpicJobs(jobs)` (`GameRunner` calls it with `LegendaryJobs::jobs()` on every change) sets an installed Epic game with a running update job to `Downloading` with the job's percentage and one with a queued job to `Queued` (`"queued"`, chip text "Queued"); a game whose job left goes back to `Waiting`, and the scan corrects that when the update finished. `downloadChanged` is emitted only when the map changes |

### Roles

`isHeader`, `gameId`, `title` (a header's is its group's name), `platform`, `group` (the platform or status id that `toggleGroup()` takes), `count`, `collapsed`, `installed`, `hue`, `iconUrl`, `coverUrl`, `favorite`, `hidden`, `sortValue` (what the list is sorted by, as shown on the row: "3 days ago", "12 h"), `isNew` (added within `newDays` days, never played; the grid shows the New badge from it when sorted by date added).

### List navigation

| Method | |
|---|---|
| `toggleGroup(group)` | Collapses or expands a group |
| `nextGameRow(from, step)` | The next game row up or down, skipping headers |
| `nextGroupRow(from, step)` | The first game of the next group, or the start of this group and then the previous one |
| `collapseGroupAt(row)` | Collapses the game's group; returns the row to select next, or −1 if none is left |
| `expandGroupNear(row)` | Expands the nearest collapsed group below (else above); returns its first game's row |
| `expandToGame(id)` | Returns the game's row, first expanding the collapsed group that holds it; -1 when the filters leave it out |
| `rowOfGame(id, group = "")`, `rowsOfGame(id)`, `groupAt(row)`, `setCurrentRow(row)` | A row is a group plus a game, so a game listed in several groups has a row in each (its row key is `@<id>\x1f<group>`, which the animated row changes compare). `rowOfGame` finds the copy in `group`, else the current row's copy (the list and grid call `setCurrentRow` as their current index moves, so a rebuild stays on the copy the user is on), else the first; `rowsOfGame` lists every copy, which is what a change to a game's data (the hero copy's `dataChanged`) must reach. Grouping by collection lists a game once in each collection it is in, so it has several rows there; the group of "No collection" is keyed `\x1fnone`, which no collection id can be, and a header counts its own rows while `gameCount` counts each game once |
| `gameIdAt(row)`, `gameAt(row)` | `gameAt()`'s `heroUrl` is the display copy when there is one and `heroArt` the original art; `addedText` is the date added (`Game::added`) in the short date format |
| `copyHeroesNear(row)` | The game on `row` is the one whose neighbors get their hero copies first; the game list calls it when the selection changes |
| `clearFilters()` | Every filter back to its default; the search, platform and sort stay |

### Games

| Method | |
|---|---|
| `gameForEditing(id)` | Everything the game editor shows (below) |
| `saveGame(id, values)` | Saves the editor's changed keys in one write. A new `rom` points the game at that file, merging in another game that already has it |
| `setGameValue(id, key, value)` | Saves one key |
| `inspectRom(file)` | What "+" makes of a picked file (below) |
| `romNameFilters()` | The "+" file picker's filters |
| `addGame(file, platform, title, values, art)` | Adds a game; returns `{id, error, existing}`. `values.flatpak` makes a Flatpak game (no file) |
| `installedApps()` | The [installed apps](#steam-proton-and-linux-games) as `{kind: "flatpak"/"appimage", id (app id or file), title, detail, icon, iconUrl, game, existing}` |
| `inspectFlatpak(appId)` | `inspectRom()`'s map for a Flatpak app, with `linux`, `flatpak` and `icon` |
| `flatpakScope(appId)` | Where the app is installed: `"user"` (also when a system-wide copy lies under it), `"system"` or `""` |
| `appIconArt(file)` | An app's icon as an art source: the file itself, or a PNG rendered from it under `<cache>/app-icons/` |
| `locateProgram(id, file)` | Points a Proton game at its program again |
| `setArt(id, kind, file)`, `removeArt(id, kind)` | Removing a kind Steam has also stops the import copying it back |
| `removeGame(id, wipe)` | Hides a game. With `wipe`, an indexed game also forgets everything but where its ROM is, and any other game (Proton, Linux, Flatpak and added ones too: their own files are never touched) is deleted; a scanned ROM, a Steam game and an Epic game are deleted and put on the removed list so a scan or sync skips them; a wipe offers an Undo |
| `restoreRemovedGame(platform, key)` | Puts a game from `removedGames` back: a ROM is found by the next scan, a store game by the next sync |
| `beginEditUndo(id)`, `discardEditUndo()`, `undo(token)` | The editor's Undo around a Save; putting that token's change back (see Undo) |
| `setGamesValue(ids, key, value)` | One key on many games (`hidden`, `favorite`, `emulator`) in one store batch: one reload and one Undo ("4 games hidden"). Returns the errors joined, or `""` |
| `collectionStates(ids)`, `setCollectionMembers(ids, collectionId, member)`, `deleteCollection(id)`, `setCollectionIcon(id, icon)`, `setCollectionRailPin(id, pinned)`, `moveRailPinBefore(id, beforeId)` | Hand-picking (see Collections): a selection's membership per collection, adding or removing games (a rule-based collection gets an exception in `removed`), deleting a collection. `collectionDraft(ids, fromFilters)`, `collectionDetails(id)`, `collectionNameError(id, name)` and `editCollection(id, rules, dropAdded, dropRemoved)` (making, renaming and editing) are the saved filters (see Saved filters). Each offers an Undo; they return an error text, empty on success |
| `retagGames(ids, add, remove)` | Adds and removes tags on many games the same way; a tag already there or absent is left alone |
| `unhideGame(id)` | |
| `uninstallChoices(id)` | The uninstall dialog (below) |
| `sameGameCandidates(id)` | The games that may be another copy of this one, for the game menu's **Same game as**: those with the same IGDB id or the same folded title, not already in its group; `[{id, title, platformName}]` |
| `linkCopy(id, other)`, `unlinkCopy(id)` | Writes or clears `same_as` through `editGames`, so both offer an Undo. Linking joins `other`'s group (its main copy), and linking from a game that is in a group joins `other` to that group instead; `other` already in a different group is refused with a message naming it ("unlink it first"); two unlinked games make the Steam one the main copy when only one of them is Steam's. Unlinking the main copy unlinks the whole group |
| `copyRows(id)`, `copyRow(id)` | The Copies tab's data. `copyRows` gives `copies` (the group, this game first, then the others by platform name; empty when it isn't linked), `self` and the combined `totalPlayTimeText` and `totalLastPlayedText`; `copyRow` is one game's row (title, platform, cover, `main`, `hidden`, `notInstalled`, `playTimeText`, `lastPlayedText`) |
| `setMainCopy(id)` | Makes `id` the main copy: every copy of its group gets `same_as = id` and `id` none; the statistics and Most played follow |
| `applyCopyChanges(gameId, changes)` | The Copies tab's Save: `changes` is a list of `{op, id}` with `op` `link` (joins `id` to `gameId`'s group), `unlink` or `main`. Planned first (`planCopyChanges`, nothing written on an error) and written as one `editGames` (`writeCopyPlan`), so one Undo reverts them all. Returns an error text, empty on success |
| `historyFor(id)` | A game's play history for its popup (below); read from its file when asked, or its copies' files for a linked game |
| `pageHistory(id)` | The game page's history fields (below); a long history comes later through `pageHistoryReady(id, played)` |
| `achievements(id)` | A Steam game's achievements on a worker thread; `achievementsReady(id, list)` has them unlocked first (newest first), then locked, hidden ones last. Every item has `apiName`, `name`, `description`, `hidden`, `unlocked`, `time` and `icon` (a URL); none for a game that isn't Steam's (see [steam](steam.md#achievements)) |
| `media(id)` | A Steam game's clips and screenshots, or a ROM game's emulator screenshots, plus the files in the game's own media folders, on a worker thread, for the game and every copy linked to it (`same_as`), merged and deduplicated by item `id`; `mediaReady(id, items)` has them in one list, newest first. Every item has `kind` (`clip`, `screenshot` or `video`), `id`, `folder`, `thumbnail` and `time`; a clip adds `videoDir`, `durationMs` and `length`, a screenshot `image`, a video `file` and `length` (see [Media folders](#media-folders) and [steam](steam.md#clips-and-screenshots)). `mediaLimited(id)` is emitted when the folders held more than the limit |
| `setMediaFavorite(path, on)` (returns an error text or `""`), `isMediaFavorite(path)`, `mediaFavoriteRevision`, `mediaFavoriteChanged(path, on)` | A clip's or screenshot's favorite mark, kept as a set of paths in `library/media.toml` (`MediaFavorites::read`/`write` in `mediafavorites.*`: `~` for the home folder, written with `writeAtomically`, a missing file is an empty set; one that can't be read is a `Parsed` failure, and `setMediaFavorite` then returns its message (QML shows it as a toast) and writes nothing; an entry for a file that is gone stays harmlessly). The set is read once, on the first `media()` or `allMedia()` worker run, and `isMediaFavorite` is false before that. `setMediaFavorite` changes it, writes the file on a worker thread and emits the signal; QML binds `isMediaFavorite(path)` together with `mediaFavoriteRevision` so tiles, the viewer and the menu follow without a list being rebuilt. A path, not the item `id`, so a rename, a relink (`same_as`) or a media folder change keeps the mark. The library backup takes the file with the rest of `library/` |
| `videoThumbnailReady(file, thumbnail, length)` | Signal: a video item's thumbnail was made (or failed: `thumbnail` is ""); `file` is the item's `file` URL. `media()` and `allMedia()` queue every video without one |
| `showSteamMediaFolder(id)` | Opens the folder Steam keeps the game's screenshots in, else its recordings folder; false when it couldn't |
| `allMedia()` | Every game's clips and screenshots, for the Gallery, on a worker thread; `allMediaReady(batch, done)` delivers them in batches: Steam's first (one `SteamMedia::listAll` pass, each app ID mapped to its library game; apps the library doesn't have are left out), then each emulator's (one `EmulatorScreenshots::listAll` pass over its games), and a last, usually empty, batch with `done` true. Items are those of `media()` plus `gameId`. Hidden games are included; the page filters them. Calling it again drops what an earlier call still had to deliver |
| `mediaGames(ids)` | Those of the given games `allMedia()`'s items can belong to, for the Gallery: a map from game id to `{title, platform, platformName, platformIcon}`, without the hidden games unless the library shows them, and only for an id that is its group's `mediaKey()`. The Gallery asks for the ids its batches name, as listing the whole library took ~50 ms on a large one |
| `mediaKey(id)` | The id a game's media lists under in the Gallery: the game itself, or for linked copies the main copy (the first shown copy when that one is hidden); `allMedia()` gives every item that `gameId` and drops a file two copies both reach |
| `prepareClip(token, videoDir, ffmpeg)`, `discardClip(path)` | Joins a clip into a temp MP4 for the viewer; `clipPrepared(token, path, error)` answers. `discardClip` deletes it |
| `showClipFolder(folder)` | Opens a clip's folder in the file manager; false when it couldn't |
| `playTime(minutes, format)` | Play time as text in a `[game_page] play_time_format`: `hours` ("206.7 hours") or `hours_minutes` ("206h 42m", "45m"); `""` for none |
| `monthStats(year, month)` | Starts the month's statistics on a worker thread; `monthStatsReady(year, month, stats)` has the map (below) |
| `yearStats(year)` | The same for a calendar year; `yearStatsReady(year, stats)` has the map (below) |
| `deleteSession(id, end)` | Deletes the session ending at `end` (ISO text); returns `{error, session}`, and `session` goes back to `restoreSession()` for the Undo |
| `restoreSession(id, session)` | Puts a deleted session back; returns an error message or `""` |
| `addSession(id, startIso, minutes)` | Adds a session by hand (`manual = true`); returns `{error, session, overlaps}`, and `session` goes to `deleteSession()` for the Undo |
| `emulatorChoices(platform)` | `{choices: [{id, name, installed, args}], defaultEmulator}` |
| `igdbPlatformIds(platform)` | The IGDB platforms a lookup searches; empty for every platform |
| `steamPresetOn(options, preset)`, `setSteamPreset(options, preset, on)` | The Launch card's preset check boxes |

### Settings pages

| Method | |
|---|---|
| `writtenValue(where, id, key)` | A value as the file holds it now, read on the spot (the lists above catch up a moment after a write): `where` is `platform` or `emulator` (`id` names the block), else a section of `settings.toml`; undefined where the file has none |
| `setPlatformValue(id, key, value)` | `name`, `icon`, `emulators`, `rom_folders` or `in_rail` (`false` is written; `true`, the default, removes the key) |
| `addPlatform(name, id)`, `removePlatform(id)`, `movePlatform(id, step)`, `movePlatformBefore(id, beforeId)`, `platformIdFor(name)` | A removed platform's games stay, under its id. `movePlatformBefore` (an empty or unknown `beforeId` means last) is what a drag writes; a platform only its games define gets its block, named after its id, as Define writes it. Both offer an Undo |
| `matchRomFolders(parentPath)` | "Find from one folder" (below) |
| `missingRomFolder(problem)` | `{platform, name, folder}` when that line of `problems` says a platform's ROM folder isn't found, else empty; the problems list's delete button. The platform at the line the problem names, or the first missing that folder when the line is out of date (moving platforms doesn't rescan) |
| `setEmulatorValue(id, key, value)` | `path`, `args`, `screenshot_folders` or `saves` (an empty list means none; `undefined` goes back to the built-in folders; `saves` is a list written as the `native` and `flatpak` entries of the `saves` table, its `portable` entry kept); for a user emulator also `name`, `platforms`, `flatpak`, `extensions` or `command` |
| `addEmulator(name, startFrom, id)`, `removeEmulator(id)`, `emulatorIdFor(name)` | `startFrom` is a preset's id, or empty for a blank emulator; removing takes it off every platform |
| `pinnedGames(emulatorId)` | How many games are pinned to it, for the remove confirmation |
| `emulatorsFile()`, `platformsFile()` | The file's path, created if missing so it can be opened |
| `scanNow()` | Scans the ROM folders and looks for emulators again; during the first-start setup it only looks for emulators (the guide calls it after an install) |
| `addTag`, `addDefaultTags`, `setTagColor`, `renameTag`, `removeTag` | |
| `nextTagColor(paletteSize)` | The first palette color no tag uses |
| `igdbTags(facets, has)` | The tags that fit a game with these IGDB genres, themes and keywords |
| `umuChoices()` | What Run with offers the editor, once per game it shows: the Proton versions umu can use (`Umu::versions()`), why umu can't run (`Umu::missingText()` when `umu-run` isn't on `PATH`), whether Steam is there, and `[steam] default_run_with` |
| `setSteamValue(key, value)` | `enabled`, `path`, `user`, `default_presets`, `default_proton_presets`, `default_linux_presets`, `default_proton`, `default_run_with` (`steam` or `umu`), `prefix_folder` (checked and made first; see [a chosen prefix folder](#a-chosen-prefix-folder)) or `install_folder` (a full path to a folder or nothing yet; not made; see [the game file of an installing game](#the-game-file-of-an-installing-game)) |
| `setHeroicValue(key, value)` | `enabled`, `path`, `whole_library`, `check_updates`, `default_presets` (Epic's ticked presets) or the install keys; a default removes the key. `Library.heroic` is what the page shows: `enabled`, `path`, `wholeLibrary`, `found`, `programFound`, `flatpak`, `root`, `shownRoot`, `games`, `installed`, `scanInstalled`, `scanOwned`, `status`, `problem`. `games` and `installed` count the library; `scanInstalled` and `scanOwned` count the scan, which is what Finish brings in while the setup holds the merge back |
| `steamShortcuts()`, `addSteamShortcuts(appIds)` | "Add existing shortcuts" |
| `setPresetForAll(platform, preset, on)`, `setPresetForGames(platform, preset, ids, on)` | The Launch presets page's games popover: `platform` is `steam`, `proton`, `linux` (launch options in the game file) or `epic` (Heroic's settings through `queueHeroicEdits`) |
| `presetUsage()`, `presetGames(platform, preset)` | The page's chips (`{totals, on}`: games per platform, games with each preset on) and the popover's rows (`id`, `title`, `on`); they read each Epic game's settings |
| `undoSteamEdits(id)`, `undoAllSteamEdits()` | Drops edits waiting for Steam |
| `undoWaitingEdits(steamIds, heroicIds)` | Drops the edits of those `steamWaiting` ids and `heroicWaiting` games, Steam's in one batch; Heroic's files are untouched; the first error |
| `finishSetup()` | Ends the first-start setup and brings the games in |
| `checkPrefix()`, `prefixInfo()`, `prefixQuestion()`, `movePrefix()` and the other prefix methods | See [A chosen prefix folder](#a-chosen-prefix-folder) |

### Map shapes

`gameForEditing(id)`, empty if the game isn't shown:

```
id, title, platform, platformName, platformIcon, description,
year            0 = none
rating          -1 = none
ratingSource    "igdb" when a lookup set the rating, else ""
favorite, hidden, hasArt, installed, playMinutes
tags            [{name, color}]
art             {hero, logo, icon, cover} URLs
emulator        the pinned id, or ""
emulators, defaultEmulator   as emulatorChoices()
args
rom, romKey     a ROM game; its ROM is the file's `rom` (added with "+")
romPath         absolute, "" while not found
romWritten      `rom` as written
removeDeletes   wiping it deletes its file
igdb, steamgriddb   the matched ids: 0 = not there, -1 = not looked up
steamAppId      Steam games, else 0
steamApp        other games: the `steam_app` IGDB found, else 0 (Steam games: 0)
mediaFolders    the file's `media_folders` as written (list); Save writes ones in the home folder with ~
flatpak         a Flatpak game's app id, else ""
flatpakScope    `flatpakScope(flatpak)`
savePaths       the file's `save_paths` as written (list, `save_folder` first); Save writes ones in the home folder with ~ and drops `save_folder`; savesGame, the file's `saves_game` (the manifest name chosen for automatic save backups)
Steam and Proton games:
  launchOptions, proton, pendingEdits, installPath
  protonTools   [{name, displayName}]
  protonDefault Steam's default tool's display name
  steamPresets  [{id, name, adds}]
  prefixDir     a Proton game's `prefix_dir` as written, "" for Steam's folder
  prefixMade    whether Lattis created that folder
Linux games:
  launchOptions, steamPresets   a Flatpak game's presets are the ones that work in its sandbox
```

`inspectRom(file)`:

```
path, fileName, title, titleId
platforms   ids of the platforms that run it, in rail order
problem     why it can't be added (an update or DLC), or ""
unsureDlc   only the user can tell whether it is DLC (ROM files only)
existing    the game that already has the file, or ""
choices     [{id, name, icon, takes: ".nsp, .xci", runs}]: every platform with an emulator
```

A Flatpak's exported launcher gives `inspectFlatpak()`'s map instead: `path` empty, `flatpak` the app id, `linux` true, with `steamPresets` and the default presets in `launchOptions` limited to `SteamPreset::worksInFlatpak()`.

**A Flatpak game** has no files or prefix to delete. `uninstallChoices(id)` gives only `flatpak` (the app id) and `systemToo` (a system-wide copy stays after the per-user one goes), and no sizes follow. `GameRunner::uninstallFlatpak()` ([launch.md](launch.md#flatpak-games)) removes a per-user app, then `finishFlatpakUninstall(id, action)` looks for the app again (`LibraryStore::recheckPrograms()`) and removes or hides the game; `installed` is never written, and `~/.var/app/<id>` is left alone.

For the others, `uninstallChoices(id)`; the sizes arrive later with the `uninstallSizes(id, installDir, prefix)` signal:

```
installDir          with ~; "" without one, or when it's gone
installDirRefused   why it can't be deleted, or ""
prefix              the prefix folder with ~, "" when there's none; a chosen one also while it can't be reached
prefixRefused       why it stays, to follow "It stays: ", or ""
prefixChosen        it's the game's prefix_dir, not Steam's folder
prefixForeign       a chosen folder Lattis didn't make
prefixInFiles       the prefix is inside the install folder, so deleting the files takes it
filesInPrefix       the game is installed inside the prefix, so deleting that takes it
```

The files are refused (`filesRefusal()`) as `Uninstall::refusal()` says, and also when they hold a prefix that another game or manager uses, a prefix the launch options set, or when those set one that isn't a plain path. Deleting a prefix that holds the game uninstalls it, shortcut included. With the user's own variable, `prefix` is the folder they wrote and it is always refused. Deleting a chosen prefix while removing the game and keeping its shortcut hands the folder to `removeProtonGame()`, so the [shortcut stops pointing there](steam.md#the-prefix-variable).

`romUninstallInfo(id)` is an emulated ROM game's Uninstall: `{path, fileName, size}` of its ROM file, empty for a game without one (a store or program game, or the file is gone). `uninstallRomGame(id, permanent, alsoRemove)` moves that file to the trash (`Uninstall::remove`; `{trashless}` when only deleting it for good would do, `{error}`, else `{}`), then runs `removeGame(id, true)` when `alsoRemove`.

`uninstallProtonGame(id, files, prefix, shortcut, action, permanent, shownPrefix)` returns `{}` when done, `{trashless: "path, path"}` when a folder has no trash (every such folder, nothing moved yet; call again with `permanent` to delete them for good), or `{error}`. `action` is `"keep"`, `"hide"` or `"remove"`. `shownPrefix` is `prefix` as the choices gave it, needed to delete a chosen folder. When the prefix fails its checks (or isn't the one shown) the answer also has `prefixChanged` and `prefixRefused`: read the choices again.

`emulators`, one per emulator, presets first:

```
id, name, preset, custom (the keys emulators.toml sets)
platforms, platformIds
found, detecting (not looked for yet)
installKind     "flatpak", "appimage", "executable", "path" or ""
install         where it was found
path, pathMissing, args, flatpak, extensions
commandArgs     the `command` list as written, for editing
fileOnly        a user emulator's keys only emulators.toml can set (saves, keys…); empty for presets
command         the command as it would run
screenshotFolders  where the game page looks for its screenshots (~/… under home, "{romdir}" for beside the ROM)
saveFolders        the `native` entries of its `saves` table, as written (the list the row's Save folders edits)
```

`platformSettings`, one per platform in rail order, those without games too:

```
id, name, icon, games
defined         it's in platforms.toml
emulators, emulatorNames, romFolders
inRail           false hides its rail button (`in_rail = false`)
autoBackup       true backs up the saves of its Steam, Epic, Proton or Linux games when they close (`auto_backup = true`)
problems        [{text, command}]: a missing ROM folder, no emulator installed, a Flatpak
                that can't read a ROM folder; `command` fixes it, or is ""
```

`matchRomFolders(parentPath)`, by folder name; empty if the folder doesn't exist:

```
folder, path (as rom_folders stores it), platformId, platformName
already     it's already one of that platform's ROM folders
```

`steam`, built on first read:

```
enabled, path, user     as set in [steam]; "" = found automatically
found, flatpak, root    Steam's folder
users       [{id, name, accountName, mostRecent}]
userId      the account used
installed, games
defaultPresets
prefixFolder  [steam] prefix_folder as written, "" for Steam's folder
presets     [{id, name, note, adds, builtIn, games}]
status      a line saying what was found, or why not
problem     the status is a problem
queue       [{id, title, changes: [{name, from, to}], adds}], by title
```

`steamWaiting`, by title. Cheaper than `steam.queue`, and a shortcut's icon alone doesn't count:

```
id      a game id, or a removed shortcut's queue key
title
adds    its shortcut isn't in Steam yet, so undoing removes the game
```

`steamShortcuts()`, Steam's shortcuts not in the library, in Steam's order:

```
appId, name
target  the program, with ~, and its arguments
tool    the compatibility tool, "" = none
checked it has a tool
art     a file: URL, or ""
```

`historyFor(id)`, empty if the game isn't shown. Minutes throughout; `Library` also emits `historyChanged(ids)` when a Steam diff added sessions, with the linked copies of those games added to `ids`:

```
id, fromSteam   Steam and Proton games: the total isn't the launcher's to change
total           the game's play time now
before          "Before history": total minus the sessions and deleted minutes, 0 at least
week, month     minutes in this week and this month
count           how many sessions
sessions        newest first: [{end, key, gameId, endMs, startMs, minutes, merged}]; a linked game's
                sessions are its copies' together, each with the copy's gameId and source (its
                platform name); key is end, or gameId|end for a linked game
problems        warnings from reading the file
```

`pageHistory(id)`, the numbers behind the game page's `times_played`, `first_played` and `recent_play_time` fields (a linked game's from all its copies' sessions; the 24 KB below is their files together): `timesPlayed` and `firstPlayed` as text (`""` for none), and `recent`, the minutes played in each period (`week`, `two_weeks`, `month`, `year`), which the page writes with `playTime()` in the chosen format. It reads the history file on the spot when the file is 24 KB or smaller (about 450 sessions, which parse in about 1 ms; the demo's longest histories take about 0.2 ms) and returns `{pending: true}` for a longer one, which it reads on a worker thread (2000 sessions take about 4.5 ms) and delivers through `pageHistoryReady(id, played)`. It uses `QTimeZone::LocalTime`: the first `systemTimeZone()` loads the zone database, about 3 ms on the main thread. The numbers are `PlayHistory::pageStats()`'s, a pure function counting days as above:

```
timesPlayed     how many entries the history has; a merged Steam entry counts once
firstPlayed     the earliest session's start (a merged entry's end), in the short date format
recent          play time per period: week (from the locale's first day of the week), two_weeks
                (today and the 13 days before), month and year (the calendar month and year)
```

### Library overview

`LibraryOverview` (`libraryoverview.*`) works out the Library overview page's numbers from a list of plain `LibraryOverview::Game` structs, so it runs on any thread and is tested without the library (`library_overview_test`). The call is `overview(games, drives, now, backedUp, achievements, sources)`; everything after `games` is optional, so a part is tested alone, and each parameter is described with the numbers it feeds below. `overview(games)` leaves hidden games out, whatever the filters say, and counts a group of linked copies (`same_as`) once, under its main copy or else the first shown one, with the group's `groupPlayMinutes` and `groupLastPlayed`; the platform count still follows every shown copy, and a group is installed while any shown copy is. `Totals` has `games`, `installed`, `platforms`, `minutes` (the library's play time), `backlog` (status `not_started`) and `played` (games with play time or a last-played date). `continuePlaying` holds the installed games that have a last-played date, whatever their status, most recently played first (then by title). `recentlyAdded` holds every shown game or group with an added date, installed or not, newest added first (then by title). Both lists are cut to `kShelfLimit` (36, three rows at the widest page), with their lengths before the cut in `continuePlayingTotal` and `recentlyAddedTotal`, so the page knows whether View all has more to show. An entry (`Counted`) carries `id, title, coverUrl, lastPlayed, added, installed, played` (play time or a last-played date, the group's for a linked group) and `isNew`: the game was added within the last `newDays` days (the last argument of `overview()`, default `kDefaultNewDays` 14; 0 = nothing is new) and was never played. A date in the future is not new.

Storage comes from `drives`. `Drive` is `device, name, root, total, free` (`Library::overview()` reads them from `QStorageInfo`, naming a drive with no label after its mount folder, capitalized, or "System" for `/`, and resolves each game's `path`, its install folder or ROM, through symlinks on the worker thread first). Only installed, shown games count; a game goes to the drive with the deepest `root` that holds its `path`, and drives that share a `device` (btrfs subvolumes, bind mounts) are one. `drives` lists the drives that hold a game, most game bytes first, each with its `platforms` (`platform, bytes, unknown`, largest first), `gamesBytes`, `otherBytes` (the drive's used space minus `gamesBytes`, never below 0; a hidden game's files are among them) and `unknown`. A game with `sizeBytes` 0 counts as unknown: it adds nothing to the bytes and one to `unknown`. Every installed copy of a linked game adds its own size. `platformSizes` is the same per platform over all drives, including games on no known drive. `largest` holds at most `kStorageListLimit` (4) installed copies with a known size, biggest first, as `id, title, platform, coverUrl, bytes`.

The breakdowns come from the same call and use the `tags` and `year` fields of `Game`. `platformCounts` has `platform, games, installed` for every platform with a shown game, most games first: each copy counts on its own platform, so linked copies on two platforms add to both rows. The rest count a linked group once, by its shown copy. `statusCounts` is `status, count` in the list's status order (`playing, not_started, finished, completed, dropped, none`), leaving out the unused ones; an empty or unknown status is `none`. `topTags` is `tag, count`, most games first and then by name, at most `kTopTagLimit` (40, more than the card has room for; the page shows the first rows), a tag counting once per game. `years` is `year, count`, oldest first, with the years between the first and last filled with 0 unless they are `kYearSpanLimit` (100) or more apart (a mistyped year), when only the years in use are listed; games without a year aren't in it.

Needs attention and From your backlog come from `backedUp` and from facts `Game` carries the facts the library fills in (`Library::overview()`): `rom`, `emulatorMissing` (an installed ROM game for which `Emulators::choose` finds no emulator), `updateWaiting` (`GameUpdate::Waiting`), `missingArt` (no cover), `missingInfo` (no description, year or rating) and `backupKey`. The last two skip a game IGDB doesn't know (`igdb` 0) and what its `unavailable` list marks as found nowhere, the rules Look up missing info follows; `backupKey` is the folder its saves go under (the group's main copy; empty for ROM games and platforms the saves backup doesn't cover). `attention` is `kind, count` in this order, only the kinds above 0: `neverBackedUp` (played units with a `backupKey` not in `backedUp`), `missingArt`, `missingInfo`, `updates`, `romsNotFound` (a ROM game that isn't installed), `emulatorsMissing`. The last three and `updates` count copies; the others count a linked group once. `backedUp` is the set of keys that have an archive; `nullopt` means it wasn't read, which leaves `neverBackedUp` out instead of counting every game. `backlog` holds the installed Backlog units (one per group) as `Pick` (`id, title, platform, coverUrl, year`, by id) for the page to pick from, and comes out as `backlogPicks`.

Achievements come from `achievements`, an `AchievementCounts` (`QHash<appId, {unlocked, total}>`) and `Game::steamAppId` is set for the Steam games whose achievements are read (installed or played; 0 for the rest). `nullopt` means they weren't read yet, which leaves `achievements` out of the map and `nearlyDone` empty, and the page shows a placeholder. Hidden games are left out and a linked group counts once, by the copy with the most unlocked. A game whose `total` is 0 has none and isn't counted. `Achievements` is `games` (Steam games with achievements), `unlocked` and `total` (summed over them), `perfect` (all unlocked) and `nearlyDone`: the games at `kNearlyDonePercent` (80) or more but not perfect, highest share first (then by title), at most `kNearlyDoneLimit` (4), as `id, title, coverUrl, unlocked, total`. A perfect game isn't "nearly" done, so it counts only in `perfect`.

The pass is `Library::readAchievements()`, shared with the list: it also runs when an achievements filter is turned on and on each reload while one is on (so at startup when one is saved), never otherwise. Until it ends, a game without a cached count has none to earn, and the list rebuilds when it ends. A game's state is its linked group's best copy (most unlocked); only Steam games have achievements. `Library::overview()` reads the achievements in the background, through `SteamAchievements::readAchievements` (Steam's local files; no network), on the first call. The result is cached by app id in memory, with the game's play time and last played date as the stamp, so a game played since is read again (the old numbers show until then). While the first pass runs the answer has no achievements; when it ends `overviewAchievementsRead()` fires and the page asks again. A later call reads only the games with no entry or a changed stamp, and shows the cached numbers meanwhile. Without a Steam user the answer has zero achievements at once.

`Library::setBackupFolder(fn)` (`Services` passes `SavesBackup::autoFolder`) tells `Library::overview()` where saves are backed up. On the worker thread it lists the folder once with `SavesBackupIndex::read` ([saves](saves.md#savesbackupindex), the same walk the card's list uses, so the tiles and the list agree) and, for each key holding a `*.tar.zst`, notes its name (a game's backup key, or `emulator-<id>`) and adds the archive's size and time: no archive is opened, and nothing is cached across refreshes, so a backup made while the page is open shows on the next one. The names answer "never backed up"; the sums become `Sources::saves` (`SaveBackups`: `archives`, `bytes`, `last`, `keys`, the number of keys that hold an archive, and `folder`). Without a folder there is neither, and the Save backups card is left out; with a folder, even an empty or missing one, `Sources::saves` is present (zeros) and the card shows.

Compatibility, Save backups and Fun facts come from `sources`, which carries `saves` (above), `protonTiers` (`QHash<appId, tier>` from ProtonDB's cache; `"none"` = no reports, absent = no entry yet) and `defaultTool` (the display name of the tool Steam runs other titles with; empty = none). `Library::setProtonDb(tiers, unfresh)` (`Services` passes `ProtonDb::cachedTiers` and `ProtonDb::unfresh`) is how `Library` reaches ProtonDB without linking it; it asks for nothing itself, and `unfresh` is answered as `protonDbPending` (the app ids with no fresh entry), which the page walks. `Game::runner` says how an installed game runs: `native` (a Linux-platform program), `proton` (a Proton shortcut, or a Steam game with its own tool in `CompatToolMapping`, named by `tool`) or `steam` (a Steam game with no tool of its own). A `steam` game is native when ProtonDB's tier is `native` or when Steam has no default tool, runs under the default tool when ProtonDB knows any other tier, and is left out of both counts while it has no tier. `Compatibility` is `games` (installed Steam games, a linked group once), `tiers` (`native, platinum, gold, silver, bronze, borked, pending`, in that order, those in use), `noReports`, `unchecked` (no entry yet), `native`, `proton` and the `topTool` with the most installed games (a tie goes to the name that sorts first). `SaveCoverage` (`saves` in the map) is `played` (played games whose saves can be backed up, as in Needs attention), `backedUp` among them, and the folder's `archives`, `bytes` and `last` (with `lastText`). Fun facts: `Game::longestSession` and `longestEnd` are filled by the worker from each played game's `PlayHistory` (merged entries don't count, as in Play statistics), and a linked group takes its copies' longest; `longest` is the game with the longest of them (`id, title, coverUrl, minutes, end, endText`) and `waiting` the Backlog game added longest ago (`Game::added`; a game with no date can't be said to have waited; `added, waitingText`). Perfect games are `achievements.perfect`. Screenshots and clips aren't counted: the Gallery finds them by searching every game's folders (`allMedia()`), which is too slow to repeat for a number, so the card links to the Gallery instead.

`Library::overview()` copies the games into those structs, works the overview out on a worker thread and answers with `overviewReady(map)`: the totals as `games, installed, platforms, minutes, backlog, played`, `attention`, `backlogPicks`, `achievements` (`games, unlocked, total, perfect`; absent until read), `nearlyDone`, `platformCounts`, `statusCounts` (with each status's `name`, as the list shows it), `topTags`, `years`, `continuePlaying` and `recentlyAdded` (each row: `id, title, coverUrl, lastPlayed, added, addedText` (`DateFormat::compactDate`: the date format setting with a two-digit year), `installed, played, isNew`; `continuePlaying` rows also get `lastPlayedText`), `continuePlayingTotal`, `recentlyAddedTotal`, `compatibility`, `saves` (absent without a backup folder), `longest` and `waiting` (absent without one), `protonDbPending`, `largest` rows, `drives` (`name, root, total, free, gamesBytes, otherBytes, unknown, platforms`), `platformSizes`, and `platformList` (`id, name` of every platform in the library's order, which gives a platform its color). `Library::sizeText(bytes)` formats a size the way the list does. `Library::gameWithId(id)` is `gameAt()` for a game by id, shown or not in the list, for launching and uninstalling from the page. `Library::showFiltered(platform, statuses, tags)` is what a click on a number does: it clears every filter and the search, turns Installed only off (the page counts uninstalled games too), and sets the platform, status and tag filters it is given (empty for none), leaving the sort and grouping as they are. The overview itself goes through `Library::showTemporary(label, spec)` instead: the first call keeps the user's own setup (`listSettings()`, so the held copy when a collection is open, plus the Steam, excluded Steam and platform filters, the search and the open collection) in `m_temporary`, then calls `showFiltered()` and applies `spec`'s `installedOnly`, `yearFrom`, `yearTo`, `sort`, `descending` and `groupBy` (set for the list and the grid both, as the window may switch views once the temporary view is set; Recently added's View all ungroups); a second call only changes the label. While `temporaryView` is set nothing is saved: `saveListSettings()` returns while it applies the spec, and any later save (a filter, the sort, the grouping, a tag rename) means the user changed the view, so it becomes theirs (`keepTemporaryView()`, `temporaryViewEnded(false)`) and is saved from then on. `setMoreOpen()` doesn't save during one. `endTemporaryView()` (Back, or Esc with nothing selected and no search) leaves any collection, puts back the kept setup, reopens the collection that was open and emits `temporaryViewEnded(true)`. While `deferTemporaryEnd` is set (the window does while the temporary view shows a view that isn't the saved one) it only emits `temporaryViewEndRequested()`: the window grabs the old view for its switch first and then calls `finishTemporaryView()`, which does the work, so the games change under the snapshot instead of in front of it. `showTemporary()` and `finishTemporaryView()` change several filters but reset the rows once (`RebuildBatch`: `rebuild()` only marks the rows stale while one is held), as a reset costs ~100 ms at 2000 games while the views remake what they show; QML holds the same way with `holdRebuilds()` and `releaseRebuilds()`, which `Main.changeView()` uses so a view switch that also ends a temporary view resets once; `openCollection()` does that first too, so the collection holds the user's own filters.

`monthStatsReady`'s map. Games carry `id, minutes, title, platform, iconUrl, hue`, platforms `id, minutes, name, icon`:

```
year, month, hasHistory   hasHistory: any session in any month
firstYear, firstMonth     the first session's month; 0 without history
minutes, sessions, games  the tiles' numbers
previousMinutes           the previous month's, or the same days of it
previousHasHistory
comparedThrough           the last day of the previous month compared; 0 = all of it
days            [{day, minutes, mergedMinutes, sessions, games}], games by minutes
weeks           [{number, firstDay, lastDay, minutes, mergedMinutes}], clipped to the month
platforms       by minutes
top             the five most played games
longest         {game fields, end, endMs}, or {} (merged entries don't count)
streakDays, streakFirstDay
averageMinutes, averageSessions   merged entries are left out unless they're all there is
strip           [{year, month, minutes, hasHistory, pickable}]: January to December of `year`;
                pickable = not after the current month
historyMonths   [{year, month, minutes}] for every month with history, oldest first
```

`yearStatsReady`'s map has the same `year, hasHistory, firstYear, firstMonth, minutes, sessions, games, activeDays, platforms, top, longest, averageMinutes, averageSessions, previousMinutes, previousHasHistory, historyMonths`, and:

```
columns         12 × {month, minutes, mergedMinutes, games, top, pickable}; top = the month's three
                most played, games = how many were played
weekdays        7 totals in minutes, starting on the locale's first day
comparedThroughMonth, comparedThroughDay   the last day of the previous year compared; 0 = all of it
streakDays, streakFirstMonth, streakFirstDay
years           [{year, minutes}] from the first session's year to the current one
```
