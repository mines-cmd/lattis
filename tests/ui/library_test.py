import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

FIRST = "expect Mario Kart 8 Deluxe\nexpect Pikmin 4\nexpect Hades\n"
MARIO_ONLY = "expect Mario Kart 8 Deluxe\nexpect Super Mario Bros. Wonder\nexpect-not Pikmin 4\nexpect-not Hades\n"


def demo(dirs):
    dirs.use_demo()


def with_managers(dirs):
    dirs.use_demo()
    dirs.write("library/mod-managers/mo2.toml",
               'name = "Mod Organizer 2"\nexe = "/usr/bin/true"\ngames = ["linux-supertuxkart"]\n')
    dirs.write("library/mod-managers/vortex.toml",
               'name = "Vortex"\nexe = "/usr/bin/true"\ngames = ["linux-supertuxkart"]\n')


PARAGRAPH = "Kart racing across 48 tracks, with items, gliders and underwater sections. " * 6


def long_description(dirs):
    dirs.use_demo()
    path = os.path.join(dirs.data, "library", "games", "switch-mario-kart-8-deluxe.toml")
    with open(path) as f:
        text = f.read()
    start = text.index('description = """')
    end = text.index('"""', start + len('description = """')) + 3
    with open(path, "w") as f:
        f.write(text[:start] + 'description = """\n' + "\n\n".join([PARAGRAPH] * 12) + '"""' + text[end:])


def unlinked_managers(dirs):
    dirs.use_demo()
    dirs.write("library/mod-managers/mo2.toml", 'name = "Mod Organizer 2"\nexe = "/usr/bin/true"\ngames = []\n')
    dirs.write("library/mod-managers/vortex.toml", 'name = "Vortex"\nexe = "/usr/bin/true"\ngames = []\n')


def with_toolbar(dirs):
    dirs.use_demo()
    with open(os.path.join(dirs.data, "settings.toml"), "a") as f:
        # No rail, so the toolbar's buttons are the only ones a script finds by their tips.
        f.write("\n[general]\ntoolbar = true\nrail_hidden = true\n")


def file_has(relative, times, text):
    def check(result, dirs):
        with open(os.path.join(dirs.data, relative)) as f:
            found = f.read().count(text)
        return [] if found == times else [f"{relative} has {text!r} {found} times, not {times}"]
    return check


def search(text):
    return "type " + text + "\nwait 400\n"


