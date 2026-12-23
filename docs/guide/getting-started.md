# Getting started

## Installing

Lattis comes as an AppImage: one file with everything it needs, which runs on x86_64 Ubuntu 22.04, Debian 12, Fedora 36, SteamOS 3 or newer. It uses your system's graphics libraries (OpenGL through libglvnd), which any desktop install has.

1. Download `Lattis-<version>-x86_64.AppImage`.
2. Make it executable: right-click it → Properties → "Allow executing as a program", or run `chmod +x Lattis-*.AppImage`.
3. Double-click it to start.

Keeping it in `~/Applications` or `~/AppImages` is a good habit. The first time Lattis runs from an AppImage it adds itself to your applications menu, with its icon, so you don't need Gear Lever or AppImageLauncher for that; if you move the file, the entry follows it on the next start. If one of those tools already keeps an entry for the file, Lattis leaves it alone. Turn the entry off, and delete it, with **Applications menu entry** in Settings → General.

**App icon** in Settings → General picks the icon on the menu entry, the Start at login entry and the window, and the logo in About and the setup guide: the dog in any color theme's colors (yours included), or **Match theme**, the default, which takes the colors you're using, so switching themes changes the icon too (once you stop switching). When Gear Lever or AppImageLauncher keeps the menu entry, only the window icon changes, and the setting says so. If you installed Lattis from a package or built it with `cmake --install`, the menu gets the new icon through a copy of the system's entry in `~/.local/share/applications/`, removed again when you go back to Ember's colors; an install into `~/.local` itself has its own entry's icon switched instead, and put back with Ember's colors. Docks and menus that cache icons may need a restart to show the change.

To keep the file where Lattis puts emulator AppImages, use **Move** in Settings → General (or on the setup guide's last step): it moves the AppImage to `~/Applications` (or `~/AppImages` if that's the one you have), and the menu entry and Start at login follow it. It isn't offered when the file is already there, when Gear Lever or AppImageLauncher manages it, or when a file with that name is already in the folder. A Steam shortcut to Lattis would need its path changed by hand.

To open Lattis when you log in, turn on **Start at login** in Settings → General. The entry belongs to the copy that made it: a copy started with another data folder (`LATTIS_DATA`) or from another file doesn't change it.

To build it yourself instead, see the project's README.

## Updating Lattis

The released AppImage looks for a newer version by itself, once a day. When there is one, the [notification bell](notifications.md) shows a dot, and Settings → General and About show "Update available". Nothing pops up on its own.

Open the bell and click **Release notes** beside Updates to see the release notes (click a picture in them to enlarge it), then click **Update**. Lattis downloads the new AppImage, checks it, and replaces the file you started it from, keeping its name and place, so your menu entries, autostart and Steam shortcut keep working. The old file goes to the trash. Then **Restart now** starts the new version; **Later** leaves it for the next start. Restart is off while a game runs. The first start afterwards shows "Updated to <version>" with a **What's new** link to the notes.

- **Skip this version** hides the card and the dot until a newer one comes out; Settings → General and About still list it as "Update skipped" with an **Unskip** button that brings it back.
- **Check now** in Settings → General looks right away.
- The check is one request to `api.github.com` for the project's latest release, and nothing else is sent (signed in to GitHub, it also carries your sign-in token; see [Signing in to GitHub](#signing-in-to-github)). The emulators Lattis installed as AppImages, and AppImage games with an update source, are checked the same way, once a day; one with an update also puts the dot on the bell. Turn both off with **Check for updates** in Settings → General.
- If the AppImage's folder can't be written to, or Gear Lever or AppImageLauncher manages it, the button is **Open release page** instead; update it in that tool.
- A build from source, a distro package and a local test AppImage never check.

## Signing in to GitHub

Signing in is optional. Lattis asks GitHub for releases: its own, those of the emulators, mod managers and AppImage games it updates, and `ffmpeg`'s. Without a sign-in GitHub answers 60 such requests an hour from your network; signed in, 5,000 an hour for your account. Once the limit is used up, a check says until when, and signing in gets you going again. Signed in, asking about a release that hasn't changed usually doesn't count against the limit either.

Click **Sign in** beside "GitHub", under Updates on Settings → General. A window shows a code: **Copy** it, click **Open GitHub**, enter it there and approve. Lattis asks for no access to your repositories. If the code runs out, **Get a new code** gives you another.

The sign-in token is kept in your system keyring (GNOME Keyring, KWallet), never in your data folder, a backup or a log, and is sent only to `api.github.com`. Without a keyring, or if it refuses to save the token, the sign-in lasts until Lattis quits, and the GitHub row says so.

