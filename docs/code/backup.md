# Backups (`src/backup/`)

The backup code creates and restores the two `.tar.zst` archives the user reaches from Settings → Library: a **library backup** of the data dir and a **saves backup** of every emulator's saves and of the saves of the Linux, Steam, Epic and Proton games the saves finder knows (a launcher Proton game it doesn't know gets its slim prefix). A game's automatic save backup (`src/saves/`, see [saves](saves.md)) reuses its `Archive` code and `Restore`. It owns the archive format, the manifest that names what's inside, and Import, which reads a backup's manifest, plans what each part replaces, and applies the restore atomically. The library's files and the emulator definitions are in `src/library/`; the Proton shortcut data a restore carries over is in `src/steam/`.

## Contents

- [The two backups](#the-two-backups)
- [Building a plan](#building-a-plan)
- [Writing the archive](#writing-the-archive)
- [The manifest](#the-manifest)
- [The save backups export](#the-save-backups-export)
- [The manifest of an export](#the-manifest-of-an-export)
- [Saves next to ROMs](#saves-next-to-roms)
- [Proton saves](#proton-saves)
- [Import: reading and planning](#import-reading-and-planning)
- [Import: applying](#import-applying)
- [What moves aside](#what-moves-aside)
- [Scheduled backups](#scheduled-backups)
- [The archive format](#the-archive-format)
- [Files](#files)
- [QML reference](#qml-reference)

## The two backups

A **library backup** takes the data dir with three categories of content left out or made optional:

- **Regenerated files** (the emulator reference file, the library cache) are always omitted; the app writes them again on the next start.
- **ROMs kept inside the data dir** — a ROM folder that is the data dir, or a game file's `rom` that points into it — are omitted too. ROMs belong to the user, not the launcher; most live outside the data dir anyway.
- **The API keys** (`credentials.toml`, which includes `web_key` in `[steam]`) are included by default but the user can opt out.
- **Mod managers are in the library backup with no special case.** `library/mod-managers/<id>.toml` is part of the data dir. A restored Proton manager keeps its `shortcut` app ID; Steam's shortcut isn't backed up, so the next Steam sync finds it missing with no record and adds it back (queued until Steam closes). Programs and prefixes aren't backed up. `RestoreTest::libraryHoldsModManagers` covers the round trip.
- **The Steam sign-in is never in a backup.** Its refresh token lives only in the Secret Service (or in memory), outside the data dir. The fetched whole-library answers (`steam-library-<key>.json`) are in the cache dir and are not backed up either; `steam.toml` (with its `owned`, `shared_by` and `from_api` keys) is, so a restored library shows the games again until the next sync.

A **saves backup** takes three things per configured emulator: its save folders, its key and firmware folders (optional, on by default), and the saves each game's emulator writes next to the ROM. It also takes, per game, the saves the finder (`src/saves/`, see [saves](saves.md#savesfinder)) found for every Steam, Epic, Proton and Linux game, whatever its `auto_backup`, and for a launcher Proton game with no found saves its Wine prefix without Proton's files; both are optional rows.

`BackupPlan::GamePart` is a found game: `gameId` (the group's main copy), `title`, the manifest game it `matched` and how (`match`), its `places` (the found paths, measured like an emulator's), `take`, `tooBig` and `taken()` (`take && !tooBig`). `planSaves()` only copies the library's side into the plan (`Sources::saveGames`, one `GameQueries` per `same_as` group from `SavesBackup::queriesFor()`, plus `savesEnv` and `manifestDir`); the finding runs in `measure()` (`findSavedGames()`, on the worker thread, so the manifest's index is never loaded on the main thread) and fills `savedGames` and `hasManifest`. A missing index only means fewer games are found: a game's own save paths need no manifest. A game found with no existing path is not a part. A launcher Proton game that has a `GamePart` gets `ProtonPart::superseded`, so the archive never holds it twice; one without keeps its `proton:` row. A part whose saves total more than `maxBytes` (`auto_max_mb`) is `tooBig`: shown, not taken, counted as 0.

Both backups land in a single `.tar.zst` file chosen by the user (a `QUrl` from a save dialog). The default name is `lattis-library-<date>.tar.zst` or `lattis-saves-<date>.tar.zst`.

## Building a plan

Planning is a two-step process: make the plan (cheap), then measure it (slow, off the main thread).

`BackupPlan::planLibrary()` and `BackupPlan::planSaves()` read the library sources — every game, every emulator definition and install, each game's prefix folder (`Sources::prefixOf`, see [prefix folders](library.md#prefix-folders)) — and build a `LibraryPlan` or `SavesPlan`. This is cheap: it stats a handful of files and records which folders and files will go in, but does not walk any of them.

`BackupPlan::measure()` then adds up the sizes. It walks each folder and fills in each `Place::bytes`. A place that is itself a link to a folder is followed (a save folder moved to another drive; its manifest `type` is `folder`); a link inside a folder counts for 0 and is never entered. It runs on a worker thread. `Backups` drives both steps from QML and exposes the in-progress plan as `libraryPlan` and `savesPlan`, so the dialog can show sizes as they arrive. The `bytes` fields start at −1 and become non-negative as each part is measured.

`BackupPlan::Settings` (`[backup]` in `settings.toml`) remembers the user's choices for credentials, and the saves backup's unchecked rows in `ignored`: `"saves:<emulator id>"`, `"keys:<emulator id>"`, `"proton:<game id>"` and `"game:<game id>"` (a found game). `saveSetting()` and `saveIgnored()` edit the file in place; a key is removed when it's restored to its default (`true`, or an empty list), so the file only records opt-outs. The older `keys` and `proton` switches are still read: `Backups::setTaken()` turns an off switch into its rows in `ignored` the first time a row is toggled. `applyChoices()` sets each part's `takeSaves`, `takeKeys` and `take` from them; `bytes()`, `takesAnything()`, the manifest and the archive all follow those flags.

## Writing the archive

`Backup::write()` runs on a worker thread and is the only function that touches the filesystem outside the plan. It:

1. Measures the plan if it hasn't been yet (the dialog always measures first, but the function is self-contained).
2. Opens a `<path>.partial` file, created `0600` (owner only) because a library archive can carry the API keys; the mode is kept when it is renamed. A failed or cancelled write removes it; only once everything is in does `finish()` rename it into place. No half-written archive is ever left behind.
3. Writes `manifest.toml` as the first entry (so `Restore::open()` can read it without extracting the rest).
4. Adds the content: for a library backup, the data dir under `data/`; for a saves backup, each emulator's save and key folders under `emulators/<id>/saves/<n>/` and `keys/<n>/` (one number per folder in the definition's order, found or not), saves next to ROMs under `emulators/<id>/beside-roms/<game id>/`, each Proton game's saves under `proton/<game id>/` (not for a superseded one), and each found game's places under `games/<game id>/files/<n>/` (one number per place, in `GamePart::places` order).

The archive skips entries via `Archive::Skip` — a callback that returns true for paths to leave out. The library's skip function (from `LibraryPlan::skip()`) uses the plan's `excluded()` list. Proton's skip function (`ProtonSaves::skip()`) leaves out everything in the prefix that Proton itself owns.

`BackupJob` wraps `write()` for the background: it holds one `QFutureWatcher`, enforces at-most-one-at-a-time, and records the last backup of each kind in the state dir (`backups-<data dir key>.toml`) when it finishes.

## The manifest

Every archive starts with a `manifest.toml` entry written by `BackupPlan::manifest()`. It records:

- the format version, bumped when an older app can't restore the archive: `BackupPlan::kFormat` is 2 for a saves backup (it can hold `games/<id>/` parts), `kLibraryFormat` stays 1 for a library backup, which an older app still opens,
- the library id (so Import can tell whether the backup came from this library or another),
- the library format version,
- for saves: which emulators were included, with their install type at backup, their save and key source folders, and how many bytes each part held; which Proton games, with their shortcut app ID and Proton version; and a `[[saved]]` per found game (`id`, `title`, `matched`, `bytes`) with a `[[saved.path]]` per place that existed (`n`, `from` with `~` for the home, `type` `folder` or `file`), the same fields as a `game-saves` archive's `[[path]]`. A path inside a Steam or Proton game's prefix also has `in_prefix`, that prefix folder (`~` for the home); it is optional, so the format number didn't change.

`Restore::open()` reads only this first entry — cheap — and hands back a `Manifest`. It returns an error for a file that isn't a backup or a newer format, and a warning for a library backup whose format version is newer than this app can read (it opens, but only for viewing; writes stay blocked).

## The save backups export

A third kind, `save-backups`, packs the automatic save backups themselves (`<auto folder>/<key>/<date>.tar.zst`, see [saves](saves.md#savesbackup)) into one file, for another drive or a reinstall. It differs from the saves backup, which holds each game's saves as they are now: this one holds every version of every game's backups, the games no longer in the library included, and changes nothing in the backup folder.

`BackupPlan::planSaveBackups(listing, libraryId)` turns a `SavesBackupIndex::Listing` (read on a worker thread by the `saveBackupsReader` that `Backups::Setup` gives, with the library's names for the keys and each stranger's title from its newest archive's manifest) into a `SaveBackupsPlan`: every key that holds an archive, each with its archives (`SaveArchive`: `path`, `file`, `named`, `bytes` counting its `.name` file) newest first and whether the library knows it (`stranger`). The choice is `SaveBackupsOptions`: `newestOnly` takes the newest archive of each key and every named one (the user chose to keep those), `strangers` takes the keys the library doesn't know. `picked()` is the keys with the chosen archives, and `figures(options)` the counts the dialog shows for any choice (`backups`, `games`, `named`: the older named ones a newest-only export adds, and `bytes`), so one listing answers both choices.

`Backup::write(SaveBackupsPlan, …)` adds the archives and their `.name` files under `<key>/<file>` after the manifest, with `Archive::Writer` at zstd level 1 (they are compressed already, so it only packs them), on `BackupJob`'s worker thread, to `<file>.partial`, renamed when complete: a failed or cancelled export leaves nothing, and an old file at the target stays until the new one is done. Progress is the archives' bytes. An archive deleted or pruned since the plan is left out. Unlike the saves backup, it doesn't wait for games to close.

## The manifest of an export

`kind = "save-backups"`, `format = 1` (`kSaveBackupsFormat`), `app_version`, `library_id`, `created`, `newest_only`, `backups` and `bytes` (what it holds), then one `[[key]]` per key with `id` (the folder's name), `title` (what the key was listed under, so Import shows names for games that aren't in the library), `backups`, `bytes` and `files`: the archive names and their `.name` files. An older app doesn't know the kind and says it isn't a backup.

## Saves next to ROMs

Some emulators (mGBA is the example) write a save file right next to the ROM, with the same base name and a save extension (`.sav`). These follow the ROM, not the emulator's own save folder.

`BesideRom::find()` scans each emulator's games: for every game the emulator runs whose ROM is found on disk, it lists the files next to that ROM whose name matches `saves_beside_rom` (the definition's list of save extensions). It reads each folder only once. The result, a `QList<GameSaves>`, goes into `EmulatorPart::besideRoms` after `measure()`.

A restore maps backed-up saves back to where the ROM now is (`BesideRom::restorePath()`): next to the ROM's current path, with the game's current base name and the save's extension. This way a renamed ROM, or one on a new drive, still gets its saves back correctly.

## Proton saves

A Proton game's saves live in the Wine prefix in its [prefix folder](library.md#prefix-folders): in `pfx/`, or in the folder itself in the umu and Wine layouts. The prefix is not all saves, though. Proton owns a large portion of it: `tracked_files` lists the files Proton put there (DLLs, runtimes, the Windows filesystem skeleton), and GE-Proton lists its upscaler DLLs in `upscaler_files`. Everything else in the Wine prefix is the game's, the registry included (games store settings and sometimes progress there even though Proton listed it).

`ProtonSaves::Prefix::read()` reads both lists, and `Prefix::root` is `pfx/` or empty, by `GamePrefix::layout()`. `classify()` then sorts each entry into `Save` (backed up), `Proton` (left out, carried over on restore) or `Drop` (locks, old registry copies, temporary files). The registry gets `Save` even though Proton tracks it, because games use it. Where the root is empty, the top of the folder holds both kinds: `drive_c`, the registry, `version` and `config_info` are saved, and the rest (the `pfx` link, `dosdevices`, Proton's bookkeeping) is Proton's. In every layout a user folder that is a link directly under `drive_c/users` is Proton's, so it is never followed or archived and a restore keeps the current prefix's.

**What is left out, and says so.** `Prefix::read(path, installDirs)` also takes where the Proton games are installed (`installDirs(games)`). Those inside the prefix are `gameFolders`: not backed up, and carried over on a restore. An installing game (`install_state`, no `exe` yet) counts by its `install_dir`, so a game that an installer put in the prefix's `drive_c` is left out before its program is picked. `installer` and `install_state` are game-file keys: a library backup carries them, and the restored game shows "Finish installing"; Run again says the installer isn't there when the file is missing on the new machine. A folder that holds more than a game (`drive_c`, `windows`, `Program Files`, a user's `Documents` or `AppData`…) is never left out as one. `leftOut(prefix)` (and `GameSaves::leftOut` after `addFiles()`) lists what may be the user's and isn't taken: a game's folder (`Why::Game`), a link under `drive_c/users` to a folder outside the prefix, such as a Wine prefix's `Documents` (`LinkedOut`), and a `drive_c` beside the `pfx` in use (`OldDriveC`). `leftOutText()` is that for the user: the Back up saves row and the Saves card of a whole-prefix backup show it.

A game with no prefix folder yet (`Skipped::NeverLaunched`, or `Skipped::Uninstalled` when it isn't installed), a folder without `tracked_files` (`Skipped::Unlisted`) or a Wine prefix Proton hasn't run (`Skipped::NotRun`) is listed in the plan but skipped in the archive. A folder with neither that file nor a `drive_c` is `Skipped::Unfilled` (waiting for the first launch), and a game whose launch options set a prefix that isn't a plain path is `Skipped::OwnVariable`. For all but the first two, `notCoveredText()` is what an automatic backup and Back up now say when no saves are found either.

On a restore, the backed-up saves go into a prefix Proton has already made on this machine. `apply()` works on the extracted staging folder, in two steps:

1. `adapt(staging, current, systemUser)` fits it to the current prefix: it moves what came from `pfx/` up to the top, or the reverse, renames the user folders as `GamePrefix::userFor()` says (one that would collide keeps its name), and drops an extracted folder with no files where the current prefix has a link under `drive_c/users`, so the link survives.
2. The entries `carryOver()` lists (Proton's own, in the current prefix) are copied in. The prefix so keeps the Proton installed now, its DLLs and runtime files, with the backup's saves.

## Import: reading and planning

`Restore::plan()` maps a manifest's emulators and games onto the current library:

- The library part maps to the current data dir.
- Each emulator's n-th save folder maps to that emulator's n-th folder for its install now. The emulator may have moved from Flatpak to AppImage between backup and restore; the folder numbers still match because they follow the definition's order.
- Saves beside ROMs map to each game's ROM's current location.
- Each Proton game's prefix maps to the game's prefix folder now.

- Each `[[saved]]` of a saves backup is a `Part::Kind::GameSaves` part like the one below, read from `games/<id>/files/<n>` (`Manifest::SavedGame`), checked by default. It needs neither the saves manifest nor the game in the library. A path that was inside a prefix is moved to the prefix folder the game has now (`Sources::prefixOf`), so a changed shortcut or a moved prefix still works:
  - Which part of the path is inside the prefix comes from the path's `in_prefix` (the folder it was in). A backup made without that key has it found as what follows `compatdata/<id>`, from `pfx` on.
  - The layout and the user folder are translated to the current prefix's (`pfx/drive_c/users/steamuser` ↔ `drive_c/users/<name>`). Where two of a backup's paths would land on one, the one whose user folder changed gets a `problem` and stays in the backup.
  - Such a path has a `problem` when the game isn't in the library ("not in your library"), has no prefix folder to give, or its prefix has no `drive_c` yet ("Launch X once first; its saves stay in the backup").

  A format-1 saves backup, with `proton/<id>` parts, restores each into the game's prefix folder now, and needs that prefix to list Proton's files.
- A `save-backups` export is one part, `Part::Kind::SaveBackups` ("Save backups: N backups of M games"), whose targets are the archives, each `<key>/<file>` with its place in the backup folder now (`Plan::saveBackupsFolder`, from `Sources::saveBackupsFolder`) and `exists` when the folder has it. The manifest's names are only used as single path components (no `/`, nothing hidden, `.tar.zst` or `.tar.zst.name`). The part has a `problem` when there is no backup folder, nothing in the file, or every archive is there already. A saves backup makes no such part, and an export makes no other.
- A `game-saves` archive (see [saves](saves.md#savesbackup)) is one part, `Part::Kind::GameSaves`, named after the game in the library (else the manifest's title). Each `[[path]]` is a target: its `from` with `~` filled in with the home, and its `files/<n>` source in the archive. `Restore::checkSavePath(from, home, roots, &absolute)` checks each one first and puts a `problem` on a target that fails: not a full path, a `..` in it, outside the home (and outside `roots`, the game's own prefix folder), or leading out of them through a link on the way (the place itself is moved aside, never followed). The home itself is refused. A `prefix = true` path (a launcher Proton game's whole prefix, backed up without Proton's files) needs a prefix that lists its own files, and gets the current prefix's Proton files carried over like a Proton part; with an `in_prefix` it goes to the game's prefix folder now. The other paths of the part still restore when one fails.

Each mapping produces a `Target` with where the restored content goes (`path`) and whether something is already there (`exists`). A target that can't be restored — because its path is missing, or a link is in the way — gets a `problem` string explaining why.

`Backups::openImport()` calls `plan()` then measures what each target holds now, in the background, so the Import dialog can show "Replaces 1.2 GB" for each part before the user clicks Import. The measuring runs in a `QFutureWatcher`; the `importPlan` property updates when it finishes.

## Import: applying

`Restore::apply()` does the restore in three stages:

1. **Extract.** Every checked part is extracted into a staging folder next to where it will go (e.g. `data.import-<stamp>` next to the data dir). All parts are staged before anything is moved, so a failure at this step changes nothing.

2. **Carry over.** A staged Proton prefix is fitted to the current one and gets its Proton-owned files copied in ([Proton saves](#proton-saves)), and the data dir gets the user's ROMs and credentials.toml moved or copied in (if the backup doesn't have them) — these are the `carriedOver` paths.

3. **Rename into place.** Each staged folder is renamed to its destination. What was there first is renamed aside as `<path>.before-import-<date>`. The renames happen one at a time; if any fails, everything already moved is reversed. A failure changes nothing.

Only once all staged folders are in place does `apply()` clean up the (now-empty) staging directories.

Importing a `save-backups` file is separate and only adds: `applySaveBackups()` extracts the archives the folder lacks (and their `.name` files; `Archive::Destination::wanted` passes over the rest) into a hidden `.import-<date>` folder inside the backup folder, so a listing doesn't take it for a key, then moves each into its key's folder with a no-replace rename, creating the key's folder when it is missing. An archive that is there already is skipped, never replaced, and counted (`Result::skipped`; the added ones are `restored`), and so are its `.name`. Nothing is moved aside or removed; a failure takes back the files already moved. It doesn't need games closed, but `Backups::startImport()` refuses while a backup is being written. The notice reads "Save backups imported: N added, M already there" (`MovedAside::Import::added` and `skipped`), and `Setup::saveBackupsAdded` makes `GameSaves` read the folder again.

A library Import restarts the app. After restart, the new library is loaded from the restored data dir. The restarted copy finds the `moved-aside` record in the state dir (written before the restart) and shows a notice.

## What moves aside

Every renamed-aside path (a Proton prefix's is beside it, like any other; older Imports used `compatdata.before-import-<date>/<shortcut>`, which is still cleaned up) is recorded in `imports-<data dir key>.toml` in the state dir. `MovedAside` reads and writes this file and is the source of truth for:

- the notice shown on the main window after an Import, until the user dismisses it,
- the list in Settings → Library where the user can see and delete what moved aside.

Because a library Import restarts the app, the notice data must survive the restart; the state dir file does.

`present()` filters out entries whose paths no longer exist — they've been deleted or cleaned up — keeping only Imports that still have something there. An Import that moved nothing aside (nothing was at the destination) stays in the list while its notice is still showing, then goes away on dismiss.

## Scheduled backups

Lattis can make the library and saves backups by itself while it is open (it has no tray and doesn't run closed, so there is no systemd timer). `schedule.*` is the part that needs no objects: the settings, when a backup is due, which folders may hold them and which files the scheduler may delete. It is plain functions, tested alone in `schedule_test`; the timer that uses it is `ScheduledBackups`, below.

**Settings.** `BackupPlan::Settings::schedule` (a `Schedule::Settings`) is read with the rest of `[backup]`:

| Key | Meaning |
|---|---|
| `schedule_library`, `schedule_saves` | The interval in days, one per kind. Absent or `0` is Off. `Schedule::presets()` (1, 3, 7, 14, 30) are the combo box's entries; any other number from 1 to 365 is Custom (`isPreset()` tells them apart, so a hand-written `7` shows as Every week). A number below 0 or above 365, or text, warns and counts as Off. |
| `schedule_folder` | Where the files go; absent is `Schedule::defaultFolder()` (`~/.local/share/lattis-backups`). |
| `schedule_keep` | How many files of each kind to keep, absent is 5. |

`saveScheduleDays()`, `saveScheduleFolder()` and `saveScheduleKeep()` edit the file in place and remove a key set back to its default.

**When.** `Schedule::due(last, everyDays, now)` is true when `now >= last + everyDays` days. `last` is the newest backup of the kind from `Backup::readLast()`, made by the schedule or by hand, so a backup by hand pushes the next one back. No backup yet, or one dated in the future (the clock went backwards), is due; 0 days is never due.

**Where.** `Schedule::folderProblem(folder, dataDir, autoFolder)` gives the reason a folder is refused, or an empty string: not an absolute path, a file, inside the data folder (a library backup would then hold the earlier ones) or inside the automatic save backups' folder. Links are followed, and a folder that doesn't exist yet is judged by its nearest existing parent, so a link into either is caught before the folder is made.

**What it may delete.** The scheduler writes each file it makes into `scheduled-backups-<data dir key>.toml` in the state dir (`Entry`: path, kind, time; `record()`, `readList()`, `writeList()`; recording a path again replaces its entry, since a second backup of the same kind on the same day overwrites the first file). `prune(file, kind, keep)` sends the files of that kind beyond the newest `keep` to the trash, oldest by the listed time first, and drops them from the list, together with entries whose file is gone. A file that isn't listed (one the user put in the folder, or a backup made by hand into it) is never touched. What couldn't be trashed stays listed and is returned as the error.

**The last attempt.** `attempts` (`scheduled-attempts-<data dir key>.toml`, `Schedule::readAttempts()`, `writeAttempt()`) keeps, per kind, when the scheduler last tried and the reason if it failed. It is only for the status line: a failure from an earlier run of the app still shows there, but is not a Needs you item.

### ScheduledBackups

`ScheduledBackups` (`scheduledbackups.*`) is made by `Services::startScheduledBackups()` at the first frame and does nothing until its timer fires: the first check 2 minutes later, then one an hour, and one whenever the running games list becomes empty (`gamesChanged()`). A check reads the three values it needs (`[backup]` through `settingsIn()`, the last-backup file) and, when nothing is due, goes no further: `Backups` is not made for it. Everything it touches that isn't plain data comes through `Setup`'s functions (settings, running games, whether the setup guide is up, the clock, the trash), so `tests/scheduledbackups_test.cpp` runs it with a fake clock and a fake `Host`.

A scheduled backup shows its progress as a toast (`Backups.scheduledRun` tells `Main.qml` that the running job is the schedule's, so a backup made from a dialog, which shows its own progress, gets none), "Library backed up" with **Show** when it ends, and a Recent entry (`NotificationFeed.qml`); a failure is left to Needs you. For screenshots, `LATTIS_SCHEDULED_BACKUP_MS=<ms>` replaces the two minutes before the first check.

`step()` picks the first kind that is due and not yet tried since the last `check()`: the library, then the saves, never both at once. A due kind waits (no item, and the next check tries again) while the setup guide is up, a game launched from Lattis runs ("Waiting for the game to close"), the `Host` is busy with a backup by hand or an Import, or the folder doesn't exist. The default folder is made, any other is never created ("Folder not found, waiting for it"); once the kind has been due for 3 days that way (or the app has seen it missing for 3 days, for a kind with no backup yet) there is one item, "Library backups are waiting for <folder>". A folder `Schedule::folderProblem()` refuses is a failure. When a backup ends, `onFinished()` records the file in the list and prunes it (`keep` from the settings), clears the kind's failure and runs `step()` again, which starts the next kind.

A failure (the host refusing, a plan that fails, too little room, a write error) is kept in memory and in the last-attempt file, and is a Needs you item ("Scheduled library backup failed", the reason as detail, **Try again** → `retry(kind)` and **Open settings**), one per kind: the next failure replaces it and the next success removes it. `failures()` is the list the items are drawn from; `Services` hands it to `Notifications::setBackupFailures()` whenever `failuresChanged` fires. `nextText(kind)` and `problem(kind)` are what the Backup card's status line adds ("next in 4 days", "Next at the next start", the waiting reason; "Scheduled backup failed: <reason>"). Quitting (`aboutToQuit`) cancels the running backup without waiting and ignores how it ends, so nothing is recorded and no item appears; it runs again at the next start.

`ScheduledBackupsHost` is what `ScheduledBackups` asks to make a backup; `scheduledbackupshost.cpp` implements it over `Backups`: `busy()` is `Backups::busy()` (a backup, an Import or the scheduled run's own planning) and `start()` is `Backups::startScheduled(kind, path)`. That plans on the main thread, measures the plan on `Backup::idlePool()` (one thread, set to idle I/O priority and nice 10 by `Backup::lowerThreadPriority()`), checks the free room in the folder against the measured size ("Not enough room on <drive>: needs 1.2 GB"), then starts the `BackupJob` with `Backup::Options{idle, scheduled}`: the same idle thread writes the archive, and `finished(kind, path, error, scheduled)` carries the flag so the dialog shows nothing for it. A game launched while it runs doesn't stop it. The saves plan never downloads the manifest.

## The archive format

Archives are `.tar.zst` with pax extended headers (for long names and metadata). Compression is zstd at level 3, on several threads. Symlinks are stored as links and never followed during write or extract. Owners are not stored; permissions and timestamps are.

`Archive::Writer` manages one `libarchive` write context. `addData()` writes bytes directly (for the manifest). `addTree()` walks a folder recursively, applying a `Skip` callback; it follows a folder that is itself a symlink (save folders are sometimes symlinked elsewhere) but does not follow links inside. `SavesBackup` does the same for a saved path that is itself a link to a folder (`isSourceFolder`). `addPath()` adds a single entry without descending. `open()` writes a `.tar.zst`. (The zip of a crash report has its own small writer in `core/`, `ZipArchive`, so that `core/` needs nothing from `backup/`.)

`Archive::extract()` extracts into multiple `Destination`s in one pass over the archive. It validates every entry:

- no absolute paths or `..` components,
- links that would escape their part fail the extract, unless `anyLinks = true` (the library's own links, which the user placed),
- entries that aren't files, folders or links also fail.

A failed or cancelled extract removes the folders it created.

## Files

| File | Contents |
|---|---|
| `backuparchive.*` | `Archive::Writer`, `extract()`, `readFirst()`, `removeTree()`: the `.tar.zst` format |
| `backupplan.*` | `planLibrary()`, `planSaves()`, `planSaveBackups()`, `measure()`, `manifest()`: what each backup takes and how to describe it |
| `backup.*` | `Backup::write()`, `BackupJob`: writing the archive and tracking the last backup of each kind |
| `restore.*` | `Restore::plan()`, `apply()`, `RestoreJob`: Import planning and applying |
| `backups.*` | `Backups`: the QML singleton |
| `protonsaves.*` | `ProtonSaves::Prefix`, `classify()`, `skip()`, `carryOver()`, `adapt()`, `leftOut()`: sorting a Proton prefix into saves and Proton's own files, and fitting a backup to another layout |
| `besiderom.*` | `BesideRom::find()`, `restorePath()`: saves next to ROMs |
| `movedaside.*` | `MovedAside::Import`, `record()`, `present()`, `remove()`: what each Import renamed aside |
| `schedule.*` | `Schedule::Settings`, `due()`, `folderProblem()`, the list of scheduled files, `prune()` and the last attempts: the scheduled backups' rules |
| `scheduledbackups.*`, `scheduledbackupshost.cpp` | `ScheduledBackups`: the timer, checks, deferrals, failure items; `ScheduledBackupsHost` and its `Backups` implementation |

## QML reference

`Backups` is created on first use, not at startup. Methods that change something return an error message to show, or `""` when it worked.

### Properties

| Property | |
|---|---|
| `running` | A backup is in progress |
| `kind` | `"library"`, `"saves"` or `"save-backups"` while running |
| `exportCount` | How many backups the last save backups export holds |
| `bytes`, `total` | Progress: file data written so far and the plan's total |
| `part` | The part being written ("Ryubing's saves") |
| `libraryPlan` | The library plan for the dialog (see shape below) |
| `savesPlan` | The saves plan for the dialog (see shape below) |
| `saveBackupsPlan` | The backup folder as the export dialog needs it: `{measured, folder, every, newest, ownEvery, ownNewest, strangers}`, each a `{backups, games, named, bytes}` (`every` and `newest`: with the games not in the library; `own…`: without; `strangers`: those games) |
| `choices` | `{credentials, keys, proton}` — `[backup]` in `settings.toml` |
| `schedule` | Scheduled backups for the Backup card: `{library, saves (days, 0 is Off), any, folder (shown: the default when none is set), defaultFolder, keep, next, problem}`; `next` and `problem` are `{library, saves}` strings from `ScheduledBackups::nextText()` and `problem()` (empty before it exists). Changes with the settings, a backup and the schedule |
| `last` | `{library, saves}` — each `{path, folder, text}`, or empty. `text` is the row's status: the day ("Today", "Yesterday", "2 days ago", else the short date) and the file's size ("2 days ago · 48 MB"; the day alone when the file is gone) |
| `notice` | After an Import, until dismissed: `{text, folder, canDelete, places}`, or empty |
| `movedAside` | What past Imports moved aside, newest first (Settings → Library): `{index, title, text, archive, paths, more, places, folder}`. `title` is "Moved aside by the import on <date>", `text` the "7 folders · 1.2 GB" line (the size once it is measured), `paths` the first three, `more` how many are left |
| `importPlan` | The opened backup's plan for the Import dialog (see shape below) |
| `importing` | An Import is in progress |
| `importBytes`, `importTotal` | Import progress |

### Methods

| Method | |
|---|---|
| `planLibrary()` | Builds the library plan and measures it in the background |
| `planSaves()` | Builds the saves plan and measures it in the background |
| `planSaveBackups()` | Lists the backup folder on a worker thread into `saveBackupsPlan` |
| `setChoice(key, value)` | Saves `credentials`, `keys` or `proton` to `[backup]` |
| `setScheduleDays(kind, days)` | Saves `schedule_library` or `schedule_saves` (0 is Off, 1 to 365) |
| `setScheduleFolder(folder)` | Saves `schedule_folder` (the default folder is the key's absence); refused, with the reason and nothing saved, when `Schedule::folderProblem()` says so |
| `scheduleFolderProblem(folder)` | The same check without saving |
| `setScheduleKeep(keep)` | Saves `schedule_keep` (1 to 1000) |
| `setTaken(rows, taken)` | Checks or unchecks saves-backup rows by id (`saves:<id>`, `keys:<id>`, `proton:<id>`, `game:<id>`) and saves `ignored` |
| `defaultFile(kind)` | The save dialog's starting URL: last backup's folder + default name (`lattis-save-backups-<date>.tar.zst` for `"save-backups"`), else home |
| `start(kind, file, options)` | Writes the plan of `kind` to `file`; refused if already running or (for saves) a game runs. `options` is the export's `{newestOnly, strangers}` |
| `target(path)` | What a file at `path` meets: `{free (bytes, -1 unknown), place (the drive's name, else the folder's), exists, folder}`; `LATTIS_EXPORT_FREE=<bytes>` sets `free`, to show a drive without room |
| `cancel()` | Cancels the running backup |
| `gamesRunning()` | Why saves can't be backed up now, or `""` |
| `openImport(file)` | Reads the manifest and plans the Import; measures what it replaces |
| `checkImportPart(index, checked)` | Checks or unchecks a restorable part |
| `startImport()` | Restores the checked parts; refused if a game runs |
| `restoreGameSaves(archive)` | A game page's Restore: opens a `game-saves` archive and restores it at once, with no dialog (the notice says where what was there went). Returns an error, or `""`; a library or saves backup is refused |
| `cancelImport()` | Cancels the running Import |
| `importFolder()` | Where the Import file picker starts |
| `notices` | One entry per Import still showing its notice, newest first, each with its `index` (what `dismissNotice` and `deleteMovedAside` take) |
| `dismissNotice(index = -1)` | Hides that Import's notice, the newest one's with no index |
| `deleteMovedAside(index)` | Trashes what a `movedAside` entry holds |
| `deleteNoticed()` | Trashes what the notice's Import moved aside |

### Map shapes

`libraryPlan`:

```
measured          sizes are in
dataDir           with ~
games             count
credentials       {exists, bytes}
roms              [{path, bytes}]   paths with ~, relative to the data dir; bytes -1 until measured
dataBytes         the data dir without what's left out; -1 until measured
```

`savesPlan`:

```
measured
emulators   [{id, name, describe, skipped ("", "notInstalled", "noSaves"),
              saves: [path], keys: [path],
              savesBytes, keysBytes, besideRoms (count), besideBytes}]
proton      [{id, title, skipped ("", "neverLaunched", "uninstalled", "unlisted", "notRun", "unfilled", "ownVariable"),
              leftOut (leftOutText(), once measured), bytes, take}]   superseded games are left out
games       [{id, title, matched, paths: [path], tooBig, bytes, take}]   empty until measured
hasManifest false once measured when the saves list isn't downloaded (the dialog offers to download it)
```

`importPlan`:

```
kind          "library", "saves", "game-saves" or "save-backups"
file          its file name
made          "2026-09-25, by Lattis 0.1"
warning       non-empty: the library is newer than this app reads
sameLibrary   the backup came from this library
games         games in the backup
gamesNow      games in the library now
dataDir       with ~
aside         the name the data dir gets when moved aside
carriedOver   paths moved or copied from the current data dir into the restored one
bytes         the checked parts' bytes (from the manifest)
anyChecked
parts   [{index, kind ("library", "saves", "keys", "besideRoms", "proton", "gameSaves", "saveBackups"),
          id, name, installText, already (a save backups part: archives in the folder), bytes, problem, restorable, checked,
          targets: [{label, problem, exists,
                     bytes (what's there now; -1 until measured or not measured)}]}]
```
