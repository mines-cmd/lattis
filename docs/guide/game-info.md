# Game info and art

Lattis can fill in a game's description, release year and rating from [IGDB](https://www.igdb.com), and find its art (hero, cover, logo and icon) on [SteamGridDB](https://www.steamgriddb.com).

Nothing is sent anywhere until you ask, or new games come in. Only titles, platforms and the services' own game ids are sent, never your file names or paths.

## Getting the keys

Both services are free, but each needs your own key. Enter them in Settings → Metadata (or the setup guide's Game info step). Each has a "How to get these" link and a **Test** button.

- **IGDB** belongs to Twitch, so its keys come from a Twitch developer app. Log in at [dev.twitch.tv](https://dev.twitch.tv/console/apps), register an application with any name, OAuth redirect URL `http://localhost` and client type Confidential, then copy its **Client ID** and a new **Client secret**.
- **SteamGridDB**: any SteamGridDB account can make an API key, at [steamgriddb.com/profile/preferences/api](https://www.steamgriddb.com/profile/preferences/api).

The keys are kept in `credentials.toml` in your [data folder](data-folder.md), readable only by you. A library backup includes them unless you uncheck it.

## New games are looked up by themselves

With the keys set, new ROMs from a scan, newly imported Steam games and shortcuts brought in from Steam are looked up as they arrive. A message at the bottom of the window counts the games while this runs and then says how it went, and what it finds is saved when the whole batch is done, so a big import can stay bare for a few minutes. When IGDB has a clear match, the game gets its description, year and rating, and SteamGridDB's top image for each kind of art it's missing. An edition SteamGridDB doesn't list by name gets the base game's art. A game from another store that SteamGridDB has no hero, logo or cover for gets the one on its Steam page, if it has one, and this sends the game's title to Steam's store when the game's Steam app isn't known. Games without a clear match are left as they are, and a message offers **Review**, which opens [Look up missing info](#look-up-missing-info).

The rating is what IGDB's members give the game, out of five stars to a tenth of a star (4.2 fills the fifth star a fifth of the way). A game with few ratings is pulled toward a middling score, and one with fewer than 5 gets none. Critics' scores aren't counted. Your own ratings stay in half stars. A rating from IGDB is marked "from IGDB" beside Rating in the game editor until you change it.

Your tags that fit a matched game are added too, never removed.

Turn this off with **Look up new games** on Settings → Metadata. Games you add with + aren't looked up by themselves, since you may want to fix the title first; use the dialog's "Look up in IGDB".

## Looking up one game

In a game's Properties, or the + dialog, click **Look up in IGDB** beside the title. It searches for the title as it's typed, on the game's platform, so fix a poor title first.

- **A clear match** is the one game whose name is the same as the title once spacing, punctuation, a leading "The", "&" or "and", "vs" or "versus" and Roman or ordinary sequel numbers are ignored (so "TriForce Heroes" finds "Tri Force Heroes" and "Final Fantasy 12" finds "XII"), or a single game that is nearly the same, such as a one-letter typo. Sequel numbers have to agree: "Persona 4" never matches "Persona 5". If IGDB knows nothing under the whole title, it's searched again with run-together words split ("TriForce" as "Tri Force"), then by the part before the first colon. A clear match fills in the fields you haven't touched, each marked "from IGDB". In Add a game, with a SteamGridDB key, it also fills each empty kind of art with SteamGridDB's top image, or Steam's (see [Choosing art](#choosing-art)). The row under the heading names the game it found, with **Not this game?**, **Detailed lookup**, **Choose art** and **Undo lookup**.
- **Several possible matches**: pick the right one from up to five, or **None of these**, or **Not on IGDB** (so bulk lookups skip it from then on).
- **Fields that already had something** are left alone and listed ("Description differs from what you have"), with **Replace these too**.
- **Tags that fit** are added, each with a dot until you keep or remove it.

Nothing is saved until you click Save.

### ProtonDB for other Windows games

When IGDB lists a Steam app ID for the game you matched, a lookup (here, Detailed lookup or Bulk lookup) keeps that ID with a Windows game that isn't from Steam, such as an Epic game, a Proton shortcut or another import. The ProtonDB chip and info row then work for it as they do for Steam games, and the overview's Compatibility card counts it while it's installed. Games you already have get the ID at their next lookup; Bulk lookup fills in a whole library at once. The ID can't be edited by hand: **Not this game?**, Detailed lookup or **Not on IGDB** replaces or clears it, so re-matching fixes a wrong one. A game with no ID has no chip.

### Detailed lookup

For a game IGDB lists under another name or platform: a recomp or a port, a fan translation, a file name far from the real title. **Detailed lookup** searches any name, on the game's platforms, every platform, or one you pick from about 45. It shows up to 50 results, with each one's cover, year, platforms and description. IGDB's search only finds whole words; when it finds nothing, the text is searched for anywhere in the names instead, so part of a word works too. **Use this game** applies it; **Cancel**, the X in the corner or Escape closes it without changes.

When the name you searched isn't the game's title, the title is kept: a Linux recomp named "Dusklight", found as Twilight Princess, keeps "Dusklight" and gets Twilight Princess's year, description and rating. **Replace it too** takes IGDB's title as well.

## Choosing art

In **Add a game**, a looked-up match fills the art you haven't chosen with SteamGridDB's top image for each kind. A cover, hero or logo it has none of (or a game it doesn't know) comes from the game's Steam page, if it has one; this sends the game's title to Steam's store when the game's Steam app isn't known. Meanwhile the row reads **Getting art…** until they arrive, and adding the game before then leaves out the rest. **Undo lookup** removes them, and another match replaces them. Art is never picked for you in a game's Properties. **Browse SteamGridDB** (by the Images heading, on the Images tab) or **Choose art** (after a lookup) opens the art browser: a tab for each kind (hero, cover, logo, icon), with SteamGridDB's images, a Style filter and **Load more**. Pick at most one per tab, then **Use selected**. **Other game** (next to Style) searches SteamGridDB for a different game, such as a remaster, and shows that game's art instead; what you've picked stays picked, and **Back to** the game's own name returns to its art. A game SteamGridDB can't match opens the browser straight into that search, and the game you pick is remembered for it; the Steam tab still shows Steam's art for it. The **Steam** tab (last) shows Steam's own cover, hero and logo for the game, laid out like the Images card in Properties (hero and logo on the left, cover on the right, each with its size beside its name), read from Steam's files on this computer when they are there and from Steam's store for what is missing; when Steam has kept more than one version of an image, the first fills its place and the others sit below under **Alternate**, each tagged with its kind; click any of them to pick it for its kind, as in that kind's tab; the Steam tab shows the dot for it, not that kind's tab. A game imported from Steam uses its own id, so this is also how to put Steam's art back after replacing it. For other games, Lattis finds the game on Steam by the id IGDB lists for it (kept with the game), else by a Steam store search on its title when you open the tab, which needs a clear match; a game Steam has no match or no library art for says so. Other game doesn't change the Steam tab. **Cancel**, the X in the corner or Escape closes it without changes; in Look up missing info, where picks count as you make them, the X closes it like **Done**.

You can also use your own images: click a kind of art's preview to choose any image file. The × in its corner, shown on hover, removes it.

## Look up missing info

**Look up missing info** (Settings → Metadata, the app menu, or Ctrl+Shift+L) fills in many games at once. It lists the games without a description, year, rating or a kind of art, and says what each is missing.

1. **Pick the games.** The sidebar on the left chooses which games are listed, and the list on the right has a box to search titles. Check the games to look up (the box at the top of the list checks or unchecks them all), and click **Look up N**.
2. **Review.** Results come in one game at a time; **Stop** keeps what's come in so far. Click a result's row, or the arrow beside its badge, to fold its details away; **Collapse all** and **Expand all** do it for every result. Apply N counts folded results too.
3. **Apply.** Nothing is written until **Apply N**. Closing the window while Apply is still saving art asks **Stop saving art?** ("The art of N games isn't saved yet"): **Keep working** leaves the window open, **Stop** closes it and the art that hasn't come yet isn't saved. Only empty fields and missing art are filled, so anything you edited meanwhile wins. **Back to the list** returns to the games you picked.

### Picking the games

The sidebar's sections narrow the list, and each choice shows how many games it would list:

- **Missing info | All games** switches between the games missing something and every game (for their tags).
- **Missing** has a box for each of Description, Year, Rating and Art. Uncheck one and games that lack only that aren't listed; its chip in the **Missing** column is dimmed.
- **Platform** lists one platform, or all of them.
- **Tags** opens a list of your tags with a box to search them. Check tags there to list the games that have any of them; the checked ones stay in the sidebar, where a click on one unchecks it.
- **Games not on IGDB** lists the games you've marked as not on IGDB, which are left out otherwise.
- **No data in sources** lists the games again for what's marked as no data (below), which is left out otherwise. Their marked chips in the **Missing** column are struck through.
- **Clear filters**, at the bottom, undoes all of it.

Two options in the bottom bar change what's looked up:

- **Replace existing values** also offers IGDB's description, year and rating where they differ from yours ("Year 2020 was 2018"), unchecked, for you to pick. A rating that already matches IGDB's is offered too (as "same, mark as from IGDB") until it is marked as coming from IGDB. With a SteamGridDB key and Art among what's looked for, SteamGridDB's top image is offered for the kinds of art a game already has as well, also unchecked. The sidebar's Missing section becomes **Look for**, since every game can then get them. Titles are never changed in bulk.
- **Suggest tags** is described [below](#tags-from-igdb).

**No data in IGDB or SteamGridDB.** When a matched game's lookup finds no description, year or rating on IGDB, or no art of a kind on SteamGridDB, its result says so, and Apply marks those as no data: the game stops being listed for them, so a list of missing ratings doesn't keep showing the games IGDB has no rating for. **Mark as no data** in the bottom bar does the same by hand for the checked games, for what's missing among the checked Missing boxes. To look again (IGDB adds ratings over time), check **No data in sources**, check the games and look them up: whatever is found clears its mark. With **No data in sources** on, the button becomes **Unmark**, which clears the checked games' marks. The marks are kept in the game file's `unavailable` list.

### Reviewing the results

The review sidebar shows how far the lookup has got, and **Show** narrows the list by result, with a count for each: All results, Matched, Needs a pick, Not found, Couldn't look up and Not on IGDB. Results stay in the order they came in. Under **For every match**, a box for each kind of change checks or unchecks it in every result at once, with a count of how many there are: under **Replace existing**, Description, Year and Rating (IGDB's value in place of yours) and Art (SteamGridDB's in place of yours); under **Add**, Tags and Art. A dash means some are checked. The heading's own box does its whole group, so **Replace existing** is the old "replace all". A row shows only when the results offer it. Under **View**, **Choose art for all** steps through every game's art, and **Collapse all** folds the results to one line each.

- **Matched:** the game's row opens to show IGDB's match, with its cover. **Info** has what would be filled in, as checked chips; **Tags** has the tags that fit (see below); **Art** shows the pictures apart, as a game's Properties does: the hero, with the logo and icon under it, and the cover on the right, each with its box above it. Each missing kind gets SteamGridDB's top image; kinds the lookup leaves alone show the game's own art in colour. Uncheck a chip to leave it out, or one of the Hero, Logo, Icon and Cover boxes; an unchecked picture is shown gray and dimmed, so it reads as "not taken". With **Replace existing values**, a kind the game has reads "replaces yours" and its box starts unchecked: the gray picture is SteamGridDB's, and checking it brings it into colour. Click a picture to choose another image from SteamGridDB (which checks it). A kind SteamGridDB has nothing for reads "none found", and one the game keeps reads "yours". Art you change after the lookup is never replaced by Apply.
  A wrong match can be changed there: **Detailed lookup**, under the match's cover, searches for the right game, and its row then shows that game instead.
  A kind marked **None found** can be clicked too. It opens the art browser on **Other game**, so you can use another game's art and keep the IGDB match.
  Art filled in from Steam shows like any other, and can be changed or unchecked the same way.
- **Which game?:** pick one of the candidates, or open **Detailed lookup** to search another name or platform, or choose **Not on IGDB**.
- **Not found:** **Detailed lookup**, or **Not on IGDB** to skip the game in later lookups. A game marked that way shows **Undo**, which puts it back as it was. With a SteamGridDB key, a game IGDB doesn't know (a ROM hack, say) still gets art when SteamGridDB has a game of that exact name: its row opens to a note at the top of the card ("IGDB didn't find it, but SteamGridDB has art for…") with the same two buttons, then the art to review, and Apply saves it, whether the game is marked Not on IGDB or not. With no IGDB match there is no cover beside the art, so it is put together the way the game's page will look instead: the hero, with the logo and icon on it and the theme's darkening behind the logo, and the cover beside it. Unchecked pieces are gray and dimmed here too.
- **Couldn't look up:** the error, and **Retry**.

### Tags from IGDB

With **Suggest tags** on (beside Look up N), each match also shows your tags that fit the game, as checked chips. Uncheck the ones you don't want. Tags are only ever added, never removed.

**Suggest from IGDB**, in the Tags card on Settings → Library, opens this window with every game listed and checked, to tag your whole library in one go.

Each default tag knows which IGDB genres, themes and keywords it stands for. Tags you create yourself don't, so they're only suggested if they share a default tag's name.
