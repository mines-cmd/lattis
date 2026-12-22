import datetime
import hashlib
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

# The Settings pages that settings_test only opens: each scenario uses one and checks the file it writes,
# and where it changes the library, what the main window does with it.

FIRST = "expect Mario Kart 8 Deluxe\nexpect Pikmin 4\nexpect Hades\n"
OPEN = FIRST + "key Ctrl+Comma\nwait 800\nexpect General\n"
CLOSE = "key Ctrl+W\nwait 400\nexpect-not General\n"
KEYBOARD = OPEN + "click Keyboard\nwait 600\nclick Search shortcuts\ntype favorite\nwait 600\n"
OPEN_NO_STEAM = OPEN.replace("expect Hades\n", "")
LIBRARY = OPEN + "click-first Library\nwait 600\n"
MARIO_KART = "switch-mario-kart-8-deluxe.toml"
# The page is taller than the window: a search brings a tag's row, and its tooltip-only buttons, to the top.
SEARCH_PARTY = "click Search tags, games and problems\ntype Party\nwait 600\n"


def demo(dirs):
    dirs.use_demo()


def read(dirs, *parts):
    path = os.path.join(dirs.data, *parts)
    if not os.path.exists(path):
        return ""
    with open(path) as f:
        return f.read()


def has(where, *present, absent=()):
    """where: the path under the data dir."""
    def check(result, dirs):
        text = read(dirs, *where.split("/"))
        return ([f"{where} lacks: {line}" for line in present if line not in text]
                + [f"{where} still has: {line}" for line in absent if line in text])
    return check


def both(*checks):
    def check(result, dirs):
        return [problem for c in checks for problem in (c(result, dirs) or [])]
    return check


def exists(where, wanted=True):
    def check(result, dirs):
        if os.path.exists(os.path.join(dirs.data, *where.split("/"))) != wanted:
            return [f"{where} " + ("isn't there" if wanted else "is still there")]
    return check


def trashed(name):
    """The scenario's own trash (XDG_DATA_HOME is a scratch folder), never the user's."""
    def check(result, dirs):
        if not os.path.exists(os.path.join(dirs.root, "share", "Trash", "files", name)):
            return [f"{name} isn't in the trash"]
    return check


def own_theme(dirs):
    dirs.use_demo()
    dirs.write("themes/Mine.toml", 'colors = "Ember"\nstyle = "Soft"\n')


MOD_MANAGERS = OPEN + "click Mod managers\nwait 600\n"


def one_manager(dirs):
    dirs.use_demo()
    dirs.write("library/mod-managers/mo2.toml",
               'name = "Mod Organizer 2"\nexe = "/usr/bin/true"\ngames = ["linux-supertuxkart"]\n')


def two_own_themes(dirs):
    own_theme(dirs)
    dirs.write("themes/Yours.toml", 'colors = "Nord"\nstyle = "Soft"\n')


APPEARANCE = OPEN + "click Appearance\nwait 600\n"


def hidden_kirby(dirs):
    dirs.use_demo()
    path = os.path.join(dirs.data, "library", "games", "switch-kirby-and-the-forgotten-land.toml")
    with open(path, "a") as f:
        f.write("\nhidden = true\n")


PLATFORMS = OPEN + "click Platforms\nwait 600\nexpect Search platforms\n"
# A new emulator's row opens on its own.
ADD_EMULATOR = (OPEN + "click Emulators\nwait 600\nclick-first Add emulator\nwait 500\ntype My Emu\nwait 300\n"
                "click Add\nwait 800\n")


def ids_in(dirs):
    return re.findall(r'^id = "([^"]+)"', read(dirs, "library", "platforms.toml"), re.M)


def platform_ids(*ids):
    """platforms.toml has exactly these platforms, in this order."""
    def check(result, dirs):
        found = ids_in(dirs)
        return [] if found == list(ids) else [f"platforms.toml has {found}, not {list(ids)}"]
    return check


