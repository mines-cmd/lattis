# Adding and editing games

Most games come in by themselves: ROMs from your [ROM folders](emulators.md#rom-folders), installed [Steam games](steam.md), and [Epic games through Heroic](heroic.md). The **+** button adds anything else.

## Adding a game with +

Click **+** at the bottom of the rail (Ctrl+N), or "Add a game" in an empty library. With Flatpak apps or AppImages on the computer, a list of them opens first; with none, **+** goes straight to the file picker.

### Installed apps

- **Games** lists the apps that your system counts as games (emulators aside), and AppImages that have no menu entry, since nothing says what they are. **All apps** lists everything found; the number at the right says how many each holds. When no app counts as a game, the list opens on All apps.
- Each row has the app's name and, under it, its Flatpak id or the AppImage's file. The search matches both.
- Click an app, or press Enter on it, and the Add a game form opens with its title and icon filled in. An app marked **In your library** isn't added twice: its game is selected.
- Without the mouse: type to search, Up and Down move, Enter picks the highlighted row, Ctrl+Tab switches between Games and All apps, and Escape clears the search, then closes.

AppImages are found through their menu entries and in `~/Applications` and `~/AppImages`. None of them is run to make the list. Games installed from your distribution's packages aren't listed, and neither is Lattis itself. A Flatpak picked here becomes a [Flatpak game](linux-games.md#flatpak-games).

### Choosing a file

**Choose a file…** (Ctrl+O) opens the file picker. What the file becomes depends on what it is:

- **A ROM** becomes a game on the platform whose emulators run it. When several could (an `.iso` can be PS2, GameCube or PSP), the first in rail order is picked, and you can choose another. The older systems (NES, SNES, Game Boy, Game Boy Color, Genesis, Master System, Game Gear, Dreamcast) work the same way, and so does Arcade, where a game is MAME's zip named as MAME knows it (`sf2.zip`); BIOS zips like `neogeo.zip` are skipped. See [ROM folders](emulators.md#rom-folders). The file stays where it is; nothing is copied or moved.
- **A Windows program** (`.exe`) becomes a Proton game, run through Steam or, without it, through umu-launcher. See [Windows games](windows-games.md). A file that looks like an installer asks whether to [install the game](windows-games.md#installing-from-an-installer) from it.
- **A Linux program** (a script, a program or an AppImage) becomes a Linux game. See [Linux games](linux-games.md).
- **A Flatpak's launcher script** (in Flatpak's `exports/bin` folder) becomes that app's [Flatpak game](linux-games.md#flatpak-games).

Before adding, a dialog shows what Lattis worked out: the title (cleaned up from the file name), the platform, and room for art, tags and the rest. **Get the title right before adding**: the game's id is made from it and never changes (the title itself can change later, the id stays). "Look up in IGDB" can fill in the rest (see [Game info and art](game-info.md)).

A file that's already in the library isn't added twice: its game is selected instead.

## Properties

The gear button on a game's page (Alt+Return), or **Properties** in its right-click menu, opens its settings. A list of tabs on the left has a page for each job, and one **Save** and **Cancel** at the bottom cover all of them. A dot on a tab means it holds changes you haven't saved. Ctrl+Tab and Ctrl+Shift+Tab step through the tabs, and so do the up and down arrows while the list has focus. It opens on General (or on the tab a button asked for), not on the one you used last.

**General**

- **About:** title, description, release year, rating (in half stars; hovering the stars shows faintly the rating a click would set, and double-clicking them clears it, which hovering the Rating name reminds you of) and favorite.
- **Details:** the status (Backlog, Playing, Finished, Completed, Dropped), and play time and last played for games whose play time Lattis records.
- **Tags:** see [Tags](#tags) below.

**Images**

- **Images:** the hero (the wide image at the top of the page), the cover, the logo and the icon, each with **Choose** and a remove button. **Browse SteamGridDB** picks them from SteamGridDB.
- **Media folders:** for every game. The field says what the game page shows ("Steam's", "Emulator's", "Steam's + 2 folders", "Emulator's + 2 folders", "None"); an emulated game's own screenshots are the emulator's, and its folders (one just for that game, say) are added to them; **Edit** opens a list with Steam's own clips and screenshots at the top (Steam and Windows games in Steam) and your folders under it, each with a button that opens it and ×. **Add folder** picks another, for OBS recordings or a screenshot tool's folder. Every picture and video in them, subfolders included, shows in the game's Media row and the Gallery (see [Steam](steam.md#clips-and-screenshots)). A folder that isn't there (an unplugged drive) is dimmed with "Not found". Changes are saved with the rest, and Cancel drops them.

**Launch**

- **Install:** for a ROM game, its platform and ROM; for Steam, Windows and Linux games, their install location, program and start folder; for an Epic game, its install location and **Open Heroic**; for a [Flatpak game](linux-games.md#flatpak-games), only its **App id**.
  Click one of these boxes to type or paste its path instead of picking it (Enter or clicking elsewhere keeps it, Esc puts back what was there). The prefix box of a Windows game can be typed in too. A box can be typed in only where it can be changed: a ROM that has **Change** or **Locate**, and the install location of a Windows or Linux game. A path that can't be used stays in the box with the reason under it, and **Save** waits until it is fixed or put back.
- **Run:** for a ROM game, its emulator and launch arguments; for Steam, Windows and Linux games, the Proton version, presets and launch options.

**Saves** (**Saves & mods** for Steam, Epic, Windows and Linux games, which can have [mod managers](mod-managers.md))

- **Save locations:** where the game's saves are. Lattis finds them from the saves list, Epic, or the emulator (they're listed under the match, see [Save backups](backups.md#automatic-save-backups)); **Add** adds a folder it misses, such as a game that keeps its saves in its own folder, and × removes one you added. Click one you added to type another path over it. Backups take every location, and **Open save folder** opens one you added, else (for a Steam or Windows game) the first found. With neither, it opens the ROM's folder for an emulator that saves next to its ROMs (melonDS, mGBA), the emulator's own save folder, or the Windows user folder in a Steam or Windows game's Wine prefix (`drive_c/users/steamuser` in one Proton made). Linux and Epic games have no such folder to fall back on, so they have **Open save folder** only once a location you added is on disk, even when Lattis found their saves.
- The rest of the tab is for [backups](backups.md#automatic-save-backups) and [mod managers](mod-managers.md).

**Copies** (not while adding a game)

For a game you have from two sources, such as a Steam game and a Proton shortcut. See [The same game from two sources](playing.md#the-same-game-from-two-sources).

- **Linked copies:** one row per copy, this one first and marked with a bar at its left: its cover, its title (with a **Main** tag on the main copy), a line with its platform and state (This copy, Hidden, Not installed), and its own play time and last played. The open-in-new button switches Properties to that copy (it asks first if this one has unsaved changes); it is greyed out on the copy already open. The ⋯ button holds **Make main**, which counts that copy as the main one, and **Unlink this copy**; on the main copy it reads **Unlink all**, since the others point at it. A line under **Linked copies** says what linking does, or, once linked, what the Main copy is for. A suggested copy says **will be Main** or **this copy stays Main** before you link it, and **Link another copy** names the Main copy under its list once you tick a game. The Steam copy becomes Main; between two copies not from Steam, the one you add does. An existing Main stays.
- Below the copies, games with the same title or the same IGDB entry, each with **Link**. **Link another copy…** searches every other game, for copies with a different title; tick as many as you like and press **Link**. A game already linked to a third copy can't be linked until it is unlinked from it.
- Under the card, the combined play time and last played.

Link changes wait for **Save** like the rest: a copy to be linked says **New**, one to be unlinked is dimmed and says "Unlinks when you save" (**Keep it linked** in its ⋯ menu brings it back), and the tab gets a dot. One Undo reverts everything Save wrote here.

Adding a game (the + button) has no tabs: the General, Launch and Images pages show together, as one form. The art is at the bottom.

**Save** (or Enter in a one-line field) writes what you changed. **Cancel**, Escape or the ✕ throws everything away, art included. When something isn't saved (a tab shows its dot, or, in Add a game, any field differs from the empty form), they ask **Discard your changes?** first: **Keep editing** returns to the dialog, **Discard and close** drops it. With nothing changed they close at once.

**Launch arguments** for a ROM game go after the emulator's own arguments, shown under the field. Quote an argument that has spaces: `--mod "Farewell Map"`.

**Locate** appears when a game's file is missing: point it at the file, wherever it is now. If that file had already shown up as a separate game (a renamed ROM), the two are merged: play time is added together, and favorites, tags and art are kept.

## The logo on the game's page

Logos come in all shapes, so each game's logo can be sized and placed on its own. A logo's empty transparent border is trimmed off, so it sits where you put it: when you set it, when it's copied from Steam, and in the background for logos already in your library or copied into its folder by hand. Right-click the logo (or the title, when there's no logo) on the game's page:

- **Adjust logo** frames the logo. Drag it anywhere on the art: its edges snap to the margins and its middle to the center lines, with a line showing where (hold Shift to place it freely). Drag the corner handle to make it bigger or smaller. The arrow keys nudge it 1 pixel (Shift: 10), Enter or a click outside finishes, and Esc puts everything back as it was when you started. The logo stays inside the art, and keeps its distance from its nearest edges when the window is wider.
- **Behind logo** is what keeps the logo readable on bright art, for this game. **Theme default** follows your theme; **Gradient** is a dark gradient, **Shadow** a soft shadow that follows the logo's outline, and **None** turns it off. Each shows even if the theme has it off. **Side** picks where a gradient goes: Auto (above or below the logo), Top, Bottom, Left, Right, or Full for an even dim over the whole art. **Strength** makes it fainter or stronger as you drag, and the art changes while you do; 0% shows nothing. **Reset to theme** clears all three. The menu stays open while you try them.
- Nine positions (top left, top center, center right, bottom left…) put the logo exactly there; the current one is ticked unless you've moved the logo away from it.
- **Reset size** and **Reset position** go back to the theme's.

## Tags

Tags are your own labels, each with a color, for grouping games any way you like and filtering by them.

- In a game's Properties, its tags are filled chips with ×, with an **Add tag** chip at the end. It opens a list of your other tags with a search box: click one to add it. Whatever you type that no tag is called also shows as **Create "…"**; click it, or press Enter, to add it as a new tag.
- To tag many games at once, select them in the list and use the Tags submenu of the right-click menu (see [Finding games](finding-games.md#selecting-several-games)).
- Click a tag's color to change it for every game.
- Click a tag under a game's description to filter the list by it, as the filter panel does; click it again to stop.
- **Settings → Library** lists every tag with how many games have it, in one Tags card. Type a name and press **Add tag** (the swatch beside it picks the new tag's color), or recolor a tag with its swatch. The rename and delete buttons are faint until the pointer is over the row (renaming updates every game). A tag a game has but your list doesn't shows a small **Unlisted** label.
- **A new library starts with 24 tags**, each narrow enough to be worth filtering by: Metroidvania, Roguelike, Soulslike, Deckbuilder, Shoot 'em up, JRPG, Immersive sim, Platformer, Fighting, Racing, Sports, Puzzle, Beat 'em up, RTS, Turn-based strategy, Tactics, Visual novel, Point-and-click, Horror, Stealth, Survival, Open world, Co-op and Split screen. They're ordinary tags: rename or delete any of them. **Add default tags**, at the foot of the Tags card on Settings → Library, brings back the ones you don't have (the text beside it says how many are missing).
- **Suggest from IGDB**, at the foot of the same card, finds the tags that fit each of your games. You review them before anything is added. See [Game info and art](game-info.md#tags-from-igdb).
- Tag names are case-sensitive: `RPG` and `rpg` are two tags.

Tag colors come from the theme's tag palette, in the **Tag colors** card on Settings → Library: click a swatch to edit it, right-click to move it. Each theme keeps its own.

## Hiding games

**Hide** (in a game's right-click menu or its Properties) takes a game out of the list. Its play time, tags and art are kept, and a scan or Steam won't bring it back. Hiding from the right-click menu happens at once, with Undo in the message that follows. The same goes for saving a game's Properties, deleting a game, deleting a tag on Settings → Library and moving a platform: the message offers **Undo** for 15 seconds (or press Ctrl+Z while it shows, and again for the change before). If a newer change touched the same game, undo that one first. A deleted game's art and play history are kept until the Undo runs out. A Save that picks a new ROM or program can't be undone, and says so.

- Hidden games are listed on Settings → Library, in the **Hidden and removed games** card (the **Hidden** side), with **Unhide**.
- The filter panel's **Hidden games** button shows them in the list too, dimmed with an eye icon. They launch like any other game.

Every game can also be **removed** from Lattis for good, and most can be **uninstalled**. See [Hiding, removing and uninstalling games](removing-games.md).
