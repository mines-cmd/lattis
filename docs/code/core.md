# src/core

`src/core` is the layer below the rest: the small pieces other folders share (a parsed file's result, game ids, title search, a game's update state, removing a game's folders, network requests, reading and editing TOML, the list of what went wrong with a file) and what keeps the process running cleanly: finding the app's directories, writing the log file, enforcing a single running copy, migrating from the old app name, remembering window sizes, managing the autostart entry, and restarting the app after a library import.

Nothing here includes from `src/library`, and the build fails if something does (`tools/check-layers.cmake`, which holds `theme`, `steam` and `heroic` to the same, and keeps the last two apart). The one thing it takes from a folder above is `launch/launchcommand.h`, which `restart.cpp` and `windowstate.cpp` use for the environment programs get.

---

## App directories

All persistent data lives in three XDG directories resolved by `AppPaths`:

- **Data dir** — `~/.local/share/lattis` (or `$LATTIS_DATA`). The game library, settings, credentials, and art all live here. Copying it is a complete backup.
- **Cache dir** — `~/.cache/lattis`. The binary library snapshot. Not backed up; rebuilt on demand.
- **State dir** — `~/.local/state/lattis`. Window sizes, the Steam sync record and the log files. Not backed up; losing it only means windows open at their default size.

`AppPaths::dataDirKey()` hashes the data dir's absolute path to a 12-hex-character key. The key names the library cache file and the single-instance lock, so two data dirs — a production one and a development scratch dir — never interfere with each other.

---

## One running copy per data dir

`SingleInstance` prevents two copies from writing the same library and cache simultaneously. On startup, `tryLock()` takes a `QLockFile` in `$XDG_RUNTIME_DIR` (named `lattis-<key>.lock`). If it fails, the lock is held by a running copy; `activateRunning()` sends it a message over a `QLocalServer` socket (also in the runtime dir) asking it to raise its window, and the new copy quits.

The lock and socket live in the runtime dir — not the data dir — for two reasons: the runtime dir is cleared at logout, so a crash cannot leave a stale lock behind for long; and a backup of the data dir never inadvertently contains one.

`listen()` starts the local server once the lock is held. It must be called after the first frame, since `activateRunning()` retries for a moment expecting a listener to appear.

---

## Startup housekeeping

**Name migration.** The app was previously named "game-launcher". `OldName::move()` runs once on the first start under the new name: it moves the data dir from `~/.local/share/game-launcher` to `~/.local/share/lattis` and the state dir from `~/.local/state/game-launcher` to `~/.local/state/lattis`, renaming the key-tagged files inside the state dir (window sizes, Steam sync records) for the new path. The cache is not moved — it is cheaper to rebuild. If the old data dir is still locked by a running copy of the old app, the move is skipped. `main()` runs it before the log file is opened, since opening that makes the new state folder and the old one is only moved where there is none; the lines it returns are logged afterwards.

**General settings.** `General` is a QML singleton that reads `[general]` from `settings.toml` once at startup. It exposes `startFullscreen` (applied at the next start), `downloadBarCollapsed` (whether the user hid the download bar; applied at once), `railHidden` (whether the rail is hidden; applied at once, set by `setRailHidden()` from the `toggle_rail` action), the autostart entry state, and the data directory. `setStartFullscreen()`, `setDownloadBarCollapsed()` and `setStartAtLogin()` write back through `TomlPatch` and `Autostart`. The settings page calls `reload()` when it becomes visible to refresh the displayed state.

**Game page settings.** What the game's page shows is the user's choice, not the style's, so it lives in `[game_page]` in `settings.toml`, read by `parseGamePageSettings()` (in `gamepagesettings.*`, shaped like `parseGeneralSettings()`) whenever `General` loads. The keys:

| Key | Meaning |
|---|---|
| `chips` | The chips beside Launch, in order: `play_time`, `last_played`, `release_date`, `platform`, `status`, `install_size`, `rating`, `times_played`, `first_played`, `recent_play_time`, `date_added`, the Steam chips `steam_update` and `steam_family` (Family, Shared by …), `game_update` (an AppImage game's update, shown while one waits or runs), `last_backup` (the newest save backup, off by default) and `protondb` (a Steam game's ProtonDB tier, off by default). Default `play_time last_played steam_update game_update steam_family` |
| `buttons` | The icon buttons at the right of the action row, in order: `favorite`, `open_platform`, `folder`, `settings`, `save_folder`, `backup` (Back up saves now: `GameSaves.backUpNow`, a spinner while it runs, the result in the toast), `gallery` (opens the Gallery on the game), `mod_manager` (one icon, shown only when the game has a linked mod manager: it opens the manager, or a menu of them when there are several, with a dot while one runs), `menu` (⋯, opens the game's menu under it), `run_in_prefix` ([Run a program in the prefix](launch.md#running-another-program-in-a-prefix-prefixrun), shown only for the games that have the action). `open_platform` is left out for Linux games, and `save_folder` for a game with no own or guessed save folder (`GameRunner.saveFolder()`, looked up only for the shown game and only while the button is in the list). Default `favorite open_platform folder settings` |
| `info_rows` | The info panel's rows, in order; the same fields as the chips without the Steam chips. Default `release_date rating status install_size platform game_update` (the last also reads "Up to date"). `[]` hides the panel |
| `sections` | What shows under the action row, in order: `description`, `tags`, `clips` (the Media row of a Steam game's Steam clips and screenshots). Default all three, in the order description, clips, tags |
| `chips_order`, `buttons_order`, `info_rows_order`, `sections_order` | Every choice of that list in the order the settings page shows them, hidden ones included, so a hidden entry keeps its place. Only written when it differs from the shown ones followed by the rest; the shown ones' order in the list above wins |
| `recent_period` | The period of `recent_play_time`: `week`, `two_weeks` (default), `month`, `year` |
| `play_time_format` | How the `play_time` and `recent_play_time` fields write it: `hours` (default, "206.7 hours") or `hours_minutes` ("206h 42m") |
| `show_description`, `show_tags`, `show_clips` | Older switches, still read: when `sections` isn't set, a `false` one leaves that section out. Writing `sections` removes them |
| `chips_without_icon` | Chips drawn without their icon (any chip name), in the chips' catalog order; empty or absent: every chip has its icon. `General.setChipIconShown(name, shown)` writes it. The theme's `stat_chip.show_icons` still hides them all |
| `collapsed_sections` | Sections folded under their heading (`description`, `tags`, `clips`), in their catalog order; empty or absent: none. Clicking a heading on the game page writes it through `General.setSectionCollapsed(name, collapsed)` |
| `show_screenshots`, `show_video` | Whether the Media row shows the game's Steam screenshots and its clips; default `true`, written only as `false`. `General.setShowScreenshots(on)` and `General.setShowVideo(on)` write them |
| `media_limit` | How many thumbnails the Media row shows before its "+N more" tile, 0 to 1000; default 10, 0 = all. `General.setMediaLimit(limit)` writes it, dropping the key at the default |

A name that isn't a choice is dropped with a warning in `General.problems`; a choice the file leaves out is hidden (`gamePageOrder()` still lists it, after the others). The five lists are `GamePage::chips`, `buttons`, `infoRows`, `sections` and `panels`, and the Grid view's `gridChips` and `gridPanels` (the names `"chips"`, `"buttons"`, `"info_rows"`, `"sections"` and `"panels"`; the panels are `info`, `friends` and `achievements`, and a list without `panels` falls back on the old `show_achievements = false`, which hides `achievements`); `gamePageChoices(place)` has each one's choices. The game page's bindings listen to `General.gamePageChanged`, not `settingsChanged` (which re-shows the main window).

**Gallery settings.** The Gallery's own choices live in `[gallery]` in `settings.toml`, read by `parseGallerySettings()` (`gallerysettings.*`) whenever `General` loads: `group` (`"month"` by default, `"game"` or `"none"`), `sort` (`"newest"` by default, or `"oldest"`), `tile_width` (80 to 1000 px; without it the theme's `gallery.tile_width`), `captions` (`true` by default: the date line under each tile) and `folded_sections` (of `"favorites"`, `"type"`, `"platform"`, `"game"`, `"date"`: the sidebar sections the user folded). The filters are not kept: they start empty each time the page opens. Problems show in `General.problems` like the other sections'.

**Overview settings.** Which cards the Library overview shows and where live in `[overview]` in `settings.toml` (not the theme: it is about how someone uses the launcher), read by `parseOverviewSettings()` (`overviewsettings.*`) whenever `General` loads. `left` and `right` are ordered lists of the column cards (`storage`, `platforms`, `statuses`, `attention`, `backlog`, `nearly_done`, `tags`, `years`, `compatibility`, `saves`, `facts`), `hidden` names any card, the two full-width rows (`tiles`, `continue_playing`) included, and `above` and `below` order those two rows around the columns (`above` defaults to `["tiles", "continue_playing"]`; a card put in `below` leaves the default `above`). A name that isn't a card of that list is dropped with a warning in `General.problems`. Two more keys belong to the Continue playing card, which lists either of two modes (`overviewShelves()`: `continue_playing`, `recently_added`): `shelf` is the mode shown (default `continue_playing`) and `expanded` lists the modes shown three rows tall (default none); a value that isn't a mode falls back to the default with a warning. `[library] new_days` (default 14, 0 to 365, 0 = no New badge) is read by the same parser, because the overview and the grid view both use it. `OverviewLayout` carries all three (`shelf`, `expanded`, `newDays`) as resolved, so `overviewChanged` follows them.

`resolveOverview()` gives every card a place, and `General` keeps its answer: unknown names and repeats drop, a card in both columns stays in the left one, and a card missing from both (one added in a later version) goes to the end of the shorter column by count, ties to the left, in catalog order. A row card named in neither `above` nor `below` goes to the end of `above`. With neither `left` nor `right` the layout is `automatic`: the page deals the cards itself, and its `left` and `right` are empty. A hidden card keeps its place in its list, so showing it again puts it back where it was.

The style used to set `details.stats`, `action_buttons`, `info_rows`, `show_description` and `show_tags`. `GamePageMigration::run()` copies what the active style (and what it extends) set into `[game_page]` the first time the app starts after that change, under the new names (`stats` is `chips`, `action_buttons` is `buttons`), never over a key `[game_page]` already has. `Theme` hands it the values (`legacyGamePage()`, collected while the style loads, since the keys are no longer in the schema). A marker file in the state dir (`game-page-migrated-<data dir key>`) makes it run once, so a theme that sets them later isn't copied; after that the keys are unknown settings and show in Problems like any other. Only the names the game page knows for a list are written (a style is a file people share), each through `tomlQuote()`; the new text is made in memory and parsed before anything is written, so a value that would break `settings.toml` writes nothing and no marker. A write error stops it before the marker, so the next start tries again. `Services` runs it right after `Theme` is created, before `General` reads the file.

**Memory.** glibc keeps memory that threads free for reuse instead of returning it, so what the image reader, video decoding and worker threads use stays counted after they're done (about 50 MB after a few game pages). `main.cpp` calls `malloc_trim(0)` once a minute (under 2 ms), and a window that drops a lot of QML at once calls `WindowState.releaseMemory()` (the Settings window when it closes).

**Window sizes.** `WindowState` is a QML singleton that persists each window's size and maximized state across starts in `~/.local/state/lattis/windows-<key>.toml`. QML reads the saved sizes in its property initializers — before the first frame — so the window opens at the right size immediately rather than snapping after paint. `track()` wires up the change signals and saves on quit. The Settings window ignores its saved size when `settings_window.remember_size` is off and opens at `settings_window.width` and `height` instead (applied on slider release, to the open window too, via `applyFixedSize()`); the schema flag `onRelease` marks settings whose slider applies on release.

`canMinimize` is false on tiling compositors (Hyprland, sway, niri, river) that do nothing useful when a window is minimized, so the window-controls component omits the minimize button on those desktops. `fillsScreen()` guards the maximized check: tiling compositors mark floating windows maximized to suppress client-side decorations, so a window only counts as maximized if it also fills its screen.

---

## The log file

Started from a menu or as an AppImage, what the app prints to stderr is usually lost, so `AppLog` also writes it to a file: everything Qt's logging filter lets through, from every thread, whether it comes from Lattis, Qt or QML. Debug lines follow the filter too, so `QT_LOGGING_RULES` makes a verbose file. Detailed logs, below, is the setting that does it for the user. The message handler writes the line and then calls the handler that was there before, so stderr prints exactly what it would without it.

The aim is that a report can be written from the log alone. Five parts serve it, each described below: the file itself, with what a crash or a freeze adds to it (Crashes, Threads, [Watchdog](#watchdog)); the next start noticing that the last run didn't end well (`lastRunCrashed()`, shown as an item under Needs you); Detailed logs, for more lines when a bug has to be reproduced; [CrashReport](#crashreport), which packs the logs into a zip to attach; and `tools/symbolize.sh`, which turns a backtrace into source lines. Everything stays on the machine: the app never sends a log, and the user attaches it to an issue by hand.

Each start has its own file, `<stateDir>/logs/lattis-<yyyyMMdd-HHmmss>.log`, with `-<pid>` added when that name is taken (a copy on another data dir started in the same second). Two copies never share a file and nothing rotates while the app runs. A start that finds Lattis already running on its data dir and hands over to its window removes its own file with `discard()`, so it neither passes for the newest run nor pushes real ones out; if the running copy doesn't answer, the file stays. The newest file can still be another run than the running app's (a copy on another data dir), so the UI takes the path from `currentFile()`. `prune()` runs after the first frame and keeps the 10 newest, never deleting the running copy's own. The folder also holds `launch/`, the [output of started programs](launch.md#how-a-launch-works), which `prune()` leaves alone.

A file starts with a header: the version (and whether it is an AppImage), Qt, the system and kernel, the session, desktop, platform theme, whether logs are `standard` or `detailed`, the scale, the data dir and the start time. The logs word and the scale are only known after the header is written (the settings, then the first window), so the header keeps room for them, one width each (`standard`/`detailed`, `1.25`), and `setVerbose()` and `setScale()` overwrite them in place; `none` for the scale means the run never got that far. Then one line per message, the further lines of a long one indented:

```
20:46:21.338 W lattis.launch  could not start /usr/bin/foo: No such file or directory
```

The levels are `D`, `I`, `W`, `C` and `F`. Lines are written unbuffered, so a hang or a crash leaves everything said before it. A normal quit writes `exited with <code>` as its last line (only a crash during the shutdown can follow it); a file without that line, and not cut, is a run that was killed or died. A file stops taking messages at 10 MB with one line saying it was cut, so a warning in a loop can't fill the disk. If no file can be made, one warning says so and only stderr is used.

**Crashes.** On `SIGSEGV`, `SIGBUS`, `SIGFPE`, `SIGILL` and `SIGABRT` a signal handler adds `crashed: <signal>` and a backtrace to the file, then puts back the action that was there before (the default, outside sanitizer builds) and raises the signal again, so the process still dies by it and dumps core as it would have. The handler may run with the heap or a lock in any state, so it only writes to the file's descriptor with async-signal-safe calls; `backtrace()` is called once at install, as its first call loads a library. It needs a stack of its own to run after a stack overflow: `install()` sets one up for the main thread, and `prepareThread()` for the thread it is called on (see Threads below). The backtrace holds offsets into the binary, not function names: exporting every symbol (`-rdynamic`) would make the binary larger, and the offsets can be turned into lines from the build's debug info. `qFatal`'s message, and a failed `Q_ASSERT`'s, goes through the message handler and is in the file before the abort that follows is caught. An exception that nothing catches ends in `std::terminate`, whose handler writes `terminate: uncaught <type>: <what()>` (`unknown` for the text of what isn't a `std::exception`) as a `qFatal` of `lattis.log`, so it is followed by `crashed: SIGABRT`. A crash is also written after the size cut and after `exited with` (while static objects are destroyed): neither closes the file, which the process leaves for the kernel to close, and both let a `qFatal` message through. Past the size cut, the lines that led up to a crash would be missing, so the message handler also keeps the last 256 lines it formatted, written or not, in a fixed buffer (each cut to 512 bytes). After a cut, the crash handler writes them after `crashed:`, under `last lines before the crash:`, oldest first, then the backtrace; a file that was never cut already holds them, and gets no copy. The handler reads that buffer without the lock, which the crashing thread may hold, so a line being written at that moment can come out garbled.

**Threads.** A stack overflow on a thread without a signal stack of its own kills the process before the handler can write anything. `AppLog::prepareThread()` gives the calling thread a 64 KB one, once, freed when the thread ends; it is inline in `applog.h`, so code that starts threads needs no link to the log. Qt's thread pool has no hook for a thread's start, so work for the pool goes through `runLogged()` (`runlogged.h`), which takes what `QtConcurrent::run` takes (with or without a pool first) and calls `prepareThread()` before the work; a lambda given to `QThreadPool::start` calls it on its first line, and so would a `QThread::run` override. Use `runLogged()` for new background work rather than `QtConcurrent::run`.

**Categories.** Every line Lattis prints names a `lattis.<area>` logging category (`lattis.startup`, `lattis.launch`, `lattis.steam.web`), so a log says where it came from and `QT_LOGGING_RULES` can pick one out. A new message takes its area's category rather than `qWarning()` or `qInfo()`. `lattis.hooks` and `lattis.uitest` are the screenshot hooks and the UI test script, whose lines the tools and tests read.

**No secrets.** A log is meant to be sent to someone, so no line of the app's own log may hold an API key, a client secret, a token, a password, a cookie or a URL's query. Two helpers cover text that Lattis didn't write itself:

- `Http::errorText(reply)` instead of `reply->errorString()`, which quotes the whole URL, query included (the Steam Web API's key and token, a download's signature).
- `Redact::text()` (`redact.h`) for a command line (launch options and arguments are the user's) and for another program's output copied into the log (Legendary, Heroic, an emulator that closed at once). It cuts URL queries and user names, and the values of arguments, variables and JSON fields whose names say password, token, secret, API key or cookie. It goes by names and shapes, so it is a second line of defense, not a reason to log something that is known to be secret.

Paths, which hold the user's name, and game titles stay. The files in `launch/`, which programs write themselves, are treated afterwards.

### Game output

`GameLogs` (`gamelogs.*`) works on files another process may still be writing, so it never moves or shortens one in use:

- `mask()` overwrites what `Redact::mask()` finds (the same patterns as `text()`) with `*`, byte for byte, through its own descriptor. A writer's position and the file's length stay as they were. It reads by line, in 1 MB pieces, so a name and a value on different lines are not seen.
- `trim()` replaces a file past 10 MB with its newest half, already masked. It does nothing while another process has the file open (looked up in `/proc`), whose output would go on into the old one. So a Steam started by `steam.log`'s command can take the file past the limit until it quits.
- `sweep()` does both for the folder: `steam.log` is trimmed, every `*.log` masked.

Not covered: what the patterns don't recognize (another name, `Authorization: Bearer …`, an unquoted `token: …`, quotes escaped inside a JSON string, UTF-16 output), and what is written after the last pass.

`main()` installs it before `QGuiApplication`, so the platform plugin's warnings are in the file. The application name and version are set statically before that, as the state dir and the header need them.

---

## Autostart

`Autostart` manages the XDG autostart desktop entry (`~/.config/autostart/lattis.desktop`). The entry's `Exec` line is `env LATTIS_DATA=<dir> <program>` only when the copy that wrote it was started with `LATTIS_DATA` set, and just `<program>` otherwise, so a copy on the default dir never pins its login entry to a path. Arguments are quoted by the Desktop Entry rules: a literal `%` is written `%%` (else `%f`, `%u` and the like are field codes), and a backslash in a quoted argument is written as four. `execDataDir()` reads the dir an `Exec` line names back (the same rules in reverse).

`readEntry()` checks whether `lattis.desktop` exists, whether it belongs to Lattis (`X-Lattis-Autostart=true`), and whether it is enabled (`Hidden` and `X-GNOME-Autostart-enabled` are absent or affirmative). A foreign entry is reported as `ours = false` — General shows it in the UI rather than overwriting it.

`General::refreshAutostart()` runs after the first frame. If the entry's `Exec` line is stale — the program path changed, e.g. after an AppImage update — it rewrites it, keeping the data dir the entry names. The entry belongs to the copy that set it, so it is rewritten only when it names this copy's data dir, or names none and this copy runs on the default dir (`LATTIS_DATA` unset); an entry that names another dir, or none while this copy has a custom dir, is left as it is. Foreign entries are never touched.

The entry's `Icon` is the app icon's rendered 256 px file ([install](install.md#applying-the-app-icon)), or `lattis` until the first one is applied. `General::setAppIconApplied(icon, managedBy)`, called each time the app icon is applied, keeps the path for `setStartAtLogin()` and calls `refreshAutostart()`, which also rewrites the entry when only its `Icon` differs, under the same rules.

---

## Editing settings files

`TomlPatch` edits a TOML file's raw text rather than parsing it into a table and writing back. This keeps a user's comments, blank lines, and key order intact when the settings window writes a value.

**One way to quote a string.** `tomlstring.h` has `tomlQuote(QString)`, the only function that turns text into a TOML string: it writes `\`, `"` and every character below 0x20 or 0x7F as an escape (`\n`, `\t`, `\uXXXX`), so nothing it returns can make a file unreadable or add a line to it. `TomlPatch`, `General`, `Actions`, the library and theme writers all call it; a new writer must not escape by hand. `tomlString()` in `gamefile.h` is the same function for the library code. `tomlstring_test` parses its output with toml++ for every character from 0x00 to 0x7F.

**Whole tables.** `setTable(text, path, values)` replaces a `[a.b]` table that has its own header with all the keys given (its comments above the header stay; a sub-table of it goes), or appends it at the end; `removeTable()` deletes one and the parents that end up empty. For tables the caller owns every key of, such as a preset. A table written inline or by dotted keys is refused. `setTableInFile()` and `removeTableInFile()` are the file versions.

The callers pass already-formatted TOML right-hand sides — string literals in TOML syntax, integers, arrays — and `TomlPatch` splices the new value into the right place in the file. Adding a key inserts it after the section's last key; adding a section appends it at the end; the rest of the bytes are untouched.

**Sub-tables.** A table's sub-tables (`[steam.presets.x]` under `[steam]`, `[emulator.extras]` under `[[emulator]]`) belong to it. A new key goes after the table's own last key, never after a sub-table; a block's span runs to the next header that isn't one of its own sub-tables, so `removeBlock` and `moveBlock` take its sub-tables along and `appendBlock` goes after the last block's. A section that only exists through its sub-tables (`[a.b]` without `[a]`) gets a `[a]` of its own.

**Every edit checks itself.** Each function parses the text it is about to return and compares the result with the table the edit meant to produce (the old table with that one key or block changed). When they differ, or the result doesn't parse, or a value isn't valid TOML, it returns `ok = false` and the caller writes nothing, the way `Vdf::setValue` does.

`setValue` / `removeValue` operate on `[section]` / key pairs. `setBlockValue` / `removeBlockValue` / `appendBlock` / `removeBlock` / `moveBlock` work on `[[array]]` blocks identified by one of their key values (e.g. the `[[platform]]` whose `id` is `"switch"`). The file-level helpers `setValueInFile` and `removeValueInFile` wrap read → patch → atomic write and are no-ops if the value is already correct.

---

## Restarting after import

A library Import replaces the data dir while the app runs. Afterward the app restarts itself: `Restart::start()` launches a new copy with the same program, arguments, and environment (so `LATTIS_DATA` carries over), plus `--wait-for-lock`. The new copy calls `waitForLock()` instead of `tryLock()`, waiting up to 30 seconds for the old copy's lock to clear rather than treating the held lock as a conflict to resolve by asking a window to show itself.

When running as an AppImage, `Restart::command()` uses `$APPIMAGE` as the program rather than the binary path inside the mount, which disappears when the old copy exits.

---

## Did you mean

`suggestion()` returns `" — did you mean "<candidate>"?"` for the closest match to an unknown name, or an empty string if no candidate is close enough. It is appended to warnings the parsers emit when a user's file references a name that doesn't exist.

---

## Writing a file

`writeAtomically(path, bytes)` replaces a file in one step, so a reader, or the next start after a crash, finds the old file or the new one and never a part of it. It is how the app saves its own files: the settings and library files, the caches and the records in the state dir. It is a `QSaveFile`, which writes beside the target and renames over it, so the new file keeps the permissions of the one it replaces, a symlink is written through, and a read-only file is refused.

It returns an empty string, or why it failed in Qt's words. Each caller puts that in its own message, as the callers differ in what they name and whether they tell the user at all. It doesn't make folders; a caller that may be the first to write there makes the folder itself. A third argument sets the file's permissions before the first byte is written.

Two kinds of writer don't use it. `SteamSync` writes Steam's own files with a `QSaveFile` of its own, because it asks whether Steam is running between the write and the rename. Writers that stream something large (archives, downloads, made images) write a `.partial` file and rename it.

## Problems

A write that fails, or a file that doesn't parse, is told in one place: `Problems` (`problems.*`), a list of problems that each have a source, a message and a file. While it isn't empty the notification center counts them, and each Settings page that has a problems button shows the ones of its sources. The notification center's count includes only the serious ones ([below](#the-red-dot)).

It holds two kinds, because they end differently.

- **What a source found when it read its files** (`setLoaded`). Each read replaces what that source said before, so fixing the file takes the line off. This is where the `problems` lists of `General`, `Actions`, `Theme`, `GameRunner` and `Library` go, each class handing its list over when it changes; `LibraryVersion`'s are part of `Library`'s, and `SteamCollections`' are handed over by the import that reads the file. A message that starts `file.toml:3:` names that file, which the list can then open; `entries()` also splits such a message into `path`, `line` and `text`, so the list can show where it is under what it says, and says whether the entry is `serious` (any of its sources counted it as one), which the notification center uses for the problems row's tone.
- **A write that failed** (`report`, or `saved` where the writer has only the reason). It is keyed by the source and the file, and stays whatever is read in the meantime, until the same source writes that file successfully or the user dismisses it (`dismiss`). So every writer reports both outcomes: an empty message takes the failure off. Only these can be dismissed, as the next read would bring a finding back, so a source never puts a failed write's message in the list it hands to `setLoaded` too. A list that a `reload()` starts over can't hold these, which is why a failed shortcut save once reached only the log.

A writer reports even when its caller shows the error too, as a dialog that closes or a page that is left would otherwise take the only trace with it. What a page shows has to name the file: a writer whose result goes straight to the screen returns `savedMessage`, not the bare reason. A refusal that wrote nothing on purpose (a bad value, a read-only library) is not a failed write and isn't reported. The writers of files in the cache dir don't report either: those are rebuilt when they're missing.

| Source | Whose |
|---|---|
| `general`, `game_page` | `General` (settings.toml, the login entry), the game page lists moved out of a style, the app icon |
| `shortcuts` | `Actions` |
| `theme` | `Theme` |
| `launch` | `GameRunner`'s `[launch]` settings |
| `library` | `Library` and `LibraryStore` (game files and indexes, art, tags, platforms, mod managers, `[list]`), play history, media favorites, the view state, `library.toml` |
| `steam`, `heroic` | The Steam sync record, the whole-library sync's state and `[steam]`; Heroic's game configs, the edits waiting for it and `[heroic]` |
| `steam_collections` | What the collections import couldn't read |
| `metadata`, `backup`, `install`, `window` | The API keys and lookup switch; backup choices and records; install records, menu entries and update markers; window sizes |

### The red dot

`serious` is true while anything in the list counts as needing you. The dot is for what leaves something broken: every write that failed or change that wasn't applied (all of `report`, `saved` and `savedMessage`); a whole file that can't be read or parsed; a library that can't be created or upgraded; a Flatpak emulator that can't read a ROM folder. Nothing else: an ignored line (a wrong value, an unknown setting or name), an entry skipped or changed, a shortcut conflict, a theme notice, an emulator that isn't installed, a ROM folder that isn't found, platform setup, Steam not found. The list and its count have all of them.

`Problems` can't tell these apart by their words, so `setLoaded` takes a second list, `serious`, with those of the messages that light the dot. Every caller says:

| Source | Serious | Only listed |
|---|---|---|
| `general` | settings.toml doesn't parse | wrong values and unknown names in `[general]`, `[gallery]`, `[overview]` |
| `game_page` | none (a file that doesn't parse is `general`'s) | wrong values and unknown names in `[game_page]` |
| `shortcuts` | settings.toml doesn't parse | unknown actions, bad keys, conflicts |
| `theme` | a colors or style file in use doesn't parse | a theme not found, an extends loop, the wrong half, a new custom color, wrong values, unknown settings |
| `launch` | settings.toml doesn't parse | wrong values and unknown keys in `[launch]` |
| `library` | `library.toml`'s version check (can't be created, doesn't parse, can't be upgraded); a library, Steam or Heroic file that can't be opened or parsed, or isn't what its name says (an app manifest, a JSON object), with its "showing the last version that loaded"; settings.toml not parsing in `[list]` or `[heroic]`; a Flatpak that can't read a ROM folder | everything `buildLibrary()` and the ROM scan say, bad file names, skipped entries, wrong values, Steam not found, an emulator not installed |
| `steam_collections` | the collections file can't be parsed | a collection in it that can't be read or is changed |

`failedSaves` counts every save that didn't happen: each failed write, even one already listed, and each refusal a writer announces with `refused()` (an edit of a read-only library's files). A control that saves on a change reads it before and after, to tell whether to show the saved value again ([qml](qml.md#files), `FailedSaves`). A writer that refuses what such a control asked calls `refused()`.

`Problems` is a QML singleton made on first use, from C++ or QML, and never destroyed, since destructors write files too. `report`, `setLoaded` and `refused` may be called from any thread. A new writer calls one of them with the outcome; a new source needs a row here and, if a Settings page should show it, a place in that page's `ProblemsButton.sources`.

## Network requests

Every request the app makes goes through `Http` (`http.*`), so a rule is written once and each caller says which rules it wants in an `Http::Policy`. `get()` and `post()` send through one `QNetworkAccessManager`, `manager()`, made on first use on the main thread, and give back the `QNetworkReply`; the caller connects to it as usual. A reply is deleted with the `owner` it was sent for. `fetch()` is for the two callers that block a worker thread (the name databases and the saves manifest): it runs a GET to its end with a manager of its own and hands the finished reply to a function. QML's thumbnails keep their own manager ([metadata](metadata.md)).

| Policy value | What it does | Default |
|---|---|---|
| `redirect` | `NoLessSafe` (never from https to http) or `SameOrigin`, which fails a redirect to another scheme, host or port | `NoLessSafe` |
| `timeoutMs`, `timeout` | `Transfer`: Qt's transfer timeout, and the reply fails with Qt's error. `Silence`: aborted after that long without downloaded bytes. `Total`: aborted that long after it was sent. `timedOut(reply)` is true after the last two | none |
| `maxBytes` | The reply is stopped once its `Content-Length` or the bytes received pass it; `tooLarge(reply)` | none |
| `schemes`, `localHttp` | The URL schemes that may be asked for, and `http:` to 127.0.0.1 besides (the fixtures' own server). `allows(policy, url)` asks without sending; `get()` gives null for a refused URL | any |
| `appUserAgent` | `User-Agent: <name>/<version>` instead of Qt's | off |
| `abortOnQuit` | Aborted on `aboutToQuit`; `abortedOnQuit(reply)` | off |
| `cancelled` | A flag polled every 50 ms on the request's thread | none |
| `fixture` | Asked before sending: true means the request is answered elsewhere, or not at all, and `get()` gives null | none |

Who sets what:

| Caller | Redirect | Timeout | Limit | Also |
|---|---|---|---|---|
| IGDB, the Twitch token, SteamGridDB (`MetadataHttp`) | same origin | 10 s of silence | 4 MB | abort on quit |
| Steam store and Web API, ProtonDB (`MetadataHttp`) | | 10 s of silence | 4 MB | abort on quit |
| Art and friends' pictures (`MetadataHttp::download`) | | 10 s of silence | 32 MB | `https:` or local `http:` only, abort on quit |
| Name databases (`RomDbFetch`) | | 20 s in all | 16 MB | the scan's cancel flag, no request in fixture mode |
| Saves manifest (`SavesManifest`) | | 120 s in all | 64 MB | cancel flag, which `SavesSettings` sets on quit |
| Steam sign-in (`SteamAuth`) | | none | none | |
| Release checks of the `Installer` and `FfmpegTool` (`ReleaseFetcher`) | | 15 s transfer | 4 MB | app user agent, abort on quit |
| Release check of `AppUpdate` (`ReleaseFetcher`) | | 15 s transfer | 4 MB | app user agent, abort on quit |
| Downloads (`AppImageDownload`) | | 30 s transfer | 2 GB | `https:` only (relaxed: `http:` and `file:` too), abort on quit |

A request the quit cuts off has failed nobody, so its caller says nothing of it: `ReleaseFetcher` and `MetadataHttp` don't call `done`, an `AppImageDownload` ends as cancelled. `abortOnQuit` is for requests sent on the main thread. One that blocks a worker thread takes the `cancelled` flag instead, set when the app quits: `aboutToQuit` may have passed before the thread sends, and whoever waits for the thread must be able to stop it.

A reply stopped for its size can still end without an error, when the last bytes were already in, so a caller with a limit asks `tooLarge()` before it looks at `error()`.

`errorText(reply)` is a failed reply's `errorString()` without the queries of the URLs it quotes; every caller uses it, as the text ends up in logs.

`unreadable(service)` is the one text for an answer that arrived and can't be understood ("IGDB sent an answer the launcher couldn't read"), and `tooMuch(service)` the one for an answer over its limit ("GitHub sent more than the launcher accepts").

`http_test` runs a redirect to another origin, a body over the limit, a timeout and a quit against each of these callers through its own API, so a caller's row there says what it does today, a missing rule included. An answer of exactly the limit is taken, and `MetadataHttp::download` is also asked for URLs its schemes refuse.

---

## Reading a settings section

Each part of `settings.toml` has its own parser (`[general]`, `[launch]`, `[metadata]`, `[list]`, `[steam]`), and they all start the same way, through `TomlSection`. It parses the file and finds the `[name]` table. A syntax error makes `ok` false, with the line in `warnings`. A missing section leaves `table` null with no warning, and a `name` that isn't a table leaves it null with the warning "`name` must be a [`name`] section". The parser then reads the keys it owns from `table` and words its warnings with `where(node)` (`settings.toml:<line>`). The object owns the parsed file, so it can't be copied, as `table` points into it.

The header also has what the other TOML files are read with. `parseToml(bytes, displayPath, &table, &warnings)` parses a whole file; on a syntax error it gives false and adds `<displayPath>:<line>: <reason>` to the warnings, and the caller returns without reading further. `tomlWhere(displayPath, node)` gives `<displayPath>:<line>` to start a warning about one value. `toQString(std::string_view)` turns `toml++`'s text into a `QString`. A reader that does something else with a syntax error (the theme and the shortcuts warn through their own object, the Steam sync record adds what happens next, the offered defaults give back an error) catches it itself.

## Ids

A game's id is lowercase ASCII (`a-z`, `0-9`, `-`) because it names files, which must match on case-insensitive drives. `GameId::slug(text)` makes one from any text (accents folded away; empty when nothing ASCII is left), `isValid()` checks one, `forTitle(platform, title, taken)` makes a free `<platform>-<slug>` (with `-2`, `-3`… on a clash), and `forSteamApp()` and `steamAppId()` go between `steam-<appid>` and the number. Where ids are given out is the [library](library.md#where-games-come-from)'s business.

## Search text

`SearchText::fold()` strips case, accents and punctuation from a title or a search, `words()` splits a search into folded words, and `matches(foldedTitle, words)` is true when every word appears in the title, in any order. The list, the saves finder and the name matching of lookups all compare text this way.

## Moving the data folder

The data dir can live on another drive without anything learning of it, because it moves behind a symlink: the default path (`~/.local/share/lattis`) becomes a link to `<chosen folder>/lattis`. Every value keyed by that path (the cache file, the single-instance lock, `AppPaths::dataDirKey()`'s state files, the autostart entry, Steam sync records) keeps working, as `dataDirKey()` hashes `QDir::absolutePath()`, which doesn't resolve links. Nothing else reads a setting or resolves a path. A pointer file in `~/.config/lattis/` was rejected: it would say "drive not connected" outright, but every path-derived key would then have to choose between the pointer and the real path, and startup would change. The cache and state dirs aren't moved: the cache is cheaper to rebuild than to copy, and the state is small and keyed by the unchanged path.

`DataMover` (`datamover.*`) is the mover, with no UI and no knowledge of the app: the data dir and the folder to move into are parameters (the caller passes the data dir as the app uses it: a folder, or the link of a library that was moved). `move()` blocks, so a worker thread runs it, and it reports `Progress` (copying: bytes; verifying: files; switching) from that thread. What it does, in order:

1. **`check()`** (also what a dialog shows before the user commits): the data dir is a folder, or a link to one (a library that was moved before); the target folder exists and is writable and isn't inside the data dir; `<target>/lattis` doesn't exist (`Reason::HoldsLibrary` when it holds a `library/library.toml`, `Reason::Taken` when it is the folder the data dir leads to already; both are refused, never used or replaced, as which library wins is for the user to decide by moving one away); and, when it has to copy, the drive has room for the data plus 10% (`needed`, `free`). `Check::sameDrive` says a rename will do, and then no room is needed.
2. **Quiescing** is the caller's: flush every pending write first (what Import does before it replaces the dir), and keep the app from writing. The single-instance lock stays held.
3. **Same drive:** the folder is renamed to `<target>/lattis`. If the rename answers `EXDEV` (a bind mount or another subvolume looks like the same drive), it falls back to a copy, after checking room.
4. **Another drive:** the data is copied into `<target>/lattis.copying` (a leftover of a killed move is removed first), with modification times and permissions, symlinks kept as links. **Verify** compares the copy with the original: the same entries and kinds, sizes and link targets, and a SHA-256 of `settings.toml` and `credentials.toml`. A mismatch removes the copy and stops. Only then is the copy renamed to `lattis`.
5. **Switch:** the data dir is renamed to `<data dir>.moving-<date>`, the link made, and the renamed folder given to the `trash` function (`Uninstall::systemTrash` in the app). If the link can't be made the data dir is renamed back and the copy removed, so the library is as it was. If there is no trash for that drive, the old folder stays and `Result::leftAt` says where. When the data dir was already a link (moving again), the old link is replaced and the folder it led to is trashed, after the new copy is verified.

**`moveBack()`** (with `checkBack()`) is the way home: the data dir is a link, and it becomes a real folder again holding what the link led to. On the same drive the folder is renamed into the link's place; otherwise it is copied to `<data dir>.copying` beside the link (room for the data plus 10% on the data dir's drive), verified the same way, and renamed over the link (the link goes aside first and comes back if that fails); then the old folder (`<chosen>/lattis`, not the folder the user chose) goes to the trash, or `leftAt` says where it is. A cancel or an error before the switch leaves the link and the target as they were.

A cancel (the `cancel` flag, checked between pieces of a file) removes the partial copy and leaves the data dir alone; it is honoured until the copy is renamed into place. Everything that touches a drive goes through `DataMover::Files`, which tests subclass to fail a step (`datamover_test`: same and other drive, `EXDEV`, a corrupted copy, a failing link, a cancel, no room, the refusals, moving again and moving back). Restarting afterwards (`Restart::start()`, as after an Import) is the caller's.

`DataMove` (`datamove.*`) is what Settings → Library's Data folder card and `DataMoveDialog` talk to, a QML singleton made on first use (`Backups`' way: `DataMove::setup()` at startup, `Services` passing the data dir, the home folder and three functions). It adds what the app knows to `DataMover`: why a move can't happen at all (`lockedText`: `LATTIS_DATA` is set, or the data dir is a mount point), whether it already is a link (`movedTo`, the folder it leads to, as shown), what it holds (`measure()` adds it up in the background; `bytes`), and what a target would meet (`check(folder)` runs `DataMover::check()` off the main thread and answers with `checked(folder, result)`: `ok`, `text`, `noRoom`, `holdsLibrary`, `target`, `bytes`, `needed`, `free`, `sameDrive`). `checkBack()` and `startBack()` do the same for moving back (`checked` with an empty folder; `startBack()` refuses when the data dir isn't a link). `start(folder)` and `startBack()` refuse while `busy()` says a game, an install or update (`Installer::anyBusy()`; a check for updates doesn't count), the Steam library sync or a prefix move is running ("Close or wait for X first"), then quiesces the way Import does (`hold(true)`: `LibraryStore::hold()`, which stops the scan and the save timers), runs `DataMover::move()` on a worker thread and reports its stage and bytes (`progressChanged`, at most every 100 ms while copying). `finished(error, leftAt)` ends it: after an error or a cancel (`error` empty) `hold(false)` lets the library go on; after a move that is done the `restart` function starts the app again on the link and quits this copy. `cancel()` sets the flag `move()` reads. What the dialog shows beyond that: `busy()` answers why a move can't start as `{lead, advice}` ("Hades is running." and "Close it, then try again."; the Setup's `busy` function returns a `Busy`: the titles of the games running, or the job: an install or update, the Steam library sync, a prefix move; `busyText()` is the same as one sentence, the refusal `start()` returns); `checked` also carries `shortBy`, how many bytes more the drive needs when there is no room (`Check::shortBy()`); `bytesPerSecond` and `secondsLeft` come from `DataMover::Rate` (the last 5 s of copied bytes, unknown until they span a second), shown as "4 s left"; `cancellable` is false once the move is switching to the new folder (the point after which `move()` can't be cancelled). On a run on a temporary library (the drive wasn't connected), `checkLibrary()` asks `AppPaths::libraryConnected()` (the link that led nowhere, remembered by `useTemporaryLibrary()`, works now) and answers with `libraryChecked(connected)`; `reopen()` calls the same `restart` function as a move, which starts the app again, now finding the real library.

When the drive a link leads to isn't connected, the link dangles and startup runs on a temporary library behind a dialog instead (see [`src/app`](app.md#a-missing-data-dir)); `lockedText` then says the run is temporary and no move starts. Users read about all of this in [Your data folder](../guide/data-folder.md#moving-it-to-another-drive).

## Removing folders

`Uninstall` is what stands between an Uninstall button and the user's files. `refusal(folder, places)` says why a folder may not be deleted, or nothing; `places` lists what has to survive (the home folder and its user folders, the data dir, Steam and its libraries, other games' files, and Flatpak's user and system folders: nothing in them, and nothing holding them, is deleted), and may name one folder, `ownPrefix`, allowed outside the home folder and Steam's libraries (a game's chosen prefix, once the library has checked what's in it). `holder(folder, places)` names the first of the other games whose files are the folder or inside it. `remove(folder, permanent, trash)` moves it to the trash, and says `needsPermanent` where there is none; it deletes for good only when asked. `systemTrash()` and `systemCanTrash()` are the real trash, and tests pass their own. What the library refuses and what it does afterwards is in [Uninstalling](library.md#uninstalling).

---

## Secrets

`SecretStore` keeps a secret (one item: a label, attributes that find it, bytes) outside the data dir. `SecretStore::create()` returns a `SecretServiceStore` when something on the session bus answers for `org.freedesktop.secrets` (GNOME Keyring, KWallet), else a `MemorySecretStore`, whose items last until the process quits; `persistent()` tells which. There is no file fallback, so a secret never reaches the data dir or a backup.

`SecretServiceStore` talks to the Secret Service through Qt D-Bus with a plain session. `store()` replaces the item with the same attributes (unlocking the default collection first), `read()` returns the first match, `remove()` deletes every match. A locked keyring is unlocked through the service's own prompt, which the call waits for (up to two minutes; a dismissed prompt fails the call). The calls block, and each opens its own bus connection, so call them from a worker thread (`SteamAuth` and `GitHubAuth` do); `serviceAvailable()` is quick. `read()` returns nothing for a missing item and for a failure alike.

The tests (`secretstore_test`) run a fake Secret Service on a private session bus (`dbus-run-session` with `tests/data/dbus-session.conf`, which has no activatable services, so the real keyring can't be started); the test skips itself without `LATTIS_TEST_PRIVATE_BUS=1`.

---

## Notifications

One bell shows whether anything needs the user, in one place. `Notifications` (`notifications.*`, a QML singleton) is made on first use, which the window does after its first frame, so nothing it reads (`AppUpdate`, `Installer`, `Backups`) is touched before then. `Services` hands it `General`, the state dir and, because `core/` can't include `library/`, a function that counts the library's items (and the library object whose waiting signals mean it changed) through `Notifications::setup()`. It keeps no list of items: what needs attention is a condition of the app's live state, and the counts are recomputed from it whenever one of those objects signals.

- **Needs you** (`needsCount`): Steam waiting to close, Heroic waiting to close, a library opened read-only (each one item) and every serious problem (`Problems::seriousCount()`). `needsYouArrived` fires when the number goes up, for the bell's swing.
- **Closed unexpectedly** (`crashedLogName`, `crashedLogPath`): `main()` asks `AppLog::lastRunCrashed()` before the new log is opened (not on a `--wait-for-lock` restart, whose old copy may not have written its last line yet) and hands the result to `Services`, which puts the log's path in `NotificationsSetup::crashedLog`. One item under Needs you, "Lattis closed unexpectedly last time", with the file name as its detail; `dismissCrash()` (**Hide this notice** in its ⋯ menu) removes it for this run, and nothing is stored, so the next start judges this run. **Open log** opens the file; **Copy report** calls `copyCrashReport()`, which emits `crashReportRequested(logPath)` for the report builder to answer.
- **Scheduled backups** (`backupFailures`): the schedule's failed backups and folders it has waited for 3 days, handed in by `Services` through `setBackupFailures(rows)` (rows `{key, kind, title, detail, retry}`, [backup.md](backup.md#scheduledbackups)); each adds one to `needsCount`. `retryBackup(kind)` emits `backupRetryRequested`, which `Services` connects to the schedule. The popover's rows have **Open settings** (`backupSettingsRequested`) and, for a failure, **Try again**.
- **Updates** (`updatesCount`): the Lattis update when `AppUpdate.notify` says it is worth showing, plus each entry of `Installer.updates`.
- **Imports** (`importCount`): how many entries `Backups.notices` has.
- **Messages** (`messagesCount`, `messages`): the Steam friends with unread messages, handed in by `Services` through `setMessages(rows)` because `core/` can't include `steam/` (rows `{steamId, name, avatar, text, count, at}`, newest first, [steam.md](steam.md#the-messages-poll)). Not stored: they are rebuilt from what Steam says. The count goes into the bell's number with `needsCount` (`NotificationBadge`), not the dot; `messagesChanged` carries every change, `changed` only a change of the count. `dismissMessage(steamId)` and `pollMessages()` ask the Steam side to hide a row or to poll now (signals `messageDismissed`, `messagesPollRequested`).
- **Tooltip**: `NotificationText::tooltip(needs, friends, updates, imports)`, "Notifications: 2 need you, 3 friends wrote, 5 updates, 1 import to tidy up", or "Notifications: All caught up".

**Where the bell goes.** `NotificationPlace::resolve()` (`notificationlogic.*`, plain functions, tested without a `General`) takes `[general] notifications_place` and says where it is: `"toolbar"`, `"rail"` or `"logo"`. The toolbar counts as on when `General.toolbar` is true and `notifications` isn't in `toolbar_hidden_buttons`; the rail when it isn't hidden and `notifications` isn't in `rail_hidden_buttons`; the logo menu is always on. `"auto"` takes the first that's on in that order. A fixed choice that's off falls back in the same order, and `placeNote` then says so ("The toolbar is off, so the bell is in the rail for now."); it is empty otherwise. `place` and `placeNote` follow `General`'s toolbar, rail and button-list signals. The bell is a button named `notifications` in `railButtons()` and `toolbarButtons()` (just before `open_settings`), and the action `notifications` (F6) opens and closes its popover.

**Recent.** The things that finished stay under Recent for a while: an entry is `{id, kind, icon, title, strong, detail, at, notesRef, notes, notesUrl}` (`strong` is the part of the title drawn bold when the rest is lighter; `notesRef` is `"<item>|<version>"`, naming release notes that can be shown again; `notes` and `notesUrl` are those notes (Markdown) and the release page, kept in the entry because the update they came with has left `Installer.updates` by then, and so they also survive a restart; saved as `notes_text` and `notes_url`). `RecentStore` keeps at most 20, newest first (`kMax`), drops those older than 24 hours when it loads (`kMaxAgeMs`), and is written to `recent-notifications.toml` in the state dir through `TomlRecords`, one table per id (ids only grow, so they also order the entries). `Notifications.addRecent()`, `dismissRecent()` and `clearRecent()` change it and save at once; `when(at)` gives the relative time ("Just now", "2 min ago", "1 h ago", "Yesterday").

### Notifications (QML singleton)

| Property / method | Description |
|---|---|
| `needsCount`, `messagesCount`, `updatesCount`, `updatesWaiting`, `importCount` | The counts above |
| `messages` | The friends with unread messages, newest first, as `{steamId, name, avatar, text, count, at}` |
| `dismissMessage(steamId)`, `pollMessages()` | Hide a friend's row until they write again; poll the messages now |
| `tooltip` | The bell's tooltip |
| `place`, `placeNote` | Where the bell is now, and why it isn't where the user chose; both forward to `General.bellPlace` / `bellPlaceNote`, which resolve it in `load()` so the toolbar and rail can place the bell before `Notifications` exists |
| `setSample(needs, updates, imports)` | Screenshot hook: counts shown in place of the real ones (-1 = real); see `LATTIS_NOTIFICATIONS` |
| `checkedText()` | "checked 5 min ago": when the last update check ran (the newer of the emulator/game and Lattis checks), or empty |
| `recent` | Recent, newest first, as `{id, kind, icon, title, strong, detail, at, notesRef, notes, notesUrl}` |
| `addRecent(entry)` | Adds `{kind, icon, title, strong, detail, notesRef, notes, notesUrl}` (a title is required); returns its id |
| `dismissRecent(id)`, `clearRecent()` | Removes one entry, or all |
| `when(at)` | The relative time text for an entry's `at` |
| `needsYouArrived()` | Signal: a new item appeared under Needs you |

## Files

| File | Responsibility |
|---|---|
| `applog.*` | `AppLog`: the log file of each start |
| `runlogged.h` | `runLogged()`: `QtConcurrent::run` on a thread with a signal stack, so a crash there is logged |
| `uitrace.*` | `UiTrace`: what the user did, one log line each, for a crash report |
| `datamove.*` | `DataMove` (QML singleton): the Data folder card's and dialog's side of a move: what blocks it, the target check, running it with progress, the restart |
| `datamover.*` | `DataMover`: moving the data dir to another folder behind a symlink: checks, rename or copy, verify, switch |
| `flatpakid.h` | `Flatpak::validAppId()`: Flatpak's naming rules, checked before an app id reaches a command line or a path; `Flatpak::appDir()`: the app's `~/.var/app/<id>` |
| `redact.h` | `Redact::text()` takes secrets out of text before it is logged; `Redact::mask()` overwrites them in place |
| `gamelogs.*` | `GameLogs`: masking secrets in the game output files, trimming `steam.log` |
| `crashreport.*` | `CrashReport`: the report zip of Copy report, and showing it in the file manager |
| `ziparchive.*` | `ZipArchive::Writer`: the zip writer of the report |
| `apppaths.*` | Data, cache and state dir paths; the data dir key |
| `parsed.h` | `Parsed<T>`: a parsed file's value, whether it could be read (`ok`) and its warnings |
| `paths.h` | `Paths::expandHome(path, home)` (`~` and `~/…`; `~name` stays as written) and `Paths::tilde(path, home)`, the reverse, for a path as shown (unchanged without a home) |
| `pathinput.*` | `PathInput` (QML singleton): a typed or pasted path made absolute and checked |
| `gameid.*` | `GameId`: ids (slugs, validation, `steam-<appid>`) |
| `searchtext.*` | `SearchText`: folding titles and searches for matching |
| `gameupdate.h` | `GameUpdate` (`None`, `Waiting`, `Downloading`, `Paused`, `Queued`): a game's update state, shared by Steam and Epic games |
| `uninstall.*` | `Uninstall`: which folders may be deleted, and deleting them |
| `qrcode.*` | `QrCode`: a QR encoder (byte mode, level M, versions 1–10); `encode()`, `toSvgPath()`, `selfCheck()` |
| `backgroundjobs.h` | `inBackground()` and `BackgroundQueue`: keyring calls (which can block on a prompt) off the main thread, in order |
| `secretstore.*` | `SecretStore`, `SecretServiceStore`, `MemorySecretStore`: one secret in the Secret Service or in memory |
| `autostart.*` | XDG autostart entry: read, write, remove, the Exec line |
| `notificationlogic.*` | The notification center's plain parts: where the bell goes (`NotificationPlace::resolve()`), its tooltip, and the Recent store (`RecentStore`) |
| `notifications.*` | `Notifications` (QML singleton): the bell's counts, tooltip and place, and Recent |
| `problems.*` | `Problems`: what went wrong with the user's files, from every class that reads or writes them |
| `general.*` | General QML singleton: `[general]` settings, autostart state |
| `generalsettings.*` | `[general]` struct and parser |
| `localtime.h` | `localDateTime(date, time)`: a local `QDateTime` that doesn't ask libc for the zone each time |
| `oldname.*` | One-time migration from the "game-launcher" folder names |
| `pluralfallback.*` | `PluralFallback`: a translator that turns "%n game(s)" into "1 game" or "3 games" while there are no translation files |
| `restart.*` | Restarting the process after a library Import |
| `singleinstance.*` | One running copy per data dir: lock, socket, activate |
| `suggestion.*` | "did you mean" hint for unknown names in user files |
| `tomlpatch.*` | In-place TOML editing preserving comments and formatting |
| `tomlstring.h` | `tomlQuote()`, the one way to write a string into a TOML file |
| `tomlsection.*` | A settings section parsed: the table, its warnings, `where()`; `parseToml()`, `tomlWhere()` and `toQString()` for every TOML reader |
| `atomicwrite.h` | `writeAtomically(path, bytes, permissions)`: replacing a file in one step |
| `http.*` | `Http`: the one way to make a network request, with a policy per request |
| `uidriver.*` | `UiDriver`: replays a UI test script of clicks and keys in the running app |
| `windowstate.*` | Window size, maximized state and the selected game across starts |

---

## Reference

### Problems (QML singleton)

| Property / method | Description |
|---|---|
| `entries` | One `{message, text, path, line, file, sources, dismissable}` per message, failed writes first (the newest first): several readers of one broken file say the same thing. `file` is empty unless it is an existing `.toml` or `.json` file: opening another kind (an AppImage, a `.desktop` file) could run it. `dismissable` is true when only failed writes say it |
| `count` | The number of entries |
| `serious` | Whether any problem needs you (the bell's count) |
| `seriousCount()` | C++: how many of `count` are serious (one per distinct message) |
| `dismiss(message)` | Takes a `dismissable` entry off the list; the next failure of that write lists it again |
| `setLoaded(source, messages, serious, dataDir, file)` | C++: what `source` found in its files, in place of what it found before; `serious` are those of `messages` that need you |
| `report(source, file, message)` | C++: a write's outcome; an empty message means it worked |
| `saved(source, file, error)` | C++: `report` with "Couldn't save <name>: <error>"; returns `error` |
| `savedMessage(source, file, error)` | C++: the same report, but returns that message (empty if the write worked), for a caller that shows it as it is |
| `refused()` | C++: a save turned down on purpose: counted in `failedSaves`, not listed |
| `failedSaves()` | How many saves failed or were refused so far |
| `fileNamed(dataDir, message)` | C++: the existing file a `file.toml:3:` message names |
| `all()`, `clear()` | C++: every problem, unmerged; empties the list (tests) |

### PathInput (QML singleton)

| Method | Description |
|---|---|
| `check(typed, kind, mayBeMissing)` | `{path, error}` for what the user typed. `kind` is `"folder"`, `"file"` or `"any"` (either one, as a save location can be); `mayBeMissing` (default false) allows a folder that doesn't exist yet, for one Lattis creates itself. Spaces around it, one pair of surrounding quotes and `file://` (with its `%` escapes) are taken off, `~` is expanded and the path is cleaned. A relative or missing path, or a file for a folder (and the reverse), gives an `error` to show and no `path`. Nothing typed gives both empty: the box does nothing |
| `resolve(typed, kind, mayBeMissing, home)` | C++: the same with the home folder passed in |

### UiDriver

Only created when `LATTIS_UI_SCRIPT=<file>` is set (`app/testhooks.cpp`); it starts after the first frame. The script is one command per line, `#` for comments:

A text is the one an item shows: a label in `RichText` or `StyledText` (or `AutoText` holding tags), such as a notification row whose title sets a name in bold, is listed without its tags and matches either way (`expect-has <b>2</b>` still finds the markup).

| Command | Does |
|---|---|
| `wait <ms>` | Pauses. |
| `click <text>` | Mouse move, press and release at the center of the visible item whose `text`, or `tip` (an icon button has no text), is exactly `<text>` (the one drawn last when several match). |
| `click-first <text>` | The same, on the first match in the tree instead of the last: the first of several rows' identical buttons. |
| `shift-click <text>` / `ctrl-click <text>` | The same with Shift or Ctrl held (the modifier is on the mouse events themselves, so a shift-click range or a Ctrl+click added to a selection can be tested). |
| `rightclick <text>` | The same with the right button, for a right-click menu. |
| `drag <text> by <dx> <dy>` | Presses on the center of that item, moves the pointer `<dx> <dy>` pixels (a short first move gets past the drag distance) and releases, all at once: no timer runs while the pointer is down (`press`, `hover` and `release` hold it). |
| `hover <text>` | Moves the pointer to the center of that item and leaves it there; with the button held by `press`, drags to it. |
| `press <text>` | Moves there and presses the left button, which stays down: `wait`, `expect` and `shot` run while it is held. A second `press` fails. |
| `release` | Lets the button go where the pointer last was; without a `press` it fails. |
| `scroll-to <text>` | Scrolls the item's page (its nearest Flickable) so that item is in the middle, for a row below the window's edge: a click at its center would reach nothing there. |
| `key <Name>` | Press and release of that `Qt::Key` (`Return`, `Escape`, `F10`…) to the window, with `Ctrl+`, `Shift+` and `Alt+` in front for a shortcut (`Shift+Down`, `Ctrl+A`). |
| `type <text>` | A key press and release per character, as typing; goes to whatever has focus (the list starts a search). |
| `expect <text>` / `expect-not <text>` | An item with exactly this text is / isn't visible. |
| `expect-has <text>` / `expect-not-has <text>` | The same for text that contains `<text>`. |
| `expect-count <n> <text>` | Exactly `<n>` visible items have exactly this text (`0` is the same as `expect-not`). |
| `expect-above <upper> \| <lower>` | Both items are visible and the first's center is higher in the window than the second's. |
| `expect-fits <text>` | The item with exactly this text draws all of it: no wider than the item inside its paddings, nor than the item holding it. An elided text fits; a field that clips its text or a label spilling out of its box doesn't. |
| `toggle <label>` | Clicks the switch or check box (it has no text) in the row of the visible item with that text. |
| `expect-on <label>` / `expect-off <label>` | That switch or check box is / isn't checked. |
| `shot <png>` | Saves the window. |
| `quit` | Ends the script. |

Items are found in the main window and in any other visible window (Settings); the last window opened gets the keys, and `shot` saves it. The commands that look for an item retry every 50 ms for 2 s; those that act (clicks, `hover`, `press`, `release`, `key`, `type`) then pause 250 ms so the page can settle. A command that can't succeed logs `FAIL …` (category `lattis.uitest`) with the texts on screen and exits with 1; a finished script logs `done` and exits with 0. The whole script may take 60 s. `uidriver_test` runs the driver on a small offscreen window of its own and checks those lines and exit codes: a script that can't be read, an unknown command or key, a `drag` without its offset, an item that never shows; and what `hover`, `press`, `release` and `expect-fits` do.

### AppLog

| Function | Does |
|---|---|
| `install(options)` | Opens a new log file, writes its header and installs the message handler and the crash handler. `Options` (all optional, for tests): `dir`, `maxBytes`, `started` |
| `setScale(scale)` | Fills in the header's scale |
| `setVerbose(on)` | Detailed logs: `QLoggingCategory::setFilterRules` with `lattis.*.debug=true` and `qt.qml.binding.removal.info=true` (on) or no rules (off), and the header's `logs: standard/detailed` field. Qt applies `QT_LOGGING_RULES` after these, so the environment still wins |
| `verboseActive(since, now)` | Whether `verbose_logs` written at `since` still holds: for 24 hours, never from the future |
| `finish(exitCode)` | Writes `exited with <code>` and stops taking messages; the file stays open for a crash |
| `discard()` | Deletes this run's file, for a start that only hands over to the running copy |
| `close()` | Closes the file and puts the previous message handler and signal actions back |
| `lastRunCrashed(folder)` | For the start: the newest `lattis-*.log`'s name when that run didn't end with `exited with 0` (no last line, another code, a killed or died run) or holds a `crashed:` line; empty with no earlier log. Call it before `install()`, which makes this run's file. A run that `discard()` removed left no file, so the one before it is judged. `folder` empty: `dir()` |
| `prune()` | Deletes the log files older than the 10 newest, never the current one; other files and folders are left |
| `dir()` | The logs folder, `<stateDir>/logs` |
| `currentFile()` | This run's file; empty when none could be made |
| `writeBacktrace(title)` | The calling thread's backtrace under `title`, written to the file's descriptor; async-signal-safe, for the watchdog's handler. A null title only does the first `backtrace()` call, which loads a library |
| `prepareThread()` | Gives the calling thread its own 64 KB signal stack, once (a sanitizer's is kept), so a stack overflow there is logged |

### CrashReport

`CrashReport::make(Options)` (`crashreport.*`) writes `lattis-report-<date>-<time>.zip` into the logs folder and gives its path (or an error). It holds the log it is asked about (this run's, or the crashed run's that the Needs you item names), the newest log older than that one, and the `launch/*.log` files modified since the older run started (the newest 1 MiB of each). Every file goes through `GameLogs::masked()`, which applies the same rules as the masking of `launch/` (`Redact`), then `hideHome()`, which turns the home folder into `~` where it stands as a path (`/home/me/x`, not `/home/me2`); the files on disk keep the home folder. The zip is made with `ZipArchive::Writer` (`ziparchive.*`, a small libarchive zip writer in `core/`: `core/` includes nothing from `backup/` or `launch/`, so the backup writer is not used), and the 5 newest reports are kept. It blocks on disk: `GameRunner::makeReport(log)` runs it on the log pool and answers with `reportMade(log, path, error)`, `log` being what was asked for (empty: this run's). The Troubleshooting card's **Copy report** asks with an empty log and the Settings window shows the toast; `Notifications::crashReportRequested` (the Needs you item's button) asks with the crashed log, which `Main.qml` answers. Both copy the path (`copyText`), show it with `GameRunner::revealPath`, which calls `CrashReport::reveal` (the file manager's `org.freedesktop.FileManager1.ShowItems`; when that fails it hands the folder to a callback, which `GameRunner` makes `xdg-open` with the AppImage-safe environment) and toast **Open issue page** (`GameRunner::issueUrl`). `crashreport_test` covers the zip's files, the masking, `~`, and the five kept.

### Watchdog

`Watchdog::Handle` (`watchdog.*`), made in `Services::startAfterFirstFrame` so the first frame doesn't wait for it, runs a thread of its own that wakes once a second (a wait on a condition, so quitting stops it at once) and posts a no-op to the main thread; the no-op stores the number of the ping it answers. When the last ping has stood unanswered for 5 s the thread logs `main thread not responding for 5 s` (category `lattis.watchdog`, warning) and sends the main thread `SIGRTMIN + 1` with `pthread_kill`. That signal's handler runs on the main thread, on its signal stack, and writes `main thread backtrace:` and the frames to the log's descriptor with `AppLog::writeBacktrace`: only the stuck thread knows where it is. The report is made once per freeze; when the main thread answers again the thread logs `main thread responding again after <n> s`. Frames are offsets, resolved like a crash's. No ping is posted while one is outstanding, so a long freeze queues nothing.

Two things are not freezes. A debugger attached (`TracerPid` in `/proc/self/status` isn't 0) would be stopped by the signal and a breakpoint isn't a hang, so nothing is reported while one is. And a gap of more than 10 s between the thread's own ticks means the machine slept (or the process was stopped): the ping that was waiting is forgotten and watching starts again, so a resume isn't reported as a freeze.

The decisions are in `Watchdog::Tracker::tick(nowMs, answered)`, which knows nothing of threads or signals and takes the time as a number; `watchdog_test` drives it with a fake clock, and runs `watchdog_hang`, a child process whose main thread sleeps for 6 s, for the log lines. The cost is one wakeup a second in each thread: idle CPU over 30 s measured the same as without it (within the noise, about 0.03 s), and the first frame is unchanged.

### UiTrace

`UiTrace::install(app)` logs, in category `lattis.ui` at info level, the keyboard focus moving, a click, and the command keys (Enter, Escape, Tab, Delete, F-keys, and outside text boxes anything with Ctrl or Alt), each with the item it reached: its type, QML id and QML file, and for an item without an id the nearest ancestor that has one. A click is logged on release and names the control that took the press (its grabber, or a pointer handler's item), falling back to the topmost visible item under it. It never logs what an item shows or what is typed: labels hold friends' names, messages and paths, and logs are attached to public issues. Ctrl+Alt is never logged, as it is AltGr on many layouts. A crash report then shows what was pressed in which control just before the crash.

### AppPaths

| Function | Returns |
|---|---|
| `dataDir()` | `~/.local/share/lattis`, or `$LATTIS_DATA` |
| `cacheDir()` | `~/.cache/lattis` |
| `stateDir()` | `~/.local/state/lattis` |
| `toolsDir()` | `<stateDir>/tools`: programs Lattis downloaded for itself (ffmpeg). Outside the data dir, so backups and exports don't carry it |
| `dataDirKey(dataDir)` | First 12 hex digits of SHA-1 of the absolute path |
| `missingTarget(dataDir)` | Where the data dir, a dangling symlink, leads to; empty for a folder or a working link ([startup](app.md#a-missing-data-dir)) |
| `temporaryLibrary(missing)`, `useTemporaryLibrary(dir, missing)`, `missingLibrary()` | The scratch library for a run whose data dir is missing; after `useTemporaryLibrary()`, `dataDir()` answers it |

### Autostart

| Function | Returns |
|---|---|
| `entryExec(program, dataDir)` | The `Exec=` value for our entry |
| `readEntry(folder)` | `Entry{exists, ours, enabled, exec, icon}` |
| `writeEntry(folder, program, dataDir, icon)` | Error string, or `""`; an empty `icon` writes `Icon=lattis` |
| `removeEntry(folder)` | Error string, or `""` |
| `autostartFolder()` | `QStandardPaths::ConfigLocation + "/autostart"` |
| `currentProgram()` | `$APPIMAGE` if set, else the app binary |

### General (QML singleton)

| Property | Description |
|---|---|
| `startFullscreen` | Start the window fullscreen next launch |
| `startedFullscreen` | `startFullscreen` as read at startup, constant: the main window uses it so toggling the setting does not change the open window |
| `downloadBarCollapsed` | The user hid the download bar (shown as a pill); kept until shown again |
| `systemLocale` | Format dates and numbers in the system locale (false: English, applied at the next start via `QLocale::setDefault` and `DateFormat::setSystemLocale` in `Services`) |
| `dateFormat` | `[general] date_format`: `auto` (the default), `day_month`, `month_day`, `numeric` or `iso`, written by `setDateFormat()` (`auto` removes the key) and applied at once: `DateFormat::setStyle()` runs and `dateFormatChanged` fires, which also makes `Library::refreshDates()` redraw the list's rows. `DateFormat` (`dateformat.h`) gives each style its patterns, and General hands them to QML: `shortDateFormat` (full year, "18 Dec 2026"), `compactDateFormat` (two-digit year, for pills, the list's sort column and other tight spots), `weekdayDateFormat` ("Fri 18 Dec"), `dayMonthFormat` (no year, for ranges in Play statistics) and `inputDateFormat` (all numbers in the style's order, which `DateTimeField` and `DateEditor` type and parse). `auto` picks `day_month`, `month_day` or `iso` by which of day, month and year the language's short format starts with (English without the system locale: day first); `numeric` follows that order too. `dateFormats()` lists the ids and `datePreview(id)` writes today in one, for the picker in Settings → General. |
| `reduceMotion` | The person turned on Reduce motion (`reduce_motion`); it has its own signal, `reduceMotionChanged`, because `settingsChanged` re-shows the main window |
| `railHidden` | The rail is hidden (`rail_hidden`; the app menu's Hide rail / Show rail, action `toggle_rail`); applied at once, with its own signal, `railHiddenChanged`, for the same reason |
| `railHiddenButtons` | The rail's bottom buttons turned off in its menu, by action name (`steam_friends`, `add_game`, `overview`, `play_statistics`, `gallery`, `toggle_view`, `notifications`, `open_settings`; `rail_hidden_buttons`). `setRailButtonShown(name, shown)` writes it, removing the key when none is hidden; its own signal, `railHiddenButtonsChanged`, for the same reason |
| `railButtonOrder` | The same buttons in the order the rail shows them (`rail_button_order`; a button the key leaves out follows the listed ones, via `orderedRailButtons()`). `setRailButtonOrder(order)` takes every name and removes the key when the order is the default; its own signal, `railButtonOrderChanged` |
| `toolbar`, `toolbarHiddenButtons`, `toolbarButtonOrder` | The top toolbar: `[general] toolbar` (default false) shows it; `toolbar_hidden_buttons` and `toolbar_button_order` are the rail's two lists for its own buttons, with the same names, validation and warnings. `setToolbar(bool)`, `setToolbarButtonShown(name, shown)` and `setToolbarButtonOrder(order)` write them, removing a key at its default |
| `notificationsPlace` | Where the user asked for the notifications bell: `[general] notifications_place`, `"auto"` (the default), `"toolbar"`, `"rail"` or `"logo"`; another value warns and keeps `"auto"`. `setNotificationsPlace(place)` writes it, removing the key at `"auto"`; its own signal, `notificationsPlaceChanged`. `bellPlace` (`"toolbar"`, `"rail"` or `"logo"`) is where the bell really is, and `bellPlaceNote` says why it isn't where the user chose (empty otherwise), each with `bellPlaceChanged`; they follow `notificationsPlace`, `toolbar`, `railHidden` and the two hidden-button lists |
| `view`, `gridCoverWidth`, `gridPanel`, `gridShowTitles` | The library view and the Grid view's saved state: `[general] view` (`"list"` by default, or `"grid"`), `grid_cover_width` (target cover width, 80 to 600, default 220), `grid_panel` (the side panel shows, default true) and `grid_show_titles` (default false). `setView(view)`, `setGridCoverWidth(width)` (clamped), `setGridPanel(bool)` and `setGridShowTitles(bool)` write them, removing a key at its default. `view` has its own signal, `viewChanged`, and the other three `gridChanged`, so a switch leaves the window alone |
| `appMenuEntry`, `isAppImage` | `[general] app_menu_entry` (default true; written only as `false`) keeps Lattis's own applications-menu entry ([install](install.md#lattiss-own-menu-entry)). `isAppImage` is true when `$APPIMAGE` is set. `setAppMenuEntry(bool)` |
| `appIcon`, `appIconManagedBy` | `[general] app_icon`: `"theme"` (Match theme, the default; the key is then left out) or a color theme's name, whose `[rail] dog_*` colors the app icon takes ([install](install.md#applying-the-app-icon)); any other string, such as a deleted theme's name, is kept and counts as Match theme. `appIconManagedBy` names Gear Lever or AppImageLauncher when one owns the AppImage's menu entry, which the icon then leaves alone, else `""`. `setAppIcon(choice)`; its own signal, `appIconChanged`, so a change leaves the window alone |
| `checkForUpdates`, `skippedUpdate` | `[general] check_for_updates` (default true; the key is written only as `false`) turns the daily check for a newer Lattis off ([install](install.md#updating-lattis)); `skipped_update = "1.2"` is the version the user skipped. `setCheckForUpdates(bool)` and `setSkippedUpdate(version)` (empty removes the key) |
| `clipVolume` | The clip viewer's volume, 0 to 1 (`clip_volume`, default 1). `setClipVolume(value)` rounds to hundredths and removes the key at 1; its own signal, `clipVolumeChanged` |
| `gamePageChips`, `gamePageButtons`, `gamePageInfoRows`, `gamePageSections`, `gamePagePanels` | The game page's shown chips, buttons, info rows, sections and panels, in order (`[game_page]`, above) |
| `gamePageGridChips`, `gamePageGridPanels` | The Grid view's side panel's own chips and panels (`grid_chips`, `grid_panels`, with their `_order` keys; places `GamePage::gridChips` and `gridPanels`, `"grid_chips"` and `"grid_panels"`). `grid_chips` has the chips' choices and defaults to `play_time` and `last_played`; `grid_panels` has the panels' choices plus `tags` and defaults to `info` only. The setters and `gamePageOrder()` take these places like the others |
| `recentPeriod`, `playTimeFormat`, `showScreenshots`, `showVideo` | The rest of `[game_page]`; `showDescription`, `showTags` and `showClips` say whether `sections` has each one |
| `galleryGroup`, `gallerySort`, `galleryTileWidth` (0 = the theme's), `galleryCaptions`, `galleryFoldedSections` | `[gallery]`, above; they notify with `galleryChanged`, not `settingsChanged` |
| `overviewAutomatic`, `overviewLeft`, `overviewRight`, `overviewHidden`, `overviewAbove`, `overviewBelow`, `overviewShelf`, `overviewExpanded`, `newDays` | `[overview]` (and `[library] new_days`), above, as resolved; they notify with `overviewChanged`, not `settingsChanged`. `setOverviewShelf(mode)`, `setOverviewExpanded(mode, expanded)` and `setNewDays(days)` write them, removing the key at its default; a mode that doesn't exist is ignored and days are clamped to 0 to 365 |
| `startAtLogin` | An autostart entry exists and is enabled |
| `startAtLoginOurs` | That entry was written by Lattis |
| `problems` | Parse warnings from `[general]`, `[game_page]`, `[gallery]` and `[overview]`; in `Problems` as `general` and `game_page` |
| `gamePageProblems` | Those from `[game_page]` alone, for the Game page; notifies with `gamePageChanged` |
| `dataDir` | The app's data directory |
| `dataDirFromEnv` | The data dir comes from `$LATTIS_DATA` |
| `logDir`, `logFile` | `AppLog::dir()` and `AppLog::currentFile()`, for the Troubleshooting card; `logFile` is empty when this start has no log file |
| `verboseLogs`, `verboseFlag` | Detailed logs: `[general] verbose_logs` is the time (UTC, in quotes) the switch was turned on and counts for 24 hours (`AppLog::verboseActive`); the key is dropped when it is turned off, and a stale one is ignored (`General` also holds one single-shot timer set to the end of the 24 hours, which turns the switch, `AppLog::setVerbose()` and `verboseLogsChanged` off while the app runs; a `--verbose` run has none). `verboseFlag` is `--verbose` on the command line, which also turns it on for the run and disables the switch. Each change calls `AppLog::setVerbose()`; own signal `verboseLogsChanged` |

| Invokable | Returns |
|---|---|
| `setStartFullscreen(bool)` | Error string, or `""` |
| `setVerboseLogs(bool)` | Error string, or `""`; writes or removes `verbose_logs`, applied at once |
| `setDownloadBarCollapsed(bool)` | Error string, or `""` |
| `setReduceMotion(bool)` | Error string, or `""` |
| `setRailHidden(bool)` | Error string, or `""` |
| `gamePageOrder(place)` | Every choice of `"chips"`, `"buttons"`, `"info_rows"`, `"sections"` or `"panels"` in the order the settings page shows them |
| `setGamePageShown(place, name, shown)` | Error string, or `""`; the entry keeps its place when hidden |
| `setGamePageOrder(place, order)` | Error string, or `""`; `order` has every choice. Writes the list and, when it differs from the default arrangement, `<place>_order`; a default leaves no key |
| `setRecentPeriod(period)`, `setPlayTimeFormat(format)` | Error string, or `""`; a default removes the key |
| `setGalleryGroup(group)`, `setGallerySort(sort)`, `setGalleryTileWidth(width)`, `setGalleryCaptions(on)`, `setGallerySectionFolded(name, folded)` | Error string, or `""`; a default removes the key (the width has none, so any width is written) |
| `setOverviewHidden(names)`, `setOverviewColumns(left, right)`, `setOverviewRows(above, below)`, `resetOverviewLayout()` | Error string, or `""`; names that aren't cards are dropped, and the columns and rows are written complete (the resolved lists), so a card added later doesn't move what the user placed. A list at its default (nothing hidden, the default `above`) removes its key; `resetOverviewLayout()` removes all five |
| `setStartAtLogin(bool)` | Error string, or `""` |
| `setAppIcon(choice)` | Error string, or `""`; `"theme"` or `""` removes the key |
| `reload()` | — re-reads settings and autostart |

### SingleInstance

| Method | Description |
|---|---|
| `tryLock()` | Take the lock; false if a live copy holds it |
| `waitForLock(timeoutMs)` | Wait for the lock to clear, then take it |
| `activateRunning()` | Ask the running copy to show its window |
| `listen()` | Start answering `activateRunning()` |

Signal: `activateRequested()` — emitted when another copy asked this one to show itself.

### TomlPatch

All functions return `Result{ok, text, error}` except the file-level helpers (return `bool`).

| Function | Description |
|---|---|
| `setValue(text, section, key, value)` | Set a key in `[section]`; add section/key if absent |
| `removeValue(text, section, key)` | Remove a key from `[section]`; no-op if absent |
| `setBlockValue(text, block, key, value)` | Set a key inside an `[[array]]` block |
| `blockValues(text, array, key)` | String value of `key` in every block of `array` |
| `blockKeys(text, block)` | Keys of the block, in file order |
| `removeBlockValue(text, block, key)` | Remove a key from the block |
| `appendBlock(text, array, values)` | Add a new `[[array]]` block at the end |
| `removeBlock(text, block)` | Remove the block and its comments |
| `moveBlock(text, block, beforeValue)` | Reorder the block within its array |
| `setValueInFile(path, section, key, value)` | Read → patch → write atomically |
| `removeValueInFile(path, section, key)` | Read → patch → write atomically |

A `Block` identifies an `[[array]]` block by one of its key-value pairs:
```
Block{ array: "platform", key: "id", value: "switch" }
```

### WindowState (QML singleton)

| Invokable | Description |
|---|---|
| `width(name, fallback)` | Saved width of window `name`, or `fallback` |
| `height(name, fallback)` | Saved height, or `fallback` |
| `maximized(name)` | Whether the window was maximized |
| `fillsScreen(window)` | True if the window fills its screen (guards maximized check) |
| `track(window, name)` | Watch and persist this window's state |
| `selectedGame()` / `setSelectedGame(id)` | The game selected in the list or grid, kept as `selected_game` in the same file so the next start opens on it (the first game when it's gone or filtered out) |
| `openingMediaHeight(id)` / `setOpeningMedia(id, height)` | The height the game page's Media row last had and for which game (`media_game`, `media_height`), so the opening game's page keeps that room until its media list arrives |
| `releaseMemory(context)` | Runs the JS garbage collector of `context`'s engine, then `malloc_trim(0)` a second later (glibc only), so a window that just dropped a lot of QML gives the memory back instead of glibc keeping it |
| `compositorRounding()` | Hyprland's `decoration:rounding` (asked once through `hyprctl`), or -1 outside Hyprland or when it can't be read |

Property: `canMinimize` — false on tiling compositors that ignore minimize.