def linux_moved_up(result, dirs):
    found = ids_in(dirs)
    return [] if sorted(found) == sorted(DEMO_PLATFORMS) and found[-1] != "linux" else [
        f"platforms.toml has {found}: Linux didn't move up"]


DEMO_PLATFORMS = ["switch", "3ds", "steam", "proton", "linux"]


STEAM = OPEN + "click-first Steam\nwait 800\nexpect Import installed games\n"


SCHEDULE = "scroll-to Scheduled backups\nwait 300\n"


def weekly_library(dirs):
    dirs.use_demo()
    with open(os.path.join(dirs.data, "settings.toml"), "a") as f:
        f.write("\n[backup]\nschedule_library = 7\n")


def backed_up(dirs, failed=False):
    """Library every week, last backed up 2 days ago by hand; with `failed`, its last scheduled try failed."""
    weekly_library(dirs)
    key = hashlib.sha1(os.path.abspath(dirs.data).encode()).hexdigest()[:12]
    state = os.path.join(dirs.root, "state", "lattis")
    os.makedirs(state)
    when = (datetime.datetime.now().astimezone() - datetime.timedelta(days=2)).isoformat(timespec="seconds")
    with open(os.path.join(state, f"backups-{key}.toml"), "w") as f:
        f.write(f'[library]\npath = "{dirs.home}/lattis-library.tar.zst"\ntime = {when}\n')
    if failed:
        with open(os.path.join(state, f"scheduled-attempts-{key}.toml"), "w") as f:
            f.write(f'[library]\ntime = {when}\nerror = "Not enough room on Backup drive: needs 1.2 GB"\n')


def backup_failed(dirs):
    backed_up(dirs, failed=True)


def quiet_tooltips(dirs):
    dirs.use_demo()
    # The copy button's tooltip also reads "Copied"; held back, the text can only be the toast.
    dirs.write("themes/styles/Soft.toml", "[tooltip]\ndelay = 5000\n")


def no_steam(dirs):
    dirs.use_demo()
    # No path of its own, and the scenario's home holds no Steam.
    dirs.write("settings.toml", "[steam]\n")


def steam_path_is_home(result, dirs):
    return has("settings.toml", f'path = "{dirs.home}"')(result, dirs)


def heroic_path_is_home(result, dirs):
    return has("settings.toml", f'path = "{dirs.home}"')(result, dirs)


def no_xdg_open(dirs):
    dirs.use_demo()
    # Tall enough for the page's last button: a click below the window's edge reaches nothing.
    dirs.write("themes/styles/Soft.toml", "[settings_window]\nremember_size = false\nheight = 2400\n")
    # Only the scenario's own empty bin folder: opening a file finds no xdg-open, so nothing real opens.
    dirs.env["PATH"] = dirs.bin


TALL = "[settings_window]\nremember_size = false\nheight = 2400\n"
OWN_EMULATOR = ('[[emulator]]\nid = "my-emu"\nname = "My Emu"\nextensions = ["iso"]\nflatpak = "org.example.MyEmu"\n'
                'path = "/opt/my-emu"\nargs = ["--windowed"]\ncommand = ["{exe}", "{args}", "{rom}"]\n')


def read_only(*files, writes=None):
    """The demo with these files read-only, so every change to them fails to save; `writes` first, by path."""
    def setup(dirs):
        dirs.use_demo()
        dirs.write("themes/styles/Soft.toml", TALL)
        for relative, content in (writes or {}).items():
            dirs.write(relative, content)
        for relative in files:
            os.chmod(os.path.join(dirs.data, relative), 0o444)
    return setup


def tool_with_supertuxkart(result, dirs):
    folder = os.path.join(dirs.data, "library", "mod-managers")
    for name in os.listdir(folder) if os.path.isdir(folder) else []:
        text = read(dirs, "library", "mod-managers", name)
        if 'name = "Tool"' in text and "linux-supertuxkart" in text:
            return []
    return ["no mod manager file names Tool with SuperTuxKart"]


def retype(old, new):
    """Types over a field that saves, and expects the saved value back."""
    return f"click {old}\nkey Ctrl+A\ntype {new}\nkey Return\nwait 500\nexpect {old}\nexpect-not {new}\n"


