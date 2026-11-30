import os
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


SCENARIOS = [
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