**Sign out** makes Lattis forget the token. That doesn't revoke it: to do that, remove Lattis on [GitHub's Applications page](https://github.com/settings/applications) (the **revoke it on GitHub** link in the row). If GitHub stops accepting the token, Lattis signs out by itself and carries on without it.

Games launched with umu-launcher that download Proton make their own requests to GitHub, without your sign-in.

## The setup guide

The first time Lattis starts, a setup guide walks you through seven short steps. Every one can be skipped, and everything it sets up can be changed later in Settings.

1. **Welcome.** Start fresh, or restore a library from a backup (see [Backups](backups.md)).
2. **Steam.** If Steam is installed, the step says how many of its installed games will be imported. If Lattis can't find Steam, **Choose folder** points it at the folder with `steamapps` in it. You can pick presets new Steam games start with, like MangoHud or Wayland, and bring in the non-Steam games you already have in Steam (see [Steam games](steam.md) and [Windows games](windows-games.md)).
3. **Heroic.** If Heroic is installed, your Epic games come in through it, and the step says how many: the installed ones and, unless you turn off **Import the whole library**, the rest of what you own as not installed. If Lattis can't find Heroic, **Choose folder** points it at the folder with `store_cache` in it, and a link leads to Heroic's site. GOG and Amazon are listed, but not implemented yet. See [Epic games through Heroic](heroic.md#in-the-setup-guide).
4. **Emulators and ROM folders.** Two lists, laid out like Settings → Emulators. **Ready** holds the platforms whose emulator Lattis found; open one to add the folders its ROMs are in. **Install an emulator** holds the platforms whose emulator is missing, each tagged **Install**: open it to install the emulator as an AppImage or from Flathub, or, under **Already have it somewhere else?**, choose its program if it's installed somewhere Lattis doesn't look. A platform moves up to Ready as soon as its emulator is found, and its ROM folders show there. Installs carry on while you move to the next step. If you keep one folder per platform (`roms/switch`, `roms/3ds`…), **Find from one folder**, beside the Ready heading, matches them to platforms by name in one go. See [Emulators and ROM folders](emulators.md).
5. **Game info.** Free API keys for IGDB and SteamGridDB, so your games come in with a description, year, rating and art. Without them, games come in with their names only; you can add the keys later. See [Game info and art](game-info.md).
6. **Look.** Pick colors and a style. They apply right away. With many colors, the list scrolls and the styles stay in view below it.
7. **Done.** Lattis brings your games in and looks them up. You can start using it while that runs.

Nothing is imported or scanned until you finish or skip, so your games come in with their info already filled in. To run the guide again, use **Run setup guide** in Settings → General.

## The window

- **The rail**, on the left: the logo, **All games**, one button per platform that has games, any [collections you pinned](finding-games.md#pinned-collections) there, then, at the bottom, a Steam friends button with your status when Steam is found (see [Steam](steam.md#friends-and-your-status)), **+** (add a game) and the settings button.
- **The toolbar** (off by default): a pill of icon buttons above the game's page with Add game, Play statistics, Gallery and Settings, and, when Steam is found, a Steam friends button with your status (see [Steam](steam.md#friends-and-your-status)). Turn it on with **Show toolbar** in Settings → General, in the setup guide's Look step, in the logo's menu, or in the rail's right-click menu. Right-click it to tick the buttons you want, or to hide it; drag a button sideways to reorder it. The rail keeps its own list, so a button can be in both, one or neither.
- **The game list**: the search box and the filter button above your games, grouped by platform.
- **Grid view** (instead of the list and the page): your games as a wall of covers with the selected game's details in a panel on the right. See [Grid view](finding-games.md#grid-view).
- **The game's page**: its art, the **Launch** button, play time and last played ("None" and "Never" until you've played it), buttons to favorite it, open its emulator or Steam page, open its folder, and open its **Properties**; then its description, tags and an info panel (click its **Platform** to show only that platform's games). Click the **Description**, **Tags** or **Media** heading to fold that section away on every game's page; click it again to unfold it. What it shows is yours to change: right-click the chips beside Launch, the buttons or the info panel to tick what shows, or choose **Customize game page** for the full list with the order (see Game page under Settings below). Add a save folder button or a ⋯ menu button there too.

Two menus hold most of what isn't on screen:

- **The app menu**: click or right-click the logo, or press F10. When the notification bell is in the logo's menu, it starts with **Notifications**, and the logo carries the bell's badge. It has Add game, looking up missing info, scanning ROM folders and syncing your Steam library (when you're signed in); then the Library overview, Play statistics and Gallery; theme, fullscreen, grid view and hiding the toolbar or rail; backups and Import; and Settings, keyboard shortcuts, About and Quit. Everything stays reachable when you hide the rail's buttons.
- **A game's menu**: right-click a game in the list, press the Menu key, or click ⋯ on its page (add that button in `[game_page] buttons` as `menu`). In groups: Launch; favorite, collections and **Status** (also for several selected games); opening its launcher, folder or save folder; play history and Properties; Hide, and Uninstall where it applies.

Press F1 at any time for the list of keyboard shortcuts.

## Settings

Open Settings with the button at the bottom of the rail, or Ctrl+,. Its pages:

| Page | What's on it |
|---|---|
| General | Show toolbar, Show rail, where the notification bell shows (Automatic, Toolbar, Rail or Logo menu; a note says when it can't be where you asked), the app icon (the dog in any color theme's colors, or Match theme), start in fullscreen, use the system locale (or English), the date format (Automatic, which writes the day or the month first as your language does, or a fixed "18 Dec 26", "Dec 18, 26", "18/12/26" or "2026-12-18"; it is used for every date in the app, with the full year where there is room and the month as a number in date boxes you type in), start at login, Reduce motion, what the launcher does while a game runs, the data folder, updates (the daily check, Check now, [GitHub sign-in](#signing-in-to-github)), the setup guide, the logs and Detailed logs (under Troubleshooting), About |
| Game page | What the game's page shows and in what order: the chips beside Launch (the eye beside a chip hides or shows its icon), the buttons, the panels beside the description (the info panel, Friends and Achievements: drag to reorder, switch to hide), the info panel rows (the same entries as the chips, Steam ones and Last backup included; drag a row by its dots to move it; holding it near the top or bottom of the page scrolls it), how play time is written ("206,7 hours" or "206h 42m"), the period Recent play time counts, and which of the description, tags and media (Steam clips and screenshots, an emulator's screenshots) show and in what order, and whether the media shows screenshots and video |
| Appearance | The theme in use: pick one, or mix colors and a style, and save the pair as a theme |
| Customize | Every color and style setting, by part of the window, with the colors and style in use |
| Library | The data folder (move it to another drive), backups, hidden games, tags and their colors, and problems found in your library |
| Platforms | Your platforms, their emulators and their ROM folders |
| Emulators | The emulators Lattis knows, where each is installed, and their arguments; add your own |
| Steam | Steam's folder and account, the presets new Steam games start with, and changes waiting for Steam to close |
| Proton | What new Proton games start with (Run with, Proton version, presets) and where their prefixes and installs go |
| Heroic | Importing Epic games, Heroic's folder, the whole library, updates, the presets new Epic games start with, Open Heroic |
| Launch presets | Every preset and what it adds, your own presets, which games have each on, and the presets new Linux games start with |
| Metadata | Your IGDB and SteamGridDB keys, and **Look up missing info** |
| Keyboard | Every shortcut, and changing them |

Changes in Settings are saved as you make them; there's no Save button.

## Reporting a problem

Open an issue on [Lattis's GitHub page](https://github.com/mines-cmd/lattis/issues): say what you did, what you expected and what happened, and attach what Lattis wrote down about the run where it happened. Lattis keeps this on your computer and never sends it anywhere; you decide what to attach.

The easiest way is **Copy report**, under Troubleshooting on Settings → General. It packs the log of this run, the one before it and your games' output into one zip, hides your home folder (as `~`) and the passwords and tokens it recognizes, copies the zip's path and shows the file in your file manager. A message says "Report saved, path copied" and offers **Open issue page**; attach the zip there. Look through it first: Lattis goes by names and shapes, so it can miss something (see [Logs](data-folder.md#logs)).

**After a crash.** If the last time Lattis ran it closed without finishing (it crashed, you ended it while it was frozen, or the power went out), the next start shows a red card under Needs you in the notification bell: "Lattis closed unexpectedly last time", with the name of that run's log. **Copy report** on it makes the same zip for that run, and **Open log** opens the log itself. **Hide this notice** in its ⋯ menu dismisses the card, and it doesn't come back.

**Make it happen again.** If you can, turn on **Detailed logs** under Troubleshooting first (or start Lattis with `--verbose`), do what causes the problem, then copy the report: the log holds much more of what happened. It turns itself off after 24 hours.

If you would rather attach a single file, or the report isn't enough:

- **Lattis is still open:** click **Copy path** beside "Logs", under Troubleshooting. That is the path of the log this run is writing; paste it into the file picker when you attach it.
- **Lattis crashed, froze or has since been closed:** click **Open folder** there and take the `lattis-<date>-<time>.log` of that run, by the date and time in its name. If you haven't started Lattis since, that is the newest one; each later start makes a new file. (Opening Lattis while it is already open only shows its window and makes none.) Only the 10 newest are kept, so fetch it soon. A crash ends the log with `crashed:` and a list of places in the program; a freeze of 5 seconds or more is written down as `main thread not responding`.
- **A game didn't start:** also attach `launch/<game id>.log` from the same folder (`launch/steam.log` for a game Steam runs). Do it before launching that game again, which replaces its file. **Copy report** already holds the output of games started during the last two runs.

Click **Open folder** or **Copy path** before you attach a file from `launch/`, even if you already know where it is: that is when Lattis hides the passwords and tokens it recognizes in them. It doesn't recognize everything, so read what you attach first (see [Logs](data-folder.md#logs)).
