# Launching games (`src/launch/`)

`src/launch/` starts games, opens emulators, and records play time when a game exits. It doesn't know how the game list is built or where game files live — it works through `Library` for that. Settings changes (`[launch]`) are picked up here too.

## How a launch works

Everything starts with `GameRunner::launch(gameId)`, which returns a message for a toast or an empty string when there's nothing to say. It looks up the game in the library, picks the right path for its platform (ROM, Steam, Proton, Linux, or Epic), and hands control to the appropriate helper.

**Output files.** What a started program prints goes to a file in `<logDir>/launch/`. `Services` passes [`AppLog::dir()`](core.md#the-log-file) as `logDir`, so this output sits beside the app's own logs in `<stateDir>/logs/`.

| File | Holds | At the next start of the same program |
|---|---|---|
| `<game id>.log` | A program Lattis runs for the game: its emulator, a Linux program, umu-launcher, or the Heroic that starts an Epic game | Replaced |
| `<emulator id>.log` | An emulator opened without a game | Replaced |
| `mod-manager:<id>.log` | A [mod manager](#mod-managers) Lattis runs itself | Replaced |
| `prefix-run:<n>.log` | A [program run in a game's prefix](#running-another-program-in-a-prefix-prefixrun); `n` starts at 1 each time the app does | Replaced |
| `installer:<game id>.log` | A game's [installer run](#the-installers-run) | Replaced |
| `heroic.log` | Heroic opened or handed a request, outside a game's launch | Replaced |
| `steam.log` | The `steam` command, for Steam games and Proton games run by Steam | Appended to; trimmed past 10 MB |

"Replaced" means the old file is removed and a new one made, so an earlier run that is still writing keeps its own, no longer in the folder.

The programs write these files themselves, through a descriptor of their own, so they don't depend on the app staying open; `AppLog::prune()` doesn't touch them. Their secrets are masked and `steam.log` is trimmed afterwards ([game output](core.md#game-output)): `GameRunner` masks a file when the program it started for it exits, and `scrubLogs()` goes over the whole folder on its one worker thread, from `start()` and from Settings → General's **Open folder** and **Copy path**, which act on `logsScrubbed(ticket)`. `runSteam()` also trims `steam.log` before it starts the command. When a game or the Heroic launching one fails within `kQuickExitSeconds`, the last 20 lines of its file are copied into the app's own log, through [`Redact::text()`](core.md#the-log-file).

`GameRunner` is a QML singleton, so QML calls it directly. `start()` must be called after the first frame to load settings without blocking startup.

## ROM games

`chooseEmulator()` picks the emulator to use: the game's pinned emulator if it's installed, otherwise the first installed emulator for the platform. If no emulator is installed, `launch()` returns a message saying which one to install, and `missingEmulator()` tells the Emulators page which one to highlight. A ROM game's session is the emulator process alone: unlike a Linux game it doesn't follow the session, so an emulator that starts the game in a second process and exits ends the session early.

`buildLaunchCommand()` fills in the emulator's command template: `{exe}` becomes the emulator's program (or `flatpak run <app id>` for a Flatpak install), `{args}` becomes the emulator's argument list plus the game's `gameArgs`, spliced in, `{rom}` becomes the ROM's path and `{romdir}` the absolute path of its folder (both filled in one pass, so a path that contains `{rom}` stays as it is). Without a ROM (when opening the emulator without a game), `{rom}`, `{romdir}` and the arguments between `{args}` and it are left out — so a template like `-b -e {rom}` becomes just `-b`, not `-b -e`.

## Steam games

A Steam game is handed to Steam by running `steam://rungameid/<app id>`. With `-silent`, a running Steam starts the game without showing its window.

The calls that open Steam's own window (the downloads page, a game's page) pass `raiseWindow` to `runSteam()`. A running Steam can't take focus on Wayland without an activation token, so on Hyprland the runner also asks Hyprland to focus the `steam` window half a second later: `hyprctl dispatch 'hl.dsp.focus({ window = "class:^steam$" })'` (Lua, Hyprland 0.56), falling back to the legacy `focuswindow class:^steam$` when that fails.

After handing the game to Steam, `GameRunner` polls `/proc` for the game's process (via `SteamLocate::gamePid()`), then once found, watches it through a `pidfd` (via `SteamExitWatch`). This two-phase approach handles Steam starting up, shader caching, or running an update before the game appears: the game is given up to `kSteamStartSeconds` (90 s) to appear before its session is dropped. When the watched process exits, the game is given another `kSteamGoneSeconds` (5 s) to reappear — Proton games sometimes run an install script under the same app ID before the game itself starts. Steam records the play time itself; the launcher doesn't.

When a Steam game has launch option edits queued and Steam is running, those edits can't be applied yet (Steam would overwrite them). `restartSteamAndLaunch()` handles this: it closes Steam, writes the queue once Steam is gone, then starts Steam again with the game. The same flow powers the "Close Steam and apply" button (`closeSteamAndApply()`). Both use `SteamExitWatch` to know when Steam is gone, and give up after `kSteamCloseSeconds` (30 s) with a message.

## Proton games

A Proton game is a non-Steam shortcut — it runs through Steam the same way as a Steam game, but using its shortcut's 64-bit game ID rather than an app ID. The game must be located (its `install_dir` set, or its program file found) before it can launch; a game that isn't installed says so and points the user to locate it.

A game with a [chosen prefix folder](library.md#a-chosen-prefix-folder) has it checked first, by `launch()` and by `restartSteamAndLaunch()` before it closes Steam (`LibraryStore::preparePrefix()`): a missing folder under a parent that's there is made, since Proton stops without a word when it is missing; with the parent missing too the launch is refused with "<game>'s prefix folder isn't available: <path>" (`prefixUnavailable(gameId)`, for the toast's Properties link). A launch while Steam runs with a folder change still waiting ("Launch with old options") isn't checked, as it runs in the folder Steam has.

### Running with umu-launcher (`umu.*`)

A Proton game's `run_with` is `steam` (or absent) or `umu`. A umu game has no shortcut in Steam: the shortcut sync skips it (`shortcutSyncGames()`), it isn't warned about for lacking one, and `Game::umu` says so; its `shortcut` number stays in the file, so switching back finds the same prefix, art and play time, and nothing may read that number as "is in Steam". `GameRunner::launch()` runs a umu game itself (`launchUmu()`), like a Linux game: an own session, Lattis's play time and Stop. The session waits on `umu-run` alone (`setFollowSession(false)`; [except where a program shares the prefix](#running-another-program-in-a-prefix-prefixrun)): it exits once every process in the prefix has ended, and its own session holds only `umu-run`, so following the session would end at once. **Force close** is `DetachedProcess::killTree()` on it (`kill()` would end `umu-run` and leave the game running). A game's launch looks for `umu-run` when it is made, and a missing one, a refused `pfx` or bad launch options answer with an error toast (`message(details, title)`: "<game> didn't start: umu-launcher isn't installed", the text behind **Show**). The prefix folder `prefixFolder()` chose is written to `prefix_dir` unless it is Steam's own `compatdata` folder. A first run downloads Proton and umu's runtime and prints only log lines: while the log's last line of that kind (`Downloading`, `Extracting`, `Setting up`, `Verifying`) isn't `Running '`, `GameRunner.starting` holds the game and the game page shows `StartingNote`; play time counts from `Running '` (a run that ends while it downloads counts nothing), and `kQuickExitSeconds` is measured from there too. An exit with "An internet connection is required" in the log is the toast "<game> didn't start: umu has no internet" instead of the generic one.

**Play time and switching.** A umu game's play time is the file's `play_minutes` and `last_played` (and `library/history/`), as for a Linux game, and the loader reads them instead of Steam's. `Library::saveGame()` copies what Steam had counted into the file when a game switches to umu (if it is more than the file has), so Lattis adds to it. Switching back, `switchRunWith()` writes `steam_minutes`, Steam's total at that moment, and the loader shows Steam's total plus what `play_minutes` has over `steam_minutes` (Steam never saw that play), and the later of the two last-played times; a file switched back before `steam_minutes` existed measures against Steam's total now. Switching to umu again removes `steam_minutes`. Switching never deletes a prefix or a saved time. The [Steam side of switching](steam.md#non-steam-shortcuts) (the shortcut leaving or returning) is `LibraryStore::switchRunWith()`; the editor asks first for a game in Steam (`UmuSwitchPrompt`, "Close Steam and switch" through `closeSteamAndApply()`), and not when no Steam is found. `[steam] default_run_with` (`steam` or `umu`) is what Add a game starts from, and with no Steam it is umu whatever it says. Where umu is used without Steam, the Proton list is `Umu::versions()` with no Steam state, and Add a game skips the checks that need Steam's folders.

`Umu` is pure functions over plain inputs, so the tests use a fake `umu-run` and scratch folders:

- `find(path)` is `umu-run` in a PATH value (empty when it isn't there; `missingText()` says how to get it). Nothing looks for it before the first frame: a game's launch, a program's run and a manager's open look when asked, and the library's background scan looks once for the [mod managers](library.md#mod-managers).
- `versions(steam, home)` lists what `PROTONPATH` can take: Valve's Protons from Steam's folders, only while `~/.steam/sdk64/steamclient.so` exists (Proton Experimental hangs without it); those in `compatibilitytools.d`, with Steam (its own folders) or without it (`~/.local/share/Steam/compatibilitytools.d` and the system folder, read by `SteamScan::toolsIn()`); and `UMU-Latest`, shown as "umu's Proton (latest)", which umu keeps in `~/.local/share/umu` and asks GitHub about at every launch. `protonPath(name, versions, &problem)` turns a game's `proton` into the folder: Steam's fixed names (`proton_experimental`) become the folder they stand for, empty is `UMU-Latest`, an absolute folder is used as it is, anything else is a problem ("isn't there"). `PROTONPATH` is never left unset: umu would install into Steam's folder.
- `prefixFolder(chosen, compatdata, defaultParent, title, home, used)`: `prefix_dir`; else Steam's `compatdata/<shortcut>` if it exists; else a new folder in the default prefix folder; else `~/Games/umu/<title>`. `remember` is true for the last three: the caller writes the folder into `prefix_dir`, so Steam and a rename find it.
- `prefixProblem(folder)`: umu replaces a `pfx` link with one to the folder itself, wherever it pointed, so a folder is run only when `pfx` is absent, a folder or a link to the folder itself.
- `build(run)` makes `<variables> <wrapper> umu-run <exe> <arguments>` as a `LaunchCommand`, plus the start folder (the program's folder unless the game has one). `WINEPREFIX` is the prefix folder in every layout, never its `pfx/` (umu would take that for a second prefix, and Proton would see a prefix from nowhere), with `PROTONPATH` and a `GAMEID` of the game's own (`gameIdFor`; Proton names windows after it, so docks group by it) before the launch options' variables; those three are not overridden by the options, and neither is `verb` (`PROTON_VERB`) when the run names one. The command is run with `programEnvironment()`, as other programs are. Without `umu-run`, with a refused `pfx`, bad launch options or no Proton, it returns `problem` and nothing to run.

### Running another program in a prefix (`prefixrun.*`)

A trainer, a patch or a mod's installer often has to run where the game runs. **Run a program in the prefix** does that once, and a [mod manager sharing a game's prefix](#managers-with-umu-launcher) is started the same way. Both go through umu-launcher, for games Steam runs too, and always with the game's own Proton, so the prefix is never upgraded or downgraded.

`PrefixRun` works out what a program needs to run in a game's prefix and builds its `umu-run` command. It is pure, like `Umu`; `GameRunner` runs what it builds.

- `offered(game)`: true for a Proton game (run with Steam or umu) and a Steam game. Epic, Linux and emulated games aren't offered.
- `listed(game, steam)`: whether the app shows the action (`GameRunner::offersPrefixRun()`). It is `offered()`, and a Steam game also needs a Proton of its own in `CompatToolMapping` or a `compatdata` folder with a prefix: a native Linux build has neither, and Steam's manifest doesn't reliably say which build is installed. So a Windows Steam game with neither, never run, has no action until its first run. It is asked when the menu opens, and for the game page only when its button is in the list.
- `target(game, file, steam, versions, home)` returns a `Target`: the prefix folder, `PROTONPATH`, the prefix's layout and the variables of the game's launch options (its wrappers and arguments are left out). `game` gives the id, title and platform; `file`, the rest (`Game::shortcut` is 0 for a umu game, whose `compatdata/<shortcut>` may still be its prefix).
  - **Prefix:** a Proton game's is `prefix_dir`, else the folder its launch options name, else `compatdata/<shortcut>`; a Steam game's is `compatdata/<appid>` in whichever library has it. It must hold a `drive_c` already: `runinprefix` creates no prefix, and on an empty folder it fails and leaves half of one behind.
  - **Proton:** a Steam game's is Steam's `CompatToolMapping` entry, else Steam's default (app 0); a Steam-run Proton game's is its `proton`, else the same two for its shortcut; a umu game's is its `proton` (empty is umu's own). `versions` (`Umu::versions()`) turns the name into the folder.
  - When it can't run, `problem` says which case (`NotOffered`, `NoProton`, `UnknownPrefix`, `UnavailablePrefix`, `MissingPrefix`, `MissingProton`, `BadOptions`) and `problemText` what to tell the user. A native Linux build with a default Proton set in Steam looks like a Windows game that never ran, and gets `MissingPrefix`.
- `command(target, umuRun, program, verb)` is `Umu::build()` for it, started in the program's folder; a failed target or a missing `umu-run` gives `problem`. `verb` is `PROTON_VERB`, `runinprefix` unless given: umu's default (`waitforexitandrun`) waits for everything in the prefix to end first, so a program would never start while the game runs. An empty `verb` leaves that default, which is what creates or upgrades a prefix. Wrappers and arguments added to `target.options` are used.

**A program's run.** `prefixRunPlan(gameId)` answers before the file dialog: `{folder, program}`, where the dialog starts (the game's folder) and a file that stands in for it (`LATTIS_PREFIX_PROGRAM`), or `{title, error, launch}` for a toast, `launch` being the game to offer to run when its prefix isn't made yet. `runInPrefix(gameId, program)` asks again and starts it as a session of its own, keyed `prefix-run:<n>` (`PrefixRun::kKeyPrefix`): it is in `running()`, `forceClose()` kills its tree and `starting` holds it while umu downloads, but it emits no `sessionStarted`/`sessionEnded`, records no play time and isn't named by the quit question. `programsIn(gameId)` lists the running ones for the game menu's **Force close** entries, the way back once the toast is dismissed. `programEnded(key, text, details, kind, action)` is its toast; an empty `text` (force closed) only takes the running one away. After umu's `Running '` line a non-zero code is the program's own; before it, umu failed.

While it runs, the game's prefix counts as in use: `uninstall()`, `uninstallProton()` and prefix moves refuse. Launching the game says "<game> starts once <program> closes" and puts it in `waiting` (game id to what it waits for), which `StartingNote` shows on the game's page until that closes, since a game's launch (`waitforexitandrun`, Steam's and umu's alike) waits for everything in the prefix. Steam's session lasts as long for the same reason: a Steam-run game stays running, and Steam keeps counting, until the programs in its prefix have closed, which Lattis can't change.

**A umu game's session ends with the game,** not with its `umu-run`, which stays until every program in the prefix has closed. `umu-run` exiting is still the normal end; only a game that shared its prefix with a program is watched. Its `umu-run` tree is searched at each poll for a Windows program (`DetachedProcess::treeRunsWindowsProgram()`: a process named `*.exe` outside `C:\windows`, Proton's `xalia.exe` aside; the joined program has a tree of its own). Once seen and then gone for `kSteamGoneSeconds` (`setUmuGoneTimeout()`), the session is recorded without that wait. A game launched while a program runs counts from when its process appears or the program ends.

### Running a game's installer (`wininstaller.*`)

Pure functions for installing a Windows game from its installer through umu-launcher; [`GameRunner` runs it](#the-installers-run) below. [Finding the game afterwards](library.md#finding-the-game-an-installer-made) is `installerfind.*`. Tests: `tests/wininstaller_test.cpp`, with small stand-ins for installers in `tests/data/installers/` (never real ones).

- `nameLooksLikeInstaller(name)` is the file name's pattern (`setup*`, `install*`, `*_setup*`, `*installer*`, case-insensitive, the name only, not its folders). `kindOf(path)` reads the first 4 MB of the file for a signature, never trusting the name: **Inno Setup** (`Inno Setup Setup Data`, which sits right after the stub, or `InnoSetupLdrWindow`) or **NSIS** (`NullsoftInst` after the `0xDEADBEEF` magic, or `Nullsoft Install System`), otherwise `Kind::Other`; it needs the `MZ` header. `looksLikeInstaller(path)` is the pattern or a signature (OpenTTD's NSIS installer has no pattern name).
- `titleFromName(name)` takes the `.exe`, `setup_`/`gog_` and trailing `_setup`/`installer`, version numbers (`1.38.0.2`, `v1.2`), `(…)` and `[…]` tags (GOG's build tag and `(64bit)`) and architecture words off, and capitalizes lower-case words (small words such as "of" stay lower case after the first). Names with no `_` or space are split at `-`. Empty when nothing is left (`setup.exe`), for the caller to fall back on.
- `winePath(path)` is the folder as Wine sees it (`Z:\home\me\Games`).
- `arguments(kind, folder, showWindows)` is what follows the installer on the command line, plus the folder it will really use:
  - **Inno:** `/DIR=Z:\…` as **one** argument, spaces included (split at a space, Inno takes the first word and still exits 0).
  - **NSIS:** `/D=Z:\…`, **last**, split into one argument per space-separated word (one argument with a space is silently ignored and the game goes to `Program Files`). Repeated spaces in the folder collapse to one, and `folder` holds the collapsed path, which is where the files will be.
  - **Silent** only when `showWindows` is off, for these two kinds: Inno `/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-`, NSIS `/S`. GOG's Inno installers abort at their Welcome page when silent, so the windows are the dependable mode (the dialog's switch is on by default). Any other installer gets no arguments and shows its windows.
- `build(run, &folder)` is `Umu::build()` for `umu-run <installer> <arguments>`: `WINEPREFIX`, `PROTONPATH` and `GAMEID` as for a game, plus `WINEDLLOVERRIDES=winemenubuilder.exe=d` (the installer adds no entries to the desktop's menus; its `.lnk` files are still made), and umu's default verb, which creates or upgrades the prefix. It starts in the installer's folder. `umu-run` exits when every process in the prefix has ended, so its exit is the end of the install.

#### The installer's run

`runInstaller(gameId, showWindows = true)` runs the installer of a game with `install_state` (a Proton game's `installer`) through `umu-run`, for games Steam runs too. It returns `{id}` (the session key, `installer:<game id>`, `WinInstaller::kKeyPrefix`) or the refusal `{title, error}`: the game isn't installing (empty map), already running, a prefix is being moved, something runs in the prefix, the installer file or `umu-run` isn't there, no Proton, a prefix folder that can't be used.

- **The prefix** is the game's as for a umu game (`umuPrefix()`, shared with `launchUmu()`: `prefix_dir`, else `compatdata/<shortcut>`, else a new folder, written to `prefix_dir`). **The install folder** is `install_dir`, else `[steam] install_folder/<title>`; `WinInstaller::build()` may collapse repeated spaces in it for NSIS, and the run keeps that one.
- **Before it starts**, `InstallerFind::listPrograms()` lists the prefix and the install folder. After it exits, `InstallerFind::candidates()` is run against that list.
- **It's a session** in `m_sessions`, with `umu` set and `programIn` the game, so `running()` and `prefixBusy()` see it and a game sharing the prefix says "starts once setup.exe closes". It waits on `umu-run` alone (`setFollowSession(false)`): umu-run exits once every process in the prefix has ended, so its exit is the end of the install. It records no play time, emits no `sessionStarted`/`sessionEnded` and isn't in `programsIn()`. Its output is `installer:<game id>.log` (replaced at the next run). The state on disk doesn't change: `install_state` stays until the program is picked, so a restart of the launcher finds no session and the game as "Finish installing". `installing` (property, `runningChanged`) lists the games whose installer runs.
- **`installerEnded(gameId, result)`** follows the exit; `installResult(gameId)` keeps `result` until the next run (lost with the launcher). `result` is `{outcome, text, details, exitCode, candidates, folder, log}`: `outcome` is `finished` (a candidate appeared), `nothing` (`text`: "Nothing was installed", with Run again and Cancel to offer), `failed` (a non-zero exit or a signal; `text` says which, "didn't start" when umu itself stopped before its `Running '` line, "umu has no internet" for that case; candidates are still counted, since an exit 0 proves nothing and a failed one may have left a game) or `stopped`.
- **`stopInstaller(gameId)`** is `DetachedProcess::killTree()` on `umu-run` (the outcome is `stopped`; deleting the prefix and folder, and removing the game, is the caller's). `installCandidates(gameId)` lists `{exe, startDir, arguments, shortcut, score, size}` best first; after a restart there is no list from before the install, so only the programs a shortcut points at are offered.
- Tests: `launch_test.cpp` (`installer*`), with a fake `umu-run` that records its arguments and environment.

### Prefix folders and moves

**Moving a prefix** ([library.md](library.md#moving-a-prefix)) needs the game, the managers in its prefix and Steam closed. `prefixBusy(gameId)` says which of the first two runs (started here or by Steam itself); the runner gives `Library` that and a running Steam as the move's guard. While a move or copy runs, launches that go through Steam are refused. While [every prefix is moving](library.md#moving-every-prefix), `launch()`, `restartSteamAndLaunch()` and `launchModManager()` refuse everything ("Moving prefixes: wait for it to finish, then launch <title>."); that move asks what runs in a prefix through `Library::setPrefixUse()`. `closeSteamForMove()` asks Steam to close, unless a game runs in it (`steamGameRunning()`, its title), and emits `steamClosedForMove()` once it has, without the restart that Close Steam and apply makes; Steam stays closed until `startSteamAgain()`, which writes what waits in the queue and starts it. `cancelCloseSteamForMove()` before then starts it as soon as it has closed. A Steam that doesn't close in time gives the usual message.

## Linux games

A Linux game runs its program directly through `DetachedProcess`, with its launch options applied: the wrapper runs first (e.g. `gamemoderun ./game`), then the program, then the trailing arguments. The working directory is `start_dir` from the game file, falling back to the program's folder.

Linux games need special session tracking because launcher scripts are common: a script starts the real game binary and exits. `DetachedProcess` can be told to follow the session (`setFollowSession(true)`): after the program exits, it polls `/proc` every `sessionPollInterval()` ms to check whether any non-zombie process is still in the session (which was created with `setsid`). The game is counted as running until the session is empty.

A program that exits with an error sooner than `kQuickExitSeconds` (10 s) didn't really start; that's treated differently from a session that runs to completion. A session the user ended with Close (`forceClosed`) is never that: it is recorded like any other.

### Flatpak games

A Linux game with `flatpak` runs `flatpak run [--env=NAME=value…] <id> [arguments]` (`buildFlatpakCommand()`, the program found by `FlatpakInstall::program()`), without a shell, from the home folder, following the session. The launch options' variables become `--env=` so that they reach the sandbox; a wrapper before `%command%` wraps `flatpak run` itself and so runs outside it. A bad app id, no `flatpak` command or an app that isn't installed is a message.

Everything `flatpak run` starts (bubblewrap, the app, its D-Bus proxy) stays in the session it was started in, so **Close** ends a Flatpak game as it does any Linux game and `flatpak kill` isn't needed. Signalling only the first process would leave the sandbox running.

What a wrapper reaches, tried with Flatpak 1.18: `gamemoderun` works as far as it goes (GameMode registers the outer process and is active while the game runs, though what it sets per process stays outside the sandbox, and the log gets GameMode's D-Bus errors); `mangohud` doesn't (`LD_PRELOAD` and the host's library stop at the sandbox, and only `MANGOHUD=1` gets in). So `SteamPreset::worksInFlatpak()` offers, and applies by default, GameMode and the presets without a wrapper.

`uninstallFlatpak(gameId, action)` runs `flatpak uninstall --user --noninteractive -y <id>` in a `FlatpakJob` and, once it succeeds, hands `action` (`"keep"`, `"hide"` or `"remove"`) to `Library::finishFlatpakUninstall()`. It returns why it was refused (running, a mod manager of it running, already being uninstalled, a read-only library, an app that isn't installed per user, no `flatpak` command), else `""`, and `flatpakUninstalled(gameId, error)` follows. Meanwhile `launch()` refuses the game and `uninstallTitles()` lists it for the quit question.

## Epic games

An Epic game is handed to Heroic, which installs, updates and runs it. `HeroicLocate::launchArgs()` builds the command: `heroic --no-gui "heroic://launch?appName=<app>&runner=legendary&gui=false"`, or the same through `flatpak run`, or through `xdg-open` for an AppImage, which can't pass `--no-gui`. `gui=false` keeps Heroic's window out of the way, and hides it if it was open.

A game that isn't installed only opens Heroic and starts no session. Heroic has no way in to a game's page, so `copyRequested()` puts the title on the clipboard, and a toast says to paste it in Heroic's search. The launch URL would ask whether to install it, but Heroic 2.22.4 does nothing on Yes, and with its window hidden the dialog crashes it on Hyprland. `openHeroic()` starts Heroic or shows its window (`openArgs()`: no `--no-gui`, and `heroic://ping` through `xdg-open`, which needs a URL). Heroic has no URL for a game's page, so `openEmulator()` opens Heroic too.

Whether Heroic runs also decides when an Epic game's edited Wine version and launch options are written (see [heroic.md](heroic.md#waiting-for-heroic-to-close)). Launching doesn't touch that queue: a game launched while edits wait runs with Heroic's old settings, and the edits are written once Heroic has closed.

Heroic is one instance, so the process we start means one of two things. If Heroic was closed, it runs the game and exits after it. If Heroic was running, it passes the URL on and exits at once, and that exit says nothing. Neither case can be told apart at launch, so a session ends on either signal that the game closed:

- `lastPlayed` in `timestamp.json` differs from what it was at the launch. Heroic rewrites it when a game closes, even for a session too short to add a minute. `m_heroicPoll` reads it each second while a session lasts, and once more when the process exits, since a Heroic that was closed has written the file by then.
- The process failed within `kQuickExitSeconds`: "Heroic closed right away" with an **Open log** action on the session's log, and the session ends. An emulator that exits that fast gets the same ("<emulator> closed right away").

A launch that stops early (a missing install folder opens Heroic's own dialog) writes nothing, so nothing ends the session and the game stays Running. There's no timeout, since a running game gives no sign either. The way out is Close: `forceClose()` kills our process and its session if it's still alive, as that's the Heroic running the game, and otherwise just stops waiting. In that second case a game that did start keeps running. Its time still comes in, as Heroic's total is what counts.

`update(gameId)` on an installed Epic game with an update waiting queues `legendary update <app> -y` on the same runner, and `launch()` does that instead of opening Heroic while an update is waiting. A problem (no Legendary, as in a Flatpak: "update it in Heroic"; the game or its mod manager running) comes as the `message` signal, so the chip and the menu need no error handling; a game that already has a job is left alone. When an update job finishes the store rescans, so the update state is read again. `epicJobTitles()` lists the games whose job runs or waits, for the quit question; quitting stops the running job (`LegendaryJobs`' destructor sends SIGINT).

`epicInstallPlan(gameId)` is the Install dialog's start (`appName`, `folder`, `sizeState` `known`, `checking` or `unknown`, `downloadSize`, `diskSize`, `platform`); `checking` asks Legendary and the answer comes as `epicInstallInfo(appName, plan)`, kept for the run. `freeSpace(folder)` and `sizeText(bytes)` feed its lines (`LATTIS_FREE_SPACE=<bytes>` fakes the free space for a screenshot). `epicInstallWine(gameId)` gives the dialog its Wine part for a Windows build (`wines`, the default `wine`, `lastWine`: the `bin` saved as `[heroic] epic_install_wine`, which the dialog picks when it is still in `wines`; `prefix`: Heroic's `defaultWinePrefixDir` plus the title; and `sharedPrefix`: `defaultSettings.winePrefix`, else `<defaultWinePrefixDir>/default`). `installEpic(gameId, folder, wine, ownPrefix)` first writes the picked Wine (when it isn't Heroic's default) and, with `ownPrefix`, the game's own `winePrefix` into `GamesConfig/<app>.json` (queued while Heroic runs, like Properties' edits), so the uninstall dialog can offer that prefix; with the shared prefix nothing is written for it. It then queues `legendary install` and saves a changed folder as `[heroic] epic_install_folder` and, for a Windows build, a changed Wine as `[heroic] epic_install_wine`; the error comes back as the return value. A finished install rescans the store and says "<title> installed". Without Legendary (a Flatpak Heroic) the main window doesn't open the dialog and Launch keeps opening Heroic and copying the title.

`uninstallEpic(gameId, files, prefix, permanent)` queues a job on `LegendaryJobs` ([heroic.md](heroic.md#legendary-jobs); it can't race an update) that runs Heroic's own Legendary (`HeroicLocate::findLegendary()`: the install folder next to the `heroic` on the `PATH`, `/usr/lib64/heroic`, `/usr/lib/heroic`, `/opt/Heroic`, else a `legendary` on the `PATH`; none for a Flatpak) as `legendary uninstall <app> -y` with `LEGENDARY_CONFIG_PATH` set to the root's `legendaryConfig/legendary`, so Heroic needn't be running. Legendary deletes the manifest's files for good, but not what the game made while running (DXVK and vkd3d-proton shader caches), so `Library::removeEpicLeftovers()` then moves what is left of the install folder (taken before the job, as `installed.json` loses it) to the trash, or deletes it when there is none, unless `Uninstall::refusal()` refuses the folder. Legendary leaves the prefix and `GamesConfig/<app>.json`; the prefix goes through `Library::removeEpicPrefix()` after it, to the trash, and only when `HeroicSaves::ownPrefix()` says no other game or Heroic's default uses it. The answer comes by `epicUninstalled(gameId, result)` (`error`, or `trashless` to run again with `files` off and `permanent` on, as in the Proton dialog); the game stays in `heroic.toml`, and the scan sees `installed.json` change, so it shows as not installed. `EpicUninstall.qml` is the dialog; `Library.epicUninstallChoices()` gives it the paths and sizes.

The runner records nothing for these games. `endHeroicSession()` asks the store for a scan, which reads Heroic's total (see [library.md](library.md#play-time-from-heroic)); the scan also covers a `timestamp.json` that didn't exist at the last scan, so nothing was watching it.

## Mod managers

`launchModManager(id)` opens a mod manager. Its session is keyed `mod-manager:<id>` (`ModManagers::kKeyPrefix`) in the same two maps as games, so `running()`, `forceClose()` and the "a game is running" checks cover it; `runningManagers()` is the ids alone, for the button's and the row's running state. `runningTitle(id)` names any running id (a game's title or a manager's name).

- **Native** managers run as Linux games do, directly and following the session, with the manager's launch options and start folder (else the program's folder). The program can also be a Flatpak app id (`org.example.App`, no `/`), run as `flatpak run <id>`. A missing or non-executable program, a missing start folder or a launch options problem is a message.
- **Proton** managers run with umu-launcher when `umu-run` is there at the open (`LibraryStore::managerUmuRun()`; [below](#managers-with-umu-launcher)). Without it they go through Steam, and with neither they are refused ("needs umu-launcher or Steam"). When what the open finds differs from what the last scan found, the store scans again, so the Steam sync follows; umu gone since then refuses this one open ("open … again in a moment").
- **Through Steam,** a Proton manager runs like a Proton game: `steam://rungameid/` with the shortcut's game ID. A manager sharing a umu game's prefix with a Proton Steam doesn't have is refused first ("Install umu-launcher to run…", [`needsUmu`](library.md#mod-managers)), and `missingPrefixGame()` is `""` for it. A manager whose shortcut was deleted in Steam (`in_steam = false`) or has no ID yet says so. While Steam runs, a shortcut still waiting to be added, or other changes waiting for Steam (its launch options or Proton version decide the prefix), refuse the launch with a message; with Steam closed the queue is written first.
- **A Proton manager sharing an Epic game's prefix** has no shortcut and doesn't go through Steam: `launchEpicManager()` runs it directly with `startSession()`, following the session, so Running, Stop and Force close work as for a native manager. `buildEpicManagerCommand(prefix, exe, options, umu, steamRoot, umuGameId)` (`launchcommand.*`) builds the command the way Heroic runs the game, from the game's `HeroicPrefix` (see [heroic.md](heroic.md#a-game-prefix-for-a-mod-manager)): for a Proton build, `umu-run` (`WINEPREFIX`, `PROTONPATH` = the folder of the build's `proton` script, a `GAMEID` of the manager's own (`Umu::gameIdFor`, so docks don't group it with other umu programs), `STORE=egs`) when it is on the PATH, else `<proton> run` (`STEAM_COMPAT_DATA_PATH`, `STEAM_COMPAT_CLIENT_INSTALL_PATH`, `SteamGameId=0`, `SteamAppId=0`); for a Wine build, the build's binary with `WINEPREFIX`. The game's `enviromentOptions` and `WINEESYNC`/`WINEFSYNC` (from Esync/Fsync) come first, the manager's own launch options (variables, wrapper, arguments) apply on top and win; the game's wrappers and launch arguments are not carried over. The start folder is the manager's, else the program's folder. A Wine build that isn't found is a message. `GameRunner::setUmuProgram()` replaces the PATH lookup for tests. Heroic needn't be closed (nothing is written to its files). Not covered: starting the Epic game from inside the manager goes around Legendary, so a game that needs the Epic login may refuse to start; GOG and Amazon games; Heroic's Flatpak sandbox (such a manager keeps its own prefix); installers in the prefix.

Whatever runs it:

- **The game's prefix must exist.** For a manager that shares a game's prefix, a missing `compatdata` folder (or, in a folder chosen for the game, a missing `drive_c`; with umu-launcher, a missing `drive_c` wherever the prefix is, as for a program) refuses the launch with "Run <game> once first, so Proton creates its prefix" (an Epic game's: "…so Heroic creates its prefix"); `missingPrefixGame(id)` is that game's id (or `""`), for a Launch button, and `missingPrefixMessage(id)` the message for it. A chosen folder that isn't available refuses it with the game's own message instead, and `missingPrefixGame()` is `""`. Steam may still create an empty `compatdata/<shortcut id>`; that is harmless.
- **Nothing is recorded:** a manager's session adds no play time, last played or history (`onFinished()` skips it), and the main window isn't minimized for it (`while_running`). `sessionStarted`/`sessionEnded` still carry the key.
- **Uninstalling a game is refused while one of its managers runs** (`uninstall()` for Steam games, `uninstallProton()`, `uninstallEpic()`), as it is while the game runs.
- **Removing a manager** (`removeModManager(id, files, prefix, shortcut, permanent)`) is refused while it runs, then goes to `Library::uninstallModManager()`.

### Managers with umu-launcher

`launchUmuManager()` builds the command with [`PrefixRun`](#running-another-program-in-a-prefix-prefixrun) and runs it as a session of its own (`killTree()` for Force close, the `starting` state while umu downloads; the main window shows a loading toast for it, as a manager has no page to say so). It is refused while a prefix is being moved.

- **A game's prefix** is `PrefixRun::target()` for that game: its folder, its Proton and its launch options' variables, with the manager's own variables, wrapper and arguments on top, and `PROTON_VERB=runinprefix`, so it joins what runs there.
- **Its own prefix** is `modManagerOwnPrefix()` (written to `prefix_dir` the first time when it is a new folder) with `modManagerOwnProton()` and umu's default verb, which creates and upgrades it.
- A manager in a game's prefix counts there as a program does: a umu game it joins ends its session with the game, so the manager's time isn't play, and a game launched meanwhile says "<game> starts once <manager> closes".

## Sessions and play time

`GameRunner` has three separate session maps: `m_sessions` for ROM and Linux games (each holds a `DetachedProcess`), `m_steamSessions` for Steam and Proton games (each holds a `SteamSession`) and `m_heroicSessions` for Epic games (each holds a `HeroicSession`). Mod managers use the first two, and programs run in a prefix the first. The union of their keys is `running()`, the QML property.

`forceClose()` kills with SIGKILL, so the usual exit handling follows: a ROM or Linux game's session is recorded as any other. `DetachedProcess::killSession()` kills every process in the session (it was created with `setsid`); `killTree()` kills a process and its descendants, for Steam games, where the launch process is Steam's, not the game's own session. A Steam game whose process hasn't appeared yet has nothing to kill, so `forceClose()` drops its session instead: Steam may never start it (a game borrowed by a family member opens its store page instead), and the button would otherwise stay on Close for the whole `kSteamStartSeconds`.

For tests, the places a run reaches outside the launcher can be replaced: `setSteamProgram()`, `setHeroicProgram()` and `setLegendaryProgram()` (an empty program means none is found, so a test never runs the user's own Legendary; `LATTIS_LEGENDARY` sets it in a screenshot run), and `setProcDir()`, the folder where Steam's and Heroic's games and Heroic itself are looked for (`/proc` by default), so `forceClose()` and `closeHeroicAndApply()` only ever signal the processes a test lists there. The waits can be shortened: `setSessionPollInterval()`, `setSteamCloseTimeout()`, `setSteamGoneTimeout()` and `setUmuGoneTimeout()` (`kSteamGoneSeconds`) and `setHeroicCloseTimeout()` (`kHeroicCloseSeconds`; the message still names the real wait).

When a non-Steam session ends, the runner measures its length. Sessions shorter than `minSessionSeconds` (default 30, configurable in `[launch]`) are too short to count — a crash on startup shouldn't affect play time or last-played date. Longer sessions add their minutes to the game file's `play_minutes` and update `last_played`. `Library::recordPlaySession()` also appends the session to the game's play history (`library/history/<id>.toml`), in the same call, so the history holds exactly the sessions that count. Steam and Proton games record nothing here: their history is made from Steam's play time totals (see [library.md](library.md#play-history)).

## The environment

`programEnvironment()` builds the environment for a launched program (a game, an emulator, a mod manager; the folder, file and link openers use `childEnvironment()` instead). It starts from the launcher's own environment, then applies the command's variables on top. When the launcher runs as an AppImage, `programEnvironment()` strips what AppImage adds — `APPDIR`, `APPIMAGE`, `ARGV0`, `OWD`, and the folders inside `APPDIR` that AppImage injected into `PATH`, `LD_LIBRARY_PATH`, `QT_PLUGIN_PATH` and similar — so games and emulators don't accidentally load the launcher's Qt or libraries. It also takes out `QT_QPA_PLATFORMTHEME` when `main()` set it to `xdgdesktopportal` itself (the launcher's file dialogs use the portal), and puts back the value the user had, through `restorePlatformTheme()`; a child never gets a theme the launcher chose for itself.

**The rule: every child goes through `programEnvironment`.** Nothing the launcher starts inherits its environment as it is. `childEnvironment()` is `programEnvironment()` of the launcher's own environment as a `QProcessEnvironment`, for `QProcess::setProcessEnvironment`. The starters:

| Starter | Program |
|---|---|
| `DetachedProcess` | games, emulators, mod managers and programs run in a prefix |
| `GameRunner::runSteam`, `openFile` | `steam`, the terminal editor |
| `GameRunner` (Hyprland focus) and `WindowState::compositorRounding` | `hyprctl` |
| `LegendaryJobs` (jobs and `legendary info`) | Legendary |
| `SteamMedia::remuxClip` | `ffmpeg` |
| `FfmpegTool` and `FlatpakJob` (`Services` hands them `programEnvironment()` of the launcher's own) | the ffmpeg check, `flatpak` |
| `DesktopEntry` | `--appimage-extract` |
| `Restart` | the new launcher |
| `openUrl()` | `xdg-open` |

`openUrl(url)` runs `xdg-open <url>` detached with the cleaned environment. It is the one way the app opens a folder, a file or a web link: `QDesktopServices::openUrl` and `Qt.openUrlExternally` start `xdg-open` with the launcher's own environment, so a file manager started from the AppImage would load the bundle's Qt. QML calls `GameRunner.openUrl(url)`; `tools/ui-lint.py` fails on `Qt.openUrlExternally`. A new starter uses `childEnvironment()` or `programEnvironment()`, and its test runs a fake program that dumps its environment (`tests/appimageenv.h`).

## Settings

`[launch]` in `settings.toml` has two keys:

- `while_running`: what the main window does while a game runs. `"minimize"` minimizes it; `"stay"` (the default) leaves it open. Hyprland doesn't support minimize, so it stays regardless.
- `min_session_seconds`: sessions shorter than this don't count toward play time or last-played (default 30, range 0–3600).

`GameRunner::start()` reads the file and watches it; edits take effect without a restart.

## Files

| File | What it does |
|---|---|
| `gamerunner.*` | `GameRunner` singleton: launching all game types, session tracking, play-time recording, Steam restart flow, settings |
| `detachedprocess.*` | `DetachedProcess`: starts a program that outlives the app, watches it via pidfd, optionally follows its session |
| `launchcommand.*` | `LaunchCommand` struct and `buildLaunchCommand()`, `buildProgramCommand()`, `buildFlatpakCommand()`, `programEnvironment()` |
| `umu.*` | Running a Proton game with umu-launcher: finding `umu-run`, the Proton versions, the prefix folder and `build()` |
| `prefixrun.*` | `PrefixRun`: the prefix, Proton and command for running a program in a game's prefix |
| `wininstaller.*` | `WinInstaller`: recognizing a Windows game installer, its title from its name, its command line (`/DIR=`, `/D=`) and the umu-run command that runs it |
| `launchoptions.*` | Parsing Steam launch options strings into env vars, wrapper and arguments |
| `launchsettings.*` | `LaunchSettings` struct and `parseLaunchSettings()` |

## QML reference

### `GameRunner` properties

| Property | Type | Description |
|---|---|---|
| `running` | `QStringList` | IDs of the games running now |
| `runningManagers` | `QStringList` | IDs of the mod managers running now (`running` has them as `mod-manager:<id>`) |
| `installing` | `QStringList` | IDs of the games whose [installer](#the-installers-run) runs now |
| `minimizeWhileRunning` | `bool` | `while_running = "minimize"` is set |
| `minSessionSeconds` | `int` | Minimum session length that counts |
| `problems` | `QStringList` | Settings parse errors; in `Problems` as `launch` |
| `closingSteam` | `bool` | `closeSteamAndApply()` is waiting for Steam to close |
| `closingHeroic` | `bool` | `closeHeroicAndApply()` is waiting for Heroic to close |
| `legendary` | `LegendaryJobs` | The Epic job queue ([heroic.md](heroic.md#legendary-jobs)), constant |

### `GameRunner` signals

| Signal | Description |
|---|---|
| `message(text, title, action)` | Text for a toast: a problem or result from a queued Epic job, a refused update, Steam not closing in time. `title` is the short title of an error and empty for a result. `action` is an optional `QVariantMap` for what the toast offers next: `kind` (`openPath` and `openLog`: `path`; `play`: `gameId`; `editGame`: `gameId`, `tab`; `openHeroic`; `settings`: `category`, `item`) plus its arguments. `Main.qml`'s `toastAction()` turns it into the `{ text, run }` link, so C++ names no QML function. `SavesBackup::Service::message` takes the same map, and `GameSaves::backedUpAll(title, written)` tells the overview whether to offer **Open folder** |
| `sessionStarted(gameId)` / `sessionEnded(gameId)` | A game's session began or ended (any kind) |
| `emulatorExited(gameId)` | An emulator opened by `openEmulator` (without the game) exited; no session is kept for it |
| `programEnded(key, text, details, kind, action)` | A [program run in a prefix](#running-another-program-in-a-prefix-prefixrun) ended: the toast's text (empty when force closed), details, kind (`success`, `error` or empty) and `action` as in `message` |
| `installerEnded(gameId, result)` | A game's installer exited or was stopped; `result` as `installResult()` |
| `copyRequested(text)` | The text to put on the clipboard (an uninstalled Epic game's title, as Heroic can't open its page; whatever `copyText` was given) |
| `epicUninstalled(gameId, result)` | An Epic uninstall finished; `result` carries `error`, or `trashless` to ask for a run with files off and permanent on |
| `epicInstallInfo(appName, plan)` | Legendary's answer for an Install dialog whose `epicInstallPlan` said `checking` |

### `GameRunner` invokables

| Method | Returns | Description |
|---|---|---|
| `launch(gameId)` | `string` | Launch a game; toast message or `""` |
| `restartSteamAndLaunch(gameId)` | `string` | Close Steam, apply queued edits, launch; toast or `""` |
| `openEmulator(gameId)` | `string` | Open the emulator without the game (or Steam's game page) |
| `offersPrefixRun(gameId)` | `bool` | Whether the game has **Run a program in the prefix** (`PrefixRun::listed()`) |
| `prefixRunPlan(gameId)` | `map` | Before the file dialog: `{folder, program}` or `{title, error, launch}` ([above](#running-another-program-in-a-prefix-prefixrun)) |
| `runInPrefix(gameId, program)` | `map` | Run a program in the game's prefix: `{id, program}` or `{title, error, launch}` |
| `runInstaller(gameId, showWindows)` | `map` | Run a game's installer in its prefix: `{id}` or `{title, error}`; `installerEnded` follows ([above](#the-installers-run)) |
| `stopInstaller(gameId)` | `string` | Stop the game's installer (its whole tree) |
| `installCandidates(gameId)` | `list` | The programs to offer after an install: `{exe, startDir, arguments, shortcut, score, size}` |
| `installResult(gameId)` | `map` | How the last installer run ended: `{outcome, text, details, exitCode, candidates, folder, log}` |
| `openFolder(gameId)` | `string` | Open the game's folder in the file manager; for a [Flatpak game](#flatpak-games) the app's `~/.var/app/<id>`, with a message while it has none (it's made when the app first runs) |
| `saveFolder(gameId)` | `string` | The folder Open save folder would open without the saves finder, or `""`: the first of the game's `save_paths` that exists (a file's folder; a Flatpak game's `~` is tried in `~/.var/app/<id>` first, then the home), else the guessed one: for a ROM game, the ROM's folder if its emulator (the one it would launch with, else its first) has `saves_beside_rom`, then the first existing entry of the emulator's `saves` for the install found; for a Proton game, its [prefix](library.md#prefix-folders)'s user folder (`GamePrefix::user()`, in `Library::protonPrefix()`); for a Steam game, that folder in `compatdata/<appid>` of the first Steam library that has it. Linux games have no guessed one. The menu entry and the page button show only when it isn't empty |
| `openSaveFolder(gameId)` | `string` | Opens the first own save location that exists; else, for a game that isn't a ROM, asks `setFindSaves()`'s function (from `Services`: `GameSaves::findPaths`) for the saves a backup would find and opens the first one's folder once they're found, falling back to the guessed folder; a ROM game opens the guessed folder at once. Returns the toast or `""`; a failure after the search arrives through `message` |
| `folderExists(path)` | `bool` | Whether `path` (`~` expanded) is a folder; Properties uses it to dim a media folder that isn't found |
| `shownPath(path)` | `string` | The path with `~` for the home folder, as written to the game files |
| `openUrl(url)` | `bool` | Open a link, folder or file with `xdg-open` (the environment rule above); false when `xdg-open` can't start |
| `openDataFolder()` | `string` | Open the data dir in the file manager |
| `copyText(text)` | none | Put `text` on the clipboard, through `copyRequested` (Settings → General's **Copy path**) |
| `scrubLogs()` | a ticket | Mask the secrets in the game output files off the main thread; `logsScrubbed(ticket)` when done |
| `openFile(path)` | `string` | Open a file in its default app; a terminal editor gets a terminal window. The path on failure |
| `uninstall(gameId)` | `string` | Uninstall a Steam game through Steam |
| `openSteamProperties(gameId)` | `string` | Open a Steam game's Properties window in Steam (`steam://gameproperties/<appid>`), installed or not; nothing for a Proton shortcut |
| `forceClose(gameId)` | `string` | End a running game with SIGKILL: its whole session (ROM and Linux games), or the process tree under Steam's launch process (Steam and Proton games). A Steam game with no process yet stops being waited for; `""` or a toast |
| `uninstallProton(gameId, files, prefix, shortcut, action, permanent, shownPrefix)` | `map` | Uninstall a Proton or Linux game, as [`uninstallProtonGame`](library.md#uninstalling) answers; refused while it or a manager in its prefix runs |
| `launchModManager(id)` | `string` | Open a mod manager (see Mod managers); toast or `""` |
| `forceCloseModManager(id)` | `string` | `forceClose()` for a manager's session |
| `missingPrefixGame(managerId)` | `string` | The game whose prefix a Proton manager shares, if that prefix doesn't exist yet, else `""` |
| `missingEmulator(gameId)` | `string` | Emulator ID to install for a ROM game with none installed, or `""` |
| `closeSteamAndApply()` | `string` | Close Steam, apply queued edits, restart it; toast or `""` |
| `prefixBusy(gameId)` | `string` | "<name> is running; close it first" for the game or a manager in its prefix, else `""` |
| `prefixUnavailable(gameId)` | `string` | The launch error of a game whose prefix folder isn't available, else `""` |
| `steamGameRunning()` | `string` | The title of a game Steam runs now, else `""` |
| `closeSteamForMove()`, `cancelCloseSteamForMove()`, `startSteamAgain()` | `string` / none | Steam closed for a prefix move and started again after it |
| `closeHeroicAndApply()` | `string` | Close Heroic (SIGTERM to its main processes, polled every 500 ms for up to `kHeroicCloseSeconds`, 15 s), then `Library::applyHeroicPending()`; refused while an Epic game runs (its own session or one Heroic started); doesn't restart Heroic; toast or `""` |
| `steamRunning()` | `bool` | Whether Steam is running |
| `update(gameId)` | `string` | Steam: opens what updates the game; Epic: queues `legendary update` (a problem comes as `message`) |
| `epicJobTitles()` | `stringlist` | Titles of the Epic games whose Legendary job runs or waits, for the quit question |
| `uninstallTitles()` | `stringlist` | Titles of the Epic and Flatpak games being uninstalled (quitting would leave their files half deleted) |
| `openPath(path)` | Open a folder or file (`~` expanded); "doesn't exist yet" or "Could not open" as the error, else `""` |
| `problemFile(message)` | The file in a settings problem message of the form `file.toml:12: …`, in the data dir, if it exists; else `""` |
| `runningTitle(id)` | `string` | What a running id is called: a game's title or a manager's name |
| `uninstallRom(gameId, permanent, alsoRemove)` | `map` | An emulated ROM game's ROM file to the trash, as [`uninstallRomGame`](library.md#uninstalling) answers; refused while the game runs |
| `removeModManager(id, files, prefix, shortcut, permanent)` | `map` | Remove a mod manager, as `uninstallProton` does a game; `{error}` or `{trashless}` |
| `openHeroic()` | `string` | Start Heroic (or raise it); the error, or `""` |
| `legendaryFound()` | `bool` | Whether Heroic's Legendary program was found |
| `uninstallEpic(gameId, files, prefix, permanent)` | `string` | Queue an Epic uninstall; the answer comes as `epicUninstalled` |
| `uninstallFlatpak(gameId, action)` | `string` | Uninstall a [Flatpak game](#flatpak-games)'s per-user app; the answer comes as `flatpakUninstalled` |
| `epicInstallPlan(gameId)` | `map` | The Install dialog's start: `appName`, `folder`, `sizeState` (`known`, `checking`, `unknown`), `downloadSize`, `diskSize`, `platform` |
| `freeSpace(folder)` | `double` | Bytes free where `folder` is or would be made; -1 when unknown |
| `sizeText(bytes)` | `string` | A size as text for the dialog |
| `installEpic(gameId, folder, wine, ownPrefix, prefix)` | `string` | Queue `legendary install` into `folder`; `wine` is one of `epicInstallWine`'s `wines[].wine`, `ownPrefix` gives the game its own Wine prefix, in `prefix` or else `epicInstallWine`'s (only for a Windows build); the error, or `""` |
| `epicInstallWine(gameId)` | `map` | The Install dialog's Wine settings: `wines` (`label`, `wine`), `wine` (the default), `prefix` (the game's own would-be prefix folder); empty when Heroic isn't found |
| `verifyEpic(gameId)` | `string` | Queue `legendary repair`; the error, or `""`; the result comes as `message` |
| `epicJob(gameId)` | `map` | The game's Legendary job (`appName`, `kind`, `percent`, `state`, `error`), empty when it has none |
| `openSteamUrl(url)` | error | C++ only: hands a `steam://` URL to Steam, bare (`SteamStatus` uses it) |
| `setLaunchValue(key, value)` | `string` | Write a `[launch]` key to settings.toml; error or `""`. A written value is read back before it returns |

#### `setLaunchValue` keys

| Key | Values | Default |
|---|---|---|
| `while_running` | `"stay"` / `"minimize"` | `"stay"` |
| `min_session_seconds` | `"0"`–`"3600"` | `"30"` |

### `LaunchOptions::Parts` (map keys)

```
env       list of VAR=value pairs set in the process environment
wrapper   program to run with the game's command after it (e.g. gamemoderun)
args      arguments appended after the game's command
problem   why the string can't be run as is; empty when none
```
