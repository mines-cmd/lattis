# Steam integration (`src/steam/`)

The `src/steam/` folder handles everything the launcher reads from or writes to Steam's own files. It knows Steam's two file formats (VDF text and binary), where a Steam installation lives and who's using it, how to read the Steam library incrementally, how to manage non-Steam shortcuts for Proton and Linux games, how to keep launch options and Proton versions in sync across the game file and Steam's files, how to put Proton game art into Steam's grid, and what the launch option presets do. The library (`src/library/`) and launcher (`src/launch/`) are the consumers: they decide which games are in the library and handle launching; this folder reads and writes Steam's side. It never decides which games the launcher shows.

## Contents

- [VDF formats](#vdf-formats)
- [Finding Steam](#finding-steam)
- [The Steam scan](#the-steam-scan)
- [Updates](#updates)
- [Non-Steam shortcuts](#non-steam-shortcuts)
- [The launch options sync](#the-launch-options-sync)
- [The prefix variable](#the-prefix-variable)
- [Art in Steam's grid](#art-in-steams-grid)
- [Launch option presets](#launch-option-presets)
- [Clips and screenshots](#clips-and-screenshots)
- [Achievements](#achievements)
- [Signing in to Steam](#signing-in-to-steam)
- [The whole library](#the-whole-library)
- [Friends' activity](#friends-activity)
- [Steam's collections](#steams-collections)
- [ProtonDB chip](#protondb-chip)
- [Files](#files)
- [Reference](#reference)

## VDF formats

Steam uses two file formats. Most of its files are **text VDF** (`vdf.*`): an indented KeyValues format where each entry is a string key and either a string value or a nested block. The parser keeps each node's byte offsets in the source, so the editor can change one value in place while leaving every other byte alone. Keys are matched ignoring case, as Steam does. `#include` and `#base` directives are read over without being followed; the files the launcher touches don't rely on them.

`shortcuts.vdf` is **binary VDF** (`binaryvdf.*`): each field is a one-byte type tag, a NUL-terminated name and a typed value (NUL-terminated string, little-endian integers, and a few others). Maps end with `0x08`, and so does the file. The reader keeps every field in order with its raw bytes, so writing an unchanged document gives back the original file exactly.

Both readers leave untouched bytes exactly as they are. This keeps diffs minimal and the files readable to Steam if something ever needs manual repair.

## Finding Steam

`SteamLocate::find()` tries three locations: a configured path from `[steam] path` (with `~` expanded), then the native symlink at `~/.steam/steam`, then the Flatpak's folder at `~/.var/app/com.valvesoftware.Steam/.local/share/Steam`. A folder counts as a valid Steam installation only when it contains `steamapps/libraryfolders.vdf`; the first one that does wins.

The active user account comes from `[steam] user` (matched as an account ID or a SteamID64, whichever it looks like), falling back to the most recent login in `config/loginusers.vdf`. A configured user is accepted when `userdata/<id>` exists (`loginusers.vdf` isn't asked). If it doesn't, the install is reported as `userMissing` and the scan falls back to the most recent login that has a `userdata` folder (the status line says "using the most recent login"), so a wrong `[steam] user` makes Lattis read, and later write, another account's files. Only an install with no such login at all has no user, and so no play time, no launch options from `localconfig.vdf` and no shortcuts.

`runningPid()` reads `steam.pid`, then checks that `/proc/<pid>/exe` points to that installation's Steam binary (Steam leaves `steam.pid` behind after a crash, so the check matters). A Flatpak Steam runs in its own PID namespace and its PID isn't visible that way; for Flatpak, the function walks `/proc/*/exe` searching for the binary instead.

`SteamExitWatch` uses a Linux `pidfd` to be notified when Steam exits without polling. The library holds one of these and uses it to apply the queue of pending edits as soon as Steam closes.

## The Steam scan

`SteamScan::scan()` runs on a background thread. It takes the previous `SteamState` and a `SteamSettings`, finds Steam, and re-reads only the files whose `SteamStamp` (mtime and size) changed since last time. If the Steam folder changed entirely—different path, different installation—the previous state is discarded and everything is re-read.

The files it reads, in order:

- `steamapps/libraryfolders.vdf`: the list of library folders; the Steam folder's `steamapps/` is always first. Library folders for drives that aren't mounted are left out.
- `steamapps/appmanifest_<appid>.acf` for each app: name, install directory, `StateFlags` (fully installed, and the update bits, see [Updates](#updates)), `buildid` and `TargetBuildID`, `BytesToDownload`, `BytesToStage`, `BytesStaged`, size on disk.
- `userdata/<user>/localconfig.vdf`: launch options, play time (minutes) and last-played timestamp for each app, keyed by app ID. Shortcuts' entries are keyed by their signed app ID (the 32-bit app ID reinterpreted as a signed integer, as Steam stores it: the same number, different type).
- `userdata/<user>/config/shortcuts.vdf`: the non-Steam shortcuts.
- `config/config.vdf`: `CompatToolMapping`, which maps each app ID to the Proton version it runs with. App ID `0` is the default for every game that has no individual entry.
- `*/compatibilitytool.vdf` in each `compatibilitytools.d` folder: the installed compatibility tools and their display names.

`SteamState::games()` filters the manifest list to actual games: `isBlocked()` excludes Proton versions, Steam runtimes and redistributables by app ID range and name patterns. The tools list puts Valve's Protons first (Experimental, then Hotfix, then versions newest first with a natural-order collator), then custom tools. `valveToolName()` derives the internal name from the display name ("Proton 9.0" → `proton_9`).

`SteamState::watchPaths()` returns the folders and files the library should watch for changes so it knows when to run another scan.

## Updates

Whether a Steam game has an update comes from Steam's own files; Lattis never contacts Steam's servers, so a patch Steam hasn't seen yet shows nothing. `readManifest` turns `StateFlags` into `SteamApp::update`, a `GameUpdate` (the enum Epic games share, see [heroic.md](heroic.md#legendary-jobs); it was `SteamUpdate` before Epic got updates), checked in this order:

| State | When |
|---|---|
| `Paused` | bit `512`, or bit `1024` (update started) without bit `256` (update running). Pausing in Steam clears "running" and keeps "started"; no real manifest has had `512` |
| `Downloading` | bit `256` |
| `Waiting` | bit `2` (update required), or `TargetBuildID` not `0` and different from `buildid` |
| `None` | otherwise |

A game that's updating has lost bit `4` (fully installed) in some states, so it counts as installed when bit `4` is set or the state isn't `None` and `buildid` isn't `0` (a first install keeps `buildid` at `0`, so it stays not installed, but its update state still shows: the download bar says Installing). `updateBytes` (`BytesToDownload`) and `updatePercent` are set only while the state isn't `None`, because Steam keeps the last update's numbers after it finishes. `updatePercent` is `BytesStaged` / `BytesToStage`, which is what Steam shows; it falls back to the download bytes without staging sizes, and is `-1` without sizes.

**Steam rewrites the manifest only when an update starts or stops**, not while it runs: a running and a paused update have the same flags, and the bytes stay at their last value. So `SteamDownloads` (`steamdownloads.*`) tells them apart while an update has started:

- **Running or paused** comes from the end of `<Steam>/logs/content_log.txt` (the last 512 KB, read again when the file changes). The last `AppID <id> state changed :` line for the app says `Update Running` while it runs. The `update started : … stage <done>/<total>` line gives the stage total.
- **The percentage** is the allocated bytes (`st_blocks`, not file sizes: Steam preallocates its files, so sizes run about 30% ahead) of `steamapps/downloading/<appid>` over the stage total, summed on a background thread once a second while some update runs, and once when it pauses. That matched `BytesStaged` within 0.3% and Steam's own percentage exactly.
- It watches and polls nothing unless some Steam game's manifest says an update started. Without a stage total the percentage stays the manifest's.

`Library` hands it the games whose manifest state is `Downloading` or `Paused`, and overlays its result on them (`Library::updateDownloads()`, `applyDownloads()`), so the selected game and the list refresh by themselves.

**Starting an update.** `GameRunner::update(gameId)` is what the Launch button calls for a game with an update (`launch()` redirects there too): Waiting opens the game's page in Steam (`steam://nav/games/details/<id>`), where Steam's own Update button is; Downloading and Paused open Steam's downloads (`steam://open/downloads`). Steam ignores `steam://update/<id>` and `steam://install/<id>` on an installed game, and `steam://validate/<id>` would check every file first, so none of them is used.

## Non-Steam shortcuts

Proton games and Linux games added with the "+" button appear in Steam as non-Steam shortcuts in `shortcuts.vdf`. The launcher creates a shortcut for each such game when it's added, updates it when the title, program, start folder, launch options, icon or Proton version changes, and removes it (along with the `CompatToolMapping` entry) when the game is uninstalled.

Shortcut app IDs are assigned the same way Steam ROM Manager does: `crc32(exe_field + name)` with the top bit set, where `exe_field` is the program quoted in double quotes followed by any extra arguments. If the result collides with an existing shortcut's ID, it's incremented. This makes IDs stable: re-adding the same program with the same name produces the same ID. The 64-bit game ID that `steam://rungameid/` needs is a separate computation from the 32-bit app ID: `gameId()` derives it, and it differs from the app ID.

The `exe` field in shortcuts.vdf stores the program quoted, then any arguments that aren't in `LaunchOptions` (because Steam treats the two fields differently). `exeField()` builds the field from a program and arguments; `splitExe()` unpacks it back. The launcher keeps this split consistent so Steam reads it correctly.

`SteamShortcuts::add()`, `update()` and `remove()` each touch only the affected shortcut's bytes and leave the rest of the binary file intact. `remove()` renumbers the remaining shortcuts, as Steam does.

A Proton game that [runs with umu-launcher](launch.md#running-with-umu-launcher-umu) has no shortcut, so it is outside this sync altogether: `shortcutSyncGames()` leaves it out, its launch options and Proton version are never queued for Steam, and the scan doesn't warn that it has no shortcut. Its `shortcut` ID stays in the game file (the snapshot reads it as 0, so nothing treats it as "in Steam"), and `takenShortcutIds()` still counts it, so a new shortcut never takes the ID. Switching is `LibraryStore::switchRunWith()`, run by `saveGame()` before the values are written. To umu, the game goes into the record's `removed` list, so the sync removes the shortcut when Steam is closed (the dialog has made sure of that; with no Steam found nothing is removed). Back to Steam, an ID in `removed` is taken out again and the sync adds the shortcut with the same ID; a game that never had one gets a new ID, as when added. With no Steam, adding a umu game skips the Steam checks (`install`, `shortcutsOk`, a shortcut already having the program) that a Steam game needs.

Proton mod managers ([library.md](library.md#mod-managers), which also says when umu-launcher takes them out of it) have shortcuts of the same kind and go through the same sync and queue; they differ in two ways. A manager that shares a game's prefix has [the prefix variable](#the-prefix-variable) in its shortcut's launch options and the game's Proton version. And the shortcut stays visible in Steam: the current client ignores `IsHidden` and keeps hidden games in a cloud collection the launcher doesn't write. "Add existing shortcuts" skips a manager's shortcut and offers "Add as mod manager" for a Windows program.

## The launch options sync

Launch options and Proton versions each live in two places: the game file (`launch_options`, `proton`) and Steam's files (localconfig.vdf for launch options, config.vdf's `CompatToolMapping` for Proton). Either side can be changed independently: the user can edit the game file in the launcher, or change settings inside Steam. The sync record (`SteamSync::Record`, stored in the state dir as `steam-sync-<data dir key>.toml`) is what lets the launcher tell which side changed.

For each value, the comparison is:

| Game file | Steam | Record | What happens |
|---|---|---|---|
| Same as Steam | — | — | In sync; record updated |
| Differs | Same as record | Present | Changed in the launcher; queued for Steam |
| — | Differs from record | Present | Changed in Steam; copied to the game file |
| Both differ | Differs from record | Present | Steam wins; copied to the game file |
| — | — | Absent | Game file value queued; no game file value → Steam's copied |

`SteamSync::sync()` walks every game and produces a `Result` with two maps: `queued` (game id → the keys that need to go to Steam) and `copies` (game id → the values to write back into the game file). The library applies the copies and stores the queue for later. A Proton game's shortcut follows the same table field by field, plus a few extra cases: a shortcut with no record and not in Steam is added; a shortcut that was deleted in Steam but has a record marks the game `installed = false`.

`SteamSync::apply()` writes the queue to Steam's files. It writes `shortcuts.vdf` first, then `localconfig.vdf`, then `config.vdf` (CompatToolMapping). The order matters: a new shortcut's Proton version in `config.vdf` should follow the shortcut being created. Each file is re-parsed after the edit to confirm correctness, backed up once into `backupDir` under its path within the Steam folder (an existing backup is kept), and replaced atomically. Before and again immediately before each file is written, `steamRunning` is called: Steam overwrites its files on exit, so nothing is written while it runs. An `Edit` carries the value Steam had at the last scan; if the file now says something different, the edit is set aside as stale for the next scan rather than overwriting the newer value.

The record's `kept` table lists the app IDs of [mod managers' shortcuts](library.md#mod-managers) the user chose to leave in Steam.

The record also names the Steam account it describes (`steam_user`, the account id that is the `userdata/` folder's name), because shortcuts, launch options and play time are per account while the record is per library. `readRecord()` takes the active account and reads a record of another account as empty (with a log line), as it does one of another library; the next write then names the new account. A record with no `steam_user` (written before it existed) is taken to be the current account's, and with no account asked for (Steam not found) the record is kept as it is. A missing `shortcuts.vdf` reads as "no shortcuts yet" (`shortcutsOk`), and `SteamState::shortcutsMissing` marks it: while the record lists shortcuts, `sync()` treats the shortcuts as unknown (as for an unreadable file), so a vanished file never marks games not installed. Without it the account switch would: Steam's other account has no shortcuts, so every Proton game's shortcut would look deleted, and when the first account came back the shortcuts would be queued for removal.

The record lives in the state dir, not the data dir, and includes the library's ID. This means: after a backup restore on a new computer the state dir is fresh (no record), so the game files' values are queued back to Steam instead of being overwritten by what Steam had at restore time. And a newly created library at the same path as an old one doesn't inherit the old record, since the IDs won't match.

A restore on the same computer finds the old record, which describes the game files from before the restore. Read as it is, every value the backup has that differs from Steam's would look changed in Lattis and be queued, including a value the backup lacks, which would clear Steam's. So a library Import marks the record (`after_import = true`, `Record::afterImport`; `LibraryStore::markImported()` from the restart that follows the Import). The next `sync()` that has all of Steam's files read compares launch options and Proton versions as with no record (the last row of the table): it starts from empty `launchOptions` and `proton` maps, and ignores those two fields of each shortcut's record, keeping the rest of it (which shortcuts are Lattis's, the prefix folder). Its result drops the mark. Until Steam's files can be read, the mark stays.

The notification center's list (`Library::steamWaiting`, which also drives the bell's count, the toolbar notice and the app menu's "Apply N Steam changes") leaves out Steam games that aren't installed: Steam reads their values only to start them, so they're no reason to close it. They stay in `steamQueued` (and their `pendingEdits`), are written by the next `applySteamQueue()` when Steam closes, and join the list once installed.

## The prefix variable

`STEAM_COMPAT_DATA_PATH` in a shortcut's launch options tells Proton which folder is the prefix. Lattis writes it for a Proton game with a [chosen folder](library.md#a-chosen-prefix-folder), and for a mod manager in a game's prefix.

`LaunchOptions::withPrefix(options, folder)` puts `STEAM_COMPAT_DATA_PATH="<folder>"` in front, adding `%command%` if there is none. Steam hands the options to a shell, so `\`, `"`, `$` and backticks are escaped. `withoutPrefix(options, only)` takes the variable out from before `%command%` (without one, from the leading assignments), all of them or just where it names `only`; `prefixIn()` reads the folder and `setsPrefix()` says whether it's there.

`ShortcutGame::launchOptions` is the file's and never holds Lattis's variable; `prefixDir` is the folder, and `steamLaunchOptions()` is what Steam should have (`writesPrefix` is false for a game with no Proton version, which gets no variable). The sync compares and writes that, and:

- **Whose it is.** While `prefixDir` is set, any `STEAM_COMPAT_DATA_PATH` in Steam's options is Lattis's and is stripped from what is copied back. Once it's unset, the folder in the record's `prefixDir` is still stripped until Steam has been told. Otherwise a variable is the user's and is copied like any option.
- **Changed or dropped in Steam's Properties** with nothing else changed: the game file is right, so it is queued and written back, with nothing copied. Other options changed along with it are copied (without the variable), and the next pass queues the variable.
- **No record**, and a game file with a folder but no launch options: Steam's options are copied rather than written over.
- **The queue** names `prefix_dir` when the variable differs and `launch_options` when the rest does. Both are written as the launch options. Settings → Steam shows the first as **Prefix** with the two folders.
- **Undo** (`undoSteamQueue()`) puts a game's `prefix_dir` back to the record's when it differs: the folder was changed here since Steam last matched. After a [move](library.md#moving-a-prefix) it is refused for every game and manager whose paths changed, while the queue still names the folder, program, start folder or launch options, as the record's values point at the old folder.
- **A shortcut kept after its prefix was deleted** (the game removed from the library): the record's `[unprefix]` keeps `{title, folder}` per app ID, queued as `unprefix:<appid>` while Steam's variable names that folder. Applying it removes the variable and adds no shortcut record. Undo drops the entry, and adding the shortcut back copies its options without the variable.

The record keeps `prefix_dir` per shortcut: the game's folder the last time the launch options matched.

`SteamScan::toolFolders(state, tool)` is where an installed tool lives (a Valve Proton's install folder, or a `compatibilitytool.vdf`'s `install_path`), and `SteamScan::toolsIn(dirs)` reads the tools in some `compatibilitytools.d` folders when there's no Steam to scan; both serve the Proton versions umu can run ([launch.md](launch.md#running-with-umu-launcher-umu)).

`SteamScan::prefixVersion(state, tool)` is the `CURRENT_PREFIX_VERSION` in an installed compatibility tool's `proton` script, which is what that Proton writes in a prefix's `version` file.

## Art in Steam's grid

Steam's UI shows art for non-Steam shortcuts if the files exist in `userdata/<user>/config/grid/`. `SteamArt::writeGrid()` keeps that folder in step with the launcher's art for every Proton game:

- A kind (hero, cover, logo, icon) that has no grid file gets one written from the game's art. Hero, cover and logo are written as PNG or JPEG (other formats are converted to PNG); icons are always written as PNG.
- A kind the launcher wrote follows the source art: rewritten when the source changes, deleted when the art or the game is gone from the library.
- Any file the launcher didn't write is never touched, and neither is a file the launcher wrote but that has since changed size or mtime—that file is the user's now, and `GridFile`'s recorded size and mtime are how the launcher detects the replacement.

For Steam games (not shortcuts), the launcher copies art once into `art/<id>/` during the scan. It checks `userdata/<user>/config/grid/` first for custom art, then `appcache/librarycache/<appid>/` where Steam caches downloaded art. The library cache stores files either in the main `<appid>/` folder or in one of several hashed subfolders; when there are multiple versions, the launcher takes the one with the latest mtime.

## Launch option presets

A preset is a named combination of environment variable assignments (before `%command%`), a wrapper program (just before `%command%`) and arguments (just after it). The built-in presets are mangohud, gamemode and a `PROTON_*` variable group for Wayland (which does nothing for Linux games and is Proton-only). Users can add their own presets in `[presets.<id>]` (`[steam.presets.<id>]` is still read, and loses to it) or change a built-in by setting only the keys they want different.

**The New preset dialog.** `checkSteamPreset(draft, existing, editing)` turns the dialog's text (a name, a description kept as the preset's `note`, `NAME=value` lines, shell-style words for the wrapper and arguments) into a `SteamPreset` with an error per field (a name another preset has, a line that isn't `NAME=value`, an unclosed quote); `ok()` also needs a name and something to add. A new preset's id is the name lowercased with runs of other characters turned into `-`, and `-2`, `-3` when taken; an edited one keeps its id. `steamPresetToml()` gives the keys of its `[presets.<id>]` table. `Library::checkSteamPreset()` (also `launch`, the preset's `describe()`), `saveSteamPreset()` and `removeSteamPreset()` are what `SteamPresetDialog.qml` and the row menu call. Saving replaces the whole table with `TomlPatch::setTable()` (then drops a `[steam.presets.<id>]` of the same id, which would be merged under it), removing uses `removeTable()`, and removing a preset also takes it out of every list of ticks (`default_presets`, `default_proton_presets`, `default_linux_presets` and `[heroic] default_presets`). A preset written as an inline table (`[presets]` with `a = { … }`) has no header to replace, so it's refused with the file's own wording and left to be edited by hand. A built-in preset's `changed` flag (in `Library::steam().presets`) says its table differs from the built-in one, which is when the menu offers going back.

`LaunchOptions::isOn()` checks whether all of a preset's parts appear in a launch options string, at their expected positions. `turnOn()` adds what's missing; `turnOff()` removes the preset's parts and removes `%command%` too when nothing is left before it, so a round-trip gives back the original string.

Each kind of new game has its own list of ticked presets: Steam games `SteamSettings::defaultPresets` (`default_presets`), Proton games `defaultProtonPresets` (`default_proton_presets`), Linux and Flatpak games `defaultLinuxPresets` (`default_linux_presets`), all under `[steam]`, and Epic games `HeroicSettings::defaultPresets` (`[heroic] default_presets`, edited with `Library::setHeroicValue`; applied to an installed game the first time it is seen, see [First sight](heroic.md#first-sight-epics-ticked-presets)). A Proton or Linux key that is absent reads as a copy of `default_presets` (the file is not rewritten; `protonPresetsInFile` and `linuxPresetsInFile` say whether the key is there), an absent Epic key reads as empty, and an empty list is written as `[]`. Writing `default_presets` first gives an absent Proton or Linux key its own copy, so editing Steam's ticks never moves theirs. `SteamSync::withDefaults(options, settings, presets, forLinux, forFlatpak)` turns on the ids in the list its caller passes, which takes the current launch options in Steam and turns on any missing defaults. Linux games skip the Proton-only presets, and Flatpak games also every wrapper but GameMode's (`SteamPreset::worksInFlatpak()`).

## Clips and screenshots

A Steam game's page shows the user's own Steam clips (Game Recording), read from Steam's files and never changed. `SteamMedia::listClips(install, appId)` looks in `userdata/<user>/gamerecordings/clips/` for folders named `clip_<appId>_<yyyyMMdd_HHmmss>`, and also in the folder `BackgroundRecordPath` names in `localconfig.vdf` (`GameRecording`) when Settings → Game Recording moved the recordings; clips made before the move stay in userdata, so both are read. A clip is kept only when it has a `video/bg_*` folder with a `session.mpd` whose `mediaPresentationDuration` is positive and an `init-stream0.m4s` with chunks. Anything else (a half-written or broken clip) is skipped. The list is newest first, each with its `thumbnail.jpg` (if any), video folder, length and time.

**Why the manifest isn't played.** The clip is DASH: `init-stream0.m4s` and `chunk-stream0-*.m4s` for video, `stream1` for audio. Handing `session.mpd` to Qt or ffmpeg reads only the first ~3 s. `remuxClip(clip, ffmpeg, outPath)` instead joins each stream's init and chunks in name order into a temporary file and runs `ffmpeg -c copy` over the two (no re-encoding, about a second for a long clip), writing an MP4 the player can seek in. It returns an error text, empty on success, and kills ffmpeg after 60 s. It runs on a worker thread through `Library::prepareClip(token, videoDir, ffmpeg)` into `<cacheDir>/clips/`, where one clip exists at a time (the folder is emptied before each run, so a crash leaves nothing stale), and `clipPrepared(token, path, error)` answers; the token lets the viewer ignore an answer for a clip it has already left. `Library::discardClip(path)` deletes the temp file, only inside that folder.

**Screenshots.** `SteamMedia::listScreenshots(install, appId)` lists the `.jpg` and `.png` files in `userdata/<user>/760/remote/<appId>/screenshots/` (not its `thumbnails/` folder: Steam's are 200×112, too small for a tile, so the row decodes the full file at the tile's size). The time comes from the name (`yyyyMMddHHmmss_N.jpg`), else the file's modified time; newest first.

**The whole library.** `SteamMedia::listAll(install)` reads every app's clips and screenshots in one pass for the Gallery: it lists `clips/` in each recording root once, taking the app ID from each `clip_<appId>_<stamp>` name, and `760/remote/` once, taking it from each folder name (a name that isn't a number is skipped). It returns a `QHash<quint64, AppMedia>`, each app's `clips` and `screenshots` newest first, the same as `listClips` and `listScreenshots` give for it; mapping an app ID to a library game, and leaving out the ones the library doesn't have, is `Library::allMedia()`'s job. Times from names are built with `localDateTime()` (core.md) because `QDateTime::fromString` costs about half a millisecond each, and a library can hold thousands.

`Library::media(gameId)` lists a Steam game's clips and screenshots on a worker thread and answers with `mediaReady(id, items)`, one list newest first, each item with a `kind` (`clip` or `screenshot`); any other game gets an empty list. ffmpeg comes from `FfmpegTool` (see [install](install.md#ffmpeg)). Qt Multimedia is not linked: `MediaViewer.qml` imports it, so it loads with the viewer on the first clip.

## Achievements

A Steam game's page shows its achievements, read from the files the Steam client keeps under the Steam root (read only, nothing written). No Web API key, public profile or login is involved. `SteamAchievements::readAchievements(install, appId, language)` reads two binary KeyValues files with `BinaryVdf` and returns an empty list when there is no Steam user, no schema file or no achievements in it:

- `appcache/stats/UserGameStatsSchema_<appid>.bin`: the list. Every stat of `type` `ACHIEVEMENTS` (the text, or the number 4) has `bits`, each `<bit>` with the API `name` and a `display` holding `name` and `desc` (maps of language to text), `hidden`, `icon` and `icon_gray`. The bits are read from every such stat, not only stat 0: a game can split its achievements over several stats, and the progress file uses the same bit numbers.
- `appcache/stats/UserGameStats_<accountid>_<appid>.bin`: the picked user's progress. `cache` → `<stat id>` → `data` is an int32 with one bit per achievement, and `AchievementTimes` → `<bit>` is the Unix time of the unlock. A schema with no progress file means all locked.

The text is in Steam's language (`steamLanguage()` reads `language` from `registry.vdf`: `~/.steam/registry.vdf`, or the Flatpak's under `~/.var/app/com.valvesoftware.Steam/.steam/`), then `english`, then the first text there is. The order is unlocked first (newest first), then locked in the schema's order, hidden ones last. Icons are not on disk: `iconUrl` is `https://shared.fastly.steamstatic.com/community_assets/images/apps/<appid>/<icon>`, `icon` when unlocked and `icon_gray` when locked. `iconFallbackUrl` is the same file on `https://cdn.fastly.steamstatic.com/steamcommunity/public/images/apps/`, which QML switches to after a failed load (some icons are only on one host). They are the only network use, loaded by QML through `ThumbnailCache`.

`Library::achievements(gameId)` reads the lists on a worker thread when a Steam game's page is shown and answers with `achievementsReady(id, list)`, in the style of `pageHistory`; nothing is read at startup, cached or watched. A game that isn't Steam's gets an empty list. Once the local list is out, the rarity fetcher (`Library::setRarityFetcher`, wired in `Services` to `MetadataHttp::steamWeb`) asks `ISteamUserStats/GetGlobalAchievementPercentagesForApp/v2` (no key needed) and the list is emitted again with a `percent` (0–100) on each achievement the answer names; a failed lookup, or a fixture run, leaves the list as it was. `SteamWebApi::parseAchievementPercentages` reads the answer. The fixtures are in `tests/data/steam/appcache/stats/`, written by `make-fixtures.py` beside them.

## Status

`SteamStatus` (`steamstatus.*`, a QML singleton) reads the user's chosen status from Steam's files and sets it through `steam://` URLs. The status is `ePersonaState` in the JSON string `UserLocalConfigStore` → `WebStorage` → `FriendStoreLocalPrefs_<account id>` of `install.userId`'s `userdata/<id>/config/localconfig.vdf` (no sign-in or network needed). `1` is `online`, `7` `invisible`, and `2`–`6` (`3` is Away; the rest are older clients' or other devices' values) `away`; `0`, anything else, a missing file or key, bad JSON or bad VDF is an empty status (no warning).

- **Reading:** `Vdf::parse` on the whole file, about 1 ms for the 170 KB file Steam keeps, so no string search is needed. The file is read once at `start()`, then after each change.
- **Watching:** Steam replaces the file on each save (the inode changes), which drops a file watch. The watcher holds the file and its `config` folder, events restart a 200 ms debounce, and every refresh adds back whichever of the two is missing (a file or folder that appeared since, too, with a read). A change of `install.userId` moves the watch to the new account's file.
- **Picture:** `avatar` is the file URL of `<Steam root>/config/avatarcache/<steamid64>.png` (steamid64 is 76561197960265728 + the account id) with a `?v=<inode>-<mtime>-<size>` query, so QML's image cache loads a replaced file again; empty when the file is missing. Its folder and file are watched like the config file's, and `changed` fires when the URL does. Steam may refresh the file only at its start.
- **Steam closed:** `running` is the `Source`'s `running()`, and `status` is empty while it is false, as the file keeps the last status. Nothing else signals Steam starting or closing, or a change of account, so a 5 s timer rechecks both (without reading the file unless the path or its watch changed).
- **Setting:** `setStatus("online"|"away"|"invisible")` and `openFriends()` hand `steam://friends/status/<name>` and `steam://open/friends` to the `Source`'s `open`, which `Services` wires to `GameRunner::openSteamUrl` (`runSteam` with the bare URL: neither opens a window, so no `-silent`; it also starts Steam when closed). `busy` doesn't work in Steam and isn't accepted. They return the error text, or empty. `status` changes only when the file does, never on a call.
- **Startup:** nothing is created or read before the QML singleton is first used; the toolbar's button (when shown) is the first user, after the first frame.

## Signing in to Steam

`SteamAuth` signs in to the account through Steam's QR flow, so Lattis never sees the password, as a **web browser session**: the one steampowered.com makes when its login QR is scanned. It talks to three hosts through [`Http`](core.md#network-requests), with no timeout or size limit of its own, all by its own `QNetworkAccessManager` with an in-memory cookie jar (cleared on sign-in, sign-out and every `finalizelogin`):

- `api.steampowered.com` (`apiBase`): every call is a form POST of `input_json={…}` to `/IAuthenticationService/<method>/v1/`, answered in JSON with the result code in the `x-eresult` header (1 is OK, always HTTP 200).
- `login.steampowered.com` (`loginBase`): `/jwt/refresh` and `/jwt/finalizelogin`.
- `store.steampowered.com` (`storeBase`) and the other hosts `finalizelogin` names (community, help, checkout…): the transfer posts that set the cookies.

The bases are constructor parameters so tests point all three at one `FakeHttpServer` (`tests/steamsession.h` has the canned login and cookie answers); a `LATTIS_STEAM_WEB_FIXTURES` run never calls `SteamAuth` at all (below). Every request to `*.steampowered.com`, `steamcommunity.com` or one of the three bases carries a fixed Firefox-on-Linux `User-Agent` (`kUserAgent`, bumped now and then) with `Origin`/`Referer` of the store; nothing sent to another host does, and a transfer URL outside Steam's domains is skipped, so the nonce and `auth` never leave Steam.

- `startSignIn()` calls `BeginAuthSessionViaQR` with `platform_type` 2 (WebBrowser), `website_id` `Store`, and `device_details` of the user agent as the device name (Steam shows it on the authorized devices page as a browser). It exposes `challengeUrl()`, which QML draws as a QR code, and `status()` `Waiting`. It polls `PollAuthSessionStatus` at the answer's `interval`; the code rotates about every 20 s, and a `new_challenge_url` replaces it with `new_client_id` polled from then on. Approval answers the refresh token, an access token and the account name; the account's SteamID64 is the refresh token's `sub` claim (`parseToken()` reads `sub` and `exp`). Eresult 27 or 9 is an expired code (`CodeExpired`; `startSignIn()` again makes a fresh one), `cancel()` stops and goes back to `SignedOut`. A refresh token Lattis can't read ends the sign-in with an error and drops the code like every other end. A poll that fails five times in a row ends the sign-in with `error()`.
- The refresh token (about 212 days) goes to `SecretStore` as one item labelled "Lattis Steam sign-in" with the attributes `application=lattis` and `steamid=<id>`, written on a worker thread (the keyring jobs, store and delete, run one after another in the order asked, so a sign-out's delete always follows a pending store); `keyringRefused()` is true when a keyring answered but refused the write, and the Steam page then says the sign-in lasts only until Lattis quits; `keptInKeyring()` says whether it reached a real keyring. Without one the session lasts until Lattis quits. It is never written to a file, a log or a request path (it travels only in a POST body).
- `restore(steamId)` reads that item on a worker thread (`restored` is emitted when it is done); a token past its `exp` is deleted and the status is `TokenRefused`. An item of another account is ignored.
- `accessToken(context, done)` calls back with a Web API token (about 24 h, in memory, renewed a minute early); calls made while a renewal runs share it. Steam gives a browser session no Web API token of its own and `GenerateAccessTokenForApp` refuses its refresh token (eresult 15), so the token is the JWT inside the store's `steamLoginSecure` cookie (`<steamid>||<jwt>`, URL-encoded), which works as `access_token=` for every call the library makes. With no cookie yet, `finalizelogin` runs first: `POST /jwt/finalizelogin` (`nonce` the refresh token, a random `sessionid`, `redir`) answers `transfer_info[]`, and each transfer is posted (`nonce`, `auth`, `steamID`) to set the cookie on its domain. With a cookie, `GET /jwt/refresh?redir=<store>` renews it as an open steampowered.com tab does (redirects through `settoken` to fresh cookies); if no valid cookie results, `finalizelogin` runs again from the kept refresh token. Steam refusing the refresh token (any result but a transient one: 2, 3, 16, 20, 84) deletes the item, forgets the tokens and sets `TokenRefused` with "Your Steam sign-in expired"; a network error or a transient result only fails that call. Cookies and the token are never written anywhere; a restored session starts with no cookies, so the first `accessToken()` runs `finalizelogin`.
- A kept token whose `aud` includes `client` or `mobile` (from the two earlier app-type sign-ins) is used until Steam refuses it (`refreshAppToken()`, `GenerateAccessTokenForApp` as before), then dropped as above; **Sign in** makes a browser one.
- `signOut()` deletes the item and forgets every token. It and `cancel()` answer every callback still waiting for an access token with the error "Signed out", so a sync in flight ends as `Failed` instead of staying in `Syncing`. Revoking the session at Steam is the user's to do on Steam's authorized devices page.

`tests/steamauth_test.cpp` runs it against a fake server (`FakeHttpServer` with `x-eresult` headers, the login and transfer answers of `tests/steamsession.h`) and an in-memory store.

## The whole library

The scan only reads Steam's files on disk. The games the account owns but has not installed, and the ones a Steam Family shares with it, come from Valve's Web API, fetched on their own schedule into a cache the scan merges.

**`steamwebapi.*`** holds the request paths and the pure parsers, and the cache. A request is a path and a `QUrlQuery`; the access token or the key is in the query, so `MetadataHttp::steamWeb()` logs the path alone (and strips the query from Qt's error text). `Auth` is the access token of a sign-in, or the user's own Web API key (`key=`).

| Request | Used for |
|---|---|
| `IPlayerService/GetOwnedGames/v1` (`include_appinfo`, `include_played_free_games`, `skip_unvetted_apps=0`) | the owned games, with play time and last played; works with a token or a key |
| `IFamilyGroupsService/GetFamilyGroupForUser/v1`, `GetFamilyGroup/v1`, `ISteamUserOAuth/GetUserSummaries/v1` | the family group, its members and their names (token only) |
| `ISteamUser/GetPlayerSummaries/v2` | names of cached lenders still unnamed, on a sync with the web key only |
| `IFamilyGroupsService/GetSharedLibraryApps/v1` (`include_own=1`) | the apps with `owner_steamids` and `app_type`; an app whose owners include the user is the user's own (token only) |
| `IClientCommService/GetClientAppList/v1` (`fields=games`) | install sizes (`bytes_required`) (token only) |
| `IStoreBrowseService/GetItems/v1` | each owned app's store `type`, 100 apps a request; 0 is a game, an app the store no longer shows is `kTypeNoStoreData` and counts as a game |

`parseOwnedGames()` and `parseSharedApps()` return `ok` when the answer has the shape of one. An answer with no games (`{"response":{}}`, which is also what a private Game details profile gives) is `ok` with no items.

**The cache** is `<cache dir>/steam-library-<key>.json`, one per library so a new library never inherits another's games (a library without one starts from a copy of the old shared `steam-library.json`, `adoptLegacyCache`; a last fetch without its cache is ignored, so the next check fetches; `Cache`: `fetched`, the account, the owned games, the shared apps, the members' names, the sizes and the types). A part that failed or came back empty keeps what the fetch before it brought, so an outage, a privacy setting or an expired sign-in never empties the library; the types are asked once per app.

**`SteamLibrarySync`** (`steamlibrarysync.*`) fetches. `startDaily()` (called from `Services` right after the first frame) checks 10 s later, and then each time a day has passed since `last_fetch` in the state file (`steam-library-<data dir key>.toml`, which also holds `signed_in`, the account that signed in here); `syncNow()` fetches whatever the date says. Nothing is fetched while the setup guide is pending, when `[steam] whole_library` is `false`, or without an account. Which credentials it uses:

1. A signed-in `SteamAuth` (access token from the refresh token): the owned games, the family and the sizes.
2. Otherwise `steam_web_key` from `credentials.toml`: the owned games only.
3. Neither: nothing is requested (`Outcome::NotConfigured`). The keyring is read only for an account that signed in here before (`signed_in`, with its `account_name` for the Settings label, read back by `startDaily()` at startup so the sign-in shows before the next fetch) or when `syncNow()` is pressed, so a user who never signs in is never shown an unlock prompt. A refresh token Steam refuses ends in `SignInExpired` (or in the key, if one is set).

The outcome (`Synced`, `NotConfigured`, `NoAccount`, `SignInExpired`, `NoGames`, `Failed`), `error()`, `lastFetch()` and `gameCount()` are for the settings page. A fetch that lost a part does not move `last_fetch`, so it is tried again at the next start. When the cache changed, the `changed` callback asks the library to scan again.

**`LATTIS_STEAM_WEB_FIXTURES=<dir>`** answers every request from `<dir>/<Interface>-<Method>-<version>.json` (`IPlayerService-GetOwnedGames-v1.json`; a missing file is `{"response":{}}`) and uses an in-memory secret store, so a run never reaches the network or the keyring. A `signin.json` in it (`{"account_name": "…"}`) stands for a signed-in account; with a `"state"` (`expired`, `again`, `private`) it shows that problem, `signed_out` means no account, and `"keyring": false` pretends there is no keyring. In this mode the QR popup shows a fake code for `https://s.team/q/1/1234567890123456789`.

**`SteamLibrary`** (`steamlibrary.*`) is what QML binds to: `authState` (`signed_out`, `waiting`, `signed_in`; `expired` is a QR code that ran out, `refused` a sign-in Steam no longer accepts), `accountName`, `qrPath` and `qrSize` (the code as SVG path data from `core/qrcode`, drawn in a `Shape`), `statusLine` ("N games · synced X ago", refreshed every minute), `messageKind`/`message` (`expired`, `again`, `private`, `empty`, `failed`), `keyringAvailable`, `hasKey`, `webKey`. `signIn()` starts the QR flow and syncs when it ends, unless the setup guide holds the fetch; `setWebKey()` writes `[steam] web_key` to `credentials.toml`. While the setup guide is open, `dailyCheck()` looks again after 60 s instead of waiting a day. The app's instance wraps `SteamLibrarySync::instance()`; the constructor that takes a `SteamLibrarySync` is for tests, which make one per case against a local server.

The merge is described in [library.md](library.md#the-whole-steam-library).

## Friends' activity

`SteamFriends` (`steamfriends.*`) keeps which friends play which game. It uses the Web API key only: never the QR sign-in or `SteamAuth`, as `GetFriendsGameplayInfo` refuses a key. Friends who hide their Game details are simply missing.

- **Fetch:** `GetFriendList`, `GetPlayerSummaries` (100 ids a call) and `GetOwnedGames` once per friend (`friendGamesRequest()`: played free games, unvetted apps, no names), one request at a time, `requestIntervalMs` (1 s) apart, through `MetadataHttp::steamWeb` so the key stays out of logs. `startDaily()` (10 s after the first frame) fetches when the cache is a day old; `syncNow()` (Sync now, and saving a key) fetches at once. Nothing is sent when `[steam] friends_activity` is `false`, without a key, or without an account. A 429 ends the fetch and keeps what it has.
- **Groups:** `groupOf()`: `playtime_2weeks` above 0 is recent; otherwise `playtime_forever` above 0 is previous; owned and unplayed isn't kept.
- **Cache:** `<cache dir>/steam-friends-<data dir key>.json` (`FriendsCache`), never in a backup. A friend whose answer failed or came back empty (a private profile looks the same) keeps their last games; a friend who left the list is dropped. A failed part leaves `fetched` as it was, so the next start tries again. An empty or unreadable friend list changes nothing. The cache of another account is ignored.
- **Pictures:** `avatarmedium`, saved as `<cache dir>/steam-avatars/<file name>` (the name carries the hash) once (over `https:` only, [`MetadataHttp::download`](metadata.md#the-http-layer)'s rule; a refused one stays missing), and removed when no friend in any data dir's `steam-friends-*.json` and no contact in any `steam-contacts-*.json` uses them (every data dir shares the folder). The daily check fetches pictures missing between fetches. A fixture run copies `avatars/<file name>` from the fixture folder, or makes a plain one on the spot.
- **Lookup:** `friendsOf(appId)` reads the cache and sends nothing: `playing`, `recent` (most played in the last two weeks first) and `previous` (most total play first). A friend playing now is also in the group their play time gives. `playingNow()` lists everyone in a game.
- **Playing now:** `refreshPlaying()` asks the summaries' `gameid` (one request per 100 friends) at most once per `playingIntervalMs` (a minute), never during a fetch. Nothing calls it on a timer: whatever shows the data calls it while it is visible. `changed()` is emitted when the cache or who plays changes.
- **QML side:** `FriendsActivity` (`friendsactivity.*`, a QML singleton) wraps `SteamFriends`: `forGame(appId)` returns `{playing, recent, previous}` as lists of `{steamId, name, avatar, recentMinutes, totalMinutes, gameName, online}`, `playedCount(appId)` the friends in `recent` plus `previous` (0 when `enabled()` is false: no key, or `[steam] friends_activity` off), `refreshPlaying()`, `openChat()` and `openFriendsWhoPlay()` (`steam://` URLs through the setup's open function). `changed()` follows `SteamFriends::changed()`. The Friends panel is `FriendsPanel.qml`; the `friends_playing` field is in `GameFields`.
- **Fixtures:** a call with a `steamid` first looks for `<Interface>-<Method>-<version>-<steamid>.json`, so each friend can have their own `GetOwnedGames` answer. A call with a `steamid2` (a chat's other side) is looked up the same way.

### Friends' messages

`SteamWebApi` has the requests and parsers for `IFriendMessagesService`, which Steam doesn't document: it is an unofficial endpoint that Steam can change, so a parser accepts only the shape the spike saw and treats anything else as a failed poll, never as "nobody wrote". They are read with the QR sign-in's access token (`SteamAuth::accessToken()`, as `access_token=`), never the Web API key.

- **`activeMessageSessionsRequest(since, token)`** (`GetActiveMessageSessions/v1`, `lastmessage_since`) and `parseMessageSessions()`: `MessageSessions{ok, items, timestamp}`, each `MessageSession{accountId, lastMessage, lastView, unread}` (`steamId()` adds `kAccountIdBase`). `timestamp` is Steam's clock, the next call's `since`. A session with no account id is skipped. A friend has unread messages when `unread` is above 0.
- **`recentMessagesRequest(self, friend, count, token)`** (`GetRecentMessages/v1`: `steamid1`, `steamid2`, `count`, `most_recent_conversation=1`, `bbcode_format=0`) and `parseRecentMessages()`: `RecentMessages{ok, items, moreAvailable}`, each `ChatMessage{accountId, timestamp, text}`.
- **Answers:** both parsers read the body bare or wrapped in `response`. An empty array is `ok` with no items; a body without the array (`{}`, `{"response":{}}`, another type) is not `ok`. A good answer is HTTP 200 with `x-eresult` 1 (`kEresultOk`): `MetadataReply::eresult` carries the header (0 when there is none), and a 200 with another eresult has no array. A refused token is an HTTP error in `MetadataReply::error`, as for any Steam request. Fixture answers have eresult 1.

### The messages poll

`SteamMessages` (`steammessages.*`, a singleton made after the first frame like `SteamFriends`) keeps who has written and not been read. It needs the sign-in: `Setup::accessToken` calls back with a token, or with an empty one when the user isn't signed in (or Steam refused the token), and then it sends nothing, shows nothing and counts no failure. It never asks the keyring: only an account that is already signed in is polled. `start()` schedules the first poll 10 s after the first frame; each poll schedules the next, so there is never more than one running.

- **How often:** `Setup::activeIntervalMs` (30 s) while the application is active, `pollIntervalMs` (60 s) otherwise, read when a poll ends. Active is `Setup::active`, which `Services` sets to `QGuiApplication::applicationState() == Qt::ApplicationActive`: a Lattis window has focus. A failed poll waits its backoff instead (below), whichever state it is in.
- **Becoming active:** `Services` connects `applicationStateChanged` to `activeChanged()`. Gaining focus polls at once, but never sooner than `minGapMs` (10 s) after the last poll *started*: inside that gap the poll is scheduled for when it has passed, not skipped, so rapid alt-tabbing asks Steam at most once per gap. It does nothing before the first poll (that stays 10 s after the first frame), while a poll runs, while backed off after a failure, with no sign-in or setup guide open, or with Friend messages off. `Setup::nowMs` is the clock for the gap (tests set it; the default is steady time).

- **The rule:** a friend is unread when `unread_message_count` is above 0 (settled by the spike). A session with 0 is not listed.
- **What it asks:** `GetActiveMessageSessions` with `lastmessage_since` set to the last good answer's `timestamp` while nobody is unread. While anyone is unread it asks for everything (`since` 0) and replaces its list: reading a conversation on another device moves `last_view`, not `last_message`, so an incremental answer would never say the row is gone. A poll costs one request.
- **Text:** with `[steam] message_text` on (the default), each unread friend's newest message is read with `GetRecentMessages` (`count=1`), one at a time, once per `last_message`. It lives in memory only: it is never logged (the log has statuses and eresults) and never written to the cache. With it off nothing is asked and `text` is empty.
- **Backoff:** a failed poll (a network error, HTTP 429 or any other error status, an `x-eresult` other than 1, an answer of the wrong shape, or a failed text fetch) waits `backoffMs` (60 s, 2 min, 5 min, then 5 min again) instead of `pollIntervalMs` (60 s). A good poll resets it. A missing `x-eresult` header is not an eresult and is let through. A failure keeps the list as it was.
- **The list:** `messages()` is `Message{steamId, name, avatar, text, count, at, lastMessage}`, newest first. Names and avatars come from `Setup::contact` (`SteamFriends::person()`) when the friends cache knows the person, which wins; otherwise from the sender lookup below; "Steam user" with no avatar is only a sender whose lookup hasn't answered or failed. `changed()` is emitted only when the list differs from what it last announced.
- **Sender lookup:** a user signed in by QR without a Web API key has no friends cache, and a non-friend is never in it, so `settle()` (the end of every poll, failed or not) asks `ISteamUserOAuth/GetUserSummaries/v1` (`SteamWebApi::userSummariesRequest`, the request family sharing uses, with `access_token=`, never the key) for the unread senders that are in neither `Setup::contact` nor the contacts cache below, or whose entry is older than `kContactMaxAgeSeconds` (a week; refreshed in the same request, the old name showing meanwhile): one request per poll, up to `kUserSummariesBatch` (100) ids. The same request also carries every unread sender the friends cache doesn't know (`sendersToWatch()`), only for their presence: `personastate` and `gameid` in the answer (`UserSummary::personaState`, `gameId`) become "playing", "online" or "offline" in `m_presence` (kept for the run, not on disk; an answer without `personastate` leaves it as it was), and `messageOf()` puts it in `Message::presence` unless the friends cache gave one (`Contact::presence`). So a sender who isn't a friend still gets a status dot, and a poll with unread messages from such a sender always makes this request. A Web API key is not needed for names. `parseUserSummaries()` reads `{players: [{steamid, personaname, avatarmedium}]}` bare or in `response`; no array is not ok, and a player without an id or a name is left out, so a lookup never yields a wrong name (an answer also never names someone who wasn't asked for). A failed lookup (HTTP error, another eresult, an unreadable answer, a player missing from the answer) doesn't fail the poll: a new sender stays "Steam user", an old entry keeps its name, and the next poll asks again. Answers are never logged.
- **Contacts cache:** `<cache dir>/steam-contacts-<data dir key>.json` (`ContactsCache`: the signed-in `steamid`, and per sender id its name, picture URL and fetched time; `loadContactsCache()` / `saveContactsCache()`), written after each answer and never in a backup. It holds names and picture URLs only: never message text or the token. A file made for another account is ignored (and replaced at the next save). The picture is downloaded with `MetadataHttp::download` (https only) into the same `<cache dir>/steam-avatars/` as friends' pictures, once per run if missing (a failed download isn't retried until the next run); `SteamFriends::pruneAvatars()` keeps the pictures any `steam-contacts-*.json` names. A fixture run copies from the fixtures' `avatars/` or draws one, as `SteamFriends` does. `SteamWebApi::pictureName()` (the plain-file-name rule) is shared by both.
- **Hiding:** the row shows at once, "Steam user" for a sender nobody has named yet, and updates when the name arrives. There is no toast: Steam has its own popup. `dismiss(steamId)` hides the row until that friend's `lastMessage` is larger; a friend who read and wrote again comes back. Neither is stored.
- **Switches:** `[steam] friend_messages` (on unless `false`) turns the whole poll off and empties the list; `message_text` is above. Both are read on every poll, so a change needs no restart: Settings → Steam → Friend messages has both switches (`Library.setSteamValue`, then `Notifications.pollMessages()` polls at once, which empties the list when the first goes off).
- **Into the app:** `Services` connects `SteamMessages` to `Notifications` after the first frame: `changed()` (and `SteamFriends::changed()`, which may bring a name or a picture later) hands the list in with `Notifications::setMessages()` (rows `{steamId, name, avatar (a file URL), text, count, at}`), and `Notifications::messageDismissed` / `messagesPollRequested` call `dismiss()` / `pollNow()`. A click opens the chat with `SteamStatus.openChat(steamId)` (`steam://friends/message/<steamid64>` through the same `GameRunner::openSteamUrl` as the friends button, which starts Steam when it is closed; anything but digits is refused).
- **Tests:** `tests/steammessages_test.cpp` runs it against `FakeHttpServer` with a fake clock (`Setup::after` hands the scheduled delay and callback to the test, which runs them by hand and reads `nextDelayMs()`).

## ProtonDB chip

The `protondb` chip (a chip or an info row, off by default, Steam games with a `steam-<appid>` id, installed or not) shows a game's ProtonDB tier. `GameDetails` takes the app ID from the id (`protonDbAppId`) and asks the `ProtonDb` singleton ([metadata.md](metadata.md#protondb)) only while `General.gamePageChips` includes `protondb`, so nothing is created or requested with the chip off. States: "Checking…" while the first answer is on its way, the tier ("Platinum"…, "Native", "Pending") with the icon in `stat_chip.protondb_<tier>` (`StatChip.iconTint`; the border is unchanged), "No reports" for a 404, and "Open page" for a failed request or a tier the chip doesn't know. The click opens `https://www.protondb.com/app/<appid>` with `GameRunner.openUrl` in every state, so the link never depends on the API. The tooltip is "Platinum from 759 reports. Open on ProtonDB", with "Trending: Gold" added when the trending tier differs. No ProtonDB logo is used; the icon is the generic `gaugeLine`.

## Steam's collections

Steam keeps a user's collections in the cloud storage file `userdata/<account>/config/cloudstorage/cloud-storage-namespace-1.json`, which the client writes and syncs; the launcher only reads it, with no network, and never writes it back. The format is undocumented, so `steamcollections.*` reads what was seen on real files and skips what it doesn't understand. It is pure (bytes in, a struct out), so tests give it a fixture of made-up names (`tests/data/steam-collections/`, with every kind of entry) and never a real account's file.

The file is a JSON array of `[key, metadata]` pairs, most of them unrelated to collections (`NewContentRollup_*` and the like). Collections are the keys `user-collections.<id>`. The metadata has `key`, `timestamp`, `version`, and either `value` or, for a deleted one, `is_deleted: true` with no value. The value is itself JSON text (a string inside the JSON) with `id`, `name`, `added` and `removed`: `added` lists app ids as numbers. The ids are `uc-*` for the user's own, `favorite` and `hidden` (Steam's own, which Lattis has its own versions of), and `from-tag-*` (collections Steam made from its old categories, which are ordinary lists). A dynamic collection (rules, not a list) has a `filterSpec` as well. Its rules are Steam's store tags and filters and the file doesn't list the games they match (`added` and `removed` are only exceptions), so Lattis can neither run them nor copy the result.

`parseSteamCollections(bytes)` returns `SteamCollections`: `ok` (false when the bytes aren't a JSON array), `collections` (`steamId`, trimmed `name` and the distinct `appIds`, in file order), `dynamic` (how many were left out) and `problems`, one line per entry it couldn't read. Deleted, `favorite` and `hidden` entries are left out without a note. An entry whose value isn't an object, has no name or has a list that isn't a list is a problem and skipped; a list with entries that aren't whole numbers keeps the others and says how many it dropped. A key listed twice uses the first. One bad entry never stops the rest. `steamCollectionsPath(root, accountId)` builds the file's path; the accounts come from `SteamInstall::users` (`loginusers.vdf`, see [Finding Steam](#finding-steam)), so a Flatpak Steam works as a native one does. The import itself, which turns this into collections, is in [library.md](library.md#importing-from-steam).

## Files

| File | Contents |
|---|---|
| `steamwebapi.*` | `SteamWebApi`: request builders, parsers, `Cache` and its file |
| `steamlibrarysync.*` | `SteamLibrarySync`: the daily and manual fetch of the whole library |
| `steamfriends.*` | `SteamFriends`: the daily and manual fetch of friends' play, the cache, pictures, `friendsOf()`, `refreshPlaying()` |
| `steamlibrary.*` | `SteamLibrary`: QML singleton over the sync and the sign-in (state, QR, status line, messages, Sync now, Sign out, API key) |
| `steamauth.*` | `SteamAuth`: the QR sign-in, the refresh token in `SecretStore`, access tokens; `parseToken()` |
| `vdf.*` | `Vdf::Document`, `Node`; `parse()`, `setValue()`, `remove()`, `quoted()` |
| `binaryvdf.*` | `BinaryVdf::Document`, `Node`; `parse()`, `write()` |
| `steamshortcuts.*` | `SteamShortcut`; `read()`, `add()`, `update()`, `remove()`; `exeField()`, `splitExe()`, `gameId()`, `newAppId()` |
| `steamlocate.*` | `SteamUser`, `SteamInstall`, `SteamLocations`; `SteamLocate::find()`, `runningPid()`, `gamePid()`; `SteamExitWatch` |
| `steampresets.*` | `SteamPreset`, `SteamSettings`; `parseSteamSettings()`; `LaunchOptions::isOn()`, `turnOn()`, `turnOff()` |
| `steamart.*` | `SteamArt::find()`, `writeGrid()`; `GridFile`, `GridFiles` |
| `steamscan.*` | `SteamStamp`, `SteamApp`, `SteamAppConfig`, `CompatTool`, `SteamState`; `SteamScan::scan()`, `isBlocked()`, `valveToolName()` |
| `../core/gameupdate.h` | `GameUpdate` (`None`, `Waiting`, `Downloading`, `Paused`), shared by Steam and Epic games; `Game::update` |
| `steamdownloads.*` | `SteamDownloads`: `setApps()`, `progress()`, `changed()`; `parseLog()`, `directorySize()` |
| `steamstatus.*` | `SteamStatus`: `status`, `running`, `avatar`, `setStatus()`, `openFriends()`, `start()`, `changed()`; `Source` (install, running, open), `setup()`; `parse()` |
| `steammedia.*` | `SteamMedia::Clip`, `Screenshot`; `listClips()`, `listScreenshots()`, `listAll()`, `AppMedia`, `remuxClip()`, `parseDurationMs()`, `lengthText()` |
| `steamachievements.*` | `SteamAchievements::Achievement`; `readAchievements()`, `steamLanguage()` |
| `steamcollections.*` | `SteamCollection`, `SteamCollections`; `parseSteamCollections()`, `steamCollectionsPath()` |
| `steamsync.*` | `SteamSync::Record`, `Result`, `Edit`, `ShortcutEdit`; `sync()`, `apply()`, `compare()`, `withDefaults()`, `readRecord()`, `writeRecord()` |

## Reference

### VDF text (`vdf.*`)

| | |
|---|---|
| `Vdf::parse(text)` | Parses a text VDF file; `Document.ok` is false and `error` is set on failure |
| `Vdf::setValue(text, path, value)` | Sets the value at `path` (blocks, then the key); adds missing keys and blocks |
| `Vdf::remove(text, path)` | Removes the key or block at `path`; no-op when missing |
| `Vdf::quoted(value)` | The quoted, escaped form of a value as Steam writes it |

`Vdf::Node`:

```
key        the key string
value      the value string; empty for a block
isBlock    true for a block
line       1-based line of the key
begin      byte offset of the key
valueBegin byte offset of the value token or the block's '{'
end        byte offset past the value or the block's '}'
```

`Node` methods: `child(key)` (first child by that name, case-insensitive), `find(path)` (descends by each name), `valueOf(key, fallback)` (a child's string value, or fallback).

### VDF binary (`binaryvdf.*`)

| | |
|---|---|
| `BinaryVdf::parse(bytes)` | Parses a binary VDF file; `Document.ok` false on failure |
| `BinaryVdf::write(root)` | Serialises `root`'s fields back to bytes |

`BinaryVdf::Node`:

```
type      Map, String, Int32, UInt64, etc.
key       NUL-free name as bytes
data      value bytes as stored (string without NUL, integers little-endian)
children  a map's fields, in order
```

Factory methods: `Node::string(key, value)`, `Node::int32(key, v)`, `Node::uint64(key, v)`, `Node::map(key, children)`.

### Finding Steam (`steamlocate.*`)

| | |
|---|---|
| `SteamLocate::find(where, configuredPath, configuredUser)` | Finds the Steam installation and active user |
| `SteamLocate::readUsers(root)` | `loginusers.vdf`'s accounts in file order |
| `SteamLocate::accountId(steamId64)` | The account ID (userdata folder name) for a SteamID64; empty if not one |
| `SteamLocate::runningPid(install, where)` | The PID of the running Steam, or 0 |
| `SteamLocate::gamePid(appId, procDir)` | The PID of the reaper Steam launched for `appId`, or 0 |
| `SteamLocate::runningGame(procDir)` | The AppId of a game Steam runs now, whoever launched it, or 0 |
| `SteamInstall::userDataDir()` | `<root>/userdata/<userId>`, or empty without a user |

`SteamInstall`:

```
kind          None, Native or Flatpak
root          the Steam folder, links resolved
pathMissing   [steam] path is set but there's no Steam there
users         accounts from loginusers.vdf
userId        the account used
userMissing   [steam] user is set but hasn't logged in here
```

`SteamExitWatch`: `watch(pid)` starts watching; `exited()` fires when Steam exits.

### The Steam scan (`steamscan.*`)

| | |
|---|---|
| `SteamScan::scan(settings, where, previous)` | Incremental scan; re-reads only files whose stamp changed |
| `SteamScan::isBlocked(appId, name)` | True for Proton versions, runtimes and redistributables |
| `SteamScan::valveToolName(appId, name)` | Internal name from the manifest display name ("Proton 9.0" → `proton_9`) |
| `SteamState::games()` | App manifests that aren't blocked, by app ID |
| `SteamState::tools()` | Installed tools: Valve's Protons newest first, then custom ones |
| `SteamState::shortcutConfig(appId)` | `localconfig.vdf`'s block for a shortcut (play time) |
| `SteamState::watchPaths()` | Folders and files to watch for changes that should trigger a re-scan |

`SteamStamp`: `mtimeMs`, `size` (`−1` when missing). `SteamApp`: `appId`, `name`, `installDir`, `installed` (fully installed, or updating over a build on disk), `sizeBytes`, `update` (`GameUpdate`), `updateBytes`, `updatePercent` (`-1` unknown). `SteamAppConfig`: `playMinutes` (`−1` = never), `lastPlayed`, `launchOptions`. `CompatTool`: `name` (internal), `displayName`.

### Downloads (`steamdownloads.*`)

| | |
|---|---|
| `SteamDownloads::setApps(logPath, apps)` | The apps whose update started (`App`: `appId`, `downloadDir`); with none it watches and polls nothing. Reads the log at once |
| `SteamDownloads::progress()` | `appId` → `Progress`: `running`, `percent` (`-1` unknown) |
| `SteamDownloads::changed()` | Emitted when any `Progress` changed |
| `SteamDownloads::parseLog(tail, appIds)` | `appId` → `LogState`: `running` (the last state line has `Update Running`), `stageTotal` |
| `SteamDownloads::directorySize(path)` | Allocated bytes of the files under a folder |

### Non-Steam shortcuts (`steamshortcuts.*`)

| | |
|---|---|
| `SteamShortcuts::read(root)` | The shortcuts in a `shortcuts.vdf` document, in file order |
| `SteamShortcuts::add(root, shortcut)` | Appends a shortcut; false if its app ID already exists |
| `SteamShortcuts::update(root, shortcut)` | Updates the matching shortcut's fields; false if not found |
| `SteamShortcuts::remove(root, appId)` | Removes the shortcut; renumbers the rest; false if not found |
| `SteamShortcuts::newAppId(exeField, name, taken)` | Derives a stable app ID from the exe and name |
| `SteamShortcuts::newInstallerAppId(installer, title, taken)` | The same from an installer's path and the title, for a game with no program yet (`install_state = "installing"`); `SteamSync` leaves such a game out |
| `SteamShortcuts::gameId(appId)` | The 64-bit ID for `steam://rungameid/` |
| `SteamShortcuts::signedAppId(appId)` | The localconfig.vdf key for a shortcut (signed cast of the app ID) |
| `SteamShortcuts::exeField(program, args)` | Builds the `exe` field: `"<program>" <args>` |
| `SteamShortcuts::splitExe(field, program, args)` | Unpacks `exeField` into program and arguments |

`SteamShortcut` fields:

```
appId          appid (stored in the file as a signed int32)
name           appname
exe            the program in `exe`, unquoted
exeArgs        anything after the program in `exe` (not LaunchOptions)
startDir       StartDir, unquoted
icon           a path
launchOptions  LaunchOptions
lastPlayTime   LastPlayTime, Unix time; 0 = never
hidden         IsHidden
```

### Art (`steamart.*`)

| | |
|---|---|
| `SteamArt::find(install, appId, kinds)` | Steam's art for `appId` by kind, as absolute paths |
| `SteamArt::gridDir(install)` | `userdata/<user>/config/grid`, or empty without a user |
| `SteamArt::gridIconPath(install, appId)` | The launcher's icon path for a shortcut in grid/ |
| `SteamArt::writeGrid(gridDir, art, written)` | Brings grid/ up to date with Proton game art; returns log lines |

`GridFile`:

```
name        file name in grid/: 2320877088_hero.png
size        as written; differs → someone replaced it
modified    ms since epoch, UTC
art         source file in art/<id>/: hero.png
artSize, artModified  source file's size and mtime at write time
```

`GridFiles` is `QHash<qint64, QHash<QString, GridFile>>` (by shortcut app ID, then by kind).

### The sync (`steamsync.*`)

| | |
|---|---|
| `SteamSync::sync(games, steam, record, shortcutGames)` | Compares every game with Steam and the record; returns the queue and copies |
| `SteamSync::apply(steam, edits, backupDir, steamRunning, shortcuts)` | Writes the queue to Steam's files; returns what was applied and what was stale |
| `SteamSync::compare(gameFile, steam, record)` | Which side changed one value: `InSync`, `Queued` or `FromSteam` |
| `SteamSync::withDefaults(launchOptions, settings, presets, forLinux, forFlatpak)` | Turns on the given list of presets in a launch options string |
| `SteamSync::readRecord(path, library, steamUser, warnings)` | Reads the record; empty when missing or a different library or Steam account's |
| `SteamSync::writeRecord(path, record, dataDir, error)` | Writes the record atomically |
| `SteamSync::recordOf(shortcut, proton)` | A `ShortcutRecord` from a current `SteamShortcut` |
| `SteamSync::recordPath(stateDir, dataDirKey)` | `<stateDir>/steam-sync-<dataDirKey>.toml` |
| `SteamSync::sameShortcut(a, b)` | True when name, program, arguments, start folder, launch options and icon match |
| `SteamSync::removedKey(appId)` | Queue key for a shortcut whose game was removed from the library |

`SteamSync::Record`:

```
library      the library's id; empty record returned when it doesn't match
launchOptions, proton  by app ID: what Steam had when they last matched
shortcuts    by shortcut app ID: ShortcutRecord (title, exe, startDir, launchOptions, proton)
grid         GridFiles the launcher wrote, tracked for the art sync
removed      app ID → title for shortcuts pending removal after Uninstall
```

`SteamSync::Result`:

```
queued   game id → keys waiting for Steam (launch_options, proton; kAddShortcut, kRemoveShortcut for shortcuts)
copies   game id → values to write into the game file
record   the record, updated
log      values where Steam won; shortcuts deleted in Steam
```

`SteamSync::Edit`: `appId`, `key` (`launch_options` or `proton`), `value` (empty = removed), `steam` (what the last scan saw; if the file differs now, the edit is left as stale).

`SteamSync::ShortcutEdit`: `kind` (Add, Update, Remove), `shortcut`, `steam` (what the last scan saw; `nullopt` for Add).
