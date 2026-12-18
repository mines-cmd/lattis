# Metadata (`src/metadata/`)

The metadata code looks up game information on IGDB and art on SteamGridDB and Steam, and gives QML the tools to show, review and apply what it finds. It owns the network requests, the API keys, the matching logic and the two ways lookups reach the library: the per-game editor and the bulk workflows. Everything about the library's own game files lives in `src/library/`; metadata only writes through the callbacks it's handed.

## The three services

**IGDB** (the Internet Game Database) supplies title, description, year, rating, platforms and genre/theme/mode/keyword facets. Every request posts an [Apicalypse](https://api-docs.igdb.com/#apicalypse) query to its API. IGDB requires an OAuth token from Twitch; the token is fetched before the first IGDB request, cached to `<cache dir>/igdb-token`, and refreshed automatically on a 401.

**SteamGridDB** supplies art in four kinds — cover, hero, logo and icon — from community contributors. It's found by Steam app ID when a game has one, or by title otherwise. When the title search finds nothing, the search is retried with the sequel number the other way (`SteamGridDb::otherNumerals`): "Mortal Shell 2" → "Mortal Shell II" and vice versa, since SteamGridDB often indexes a game by only one spelling. With no clear match, the title is searched again without its edition or cut (`SteamGridDb::baseName`: `Disco Elysium - The Final Cut` is `Disco Elysium`), ignoring the year, since the base game came first. An app id can lead to a bare duplicate, so `findArt()` asks for that entry's heroes: with none, it takes a clear match among the other entries of the title from the same year, and otherwise keeps the app id's.

**Steam's store** supplies the official library art (cover, hero, logo) of games not imported from Steam, and needs no key. `steamArt(appId)` makes one `IStoreBrowseService/GetItems` request (`api.steampowered.com`) whose `assets` give the file names (they vary by app, some with a hash) and the URL format; the cover is `library_capsule_2x` (600×900) else `library_capsule` (size 0), the hero `library_hero_2x` else `library_hero`. The response has no logo, so `…/steam/apps/<id>/logo.png` on the same CDN is returned whenever the app has any library art; it 404s for an app without one, so the art browser drops a logo that fails to load. No library art at all gives an empty list. `findSteamApp(title)` makes one `storesearch` request (`store.steampowered.com`, a different host), counts only `type: "app"` results and applies `NameMatch::clearMatch` (the results carry no year, so a tie stays unmatched). The Steam icon is 32×32 and isn't offered. Parsing and request paths are in `steamstore.*`.

**The rating** is IGDB's members' rating (`rating`, 0-100) and nothing else: `total_rating` blends in critic scores, which run high and bunch most well-known games into the top step of the scale. `Igdb::stars(rating, ratingCount)` turns it into stars to a tenth (`rating / 20`) and pulls it toward `kTypicalStars` (3.5) the fewer ratings it rests on, as if the game had `kPriorRatings` (30) extra ratings at 3.5, so a game with a few hundred ratings moves a little and one with thousands not at all. A game with fewer than `kMinRatings` (5) ratings has no rating (-1). Ratings you set yourself stay in half stars; only IGDB's come in tenths, and `Stars` fills any fraction. A lookup that writes the rating also writes `rating_source = "igdb"` (BulkLookup applying, or the editor saving a lookup's rating); `LibraryStore::setGameValues` removes it whenever a rating is written without it, so a rating you set yourself is never marked. The game editor shows "from IGDB" beside Rating while the rating is unchanged and its source is `igdb`.

**ProtonDB** supplies a Steam game's Linux compatibility tier for the game page's `protondb` chip, from `GET https://www.protondb.com/api/v1/reports/summaries/<appid>.json` (no key; 404 for a game with no reports). The API is not documented by ProtonDB (the path and fields come from third-party tools) and can change, so a failure only costs the tier, never the chip's link. See [ProtonDB](#protondb).

Neither IGDB nor SteamGridDB is touched before a lookup is actually started. `MetadataClient` is created on first use, not at startup.

## The HTTP layer

`MetadataHttp` handles all of the lookups' network I/O, sending through [`Http`](core.md#network-requests) with a policy per request:

- **IGDB requests** are queued to stay within IGDB's limit of four requests per second. Each request fetches the token first when there is none, and once more when IGDB answers 401. A token that lives under two minutes (twice the 60 s margin) is used once, for the requests already waiting when it arrives, and the next request fetches another; an answer without `expires_in` is an error ("IGDB sent an answer the launcher couldn't read"), not a token. A 429 or a 5xx puts the request back at the head of the queue and holds the whole queue for `Retry-After` seconds (5 without the header, at most 120); one request is sent at most four times, and its row gets the error after the fourth. Tests scale the wait with `setIgdbRetryScale()`. The path of a logged request shows only the endpoint, not the query, to keep credentials out of logs.
- **SteamGridDB requests** are straightforward GETs to its API v2.
- **Steam store requests** (`steamStore`, `steamStoreSearch`) are keyless GETs to the two Steam hosts.
- **Steam Web API requests** (`steamWeb`, for the whole Steam library) are GETs to `api.steampowered.com`; the access token or Web API key is in the query, so only the path is logged, and Qt's error text has the query removed. `setSteamWebFixturesDir()` answers them from files (see [steam.md](steam.md#the-whole-library)).
- **ProtonDB requests** (`protonDb(path, context, done)`) are keyless GETs to `www.protondb.com`, spaced at least `m_protonDbIntervalMs` (1000, `setProtonDbInterval()`) apart since ProtonDB documents no limit. A 404 is a normal answer there and logs nothing. With fixtures set, `protondb-<appid>.json` in the fixtures folder answers (a missing file is a 404).
- **Downloads** (art picked in an editor, the bulk dialog or the Steam art fetch) are saved under `<cache dir>/downloads/<folder>/`, under a name that includes the kind (`cover`, `hero`, `logo`, `icon`). Each user has its own folder: `editor` (the game editor, the default), `bulk` (`BulkLookup`, which also keeps the file of a Steam logo check there), `steam` (`SteamArtFetch`), `friends` (Steam friends' pictures, which move out at once). Closing the editor (`discardDownloads()`, `removeDownloads("editor")`) removes only `downloads/editor/`, so art that bulk lookup or the Steam fetch has downloaded and not yet written stays. The whole folder is emptied when the client starts.
- **Download status**: `MetadataHttp::download`'s callback and `MetadataClient::download`'s result carry the HTTP `status` (0 when the request got no answer). Steam's logo check in `BulkLookup` marks the logo unavailable only on a 404; any other failure sets `artFailed`, so nothing is marked and the game is looked up again later.
- **Redirects**: the IGDB, Twitch-token and SteamGridDB requests are kept to their origin, so a redirect to another origin fails the request instead of carrying the keys (the headers, and a 307's body) along. Image downloads may be redirected anywhere that isn't less safe.
- **Size limits**: a reply is stopped once its body passes a limit (checked on `Content-Length` and as the bytes arrive): 4 MB for an API answer, 32 MB for an image. The reply fails with "<service> sent more than the launcher accepts" and the debug log says which limit. `MetadataHttp::download`, which fetches both art and Steam friends' pictures, also refuses any URL that isn't `https:` (or `http:` to 127.0.0.1, for the fixtures and tests) before anything is sent, with "The launcher only downloads art over https".
- **Quitting** aborts whatever is still on its way, and its `done` is never called, so no row, toast or cache takes it for a failure.
- **Timeouts** apply per chunk of data arriving, not to the total transfer time, so a large image on a slow line still arrives. Tests shorten the timeout.
- **Fixtures** replace the network for screenshots and tests: `setFixturesDir(dir)` points every request at canned JSON files in that directory (named after the request; see `MetadataHttp::setFixturesDir()`). A missing fixture is an empty answer. Art images in fixture mode are generated placeholders — a two-color diagonal gradient shaped like the kind's art — so tests and screenshots run without keys or a network connection.
- **Format conversion**: the library takes PNG, JPEG and WebP; anything else (SteamGridDB's `.ico` icons) is converted to a PNG of its largest image before saving.

## The client

`MetadataClient` is the QML singleton (`Metadata`). It is the only part of the metadata code QML touches directly. Its request model is asynchronous: every call (`lookup`, `findArt`, `artChoices`, `download`, `testKeys`) returns an integer request ID immediately, and `finished(id, result)` signals when the result is ready. `cancel(id)` drops a result that's no longer needed.

`BulkLookup` and `ScanLookup` use the same client, not their own — there is one rate-limited queue for all lookups in the session.

## ProtonDB

`ProtonDb` (`protondb.*`) is a QML singleton (`ProtonDb`), created on first use (only when the chip is on), so nothing is built or read at startup.

- **Which app ID:** `Library::gameMap` gives `protonDbApp` (`protonDbAppOf()`): a Steam game's own ID, else `Game::steamAppId` (the stored `steam_app`) for a Windows game that isn't a ROM or a Linux program, else 0 (no chip). Lookups fill `steam_app` from the chosen IGDB match for non-Steam games: the editor's lookup and Detailed lookup through `lookupIds.steam`, Bulk lookup's Apply through `r.steamApp`. A match without a Steam app, and Not on IGDB, write 0, so the ID follows the match. The overview's Compatibility card uses the same ID for installed non-Steam games (`protonDbApp` in `LibraryOverview`).

- **`summary(appId)`** returns a map: `state` is `checking` (nothing yet; a request is due or in flight), `ready` (`tier`, `trending`, `total`; may be stale while a new answer loads), `none` (no reports) or `failed`. It starts a request when the entry is missing or stale. `changed(appId)` fires when an answer lands, and the chip asks again.
- **Waiting:** a request starts 300 ms after the last `summary()` that needed one (`setWaitMs()`), so arrowing down the list sends nothing for games passed over. One request runs at a time; a game that waited is queued behind it. A reply for a game no longer shown still lands in the cache.
- **Cache:** `protondb.json` in the cache dir, written with `writeAtomically` after each good answer and read on first use: per app ID the tier, trending tier, total and fetch time (`none: true` for a 404). Fresh for 7 days (`kFreshSeconds`), a 404 for 1 day (`kNoReportsSeconds`). A stale entry shows at once while the new one loads.
- **Failures** (a network error, bad JSON, an empty tier) aren't cached. The game is asked again the next time it is selected again, at most once more per run (`kMaxFailures`).
- **Library overview:** `request(appId)` asks for a game's entry when it has no fresh one and hasn't failed this run, without `summary()`'s reselect rule (a failed game isn't asked again by the overview, only by its own page), and says whether it queued one, so the caller waits for `changed()` before the next. `cachedTiers(ids)` and `unfresh(ids)` read the cache and ask for nothing; the overview's Compatibility card counts from them. Like `summary()`, `request()` keeps one waiting game, so a caller must wait for `changed()` between requests.
- Tests (`protondb_test`) use fixtures, `setNow()` and `setWaitMs()`, and never reach the network.

## Searching and matching

The search for a game title sends an Apicalypse query to IGDB's `/games` endpoint. The query filters by platform when the library knows IGDB platform IDs for it (`Library::igdbPlatformIds()`). Editions, DLC, bundles, mods, seasons, packs and updates are excluded; episodes are kept (IGDB files each episode of a Telltale game as its own entry). A title that contains `edition` drops the edition filter and allows bundles, since IGDB files an edition under its base game. For a Steam game the query also returns any entry that lists its app ID, whatever its type (`searchQuery`'s `steamAppId`); an IGDB game can list several Steam apps (`IgdbGame::steamAppIds`), and each finds it. Quotes, backslashes and `™ ® ©` are stripped from the title before searching (IGDB's search finds nothing for `Dishonored®`), since Apicalypse strings have no reliable escapes.

A **clear match** is an unambiguous result. Both services share `NameMatch::clearMatch` (`namematch.*`, pure functions). It compares names by a **compact key**: folded (`SearchText::fold`), without a leading `the`, `a` or `an`, `and` dropped (so `&` and `and` agree), `versus` as `vs`, Roman numerals II to XX as digits (a lone `X` and `I` stay letters: `Mega Man X`, `Pokémon X`), and then every space and punctuation mark removed, so `TriForce` = `Tri Force` and `Spider-Man` = `Spiderman`. In order:

1. For IGDB (`Igdb::clearMatch`) a Steam game's app ID: the only game that lists it.
2. The only game with a name or alternative name whose compact key equals the title's. When several do, SteamGridDB's tie-break picks the one released in the right year; IGDB has none (the search is already limited to the game's platforms).
3. Otherwise the best game by similarity (Sørensen–Dice on the compact keys' character pairs), when it scores at least `kMinScore` (0.92) and leads the next game by at least `kMinGap` (0.08). Only names with the same sequel numbers in the same order are compared, so `Persona 4` never nearly matches `Persona 5`.
4. Otherwise, for a title with a number, the only game with a name that holds all the title's words in order plus one or two more, with the same numbers (`ep` counts as `episode`): Steam's `Back to the Future: Ep 2 - Get Tannen!` finds IGDB's `Back to the Future: The Game - Episode 2: Get Tannen!`.

A trailing `Friend's Pass`, `Public Beta Client`, `Public Test` (or `Testing`), `Beta`, `Unstable`, `Demo`, `Playtest`, `Single Player` or `Test`/`Dedicated Server` is dropped from the title first (`NameMatch::withoutDemoSuffix`: it is the game, shared, tested or trimmed down), and the lookup's bare-title search drops it too, along with a `Part` before a sequel number (IGDB's search needs every word: `Welcome Back To 2007 Part II` is `Welcome Back to 2007 2` there; `Part II` and `2` also compare equal). Two games sharing a compact key (`S.P.L.I.C.E.D.` and `Spliced`) are told apart by the one whose name is spelled as the title. Other editions are not matched to their base game: `… Premium Edition` has its own IGDB entry. `™`, `®` and `©` are dropped when folding, since NFKD would turn `™` into the letters `tm`.

Tuned on `tests/namematch_test.cpp`: a one-letter typo (`Mario Tennis Ace` for `Aces`) matches, a missing word (`Mario Tennis`, `Persona 4` for `Persona 4 Golden`) doesn't.

IGDB ranks a search loosely: the right game can be past the first five (`TriForce Heroes` finds `Tri Force Heroes` only far down). When the first search has results but no clear match, `lookupQuery` searches again, 50 results, with camel-case words split (`NameMatch::splitCamelCase`), merges them into the first results, and matches the lot. One extra request per lookup that has no clear match. Every name search's results (Detailed lookup's included) are ranked by `NameMatch::similarity` to the title before they're returned, so the pick lists show the closest names first.

IGDB's search doesn't look at alternative names, and it leaves out bundles, which is how IGDB files a collection sold as one game (`The Alto Collection`). So when nothing else has been found, the title is tried as an alternative name, of any type (`Igdb::alternativeNameQuery`: Epic's `Tomb Raider I-III Remastered Starring Lara Croft` is `Tomb Raider I•II•III Remastered`), and later searched with bundles allowed (`bundles` in `searchQuery()`), just before the last-word suggestion below. They only run on an empty result, so a bundle never beats a game of that name.

When IGDB finds nothing for the whole title, even as a wildcard, `MetadataClient::lookupQuery` searches the title with camel-case words split (when that changes it; IGDB finds nothing for `The Legend of Zelda: TriForce Heroes` but finds `… Tri Force Heroes`), then the part before the first `:`, 50 results wide (`The Legend of Zelda` ranks the game 12th), and matches those results against the whole title. The part before the first `:` or ` - ` is also matched (`Business Tour - Online Multiplayer Board Game` is `Business Tour`), but only after the whole title has no clear match among the results. A title with a trailing edition (`Chernobylite Complete Edition`, which IGDB lists on other platforms only) is searched without it. When a first search finds games but none clearly, the title without its tag (below) is searched too and the results merged (`Hunt: Showdown 1896 (Test Server)`); `GOTY` is spelled out there, `I'm` becomes `I am` (IGDB's search needs the words; the compact key treats them alike too), and Han, kana and Hangul characters are dropped (Steam's `趣拼拼：肖像画 Pleasure Puzzle:Portrait` is IGDB's `Pleasure Puzzle: Portrait`; a colon also gets its space) (`NameMatch::baseTitle`). Last, a title ending in a parenthetical is searched without it (`NameMatch::withoutTrailingParenthetical`: Steam's `Yakuza Kiwami 2 (Legacy)` finds `Yakuza Kiwami 2`), and the results are matched against that bare title. When that finds nothing either and the title has three or more words, the title without its last word is searched (`Big Hops Together` suggests `Big Hops`); those results are only suggestions, matched against the whole title as before.

Without a clear match, the results are offered as a **pick list** for the user to choose from.

The year in an IGDB result is the earliest full release on one of the search's platforms, or, when no platform filter was given, the first release anywhere.

## Bulk lookup

`BulkLookup` runs "Look up missing info": a dialog that looks up a filtered set of games, reviews what was found and writes what the user approves. One `BulkLookup` is created per dialog instance. While it applies, `gamesWithArtLeft()` is how many games still wait for their art (queued or downloading); the window asks "Stop saving art?" with it before closing, since `clearResults()` stops the downloads.

**Choosing** which games to list respects three filters: which fields are missing (`missing`), whether to offer replacements for games that already have values (`replaceExisting`), and whether to include games that are missing nothing (`includeComplete`). Checked games are the ones to look up. A game is checked when first shown if it's missing something unmarked and not already marked as not on IGDB; games revealed later by changing a filter start unchecked.

**No data in sources.** A game file's `unavailable` lists what a lookup found nothing for (`description`, `year`, `rating`, art kinds). `wanted()` is what a game is listed for: `LookupGame::missingUnmarked()`, or all of `missing()` with `includeUnavailable`; the Missing counts use it too, and `unavailableCount` is the games the filter would add back. A matched row's `newlyUnavailable()` is what it leaves missing: a value IGDB has none of (a rating under `kMinRatings` too), or a kind SteamGridDB has no image of (not when its art request failed, `artFailed`); the result shows it, and Apply adds it to `unavailable` and drops from it whatever it writes and whatever the game now has. Scan lookups mark the same way. `markCheckedUnavailable(marked)` marks or unmarks the checked games' missing fields in the chosen categories by hand. The lookup itself still offers a marked field it happens to find.

**What the sidebars show.** The choosing screen's counts say how many games each choice would list with the other sections as they are now. A section's own filter is cleared when its counts are made, and the search is ignored, so picking one platform doesn't zero the others and typing doesn't make the counts flicker. They are all made in one pass in `refilter()`:

- `missingCounts` (category → games, those on IGDB only), `platforms` (`{id, name, count}`), `tagCounts` (tag → games) and `notOnIgdbCount`.
- `gameModel` is the shown games; `checkedCount` counts the checked ones among them.

The review screen reads `stateCounts` (state → results, plus `all`) and filters with `resultFilter` (`""` = all, or one state: `running`, `matched`, `pick`, `notFound`, `error`, `notOnIgdb`). `resultModel` holds only the results in that state and is updated per result; `results`, `applyCount` and the counts see every result, so a filter never changes what Apply writes. `start()` clears the filter. Results keep the order they arrived in; nothing re-sorts while they come in, so a row never moves under the pointer. `markNotOnIgdb(id)` marks a game and keeps the state it had, and `unmarkNotOnIgdb(id)` puts the result back in it (`pick` or `notFound`).

**Looking up** works in three stages:

1. Games whose IGDB id is already known are prefetched ahead in batches of up to `Igdb::kBatchSize` per request (500), so they cost one request per batch rather than one each. A game whose IGDB id is already in a batch for other platforms is fetched on its own, since its year could differ.
2. The remaining games are searched one by one.
3. For each result a match is resolved: missing fields are filled in and checked; with `replaceExisting`, the game's own value is offered as a replacement (unchecked) when the match's differs; SteamGridDB's first image of each missing kind of art is set as the default. With `replaceExisting` and `art` among `missing` (Look for), the kinds the game has are fetched too (`artKinds()`), as replacements (`replaces`, unchecked); only `art` gates them, as each kind costs a SteamGridDB request. A replacement SteamGridDB has no image for is dropped rather than shown as "none found". Apply writes a replacement only if the game's art URL for that kind is the one it had at the lookup, so art set since isn't overwritten.

**Art from Steam.** When a match on another platform still has a cover, hero or logo that SteamGridDB has none of, `BulkLookup::lookForSteamArt()` fills it from `steamArt()`, with `steam_app` or else `findSteamApp()` on the match's name. The logo's fixed path can 404, so it's downloaded once to see that it exists (`Step::SteamLogo`). A kind that's still empty is what Apply marks as no data.

**Art without IGDB.** A game IGDB has no match for (`notFound`) is searched on SteamGridDB by the title as searched (`findArtByTitle`; only a clear match counts, no candidates are offered), if it lacks art and a SteamGridDB key is set. The art shows in the row as for a match, and Apply saves a `notFound` row's checked art (with `steamgriddb`) without touching `igdb`; a `notOnIgdb` row saves it along with `igdb = 0`. Marking a pick or a match as not on IGDB searches its art the same way; `unmarkNotOnIgdb` drops that art unless the row was `notFound`.

**Checking a whole category.** `setCategoryChecked(category, checked)` checks or unchecks one category across all results: `description`, `year` or `rating` (that field's replacements only), `tags` (every suggested tag), `art` (every missing kind SteamGridDB found; checking one the user cleared brings back its default image) or `replaceArt` (the same for the replacements). `categories` gives each of the six as `{total, on}`: how many of its items the results offer and how many are checked. The review sidebar's rows read it for their count and for whether their box is checked, dashed (some) or empty, and a group row (Replace existing, Add) adds its categories up and sets them together.

`BulkLookup` keeps up to a few lookups in flight at once (`kInFlight`). Results build the `resultModel`, an `IdListModel`, rather than rebuilding the whole list each time — with hundreds of games, one incoming result would otherwise freeze the dialog for a visible moment.

**Applying** writes what the user left checked. It is careful: it re-reads the library's current state first, writes only fields still missing (or replacements whose value hasn't changed since the lookup), adds only tags the game still doesn't have, and skips art for a game whose file failed to write. Art is downloaded and set in batches so the list rebuilds once per batch, not once per image. Games written leave the results; those that fail stay so the user can see why.

## Scan lookup

`ScanLookup` runs a background lookup when new games are discovered. When the library scan reports new games (`LibraryStore::gamesAdded`) — ROM files the scan found, Steam games added, shortcuts brought in as Proton games — `ScanLookup` runs a `BulkLookup` on them automatically. Only clear matches are written; games without one are left for the user to handle in "Look up missing info". Suggested tags are applied without review.

A batch runs without user interaction. `ScanLookup` batches the incoming ids to pace the rate-limited queue. A row that ended in an error counts as failed, not as "no clear match": the message adds "N couldn't be looked up", and `finished(written, unresolved, failed)` carries both counts. Progress and the result message ("3 games filled in; 2 need review") are exposed to QML so the UI can show a toast and a "Look up missing info" prompt.

`SteamArtFetch` fills in the art of Steam games the whole-library import added (they arrive through the same `gamesAdded`, as `steam-<appid>` ids). It only asks for the kinds a game lacks (cover, hero, logo) and doesn't skip, so Steam's own `librarycache` files, which the scan copies first, win. For each game it asks the Steam store (`steamArt`) and downloads the first image of each missing kind, at most 4 games at a time, writing the files in batches through the same art writer as `BulkLookup`; a kind another source filled meanwhile is dropped at write time. A game the store has no art for is skipped without a message. `running`, `progressDone` and `progressTotal` feed the progress bar in Settings → Steam, next to `ScanLookup`'s.

`[metadata] look_up_new_games = false` in settings.toml turns the whole thing off. The setting is re-read from the file each time, so a hand edit applies immediately.

## API keys

`Credentials` reads and writes `credentials.toml` in the data dir's root. It's separate from `settings.toml` so the settings file — and themes — can be shared freely without leaking the keys. A backup of the data dir does restore them. Besides the `[igdb]` and `[steamgriddb]` keys it holds `[steam] web_key`, the user's own Steam Web API key (`steamWebKey`, `hasSteamWebKey()`).

The file is created with a mode of 0600, and an existing one is set to 0600 before every write. The atomic write (`writeAtomically`, a `QSaveFile`) gives the new file the permissions of the one it replaces, so setting them afterwards would leave a moment where the keys are readable by others; a new file would get the umask's 0644, which is why the file is created first. The IGDB token in `<cache dir>/igdb-token` is written the same way. A missing file is treated as no keys, without a warning. Unreadable values and unknown keys warn with `file:line` and are ignored.

## `IdListModel`

`IdListModel` is a list model of maps keyed by `id` that signals only the rows that changed. `setItems(ids, maps)` computes the minimal set of row removals, insertions and moves, signals them, and then signals `dataChanged` only for rows whose map actually changed. This keeps a QML delegate for unchanged rows alive and in place, which matters when a hundreds-entry bulk result arrives one lookup at a time.

## Files

| File | Contents |
|---|---|
| `metadataclient.*` | `MetadataClient`: the QML singleton (`Metadata`); async request dispatch |
| `metadatahttp.*` | `MetadataHttp`: the network layer; IGDB token, rate limit, downloads, fixtures |
| `bulklookup.*` | `BulkLookup`: "Look up missing info"; the game list, lookup queue, apply |
| `scanlookup.*` | `ScanLookup`: automatic lookup of newly discovered games |
| `steamartfetch.*` | `SteamArtFetch`: store art for the Steam games the whole-library import added |
| `igdb.*` | IGDB search and fetch queries, parsing, platform list, clear-match |
| `namematch.*` | The name comparison both clear-matches share: the compact key, similarity, the rule |
| `protondb.*` | `ProtonDb`: the QML singleton behind the ProtonDB chip: requests, the wait, the cache |
| `steamstore.*` | Steam store request paths, art and search parsing, clear-match |
| `steamgriddb.*` | SteamGridDB request paths, parsing, art filtering, clear-match |
| `credentials.*` | `credentials.toml`: parsing and writing API keys |
| `metadatasettings.*` | `[metadata]` in `settings.toml` |
| `idlistmodel.*` | `IdListModel`: a list model that signals only changed rows |
| `thumbnailcache.h` | `ThumbnailCache`: disk cache for QML network images (pick lists, art browser, achievement icons). Images of installed games go to `<cache>/thumbnails-installed` (300 MB), the rest to `<cache>/thumbnails` (200 MB), so browsing can't evict them; lookups check both. `ThumbnailKeep` holds what counts as installed: `Library` sets it on each rebuild to the games' http art URLs and Steam app ids (matched by `/apps/<id>/` on steamstatic hosts) |

## QML reference

`MetadataClient` is the `Metadata` singleton. Every method returns a request ID; results arrive via `finished(id, result)`.

### Properties

| Property | |
|---|---|
| `hasIgdbKeys` | Both IGDB keys are present |
| `hasSteamGridDbKey` | The SteamGridDB key is present |
| `keys` | `{igdbClientId, igdbClientSecret, steamGridDbKey}`, for the Metadata settings page and the setup guide's Game info step. Both reload a field when `keysChanged` fires (unless it is focused or has unsaved typing) and write only the fields the user edited |

### Methods

| Method | |
|---|---|
| `reloadKeys()` | Reads `credentials.toml` again |
| `setKey(section, key, value)` | Saves a key; `""` removes it. Returns an error, or `""` |
| `lookup(title, igdbPlatforms, igdbId, steamAppId, limit)` | Searches IGDB, or fetches a remembered match when `igdbId > 0` |
| `igdbPlatforms()` | The built-in IGDB platforms as `[{id, name}]`, sorted by name |
| `findArt(name, year, steamAppId)` | Finds the game on SteamGridDB |
| `searchArtGames(text)` | One plain SteamGridDB search: no numeral retry, no clear-match rule |
| `artChoices(steamGridDbId, kind, style, page)` | A page of art images |
| `download(url, kind, folder = "editor")` | Downloads a picked image into `downloads/<folder>/` (`editor`, `bulk` or `steam`); the result has `path` or `error`, and `status` |
| `steamArt(appId)` | Steam's library art for an app: one request |
| `findSteamApp(title)` | Steam's store search for a title, clear match only |
| `testKeys(service)` | Checks the keys of `"igdb"` or `"steamgriddb"` |
| `cancel(id)` | Drops a result |
| `discardDownloads()` | Removes the editor's downloads (`downloads/editor/`), not other users' |
| `styles(kind)` | SteamGridDB styles for a kind, as `[{id, name}]` |

### Map shapes

`lookup()` result:

```
candidates   [{igdb, name, year, platforms (names), summary, rating,
               cover (thumbnail URL), coverLarge, steamAppId, facets}]
match        clear match index, or -1
```

`findArt()` result:

```
steamgriddb   its id, or 0
name
candidates    [{steamgriddb, name, year}]
```

`searchArtGames()` result:

```
games   [{steamgriddb, name, year}]
```

`artChoices()` result:

```
images   [{id, url, thumbnail, width, height, style, author}]
end      whether this was the last page
```

`steamArt()` result:

```
images   [{kind, url, thumbnail, width, height}]   kind: cover, hero or logo; height 0 = not known
```

`findSteamApp()` result:

```
steamAppId   the matched app, or 0
name         its name, or ""
```

`download()` result:

```
path   file URL of the saved image
```

`testKeys()` result: `{}` on success, `{error}` on failure.
