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

- **Needs you:** Steam or Heroic waiting to close so their changes can be written (**Close Steam**, **Close Heroic**, and **Show** for the list of games), a library opened read-only, and each serious problem (**Open file** when the problem names one). The number on the bell counts these. The same notices also show right of the toolbar, because they block something; [Steam](steam.md) and [Heroic](heroic.md) say more.
- **Updates:** the Lattis update first, as a card ("Lattis 1.4.0", "You have 1.3.2") with **What's new**, **Skip this version** and **Update**; it shows the download's progress, then "Restart now". Then the emulators, games and mod managers Lattis installed that have an update: one row for a single update, one "N updates" row from two on, which opens to list them. **Update all** updates every waiting one, one after another. Each row shows its progress, then "Updated to <version>", and folds into Recent. Point at a row for its ⋯ menu: **What's new in <version>**, **Go to <name>**, and **Hide until a newer version** (the same skip as **Skip this version**; Settings → General and About list it so you can bring it back).
- **Set aside by imports:** one row for each [Import](backups.md#restoring) that moved folders aside ("3 folders set aside", then the date, the size and what they hold). **Show** opens the folder, **Delete** moves it to the trash (after asking), and the cross hides the row. The folders stay until you delete them, and Settings → Library's Backup card lists them either way.
- **Problems:** the problems that don't stop anything (a line Lattis ignored in a file, say) as one row, "12 problems", with **Show** opening the full list. [Your data folder](data-folder.md#problems) says which problems are serious.
- **All caught up:** with nothing under Needs you, Updates and Set aside by imports, a tile says so and when Lattis last looked for updates, with **Check for updates**.
- **Recent:** things that finished, newest first, faded until you point at them: an update done (Lattis too, once it has restarted), an update or install that failed (with the reason), Steam or Heroic changes written, a save backup made, an Import's folders deleted. Lattis keeps the last 20 for 24 hours, across restarts. The cross on a row removes it, **Clear** removes all, and a time ("2 min ago") sits at the right. Recent never marks the bell.

## Release notes

The notes of an update open in a window, not in the center (which is too narrow for their pictures); the center closes while it is open.

- **What's new** on the Lattis card opens the Lattis update window (**Update**, **Skip this version**, **Later**, **Open release page**; **Restart now** once it is downloaded).
- A click on a single update's row, or **What's new in <version>** in its menu, opens that update with its notes. **Update** there starts it and brings the center back, where the row shows its progress.
- **What's new** beside **Update all** opens every waiting update in one window: each has **Skip this version**, **Update**, and an arrow to read its notes ("No release notes for this version." when there are none). **Later** closes it; **Update all** starts them all.
- A "Updated …" row in Recent opens the same notes to read, with **Open release page** and **Close**.

An update without notes isn't clickable, and its menu has no **What's new**.

## Making it yours

The bell's badge, its swing and every size, color and timing of the center are in the theme: see [The notification bell](customize-main-window.md#the-notification-bell-notifications).
