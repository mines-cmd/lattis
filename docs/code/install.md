# Installing emulators (`src/install/`)

The install code puts an emulator on the computer from inside the app, as the upstream AppImage or as the Flathub Flatpak, remembers that Lattis did it, and can update or remove what it installed. It never touches detection: an install ends by asking the library to look for emulators again, and the library finds the new file (or Flatpak) like any other.

## Contents

- [Where a download comes from](#where-a-download-comes-from)
- [Releases](#releases)
- [The download](#the-download)
- [Flatpak](#flatpak)
- [The install record](#the-install-record)
- [The Installer](#the-installer)
- [Updates](#updates)
- [Uninstall](#uninstall)
- [ffmpeg](#ffmpeg)
- [Updating Lattis](#updating-lattis)
- [Testing hooks](#testing-hooks)
- [Files](#files)
- [QML reference](#qml-reference)

## Where a download comes from

Five emulator keys (see [library](library.md#emulators)) name it:

- `release`: `github:<owner>/<repo>`, `gitlab:<host>/<group>/<project>` or `forgejo:<host>/<owner>/<repo>` (Forgejo and Gitea: `/api/v1/repos/<owner>/<repo>/releases/latest`, read like GitHub's answer). Eden uses one.
- `release_asset`: the file's name pattern in the latest release (case-insensitive, `;` separates patterns in order of preference).
- `release_inside`: for a zip or tarball, the pattern of the AppImage inside it.
- `release_prereleases`: `"true"` (GitHub only; a `gitlab:` or `forgejo:` source warns and ignores it) is only the emulator's default for the channel (see Channel below): with pre-releases on, the check takes the newest release with a matching download, pre-release or not, instead of `/releases/latest`, which skips pre-releases. `ReleaseSource::prereleases` carries it, `Release::prerelease` and the install record's `prerelease` say whether the installed or offered build is one, and the card's version adds "(pre-release)". Lichii sets it.
- **Channel** (`prereleases` and `nightlies` on `InstallRecord`, in `installs.toml`, so a built-in default can change): `prereleases` is optional (unset means the definition's `release_prereleases`, else off), `nightlies` is false unless written. `InstallRecords::channelOf(record, definitionPrereleases)` resolves them (nightlies count only with pre-releases on) and `EmulatorInstaller::targetOf` hands the result to the `Target`. `ReleaseSources::isRolling(tag)` is true for a tag with no digit (`nightly`, `latest`, `continuous`, `canary`); `parseRelease` passes over rolling releases unless `ReleaseSource::nightlies`, and `versionText(tag, prerelease, assetDate)` appends the asset's date to a rolling tag (`nightly 2026-12-17 (pre-release)`), so a skip, which compares that exact text, covers one build. The installed record's `from` uses the same text. A game is always a `nightlies = true` target (it has its own Allow pre-releases switch and no rolling filter). `Installer::setChannel(id, prereleases, nightlies)` works for an emulator installed by Lattis as an AppImage: it saves the record, forgets the cached answer for the source, drops the found update and checks again. Turning pre-releases off never offers a downgrade; the row's `installedPrerelease` lets the card say so.
- `release_unofficial`: set (to whose builds they are) when the release isn't the emulator's own project. The `Installer` row then has `unofficial`, and lists the Flatpak route first, so the card tags the AppImage "Unofficial" and recommends the Flatpak.

An emulator with `release` and `release_asset` can be installed as an AppImage. Every built-in emulator has them except Ryubing, whose GitLab server was taken down (Flatpak only); Dolphin's are `pkgforge-dev`'s community builds, so it sets `release_unofficial`. A value that doesn't parse is a warning when the file is read and the key is ignored. An emulator with a `flatpak` id can be installed as a Flatpak.

## Releases

`releasesource.*` is pure: no network, no files. Asking for a release is `ReleaseFetcher`'s job (below).

| Function | What it does |
|---|---|
| `ReleaseSources::parse(text, &error)` | A `ReleaseSource` (host, server, project) from a `release` value, or why not. Names are checked: no `..`, no `@`, a GitLab host needs a dot |
| `ReleaseSource::apiUrl()` | GitHub: `https://api.github.com/repos/<project>/releases/latest`, or with `prereleases` `…/releases?per_page=20` (newest first). GitLab: `https://<server>/api/v4/projects/<project, percent-encoded>/releases?per_page=1` |
| `ReleaseSource::label()` | "GitHub", or the GitLab server's name, for the interface |
| `ReleaseSources::parseRelease(source, json, &error)` | A `Release`: tag, date and the assets (id, name, URL, size, sha256, date). GitHub's answer is one release; GitLab's is a list whose first entry counts. An API error body (`{"message": …}`) becomes the error. GitHub's `digest` (`sha256:…`) is the checksum; GitLab gives none, and uses an asset's `direct_asset_url` when it has one |
| `ReleaseSources::withoutZsync(patterns)` | Drops a trailing `.zsync` from each `;`-separated pattern (Gear Lever's and the AppImage's own patterns name the zsync file; Lattis downloads the AppImage itself), and empty ones |
| `ReleaseSources::matches(name, patterns)` | `*` and `?` patterns, anchored, case-insensitive, `;`-separated |
| `ReleaseSources::pickAsset(release, patterns)` | The first pattern that matches any asset wins, then the asset's place in the release |

### Asking for a release

`ReleaseFetcher` (`releasefetcher.*`) is how the `Installer`, `AppUpdate` and `FfmpegTool` get a release. A `Request` names the source and says what may answer it: `url` instead of the API's address, a `cacheFile` that keeps a good answer from the network and, with `useCache`, answers for an hour, or a `fixtureFile` that stands in for the network and leaves the cache alone. `fetch(request, owner, done)` asks through [`Http`](core.md#network-requests) (`Accept: application/vnd.github+json`, the app's user agent, a transfer timeout) and calls `done` later with an `Answer`: the JSON, Qt's error, and `fromCache` for an answer that isn't fresh from the network. It gives back a `Call`, for the caller to abort (null when the cache or the fixture answers), and an aborted one calls nothing; quitting the app aborts it. A `Call` covers reading the token, the request and a retry, so there is no one reply to hand out; it deletes itself. An answer over 4 MB is stopped, and `done` gets "<service> sent more than the launcher accepts" as its error, with no JSON, so the cache keeps what it had. `read(request, answer, &reason)` parses it, writes the cache or drops one that doesn't parse, and on failure gives the reason the callers put after their "Couldn't check…" sentence. The two are separate so a caller can drop a stale answer before it touches the cache.

**The GitHub token.** `setAuth()` names the `GitHubAuth` to ask (`Services` gives it `GitHubAuth::instance`). `Authorization: Bearer <token>` goes only with a request whose URL is `https://api.github.com`, and such a request follows redirects within its origin only. A 401 signs out (`tokenRefused()`) and asks once more without the token. A 403 or 429 from GitHub with `x-ratelimit-remaining: 0` gives "GitHub's request limit is used up until <time>" (from `x-ratelimit-reset`), with a sign-in hint when no token was sent, and no JSON.

**ETags.** `read()` keeps an answer's `ETag` in `<cacheFile>.etag`. With a token and the cache file there, it goes back as `If-None-Match` (only signed-in 304s don't count against the limit). A 304 answers with the cache, renews its modified time and sets `notModified`, not `fromCache`: GitHub was asked.

### Signing in to GitHub

`GitHubAuth` (`githubauth.*`) is the optional GitHub sign-in, for the higher request limit. It uses OAuth's device flow with no scopes and no client secret: `startSignIn()` asks `github.com/login/device/code`, shows `userCode()` and `verificationUrl()` while `Waiting`, and polls `/login/oauth/access_token` (`slow_down` adds 5 s; `expired_token` ends in `CodeExpired`, `access_denied` in `SignedOut`; five unanswered polls give up). It then reads the login name from `api.github.com/user`. Both base URLs and the `SecretStore` are constructor arguments; the app's one (`instance()`, after `setup(stateDir)`) is made at the first request that needs it, or when Settings → General is opened (it is also the `GitHubAuth` QML singleton). `LATTIS_GITHUB_URL` points the app's one at a fake GitHub with a stand-in keyring (`LATTIS_GITHUB_KEYRING=0`: none); see `tools/github-auth-demo.py`.

The token goes to `SecretStore` only (label "Lattis GitHub sign-in", `application=lattis`, `service=github`). The login name goes to `<state>/github-login`, which also marks "signed in": a start reads that file, and the keyring is read off the main thread at the first `token()`. The file is not written without a keyring or when the keyring refuses the write, so such a sign-in lasts until Lattis quits (`keyringAvailable()`, `keyringRefused()`); a token that can't be read back signs out. `signOut()` deletes the token locally only, since revoking needs a client secret.

### An AppImage's own update information

`appimageupdateinfo.*` is pure too: it runs no program. `AppImageUpdateInfo::readSection(path)` reads the `.upd_info` section of a 64-bit little-endian ELF through its section header table (bounds-checked: at most 4096 sections, 64 KiB per section, offsets inside the file) and returns its text up to the first NUL, or nothing for a missing file, a non-ELF file, a 32-bit or big-endian ELF, no such section or an empty one. `parse(info)` maps `gh-releases-zsync|<owner>|<repo>|<tag>|<file>` (and `gh-releases-direct|…`, same fields) to `source` (`github:<owner>/<repo>`), `asset` (`<file>` through `withoutZsync()`) and `prereleases` (any tag but `latest`); other forms (`zsync|<url>`, `pling-v1-zsync|…`) and names that aren't a GitHub source give nothing. `read(path)` is both. The library scan uses it for AppImage games with no `update_source` (see [library](library.md#linux-games-update-source)).

## The download

`AppImageDownload` (`appimageinstall.*`) takes the network manager, one asset, the `release_inside` pattern and the target folder, and ends with a `Result` (`ok`, `cancelled`, `path`, `error`, `sha256`, `replaced`). Its stages are Downloading, Extracting (zips and tarballs only) and Installing.

0. An asset whose name has a `/` or `\`, starts with `.` or is empty is refused before anything is requested (`ReleaseSources::safeFileName`; `parseRelease` also leaves such assets out), so the name can't leave the target folder through `.<name>.partial`. An asset with no `sha256` is refused too, with "This release has no checksum. Lattis can't check the download.", unless the caller turned `setRequireChecksum(false)` on (the default is on). Only the Installer's **Install anyway** does, for that one download.
1. Only an `https` URL is requested ([`Http`](core.md#network-requests)'s `schemes`); redirects may not go to a less safe scheme. `setRelaxed(true)` also allows `http` and `file` URLs, for the tests and the fixtures. A download over 2 GB (`setMaxBytes()`, for tests) is stopped, by its `Content-Length` or by what has arrived, and fails with "The download is larger than Lattis accepts, so it was stopped".
2. The bytes go to `.<name>.partial` in the target folder while a SHA-256 is computed. At the end the size must match the asset's, when the release lists one, and the hash must match its `sha256`, when it has one. A mismatch deletes the file and fails.
3. A zip or tarball is unpacked on a worker thread by `AppImageInstall::extractOne()`: one entry, the first regular file whose name matches `release_inside`, written to `.<name>.partial`. It walks the archive with `ArchiveUnpacker` (`archiveunpacker.*`), which ffmpeg's unpacker uses too: libarchive opened for tar, or tar and zip, one entry per `next()`, the entry's kind, size and link target, and `copyTo()` with an optional limit on the bytes read over several entries; what to keep and what to refuse is each unpacker's. An entry whose path is absolute or holds `..` makes the whole archive refused; a matching entry that is a link is refused; nothing larger than 2 GiB is written. The archive's partial file is then deleted.
4. The AppImage is made executable (0755) and renamed to its upstream name. A file with that name already in the folder fails the install, unless `setReplace(true)` (an update): then the old file is first moved to `.<name>.replaced/<name>` beside it (`AppImageInstall::asidePath()`; when that exists, because an earlier update's old build is still there, the first free `<name>.2`, `<name>.3`… in that folder: an existing aside is never removed), the new one renamed in, and `Result::replaced` names the moved file for the caller to trash with `AppImageInstall::trashOld()`. When the trash refuses, that returns a text naming the folder the old file stays in: `Installer::message` (a toast) for an emulator's or a game's update, `AppUpdate::notice` (a line on the ready card) for Lattis's own. If the new file can't be put in place, the old one is moved back.
5. A failure or `cancel()` deletes every partial file. Destroying the object does too. Quitting aborts the request, and the download ends as cancelled.

`setDownloadOnly(true)` ends after step 2 with `Result::path` the partial file itself, for the caller to unpack (ffmpeg's archive; see [ffmpeg](#ffmpeg)).

`setPace(bytes, tickMs)` reads that many bytes per tick instead of everything that has arrived, so a screenshot can catch the progress.

`progress(done, total)` is emitted after every read, far more often than a bar can show. `AppImageInstall::takeProgress(done, total, &shown)` turns it into what a `progress` property holds (0 to 1, -1 when the total is unknown) and returns true when `shown` changed enough to tell the view: by half a percent or more, and always at 1 and at -1. `AppUpdate` and `FfmpegTool` use it.

`AppImageInstall::targetFolder(applicationsDirs, home)` is the first of `~/Applications` and `~/AppImages` that exists, else `~/Applications`. Both are already searched by detection, so nothing is written to `emulators.toml`. An update goes to the folder the old file is in.

## The menu entry

After an AppImage is in place, `DesktopEntry::make(id, appImage, dataDir)` (`desktopentry.*`) gives it a menu entry, as Gear Lever does: it runs `<appimage> --appimage-extract` (20 s limit, with only `APPIMAGE`, `APPDIR`, `ARGV0` and `OWD` removed from the environment: Lattis's library and plugin paths stay in it) for the AppImage's `.desktop` file and its icon, copies the icon to `<data dir>/icons/lattis/<id>.<ext>`, and writes `<data dir>/applications/lattis-<id>.desktop` with `rewrite()`: every `Exec` runs the AppImage (keeping its arguments), `TryExec` and `X-AppImage-*` lines are dropped, and `Icon` is the copied file. `<data dir>` is the `data` XDG folder (`~/.local/share`). It is not made in fixture mode. A failure doesn't fail the install: it is logged and reported to Problems ("No menu entry for <file>: …", source `install`) until an entry is made for that file. An update rewrites the entry; an uninstall deletes it and the icon.

### Lattis's own menu entry

`DesktopEntry::ensureOwn(appImage, dataDir, icon)` makes the same entry for the running Lattis AppImage (id `lattis`, so `lattis-lattis.desktop`), with `Icon` set to `icon`, the app icon's rendered 256 px file (below). It does nothing when that file already has an `Exec` running `appImage` and that `Icon`, so an in-place update (same path) needs nothing. When only the `Icon` differs it rewrites that line in the file it has, without reading the AppImage again; when the `Exec` differs (a moved AppImage) it makes the entry anew. An empty `icon` uses the icon pulled out of the AppImage (`icons/lattis/lattis.<ext>`), as `make()` does; with an `icon`, that pulled-out copy is deleted. `removeOwn(dataDir)` deletes the entry and the pulled-out icon, never the rendered ones.

It runs from the app icon's sync (below), on a worker thread after the first frame, when `$APPIMAGE` is set and fixture mode is off. `AppUpdates::managedBy(appImage, applicationsDir)` (also behind `replaceBlocker`) names the Gear Lever or AppImageLauncher entry that already points at the file; then nothing is written, and `General::appIconManagedBy` names the manager. `[general] app_menu_entry = false` (Settings → General) calls `removeOwn` instead. A failure is only a warning.

### Distro and `cmake --install` builds

The system's `lattis.desktop` can't be written, so a different icon goes in a **user copy**, `<data dir>/applications/lattis.desktop`, which the desktop reads before the system's. `DesktopEntry::systemEntry(dataDirs)` is the first `applications/lattis.desktop` under the given XDG data folders (the user's own left out) that isn't a user copy. `withIcon(source, icon)` is that file with the `[Desktop Entry]` group's `Icon` set and an `X-Lattis-Icon-Copy=true` line, which `isUserCopy(path)` looks for; `Exec`, `TryExec`, actions and their icons stay as they are. `ensureUserCopy(systemEntry, dataDir, icon)` writes it when its content differs, and refuses when a file it didn't write is there; `removeUserCopy(dataDir)` deletes only a user copy. The copy exists only while the icon isn't Ember's. An install into the home folder (`--prefix ~/.local`) puts its own entry at the user copy's path. `isInstalledEntry(path)` recognises it by the `Icon` the install rule writes (`…/icons/hicolor/256x256/apps/lattis.png`) or by an `X-Lattis-Installed-Icon=` line; `setInstalledIcon(path, icon)` switches only its `Icon` and keeps the original in that line, and an empty `icon` puts the original back and drops the line. Any other entry at that path is left alone.

### Applying the app icon

`[general] app_icon` ([core](core.md#general-qml-singleton)) picks the colors: `"theme"` follows the current color theme, a theme's name uses that theme's dog colors. `AppIconSync::chosenColors(choice, activeColors, availableColors)` gives the color theme to use: the chosen one, or the active one for `"theme"` and for a name no longer in the list (a deleted or renamed theme).

`AppIconSync::run(job)` does the work, off the main thread. `Job` holds the `colors`, the user's data folder (`dataHome`, `~/.local/share`), the other XDG data folders (`dataDirs`), `appImage` (empty when not an AppImage), `menuEntry` (`app_menu_entry`), `entries` (false in fixture mode: no entry is touched) and `managedBy` (`AppUpdates::managedBy`, passed in). It writes the icon into `<dataHome>/icons/lattis/` with `AppIcon::write()`, then, for an AppImage, `ensureOwn()` or `removeOwn()`, and otherwise the user copy (written for other colors, deleted for Ember's), and last `AppIcon::cleanUp()` keeping only this icon. `Result` has the `key`, the `folder`, the 256 px `icon`, `managedBy` and an `error`.

`AppIconUpdater` (same files) runs it from `Services`. Its `Setup` takes functions for the choice, `app_menu_entry`, the active and available color themes, `Theme::dogColors()` and `applied(icon, managedBy)` (which `General::setAppIconApplied()` takes: the login entry's `Icon` follows, see [core](core.md#autostart)). Nothing runs before `begin()`, which `Services` calls after the first frame; `request(delayMs)` runs it again after that delay, and a request while it runs runs it once more when it ends. It is requested at once when `app_icon` or `app_menu_entry` changes and when the AppImage moves, and `kSettleMs` (800 ms) after the color theme switches, the theme list changes, or a `[rail] dog_*` value changes, so going through themes in the picker writes one icon, where it stops. Each run reads the colors on the main thread (`Theme::dogColors()` resolves `@references`; a broken theme gives Ember's), so only the rendering and file writes are on the worker. When it ends, the window icon (`QGuiApplication::setWindowIcon`) becomes the rendered files, or the bundled `resources/logo/icons/` ones for Ember's colors; until then it is the bundled one. A screenshot or UI test run (`LATTIS_SCREENSHOT`, `LATTIS_UI_SCRIPT`) doesn't make the updater unless `XDG_DATA_HOME` is set, so a run on the real home folder can't render into, or clean up, its icons.

### The app icon in other colors

`AppIcon` (`appicon.*`) renders the dog icon in any color theme's `[rail]` dog colors. `Colors` holds the five (`background`, `backgroundEnd`, `coat`, `coatEnd`, `details`); `fromMap()` takes what `Theme::dogColors()` returns and gives Ember's (`ember()`) when any of them is missing or invalid. Gradient direction and `dog_bark` aren't used.

The drawings are two templates, `resources/logo/dog/lattis-dog-icon.svg` and its 16 px drawing `lattis-dog-icon-16px.svg`, made from `lattis-dog-gradient.svg`. `fill(template, colors)` replaces each `{{…}}` placeholder with a `#rrggbb` color: a name (`{{coat}}`, the five in snake case), `{{mix a b t}}` (a toward b by t), or `{{shade a s v}}` (a with its HSV saturation and value multiplied by s and v, at most 1). The neck, barks and shines are mixes and shades of the five, chosen so Ember's land within a few steps of the original drawing's hand-picked colors. An unknown placeholder gives an empty result. The neck path is already cut to the tile's rounded corner, because Qt's SVG image reader ignores `clip-path`. `drawing(colors, size)` is the filled SVG for a size: the 16 px drawing at 24 px and below, the full one above, with a 14-unit margin around the 256-unit tile from 48 px up. `render()` draws it with Qt's SVG image plugin (`QImageReader`, format `svg`; the AppImage keeps `libqsvg`), so Lattis needs no `Qt6::Svg` link. It works off the main thread.

`tools/logo/icons.js` fills the same templates with `Ember.toml`'s literal `dog_*` colors (the same arithmetic, step for step) and renders `resources/logo/icons/lattis-<size>.png` with `rsvg-convert`; `node tools/logo/icons.js <dir>` writes them elsewhere. Qt's and rsvg's antialiasing differ only along edges.

`imageId(colors)` gives the five as `rrggbb` (or `aarrggbb` when not opaque) joined by `/`, and `fromImageId(id)` reads them back, giving Ember's for anything else. `AppIconImageProvider` (`appiconimage.*`), registered as `image://appicon/<id>`, renders that drawing at the requested size off the main thread; Settings → General's App icon picker draws its dogs with it. `image://appicon/wordmark/<light|dark>/<id>` renders `renderWordmark()`: the template `resources/logo/dog/lattis-dog-wordmark.svg` (the icon beside the name) at the requested height, its `{{text}}` a fixed light or dark color and its `{{tittle}}` the background (background end for dark text).

`write(folder, colors)` renders `lattis-<key>-<size>.png` at every size in `sizes()` (16 to 512) into `folder`, skipping files already there, and returns the 256 px file's path (empty on a failure). `key()` is the first 12 hex digits of a SHA-256 of both filled drawings: new colors, or a changed template, give new file names, since desktops cache icons by path. `cleanUp(folder, keep)` deletes the rendered files whose key isn't in `keep` and returns how many; other files there (`lattis.png`, an emulator's icon) are never touched.

### Moving Lattis into the applications folder

`AppLocation` (`applocation.*`, a QML singleton) backs the **Move** button in Settings → General and on the setup guide's Done step. `canMove` is true when `$APPIMAGE` is set, the file isn't already in `~/Applications` or `~/AppImages`, and `AppLocations::moveBlocker()` is empty (file missing, folder not writable, a Gear Lever or AppImageLauncher entry names it, or the folder already has a file of that name). `move()` calls `AppLocations::moveInto()`, a rename into `AppImageInstall::targetFolder` that keeps the file name (a copy and delete across filesystems); the running image stays mounted from the old file, so this is safe while Lattis runs. No restart follows: `Setup::moved` (in `Services`) sets `$APPIMAGE` to the new path, calls `AppUpdate::setAppImage()` so updates replace the new file, and then `General::refreshAutostart()` and the app icon's sync, which rewrite the autostart and menu entries. A Steam shortcut to Lattis is not touched.

## Flatpak

`flatpakinstall.*`:

| Function | What it does |
|---|---|
| `FlatpakInstall::program()` | `$LATTIS_FLATPAK` when set, else `flatpak` on `PATH`; empty when there is none (the Flatpak route isn't offered) |
| `FlatpakInstall::validId(id)` | Letters, digits, `_`, `.` and `-`, not starting with `-`: the only ids passed to `flatpak` |
| `FlatpakInstall::installSteps(id)` | `flatpak remote-add --user --if-not-exists flathub <flatpakrepo URL>`, then `flatpak install --user --noninteractive -y flathub <id>` |
| `FlatpakInstall::uninstallStep(id)` | `flatpak uninstall --user --noninteractive -y <id>`; the app's data in `~/.var/app` stays |
| `FlatpakInstall::failureText(stderr, stdout, code)` | The last non-empty line of stderr, else of stdout, else "flatpak stopped with code N" |

`FlatpakJob` runs a list of steps one after another in a `QProcess` and stops at the first failure. `finished(Result)` has `ok`, `cancelled` and `error`; a program that won't start is "Couldn't run flatpak: …". `cancel()` terminates the running step (and kills it after 3 s); destroying the job kills it. The environment given is the program environment (without the AppImage's own variables), or the app's own when empty.

Without a terminal `flatpak install` prints no percentages, so a Flatpak job has no progress (-1).

## The install record

`~/.local/state/lattis/installs.toml` (`installrecord.*`) says what Lattis installed on this computer, one table per emulator id: `route` (`appimage` or `flatpak`), `file` (the AppImage, or the Flatpak id), `tag`, `sha256`, `asset_id`, `asset_date`, `installed` (the date), `desktop` and `icon` (the menu entry and its icon, when made). A Flatpak record has only `route`, `file` and `installed`. It is in the state dir, not the data dir, because it describes this machine: a backup doesn't carry it.

`InstallRecords::stillThere(record, userFlatpaks)` is what "installed by Lattis" means: the record exists and its AppImage is still a file (or its Flatpak is still in the user installation). A file Gear Lever moved stops counting, and the emulator shows only as found. An unreadable file is a warning and counts as empty; entries without a `route` and a `file` are skipped.

The file, like `game-updates.toml`, is a `TomlRecords<T>` (`tomlrecords.h`): one table per id, each field a row naming its key and member, every value written as text.

## The Installer

`Installer` (`installer.*`) is the QML singleton, created on first use like `Backups`; `Installer::setup()` at startup gives it the state and cache dirs and callbacks: the emulator definitions, the install locations, "look for emulators again" (`Library::scanNow()`), the environment `flatpak` runs with, the trash (`Uninstall::systemTrash`) and "the title of a game running in the emulator with this name" (`GameRunner::runningIn`). The last three are optional. Nothing is made, and nothing reaches the network, until QML uses it.

The singleton is the face of six parts, one job each; it makes them, sends each call to the one whose job it is, and turns their events into its signals:

| Part | Its job |
|---|---|
| `InstallJobs` (`installjobs.*`) | What the others work on: the job list and its start, failure and cancel, the download of a job's AppImage, the two records, the known updates, and the `Setup` callbacks. Its `events` tell the Installer when to rebuild the rows or send a signal |
| `ReleaseLookup` (`releaselookup.*`) | A job's release, from asking (`ReleaseFetcher`) to the picked asset, then on to the check or the download; Install anyway; counting the checks the user asked about |
| `EmulatorInstaller` (`emulatorinstaller.*`) | Install, update, check and uninstall of emulators, and what happens once the AppImage is in place |
| `GameUpdater` (`gameupdater.*`) | The AppImage games: their release sources, checks, the first check's hash, updates and the record |
| `FlatpakRoute` (`flatpakroute.*`) | Installing and uninstalling with `flatpak` |
| `InstallerRows` (`installerrows.*`) | `build()`: the `emulators`, `updates` and `games` maps QML reads, made from the state alone |

Each emulator has at most one job; several emulators can have one at once. A job has a kind (install, update, check, uninstall) and a state. A failure keeps its message until the next job for that emulator or `cancel()`; `retry(id)` runs the failed job again (the same kind, and for an install the same route). **No checksum:** when an install or update finds that the release lists no sha256 for the asset, nothing is downloaded; the job fails with the text above and its row has `unchecked: true`, and the card shows the text. In Settings → Emulators it has only **Dismiss** (no Try again): the AppImage tile's **Install AppImage** calls `installAnyway()` while `unchecked` is set. The Updates dialog (the text under the notes) and a game's Updates card offer **Install anyway**. `installAnyway(id)` downloads that job's asset with the check off, once; `retry()` and a new install ask again. A fixture's made-up file counts as checked. `cancel(id)` stops a job at any step and deletes what it wrote; quitting cancels them all.

`install(id, route)` with route `appimage` (the default): Checking (the release is requested), then Downloading, Extracting and Installing from `AppImageDownload`. With route `flatpak`: Installing, for both steps. When a job ends, the record is written and the library is asked to detect again. Any other route fails.

`emulators` (a `QVariantMap`, id to a map) has a row for each emulator that can install by either route or has a record or a job:

```
state           "idle", "checking", "downloading", "extracting", "installing", "removing" or "failed"
progress        0 to 1 while downloading, -1 when unknown
error           the message of a failure
jobRoute        "appimage" or "flatpak" while a job exists (for its step text), else ""
routes          ["appimage", "flatpak"]: those on offer, AppImage first; flatpak only when the program exists
noFlatpak       the emulator has a Flatpak id but flatpak isn't installed
source          where the AppImage comes from: "GitHub" or a server name
installedByApp  the record exists and its file (or Flatpak) is still there
route           the installed route, when installedByApp
file            the AppImage's path or the Flatpak id, when installedByApp
installed       the date it was installed, when installedByApp
version         the recorded release tag, when installedByApp (empty for a Flatpak)
updateVersion   the newer release's tag (its date without a tag), "" when none is known
upToDate        an installed AppImage checked this session (or just installed) with nothing newer
project         the release's project ("mgba-emu/mgba"), for "installed from"
size            the download's size in bytes while downloading, else 0
canCancel       false only during an AppImage's short Installing step (the rename into place)
```

State changes update it at once; progress is coalesced to about 12 updates a second. `refresh()` re-reads the record, looks for `flatpak` again and checks the files again; the Emulators page calls it, then `checkUpdates()`, when shown.

## Updates

Only for an AppImage Lattis installed; Flatpaks are updated by the system. `startDailyCheck(autoCheck)`, called from `Services` after the first frame (which makes the Installer), runs `checkUpdatesAsked()` 10 s later and then once a day, while `autoCheck` (`[general] check_for_updates`) is on, but not when the last finished check (any, manual too; `<state dir>/update-check.toml`, `last_check`) is under 6 hours old. The updates it found are kept in `<state dir>/found-updates.toml` (rewritten whenever they change, dropped on load when the installed build already is that asset), so a restart inside those 6 hours still lists them (with the release's web page, `url`, which the Updates dialog offers as "Open release page" when it shows one update); the hour-long release cache keeps it from asking GitHub more often.

`updates` lists `{id, name, version, from, notes, size, state}` for every emulator with an `updateVersion` that isn't skipped (`from` is the installed version, `notes` the newer release's body as Markdown, possibly empty, `size` its asset's bytes), for the rail logo's dot, the app menu's update entry and the dialog it opens.

`checkUpdates(id)` fetches the latest release of one emulator (state `checking`, an error shown in the row), and `checkUpdates()` of every installed AppImage, quietly (a failure is only logged). `checkUpdatesAsked()`, behind the notification center's Check for updates, does the same and returns how many emulators it is looking at (0: none installed by Lattis); `updatesChecked(checked, failed)` fires once the last of them has answered, so the UI can say what came of it. The answer is cached an hour in `<cache dir>/releases/<release value with ":" and "/" as "-">.json` (GitHub allows 60 unauthenticated requests an hour); only checks read the cache, an update always asks again.

A release counts as newer when the matching asset's sha256 differs from the recorded one, or, when either side has none (mGBA's release lists no digest), when its id or date differs. Not by tag: DuckStation's is always `latest`. `updateVersion` then holds the release's tag.

`update(id)` runs the install flow into the folder the old file is in, in replace mode. When the new file is in place and the record is written, the old file goes to the trash: the moved-aside copy when the name was the same, else the recorded file. A failure leaves the old file and its record as they were. Refused with "Close <game> first" while a game runs in that emulator. A finished AppImage update emits `emulatorUpdated(name, version, notes, id)` (`id` is the job key: an emulator's id, or `game:<id>`) (the release body, Markdown, possibly empty); `Main.qml` collects them and shows a toast "Updated <name> to <version> · What's new" (or "Updated N emulators") for 10 s, whose link opens `WhatsNewDialog` with the notes (a titled section per emulator when several).

### Games

The same engine updates AppImage games. Both go through one `InstallJobs::Target` (job key, name, source, file patterns, pre-releases, the zip member, and for a game its id and file): `EmulatorInstaller` and `GameUpdater` each build their own, and `ReleaseLookup` and `InstallJobs::download()` run on it, so the release cache, the hour-long reuse (one request per distinct source an hour, whoever asks), the digest rules and the replace-in-place download are shared. A game's job key is `game:<id>`, so it never meets an emulator's id; `update()`, `checkUpdates()`, `cancel()` and `retry()` take it, and `updateGame(id)` and `checkGame(id)` add the prefix. An AppImage mod manager is a game target too: its id is `mod-manager:<id>` (so its job key is `game:mod-manager:<id>`), `InstallGameTarget::manager` is true, and `InstallerRows` marks its update row `kind: "manager"` so the lists name it ("Update 2 mod managers"). `Services` adds `Library::modManagerUpdates()` to the games `InstallSetup` returns; the running check uses the launcher's `mod-manager:` key. `setGameSource()` and `checkGameWith()` take `manager` so a typed source keeps the flag.

`Setup::games` lists the AppImage games with a release source as `GameTarget {id, title, file, source, asset, prereleases}` (`Services` builds it from the library's program files: the game's own `update_source` keys, else the AppImage's `.upd_info`); `Setup::gameRunningTitle(id)` is the title of that game while it runs. `checkUpdates()` with no id looks at every one whose file is there, quietly, before the emulators (the games are checked first); `checkUpdatesAsked()` counts them too.

- **The record**: `~/.local/state/lattis/game-updates.toml` (`GameUpdateRecords`, in `installrecord.*`), one table per game id: `file`, `size`, `sha256`, `asset_id`, `asset_date`, `tag`, `checked`. State dir, like `installs.toml`.
- **First check** (no record, or one for another path or size): the file's sha256 is computed on a worker thread and compared with the release's. Equal: up to date, and the record gets the release's tag, id and date. Different: an update is offered and the record keeps only the file's hash, so the next check compares checksums with no hashing. A release without a digest offers an update of an unknown version (`from` is empty) and writes no record until it is installed. With a record, newer is decided as for emulators: checksums when both exist, else the asset's id or date.
- **`update`** is refused with "Close <title> first" while the game runs, with "Gear Lever manages this AppImage; update it there" (or AppImageLauncher) when a menu entry of theirs holds the file, and when the file is gone or its folder isn't writable. Otherwise `AppImageDownload` runs in the file's folder with `setReplace(true)` and `setTargetName(<the file's name>)`: the new file takes the same path, is made executable, and only after it and its record are in place does the old one go to the trash. A failure or cancel leaves the file and record as they were. The record then holds the new asset's values and the file's real size and hash. A finished update emits `emulatorUpdated(title, tag, notes, "game:<id>")`, like an emulator's, and asks the library to scan again.
- **Skipping**: `InstallRecord::skipped` and `GameUpdateRecord::skipped` (key `skipped`) hold the one update version the user skipped, as the text the UI shows as `updateVersion` (`InstallerRows::versionOf()`: the tag, else the asset date). A found update whose version equals it is skipped: its `emulators` / `games` row keeps `updateVersion`, `notes` and `size` and gets `skipped: true`, but it is left out of `updates` (so the bell, the notification center's rows and the toast ignore it) and listed in `skippedUpdates` instead. A different version is a normal update; the stale value stays in the file until the next install or unskip. `skipUpdate(id)` and `unskipUpdate(id)` take the row id of `updates` (an emulator's id, or a game's job key); a game with no record gets one holding only `skipped`, which `checked()` still treats as unknown. A finished install writes its record afresh, which clears the skip, and removing the game or emulator drops the record with it.
- **`updates`** rows have `kind` (`"emulator"` or `"game"`) and `gameId` (empty for emulators); a game's `id` is its job key.
- **`games`** (gameId to a map, for games with a job, a known update or a check this session): `state`, `progress`, `error`, `version` (the recorded tag), `updateVersion`, `upToDate`, `matched` (the last check read the release) and `match` (the release file the pattern picked; empty when none did), `notes`, `size`, `source`, `canCancel`.
- **Properties' Updates card** (`EditorUpdatesCard`) checks and updates with what is typed, before Save: `setGameSource(id, file, title, source, asset, prereleases)` makes that a game's target in `gameTargets()` (it replaces the saved one, or adds a game with none), `checkGameWith()` sets it and checks (not quietly, so a failure stays in `games` for the card), and `forgetGameSource(id)` drops it when the editor closes, with the check's answer unless the saved source is the same or a job runs. `sourceFromText(text)` is `ReleaseSources::fromUrl()`: `https://github.com/<owner>/<repo>` (also `/releases`, `.git`, a query), `gitlab.*` hosts' project addresses (the part from `/-/` on dropped) become `github:` / `gitlab:` sources, anything else is empty.

## Uninstall

`uninstall(id)` works only on what Lattis installed (the record, still there): "<emulator> wasn't installed by Lattis…" otherwise. An AppImage goes to the trash, with its menu entry; a Flatpak is removed with `flatpak uninstall` (state `removing`) and keeps its data. The record is deleted and the library detects again. Refused with "Close <game> first" while a game runs in that emulator.

## ffmpeg

`FfmpegTool` (`ffmpegtool.*`) is the QML singleton that finds, downloads and removes the `ffmpeg` Steam clips are remuxed with (see [steam](steam.md)). It reuses the release parsing and `AppImageDownload` above; it is created on first use, and nothing reaches the network until `install()` runs (only the Install ffmpeg button calls it).

- **`path()`**: Lattis's own copy (`<toolsDir>/ffmpeg/bin/ffmpeg`, see `AppPaths::toolsDir()`), else `ffmpeg` on `PATH`, else empty. `FfmpegTool::resolve(toolsDir)` is the same lookup without the object. `refresh()` looks again (the Settings page and the viewer call it when shown).
- **The download**: the `latest` release of `github:BtbN/FFmpeg-Builds`, asset `ffmpeg-master-latest-linux64-lgpl-shared.tar.xz` (`…linuxarm64…` on arm64; `FfmpegInstall::assetName(cpu)`, empty for any other CPU). The versioned names in the same release aren't matched. A release that lists no sha256 for it is refused, as the result is run. The size (about 67 MB) is `size` once the release is known.
- **`install()`**: Checking (the release), Downloading (`AppImageDownload::setDownloadOnly(true)`: https only, size and sha256 checked, the archive left as the partial file), Installing: the archive is unpacked on a worker thread into `<toolsDir>/.ffmpeg.partial/` by `FfmpegInstall::extract()`, which keeps only `bin/ffmpeg`, `lib/*.so.*` (with their version links, which may only point at a file in the same folder; ffmpeg finds them through its RPATH `$ORIGIN/../lib`) and `LICENSE.txt`, and refuses paths leading outside the folder, other links and anything over 1 GiB. Then `ffmpeg -version` is run once from the partial folder (10 s limit, the program environment), and only if it starts and answers `ffmpeg version …` does the folder replace `<toolsDir>/ffmpeg`. A copy that won't start (a missing system library) fails with its first stderr line and leaves the old copy alone.
- **State** (`state`): `idle`, `checking`, `downloading`, `installing` or `failed` (`error` says why, in one line; `install()` clears it). `progress` is 0 to 1 while downloading, -1 otherwise. `available`, `ownCopy` (Lattis installed the copy in use) and `path` are updated when a job ends.
- **`cancel()`** stops any step and deletes the partial archive and folder; it also clears a failure. Quitting cancels. **`remove()`** deletes the own copy (refused while a job runs); a failure to delete is a `failed` state.
- **No update check**: the tag never changes and a working copy is kept until the user removes it.

An answer or an archive over [the download's limits](#the-download) fails the install and leaves a copy already there alone.

Test hooks (set before `install()`): `setReleaseUrl()` answers the release from another address, `setAssetName()` picks another asset, `setRelaxed(true)` allows `http:` and `file:` downloads.

## Updating Lattis

`AppUpdate` (`appupdate.*`) is the QML singleton that finds a newer Lattis in the public repo's GitHub releases (`github:mines-cmd/lattis`, asset `Lattis-*-x86_64.AppImage`; the `.zsync` next to it is for Gear Lever and AppImageUpdate), downloads it over the running AppImage and offers to restart. `AppUpdate::setup()` at startup gives it the state and cache dirs, `$APPIMAGE`, the menu entries' folder and callbacks (the `[general]` settings, the trash, the running game's title, the restart); it is created on first use, and `startDailyCheck()` from `Services` makes it after the first frame.

- **`available`**: the build has `-DLATTIS_UPDATES=ON` (`tools/appimage.sh --update-info` passes it) and `$APPIMAGE` is set. Without it nothing is checked, downloaded or shown. A local test AppImage, built without `--update-info`, never offers to replace itself.
- **Newer**: `Versions::newer(candidate, current)` (`versions.*`, pure) compares the numbers of the release tag (`v1.2.0` = 1.2.0) with `QCoreApplication::applicationVersion()`, padding the shorter with zeros (`1.2` = `1.2.0`, `1.10` > `1.9`). A tag that isn't dotted numbers is never newer. GitHub's latest-release answer already leaves out drafts and prereleases.
- **`check(quiet)`**: one request to the latest-release API (state `checking`; a quiet check may use an answer under an hour old, a manual one always asks), cached in `<cache dir>/releases/app-update.json`; a failure is the `failed` state with `error`, or only a log line when `quiet`. A found release sets `latestVersion`, `hasUpdate`, `size`, `notes` (the release body, Markdown) and `releasePage`, and writes the time to `<state dir>/app-update.toml` (`last_check`; an answer from the cache doesn't). Only that time is kept, not what the check found, so a start less than a day after a check (by any version, since they share the state dir) asks again with `check(true, 86400)`, answered from the cache.
- **`startDailyCheck(delayMs)`**: after `delayMs` (10 s from `Services`), a quiet check when `[general] check_for_updates` is on and the last check is over a day old; it looks again a day later (or when the last one will be a day old).
- **`update()`**: refused with the `replaceBlocker` text when the file can't be replaced, and with "no checksum" when the release lists no sha256 for the AppImage (Lattis's own update never has an Install anyway; `noChecksum` is true as soon as the check finds such a release, and the dialog says so and offers the release page instead of Update). Otherwise an `AppImageDownload` into the running file's folder with `setReplace(true)` and `setTargetName(<the running file's name>)`, so the new file takes the **same path** as `$APPIMAGE` and every menu entry, autostart entry, Steam shortcut and Gear Lever entry that points at it keeps working. Replacing the running file is safe: the mounted image keeps the old one open. The old file (`Result::replaced`) goes to the trash; the state is then `ready`. A bad checksum or a cut download fails and leaves the old file. `cancel()` stops it and deletes the partial file.
- **`canReplace`, `replaceBlocker`**: `AppUpdates::replaceBlocker(appImage, applicationsDir)` says why not: the file isn't there, its folder can't be written to, or a `gearlever_*.desktop` / `appimagekit_*.desktop` entry names the file (Gear Lever and AppImageLauncher manage it and would put the old one back). The UI then offers `releasePage` instead of Update.
- **`skip()`** stores `latestVersion` in `[general] skipped_update`; `skipped` is true while the newest release is that one. A newer release shows again. `unskip()` clears it; `notify` stays `hasUpdate && !skipped`, while About and Settings → General show a skipped update (`hasUpdate`) with an Unskip link.
- **`restart()`**: only in `ready`, and not while a game runs (`runningGame` is its title, for "Close <game> first"); it calls the restart callback (`Restart::start()`, then quit). A game running doesn't stop the download.

- **`whatsNewVersion`, `whatsNewNotes`, `dismissWhatsNew()`**: when a download finishes, the release notes go to `<cache dir>/update-notes.md` and the version to `<state dir>/app-updated.toml`. The first start whose version equals it (a "Later" leaves the old version running, so it waits) exposes both; `Main.qml` shows a toast "Updated to 1.2 · What's new" for 10 s, whose link opens `WhatsNewDialog`, and dismisses the marker at once so it shows once. A marker older than the running version is deleted.
- **`notesBlocks(markdown, style)`** (static): release notes as parts for `ReleaseNotes` to stack, styled after GitHub's: `{type: "html", html, chips}` for text (a `Text.RichText` label shows it: spaced headings with a rule under h1 and h2 (each heading is a part of its own with `rule: true`, and QML draws the 1 px line), line height, inline code padded with no-break spaces and reported as `chips` (character ranges) for QML to draw rounded, dimmed indented quotes, and links in the link color, which has to be written into the HTML because `RichText` ignores a label's `linkColor`), `{type: "table", rows: [[{html, chips}]]}` (the first row is the header; a short row's stretched last cell is split back) and `{type: "code", text}`. Tables and code blocks are parts of their own because rich text can't pad or round them; QML draws them. `style` is a map: `link`, `quoteText` (colors), `lineHeight` (percent) and `repo` (the release page's URL: a bare commit hash, as GitHub shows one, becomes a code link of its first seven characters to that repository's commit; `UpdateRowsDialog` passes its row's `url`, the What's new window has none and leaves hashes as they are). The parts are made from copies of ranges of the formatted document, since a fragment's own `toHtml` leaves out the paragraph spacing. The dialogs pass `game_editor.update_notes_*` and `link_color`, in a binding, so an open dialog follows a theme change.

`state` is `idle`, `checking`, `downloading`, `ready` or `failed`; `progress` is 0 to 1 while downloading. `cancel()` also clears a failure.

Test hooks (tests and screenshots): `setReleaseUrl()` answers the release from another address (`file:` or `http:`), `setRelaxed(true)` allows `http:` and `file:` downloads, `setCurrentVersion()`, `setPace()`, `setTransferTimeout()` (how long the release request may stall, 15 s by default). With `LATTIS_INSTALL_FIXTURES` set, `LATTIS_UPDATE_RELEASE=<release JSON file or URL>` does the first two and `LATTIS_UPDATE_APPIMAGE=<file>` stands in for `$APPIMAGE` (and makes the feature available); both are ignored otherwise, so nothing can point a real run at them. In a screenshot run `LATTIS_UPDATE=check` checks a quarter through the delay and `=update` also starts the download halfway (paced in 40 steps of 60 ms, so give a delay of 7000 or so to see "ready"); `LATTIS_ACTION=update_app` opens the dialog.

## Testing hooks

`LATTIS_INSTALL_FIXTURES=<dir>` makes the Installer read the release from `<dir>/<release value with ":" and "/" as "-">.json` (`github-mgba-emu-mgba.json`) after a short delay, and download the asset from `<dir>/<asset name>` as a `file:` URL. With no such file it makes a script that sleeps (2 MB, no checksum) under the cache dir. The download is paced (40 steps of 60 ms), so the progress shows. Fixtures skip the release cache. `setTransferTimeout(ms)` shortens the 15 s the release request may stall, so a test sees the timeout quickly. `LATTIS_UPDATE=<emulator id or game:<game id>>,...` (a screenshot hook) starts those updates three quarters through the screenshot delay; give a game's one a delay of about 8000 to catch its download.

`LATTIS_INSTALL=<id>[/<route>],…` starts those installs three quarters through a screenshot's delay, before `LATTIS_OPEN_SETTINGS` opens the Emulators page, so the page shows them running (with the fixtures, an emulator with no canned release shows a failure).

`LATTIS_FLATPAK=<program>` runs that program instead of `flatpak` (a script; the tests' logs its arguments and makes or removes the app's folder in the fake user installation).

Tests and screenshots set `HOME` to a scratch folder, so nothing is installed for real.

## Files

| File | What it holds |
|---|---|
| `releasesource.*` | `ReleaseSource`, `Release`, `ReleaseAsset`; parsing a `release` value and the two APIs' JSON; asset patterns; a pasted repository URL as a source (`fromUrl`) |
| `releasefetcher.*` | `ReleaseFetcher::fetch()`, `Call`, `read()` and `setAuth()` |
| `githubauth.*` | `GitHubAuth`: the device flow sign-in and its token |
| `archiveunpacker.*` | `ArchiveUnpacker` |
| `tomlrecords.h` | `TomlRecords<T>` |
| `appimageupdateinfo.*` | `AppImageUpdateInfo`: `readSection()`, `parse()`, `read()` |
| `appimageinstall.*` | `AppImageDownload`; `targetFolder()`, `isArchive()`, `takeProgress()`, `extractOne()` |
| `applocation.*` | `AppLocation` and `AppLocations::moveInto()`, `moveBlocker()`: moving Lattis's own AppImage into the applications folder |
| `appicon.*` | `AppIcon::Colors`, `ember()`, `fromMap()`, `imageId()`, `fromImageId()`, `fill()`, `drawing()`, `render()`, `key()`, `fileName()`, `write()`, `cleanUp()`: the app icon in a theme's dog colors |
| `appiconimage.*` | `AppIconImageProvider`: `image://appicon/<colors>`, the app icon in those colors at any size; `wordmark/...` the logo with the name |
| `appiconsync.*` | `AppIconSync::chosenColors()`, `Job`, `Result`, `run()`, and `AppIconUpdater`: applying `app_icon` to the menu entries and the window |
| `exeiconimage.*` | `ExeIconImageProvider`: `image://exeicon/<percent-encoded path>`, a Windows program's own icon (`PeIcon`) |
| `desktopentry.*` | `DesktopEntry::make()`, `rewrite()`, `withIcon()`, `remove()`, `ensureOwn()`, `removeOwn()`, and the user copy (`userCopyPath()`, `isUserCopy()`, `systemEntry()`, `ensureUserCopy()`, `removeUserCopy()`): the AppImage's menu entry, and Lattis's own |
| `flatpakinstall.*` | `FlatpakJob` and the `FlatpakInstall` helpers |
| `installrecord.*` | `InstallRecord`; reading, writing and judging `installs.toml`; `GameUpdateRecord` for `game-updates.toml` |
| `installer.*` | The `Installer` singleton |
| `installjobs.*` | `InstallJobs`, `InstallSetup`, `InstallGameTarget` |
| `releaselookup.*` | `ReleaseLookup` |
| `emulatorinstaller.*` | `EmulatorInstaller` |
| `gameupdater.*` | `GameUpdater` |
| `flatpakroute.*` | `FlatpakRoute` |
| `installerrows.*` | `InstallerRows::build()` |
| `ffmpegtool.*` | The `FfmpegTool` singleton; `FfmpegInstall::assetName()` and `extract()` |
| `versions.*` | `Versions::parse()` and `newer()` |
| `appupdate.*` | The `AppUpdate` singleton; `AppUpdates::replaceBlocker()` |

## QML reference

```
Installer.emulators           the map above
Installer.install(id, route)  route defaults to "appimage"; "flatpak" is the other
Installer.update(id)
Installer.setChannel(id, prereleases, nightlies)  an AppImage emulator's channel; drops the found update and checks again; its row carries prereleases, nightlies and installedPrerelease
Installer.skipUpdate(id)      hides that update version until a different one comes out; unskipUpdate(id) undoes it; skippedUpdates lists them
Installer.uninstall(id)
Installer.checkUpdates(id)    no id: every installed AppImage, quietly
Installer.checkUpdatesAsked() same, and updatesChecked(checked, failed) says when it is over
Installer.retry(id)           runs a failed job again
Installer.installAnyway(id)   downloads a job whose release lists no checksum (row field `unchecked`), unchecked, once
Installer.cancel(id)          also clears a failure
Installer.refresh()
Installer.review(gameId)     asks Main.qml to open the Updates dialog on that game (no id: on every update); reviewRequested(gameId)
Installer.checkableGames()   how many AppImage games have a release source

AppUpdate.available           a release AppImage: the rest does nothing when false
AppUpdate.state               "idle", "checking", "downloading", "ready" or "failed"
AppUpdate.hasUpdate           a newer release is known
AppUpdate.noChecksum          that release lists no checksum for the AppImage, so Update would refuse it
AppUpdate.latestVersion       "1.2" while hasUpdate, else ""
AppUpdate.skipped             that version is the one the user skipped
AppUpdate.size                the download's size in bytes
AppUpdate.notes               the release notes (Markdown)
AppUpdate.progress            0 to 1 while downloading, -1 otherwise
AppUpdate.error               the message of a failure
AppUpdate.notice              said with the ready card: the old build the trash refused, and its folder
AppUpdate.canReplace          the running file can be replaced
AppUpdate.replaceBlocker      why not
AppUpdate.releasePage         the release's page on GitHub
AppUpdate.runningGame         title of a running game (Restart waits), else ""
AppUpdate.check(quiet)
AppUpdate.update()
AppUpdate.cancel()            also clears a failure
AppUpdate.skip()
AppUpdate.restart()

FfmpegTool.state              "idle", "checking", "downloading", "installing" or "failed"
FfmpegTool.progress           0 to 1 while downloading, -1 otherwise
FfmpegTool.error              the message of a failure
FfmpegTool.path               the ffmpeg to run, "" when there is none
FfmpegTool.available          path is not empty
FfmpegTool.ownCopy            the copy in use is the one Lattis installed
FfmpegTool.size               the download's size in bytes once known, else 0
FfmpegTool.install()
FfmpegTool.cancel()           also clears a failure
FfmpegTool.remove()
FfmpegTool.refresh()

GitHubAuth.status             SignedOut, Waiting, CodeExpired or SignedIn
GitHubAuth.userCode           the code to enter while Waiting, else ""
GitHubAuth.verificationUrl    where to enter it
GitHubAuth.login              who signed in, "" when signed out or GitHub didn't say
GitHubAuth.error              why the last sign-in failed, else ""
GitHubAuth.keyringAvailable   false: no Secret Service, the sign-in lasts until Lattis quits
GitHubAuth.keyringRefused     the keyring refused the write, same result
GitHubAuth.startSignIn()
GitHubAuth.cancel()           gives up a sign-in under way
GitHubAuth.signOut()
```
