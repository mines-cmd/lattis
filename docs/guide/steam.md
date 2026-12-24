# Steam games

When Steam is installed, its installed games show up in Lattis by themselves, launch through Steam, and show the play time Steam records. You can edit their launch options and Proton version in Lattis, and turn on presets like MangoHud with a check box.

Changed a folder or a text setting by mistake? Click **Undo** on the message at the bottom of Settings, or press Ctrl+Z while it shows.

## Finding Steam

Lattis looks for Steam in `~/.steam/steam` (a native install), then in the Flatpak's folder. The account is the one that logged in last. Settings → Steam shows what was found under **Installed games**, with **Change** to pick another folder (or click the folder's path and type or paste one, then press Enter or click elsewhere; Esc takes it back) and a choice of account when there are several.

**Another account.** Lattis remembers, per Steam account, what it last matched with Steam: launch options, Proton versions and the shortcuts it made. When Steam's account changes (someone else signs in), Lattis starts from scratch for the new account: your Proton games and mod managers aren't marked not installed, and their shortcuts are added to the new account's Steam. Signing back in to the first account finds its shortcuts as they were; Lattis removes nothing there. A shortcuts file that is missing is likewise never taken to mean you deleted your shortcuts.

To turn Steam off in Lattis, switch off **Import installed games** on Settings → Steam → Installed games. Steam games then show as not installed. The same happens while `settings.toml` has a mistake that keeps it from being read: Lattis leaves Steam alone until the file is fixed, so it never imports from a Steam you didn't choose.

## Your Steam games

