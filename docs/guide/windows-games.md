# Windows games

Windows games run through Proton, the way Steam runs them: Lattis adds each one to Steam as a non-Steam game (a shortcut), keeps that shortcut up to date, and launches the game through Steam. You need Steam installed for this. These games show on the **Proton** platform.

## Adding a game

Click **+** and pick the game's `.exe`. The dialog fills in:

- **The install folder:** the program's folder, skipping generic ones like `Binaries/Win64`, so `Hollow Knight Silksong/Binaries/Win64/Silksong.exe` gets `Hollow Knight Silksong`.
- **The title**, from that folder's name.
- **The Proton version:** the one set as **Proton version for new games** on Settings → Steam, else the one Steam uses for other games.
- **The presets** you've set as defaults, and the launch options.

Change any of them, then Add. The shortcut goes into Steam right away if Steam is closed, or as soon as it closes (see [Changes wait for Steam to close](steam.md#changes-wait-for-steam-to-close)).

### Shortcuts you already have in Steam

**Add existing shortcuts**, on Settings → Steam (or the setup guide's Steam step), lists the non-Steam games in Steam that aren't in Lattis yet. Those Steam runs with Proton are checked; uncheck anything that isn't a game. They come in as they are: their saves, art and play time stay with them, and nothing changes in Steam.

Picking an `.exe` with + that's already a shortcut in Steam is refused, so Steam doesn't get it twice; use Add existing shortcuts instead.

## Playing

**Launch** starts the game through Steam. Play time and last played are Steam's, as for [Steam games](steam.md#launching-and-play-time).

If the `.exe` is moved or deleted, the game shows "Game not found" with **Locate** in place of Launch: point it at the program's new place. Its saves, art and play time stay.

## Properties

A Windows game's Properties have, on the Launch tab, its install location, the program (the pencil changes it), **Start in another folder** (Steam's "Start in"), and the Run card with the Proton version, [prefix](#prefix-folder), presets and launch options. "None (runs natively)" runs it without Proton.

The title, program, start folder, launch options and Proton version are kept in step with the shortcut both ways: a change in Lattis waits for Steam to close, and a change in Steam's Properties comes back into Lattis.

If you delete the shortcut in Steam, the game stays in Lattis as not installed; **Locate** puts it back.

## Prefix folder

A Windows game's Wine prefix is the folder with the Windows system Proton runs it in. Its saves and settings live there. It is in Steam's `steamapps/compatdata/` unless you choose another folder, in the **Prefix** row under the Proton version, in Add a game and in Properties.

- The pencil picks a folder. An empty one, or one that doesn't exist yet, becomes a new prefix: Lattis makes the folder when you save, and Proton fills it at the first launch. A prefix that is there already, such as one from Heroic or Lutris, is used as it is. Picking its `pfx` or `drive_c` folder picks the prefix that holds it.
- The folder button opens the prefix. The arrow goes back to Steam's folder.
- The change takes effect when you save. With Steam running, it waits for Steam to close, like other changes.

**For new games**, choose a **Default prefixes folder** on Settings → Steam. Each Windows game you add with **+** then gets a folder of its own there, named after the game; the row shows it while you add the game, and you can pick another. Games already in the library, and shortcuts you bring in from Steam, keep their prefix. If the folder's drive isn't connected when you add a game, the game is added but can't launch until it is.

### Moving a prefix

When a game already has a prefix and you pick another folder, Save asks what to do with the old one:

- **Move it:** the saves and settings come along. On the same drive this takes no time. To another drive, Lattis copies the folder, checks the copy, and only then moves the old folder to the trash. If it can't go to the trash, it stays where it is and Lattis says so. A copy you cancel, or one that fails, leaves the old prefix and the setting as they were.
- **Use the new folder as it is:** the old prefix stays where it is, and the game sees only what the new folder holds.

If the new folder already holds a prefix, or other games use the old one too, only the second is offered. Going back to Steam's folder asks the same. Mod managers that use the game's prefix follow it.

A move needs Steam closed. With Steam running, **Close Steam and move** closes it, moves the prefix and starts it again. Lattis won't close Steam while a game runs in it. The prefix can't be changed while the game, or a mod manager in its prefix, is running.

### Prefixes from other launchers

A plain Wine prefix (Lutris' Wine games) has to be prepared for Proton, which may then stop it from working with the Wine that made it. Lattis asks:

- **Use a copy** (recommended): the copy goes into the default prefixes folder, or beside the original, and the original isn't touched.
- **Use it as it is:** Proton changes the folder, and Lattis adds a `pfx` link to it.

Either way your saves are kept. Another launcher can use the same prefix by turns, with the same Proton version, never at the same time. Lattis warns when a prefix was last used with another Proton version.

### Sharing a prefix

Several games can use one prefix, and with it the same saves and settings. When you pick a folder that other games use, Lattis names them and asks first, and the Prefix row says who it's shared with from then on. While a prefix is shared, Lattis won't move or delete it. Use one Proton version for all of them: with two, each game rewrites the prefix the other one left, and Lattis warns about it.

### Folders Lattis refuses

A prefix can't be a folder with other things in it, a 32-bit prefix, a folder inside another prefix, one of Steam's folders, Lattis's data folder, a folder owned by another user, or one on a FAT or exFAT drive. NTFS drives work only while they stay mounted as yours, and Lattis warns about them. Remove any `STEAM_COMPAT_DATA_PATH` of your own from the game's launch options first.

The folder is also a game file's `prefix_dir`, and the default folder `prefix_folder` under `[steam]` in `settings.toml` (see [the data folder](data-folder.md)). A `prefix_dir` you type there by hand isn't checked.

### A folder that isn't there

If the folder's parent is missing, say because its drive isn't mounted, Lattis doesn't launch the game and says which folder it needs. A missing folder in a parent that's there is made before the launch, and Proton starts a new prefix in it. Launching from Steam itself skips this check.

## Saves

Each game's saves live in its Wine prefix, in Steam's `steamapps/compatdata/` folder or the [folder you chose](#prefix-folder). **Back up saves** includes them (see [Backups](backups.md)).

## Uninstalling

**Uninstall**, in the game's Properties or its right-click menu, asks what to delete. Each is off at first, and shown only while it's there:

- **Delete the game's files** (its install folder, with its size).
- **Delete its Wine prefix**, which holds its saves and settings. Deleting only the prefix resets the game: a fresh one is made the next time it starts. For a [folder you chose](#deleting-a-folder-you-chose), Lattis checks it first.
- **Remove its shortcut from Steam.** Deleting the files removes it too.

Then choose what happens in Lattis: **Keep it** (as not installed), **Keep it, hidden**, or **Remove it from the library**. The button says what will happen.

Deleted files go to the trash. If one of the folders has no trash (a Steam library on another drive, say), Lattis says so before it moves any of them, and you can delete them all for good or cancel. Lattis refuses to delete folders that hold anything else: your home folder, a Steam library, another game's files, an emulator.

Hiding a Windows game only hides it in Lattis; its shortcut stays in Steam.

### Deleting a folder you chose

A prefix folder you chose may hold more than the prefix, so Lattis deletes it only when all of this is true. Otherwise the box is dimmed and says why the folder stays:

- It is a prefix, with `pfx/drive_c` in it.
- Nothing else uses it: no other game, and no mod manager.
- Its top holds only what Proton puts there (and, in a prefix whose `pfx` links to the folder itself, what Wine does). Anything else you or a program put there keeps the whole folder.
- No other game's files are inside it, and it isn't inside another game's prefix.
- It isn't your home folder, a Steam library or another folder Lattis never deletes.

The dialog shows the full path, and says when Lattis didn't make the folder, as another launcher may use it. The folder is checked again right before it's deleted. A game installed inside its prefix goes with it. A game you keep gets a new, empty prefix in the same place the next time Lattis starts it. If you take the game out of Lattis but keep its shortcut in Steam, the shortcut still points at the folder that's gone.
