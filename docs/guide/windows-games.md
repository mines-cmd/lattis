# Windows games

Windows games run through Proton, the compatibility layer Steam uses. Lattis can run one of two ways, set for each game under [Run with](#run-with):

- **Steam**, the default: Lattis adds the game to Steam as a non-Steam game (a shortcut), keeps that shortcut up to date, and launches the game through Steam. You need Steam installed.
- **umu-launcher**: Lattis runs Proton itself, with no shortcut and no Steam. You need umu-launcher installed, but not Steam.

These games show on the **Proton** platform either way.

Changed a folder or a text setting by mistake? Click **Undo** on the message at the bottom of Settings, or press Ctrl+Z while it shows.

## Adding a game

Click **+** and pick the game's `.exe` (with a [list of installed apps](adding-games.md#installed-apps) open, press **Choose a file…** first). The dialog fills in:

- **Run with:** Steam, or umu-launcher if you've set that as the [default for new games](#the-default-for-new-games). Without Steam installed, only umu-launcher is offered, and it's chosen for you.
- **The install folder:** the program's folder, skipping generic ones like `Binaries/Win64`, so `Hollow Knight Silksong/Binaries/Win64/Silksong.exe` gets `Hollow Knight Silksong`.
- **The title**, from that folder's name.
- **The Proton version:** the one set as **Proton version** on Settings → Proton, else the one Steam uses for other games. With umu-launcher it's "umu's Proton (latest)", which umu downloads itself, unless the one you set is in its list too.
- **The prefix folder:** Steam's, or a new one in your [default prefixes folder](#a-folder-for-new-games). A umu-launcher game with neither gets [a folder of its own](#prefix-folder) when it first launches.
- **The presets** ticked on Settings → Proton (see [Presets for new games](#presets-for-new-games)), and the launch options.

Change any of them, then Add. A Steam game's shortcut goes into Steam right away if Steam is closed, or as soon as it closes (see [Changes wait for Steam to close](steam.md#changes-wait-for-steam-to-close)); a umu-launcher game has none.

### Shortcuts you already have in Steam

**Add existing shortcuts**, on Settings → Steam (or the setup guide's Steam step), lists the non-Steam games in Steam that aren't in Lattis yet. Those Steam runs with Proton are checked; uncheck anything that isn't a game. They come in as they are: their saves, art and play time stay with them, and nothing changes in Steam.

Picking an `.exe` with + that's already a shortcut in Steam is refused, so Steam doesn't get it twice; use Add existing shortcuts instead.

A Windows game added without an icon of its own gets its program's icon, the one your file manager shows for the `.exe`, as its icon when you add it or finish installing it. It is an ordinary icon: remove or replace it in Properties → Images and it stays that way. To get the program's icon back, hover the icon there and press the box button.

## Installing from an installer

Click **+** and pick an installer (a `setup.exe`, a GOG offline installer, an Inno Setup or NSIS package). When the file looks like one, Lattis asks: **Install the game** or **Add as the game**. For another `.exe` the **It's an installer** switch in the dialog does the same. Installing needs [umu-launcher](#installing-umu-launcher), whichever you run the game with.

The **Install a game** dialog has the title (from the installer's name), **Run with**, the **Proton version** (for a game run through Steam, only the ones Steam has too), the **Prefix** and the **Install folder**, which starts as `~/Games/<title>` (change the start on Settings → Proton → Folders → **Installs**). For Inno Setup and NSIS installers Lattis gives the installer the folder itself and **Show the installer's windows** can be turned off to run them silently; most game installers ignore that, so leave it on for a GOG one. For any other installer, pick the folder in its wizard: the Copy button gives it as the installer sees it (`Z:\home\…`).

If the game is already in your library but isn't installed (you uninstalled it, or its folder is gone), click **Already in the library?** beside the title and pick it from the list. The installer then runs into that game instead of making a second one: it keeps its prefix (and with it the saves there), play time, tags and art, and Run with stays as it is. The Proton version and install folder start as the game's and can be changed. **New game instead** goes back to a new game.

The game appears in the list, dimmed, with **Installing** on its page while the installer runs. When it ends, **Finish installing** lists the programs it made, best first, with the shortcuts it created on top; the first is chosen, so click another to change it, then **Use this program**. **Browse…** picks any file, **Run the installer again** starts it again, and **Move the installer to the trash** (off) tidies up afterwards. **Cancel the install** stops the installer and asks whether to delete the install folder and the prefix, then removes the game, unless it was already in your library: that one stays, not installed, with its play time, tags and art. If the installer ended with nothing new in the prefix, the dialog says **Nothing was installed**. Quitting Lattis in between is fine: the game still says **Finish installing** next time.

The game's program, folder and, from a shortcut, its launch arguments are set when you pick; the prefix the installer ran in is the game's own.

How it works, in case an installer misbehaves:

- Lattis runs the installer with `umu-run`, which exits only when every process in the prefix has ended, so the installer is finished when the game says **Finish installing**.
- Inno Setup installers get the folder as `/DIR=`, one argument, so spaces in it are fine. NSIS installers get it as `/D=`, one argument per word, so Lattis collapses repeated spaces in the folder's name.
- GOG's Inno Setup installers stop when run silently, which is why the installer's windows are shown unless you turn them off.
- Installers make their shortcuts (`.lnk` files) in the prefix's Start Menu folders, and a GOG game also leaves a `Launch <title>.lnk` in its install folder. Lattis reads them to find the game's program, and nothing is added to your desktop's menus.
- An installer that ignores the folder still exits normally. If it put the game elsewhere, **Finish installing** finds it in the prefix anyway; if it made no new program anywhere, the dialog says **Nothing was installed**.

## Run with

**Run with** is a pair of buttons above the Proton version, in Add a game and on the Launch tab of Properties. Its **?** says what the choice means.

|  | Steam | umu-launcher |
|---|---|---|
| Needs | Steam installed | `umu-run` on your `PATH`; Steam needn't be installed or running |
| In Steam | A shortcut, kept in step with Lattis | Nothing |
| Runs | Through Steam, with its Proton versions | Proton in the same container Steam uses, started by Lattis |
| Play time | Steam's | Lattis's, as for [Linux games](linux-games.md) |

### Installing umu-launcher

umu-launcher is a separate program. Install its package from your distribution, or follow the instructions at github.com/Open-Wine-Components/umu-launcher, and check that `umu-run` runs in a terminal. Lattis doesn't bundle or download it. It also runs [programs in a game's prefix](#running-a-program-in-a-games-prefix) and [Windows mod managers](mod-managers.md#windows-managers). If it isn't there when you launch a umu-launcher game, the game doesn't start and the message says "umu-launcher isn't installed" and how to get it; Run with shows the same under the buttons while umu-launcher is chosen.

### The first run

The first launch of a umu-launcher game downloads what it runs on: the Proton umu keeps ("umu's Proton (latest)"), if you chose that one, and umu's runtime, the container Proton runs in. That is some 700 MB and can take minutes. Each Proton uses a runtime of its own, fetched the first time it's used. Until it's done the game shows as starting, and its page says "Starting: umu is downloading Proton and its runtime (first run only, can take minutes)…"; no play time is counted for it. Later launches take a few seconds. umu looks for a newer "umu's Proton (latest)" and runtime at each launch, and when you're offline it runs the ones it has.

With no internet and no runtime yet, the game doesn't start and the message says "<game> didn't start: umu has no internet". Connect and launch again.

### What you lose without Steam

A umu-launcher game doesn't run through Steam, so it has none of what Steam adds: the overlay, Steam Input and your controller layouts, Steam's recordings and screenshots, and friends seeing what you're playing. Steam's play time isn't counted either; Lattis counts it instead.

### Switching a game

Change **Run with** on the Launch tab and save. Either way the game keeps its prefix (and so its saves), art and play time, and nothing is deleted. A game in Steam is never switched by itself.

- **To umu-launcher:** the game's shortcut has to leave Steam, which only takes that while it's closed. Save asks "Run <game> with umu-launcher?": **Close Steam and switch**, or **Switch** when Steam is already closed. The time Steam counted is copied into Lattis's, which adds to it from then on.
- **Back to Steam:** the shortcut is added again, with the same ID, so the prefix, art and Steam's own play time are found again, and Steam counts from then on. The time Lattis counted in between is added to Steam's, and the last played is whichever is later.

### The default for new games

**Run with**, on Settings → Proton → New games, is the choice Add a game starts from: Steam unless you change it. It applies to games you add from now on; each game can still be changed on its Launch tab. Without Steam installed, new games use umu-launcher whatever it says.

## Playing

**Launch** starts the game, through Steam for a Steam game. Its play time and last played are Steam's, as for [Steam games](steam.md#launching-and-play-time). A umu-launcher game is run by Lattis, whose play time and last played they are, and **Stop** and **Force close** end it as for a [Linux game](linux-games.md). It counts as running until every program in its prefix has ended, so a launcher that starts the game keeps the session going while the game plays. [A program you ran in the prefix](#running-a-program-in-a-games-prefix) doesn't count: the game's session ends when the game closes. When it can't start, the message says why: umu-launcher missing, a prefix folder Lattis can't use, or no internet on the first run.

If the `.exe` is moved or deleted, the game shows "Game not found" with **Locate** in place of Launch: point it at the program's new place. Its saves, art and play time stay.

## Running a program in a game's prefix

A trainer, a patch, a DLC or redistributable installer, a mod's installer or a settings tool often has to run in the same prefix as the game. **Run a program in the prefix**, in the game's menu, asks for an `.exe`, `.msi` or `.bat` and runs it once, in the program's own folder, with the game's prefix, its Proton version and the variables in its launch options (not their wrappers or arguments). Nothing is added to your library or to Steam. The entry can also be a button on the game's page (**Run a program**, in Settings → Game page) and have a key (Settings → Keyboard).

It is there for Windows games in Lattis and for Steam games that run with Proton. A Windows game from Steam that has no Proton version of its own set in Steam, and has never run, has no prefix yet and nothing to tell it apart from a Linux game: it gets the entry after its first run.

It needs [umu-launcher](#installing-umu-launcher), also for games that Steam runs, and it needs the prefix to exist: run the game once first. A message shows while the program runs, with **Force close**, and another when it finishes; **Open log** there shows its output if it ended with an error code. If you dismiss the first message, **Force close** with the program's name stays in the game's menu until the program ends. As on [a first run](#the-first-run), umu-launcher may have to download Proton or its runtime before the program starts.

The program can run while the game does. The other way round it can't: a game launched while the program is still open starts only once you close the program, and its page says what it is waiting for. A game or its prefix can't be uninstalled or moved meanwhile. Lattis records no play time for the program, but for a game Steam runs, Steam goes on showing the game as running until the program is closed too.

## Properties

A Windows game's Properties have, on the Launch tab, its install location, the program (the pencil changes it), **Start in another folder** (Steam's "Start in"), and the Run card with [Run with](#run-with), the Proton version, [prefix folder](#prefix-folder), presets and launch options. "None (runs natively)" runs it without Proton.

For a Steam game, the title, program, start folder, launch options and Proton version are kept in step with the shortcut both ways: a change in Lattis waits for Steam to close, and a change in Steam's Properties comes back into Lattis. The prefix folder is set in Lattis only. A umu-launcher game has no shortcut, so there's nothing to wait for. It offers the Proton versions in Steam's folders (while Steam is installed and has run, since Proton Experimental hangs without Steam's client library), those in `compatibilitytools.d`, and "umu's Proton (latest)".

If you delete the shortcut in Steam, the game stays in Lattis as not installed; **Locate** puts it back.

## Prefix folder

A Windows game's Wine prefix is a folder holding the Windows system Proton runs it in. The game's saves and settings live there. Steam keeps it in `steamapps/compatdata/`, and you can choose another folder instead, to keep your prefixes where you like or to use one you already have, from [Lutris](#bringing-a-game-from-lutris), say.

The **Prefix** row is under the Proton version, in Add a game and in Properties, while a Proton version is chosen:

- The pencil picks a folder. An empty one, or one that doesn't exist yet, becomes a new prefix: Lattis makes the folder when you save, and Proton fills it at the first launch. A prefix that is there already is used as it is; picking its `pfx` or `drive_c` folder picks the prefix that holds it.
- Or click the box and type or paste the folder's full path, then press Enter or click elsewhere (Esc takes it back).
- The folder button, in Properties, opens the prefix.
- The arrow goes back to Steam's folder.

A umu-launcher game has no Steam folder, so with no folder chosen its first launch picks one and keeps it in the row, which then reads "umu's own folder": the prefix it already has in Steam's `compatdata` if it was in Steam, else a new folder in your [default prefixes folder](#a-folder-for-new-games), else `~/Games/umu/<game's name>`. Switching between Steam and umu-launcher keeps the folder, so the saves stay. umu may add entries of its own to a prefix (`gstreamer-1.0`, `shadercache`, and a `pfx` link to the prefix itself); backups and deleting know them. Lattis won't run a folder whose `pfx` link points elsewhere, since umu would replace the link.

The change takes effect when you save. When the game already has a prefix, Lattis asks [what to do with it](#changing-a-games-prefix). The prefix can't be changed while the game, a [mod manager](mod-managers.md) in its prefix or a [program run in it](#running-a-program-in-a-games-prefix) is running.

For a Steam game, Steam learns of the folder through its shortcut, so a change waits for Steam to close, like other changes; until then, **Old options** on the restart question starts the game with the folder Steam still has. Lattis does this with a `STEAM_COMPAT_DATA_PATH` entry in the shortcut's launch options. You don't see it in the launch options in Lattis, and if you change or remove it in Steam, Lattis puts it back.

### Presets for new games

A new Proton game starts with the presets ticked under **Launch presets** on Settings → Proton. That is a set of its own, next to Steam's, Epic's and Linux's, so MangoHud can be on for Steam games and off here. It starts as a copy of Steam's ticks, and the first time you tick or untick one on this page it becomes its own. Games already in the library keep their presets, and each game's Properties can change them. **Manage presets ›** opens the page where you add, edit and delete presets and see which games have each one (see [Presets](steam.md#presets)).

### A folder for new games

Choose the **Prefixes** folder on Settings → Proton → Folders (**Change**, or click the box and type or paste a folder's full path, then press Enter or click elsewhere; Esc takes it back; a folder that isn't there yet is made), and each Windows game you add with **+** and a Proton version gets a folder of its own in it, named after the game (with `-2` and so on when the name is taken). The Prefix row shows it while you add the game, where you can still pick another folder or go back to Steam's.

The default folder may hold other things, but it can't be a prefix itself. Changing it, or renaming a game, moves nothing: games already in the library, and shortcuts you bring in from Steam, keep their prefix until you [move it](#moving-existing-prefixes-there). If the default folder isn't there when you add a game (its drive isn't connected, say), the game is added with that path but can't launch until the folder is back.

### Moving existing prefixes there

While games keep their prefix outside the default folder, Settings → Proton → Folders says how many under **Prefixes**. **Move them here** lists every Windows game with a Proton version whose prefix is elsewhere, with where it is and its size. An uninstalled game is listed only if it left a prefix behind. Over the list a bar has a piece for each ticked game, with their number and size, how much goes to another drive and the room free there. Prefixes in Steam's folder, folders Lattis made and games with no prefix yet are ticked; a folder Lattis didn't make isn't, as another launcher such as Lutris may still use it. A game that can't be moved is dimmed and says why.

Each ticked prefix goes into its own folder, named after the game, one after another, [as a single move does](#changing-a-games-prefix); a game with no prefix yet only gets the folder as its setting. While the other drive lacks room, the bar says how much is needed and the button stays off. With Steam running it reads **Close Steam and move**, and Lattis starts Steam again afterwards; while a game runs in Steam, the dialog names it and the button stays off. No game or mod manager can be launched from Lattis until the move ends.

While it moves, the dialog lists every game: done, skipped with the reason, waiting, and the current one with its stage (copying, checking, moving to the trash) and the file being copied. A prefix that fails is skipped, and the others go on. **Cancel** takes back the copy under way and moves no more; the ones already moved stay moved. When everything moved, or you cancelled before anything did, the dialog closes and a message says so. When anything was skipped, left behind (an old folder the trash refused) or cancelled partway, the dialog says which. Each game that wasn't moved shows why in a few words; click it for the file or error and the prefix's path, with **Open prefix**. Old folders left behind each have a button that opens them in the file manager, and **Copy details** copies every error and full path. There's no Undo: move a game back in its Properties.

### Changing a game's prefix

When a game has a prefix and you pick another folder, or go back to Steam's, Save asks what to do with the old one:

- **Move it:** the saves and settings come along. On the same drive this takes no time. To another drive (or another Btrfs subvolume), Lattis copies the folder, checks that every file is there at its size, and only then switches the game to the copy and moves the old folder to the trash. If it can't go to the trash, it stays where it is and Lattis says so. If you cancel the copy, quit during it, or it fails, the old prefix and the setting stay as they were.
- **Use the new folder as it is:** the old prefix stays where it is, and the game sees only what the new folder holds.

Only the second is offered when the new folder already holds a prefix, or when other games use the old one too.

A move needs Steam closed. With Steam running, **Close Steam and move** closes it, moves the prefix and starts it again. Lattis won't close Steam while a game runs in it. Undo doesn't take a move back; move the prefix back the same way.

A move takes along every path Lattis keeps that points into the old folder: the program, install location and start folder of any game, ROMs, save locations, media folders and their favorites, and mod managers' programs. The Steam shortcuts follow once Steam is closed. If anything can't be saved, nothing moves. Launch options are your own text and aren't rewritten.

The old prefix can't be moved, and only **Use the new folder as it is** is offered, when:

- another game's files or prefix are inside it (a mod manager that follows this game doesn't count),
- a game's or mod manager's launch options name a folder in it. Take the path out of them first.

### Sharing a prefix

Several games can use one prefix, and with it the same saves and settings. When you pick a folder that other games use, Lattis names them and asks first, and the Prefix row says who it's shared with from then on. While a prefix is shared, Lattis won't move or delete it. Use one Proton version for all of them: with two, each game rewrites the prefix the other one left, and Lattis warns about it.

### Folders Lattis refuses

A prefix can't be:

- a folder with other things in it that isn't a prefix,
- a 32-bit prefix, or a folder inside another prefix,
- one of Steam's folders, or Lattis's data folder or a folder holding it,
- a folder owned by another user, or one Lattis can't read or write,
- on a drive a prefix can't work on: FAT, exFAT, any other without symbolic links or `:` in file names, or one whose new files aren't owned by you.

NTFS drives work only while they stay mounted as yours, and Lattis warns about them. With a Flatpak Steam, the folder also has to be one Steam is allowed to use; Lattis doesn't check that.

### A folder that isn't there

If a prefix folder and its parent folder are both missing, say because the drive isn't mounted, Lattis doesn't launch the game and says which folder it needs; a mod manager in that prefix is refused the same way. The same goes for a folder under a mount point listed in `/etc/fstab` that isn't mounted, even when the empty mount folder is there. If only the folder itself is missing, Lattis makes it before the launch, and Proton starts a new prefix in it. A drive mounted some other way (not in `/etc/fstab`) whose mount folder stays behind when it's unmounted needs the prefix at least one folder down in it, or a new, empty prefix would be made. Launching from Steam skips all of this, and Proton doesn't make a missing folder, so the game doesn't start.

### Flatpak Steam

Steam installed as a Flatpak only reaches the folders it was given. When it may not reach a prefix folder you chose, or the default prefixes folder, a warning under the row shows the command that grants access. Run it in a terminal, then restart Steam.

### Setting it by hand

The folder is the game file's `prefix_dir`, and the default folder is `prefix_folder` under `[steam]` in `settings.toml` (see [the data folder](data-folder.md)). Typed there, each must be a full path or start with `~/`, but the folder itself isn't checked. Don't point `prefix_dir` at a plain Wine prefix this way: Proton would start a new prefix beside the old one, and the game wouldn't see its saves.

A `STEAM_COMPAT_DATA_PATH` you put in the launch options yourself, in a game with no chosen folder, stays yours, also in a shortcut you bring in from Steam. Back up saves, automatic backups, restores and Open save folder follow it when it is a plain path: a full one, or one starting with `~/` (not in quotes), `$HOME` or `${HOME}`. With anything else, such as another variable, Lattis can't tell where it leads and says the prefix isn't covered. Uninstall never deletes that folder, and doesn't offer Steam's unused one. The Prefix row still shows Steam's folder; to manage the prefix there, remove the variable from the launch options and pick the folder in the row. Lattis won't save a chosen folder while it is there.

## Bringing a game from Lutris

A game you play in Lutris, or another launcher, can run from Lattis in the prefix it already has, so its saves come along. Lattis doesn't read the other launcher's library or settings, so you add each game yourself.

1. Close the game, and find its Wine prefix folder in its configuration in Lutris.
2. In Lattis, click **+** (then **Choose a file…**, if it lists your apps) and pick the game's `.exe`. For a game installed in its prefix, it's under `drive_c`.
3. Choose a Proton version, then pick the prefix folder with the pencil in the **Prefix** row.
4. A prefix that already has a `pfx` folder or link is used as it is. A plain Wine prefix, as Lutris' Wine games have, [asks first](#plain-wine-prefixes).
5. Add the environment variables and wrappers the game needs to the launch options, then Add.

If you want to keep playing it in Lutris too, take turns: use the same Proton version in both, and never run it in both at the same time. Lattis warns when a prefix was last used with another Proton version, as running it rewrites it. Lutris often keeps several games in one prefix; add each of them and let them [share it](#sharing-a-prefix). A 32-bit prefix can't be used.

### Plain Wine prefixes

A plain Wine prefix has to be prepared for Proton, which upgrades it at the first launch, and it may then stop working with the Wine that made it. Lattis asks:

- **Use a copy** (recommended): when you save or add the game, Lattis copies the prefix into the default prefixes folder, or, with none set, beside the original as `<name>-proton`. The original isn't touched.
- **Use it as it is:** Proton changes the folder, and Lattis adds a `pfx` link to it.

Your saves are kept either way: Proton looks for them in `drive_c/users/steamuser`, and where the prefix has no such folder, Lattis links that name to the prefix's own user folder.

With a copy, check where the game itself is. If it is installed inside the prefix, the program and install location still point into the original after you add it: change both in Properties, on the Launch tab, to the ones in the copy. Until you do, the game runs from the original's files, and **Delete the game's files** would delete those.

## Saves

Each game's saves live in its Wine prefix, in Steam's `steamapps/compatdata/` folder or the [folder you chose](#prefix-folder). [Automatic save backups](backups.md#automatic-save-backups), **Back up saves** and **Open save folder** look there, whether Steam, Proton from another launcher or plain Wine laid the prefix out. What a backup takes from a prefix, and what it leaves out, is on the [Backups](backups.md#back-up-saves) page.

## Uninstalling

**Uninstall**, in the game's Properties or its right-click menu, asks what to delete. Each is off at first, and shown only while there's something for it to delete or explain:

- **Game files** (its install folder, with its size). A prefix folder inside the install folder goes with it, saves included, even with the next box off; the dialog warns about it. The files stay when another game or mod manager uses that prefix, or when the launch options set a prefix of your own inside them or one Lattis can't follow.
- **Wine prefix**, which holds its saves and settings. A game installed inside it goes too, with its shortcut, and the dialog warns about it. Otherwise deleting only the prefix resets the game: it gets a fresh one the next time you launch it. A prefix another game uses stays, as does one your own launch options set, and a [folder you chose](#deleting-a-folder-you-chose) is checked first. A prefix that has to stay is left out of the box, with the reason under it.
- **Steam shortcut.** Deleting the files removes it too. A umu-launcher game has none.

Tick **Also remove it from Lattis** to remove the game from the list too; the button then says **Uninstall and remove**. Otherwise it stays as not installed.

Deleted files go to the trash. If one of the folders has no trash (a Steam library on another drive, say), Lattis says so before it moves any of them, and you can delete them all for good or cancel. Lattis refuses to delete folders that hold anything else: your home folder, a Steam library, another game's files or prefix, an emulator.

Hiding a Windows game only hides it in Lattis; its shortcut stays in Steam.

### Deleting a folder you chose

A prefix folder you chose may hold more than the prefix, and another launcher may use it, so Lattis deletes it only when all of this is true:

- Its drive is connected and the folder can be read.
- It is a prefix with `pfx/drive_c` in it.
- Nothing else uses it: no other game, and no mod manager.
- Its top holds only what Proton puts there (and, in a prefix whose `pfx` links to the folder itself, what Wine does). Anything else you or a program put there keeps the whole folder.
- No other game's files or mod manager's program are inside it, and it isn't inside another game's prefix.
- It isn't a link, your home folder, a Steam library or another folder Lattis never deletes.

The dialog shows the full path, and says when Lattis didn't make the folder. The folder is checked again right before it's deleted.

A game you keep gets a new, empty prefix in the same place the next time Lattis launches it; launched from Steam, it doesn't start while the folder is missing. If you take the game out of Lattis but keep its shortcut in Steam, Lattis takes the folder out of the shortcut's launch options once Steam is closed, so it uses Steam's own folder again. Until then it waits on Settings → Steam, where you can undo it.
