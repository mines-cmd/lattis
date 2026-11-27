# How the code fits together

Read this first. Each folder of `src/` and `qml/` has a page of its own about what is in it; this one is about how they fit: which folder knows which, how a game gets from a store to the screen, and what has to be touched to change the three things people change most.

## Contents

- [The shape of the app](#the-shape-of-the-app)
- [The folders and their layers](#the-folders-and-their-layers)
- [The one cycle left](#the-one-cycle-left)
- [From a store to the screen](#from-a-store-to-the-screen)
- [Three changes, and what they touch](#three-changes-and-what-they-touch)

## The shape of the app

Lattis is one C++ program with a QML interface. The QML draws everything and decides nothing about files or processes: it reads C++ singletons and calls them to change anything.

Two of those singletons do most of the work:

- **`Library`** is the games. It is the list model the views show, it holds the search, the filters and the sort, and every edit to a game, a platform, a tag or a collection goes through it. Reading and writing the files is the job of the `LibraryStore` it owns.
- **`GameRunner`** is what happens to a game: starting it, closing it, installing, updating and uninstalling it through its launcher, and recording the play time of the games it runs itself. It asks `Library` what a game is.

Around them are `Theme` (every visual value), `General` (the app's own settings), `Actions` (named actions and their keys) and the services each feature adds: lookups, backups, saves, installs. Most of these don't know each other. [`Services`](app.md) makes them in order and hands each the functions it needs from the others, so its constructor is the list of who needs what from whom.

## The folders and their layers

The folders are meant to depend downward only. A folder may include from the ones below it:

```
 app                                          builds the objects and connects them
 launch   saves   backup   metadata   install what is done with the games
 library                                      the games
 heroic                                       each launcher's own files
 steam                 theme   input
 core                                         what the others share
```

| Folder | What it is for |
|---|---|
| [`core`](core.md) | The shared pieces: reading and writing files, network requests, settings sections, ids, the list of problems, the app's folders |
| [`theme`](theme.md) | The theme settings, theme files, `Theme` |
| [`input`](input.md) | The actions, their keys, `Actions` |
| [`steam`](steam.md) | Everything read from or written to Steam, the Web API and friends included |
| [`heroic`](heroic.md) | Heroic's files, a game's Heroic settings, Legendary |
| [`library`](library.md) | The game files, scans, the merge into one list, `Library` |
| [`launch`](launch.md) | Starting and closing games, `GameRunner` |
| [`saves`](saves.md) | Finding a game's saves and backing them up on their own |
| [`backup`](backup.md) | The library and saves archives, and Import |
| [`metadata`](metadata.md) | Lookups on IGDB, SteamGridDB, Steam's store and ProtonDB |
| [`install`](install.md) | Installing and updating emulators, AppImage games, ffmpeg and Lattis itself |
| [`app`](app.md) | `Services` and the test hooks; `main.cpp` sits beside it |

`theme` and `input` take only from `core`, and only `main.cpp` takes from `app`. `steam` takes nothing from `heroic`; `heroic` takes one header from `steam` (`heroicpresets.h` includes `steampresets.h`, as the presets are one list for both).

The build checks the part of this that holds today (`tools/check-layers.cmake`, run on every build): `core`, `theme`, `steam` and `heroic` include nothing from `library`, and `steam` and `heroic` stay apart apart from that one header. It doesn't check the rest of the order.

## The one cycle left

Nine folders (`core`, `steam`, `heroic`, `library`, `launch`, `saves`, `backup`, `metadata` and `install`) are one cycle: from any of them, following includes leads back to it. These are the includes that go against the order, and the two folders of the top layer that include each other:

| From | To | What it takes |
|---|---|---|
| `core` | `launch` | `restart.cpp` and `windowstate.cpp`: the environment programs are started with (`launchcommand.h`) |
| `steam` | `launch` | the same environment (`steammedia.cpp`), and the launch options parser (`steampresets.h` includes `launchoptions.h`) |
| `heroic` | `launch` | the environment, for Legendary (`legendaryjobs.cpp`) |
| `steam` | `metadata` | the API keys (`credentials.h`) for the sign-in page and the two Web API fetches, which also send through `MetadataHttp` |
| `library` | `launch` | `buildLaunchCommand()`, to show an emulator's command on its settings page |
| `library` | `metadata` | the tags that fit a lookup's facets (`igdb.h`) and the `[metadata]` settings (`metadatasettings.h`) |
| `library` | `saves` | one constant of the automatic backup (`savesbackup.h`) |
| `library` | `install` | the release source of a game or emulator (`releasesource.h`) and an AppImage's update information (`appimageupdateinfo.h`) |
| `backup` ⇄ `saves` | | the backup plan finds saves with `savesfinder.h` and `savesmanifest.h`; the automatic backups write with `backup`'s archive code |

None of these is deep. The plan, in this order:

1. Move the two things from `launch` that need only Qt into `core`: the child environment (with `openUrl()`) and the launch options parser. That ends `core` → `launch`, `heroic` → `launch` and `steam` → `launch`.
2. Move down what `library` takes from above: the release source and AppImage parsers, the `[metadata]` settings, the constant, and the building of an emulator's command. The tag matching can be handed to `Library` by `Services` instead.
3. Move the API keys and the request queue below `steam` (the keys file takes one text helper from `library`, which `core` already has under another name), or move the Web API fetches into `metadata`.
4. Move the saves search (`savesindex`, `savesmanifest`, `savesfinder`) into `backup` or a folder below it, so only `saves` → `backup` is left.

With those done the includes make no cycle, and the check can hold every folder to the order.

## From a store to the screen

A game comes from files, and every source ends up as the same `Game`. There are four sources. Steam's own files are read into a `SteamState`, Heroic's into a `HeroicState`, and the ROM folders are walked into a `RomScanResult`. What any of these finds is written to an index in the library (`steam.toml`, `heroic.toml`, `roms/<platform>.toml`), which gives each game a permanent id. A Windows or Linux program added by hand has no index: its game file says what it is. Whatever the user or a lookup decides about a game is in its game file, `library/games/<id>.toml`, and wins over the index.

The path from there:

1. **At startup** a worker thread reads the last parsed library from a cache and builds the list from it (`Library::preload()`), so the first frame shows games before any of their files is parsed. The first scan starts after that frame. Without a cache, as on a first start, the list is empty until that scan ends.
2. **A scan** (`scanLibrary()` in `librarystore.cpp`, on a worker thread) parses the library files that changed, lists the art, looks for emulators and ROMs when that is due, reads Steam and merges the Web API's cached list (`SteamWebMerge`), reads Heroic and merges its games (`HeroicMerge`), and compares launch options with Steam's. It copies Steam's and Heroic's art but writes no library file: what needs writing comes back in its `ScanResult`.
3. **The store takes the result** on the main thread (`LibraryStore::onScanFinished()`). A result that is out of date, because something changed while the scan ran, is thrown away and the scan runs again. Otherwise, when it found something new, it becomes the store's `LibrarySnapshot`, the indexes it changed are written, and the store says `changed()`.
4. **The merge** (`buildLibrary()` in `libraryfiles.cpp`) turns the snapshot into games: index entries first, game files over them by id, then what no file says (whether it is installed, its size, Steam's play time, the art's addresses).
5. **The model** (`Library::reloadFromStore()`) sorts the games, applies the search, filters and grouping to get the rows, and tells the views what was added, removed, moved or changed.
6. **The views** (`GameList.qml`, `GameGrid.qml`) use `Library` as their model. The selected game's page reads one map of it (`Library.gameAt(row)`).

The store watches the library, the art and the stores' files, so an edit from outside takes the same path from step 2. An edit in the app is shorter: the store writes the file, reads it straight back into the snapshot and says `changed()`, which starts at step 4. Starting a game goes the other way, from the view to `GameRunner.launch(id)`, which picks the route by the game's platform. Details are in [library.md](library.md#from-files-to-the-list) and [launch.md](launch.md).

## Three changes, and what they touch

### Add a store

This is the wide one. A store is a platform string (`steam`, `epic`, `proton`, `linux`) that code compares, and no single place lists what a store has to provide. Heroic, the latest, is named in about twenty files of `src/` outside its own folder and about as many of `qml/`. In order:

| Where | What to add |
|---|---|
| a new folder in `src/` | finding the launcher, reading its library, a game's settings, its saves, its `[section]` of `settings.toml`. [`heroic`](heroic.md) is the model |
| `library/game.h` | the platform constant, its branch in `Game::launcher()`, a `PendingLauncher` value if edits wait for it to close |
| `library/libraryfiles.*` | the index file and its parser, and the games' part of `buildLibrary()` |
| `library/librarystore.*` | its step in `scanLibrary()`, writing the index, art, the built-in platform |
| `library/librarycache.*` | every new struct is streamed field by field, and the format version goes up |
| a merge beside `heroicmerge.*` | what the scan finds, into index entries |
| `library/library.*` | its settings page's data, queued edits, whatever the views ask about its games |
| `launch/gamerunner.*` | launch, close, install, update, uninstall, verify |
| `saves/` | where its games keep their saves |
| `input/actionschema.cpp` | actions of its own, if it needs any |
| `app/services.cpp` | the wiring |
| `CMakeLists.txt`, `tests/CMakeLists.txt`, `tools/check-layers.cmake` | the sources and include folder, a test source group, the layer rules |
| `qml/` | a settings page and a setup step, `Main.qml`'s `launch()`, the game menu, the launch button, the game page, Properties, the banners, the icons, and each comparison with a platform or launcher name |
| docs | a page here and one in the user guide, and the pages that list the stores |

Nothing points at the places in this table. A comparison missed in QML is not an error, only a game from the new store that lacks a button, so search for the launcher names (`"steam"`, `"heroic"`, `"epic"`) and read each hit.

### Add a theme setting

1. One row in `themeschema.cpp`: section, key, default, range or choices, description, placed under the heading it belongs to. That gives validation, the line in `reference.toml`, the row on the Customize page and `Theme.<section>.<key>` in QML (`launch_button.font_size` is `Theme.launchButton.fontSize`). Colors go into colors files and everything else into style files.
2. Read it in QML. The `ui_lint` test fails a setting nothing reads, and a text size, border width or radius whose default isn't one of the shared steps.
3. A line in the user guide's [Customize reference](../guide/customize.md), under the section's heading. The `themeguide_test` test fails a setting the reference doesn't list, and a name it still lists after the setting was removed or renamed. It checks the lists on the [Themes](../guide/themes.md) page too, and names written with their section (`list.width`) anywhere in the guide.

A built-in theme under `resources/themes/` needs a line only if it should differ from the default. A renamed key is unknown in users' own theme files unless it is migrated ([theme.md](theme.md#migrations)).

### Add a game action

An action with a default key, a menu entry and a button:

1. One row in `actionschema.cpp` in the `game` group. The Keyboard page, conflicts and the override in `settings.toml` come from it ([input.md](input.md)).
2. `Main.qml`: add the name to the cases of `run()` that call `runOn()` (the key), do the work in `runOn()` (one game), and in `runOnMany()` if it applies to a selection, which also needs `run()` to pass the selection on. The `actions_test` test fails an action without a case in `run()`; it doesn't look at the rest.
3. `GameMenu.qml`: an `Entry` with the `actionName`, its text and when it shows. The list and the grid pass the choice on to `runOn()` or `runOnMany()`.
4. For a button on the game page: the button's id in `gamePageChoices()` (`core/gamepagesettings.cpp`), its icon, tooltip and branch of `activate()` in `GameDetails.qml`, its name in `GamePageNames.qml` and its hint in `settings/GamePage.qml`.
5. `MediaViewer.qml` too, if the open viewer should take the key.
6. The function that does the work, on `Library` or `GameRunner`.
7. The user guide's [keyboard page](../guide/keyboard.md).

An action that isn't about a game goes in another group, whose scope says which windows need a case for it: the main window, Settings or both.
