# `src/app`

What starts the app and puts it together. `main()` (`src/main.cpp`) sets up the process (the platform theme, the Qt application, the bundled font), takes the data dir's lock, makes `Services`, loads the QML and connects the window's first frame. `app/` is above every other folder: it includes from all of them, and nothing includes from it but `main()`.

| Files | What they hold |
|---|---|
| `services.*` | `Services`: the objects the app is built from, and what connects them |
| `testhooks.*` | what the `LATTIS_*` variables ask of a run: a UI script, screenshots, and the hooks that put the app in a state first |

## Services

Most of the app's classes don't know each other. The library doesn't know how a game is started, and the backup code asks for a list of what to save through a function it is given. `Services` is where those functions are written, so the file reads as the list of who needs what from whom.

Its constructor makes the objects in an order that matters:

1. The system locale is read from `settings.toml`, then `Library::preload()` starts on a worker thread (it sorts titles in the default locale).
2. `Theme`, which creates `settings.toml`; `GamePageMigration`; `General` and `Actions`, which read that file.
3. `Library`, then `GameRunner`, and what both are given.
4. The singletons' setups: the Steam fetches, the window state, the lookups, the backups and saves, `Installer`, `AppUpdate`, the app icon, `AppLocation` and `FfmpegTool`.

The objects it owns are members declared in the order they are made, so they are destroyed from the last to the first. A new one goes below everything it uses. It must outlive the QML engine, which holds the singletons.

`startAfterFirstFrame()` is what waits until the window shows: the library's refresh, the game runner, the autostart entry, the app icon and the daily checks.

## Test hooks

`TestHooks::start(window, services)` does nothing in a normal run. `LATTIS_UI_SCRIPT=<file>` starts a [`UiDriver`](core.md#uidriver) on the first frame, `LATTIS_DATE_FIELD` puts a date field in the window on that frame, before a script starts, and `LATTIS_SCREENSHOT=<file.png>` runs the hooks whose variables are set, saves the window after `LATTIS_SCREENSHOT_DELAY` ms (1500) and quits.