- **Installed games are imported**, and games Steam installs or uninstalls later show up without a restart. The rest of your Steam library (games you own but haven't installed) isn't, unless you turn on **Show games that aren't installed** (below).
- **An uninstalled game stays in the library**, dimmed, with **Install** in place of Launch, which hands off to Steam. Its play time, tags and art stay. Hide it if you don't want to see it.
- **Steam's tools aren't games:** Proton, the Steam Linux Runtimes and the like are left out.
- **Art:** Steam's own art for the game (your custom art in Steam first) is copied into Lattis once. Art you choose yourself wins. Remove Steam's art in Properties and it isn't copied back; the art browser's Steam tab (see [Game info and art](game-info.md)) brings it back.

## Owned and Family games

**Settings → Steam → Owned and Family games** has a switch, **Show games that aren't installed**, that also lists the games you own but haven't installed, and the games your Steam Family shares with you. They show as not installed, and **Install** starts the download in Steam. Turn the switch off and they leave the library again (the toast has an Undo). Signing out or removing the key keeps the games already fetched until you turn the switch off. A game that leaves your account (refunded, a family member left) and isn't installed drops out of the list, and comes back with its tags, art and history if it returns.

- **Sign in with Steam** (recommended: it gets your games and your Family's, and works with a private profile) shows a QR code, as steampowered.com's own login does: scan it with the Steam app on your phone and approve. It's a website-style session, so Steam lists it among your authorized devices as a browser ("Firefox on Linux"), and Lattis never sees your password. The sign-in is kept in your keyring (GNOME Keyring, KWallet); without one it lasts until Lattis quits. **Sign out** forgets it here; remove the session from Steam's authorized devices to end it there too.
- **A Web API key** (for when you'd rather not sign in) fetches the games you own (not the family's) without signing in. Your Steam profile's Game details must be public.
- **What the sign-in can reach:** a web session on your Steam account, like a logged-in browser tab's, narrower than the Steam app's own sign-in but still not a read-only key. Lattis only reads your owned games, your Steam Family with its members' names, and install sizes. It doesn't buy, change or send anything.
- **Where it's kept:** only in your keyring, as one item named "Lattis Steam sign-in". It's never in the data folder, a backup or a log. If your keyring refuses to keep it (locked and dismissed, or broken), the Steam page says the sign-in lasts only until Lattis quits. Without a keyring (a bare window manager, Game Mode on SteamOS) the sign-in lasts until Lattis quits, and the next start says to sign in again while the games already fetched stay listed.
- **Signing out and expiry:** **Sign out** deletes the keyring item. Steam also lists the session among its authorized devices; remove it there to end it on Steam's side too. A sign-in Steam no longer accepts (after about 7 months, or once you remove it there) shows "Your Steam sign-in expired" with **Sign in**.
- **The key and private profiles:** a Web API key (made at steamcommunity.com/dev/apikey, pasted in Settings → Steam) only sees your games when **Game details** in your Steam profile's privacy settings is public; otherwise Steam answers with no games and Lattis says so. An empty or failed answer never removes games you already have.
- **What's contacted, and when:** `api.steampowered.com` and, to keep a sign-in alive, `login.steampowered.com` and Steam's store and community sites (all of them as a browser would), only when you're signed in or a key is set, once a day starting 10 seconds after the window appears and on **Sync now**; art for new games comes from Steam's store in the background. The game list never waits for it, and the games from the last fetch show offline or signed out.
- Games are fetched once a day and when you press **Sync now** (or **Sync Steam library** in the app menu); the line beside it says how many games and how long ago.
- **Family games** have a **Family** chip on their page ("Shared by Sam"). The filter panel's **Steam** section shows only **Owned** or only **Family** games. The chip can be removed or moved like the others (Settings → Game page).
- **A ProtonDB chip** shows how well a Steam game runs on Linux, as the tier ProtonDB's players gave it (Platinum, Gold, Silver, Bronze, Borked, Native or Pending; the icon takes the tier's color), and a click opens the game's page on protondb.com. It is **off by default**: tick **ProtonDB** in the chips' or the info panel's right-click menu (or Settings → Game page); in the info panel it is a row with the same value and click. With it on, opening a Steam game's page asks protondb.com about that game (its app ID, nothing else), after a short pause so scrolling through the list asks about no game you pass over. The answer is kept for a week (a game with no reports, a day), so a game is asked about once a week at most. If protondb.com can't be reached the chip says **Open page** and still opens it. Windows games from other sources have it too once a lookup has found their Steam app ID (see [ProtonDB for other Windows games](game-info.md#protondb-for-other-windows-games)); Linux programs and ROMs never do.
- The setup guide's Steam step has the same sign-in, in its **Your whole library** card (always open, optional). Its **Installed on this computer** card above it needs no sign-in and imports only installed games.

## Updates

When Steam has an update for a game, Lattis shows it in three places:

- **The Launch button** becomes **Update**. Steam doesn't let other programs start an update, so a click opens the game's page in Steam, where Steam's own Update button is. While Steam downloads, the button says **Updating**, and **Paused** if you paused the download in Steam; a click opens Steam's downloads.
- **An "Update available" chip** next to the play time shows the state: **Waiting** with the download size once Steam knows it, **Downloading** with the percentage, or **Paused** with the percentage. The percentage is the one Steam shows and moves while it downloads.
- **An arrow and a colored title** in the list mark the game. Turn the arrow off with **Show an icon on games with an update** in Settings → Style (`list.show_update_icon`).

**A download bar** shows along the bottom of the window while Steam downloads a game, on every game's page (not only the downloading game's). It has the game's icon, **Updating**, **Installing** (a first install) or **Paused** with its name, the percentage and a progress bar. Click it to open Steam's downloads. Steam downloads one game at a time, so the bar shows the one that runs, or a paused one when none runs. It looks like the other panels and follows the theme: the `[download_bar]` settings, where `show = false` hides it. It spans the page's width, but narrows to the description column while the cards on the right reach down to it, so it never covers them.

**Hiding the download bar.** The chevron at the bar's right end slides the bar down out of view and leaves a small pill in the bottom-right corner with a download icon, the percentage and a chevron up. Click the pill to bring the bar back. It stays hidden, across downloads and restarts, until you show it again (`download_bar_collapsed` in `[general]` in `settings.toml` holds the choice). A theme can remove the chevron (`chevron_size = 0`), but a bar you already hid still shows as the pill.

**A game Steam is installing for the first time** stays in the list, even with **Installed only** on. Its button says **Installing**, or **Paused** if you paused the download in Steam, and a click opens Steam's downloads. It can't be launched until Steam finishes.

Lattis only knows what Steam has written down. It doesn't check online, so a patch Steam hasn't noticed yet shows nothing, and a game Steam hasn't started updating shows no size. While the game is updating you launch it from Steam; Lattis has no way to start the old version.

The labels and colors are theme settings: the `update_*`, `updating_*`, `installing_label` and `paused_label` settings of `[launch_button]`, and `update_icon_color` in `[list]`.

## Clips and screenshots

