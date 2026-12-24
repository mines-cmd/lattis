# Sync play history between devices

If you play Steam games on more than one computer, each with Lattis, Steam already adds up the play time: the total on every computer is Steam's. What Steam doesn't say is *when* you played and on *which* computer. Sync fills that in: a session played on your laptop shows in your main PC's [play history](playing.md#play-history) as "on <laptop's name>", with its real times.

## What it covers

- **Steam games only.** A game has the same ID on every computer, so sessions can be matched. Other games' play history stays on the computer it was played on.
- **Play history only.** No saves, art, settings or library changes. For those, see [Backups](backups.md).
- **Totals stay Steam's.** A synced session explains part of the play time Steam already counted; it is never added on top, so nothing counts twice. A Steam game's play time is the same with sync on or off.

## What it needs

- **A folder your computers share.** Lattis doesn't connect to your other computers itself: it reads and writes files in a folder that a sync tool you already use keeps the same on all of them, such as Syncthing, Nextcloud, MEGA or a network share. The sync must be two-way: each computer writes its own files and reads the others', so a one-way backup of the folder won't work.
- **Lattis on each computer,** with the same folder chosen. Steam's own client must also be running on the computer you're looking at, or start later, to bring in the play from the other one.
- **Lattis running on the other computer while you play,** for exact sessions. If it was closed, you still get the play, but as one entry for the whole gap (a session in the history marked as merged) instead of one session each.

## Turning it on

1. Open Settings → Library → **Sync with other devices** and turn on **Sync play history**.
2. Choose the shared folder under **Folder** (the picker opens by itself the first time; you can also type the path). Lattis makes a `lattis-sync` folder inside it.
3. Optionally change **This device's name**. It starts as the computer's host name, and is what the other computers show after "on". Renaming relabels all of this computer's sessions.
4. Do the same on your other computers.

**Other devices** lists the computers found in the folder and when each last updated it. Two computers with the same name are told apart as "name" and "name (2)", and the card suggests renaming one.

Turning **Sync play history** off stops writing and reading; the files stay in the folder, and Lattis remembers the folder for when you turn it on again. Only play from the day you first chose a folder is shared; older history stays on the computer that has it.

## How it looks

In a game's play history, a session from another computer has "on <name>" after its time. This computer's sessions have no label. The game page's play history fields and the [statistics](playing.md#play-statistics) count every session shown.

Play shows up on the other computer after Steam there learns of it: about 20 seconds after the game closes while Steam is running, or within seconds of Steam's next start. Lattis then matches the session in the shared folder to Steam's new minutes. If the folder hasn't arrived yet, the session shows when it does; if Steam hasn't caught up, the session shows anyway, and the "Before history" line shrinks to match (it never goes below zero).

## Deleting a session from another computer

**Delete session** works on a session from another computer like on any other, with an **Undo**. It hides the session on every computer, the one that played it included, and doesn't change Steam's play time. The other computer's files are never touched: the deletion is recorded in this computer's own folder.