SCENARIOS = [
    Scenario("Steam, Heroic, Metadata and Game page switches go back when settings.toml can't be written",
             [(STEAM + "toggle Import installed games\nexpect-on Import installed games\n"
               + "click-first Heroic\nwait 600\ntoggle Import installed games\nexpect-on Import installed games\n"
               + "click Metadata\nwait 600\ntoggle Look up new games\nexpect-on Look up new games\n"
               + "click Game page\nwait 600\ntoggle Show screenshots\nexpect-on Show screenshots\n",
               has("settings.toml", absent=("enabled", "look_up_new_games", "show_screenshots")))],
             read_only("settings.toml")),
    Scenario("Platforms: a row's switch, check box and place go back when platforms.toml can't be written",
             [(PLATFORMS + "click 3DS\nwait 500\ntoggle Show in the rail\nexpect-on Show in the rail\n"
               + "toggle Back up saves\nexpect-off Back up saves\n"
               # Switch is 1, so only 3DS's own place can read 2 again.
               + "click 2\nkey Ctrl+A\ntype 1\nkey Return\nwait 500\nexpect 2\n",
               both(has("library/platforms.toml", absent=("in_rail", "auto_backup")), platform_ids(*DEMO_PLATFORMS)))],
             read_only("library/platforms.toml")),
    Scenario("Platforms: a row's switch and check box go back in a library that is read-only",
             [(PLATFORMS + "click 3DS\nwait 500\ntoggle Show in the rail\nexpect-on Show in the rail\n"
               + "toggle Back up saves\nexpect-off Back up saves\n",
               has("library/platforms.toml", absent=("in_rail", "auto_backup")))],
             read_only(writes={"library/library.toml": 'version = 99\nid = "newer"\n'})),
    Scenario("Emulators: an emulator's fields go back when emulators.toml can't be written",
             [(OPEN + "click Emulators\nwait 600\nclick My Emu\nwait 500\n" + retype("iso", "cso")
               + retype("org.example.MyEmu", "org.other") + retype("--windowed", "--borderless")
               + retype("/opt/my-emu", "/bin/sh"),
               has("library/emulators.toml", 'extensions = ["iso"]', "org.example.MyEmu", "--windowed", "/opt/my-emu"))],
             read_only("library/emulators.toml", writes={"library/emulators.toml": OWN_EMULATOR})),
    Scenario("Keyboard: a recorded shortcut is saved and works in the main window, the old one doesn't",
             [(KEYBOARD + "expect Add to / remove from favorites\nclick Ctrl+D\nwait 300\nexpect Press keys…\n"
               + "expect Press the new keys; Escape cancels\nkey Ctrl+Alt+F\nwait 600\nexpect Ctrl+Alt+F\n"
               + "expect-not Ctrl+D\n" + CLOSE,
               has("settings.toml", 'toggle_favorite = "Ctrl+Alt+F"')),
              (FIRST + "click Pikmin 4\nkey Ctrl+D\nwait 400\nclick Mario Kart 8 Deluxe\nkey Ctrl+Alt+F\nwait 600\n",
               both(has(f"library/games/{MARIO_KART}", "favorite = true"),
                    has("library/games/switch-pikmin-4.toml", absent=("favorite = true",)))),
              (KEYBOARD + "expect Ctrl+Alt+F\n", None)], demo),
    Scenario("Keyboard: the key after a recorded one isn't recorded too",
             [(KEYBOARD + "click Ctrl+D\nwait 300\nkey Ctrl+Alt+F\nwait 600\nexpect Ctrl+Alt+F\nkey Ctrl+W\nwait 600\n",
               has("settings.toml", 'toggle_favorite = "Ctrl+Alt+F"'))], demo),
    Scenario("Keyboard: Escape while recording keeps the shortcut",
             [(KEYBOARD + "click Ctrl+D\nwait 300\nexpect Press keys…\nkey Escape\nwait 400\nexpect-not Press keys…\n"
               + "expect Ctrl+D\nkey Ctrl+Alt+F\nwait 400\nexpect Ctrl+D\n",
               has("settings.toml", absent=("toggle_favorite",)))], demo),
    Scenario("Keyboard: keys another action uses are marked as a conflict",
             [(KEYBOARD + "click Ctrl+D\nwait 300\nkey Ctrl+G\nwait 600\nexpect Another action uses the same keys\n"
               + "click Reset to Ctrl+D\nwait 600\nexpect-not Another action uses the same keys\nexpect Ctrl+D\n",
               has("settings.toml", absent=("toggle_favorite",)))], demo),
    Scenario("Keyboard: Reset puts the default back and takes the line out of settings.toml",
             [(KEYBOARD + "click Ctrl+D\nwait 300\nkey Ctrl+Alt+F\nwait 600\nexpect Ctrl+Alt+F\n",
               has("settings.toml", 'toggle_favorite = "Ctrl+Alt+F"')),
              (KEYBOARD + "expect Ctrl+Alt+F\nclick Reset to Ctrl+D\nwait 600\nexpect Ctrl+D\nexpect-not Ctrl+Alt+F\n",
               has("settings.toml", absent=("toggle_favorite",)))], demo),
    Scenario("Library: a new tag is added to tags.toml and offered in a game's Properties",
             [(LIBRARY + "scroll-to New tag\nclick New tag\ntype Speedrun\nclick Add tag\nwait 600\nexpect Speedrun\nexpect 0 games\n",
               has("library/tags.toml", 'name = "Speedrun"')),
              (FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\nclick Add tag\nwait 400\n"
               + "type Speed\nwait 300\nexpect Speedrun\n", None)], demo),
    Scenario("Library: renaming a tag renames it in tags.toml and on its games",
             [(LIBRARY + SEARCH_PARTY + "click Rename Party\nwait 300\ntype Couch\nkey Return\nwait 600\n"
               + "expect Nothing matches \"Party\".\nclick Party\nkey Ctrl+A\ntype Couch\nwait 600\nexpect 3 games\n",
               both(has("library/tags.toml", 'name = "Couch"', absent=('name = "Party"',)),
                    has(f"library/games/{MARIO_KART}", '"Couch"', absent=('"Party"',))))], demo),
    Scenario("Library: deleting a tag asks first, Cancel keeps it, Delete takes it off its games",
             [(LIBRARY + SEARCH_PARTY + "click Delete Party\nwait 400\nexpect Delete the tag Party?\n"
               + "expect 3 games lose it. The games themselves stay.\nclick Cancel\nwait 400\nexpect 3 games\n"
               + "click Delete Party\nwait 400\nclick Delete\nwait 600\nexpect-not Delete the tag Party?\n"
               + "expect Nothing matches \"Party\".\n",
               both(has("library/tags.toml", absent=('name = "Party"',)),
                    has(f"library/games/{MARIO_KART}", absent=('"Party"',))))], demo),
    Scenario("Library: Undo after deleting a tag puts it back on its games",
             [(LIBRARY + SEARCH_PARTY + "click Delete Party\nwait 400\nclick Delete\nwait 600\nclick Undo\nwait 800\n"
               + "expect 3 games\n",
               both(has("library/tags.toml", 'name = "Party"'), has(f"library/games/{MARIO_KART}", '"Party"')))],
             demo),
    Scenario("Library: a hidden game is listed under Hidden games, and Unhide brings it back to the list",
             [(LIBRARY + "click Search tags, games and problems\ntype Kirby\nwait 600\n"
               + "expect Kirby and the Forgotten Land\nclick Unhide\nwait 600\nexpect Nothing matches \"Kirby\".\n"
               + CLOSE + "expect Kirby and the Forgotten Land\n",
               has("library/games/switch-kirby-and-the-forgotten-land.toml", absent=("hidden = true",))),
              ("expect Kirby and the Forgotten Land\n", None)], hidden_kirby),
    Scenario("Platforms: Add platform names it, shows its id, and adds it to platforms.toml",
             [(PLATFORMS + "click Add platform\nwait 500\ntype GameCube\nwait 300\n"
               + "expect-has Id: gamecube.\nclick Add\nwait 600\nexpect GameCube\n",
               both(has("library/platforms.toml", 'id = "gamecube"', 'name = "GameCube"'),
                    platform_ids(*DEMO_PLATFORMS, "gamecube")))], demo),
    Scenario("Platforms: a name whose id is taken is refused",
             [(PLATFORMS + "click Add platform\nwait 500\ntype Linux\nwait 300\n"
               + "expect There's already a platform with the id linux.\nclick Cancel\nwait 400\n",
               platform_ids("switch", "3ds", "steam", "proton", "linux"))], demo),
    # The first key after Settings closes doesn't reach the main window offscreen, so the rail is checked
    # after a restart.
    Scenario("Platforms: typing a place moves a platform there, in platforms.toml and in the rail",
             [(PLATFORMS + "click 5\nkey Ctrl+A\ntype 1\nkey Return\nwait 600\n",
               platform_ids("linux", "switch", "3ds", "steam", "proton")),
              (FIRST + "key Ctrl+2\nwait 400\nexpect SuperTuxKart\nexpect-not Mario Kart 8 Deluxe\n", None)], demo),
    Scenario("Platforms: dragging the last platform by its grip moves it up",
             [(PLATFORMS + "drag Drag to change its place in the rail by 0 -150\nwait 800\n", linux_moved_up)], demo),
    # Linux, Steam and Proton come back when removed (the library adds them while it has their games).
    Scenario("Platforms: Remove platform asks first and keeps the games",
             [(PLATFORMS + "click 3DS\nwait 500\nclick Remove platform\nwait 400\nexpect Remove 3DS?\n"
               + "expect-has Its ROM folders won't be scanned.\nclick Remove\nwait 600\nexpect-not Remove 3DS?\n",
               both(platform_ids("switch", "steam", "proton", "linux"),
                    has("library/games/3ds-fire-emblem-awakening.toml", 'platform = "3ds"'))),
              (FIRST + "type Fire Emblem\nwait 400\nexpect Fire Emblem Awakening\n", None)], demo),
    Scenario("Emulators: Add emulator writes a blank one to emulators.toml, a taken id is refused",
             [(ADD_EMULATOR + "expect My Emu\nexpect Not found; choose the program\nclick-first Add emulator\nwait 500\n"
               + "type My Emu\nwait 300\nexpect There's already an emulator with the id my-emu.\nclick Cancel\nwait 400\n",
               has("library/emulators.toml", 'id = "my-emu"', 'name = "My Emu"'))], demo),
    Scenario("Emulators: its extensions, Flatpak app id and arguments are saved",
             [(ADD_EMULATOR + "click e.g. 3ds cci cxi\ntype iso cso\nkey Return\nwait 400\n"
               + "click e.g. org.citra_emu.citra\ntype org.example.MyEmu\nkey Return\nwait 400\n"
               + "click None\ntype --fullscreen\nkey Return\nwait 600\nexpect --fullscreen\n",
               has("library/emulators.toml", 'extensions = ["iso", "cso"]', 'flatpak = "org.example.MyEmu"',
                   '"--fullscreen"'))], demo),
    Scenario("Emulators: a typed program is checked, then saved; a cleared box keeps it",
             [(ADD_EMULATOR + "click Not found; choose the program\ntype /nowhere\nkey Return\nwait 300\n"
               + "expect Nothing is at this path\nkey Ctrl+A\ntype /bin/sh\nkey Return\nwait 600\n"
               + "expect-not Nothing is at this path\nclick /bin/sh\nkey Ctrl+A\nkey Delete\nkey Return\nwait 600\n"
               + "expect /bin/sh\n", has("library/emulators.toml", 'path = "/bin/sh"'))], demo),
    Scenario("Emulators: Remove emulator asks first and takes it out of emulators.toml",
             [(ADD_EMULATOR + "click Remove emulator\nwait 400\nexpect Remove My Emu?\nclick Remove\nwait 600\n"
               + "expect-not My Emu\n", has("library/emulators.toml", absent=('id = "my-emu"',)))], demo),
    Scenario("Mod managers: Add mod manager writes its file, and the linked game's menu opens it",
             [(MOD_MANAGERS + "click-first Add mod manager\nwait 600\nexpect Add mod manager\n"
               + "click e.g. Mod Organizer 2\ntype Tool\nclick A .exe, a script, an AppImage or a Flatpak app id\n"
               + "type /usr/bin/true\nwait 400\nclick Search games\ntype tux\nwait 300\n"
               + "click SuperTuxKart\n"
               + "wait 300\nclick Add\nwait 800\nexpect Tool\n",
               tool_with_supertuxkart),
              (FIRST + "click SuperTuxKart\nkey Menu\nwait 400\nexpect Open Tool\n", None)], demo),
    Scenario("Mod managers: Edit renames one, Remove asks and takes its file out",
             [(MOD_MANAGERS + "click More\nwait 300\nclick Edit…\nwait 600\nexpect Edit mod manager\nclick Mod Organizer 2\nkey Ctrl+A\n"
               + "type MO2\nclick Save\nwait 800\nexpect MO2\n",
               has("library/mod-managers/mo2.toml", 'name = "MO2"')),
              (MOD_MANAGERS + "click More\nwait 300\nclick Remove…\nwait 600\nexpect Remove MO2?\n"
               + "expect-has The games it mods keep their files and prefixes.\nclick Remove\nwait 800\n"
               + "expect-not MO2\n", exists("library/mod-managers/mo2.toml", False))], one_manager),
    Scenario("Themes: New colors makes a copy of the colors in use and switches to it",
             [(OPEN + "key Ctrl+Shift+N\nwait 800\nexpect New colors\nexpect Based on\nclick Create\nwait 1000\n"
               + "expect-not Based on\n",
               both(exists("themes/colors/My colors.toml"), has("settings.toml", 'colors = "My colors"')))], demo),
    Scenario("Themes: a theme of your own is renamed from its card's menu",
             [(APPEARANCE + "rightclick Mine\nwait 400\nclick Rename\nwait 500\nexpect Rename Mine\nclick Mine\nkey Ctrl+A\n"
               + "type Ours\nwait 300\nclick Rename\nwait 800\nexpect Ours\nexpect-not Mine\n",
               both(exists("themes/Ours.toml"), exists("themes/Mine.toml", False)))], own_theme),
    Scenario("Themes: renaming to a theme's name that's taken is refused",
             [(APPEARANCE + "rightclick Mine\nwait 400\nclick Rename\nwait 500\nclick Mine\nkey Ctrl+A\ntype Nord\nwait 300\n"
               + "expect Nord is built in\nkey Ctrl+A\ntype Yours\nwait 300\nexpect There is already a theme called Yours\n"
               + "click Cancel\nwait 400\n", both(exists("themes/Mine.toml"), exists("themes/Yours.toml")))],
             two_own_themes),
    Scenario("Themes: the Rename dialog opens with no error on the theme's own name",
             [(APPEARANCE + "rightclick Mine\nwait 400\nclick Rename\nwait 500\nexpect Rename Mine\n"
               + "expect-not-has There is already a theme called Mine\n", exists("themes/Mine.toml"))], own_theme),
    Scenario("Themes: a theme of your own is deleted from its card's menu, to the trash",
             [(APPEARANCE + "rightclick Mine\nwait 400\nclick Delete\nwait 500\nexpect Delete Mine?\n"
               + "expect-has This moves\nclick Delete\nwait 800\nexpect-not Mine\nexpect-has Moved Mine to the trash\n",
               both(exists("themes/Mine.toml", False), trashed("Mine.toml")))], own_theme),
    Scenario("General: Troubleshooting copies this start's log path and says why the folder can't open",
             [(OPEN + "expect-not Copied\nclick Copy path\nexpect Copied\nclick Open folder\nwait 400\n"
               + "expect-has Could not open\n", None)], no_xdg_open),
    Scenario("Steam: copying the folder's path says so",
             [(STEAM + "expect-not Copied\nclick-first Copy the full path\nexpect Copied\n", None)], quiet_tooltips),
    Scenario("Steam: a folder typed into its box is checked, then kept",
             [(OPEN_NO_STEAM + "click-first Steam\nwait 800\nexpect Import installed games\nclick Not found\ntype nowhere\nkey Return\nexpect Type the full path, starting with / or ~\n"
               + "key Escape\nwait 300\nexpect-not Type the full path, starting with / or ~\nexpect Import installed games\n"
               + "click Not found\ntype ~\nkey Return\nwait 800\nexpect-not Not found\n", steam_path_is_home)],
             no_steam),
    Scenario("Heroic: a typed folder is checked on a click elsewhere on the page, then kept",
             [(OPEN_NO_STEAM + "click-first Heroic\nwait 800\nclick Not found\ntype nowhere\nclick Heroic folder\n"
               + "expect Type the full path, starting with / or ~\nclick nowhere\nkey Escape\nwait 300\n"
               + "click Not found\ntype ~\nclick Heroic folder\nwait 800\nexpect-not Not found\n", heroic_path_is_home)],
             no_steam),
    Scenario("Proton: a typed prefixes folder that isn't there yet is made and kept",
             [(OPEN_NO_STEAM + "click-first Proton\nwait 800\nclick Steam's folder\ntype ~/prefixes\nkey Return\nwait 800\n"
               + "expect Use Steam's folder\n", has("settings.toml", 'prefix_folder = "~/prefixes"'))], no_steam),
    Scenario("Library: choosing a schedule shows the folder and the number kept, and writes settings.toml",
             [(LIBRARY + SCHEDULE + "expect-not Backups kept\nclick-first Off\nwait 300\nclick Every week\nwait 600\n"
               + "expect Backups kept\nexpect-has Older scheduled backups go to\n",
               has("settings.toml", "schedule_library = 7")),
              (LIBRARY + SCHEDULE + "expect Every week\nexpect Backups kept\n", None)], demo),
    Scenario("Library: Custom shows a days field, 10 comes back as Custom and 7 as Every week",
             [(LIBRARY + SCHEDULE + "click-first Off\nwait 300\nclick Custom…\nwait 600\nexpect days\n"
               + "click 7\nkey Ctrl+A\ntype 10\nkey Return\nwait 600\n",
               has("settings.toml", "schedule_library = 10")),
              (LIBRARY + SCHEDULE + "expect Custom…\nexpect days\nclick 10\nkey Ctrl+A\ntype 7\nkey Return\nwait 600\n",
               has("settings.toml", "schedule_library = 7")),
              (LIBRARY + SCHEDULE + "expect Every week\nexpect-not days\n", None)], demo),
    Scenario("Library: a scheduled backup folder inside the data folder is refused with the reason",
             [(LIBRARY + SCHEDULE + "click ~/.local/share/lattis-backups\nkey Ctrl+A\ntype ~/../data/backups\nkey Return\n"
               + "wait 600\nexpect-has This folder is inside the data folder\n",
               has("settings.toml", "schedule_library = 7", absent=("schedule_folder",)))], weekly_library),
    Scenario("Library: the Backup card says when the next scheduled backup is",
             [(LIBRARY + "expect-has next in 5 days\n", None)], backed_up),
    Scenario("Library: a failed scheduled backup is shown in its row, kept across starts",
             [(LIBRARY + "expect-has Scheduled backup failed: Not enough room\n", None),
              (LIBRARY + "expect-has Scheduled backup failed: Not enough room\n", None)], backup_failed),
    Scenario("Platforms: platforms.toml that can't be opened says so",
             [(PLATFORMS + "click Open platforms.toml\nexpect Couldn't open the file\nclick Show\nwait 400\nexpect-has Could not open\n", None)], no_xdg_open),
]

if __name__ == "__main__":
    sys.exit(run_scenarios(SCENARIOS))
