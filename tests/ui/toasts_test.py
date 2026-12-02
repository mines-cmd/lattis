import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

# The toast stack, filled by the screenshot hook LATTIS_TOASTS (set through dirs.env) and fanned out by
# hovering its front toast: folded, the ones behind are drawn with their text faded out, which the driver
# doesn't count as visible.


def with_toasts(spec):
    def setup(dirs):
        dirs.use_demo()
        dirs.env["LATTIS_TOASTS"] = spec
    return setup


FRONT = "Looked up 12 new games"
FAN = f"expect {FRONT}\nhover {FRONT}\nwait 800\n"

SCENARIOS = [
    # plain, short, plain again, success: the repeat brings the first one to the front instead of adding a copy,
    # then the success arrives in front of it.
    Scenario("messages stack with the newest in front, and a repeated message is one toast",
             [(FAN + "expect-count 1 Mario Tennis Aces added\n"
               + "expect-above Steam's folder isn't found | Mario Tennis Aces added\n"
               + f"expect-above Mario Tennis Aces added | {FRONT}\n", None)],
             with_toasts("plain,short,plain,success")),
    Scenario("a message too long for a line shows as its title and Show",
             [("expect Couldn't launch Hades\nexpect Show\nexpect-not Steam didn't close within 30 seconds; "
               + "nothing was applied, and Hades wasn't launched\n", None)],
             with_toasts("error")),
    # Two Undo toasts, the older first: only the newer keeps its link, so Undo (and Ctrl+Z) means one change.
    Scenario("only the newest Undo toast keeps its Undo",
             [("expect Hidden Pikmin 4\nhover Hidden Pikmin 4\nwait 800\nexpect Hidden Hades\n"
               + "expect-count 1 Undo\nexpect-above Hidden Hades | Hidden Pikmin 4\n", None)],
             with_toasts("undo,undo2")),
]

if __name__ == "__main__":
    sys.exit(run_scenarios(SCENARIOS))