SCENARIOS = [
    Scenario("the demo library lists every platform group",
             [(FIRST + "expect SWITCH\nexpect 3DS\nexpect STEAM\nexpect PROTON\nexpect LINUX\n", None)], demo),
    Scenario("typing searches, two Escapes clear it",
             [(FIRST + search("mario") + MARIO_ONLY + "key Escape\nkey Escape\n" + FIRST, None)], demo),
    Scenario("a search is case-insensitive and matches inside a title",
             [(FIRST + search("KART") + "expect Mario Kart 8 Deluxe\nexpect-not Super Mario Bros. Wonder\n", None)],
             demo),
    Scenario("a search with no match shows no games, and clearing it brings them back",
             [(FIRST + search("zzzzqq") + "expect-not Mario Kart 8 Deluxe\nexpect-not Hades\n"
               + "key Escape\nkey Escape\n" + FIRST, None)], demo),
    Scenario("Backspace edits the search",
             [(FIRST + search("mariox") + "expect-not Mario Kart 8 Deluxe\nkey Backspace\nwait 400\n" + MARIO_ONLY,
               None)], demo),
    Scenario("a platform in the rail filters the list, All games brings the rest back",
             [(FIRST + "key Ctrl+2\nexpect Mario Kart 8 Deluxe\nexpect-not Hades\nexpect-not Fire Emblem Awakening\n"
               + "key Ctrl+3\nexpect Fire Emblem Awakening\nexpect-not Mario Kart 8 Deluxe\n"
               + "key Ctrl+1\n" + FIRST, None)], demo),
    Scenario("a platform filter and a search combine",
             [(FIRST + "key Ctrl+2\n" + search("mario") + MARIO_ONLY + "key Ctrl+3\nexpect-not Mario Kart 8 Deluxe\n"
               + "key Ctrl+1\nwait 400\nexpect Mario Kart 8 Deluxe\nexpect-not Pikmin 4\n", None)], demo),
    Scenario("Ctrl+Shift+S steps through the sort orders and back",
             [(FIRST + "key Ctrl+Shift+S\nexpect Sorted by last played\nwait 3500\n"
               + "key Ctrl+Shift+S\nexpect Sorted by play time\nwait 3500\n"
               + "key Ctrl+Shift+S\nexpect Sorted by title\n" + FIRST, None)], demo),
    Scenario("Down and Up move through the games, Shift+Down and Shift+Up extend the selection",
             [(FIRST + "key Down\nkey Shift+Down\nexpect 2 selected\nkey Shift+Down\nexpect 3 selected\n"
               + "key Shift+Up\nexpect 2 selected\nkey Shift+Up\nexpect-not 1 selected\nexpect-not 2 selected\n"
               + "key Shift+Down\nkey Shift+Down\nexpect 3 selected\nkey Escape\nexpect-not 3 selected\n", None)],
             demo),
    Scenario("Ctrl+A selects every listed game and Escape clears it",
             [(FIRST + "key Ctrl+A\nexpect-has selected\nkey Escape\nexpect-not-has selected\n", None)], demo),
    Scenario("Ctrl+A selects only what the search lists",
             [(FIRST + search("mario") + "key Escape\nkey Ctrl+A\nexpect 2 selected\n", None)], demo),
    Scenario("Home and End jump to the first and last game, a click selects one",
             [(FIRST + "key Ctrl+A\nkey Home\nexpect-not-has selected\nkey End\nclick Pikmin 4\n"
               + "expect-not-has selected\nexpect Pikmin 4\n", None)], demo),
    Scenario("a game's page shows its details when it is selected",
             [(FIRST + "click Mario Kart 8 Deluxe\nexpect-has Kart racing across 48 tracks\nexpect Install Ryubing\n"
               + "click Hades\nexpect-not-has Kart racing across 48 tracks\n", None)], demo),
    Scenario("a right-click on the game's page opens the menu of that place, in both views",
             [(FIRST + "click Hades\nwait 400\nrightclick PLAY TIME\nwait 400\nexpect Times played\n"
               + "expect-not Achievements\nkey Escape\nwait 400\nrightclick Release date\nwait 400\n"
               + "expect Achievements\nkey Escape\nwait 400\nkey Ctrl+G\nwait 1500\nrightclick Play time\n"
               + "wait 400\nexpect Times played\n", None)], demo),
    Scenario("Ctrl+D favorites a game, Ctrl+Shift+D shows only favorites",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Ctrl+D\nkey Ctrl+Shift+D\nwait 400\n"
               + "expect Mario Kart 8 Deluxe\nexpect-not Pikmin 4\nkey Ctrl+Shift+D\nwait 400\n" + FIRST, None)],
             demo),
    Scenario("a favorite persists across a restart",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Ctrl+D\nwait 600\n", None),
              (FIRST + "key Ctrl+Shift+D\nwait 400\nexpect Mario Kart 8 Deluxe\nexpect-not Pikmin 4\n", None)], demo),
    Scenario("Properties opens, Cancel closes it and keeps the game as it was",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\nexpect Save\nexpect Cancel\n"
               + "click Title\nclick Mario Kart 8 Deluxe\nclick Cancel\nexpect-not Properties\n" + FIRST, None)],
             demo),
    Scenario("a title edited in Properties shows in the list and persists",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\n"
               + "click Mario Kart 8 Deluxe\nkey Ctrl+A\ntype Mario Kart 9 Deluxe\nclick Save\nexpect-not Properties\n"
               + "expect Mario Kart 9 Deluxe\nexpect-not Mario Kart 8 Deluxe\n", None),
              ("expect Mario Kart 9 Deluxe\nexpect-not Mario Kart 8 Deluxe\n", None)], demo),
    Scenario("the description edited in Properties shows on the game's page",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\n"
               + "click Description\nclick Kart racing across 48 tracks, with items, gliders and underwater "
               + "sections. Up to four players on one screen.\nkey Ctrl+A\ntype Only turtle shells\n"
               + "click Save\nexpect-not Properties\nexpect-has Only turtle shells\n", None)], demo),
    Scenario("Properties tabs show one job each, and Save persists edits made on two of them",
             [(FIRST + search("Diablo") + "click Show not installed\nwait 400\nclick Diablo IV\nkey Alt+Return\nexpect Properties\n"
               + "expect General\nexpect Images\nexpect Launch\nexpect Look up in IGDB\nexpect-not Proton version\n"
               + "click Images\nexpect Browse SteamGridDB\nexpect Media folders\nexpect-not Look up in IGDB\n"
               + "click Launch\nexpect Proton version\nexpect-not Media folders\nexpect-not Look up in IGDB\n"
               + "click mangohud %command%\nkey Ctrl+A\ntype mangohud %command% --fullscreen\n"
               + "click General\nexpect Look up in IGDB\nexpect-not Proton version\n"
               + "click Diablo IV\nkey Ctrl+A\ntype Diablo IV Remastered\nclick Save\nexpect-not Properties\n"
               + "expect Diablo IV Remastered\n", None),
              (search("Diablo") + "expect Diablo IV Remastered\nclick Diablo IV Remastered\nkey Alt+Return\n"
               + "expect Properties\nclick Launch\nexpect mangohud %command% --fullscreen\n", None)], demo),
    Scenario("a tab with unsaved changes shows a dot, and Cancel (after the question) clears it",
             [(FIRST + search("Diablo") + "click Show not installed\nwait 400\nclick Diablo IV\nkey Alt+Return\nexpect Properties\n"
               + "expect-not Unsaved changes in General\nexpect-not Unsaved changes in Launch\n"
               + "click Diablo IV\ntype X\nexpect Unsaved changes in General\nexpect-not Unsaved changes in Launch\n"
               + "click Launch\nclick mangohud %command%\nkey Ctrl+A\ntype mangohud\n"
               + "expect Unsaved changes in General\nexpect Unsaved changes in Launch\n"
               + "expect-not Unsaved changes in Images\nclick Cancel\nwait 300\nexpect Discard your changes?\n"
               + "click Discard and close\nwait 400\nexpect-not Properties\n"
               + "key Alt+Return\nexpect Properties\nexpect-not Unsaved changes in General\n"
               + "expect-not Unsaved changes in Launch\n", None)], demo),
    Scenario("Save clears the dots, and Ctrl+Tab and Ctrl+Shift+Tab go through the tabs",
             [(FIRST + search("Diablo") + "click Show not installed\nwait 400\nclick Diablo IV\nkey Alt+Return\nexpect Properties\n"
               + "expect Look up in IGDB\nkey Ctrl+Tab\nexpect Browse SteamGridDB\nexpect-not Look up in IGDB\n"
               + "key Ctrl+Tab\nexpect Proton version\nkey Ctrl+Tab\nexpect Mod managers\n"
               + "key Ctrl+Tab\nexpect-has Link another copy\nexpect-not Mod managers\n"
               + "key Ctrl+Tab\nexpect Look up in IGDB\nkey Ctrl+Shift+Tab\nexpect-has Link another copy\n"
               + "key Ctrl+Shift+Tab\nexpect Mod managers\n"
               + "key Ctrl+Shift+Tab\nexpect Proton version\nclick Images\nkey Down\nexpect Proton version\n"
               + "key Up\nexpect Browse SteamGridDB\nclick General\nclick Diablo IV\ntype X\n"
               + "expect Unsaved changes in General\nclick Save\nexpect-not Properties\nkey Alt+Return\n"
               + "expect Properties\nexpect-not Unsaved changes in General\n", None)], demo),
    Scenario("Properties opens on General each time, and Save jumps to the tab of a field in error",
             [(FIRST + search("Diablo") + "click Show not installed\nwait 400\nclick Diablo IV\nkey Alt+Return\nexpect Properties\nclick Launch\n"
               + "expect Proton version\nclick General\nclick Diablo IV\nkey Ctrl+A\nkey Delete\nclick Launch\n"
               + "expect Proton version\nclick Save\nexpect A game needs a title\nexpect Look up in IGDB\nexpect-not Proton version\n"
               + "key Escape\nwait 300\nexpect Discard your changes?\nclick Discard and close\nwait 400\nexpect-not Properties\n"
               + "key Alt+Return\nexpect Properties\nexpect Look up in IGDB\n"
               + "expect-not Proton version\n", None)], demo),
    Scenario("the Saves tab shows the empty state for an emulator game with no saves, and the Launch tab no longer has a save folder",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\nclick Launch\n"
               + "expect-not Prefix folder\nexpect-not Save folder\nclick Saves\nexpect Nothing to back up yet\n"
               + "expect No saves found\nexpect Backup when the game closes\nexpect-not Mod managers\nexpect-not Prefix folder\n", None)], demo),
    Scenario("a Linux game's Saves & mods tab has its empty saves state and the mod managers",
             [(FIRST + "click SuperTuxKart\nkey Alt+Return\nexpect Properties\nclick Saves & mods\n"
               + "expect Nothing to back up yet\nexpect Mod managers\nexpect Mod Organizer 2\n"
               + "expect No saves found\nexpect Backup when the game closes\n"
               + "expect-not Manage backups\n", None)], with_managers),
    Scenario("Properties adds an existing tag and a new one from the Add tag list, and Save keeps both",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\nexpect Add tag\n"
               + "expect Racing\nexpect Party\nexpect-not Adventure\nclick Add tag\nwait 400\n"
               + "expect Search or create a tag\nexpect Adventure\nexpect Co-op\n"
               + "type Adv\nwait 200\nexpect Adventure\nexpect-not Co-op\nexpect Create \"Adv\"\nclick Adventure\nwait 400\n"
               + "type Speedrun\nwait 200\nexpect Create \"Speedrun\"\nkey Return\nwait 400\nkey Escape\nwait 400\n"
               + "expect Properties\nexpect Speedrun\nexpect Adventure\nclick Save\nexpect-not Properties\n", None),
              (FIRST + "click Mario Kart 8 Deluxe\nexpect Adventure\nexpect Speedrun\nexpect Racing\n", None)], demo),
    Scenario("Hide in Properties asks, then removes the game from the list",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\nclick Hide\n"
               + "wait 400\nexpect Hide Mario Kart 8 Deluxe?\nexpect It leaves your list. Unhide it in Settings → Library.\n"
               + "click Hide\nwait 600\nexpect-not Mario Kart 8 Deluxe\nexpect Pikmin 4\n", None)], demo),
    Scenario("Remove in Properties offers Remove from Lattis and Uninstall, and Remove from Lattis asks first",
             [(FIRST + "click Pikmin 4\nkey Alt+Return\nexpect Properties\nclick Remove\nwait 500\n"
               + "expect Remove from Lattis\nexpect Keeps the game files\nexpect Uninstall\nexpect Deletes the game files\n"
               + "click Remove from Lattis\nwait 500\nexpect Remove Pikmin 4?\n"
               + "expect Deletes its info, play time and art from Lattis. Your ROM file stays. Scans skip it from now on.\n"
               + "click Cancel\nwait 400\nexpect Properties\n", None)], demo),
    Scenario("Remove from Lattis in the game menu removes a ROM game and keeps its file",
             [(FIRST + "rightclick Pikmin 4\nwait 500\nexpect Hide\nexpect Remove from Lattis\nexpect Uninstall\n"
               + "click Remove from Lattis\nwait 500\nexpect Remove Pikmin 4?\nclick Remove\nwait 600\n"
               + "expect-not Pikmin 4\nexpect Mario Kart 8 Deluxe\n", None)], demo),
    Scenario("Uninstall in the game menu asks about the ROM file, with the Also remove tick changing the button",
             [(FIRST + "rightclick Pikmin 4\nwait 500\nclick Uninstall\nwait 500\nexpect Uninstall Pikmin 4?\n"
               + "expect Moves the ROM file to the trash.\nexpect Also remove it from Lattis\n"
               + "expect-not Uninstall and remove\nclick Also remove it from Lattis\nwait 300\n"
               + "expect Uninstall and remove\nclick Cancel\nwait 400\nexpect Pikmin 4\n", None)], demo),
    Scenario("Escape closes Properties without saving",
             [(FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\nkey Escape\n"
               + "expect-not Properties\nexpect Mario Kart 8 Deluxe\n", None)], demo),
    Scenario("Ctrl+G switches to Grid view and back, also when pressed again mid-switch",
             [(FIRST + "key Ctrl+G\nwait 600\nexpect Details →\nexpect-not SWITCH\n"
               + "key Ctrl+G\nwait 600\nexpect SWITCH\nexpect-not Open game page\n"
               + "key Ctrl+G\nkey Ctrl+G\nwait 600\nexpect SWITCH\nexpect-not Open game page\n", None)], demo),
    Scenario("the app menu lists the rail's buttons with their own labels",
             [(FIRST + "key F10\nwait 600\nexpect Add game\nexpect Library overview\nexpect Play statistics\n"
               + "expect Gallery\nexpect Settings\nexpect Grid view\n", None)], demo),
    Scenario("a long description is cut to fit and opens with nothing in the log",
             [(FIRST + "click Mario Kart 8 Deluxe\nwait 1500\nexpect Show more\nclick Pikmin 4\nwait 800\n"
               + "click Mario Kart 8 Deluxe\nwait 800\nexpect Show more\nkey Ctrl+G\nwait 800\nkey Ctrl+Return\n"
               + "wait 1000\nexpect Show more\nclick Show more\nwait 600\nexpect Show less\n", None)],
             long_description),
    Scenario("the Saves & mods tab's Link menu opens again after a manager is unlinked, with nothing in the log",
             [(FIRST + "click SuperTuxKart\nkey Alt+Return\nexpect Properties\nclick Saves & mods\nwait 600\n"
               + "click Link\nwait 600\nclick Mod Organizer 2\nwait 600\nclick Unlink from this game\nwait 600\n"
               + "click Link\nwait 600\nclick Vortex\nwait 600\nclick Link\nwait 600\nexpect Mod Organizer 2\n", None)],
             unlinked_managers),
    # A right-click on a bottom button reaches the rail behind it. The menu opens on no row, so one Down is Switch.
    Scenario("the keyboard ticks rows in the rail's menu, which stays open",
             [(FIRST + "rightclick Settings (Ctrl+,)\nwait 500\nexpect Show toolbar\nkey Down\nkey Space\nwait 600\n"
               + "expect Show toolbar\nkey Down\nkey Return\nwait 600\nexpect Show toolbar\n",
               file_has("library/platforms.toml", 2, "in_rail = false"))], demo),
    Scenario("the keyboard ticks rows in the toolbar's menu, which stays open",
             [(FIRST + "rightclick Add game (Ctrl+N)\nwait 500\nexpect Hide toolbar\nkey Down\nkey Space\nwait 600\n"
               + "expect Hide toolbar\n",
               file_has("settings.toml", 1, "toolbar_hidden_buttons"))], with_toolbar),
    Scenario("a linked game's menu opens its mod managers, another game's only offers to add one",
             [(FIRST + "click SuperTuxKart\nkey Menu\nwait 400\nexpect Open Mod Organizer 2\nexpect Open Vortex\n"
               + "expect Add a mod manager\nkey Escape\nwait 400\nclick Hades\nkey Menu\nwait 400\n"
               + "expect-not Open Vortex\nexpect Add a mod manager\n", None)], with_managers),
]

sys.exit(run_scenarios(SCENARIOS))
