# Mod managers

A mod manager (Mod Organizer 2, Vortex, Fluffy Mod Manager, a native tool) can be added to Lattis and linked to the games it mods. You open it from the game's page, and it never counts as a game: no play time, no history, no place in the game list.

Lattis only points at a manager that is already on your disk. It doesn't download or install one. A manager's installer, such as Vortex's, that has to run in a game's prefix can be started with [Run a program in the prefix](windows-games.md#running-a-program-in-a-games-prefix).

## The page

Settings → **Mod managers** lists them. With none yet it says what a mod manager is here and shows the three steps (add it, link games, open it from the game); **Add mod manager** at the top is the way in.

Each row has the manager's icon, its name, its version and a pill when something needs your eye: **Running**, **Waiting for Steam to close**, **Install umu-launcher**, **Not in Steam** (with **Locate**, which adds its shortcut back). Under the name: what runs it (Native, or "Proton · <build> · umu-launcher"), then the games it mods, the first two and "and 3 more" for the rest, a game that's gone marked "(missing)".

The version and **Update 1.37.0** show for a manager that is an AppImage or a single `.exe` file with a release source (see [Updates](#adding-a-manager)); **Update** on the row downloads it (not while the manager runs). **Open** is the row's button, **Force close** while it runs. The **⋯** menu has **Edit…**, **Check for updates**, **Skip this version** (or **Unskip this version**), **Show in folder** for a program on disk, and **Remove…**.

## Adding a manager

Settings → **Mod managers**, then **+**. The dialog is four cards, **Program**, **Games it mods**, **Launch** and **Updates**:

- **Name** and **Program.** A `.exe` makes a Windows manager, [run through Proton](#windows-managers) (or, sharing an Epic game's prefix, [the way Heroic runs the game](#epic-games)); anything else (a program, a script, an AppImage, or a Flatpak app id such as `org.example.App`) is a native one that Lattis runs itself.
- **From Steam** (next to Browse). Fills Name and Program from a Windows non-Steam game Steam already has and Lattis doesn't. It keeps its Proton version, launch options and its own prefix, so those fields hide.
- **Games it mods.** The Steam, Epic, Windows and Linux games it serves (while you search or use **Selected**, the card's heading counts the games shown and how many you ticked, and **Select all** counts them otherwise; with more than five a search appears, with **Selected** to show only the ticked ones, and **Select all** ticks every game shown, so searching first ticks just the matches; Shift-click ticks a range, and Up, Down, Space and Ctrl+A work from the keyboard). A manager can serve several games, and a game can have several managers. Emulator games can't be linked.
- **Launch** holds the rest of the settings: **Prefix** (a Windows manager linked to exactly one Steam, Epic or Windows game): **The game's prefix** or **Its own prefix**. Mod Organizer 2 and Vortex need the game's registry, `Documents/My Games` and `AppData`, so the game's prefix is the default. A manager linked to several games or none has its own. An Epic game lends the prefix Heroic made for it (see [Epic games](#epic-games)). Its own prefix is the one Steam made for it if there is one, else a folder named after it in your [default prefix folder](windows-games.md#prefix-folder) (or `~/Games/umu`) with umu-launcher, or Steam's folder without it.
- **Proton version** (own prefix only; the list is umu-launcher's when it is installed, Steam's otherwise). With the game's prefix, the manager uses the game's version and the field is hidden: another version would upgrade or downgrade the game's prefix.
- **Launch options** and **Start in** (the program's folder unless you change it).
- **Updates** (only when the program is an AppImage or a `.exe` file that is there; a `.exe` has no update information inside, so type its **Source** and **Release file name**, and the release must offer the `.exe` itself or in an archive). The same card as an [AppImage game's](linux-games.md#updates): **Source**, **Release file name**, **Allow pre-releases** and **Check now**, and the update information inside the AppImage is used until you type your own. When you add a manager, **Check now** shows whether a release matches; **Update** appears once the manager is saved. A manager with an update joins the games' and emulators' in the daily check, the app menu and the **Updates** window ("Update 2 mod managers"). It can't be updated while it runs, and the old file goes to the trash.

## Windows managers

With [umu-launcher](windows-games.md#installing-umu-launcher) installed, Lattis runs a Windows manager itself, with Proton: no Steam shortcut, no waiting for Steam to close, and Steam needn't be installed. In a game's prefix it uses the game's Proton version and the variables in the game's launch options, and it can be opened while the game runs. The first run may download Proton, which takes minutes.

Without umu-launcher, Steam runs it: the manager is added to Steam as a non-Steam game, kept in step like a [Windows game](windows-games.md)'s, so it waits for Steam to close (see [Changes wait for Steam to close](steam.md#changes-wait-for-steam-to-close)). It stays visible in Steam's library: Steam no longer honors the hidden flag for shortcuts. One limit: a manager in the prefix of a game that runs with umu-launcher, on a Proton version Steam doesn't have, can't go through Steam, and opening it says to install umu-launcher. With neither installed, its row says **Install umu-launcher**.

Which one is used depends only on what is installed. Settings → Mod managers shows it, as "Proton · <build> · umu-launcher" or "Proton · <build> · Steam".

**Shortcuts from before.** If managers already have shortcuts in Steam and umu-launcher is installed, Lattis asks whether to remove them, the next time you are on Settings → Mod managers. Removing needs Steam closed, and the prefixes are kept. **Keep it** (or **Keep them**) leaves the shortcuts as they are; **Remove from Steam**, in a note above the list on that page, asks again later.

**Don't remove a manager's shortcut by hand in Steam.** Steam deletes the shortcut's prefix with it, and with it everything the manager keeps there. Let Lattis remove it instead.

If you already added the manager to Steam yourself, use **From Steam** in the dialog, or **Add existing shortcuts** on Settings → Steam and **Add as mod manager** on its row. It keeps its own prefix.

## Mod Organizer 2 and Steam games

A manager that starts a Steam game has to share that game's prefix. Some games have Steam's copy protection and only start in the prefix Steam set up for them: from any other, they stop with "Application load error 5:0000065434". Morrowind is one. Link the manager to that game alone and choose **The game's prefix** (a manager linked to several games gets a prefix of its own).

When Mod Organizer 2's setup asks where the game is, its folder window can't browse into hidden folders such as `~/.local`, where Steam keeps its games. Type the folder in instead, as Windows sees it, with your user name and the game's folder in place of the two names in angle brackets:

```
Z:\home\<name>\.local\share\Steam\steamapps\common\<game>
```

A game in a Steam library elsewhere, on another drive say, is under `Z:` followed by that library's path.

## Icons

On Settings → Mod managers each row shows the manager's own icon. A Windows manager's comes from its `.exe`; a native one's from the `.desktop` entry that launches it (an installed app, a Flatpak, or an AppImage you've integrated into your menu). Without one, the row keeps the puzzle-piece icon. Lattis looks again when the program changes, and once an hour for one it couldn't find.

Adding an AppImage manager that no menu entry launches yet makes one for it in your applications menu (`lattis-mod-manager-<id>.desktop`, with the AppImage's own icon), so it shows up in your launcher and gets its icon here. An entry that already exists is left alone; removing the manager removes only the entry Lattis made. An AppImage without a `.desktop` file inside gets none.

## Opening a manager

- The game's page can show a **mod manager button** (icon only; add it under Settings → Game page). It shows only when the game has a linked manager. With one, a click opens it; with several, a menu of them. A dot shows while one runs.
- The game's right-click and ⋯ menus have **Open <name>** per manager and **Add a mod manager**.
- The **Open mod manager** shortcut has no key at first (Settings → Keyboard).
- On Settings → Mod managers, each row has **Open**.

If the manager uses a game's prefix and the game has never been run, Lattis says "Run <game> once first, so Proton creates its prefix" (for an Epic game, "so Heroic creates its prefix") and offers **Launch**. It never lets the manager create a fresh prefix in the game's place. If the game's prefix is in a folder you chose and that folder [isn't there](windows-games.md#a-folder-that-isnt-there) (its drive isn't mounted), Lattis says so instead of opening the manager.

The game's Launch still works while a manager runs, since a manager often starts the game itself. With umu-launcher, a game you launch while a manager is open in its prefix starts only once the manager closes, and its page says so. Lattis never counts the manager's time as play; for a game Steam runs, though, Steam goes on showing it as running until a manager in its prefix is closed too. A game can't be uninstalled while one of its managers is running (Epic games included), and the prefix of a game can't be changed while a manager in it runs.

## When the game's prefix changes

A manager in a game's prefix follows it: choose another prefix folder for the game, or move the prefix, and the manager runs there too (a Steam shortcut is pointed there once Steam is closed). A move also rewrites the manager's program and start folder when they were inside the old folder. A manager whose launch options name a folder in it keeps the prefix from being moved.

## Epic games

Epic games (see [Epic games through Heroic](heroic.md)) can have mod managers like Steam, Windows and Linux games. A native manager, or a Windows one with its own prefix, needs nothing more than the link. Sharing the game's prefix works differently from the Steam route, because the game's Wine or Proton build is often one of Heroic's own, and Steam running the manager with another build would upgrade or downgrade the game's prefix.

So Lattis runs the manager itself, the way Heroic runs the game:

- **No Steam shortcut.** A manager sharing an Epic game's prefix isn't added to Steam and doesn't wait for it. Switched to its own prefix, it runs as other [Windows managers](#windows-managers) do.
- **The game's Wine build,** read from Heroic each time you open the manager, so it always matches the game's, even after you change it in Heroic. Settings → Mod managers shows it as "Proton · <build> (from Heroic)".
- **The game's environment variables and Esync/Fsync** from its Heroic settings carry over, since the manager and the game must agree on them when they share a Wine server. Heroic's wrappers (MangoHud, GameMode) and launch arguments don't; the manager's own launch options apply on top.
- **Heroic needn't be closed,** and Lattis writes nothing to Heroic's files. Running, the dot on the game's button and Stop work as for a native manager.
- **The prefix is the one Heroic made.** Games with no prefix of their own use Heroic's shared default prefix; the dialog says "This prefix is shared by the games in Heroic that have no prefix of their own." The game must have been run once in Heroic.
- **Not available:** a Linux build from Epic has no prefix to lend, and with Heroic's Flatpak a manager gets a prefix of its own (the dialog says so), since its Wine builds are made to run inside its sandbox.

Starting an Epic game from inside Mod Organizer 2 bypasses Legendary, so a game that needs the Epic login may refuse to start; open it from Lattis or Heroic instead. GOG and Amazon games, running a manager inside Heroic's Flatpak sandbox, and installers (Vortex's) in an Epic game's prefix aren't covered.

## Links and missing games

Link games from the manager's dialog, or from the game's **Properties → Saves & mods → Mod managers** (**Link** picks an existing manager, **Add** opens the dialog with the game already ticked, × unlinks; Save writes it).

If you remove a game from the library, it drops out of every manager. A game that is only hidden, uninstalled or not installed stays linked and the manager's row marks it missing. A manager with no games stays listed.

Without umu-launcher, if you delete a Windows manager's shortcut in Steam, its row says **Not in Steam**; **Locate** adds it back. A prefix of its own that Steam kept for it is [gone by then](#windows-managers).

## Removing a manager

**Remove** takes the manager out of Lattis; the games it mods keep their files and prefixes. When there is something more to delete, an **Also** card lists it, one row each (with its size, and its path under it), showing each option only while the thing exists:

- **The Steam shortcut** (on by default).
- **Its own prefix** (off; never offered for a game's prefix).
- **Its folder** (off; to the trash, and refused for folders like your home).

Ticking the folder or the prefix shows a green note: what is deleted goes to the trash, so you can restore it. A manager that is running can't be removed: a note at the top says to close it first.

Removing a manager never touches a game's prefix. Uninstalling the game is different: while a manager uses the prefix folder you chose for the game, Lattis [won't delete that folder](windows-games.md#deleting-a-folder-you-chose). A prefix in Steam's folder can be deleted with the game's Uninstall as usual, along with anything the manager keeps in it.

## Playing and backups

Steam still counts time on a Windows manager it runs, but Lattis records nothing for any manager.

The library [backup](backups.md) includes your managers. Programs and prefixes aren't in it, and without umu-launcher a Windows manager's shortcut is added back to Steam after an Import.

## Editing by hand

Each manager is a file in `library/mod-managers/` in your [data folder](data-folder.md), with the keys `name`, `exe`, `start_dir`, `launch_options`, `games`, `prefix`, `prefix_dir` (its own prefix folder with umu-launcher), `proton` and `shortcut` (a manager sharing an Epic game's prefix has no `shortcut`). An AppImage or `.exe` manager can also have `update_source`, `update_asset` and `update_prereleases`, as in an [AppImage game's file](linux-games.md#updates).
