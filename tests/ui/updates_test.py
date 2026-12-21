import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "CMakeLists.txt")) as f:
    VERSION = re.search(r"project\(Lattis VERSION ([\d.]+)", f.read()).group(1)

# The daily check starts 10 s after the first frame.
CHECKED = "wait 11500\n"
# F6 opens the notification center wherever the bell is, with no animation.
POPOVER = "key F6\nwait 600\n"
# About's version link is styled text, so the item's text holds the number inside a font tag.
ABOUT_VERSION = "expect-has >" + VERSION + "</font>\n"
ABOUT = "key F10\nwait 500\nclick About Lattis\nwait 600\n" + ABOUT_VERSION
UPDATE_NOTICE = "expect-has Update available\nexpect-has 99.0.0\nexpect Update\n"


def release(tag, assets=True):
    name = f"Lattis-{tag}-x86_64.AppImage"
    return json.dumps({
        "tag_name": f"v{tag}",
        "published_at": "2026-11-01T10:00:00Z",
        "body": "## What's new\n- a thing",
        "assets": [{"id": 1, "name": name, "size": 9, "digest": "sha256:" + "ab" * 32,
                    "browser_download_url": f"https://example.invalid/{name}"}] if assets else [],
    })


def scenario(name, steps, body=None, enabled=True):
    def setup(dirs):
        dirs.use_demo()
        if body is not None:
            dirs.write("../release.json", body)
        if enabled:
            appimage = os.path.join(dirs.root, "Lattis.AppImage")
            with open(appimage, "w") as f:
                f.write("old")
            dirs.env.update({
                "LATTIS_INSTALL_FIXTURES": os.path.join(dirs.root, "fixtures"),
                "LATTIS_UPDATE_RELEASE": os.path.join(dirs.root, "release.json"),
                "LATTIS_UPDATE_APPIMAGE": appimage,
            })

    return Scenario(name, steps, setup)


# Emulators Lattis installed, each with a newer release waiting in the fixtures.
EMULATORS = {
    "mgba": ("github-mgba-emu-mgba.json", "mGBA-0.10.5-appimage-x64.appimage", "mGBA-0.10.6-appimage-x64.appimage",
             "0.10.5", "0.10.6"),
    "duckstation": ("github-stenzek-duckstation.json", "DuckStation-x64.AppImage", "DuckStation-x64.AppImage",
                    "v0.1-1", "v0.1-2"),
}


def emulator_updates(*ids):
    def setup(dirs):
        dirs.use_demo()
        fixtures = os.path.join(dirs.root, "fixtures")
        os.makedirs(fixtures)
        applications = os.path.join(dirs.home, "Applications")
        os.makedirs(applications)
        records = ""
        for id in ids:
            release_file, old, new, old_tag, new_tag = EMULATORS[id]
            with open(os.path.join(applications, old), "w") as f:
                f.write("old")
            with open(os.path.join(fixtures, release_file), "w") as f:
                json.dump({"tag_name": new_tag, "body": f"## {id}\n- a change in {new_tag}",
                           "assets": [{"id": 2, "name": new, "size": 9, "updated_at": "2026-11-01T10:00:00Z",
                                       "digest": "sha256:" + "ab" * 32,
                                       "browser_download_url": f"https://example.invalid/{new}"}]}, f)
            records += (f'[{id}]\nroute = "appimage"\nfile = "{os.path.join(applications, old)}"\ntag = "{old_tag}"\n'
                        'asset_id = "1"\nasset_date = "2026-10-01T10:00:00Z"\n\n')
        state = os.path.join(dirs.root, "state", "lattis")
        os.makedirs(state)
        with open(os.path.join(state, "installs.toml"), "w") as f:
            f.write(records)
        dirs.env["LATTIS_INSTALL_FIXTURES"] = fixtures

    return setup


def emulators_and_lattis(*ids):
    """Emulator updates and a newer Lattis release waiting together."""
    def setup(dirs):
        emulator_updates(*ids)(dirs)
        dirs.write("../release.json", release("99.0.0"))
        appimage = os.path.join(dirs.root, "Lattis.AppImage")
        with open(appimage, "w") as f:
            f.write("old")
        dirs.env.update({
            "LATTIS_UPDATE_RELEASE": os.path.join(dirs.root, "release.json"),
            "LATTIS_UPDATE_APPIMAGE": appimage,
        })

    return setup


def manager_update(dirs):
    """The demo plus an AppImage mod manager with its own release source and a newer release waiting."""
    dirs.use_demo()
    program = os.path.join(dirs.home, "Applications", "Grimoire.AppImage")
    os.makedirs(os.path.dirname(program))
    with open(program, "wb") as f:
        f.write(b"\x7fELF" + bytes(4) + b"AI\x02" + bytes(60))
    os.chmod(program, 0o755)
    dirs.write("library/mod-managers/grimoire.toml",
               f'name = "Grimoire"\nexe = "{program}"\ngames = []\nupdate_source = "github:ayozetr/grimoire"\n'
               'update_asset = "Grimoire-*.AppImage"\n')
    fixtures = os.path.join(dirs.root, "fixtures")
    os.makedirs(fixtures)
    with open(os.path.join(fixtures, "github-ayozetr-grimoire.json"), "w") as f:
        json.dump({"tag_name": "2.0", "body": "## Grimoire\n- a change in 2.0",
                   "assets": [{"id": 2, "name": "Grimoire-2.0.AppImage", "size": 9,
                               "updated_at": "2026-11-01T10:00:00Z", "digest": "sha256:" + "ab" * 32,
                               "browser_download_url": "https://example.invalid/Grimoire-2.0.AppImage"}]}, f)
    dirs.env["LATTIS_INSTALL_FIXTURES"] = fixtures


