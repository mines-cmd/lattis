import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

# The toast stack, filled by the screenshot hook LATTIS_TOASTS (set through dirs.env) and fanned out by
# hovering its front toast: folded, the ones behind are drawn with their text faded out, which the driver
# doesn't count as visible. The hooks run only in a screenshot run, five eighths through its delay.

READY = "wait 5300\n"


def with_toasts(spec, **env):
    def setup(dirs):
        dirs.use_demo()
        dirs.env.update({"LATTIS_TOASTS": spec, "LATTIS_SCREENSHOT": os.path.join(dirs.root, "unused.png"),
                         "LATTIS_SCREENSHOT_DELAY": "8000", **env})
    return setup


FRONT = "Looked up 12 new games"
FAN = READY + f"expect {FRONT}\nhover {FRONT}\nwait 800\n"

SCENARIOS = [
    # plain, short, plain again, success: the repeat brings the first one to the front instead of adding a copy,
    # then the success arrives in front of it.
    Scenario("messages stack with the newest in front, and a repeated message is one toast",
             [(FAN + "expect-count 1 Mario Tennis Aces added\n"
               + "expect-above Steam's folder isn't found | Mario Tennis Aces added\n"
               + f"expect-above Mario Tennis Aces added | {FRONT}\n", None)],
             with_toasts("plain,short,plain,success")),
    Scenario("a message too long for a line shows as its title and Show",
             [(READY + "expect Couldn't launch Hades\nexpect Show\nexpect-not Steam didn't close within 30 seconds; "
               + "nothing was applied, and Hades wasn't launched\n", None)],
             with_toasts("error")),
    Scenario("two Undo toasts both keep their Undo, and Ctrl+Z walks back from the newest",
             [(READY + "expect Hidden Pikmin 4\nhover Hidden Pikmin 4\nwait 800\nexpect-count 4 Undo\n"
               + "key Ctrl+Z\nexpect-not Hidden Pikmin 4\nexpect Hidden Hades\n"
               + "key Ctrl+Z\nexpect-not Hidden Hades\n", None)],
             with_toasts("undo,undo2")),
    # Two real changes to one game: the older can't be undone before the newer. A link counts twice: itself and its label.
    Scenario("an older Undo refused says why, and works after the newer one",
             [(READY + "click-first Undo\nexpect Couldn't undo\nexpect-count 4 Undo\n"
               + "key Ctrl+Z\nexpect-count 2 Undo\nkey Ctrl+Z\nexpect-not Undo\n", None)],
             with_toasts("none/fan", LATTIS_UNDO="save,hide")),
]

if __name__ == "__main__":
    sys.exit(run_scenarios(SCENARIOS))