A Steam game's page (and a Proton game's, once it's added to Steam) shows your own Steam clips (Steam's Game Recording) and screenshots in a **Media** row under the description, above the tags, mixed together, newest first. A clip shows its length. Click one to open it in Lattis, or right-click it for **Add to favorites** (or **Remove from favorites**) and **Show in folder**. Lattis only reads Steam's files; it never changes them.

- **Favorites:** mark the clips and screenshots you like with the star in the viewer's top bar, **Ctrl+D** while it is open, or the right-click menu. A favorite shows a small star in its tile's top right corner (`[media] favorite_badge_size` 0 hides it), and the Gallery's **Favorites only** filter lists just them. The mark is kept in `library/media.toml` by the file's path, so a file that is moved or deleted loses it.

- **Stepping through:** the ‹ and › buttons at the viewer's sides, or Page Up and Page Down, go to the previous or next item in the row. On a screenshot, Left and Right do the same.
- **Zoom:** on a screenshot, scroll the wheel to zoom toward the pointer (up to 8×) or use the slider in the picture's bottom right corner (it shows while the pointer moves over the picture), and drag to move the zoomed picture. `+` and `-` zoom from the middle and `0` or the magnifier beside the slider goes back to the whole picture; stepping to another item resets it.
- **Your own folders:** any game, an emulated one too, can have media folders (Properties → **Media folders**, see [Adding games](adding-games.md)) for OBS recordings, say, or another screenshot tool. Every picture (`png`, `jpg`, `jpeg`, `webp`, `bmp`) and video (`mp4`, `mkv`, `webm`, `mov`) in them and their subfolders shows in the Media row and the Gallery, whatever it is called, mixed with Steam's and newest first by the file's date. Hidden files and folders are skipped, links to folders aren't followed, and something Steam already shows is listed once. A video plays as it is, with no ffmpeg; its thumbnail is made the first time it is listed (a film icon shows until then). A folder with more than 2000 files shows the newest 2000, and the row says so. Lattis only reads these folders; it never moves, renames or deletes their files. A game outside Steam, with no folder, has no Media row.
- **Screenshots:** from Steam, only its own copies, the ones Steam's screenshot manager shows. To leave them out, turn off **Show screenshots** on Settings → Game page; **Show video** does the same for the clips.
- **How many:** the row shows the newest 10; a **+N more** tile at its end opens the rest in the Gallery, and the viewer still steps through them all. Change the number with **Thumbnails shown** on Settings → Game page (0 shows them all).
- **In the viewer:** the controls lie over the bottom of the video, and the date and position (with the game and Go to game in the Gallery) over its top. While a clip plays they fade out, with the pointer, 2 seconds after the mouse stops, or as soon as it leaves the video (`[media] viewer_hide_delay`; 0 keeps them), and come back when it moves or a key is pressed. Hovering the seek bar shows the time under the pointer; the volume slider slides out beside the speaker. Space plays and pauses, Left and Right skip 5 seconds, Up and Down change the volume (remembered), M mutes (a sign in the middle shows play, pause, the skip or the volume), F goes fullscreen, Esc closes (or leaves the fullscreen the viewer turned on), and a click outside the video closes it.
- **ffmpeg:** Steam saves clips in pieces that need joining before they play, and Lattis uses `ffmpeg` for that. If it's on your system, Lattis uses it. If not, the Media row offers **Install ffmpeg**, which downloads it (the size is shown; from github.com/BtbN/FFmpeg-Builds) only when you click. The **ffmpeg** section on Settings → Steam appears once Lattis installed it, with **Remove** to delete that copy.
- **Clips that moved:** if you changed where Steam saves recordings, clips in both the old and the new folder show.
- **Hiding it:** click the **Media** heading to fold the row. To remove it from every game's page, or move it, use Settings → Game page.
- **Looks:** the Media heading shows how many items there are, the row sits on one card the items scroll inside, each item has a drop shadow, and the row and viewer follow the theme's `[media]` settings.

## Achievements

A Steam game's page shows its achievements in a panel in the page's right column (below the info panel by default): how many are unlocked, a progress bar and a grid of icons (colored when unlocked, gray when locked). Hover an icon for a Steam-style tooltip: the icon, name and description, then when you unlocked it and how many players have it. A hidden achievement you haven't unlocked shows a **?** and no details, as in Steam.

