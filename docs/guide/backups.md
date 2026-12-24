# Backups

Lattis makes three kinds of backup by hand, each a single `.tar.zst` file: one of your **library**, one of your **saves**, and one of your **save backups**. One **Import** restores any of them. The first two are on Settings → Library (each row there says when it was last made and how big it was) and in the app menu; the third is a button on the Save backups card (its **Import a backup…** button opens the same Import) of the [Library overview](playing.md#library-overview). Lattis can also make the first two by itself on a schedule while it is open (see [Scheduled backups](#scheduled-backups)), and back up a game's saves when the game closes (see [Automatic save backups](#automatic-save-backups)).

## Back up library

Your whole [data folder](data-folder.md): your games and everything you've set on them (tags, favorites, play time, launch options), their art, your themes, your settings, your platforms and emulators, and your API keys, a Steam Web API key included (uncheck "API keys" to leave them out). Your Steam sign-in is never in a backup: on a new machine, sign in again in Settings → Steam.

Your mod managers come along too. A Windows mod manager's Steam shortcut isn't in the backup: after an Import, Lattis adds it back to Steam the next time it syncs, as soon as Steam is closed. The manager's own Wine prefix and its program files aren't backed up.

ROMs are never included, even ones you keep inside the data folder.

A Windows game's [prefix folder](windows-games.md#prefix-folder), if you chose one, comes along as a path, as does the default prefixes folder in your settings. What is in those folders isn't part of this backup.

## Back up saves

Your games' saves, which live outside the data folder:

- **Every configured emulator's saves**, from wherever that emulator keeps them (save states included), and saves kept next to the ROM, as mGBA and melonDS do.
- **Keys and firmware** for the emulators that need them.
- **Games' saves**: for each Linux, Steam, Epic and Proton game that the [saves list](#automatic-save-backups) knows (or that you gave a save location in Properties), just that game's saves, wherever it keeps them. This is the same search automatic save backups use, whether or not automatic backup is on for the game.
- **Windows games' saves the saves list doesn't know**: for a Windows game you added to Lattis, its Wine prefix without the files Proton itself put there, about 8 MB a game (the [whole-prefix copy](#windows-games-prefixes)).

Each emulator and each game has its own checkbox: uncheck a row to leave it out. The checkbox on a section's heading checks or unchecks all its rows, and shows a dash when only some are checked. What you uncheck is remembered for the next backup; emulators and games added later start checked.

Each game row shows its size and where its saves were found. A game whose saves come to more than the automatic backups' size limit (1 GB unless you changed it) is listed as "Too big, skipped" and left out, so a wrong match never fills your disk.

The games are found with the saves list, which is only downloaded once you turn on automatic backup for something. Until then the dialog says "Update the saves list to include Linux and Steam games" with a button that downloads it; nothing is downloaded without that click. Without the list, a game with a save location of its own is still found, an Epic game whose save folder Epic gives is too, and Windows games you added to Lattis still get the [whole-prefix copy](#windows-games-prefixes).

An emulator that isn't installed, or one Lattis doesn't know where it keeps saves, is skipped and named in the dialog.

Every backup file (library, saves and the automatic save backups) is created readable by you alone (mode `0600`), because a library backup can hold your API keys. Change the file's permissions afterwards if you want to share it.

Each dialog shows how big the backup will be, what the other backup covers, and what neither does.

### Windows games' prefixes

A Windows game's saves are looked for in its Wine prefix, wherever that is: Steam's folder or the [one you chose](windows-games.md#prefix-folder), as Steam's Proton, another launcher's Proton or plain Wine laid it out. A `STEAM_COMPAT_DATA_PATH` of your own in the launch options is [followed](windows-games.md#setting-it-by-hand) when it is a plain path. A folder you chose that the game hasn't been launched in yet is listed as not covered until it has.

The whole-prefix copy, made when no saves are known for a game, leaves out some things that may be yours, and the game's row says which:

- a game installed inside the prefix,
- what is behind a link that leads out of the prefix (a prefix made by plain Wine links Documents, Desktop and other folders to your own),
- a `drive_c` left beside the `pfx` folder that Proton uses.

Add a save location in Properties for saves kept in any of those. A plain Wine prefix that Proton has never run can't be copied this way and is listed as not covered, though saves the list knows are still found in it.

## Save backups export

The [automatic save backups](#automatic-save-backups) pile up in their own folder, one archive per game per backup. **Export all backups…**, the button at the top of the Save backups card on the Library overview, packs them into one file you can keep on another drive or carry across a reinstall.

It is not the same as **Back up saves**. That one holds each game's saves as they are now, found again from the games' folders. This one holds the automatic backups themselves: every version of every game's, including the games you have since removed from your library, which Back up saves can't know about. It changes nothing in the backup folder.

The dialog asks what to include: **Every backup**, or **The newest of each game** (the backups you named always come along, since you chose to keep them), and whether to include the games that aren't in your library. It shows how big each choice is, and where to save the file, with the drive's free room; **Export** is off, with the reason, when the file wouldn't fit. The export runs in the background and a toast follows it, with **Show** to open the folder when it's done. The file is written under a temporary name and renamed at the end, so a cancelled or failed export leaves nothing half-written.

Import recognises the file and offers one part, **Save backups**, with how many backups it holds and how many are already in your backup folder. It only adds: a backup that is there already is skipped, nothing is replaced or removed, and a backup's name comes back with it. Games that aren't in your library are brought back too, and stay in the card's **Not in your library** list.

## What isn't backed up

- ROMs.
- Steam itself. Steam Cloud keeps many Steam games' saves; the saves backup takes only what is on your disk.
- Steam games' own Proton prefixes, whole.
- Saves of games the saves list doesn't know, unless you gave them a save location (a Windows game you added to Lattis still gets the whole-prefix copy).
- Registry saves of Windows games, cloud saves (Steam Cloud, GOG, Epic; an Epic game's own save folder on disk is backed up, but Epic's cloud copy isn't), and an emulator's keys and firmware in automatic backups (use Back up saves for those).

A backup can't be made while a game you launched from Lattis is running, since it may be writing its saves.

## Scheduled backups

In Settings → Library → Backup, the box beside **Library** and **Saves** lets Lattis make the library and saves backups by itself while it is open. Each has its own interval (Off, every day, 3 days, week, 2 weeks, month, or **Custom…** for any number of days from 1 to 365), so a small library backup can run often and a big saves backup rarely. Below them, **Folder** (greyed out until one is on; default `~/.local/share/lattis-backups`; it can't be inside your data folder or the automatic save backups' folder) and **Keep** (how many backups of each kind, default 5) set where they go and how many stay. Hover the ? beside Library or Saves for what each holds. The Library and Saves rows say when the next one is ("3 days ago · 412 MB · next in 4 days"), or why the last one failed.

Scheduled backups only run while Lattis is open: it has no tray and doesn't run when closed, so with "Start at login" on it is open nearly always. Lattis checks two minutes after it starts, then every hour and whenever a game closes. A backup that came due while Lattis was closed is made once at the next check, not once per missed day. A backup you make by hand counts too, so a weekly schedule won't make a second one the day after yours. While one is being made a toast shows its progress, and when it is done the notification center's Recent list gets an entry (a failure is under Needs you instead).

A due backup waits while a game launched from Lattis runs, while another backup or an Import is running, while the setup guide is open, and while its folder doesn't exist (an unplugged drive; Lattis only creates the default folder). If both are due, the library goes first and the saves follow. It runs at low priority, so a game you start meanwhile isn't slowed; quitting Lattis stops it, and it runs again at the next start.

Each file is named as by hand, and a second one of the same kind on the same day replaces the first. Past **Keep**, Lattis moves its oldest scheduled files to the trash; it never touches a file it didn't make, such as one you put in the folder or backed up by hand into it. A big saves backup can fill the trash, so empty it now and then.

Success is silent: only the status line changes. A failure (no room on the drive, a write error) appears in the notification bell under **Needs you** with **Try again** and **Open settings**, and goes away after the next success. A folder that has been missing for 3 days gets one item too.

## Automatic save backups

Games keep their saves in their own places, so Lattis finds them from the [Ludusavi manifest](https://github.com/mtkennerly/ludusavi-manifest), a list of where thousands of games keep their saves (its data comes from PCGamingWiki). With a game's backup on, closing the game makes a backup of its saves: a small `.tar.zst` in a folder you pick, the last few kept.

It covers Steam, Epic, Proton, Linux and emulated games. It's off until you turn it on, and nothing is downloaded before that.

**Emulated games** work differently: an emulator keeps every game's saves together, so closing a game backs up all of that emulator's save folders (and the saves it keeps next to ROMs), not keys or firmware. There is one backup per emulator, shared by all its games, in `emulator-<name>` inside the backup folder; it's skipped when nothing changed since the last one, so playing several games in a row makes few. If you add save locations to an emulated game (inside your home folder), they replace the emulator's folders: closing that game backs up only those, in a backup of its own named after the game. The saves list isn't needed. Turn it on with the **Back up saves** switch of an emulated platform, or per game as below; the game's Properties → Saves shows the emulator's backups and restores them.

**Turning it on**

- **For a platform:** the **Back up saves** switch on its row in Settings → Platforms (every platform with an emulator has it, and Steam, Epic, Proton and Linux).
- **For one game:** Properties → Saves tab → **Options** card → **Backup when the game closes**: Platform default, On or Off. On or Off wins over the platform.
- **A game with no saves:** switch on **This game has no saves** in the same card. The menu under it folds away, and the Saves card says there are no saves to back up. Backups skip the game, Back up now in the overview leaves it out, and the overview doesn't count it as never backed up.

The first time you turn it on, Lattis downloads the manifest. Settings → Library → **Game saves** has a **Save locations list** row that shows its state ("Not downloaded yet", "Downloading…", "Updated 2 days ago") and **Update now**, which is off while it downloads; while backup is on, Lattis checks for a newer list about once a day. Quitting doesn't wait for the download: it stops, the list you had stays, and Lattis fetches it another time. The section also holds the **Backup folder** (default `~/.local/share/lattis-saves/`, outside the data folder so a library backup stays small; type a path or use the folder button, and **Reset** puts the default back; point it at a synced folder to share saves between computers, since each game has its own folder in it; a save folder that is itself a link, moved to another drive, is backed up with what it points to) and **Backups kept per game** (default 5; older ones go to the trash).

**What is backed up.** Lattis matches a game to the list by its Steam ID, or else by its title. Linux games' save paths are expanded from your home and the game's folder; a [Flatpak game](linux-games.md#flatpak-games)'s are looked for in its own folder, `~/.var/app/<app id>`, and in your home. Steam and Proton games' Windows save paths are looked for inside the game's Proton prefix. What isn't on disk is skipped. The save locations you add in Properties are backed up too. A Windows game you added to Lattis with no match gets the [whole-prefix copy](#windows-games-prefixes) instead, and Properties → Saves says what that copy leaves out. Nothing is written for any other game with no match and no save location.

**Epic games** (run through [Heroic](heroic.md#automatic-save-backups)) are found from Epic's own save folder when Heroic knows it for the game, which is exact; the saves list is used only for a game Epic gives no folder for, by its title. The folder is looked for in the game's Wine prefix, as Heroic set it for that game. Properties → Saves then says "Epic's save folder" where other games show the matched game, and Change match is hidden, as the list isn't used. An Epic game with neither gets nothing, not its whole prefix, since a Heroic prefix can be shared by many games. Restoring one of these backups while Heroic's cloud sync is on for the game shows a warning: Heroic may download Epic's copy over the restored saves, so turn sync off in Heroic first.

A game played for less than the minimum session length makes no backup, and neither does one whose saves haven't changed since the last. A game whose saves come to over 1 GB is skipped, with a notice naming it. A failure shows a notice and never stops the next launch.

**In a game's Properties,** the **Saves** tab (Saves & mods with mod managers) opens with a one-line summary ("3 backups, 914.5 kB in all") over its cards. **Backups** comes first: **Back up now** makes one at once, and the ⋯ menu beside it opens the backups folder (a message says so when there is none yet, as before the first backup, or when it can't be opened) and has **Delete N older backups** (every backup but the newest and the named ones) and **Delete all N backups** (named ones too), each with one **Undo** in the message that follows. Under the title it says how many are kept; while the dialog has unsaved changes the card also says that backing up, renaming, deleting and restoring happen at once, and Cancel doesn't undo them. An emulator game with no save folder of its own shows a line saying the backups cover all of the emulator's saves and are shared by every game it runs; one with a save folder you added shows no such line, and its backups, and its Save locations, are that folder alone. In the list: the newest backup has a green **Latest** tag; a backup shows its date, or its name once it has one; the ⋯ on a row names one (**Rename…**; a named backup, tagged **Kept**, is never deleted to make room, and doesn't count toward the number kept), shows it in its folder, or moves it to the trash (the message that follows has **Undo**), and **Restore** asks first, then puts it back. Past three, the rest are behind **Show N older backups**. **Save locations** comes second: every folder or file a backup takes, each tagged by where it came from and with a copy button. **Found** ones are what Lattis found, listed under the matched game ("found by its Steam ID"); **Added** ones are yours, which you can edit or remove with ×. **Add folder** adds another. Past three rows the found ones fold behind a "more" button. **Change match** picks the right game from the list when the match is missing or wrong (Lattis remembers it). For a backup without opening Properties, add the **Back up saves now** button (the floppy disk) to the game's page in Settings → Game page, or `backup` in `[game_page] buttons`: it backs the game up at once and a toast says what came of it. To see the newest one on the game's page, tick the **Last backup** chip in Settings → Game page; it is off by default. The **Options** card holds **This game has no saves** (click the switch or its name; the page's summary then says "Skipped by backups") and **Backup when the game closes**, which dims while the first is on. With mod managers, the **Mod managers** card follows (see [Mod managers](mod-managers.md)).

**Restore** puts the files back where they came from (a Windows game's saves into [the prefix it uses now](#windows-games-saves-go-to-the-current-prefix)), after moving the ones there now aside to `<name>.before-import-<date>` (a notice names them). It won't run while the game is running. Import opens these backups too, so one copied to another computer restores there.

## Restoring

**Import** opens a backup and shows what's in it, when it was made, and what it will replace.

- **A library backup** replaces your whole data folder, then restarts Lattis. The restored games' launch options and Proton versions are then compared with Steam's afresh: where the backup has none for a game, Steam's are kept and copied back into the game; where the backup sets a different one, it's written to Steam (when Steam is closed, as for any change).
- **A game's saves backup** (from automatic backup) restores that game's files, as above.
- **A save backups export** adds the backups it holds to your backup folder, as above; it replaces nothing.
- **A saves backup** lets you pick what to restore, part by part (an emulator's saves, its keys, a game's saves), each with where it'll go. Saves go into each emulator as it's installed now, even if it's installed differently than when you backed up (a Flatpak instead of an AppImage). Saves kept next to a ROM follow the ROM to wherever it is now.

**Nothing is overwritten.** What a restore replaces is moved aside, to a folder named `<folder>.before-import-<date>`, and a notice names each one. The notice is a row under "Also" in the notification center ("2 folders kept from an import") (the bell), with **Show** to open the folder, and a ⋯ menu to hide it or **Delete…** what was set aside, to the trash; it stays until you do, and the bell counts it. When you're happy with the result, delete them from Settings → Library's Backup card, where each one has its own row ("Moved aside by the import on <date>", with how many folders and how big): **Show** opens the folder, **Delete** asks first and moves it to the trash, and the arrow at the row's left lists the folders it holds.

A part that can't be restored yet (an emulator that isn't installed, a Windows game that hasn't been launched on this computer yet) says why and stays in the backup for a later Import.

### Windows games' saves go to the current prefix

A Windows game's saves are restored into the prefix the game uses now, wherever the backed-up one was. The two may be laid out differently, or name the Windows user folder differently, and Lattis puts each save where the current prefix keeps it. If two saves from the backup would then land in the same place, the one Lattis had to redirect stays in the backup.

Restoring a whole-prefix copy replaces the prefix, keeping the files of the Proton installed now and any game installed inside it. If [several games share the prefix](windows-games.md#sharing-a-prefix), the others' saves in it are replaced too, by what the backup holds; as always, what was there is moved aside.

### On a new computer

1. Install Lattis, Steam, your emulators and your Flatpak games' apps (a [Flatpak game](linux-games.md#flatpak-games) reads "Not installed" until its app is there).
2. Restore the library: from the setup guide's Welcome step, or Import.
3. Point any ROM folders that moved at their new place, on Settings → Platforms. A Windows game with a [prefix folder](windows-games.md#prefix-folder) you chose keeps that path: connect its drive, or choose another folder in the game's Properties.
4. Restore the saves with Import.
5. Launch each Windows game once, then Import the saves again for them, if they were skipped.
6. If you exported your [save backups](#save-backups-export), Import that file too: the backups come back to the folder, and the Save backups card lists them again.

Steam games come back as not installed until Steam installs them; their launch options are written into Steam again.

## Backing up by hand

The data folder is all there is to back up: copying `~/.local/share/lattis/` somewhere safe and back works too. (To keep the library on another drive, see [Moving it to another drive](data-folder.md#moving-it-to-another-drive); a copy of `~/.local/share/lattis/` then has to follow the link.) The backup files are ordinary archives, so `tar --zstd -xf <file>` opens them; `manifest.toml` inside says where everything came from.
