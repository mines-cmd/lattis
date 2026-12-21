# The notification center

Everything that needs you, or could use a look, is in one place: the bell. A number on it means something needs you; a small dot means nothing does, but an update is waiting or an [Import](backups.md) left folders to tidy up. With neither, the bell is plain. Point at it and the tooltip says which ("Notifications: 2 need you, 5 updates, 1 import to tidy up", or "Notifications: All caught up"). When something new needs you, the bell swings once (not with **Reduce motion** on).

Click the bell, or press **F6** (it opens and closes the center from anywhere, and you can change the key on Settings → Keyboard), and the notification center opens under or beside it. **Esc** or a click outside closes it.

The center shows what is true now, not a mailbox. A row is there while its cause is, and goes when the cause does: close Steam and its row folds away; fix a file and its problem is gone. There is nothing to mark as read, and no "clear all" for the rows. Only **Recent**, at the bottom, is a history.

## Where the bell goes

The bell is one button, in one place. Settings → General → **Notifications** picks it:

- **Automatic** (the default): the toolbar if it is on, else the rail, else the logo menu.
- **Toolbar**, **Rail**: that button row.
- **Logo menu**: the logo carries the badge, and the [app menu](getting-started.md#the-window) starts with **Notifications** (with the same badge), which opens the center under the logo.

If the place you chose is off (the toolbar hidden, or the bell turned off in its button list), the bell goes to the next place that is on, and a line under the setting says so ("The toolbar is off, so the bell is in the rail for now."). It is never lost: the logo menu is always there. The bell is also a button in the toolbar's and the rail's lists in Settings → General, so you can move it among the others or hide it; it shows in one place only.

## What's in it

The header has the title, **Check for updates** (the icon spins while it looks) and a button for the Notifications setting. Each section shows only when it has something.

- **Needs you:** a card for each thing that blocks something, tinted with its icon's color, with its buttons at the right. "Close Steam to apply changes" (or Heroic) lists the games waiting, with **Show** (the game, or a list to pick from) and **Close Steam** / **Close Heroic**. "Library opened read-only" says a newer Lattis saved the library and changes here won't be saved (point at it for the full reason), with **Update Lattis** while an update is waiting. A file that can't be read is a red card: "<file name> can't be read", the folder, the line and what is wrong under it, and **Open file**. The number on the bell counts these. The same notices also show right of the toolbar, because they block something; [Steam](steam.md) and [Heroic](heroic.md) say more.
- **Updates:** the heading has **Release notes** (the notes of every waiting update) and **Update all** (updates every waiting one, one after another). The Lattis update comes first, as a card ("Lattis 1.4.0", "You have 1.3.2") with **Update** (**Update all** does it last, after the others); it shows the download's progress, then "Restart now". Point at it, or Tab to it, for its ⋯ menu: **Open on GitHub** (the release's page), **Skip this version** (it comes back with a newer one) and **Update settings…**. Then the emulators, games and mod managers Lattis installed that have an update: one row for a single update, one "N updates" row from two on, which opens to list them. Each row shows the icon of what it updates (a gamepad when it has none, a puzzle piece for a mod manager). Each row shows its progress, then "Updated to <version>", and folds into Recent. Point at a row, or Tab to it, for its ⋯ menu: **Release notes for <version>**, **Open on GitHub** (or the site that hosts its releases; **Open release page** for one Lattis doesn't know), **Go to <name>**, and **Skip this version** (until a newer one is out; Settings → General and About list it so you can bring it back).
- **Also:** what is worth a look but blocks nothing. One row for each [Import](backups.md#restoring) that kept folders aside ("3 folders kept from an import", then when it was and how much it holds): **Show** opens the folder; point at the row, or Tab to it, for its ⋯ menu: **Hide this notice** and **Delete…**, which moves the folders to the trash (after asking). The folders stay until you delete them, and Settings → Library's Backup card lists them either way. And the problems that don't stop anything (a line Lattis ignored in a file, say) as one row, "12 lines skipped · Nothing is blocked": click it to open the full list. [Your data folder](data-folder.md#problems) says which problems are serious.
- **All caught up:** with nothing under Needs you, Updates and Also's imports, a tile says so and when Lattis last looked for updates, with **Check for updates**. The check button in the header says the same in its tooltip.
- **Recent:** things that finished, newest first: an update done (Lattis too, once it has restarted), an update or install that failed (with the reason), Steam or Heroic changes written, a save backup made, an Import's folders deleted. Lattis keeps the last 20 for 24 hours, across restarts. A time ("2 min ago") sits at the right; point at a row and the time moves over for the cross that removes it. **Clear**, beside the heading, removes all. Recent never marks the bell.

## Release notes

The notes of an update open in a window, not in the center (which is too narrow for their pictures); the center closes while it is open.

- **Release notes** beside **Update all** opens one window, "Release notes", with every waiting update ("3 updates waiting"). While a Lattis update is waiting it has its own section on top: a header tinted like its card in the center, with the logo, "Lattis 1.4.0", "You have 1.3.2 · restarts to finish", the ⋯ menu (**Open on GitHub**, **Skip this version**, **Update settings…**) and **Update** (or the download's progress, **Try again**, **Restart now**, or **Open release page** where Lattis can't replace itself), and under it Lattis's notes. The header stays at the top while you scroll, so **Update** is always in reach. The notes are cut at a fixed height with **Show all · 14 changes** (**Show less** folds them again). Under it, "Other updates" lists the emulators, games and mod managers: each row says what it is, its versions and size, and has **Update** and a ⋯ menu with **Open on GitHub** (or its host), **Skip this version** and **Go to <name>**. Without a Lattis update the list stands alone, with no heading. Click a row to open its notes (one at a time; the first with notes starts open when Lattis has none showing). A row without notes says "no release notes" and doesn't open.
- A click on a single update's row, or **Release notes for <version>** in its menu, opens the same window scrolled to that update, open. Lattis's notes are closed then (**Show notes** opens them), so the update you asked about is what you see. **Update** on it starts it and brings the center back, where the row shows its progress.
- **Later** closes the window. **Update all** (**Update** when there is one thing to do) starts everything waiting in the center, one after another; Lattis comes last, since its update ends in a restart, and the window says "Lattis updates last and asks before it restarts." Lattis downloads, then asks with **Restart now**. With only a Lattis update waiting, the window is just its section.
- A "Updated …" row in Recent opens the same notes to read, with **Open release page** and **Close**.

An update without notes isn't clickable, and its menu has no **Release notes**.

## Making it yours

The bell's badge, its swing and every size, color and timing of the center are in the theme: see [The notification bell](customize-main-window.md#the-notification-bell-notifications).