Click the panel or **Show all** to open the full list: your progress, a search box, an All / Unlocked / Locked filter, and the achievements in **Unlocked**, **Locked** and **Hidden** sections with their icons, descriptions and unlock dates. Esc, the close button or a click outside closes it.

Once every achievement is unlocked, the progress card gets a Steam-style medal and blue bar, and a faint, slowly scrolling wall of the game's achievement icons behind it, tinted blue to purple. **Customize** → Achievements → *Complete wall* sets its icon size and gap, tilt, speed, opacity and tint colors, and turns it (or its motion) off. Reduce motion stills it.

When the lookup works, each achievement also shows what share of all players unlocked it (in the list and in the tooltip), highlighted when it is rare, and an unlocked rare achievement's icon glows gold, as in Steam. It needs no Web API key, only a connection; without one the percentages and glows are left out. The highlight color and the rarity threshold (`rare_percent`, 10 by default) are in the theme's `[achievements]` settings, and so is the glow (`rare_glow_*`: color, opacity, size and softness, or off).

- **Where it comes from:** the files Steam keeps on this computer, for the Steam user Lattis found. No API key or public profile is needed, and nothing is changed. If nothing shows for a game, open the game in Steam once so it fetches the list, then select it again here.
- **The only download** is the icons, from Steam's image servers, kept on disk afterwards. Offline, a plain square stands in for an icon not saved yet.
- **Language:** the names and descriptions are in the language Steam runs in.
- **Hiding it:** turn off **Achievements** under Panels on Settings → Game page, or in the info panel's right-click menu. The panel follows the theme's `[achievements]` settings.

## Friends who play

A Steam game's page shows a **Friends** panel in the right column (under the info panel by default): the friends playing it now (in green), the friends who played it in the last two weeks with their hours (names in blue while online, muted while offline), and a row of pictures of the friends who played it before (hover one for the name and hours). Click a friend to open a chat with them in Steam; **View all** opens Steam's page of friends who play the game. If Steam can't be started, a message says why. The top group's heading is the panel's title. The panel is hidden when there is nothing to show.

- **It needs a Steam Web API key** (Settings → Steam → Owned and Family games). Friends whose **Game details** are private, and friends whose list can't be read, are simply missing: nothing marks them.
- **Only Steam games** have it, not Windows games added through Lattis.
- **What's contacted, and when:** `api.steampowered.com` with your key, once a day starting 10 seconds after the window appears and on **Sync now**, one request a second at most (about a minute for 50 friends), plus Steam's picture servers for friends' pictures. Opening a game's page sends nothing; the panel reads what was fetched. While it is open, who is playing now is asked for once a minute at most. The friends' play is kept in the cache folder, never in a backup.
- **Turning it off:** `friends_activity = false` in the `[steam]` section of `settings.toml` stops the fetch and hides the panel, chip and row. Each group (**Friends playing now**, **Friends who played recently**, **Friends who played previously**) has a tick on Settings → Game page and in the panel's right-click menu; with all three off the panel is hidden. **Friends** under Panels on the same page hides the whole panel.
- **A Friends chip** ("Friends, 13 play") and **info row** count the friends who played the game, whatever groups the panel shows. They are **off by default**: tick **Friends who play** in the chips' or the info panel's right-click menu (or Settings → Game page). They are hidden when no friend played it.

## Friends and your status

The rail and the toolbar each show a Steam friends button (the toolbar is off by default; see [Getting started](getting-started.md)). It appears once Lattis finds Steam, and it's ticked by default: right-click the rail's empty space or the toolbar to untick it, or drag it to reorder it like the other buttons.

- **The picture and the dot:** the button shows your Steam profile picture at its full size, with a ring around it under the mouse and a small dot at its bottom right: green for Online, amber for Away, a hollow ring for Invisible. The picture is the one Steam keeps on this computer, so Lattis needs no sign-in or network. Without that file the button shows a two-person icon instead. Steam may only refresh the picture when it starts, so a new one may not show until Steam restarts.
- **The popup:** click the button for **Online**, **Away** and **Invisible** (the current one is checked) and **Open friends list**. Choosing a status sets it in Steam; the check and the dot move once Steam has saved it, a second or so later, so they always show what Steam says. Busy isn't offered, because Steam doesn't accept it from other programs.
- **Changes made in Steam** show too: set your status there and the dot follows.
- **While Steam is closed** there's no dot, as Steam keeps the last status in its files, and the three statuses are greyed out. **Open friends list** starts Steam. The tooltip says "Steam friends" and, while Steam runs, your status ("Steam friends: Away").
- **Looks:** the picture's size and hover ring are the `status_avatar_*` settings of `[rail]` and `[toolbar]`, one pair for each button. The dot's size, its ring and its colors are the other `status_*` settings of `[toolbar]` (Customize → Toolbar), and both buttons use them.