EDIT_MANAGER = ("key Ctrl+Comma\nwait 800\nexpect General\nclick Mod managers\nwait 500\n"
                "click-first More\nwait 300\nclick Edit…\nwait 600\nexpect Edit mod manager\n")

SCENARIOS = [
    Scenario("an AppImage mod manager with a newer release is offered as an update",
             [(CHECKED + POPOVER + "expect Grimoire\nexpect-has 2.0\nclick-first Grimoire\nwait 800\n"
               + "expect Release notes\nexpect-has Mod manager ·\nexpect-has a change in 2.0\n", None)],
             manager_update),
    Scenario("the mod manager dialog has an Updates card that checks with the typed source",
             [("wait 600\n" + EDIT_MANAGER + "expect Updates\nexpect Source\nexpect Release file name\n"
               + "click Check now\nwait 4000\nexpect-has Update available: 2.0\n", None)],
             manager_update),
    Scenario("several emulator updates open one dialog with the notes and update one after another",
             [(CHECKED + POPOVER + "click Release notes\nwait 800\nexpect Release notes\nexpect-has 2 updates waiting\n"
               + "expect-not Notifications\nexpect-not-has Lattis updates last\n"
               # The first row with notes starts open, and each says what kind it is.
               + "expect-has Emulator ·\nexpect-has a change in v0.1-2\nexpect-not-has a change in 0.10.6\n"
               + "click mGBA\nwait 500\nexpect-has a change in 0.10.6\nexpect-not-has a change in v0.1-2\n"
               # Update all closes the dialog and brings the popover back, where the rows finish into Recent.
               + "click Update all\nwait 1200\nwait 7000\nexpect Notifications\nexpect-not Release notes\n"
               + "expect-not Update all\nexpect-not UPDATES\nexpect RECENT\n"
               + "expect Updated DuckStation to v0.1-2\nexpect Updated mGBA to 0.10.6\n", None)],
             emulator_updates("mgba", "duckstation")),
    Scenario("one emulator update opens the Release notes window on its row, and Update goes back to the popover",
             [(CHECKED + POPOVER + "click-first mGBA\nwait 800\nexpect Release notes\nexpect-has 1 update waiting\n"
               + "expect-has a change in 0.10.6\nexpect-not Notifications\nclick Update\nwait 1500\n"
               + "expect Notifications\nexpect-has Updated to 0.10.6\n", None)],
             emulator_updates("mgba")),
    Scenario("a row's ⋯ in the Release notes window skips it, and the rest stay",
             [(CHECKED + POPOVER + "click Release notes\nwait 800\nclick-first More\nwait 400\nexpect Skip this version\n"
               + "expect-has Go to\nexpect-has Comes back when there's a version newer than\n"
               + "click Skip this version\nwait 800\nexpect-has 1 update waiting\nexpect Release notes\n"
               + "expect-not Skip this version\n", None)],
             emulator_updates("mgba", "duckstation")),
    Scenario("Release notes from the Updates heading shows Lattis first, then the other updates, and Update all keeps Lattis last",
             [(CHECKED + POPOVER + "click Release notes\nwait 800\nexpect Release notes\nexpect-has 2 updates waiting\n"
               + "expect Lattis 99.0.0\nexpect-has a thing\nexpect-has OTHER UPDATES\nexpect-not Show notes\n"
               + "expect-has Lattis updates last and asks before it restarts.\nexpect Later\nexpect Update all\n", None)],
             emulators_and_lattis("mgba")),
    Scenario("Release notes opened for one update scrolls to it, with Lattis's notes closed behind Show notes",
             [(CHECKED + POPOVER + "click-first mGBA\nwait 800\nexpect Release notes\nexpect Lattis 99.0.0\n"
               + "expect-has a change in 0.10.6\nexpect-not-has a thing\nclick Show notes\nwait 500\nexpect-has a thing\n"
               + "expect-not Show notes\n", None)],
             emulators_and_lattis("mgba")),
    Scenario("with only a Lattis update the Release notes window shows just its section",
             [(CHECKED + POPOVER + "click Release notes\nwait 800\nexpect Release notes\nexpect-has 1 update waiting\n"
               + "expect Lattis 99.0.0\nexpect-has a thing\nexpect-not-has OTHER UPDATES\nexpect Later\nexpect Update\n", None)],
             emulators_and_lattis()),
    Scenario("the bell's tooltip counts the updates and the badge is a dot, not a number",
             [(CHECKED + "hover Notifications: 2 updates (F6)\nwait 1200\nexpect-has Notifications: 2 updates\n", None)],
             emulator_updates("mgba", "duckstation")),
    Scenario("Update on a row updates it in place, then it folds into Recent, which stays after a restart",
             [(CHECKED + POPOVER + "expect-has 0.10.5 → 0.10.6\nclick Update\nwait 1500\nexpect-has Updated to 0.10.6\n"
               + "wait 4000\nexpect RECENT\nexpect Updated mGBA to 0.10.6\nexpect-not UPDATES\nexpect All caught up\n", None),
              (POPOVER + "expect RECENT\nexpect Updated mGBA to 0.10.6\nexpect-not UPDATES\n", None)],
             emulator_updates("mgba")),
    Scenario("a Recent update opens its notes read-only, and × removes the entry",
             [(CHECKED + POPOVER + "click Update\nwait 6000\nclick Updated mGBA to 0.10.6\nwait 800\n"
               + "expect-has Updated just now\nexpect-has a change in 0.10.6\nexpect Close\nexpect-not Update\n"
               + "click Close\nwait 600\n" + POPOVER + "expect Updated mGBA to 0.10.6\nhover Updated mGBA to 0.10.6\n"
               + "wait 400\nclick Remove\nwait 600\nexpect-not Updated mGBA to 0.10.6\nexpect-not RECENT\n", None)],
             emulator_updates("mgba")),
    Scenario("Hide until a newer version in a row's menu skips it, also after a restart",
             [(CHECKED + POPOVER + "hover mGBA\nwait 400\nclick More\nwait 400\nexpect-has Release notes for 0.10.6\n"
               + "click Hide until a newer version\nwait 800\nexpect-not UPDATES\nexpect All caught up\n", None),
              (CHECKED + POPOVER + "expect-not UPDATES\nexpect All caught up\n", None)],
             emulator_updates("mgba")),
    Scenario("Clear empties Recent",
             [(CHECKED + POPOVER + "click Update\nwait 6000\nexpect RECENT\nhover Updated mGBA to 0.10.6\nwait 400\nclick Clear\nwait 600\n"
               + "expect-not RECENT\n", None)],
             emulator_updates("mgba")),
    scenario("a newer release shows the notice in About and no entry in the app menu",
             [(CHECKED + "key F10\nwait 500\nexpect-not-has Update to 99.0.0\nclick About Lattis\nwait 600\n"
               + UPDATE_NOTICE, None)],
             release("99.0.0")),
    scenario("a newer release shows the Lattis card with only Update, and Skip this version is in its ⋯ menu",
             [(CHECKED + POPOVER + "expect Lattis 99.0.0\nexpect-has You have " + VERSION + "\nexpect-not Skip this version\n"
               + "expect-not What's new\nexpect Update\nexpect Release notes\nhover Lattis 99.0.0\nwait 400\nclick More\nwait 400\n"
               + "expect Skip this version\nexpect Update settings…\n", None)],
             release("99.0.0")),
    scenario("skipping the release from the notification center hides it, also after a restart",
             [(CHECKED + POPOVER + "expect Lattis 99.0.0\nhover Lattis 99.0.0\nwait 400\nclick More\nwait 400\nclick Skip this version\nwait 800\n"
               + "expect-not Lattis 99.0.0\n"
               + "expect All caught up\n", None),
              (CHECKED + POPOVER + "expect-not Lattis 99.0.0\nexpect All caught up\n", None)],
             release("99.0.0")),
    scenario("the Lattis card's Update starts the download, and a failed one says so with Try again",
             [(CHECKED + POPOVER + "click Update\nwait 1500\nexpect-has The download failed\nexpect Try again\n"
               + "expect Lattis 99.0.0\n", None)],
             release("99.0.0")),
    scenario("the notice's Update button opens the update dialog",
             [(CHECKED + ABOUT + "click Update\nwait 800\nexpect-has 99.0.0\nexpect-not-has Update available\n", None)],
             release("99.0.0")),
    scenario("the same release shows no notice",
             [(CHECKED + "key F10\nwait 500\nexpect About Lattis\nexpect-not-has Update to\n"
               + "click About Lattis\nwait 600\n" + ABOUT_VERSION + "expect-not-has Update available\n", None)],
             release("0.0.1")),
    scenario("a release without an AppImage fails the check quietly",
             [(CHECKED + ABOUT + "expect-not-has Update available\n", None)],
             release("99.0.0", assets=False)),
    scenario("an unreadable answer fails the check quietly",
             [(CHECKED + ABOUT + "expect-not-has Update available\n", None)],
             "{ this is not json"),
    scenario("an empty answer fails the check quietly",
             [(CHECKED + ABOUT + "expect-not-has Update available\n", None)],
             ""),
    scenario("a missing release file fails the check quietly",
             [(CHECKED + ABOUT + "expect-not-has Update available\n", None)]),
    scenario("a build that can't update shows no notice, even with a newer release around",
             [(CHECKED + ABOUT + "expect-not-has Update available\n", None)],
             release("99.0.0"), enabled=False),
]

sys.exit(run_scenarios(SCENARIOS))
