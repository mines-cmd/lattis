# `src/app`

What starts the app and puts it together. `main()` (`src/main.cpp`) sets up the process (the platform theme, the [log file](core.md#the-log-file), the Qt application, the bundled font), takes the data dir's lock, makes `Services`, loads the QML and connects the window's first frame. `app/` is above every other folder: it includes from all of them, and nothing includes from it but `main()`.

| Files | What they hold |
|---|---|
| `services.*` | `Services`: the objects the app is built from, and what connects them |
| `testhooks.*` | what the `LATTIS_*` variables ask of a run: a UI script, screenshots, and the hooks that put the app in a state first |

## A missing data dir

A data dir moved to another drive is a symlink ([the move](core.md)), which dangles when the drive isn't connected. `run()` asks `AppPaths::missingTarget(dataDir)` before anything else: one `lstat` for a folder, plus a `stat` for a link, so a healthy link costs microseconds. A dangling one makes the run use a scratch library, `AppPaths::temporaryLibrary()` (in the runtime dir, named by the missing place's key), which is emptied after the instance lock is taken, so a second copy started meanwhile finds the lock instead of wiping the first one's files. `AppPaths::useTemporaryLibrary()` makes `AppPaths::dataDir()` answer it for the code that doesn't take the dir as an argument (the metadata client, the log's first line), and `missingLibrary()` the place it stands in for. The link and the real library are never written.

Nothing is asked before the first frame. `General.missingLibrary` (set by `Services`) is what `Main.qml` reads when `startedUp` turns true: if it is not empty, it loads `views/MissingLibraryPrompt.qml` (lazily, so a normal start never parses it) in place of the setup guide and the What's new note. **Check again** (the primary button; a spinner for at least `game_editor.check_min_duration`) asks `DataMove.checkLibrary()` whether the link works now: if not, the dialog says "Still not connected"; if so it says "Found it" and `DataMove.reopen()` starts Lattis again on the real library (the app was built on the scratch library, so it can't switch in place). **Quit** (also Escape) quits; **Use an empty library**, a quiet action at the left, closes it and goes on to what a first start does, on the empty library. It can't be closed any other way, as nothing behind it is the user's library. The `LATTIS_MISSING_LIBRARY=checking|still|found` screenshot hook (`General.missingLibraryStaged`) opens it in one of those states without checking or restarting. `DataMove` is told (`Setup::temporary`) and refuses a move on a temporary library.

## Services

Most of the app's classes don't know each other. The library doesn't know how a game is started, and the backup code asks for a list of what to save through a function it is given. `Services` is where those functions are written, so the file reads as the list of who needs what from whom.

Its constructor makes the objects in an order that matters:

1. The system locale is read from `settings.toml`, then `Library::preload()` starts on a worker thread (it sorts titles in the default locale).
2. `Theme`, which creates `settings.toml`; `GamePageMigration`; `General` and `Actions`, which read that file.
3. `Library`, then `GameRunner`, and what both are given. The library is told whether the rail is hidden (now and on `railHiddenChanged`) before it reads its view state, as several picked platforms are only restored with the rail hidden.
4. The singletons' setups: the Steam fetches, the window state, the lookups, the backups and saves, `Installer`, `AppUpdate`, the app icon, `AppLocation` and `FfmpegTool`.

The objects it owns are members declared in the order they are made, so they are destroyed from the last to the first. A new one goes below everything it uses. It must outlive the QML engine, which holds the singletons.

`startAfterFirstFrame()` is what waits until the window shows: the library's refresh, the game runner, the autostart entry, the app icon and the daily checks.

## Test hooks

`TestHooks::start(window, services)` does nothing in a normal run. It acts on three kinds of variables:

- `LATTIS_UI_SCRIPT=<file>` starts a [`UiDriver`](core.md#uidriver) on the first frame.
- `LATTIS_DATE_FIELD` puts a date field in the window on the first frame, before a script starts.
- `LATTIS_SCREENSHOT=<file.png>` runs every hook of the table whose variable asks for it, saves the window after `LATTIS_SCREENSHOT_DELAY` ms (1500), saves the bulk lookup's window and the Settings window when asked, logs the memory in use and quits.

A hook is one row of `kHooks` in `testhooks.cpp`: the variable, when it acts (eighths of the screenshot delay, plus milliseconds), the function, and how the variable is read into its argument (`Argument`). One loop sets a timer for each row that asks; when it fires, the loop logs `hook: <function> <argument>` and calls the function. Most functions are in `qml/TestHooks.qml`, which `Main.qml` makes when a hook first asks for it (`testHooks()`), so a normal start never loads it; it is given the parts of the window it reaches as properties. A few rows call a function of the main window (`onWindow`) or code in `testhooks.cpp`. Rows due at the same moment act in the table's order: every row's timer is precise, as Qt's coarse ones (its default from 2 s) don't keep that order. So the Epic jobs come before `LATTIS_SELECT_GAME` in the table: an install is what puts a not-installed game in the list, and only then can it be selected. And a variable with several rows (`LATTIS_UPDATE`) is read once. `kSettingsHooks` is a second table, run once the Settings window is open. The final screenshot is not a row, as it ends the run. A new hook is a row in the table and, usually, a function in `TestHooks.qml`.

The variables that aren't rows (fixtures, programs stood in for, fakes of a check) are read where they take effect; the comment above `kHooks` lists them.