## Friend messages

When a Steam friend writes to you and you haven't read it, the [notification center](notifications.md) lists them under **Messages**, and the bell counts them. Click a row to open that chat in Steam. Lattis only reads: it can't reply, doesn't mark anything read and never sends a message.

- **It needs the sign-in** (Settings → Steam → Owned and Family games → **Sign in with Steam**). A Web API key alone isn't enough, and without a sign-in nothing is asked and nothing is shown.
- **What's contacted, and when:** `api.steampowered.com`, with the sign-in's token, every 30 seconds while a Lattis window has focus and once a minute otherwise (the first time 10 seconds after the window appears, and again when you come back to Lattis, at most every 10 seconds), one request each; a friend's newest message is read once more for the text. A sender your friends list doesn't know (no Web API key, or someone who isn't a friend) is looked up by name and picture in one more request, then remembered in a cache file (names and pictures only, never messages, and not part of a backup) and asked again only after a week; the same request, repeated at every check while they have unread messages, also asks whether they are online or playing, for the dot on their picture (kept only while Lattis runs). Signing in with the QR code is enough; no Web API key is needed for names. After a failure it waits longer (a minute, two, then five). It uses an unofficial Steam endpoint that Steam can change.
- **The text** shows only on your screen, is never logged and is never written to a file. Turn off **Show message text** and rows only say how many new messages there are.
- **Turning it off:** Settings → Steam → **Friend messages** (`friend_messages = false` in the `[steam]` section of `settings.toml`) stops the polling and empties the list; **Show message text** is `message_text`.

## Launching and play time

**Launch** starts the game through Steam, without opening Steam's window. **Open in Steam** shows the game's page in Steam.

**Play time and last played are Steam's**, including sessions started from Steam itself and games borrowed through Family Sharing. They update a moment after the game closes. They can't be edited in Lattis.

A game started from Steam rather than from Lattis doesn't show as running.

After **Launch**, the game shows as running while Steam starts it, for up to a minute and a half. If Steam doesn't start it, for example because a family member is playing a game you borrowed, click **Close** to stop waiting.

**Steam properties**, in a game's right-click menu, opens the game's Properties window in Steam, where its Betas, Launch options, DLC, Language and Updates are. Its Local Files tab has Steam's own Verify integrity of game files. It starts Steam if it isn't running, and with no Steam window open Steam shows its main window beside it.

**Uninstall**, in an installed game's Properties or its right-click menu, hands off to Steam, which asks and removes the files. It is also there while a first install is downloading or paused, where it cancels the download, as in Steam. Lattis never deletes a Steam game's files itself.

## Launch options and Proton version

A Steam game's Properties have a Run card on the Launch tab:

- **Proton version:** "Steam's default" or any installed compatibility tool: Valve's Protons and ones like GE-Proton in `compatibilitytools.d`.
- **Presets:** a check box per preset. Checking one adds it to the launch options; unchecking takes it back out.
- **Launch options:** the same text as in Steam's Properties, like `mangohud %command%`. Typing a preset's part by hand checks its box.

### Changes wait for Steam to close

Steam rewrites its settings when it exits, so it would undo any change made while it runs. Lattis only writes to Steam while Steam is closed:

- **Steam closed:** your change goes into Steam as soon as you save.
- **Steam running:** the change waits. The game's settings button gets a badge, the Launch card says "Waiting for Steam to close to apply this", and the [notification center](notifications.md) names the games waiting under Needs you. A mod manager whose changes wait is listed there too. **Show** goes to the game (to Settings → Mod managers for a manager), or lists them when there are several. It's applied when Steam next closes. A Steam game that isn't installed isn't listed there: Steam only uses its launch options and Proton version to start it, so there is no need to close Steam for it. Its change still waits (its badge and Launch card say so) and is written the next time Steam closes, and the game joins the list if you install it before then.
- **Close Steam and apply** (on the Launch card, Settings → Steam, the notification center's **Close Steam**, or "Apply N Steam changes" in the app menu) closes Steam, writes the changes and starts Steam again.
- **Undo** in the notification center, or per game on Settings → Steam, drops the waiting changes and keeps what Steam has. With more than one game waiting, that Undo lists them, ticked, so you can untick the ones to keep.
- **Launching a game with a change waiting** while Steam runs asks: "Restart Steam and launch", "Launch with the old options", or Cancel.

**Changes made in Steam** come into Lattis within a moment. If the same game's value was changed in both before they met, Steam's wins.

Lattis changes only the values you edited in Steam's files, and keeps a copy of each file the first time it writes it, in `~/.local/state/lattis/steam-backup/`.

## Mod managers

Settings → **Add existing shortcuts** leaves out the Steam entries of your [mod managers](mod-managers.md), and offers **Add as mod manager** on a Windows program's row.

## Presets

Three presets are built in:

| Preset | Adds |
|---|---|
| MangoHud | `mangohud` before `%command%` (the performance overlay) |
| GameMode | `gamemoderun` before `%command%` |
| Wayland | `PROTON_ENABLE_WAYLAND=1` (GE-Proton only) |

Which presets a new game starts with depends on its platform, because you may want MangoHud on Steam games and off for Epic ones. There are four sets of ticks, each a check box per preset under **Launch presets**:

| Set | Where | New games it covers |
|---|---|---|
| Steam | Settings → Steam | Steam games, as they're imported (the setup guide's Steam step offers the same) |
| Proton | Settings → Proton | Proton games you add ([Windows games](windows-games.md#presets-for-new-games)) |
| Epic | Settings → Heroic | Epic games, when first seen installed ([Epic games](heroic.md#presets-for-new-games)) |
| Linux | Settings → Launch presets, **New Linux games** | Linux programs, AppImages and Flatpak games |

Nothing was ticked before you chose, and games already in the library keep their own presets. If you used Lattis before the sets were separate, your Proton and Linux ticks start as a copy of Steam's, and the first time you change one on its own page it becomes yours. The Epic set starts empty.

### The Launch presets page

The presets themselves are managed in one place, Settings → **Launch presets** (the Steam, Proton and Heroic pages end in **Manage presets ›**, which opens it). It lists every preset with what it adds, a **yours** mark on your own, and under each description a chip per platform that has games, like **Steam 2 of 8** or **Epic none**. Click a chip for the games of that platform: a search box, a check box per game that turns the preset on or off for it at once, and **Turn on in all** and **Turn off in all** at the foot. Steam and Epic changes wait for Steam or Heroic to close, like any other (see above and [Epic games](heroic.md#changes-wait-for-heroic-to-close)).

Each row's **•••** menu has **Edit…**, and **Delete…** for your own preset or **Back to the built-in version** for a built-in one you changed. Presets are shared by every platform, so editing or deleting one changes it in every game that has it on, and deleting one also unticks it everywhere. **New preset** at the foot of the list adds your own, and **New Linux games** below it has the Linux set's ticks.

### Your own presets

**New preset** at the bottom of the Launch presets page asks for a name, an optional **Description** (shown under it in the list, like the built-in presets' notes) and any of **Environment variables** (one `NAME=value` per line), **Wrapper** (a command before the game) and **Arguments** (after it), and shows the launch options a game would get. **Create** needs a name no other preset has and at least one of the three. It's written to `settings.toml`, so everything below also works by hand. A preset has a name, an optional `note` (its description) and any of `env` (variables), `wrapper` (a command before `%command%`) and `args` (after it):

```toml
[presets.gamescope]
name = "Gamescope"
wrapper = ["gamescope", "-f", "--"]

[presets.hdr]
name = "HDR"
env = { PROTON_ENABLE_HDR = "1", DXVK_HDR = "1" }
```

Edit the file and they show up as check boxes in every Steam, Proton, Linux and Epic game's Properties (for an Epic game they go into [Heroic's settings](heroic.md#properties)). They used to be `[steam.presets.<id>]`, which Lattis still reads; `[presets.<id>]` wins when both name the same preset.

## Restoring on another computer

Steam itself isn't part of a Lattis backup, but your Steam games are: their tags, art and launch options. After restoring, games Steam hasn't installed yet show as not installed, with Install. Their launch options and Proton versions are written into Steam again the next time it's closed.
