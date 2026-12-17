import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

# Properties asks "Discard your changes?" before Escape, Cancel or the ✕ drop what is unsaved, and only then.

FIRST = "expect Mario Kart 8 Deluxe\nexpect Pikmin 4\nexpect Hades\n"
OPEN = FIRST + "click Mario Kart 8 Deluxe\nkey Alt+Return\nexpect Properties\n"
EDIT = "click Mario Kart 8 Deluxe\nkey Ctrl+A\ntype Mario Kart 9 Deluxe\nexpect Unsaved changes in General\n"
ASKED = "wait 300\nexpect Discard your changes?\nexpect Keep editing\nexpect Discard and close\n"


def demo(dirs):
    dirs.use_demo()


def adding(dirs):
    dirs.use_demo()
    rom = os.path.join(dirs.home, "Some Game.nsp")
    open(rom, "wb").close()
    # The file picker can't be driven, so the screenshot hook opens the editor on the file, halfway to a
    # screenshot the script quits well before.
    dirs.env.update({"LATTIS_ADD_GAME": rom, "LATTIS_SCREENSHOT": os.path.join(dirs.root, "unused.png"),
                     "LATTIS_SCREENSHOT_DELAY": "6000"})


def saves_without_backups(dirs):
    """A Linux game with saves and no backup yet, so its backups folder doesn't exist."""
    dirs.use_demo()
    saves = os.path.join(dirs.home, "tux-saves")
    os.makedirs(saves)
    with open(os.path.join(saves, "slot1.sav"), "w") as f:
        f.write("save")
    program = os.path.join(dirs.home, "tux-saver.sh")
    with open(program, "w") as f:
        f.write("#!/bin/sh\n")
    os.chmod(program, 0o755)
    other = os.path.join(dirs.home, "tux-other.sh")
    shutil.copy(program, other)
    dirs.write("library/games/linux-tux-saver.toml",
               f'title = "Tux Saver"\nplatform = "linux"\nexe = "{program}"\ninstall_dir = "{dirs.home}"\n'
               'save_paths = ["~/tux-saves"]\n')
    # Nothing here may open a real file manager.
    opener = os.path.join(dirs.bin, "xdg-open")
    with open(opener, "w") as f:
        f.write("#!/bin/sh\n")
    os.chmod(opener, 0o755)


def typed_program(result, dirs):
    with open(os.path.join(dirs.data, "library/games/linux-tux-saver.toml")) as f:
        if "tux-other.sh\"\n" not in f.read():
            return ["the typed program wasn't saved"]


SCENARIOS = [
    Scenario("a typed path is checked, Escape puts it back, and Save keeps what is still being typed",
             [("type Tux Saver\nwait 400\nclick Tux Saver\nwait 300\nkey Alt+Return\nexpect Properties\nclick Launch\n"
               "wait 600\nclick ~/tux-saver.sh\nkey Ctrl+A\ntype nowhere\nclick Save\nwait 400\nexpect Properties\n"
               "expect Type the full path, starting with / or ~\nclick nowhere\nkey Escape\nwait 300\nexpect Properties\n"
               "expect-not Type the full path, starting with / or ~\nclick ~/tux-saver.sh\nkey Ctrl+A\ntype ~/tux-other.sh\nclick Save\n"
               "wait 600\nexpect-not Properties\n", typed_program)], saves_without_backups),
    Scenario("the backups folder button says why it can't open a folder that isn't there yet",
             [("type Tux Saver\nwait 400\nclick Tux Saver\nwait 300\nkey Alt+Return\nexpect Properties\nclick Saves & mods\n"
               "wait 600\nexpect Backups\nexpect-not-has doesn't exist yet\nclick More\nwait 300\nclick Open backups folder\nwait 300\n"
               "expect Couldn't open the folder\nclick Show\nwait 500\nexpect-has tux-saver doesn't exist yet\n", None)], saves_without_backups),
    Scenario("adding a game opens its editor with nothing in the log",
             [("wait 3500\nexpect Add a game\nexpect Switch\nexpect Add\nwait 500\nquit\n", None)], adding),
    Scenario("Escape with an edited title asks first, Keep editing leaves it, Discard and close drops it",
             [(OPEN + EDIT + "key Escape\n" + ASKED + "click Keep editing\nwait 300\nexpect Properties\n"
               + "expect Unsaved changes in General\nkey Escape\n" + ASKED + "click Discard and close\nwait 400\n"
               + "expect-not Properties\nexpect-not Discard your changes?\nkey Alt+Return\nexpect Properties\n"
               + "expect-not Unsaved changes in General\nexpect-has Mario Kart 8 Deluxe\n"
               + "expect-not-has Mario Kart 9\n", None)], demo),
    Scenario("Cancel asks the same question",
             [(OPEN + EDIT + "click Cancel\n" + ASKED + "click Keep editing\nwait 300\nexpect Properties\n"
               + "click Cancel\n" + ASKED + "click Discard and close\nwait 400\nexpect-not Properties\n", None)], demo),
    Scenario("Properties with nothing changed closes at once, and Save closes without asking",
             [(OPEN + "key Escape\nwait 400\nexpect-not Properties\nexpect-not Discard your changes?\n"
               + "key Alt+Return\nexpect Properties\nclick Cancel\nwait 400\nexpect-not Properties\n"
               + "expect-not Discard your changes?\n"
               + "key Alt+Return\nexpect Properties\n" + EDIT + "click Save\nwait 400\nexpect-not Properties\n"
               + "expect-not Discard your changes?\n", None)], demo),
]

if __name__ == "__main__":
    sys.exit(run_scenarios(SCENARIOS))
