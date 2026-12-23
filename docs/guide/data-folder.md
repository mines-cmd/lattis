# Your data folder

Everything Lattis keeps lives in one folder, `~/.local/share/lattis/`. **Open** beside "Data folder" on Settings → General opens it. Copy it and you have a complete backup (see also [Backups](backups.md)), or [move it to another drive](#moving-it-to-another-drive).

| Path | What's in it |
|---|---|
| `settings.toml` | Your settings: the colors and style, the list's sort and filters, which Library overview cards are shown and where (and whether its Continue playing card lists recent plays or recent additions, and how tall it is), Steam, launching, shortcuts |
| `credentials.toml` | Your IGDB and SteamGridDB keys, and the Steam Web API key if you set one, readable only by you |
| `themes/` | Your themes (a name for colors and a style), in `colors/` your colors and in `styles/` your styles, each with a `reference.toml` explaining every setting |
| `library/platforms.toml` | Your platforms, in rail order, with their emulators and ROM folders |
| `library/emulators.toml` | Changes to the built-in emulators, and emulators of your own |
| `library/tags.toml` | Your tags and their colors |
| `library/games/` | One file per game, holding what you've set on it |
| `library/history/` | Each game's play sessions, one file per game, made with its first session; `steam-seen.toml` holds the play time last seen in Steam, so only new play counts |
| `library/media.toml` | The clips and screenshots you marked as favorites, by file path |
| `library/roms/`, `library/steam.toml`, `library/heroic.toml` | The games found in your ROM folders, in Steam and in Heroic |
| `art/<game>/` | Each game's hero, cover, logo and icon |

You can put art in `art/<game>/` yourself, as `hero`, `cover`, `logo` or `icon` in PNG, JPEG or WebP. Art larger than Lattis ever shows is shrunk in place in the background (heroes to 3840 px, covers to 1800, logos to 1280, icons to 512), however it got there, and the larger file is not kept. If you want the full-size original, keep a copy somewhere else. The game you're looking at is shrunk once you move to another.

## Moving it to another drive

**Move data folder…** in the Data folder card on Settings → Library moves the whole folder to a folder you choose. The dialog moves Lattis's own data (settings, themes, art and game info); your games and ROMs stay where they are. Choose the folder to move it into: your library ends up in a folder called `lattis` there, and `~/.local/share/lattis` becomes a link to it, so everything that looks there, your backups and a Start at login entry included, goes on working.

Once a folder is chosen, the dialog shows the new location, the space the move needs and what the drive has free, with a thin bar for how much of that free room it takes. If the drive is too small it says how much is short, and if a game is running, an install, update, Steam library sync or prefix move is, it says which and to close it or wait: **Move and restart** stays off until you do. While it works the dialog shows four stages: **Copy** (with how much is done and about how long is left), **Check**, **Switch** and **Restart**. Lattis checks the copy against the original before it changes anything, so nothing has changed until the switch, and **Cancel** (or any error) removes the partial copy and leaves your library where it was; once it is switching, Cancel is off. The old folder goes to the trash only after the copy is checked. Lattis restarts when it's done.

The card's heading shows how big the folder is, and its path box shows where the data lives (click the copy button to copy it). Once it's moved, the path box shows the other folder and **Move data folder…** reads **Move again…**, which moves it once more: choose another folder, and what was stored in the old one goes to the trash once the new copy is checked. A folder that already holds a `lattis` folder is refused, so a library is never replaced by another.

A moved library gets a second row, "Move back to ~/.local/share/lattis" ("Removes the link."), with **Move back…**. It brings the library home: Lattis copies it from the other drive into a real `~/.local/share/lattis` (checking the copy the same way), takes the link away, puts the old copy in the trash and restarts. It needs room for the library on the drive of your home folder. The cache and the logs stay where they are. If Lattis runs on a data folder set with the `LATTIS_DATA` environment variable (see [Another library](#another-library)), the buttons are off (their tooltip says why) and a yellow strip in the card reads "Set by `LATTIS_DATA`. Unset it, or move the folder by hand.": move that folder by hand.

If the drive it was moved to isn't connected when Lattis starts, the window opens with "Your library isn't connected" and the place it should be. **Check again** looks once more, so you can plug the drive in and carry on: when it finds the library, Lattis opens it (it starts again to do so). **Quit** lets you connect the drive and start Lattis later. **Use an empty library** runs Lattis on an empty library that is thrown away when it closes. Your real library and the link to it aren't touched either way, and the next start finds the library again once the drive is back. Moving the data folder is off while Lattis runs on the temporary library.

Outside it, Lattis keeps nothing your library depends on: a cache in `~/.cache/lattis/` (safe to delete; it holds the library's startup snapshot and display copies of hero art, which decode faster, made again when missing), and in `~/.local/state/lattis/` things about this computer, such as window sizes and the [logs](#logs).

## Logs

Lattis writes down what happens, so that a problem can be looked into afterwards. The logs are in `~/.local/state/lattis/logs/`. **Open folder** beside "Logs", under Troubleshooting on Settings → General, opens it, and [Reporting a problem](getting-started.md#reporting-a-problem) says which file to send.

Two more rows in that card help with a problem report.

**Copy report** (the "Report" row) packs this run's log, the one before it and the output of games started during those runs into one `lattis-report-<date>-<time>.zip` in that folder. Passwords and tokens Lattis recognizes are masked and your home folder is written as `~`; the files in the logs folder keep it. It copies the zip's path and shows the file in your file manager. The 5 newest reports are kept. After a crash, the card under Needs you makes the same zip for the run that crashed.

**Detailed logs** adds the debug lines Lattis normally leaves out, which helps when a problem has to be tracked down. It applies at once, and it turns itself off after 24 hours so it doesn't fill the 10 MB of a file for months; the header of each log says `logs: detailed` or `logs: standard`. Starting Lattis with `--verbose` does the same for that run. A `QT_LOGGING_RULES` environment variable still has the last word.

When Lattis crashes, its log ends with `crashed:` and a list of places in the program (and, if the log had reached its size limit, the last lines before it). When it stops answering for 5 seconds, the log says `main thread not responding` and where it is stuck, and `main thread responding again` if it recovers. The next start then offers the report (see [Notifications](notifications.md)).

| Path | What's in it |
|---|---|
| `lattis-<date>-<time>.log` | What Lattis printed, and which buttons you clicked and which shortcuts you pressed (never what you typed or what was on screen), one file for each time it started (opening it while it is already open makes none). The 10 newest are kept, and one file stops growing at 10 MB |
| `lattis-report-<date>-<time>.zip` | A report made by Copy report: the logs above, masked, with `~` for your home folder. The 5 newest are kept |
| `launch/<game id>.log` | What the program Lattis started for a game printed (its emulator, a Linux program, umu-launcher or Heroic), from the last launch |
| `launch/mod-manager:<id>.log`, `launch/prefix-run:<n>.log` | The same for a mod manager Lattis runs itself, and for a program run in a game's prefix (numbered from 1 each time Lattis starts) |
| `launch/<emulator id>.log`, `launch/heroic.log` | The same for an emulator or Heroic opened on its own |
| `launch/steam.log` | What the `steam` command, and a Steam started by it, printed. It is added to each time, and past 10 MB only the newest 5 MB are kept, once nothing is writing it |

Look through a file before you share it:

- **Lattis's own logs** (`lattis-*.log`) hold paths, which include your user name, and your games' titles. API keys, passwords and sign-in tokens are left out of them.
- **The files in `launch/`** are whatever the game or launcher printed. Lattis overwrites with `*` the passwords, tokens, secrets, API keys, cookies and web address queries it recognizes in them, such as Heroic's `-AUTH_PASSWORD=…`. It does so when a program it started closes, after Lattis starts, and when you click **Open folder** or **Copy path** (which wait for it). So a file can still hold them if you get it another way while it is being written, or after Lattis was closed before the game and hasn't been opened since.
- **Not everything is recognized.** Lattis goes by names and shapes: a value under another name, an `Authorization: Bearer …` line, `token: …` written without quotes, or a value on a different line from its name stays. Check a file before sending it, and cut out anything like that.

The whole folder is safe to delete: Lattis makes it again.

## Editing by hand

All of these are plain text (TOML), and you can edit them while Lattis runs: it notices a saved change within a moment and updates. When Lattis saves something itself, it changes only that value and keeps the rest of the file, comments included.

Some things are quicker by hand, like fixing many titles at once or sharing a theme. A game's file looks like this:

```toml
title = "Hades"
year = 2020
rating = 4.5
tags = ["Roguelike"]
favorite = true
status = "finished"
```

A game you've never changed has no file of its own: it comes from `library/roms/`, `library/steam.toml` or `library/heroic.toml`, and a file appears the first time you change something about it. To remove such a game, set `hidden = true` in its file; deleting the file only forgets your changes.

`emulators.reference.toml` and the `reference.toml` in `themes/colors/` and `themes/styles/` are rewritten at each start: read them, but put your changes in `emulators.toml` and your colors or style.

## Problems

Lattis tells you when something is wrong with your files: a mistake in one of them (a typo in a setting, a value out of range), or a change it couldn't save (a read-only folder, a full disk). While there is anything to tell, the notification bell counts it, and its list shows each problem with the file and line it's about underneath. A trash button deletes an [unknown theme setting](themes.md#unknown-settings), or takes a [ROM folder](emulators.md#rom-folders) that wasn't found off its platform (nothing on disk is deleted, the platform's games stay, and **Undo** puts the folder back). The arrow beside a problem about a `.toml` or `.json` file opens it.

The bell's number counts the ones that need your attention:

- a change Lattis couldn't save or apply;
- a whole file it can't read or make sense of (a syntax error), or a library it can't create or upgrade;
- an emulator installed as a Flatpak that can't read one of its ROM folders.

The rest is listed without the dot, such as a line Lattis ignored (a wrong value, an unknown name), an entry it skipped, two actions on the same keys, a theme that isn't found, an emulator that isn't installed, a ROM folder or Steam that isn't found, or a platform with no emulator.

Settings shows each page its own part, under a **problems** button: Library, Platforms, Emulators and Mod managers for the library's files, Appearance and Customize for themes, General, Game page and Keyboard for theirs. Settings → Library also lists the library's under **Problems**.

For a mistake in a file, Lattis uses the default for that value and names the file and line; a file with a syntax error keeps its last good version until it's fixed. Either line goes once the file is right. A change that can't be saved isn't made: the switch, list or field goes back to the saved value. A line about it stays until Lattis manages to write that file, until you **Dismiss** it (the cross beside it), or until you quit: make the change again once you've fixed the cause. A line about something Lattis read in a file can't be dismissed, as it would be back with the next read.

## A read-only library

A library saved by a newer version of Lattis (say, a backup restored under an older one) opens read-only: you can browse and launch, but nothing is saved, not even play time. The [notification center](notifications.md) says so under Needs you. Update Lattis to use it normally.

When Lattis is updated and its library format changes, it upgrades your library at start, after copying it to `library/backup-v<old version>/`.

## Another library

Starting Lattis with `LATTIS_DATA=<folder>` uses another data folder, which is handy to try things out without touching your library. Only one copy of Lattis runs per data folder: starting it again brings up the window already open.
