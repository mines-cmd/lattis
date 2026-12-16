# Hiding, removing and uninstalling games

Three things take a game out of your way, and each goes a different distance. **Hide** only tidies the list. **Remove** makes Lattis forget the game, and keeps it from coming back. **Uninstall** deletes the game's files from your PC. They are in the same two places for every game, with the same words: the game's right-click menu, and the footer of its Properties.

## Hide

**Hide** takes a game out of the list and keeps everything: its play time, tags, art and the game itself. A scan or a Steam sync doesn't bring it back. Use it for a game you may want again, or one you only want out of sight.

In the right-click menu it happens at once, and the message that follows has **Undo**. In Properties it asks first ("It leaves your list. Unhide it in Settings → Library."). To get a game back, use **Unhide** (the same menu item, on a hidden game), or find it on the **Hidden** side of the Hidden and removed games card on Settings → Library and press **Unhide** there. The filter panel's **Hidden games** button shows hidden games in the list too, dimmed with an eye icon; they launch like any other game.

## Remove

**Remove from Lattis** (in the menu; **Remove** in Properties) deletes everything Lattis knows about the game: its description, tags, play time, art and the rest. It never touches the game's own files: the ROM, the install folder and the Wine prefix stay where they are. The dialog says so, with a line for the platform:

- **Steam:** Steam keeps your play time and achievements. Sync won't add the game back.
- **Epic:** Epic keeps your play time. Sync won't add the game back.
- **A ROM game:** your ROM file stays. Scans skip it from now on.
- **Windows, Linux and Flatpak games, and games you added by hand:** your game files stay.

What keeps a removed game from coming back depends on where it came from. A scan skips a ROM by the path of its file, so another file put at the same path is skipped too. A sync skips a Steam or Epic game by its store id. A game you added yourself (a Windows program, a Linux program, a Flatpak) was never found by anything, so it has nothing to keep away: removing it only forgets it.

### Undoing a removal

The message after a removal has **Undo** for 15 seconds, or press Ctrl+Z while it shows. After that, the game is on the **Removed** side of the Hidden and removed games card in Settings → Library (the toggle at the top switches between the two, each with its count), which lists every ROM and store game you removed, by its title. After five rows, **Show N more** unfolds the rest. **Put back** takes a game off the list. A ROM is found again by the next scan, and a Steam or Epic game by the next sync. It returns as a new game, without its old play time, tags or art, so put it back soon after a mistake and use Undo for the rest.

The list has no row for a game you added by hand; those can't be put back, but adding the same file again works.

## Uninstall

**Uninstall** deletes the game's files. It is the only one of the three that does, and it can't be undone, although what it deletes goes to the trash where the folder allows it. What it offers depends on the platform:

- **Steam** hands off to Steam, which asks you and deletes the files itself. The game stays in your list as not installed. Lattis never deletes a Steam game's files. See [Steam games](steam.md).
- **Epic** runs Heroic's own copy of Legendary. See [Epic games through Heroic](heroic.md).
- **Windows games** (Proton) ask what to delete: the install folder, the Wine prefix with its saves, and the Steam shortcut. See [Windows games](windows-games.md#uninstalling).
- **Linux games** delete the install folder, or only the AppImage; a **Flatpak** game removes the app. A Flatpak installed only for the whole system has no Uninstall. See [Linux games](linux-games.md#uninstalling).
- **ROM games** move the ROM file to the trash. The dialog shows its file name and size. With no trash on that drive, it says so and offers to delete the file for good.
- **Games you added by hand** have no Uninstall, since Lattis doesn't know which files they use. Use Remove.

Every Uninstall dialog ends with **Also remove it from Lattis**. Tick it and the button reads **Uninstall and remove**: once the files are gone, the game is removed as above, so a scan or sync doesn't bring it back. Without the tick, the game stays in your list as not installed, with its play time, tags and art. If deleting the files fails, the game stays either way.

Steam is the exception to that last sentence. Steam asks you to confirm in its own window, and Lattis can't see your answer. With the tick, Lattis removes the game as soon as Steam has been asked. If you then cancel in Steam, the game stays installed in Steam but is gone from Lattis. Put it back from Removed games, or leave the tick off for Steam games and remove them afterwards.

## In Properties

The footer of a game's Properties has **Hide** (or **Unhide**) and a danger button **Remove**. Where the game has files Lattis can uninstall, the button has a chevron that opens two items: **Remove from Lattis** ("keeps the game files") and **Uninstall** ("deletes the game files"). A game with nothing to uninstall has a plain **Remove**. **Cancel** and **Save** stay at the right.

## Deleting a game's file by hand

Deleting a ROM's file in your file manager doesn't remove its game: it stays as "ROM not found", so a drive that isn't plugged in doesn't empty your library. Remove the game in Lattis. A scan then skips that path. If the file comes back under a new name, it is a new game, and the old entry can be removed the same way.
