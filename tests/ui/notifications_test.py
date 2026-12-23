import glob
import os
import sys
import zipfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

FIRST = "expect Mario Kart 8 Deluxe\nexpect Pikmin 4\nexpect Hades\n"
# The bell's tip with nothing waiting. Only the button shows it, and only where the bell is: the logo menu has no
# bell button.
BELL = "Notifications: All caught up (F6)"
HAS_BELL = f"expect {BELL}\n"
NO_BELL = f"expect-not {BELL}\n"
# What F6 opens, whatever the bell's place: no animation, so it is there at once.
POPOVER = "key F6\nwait 500\nexpect All caught up\nexpect Nothing needs your attention.\n"
CLOSED = "expect-not Nothing needs your attention.\n"
MENU_ITEM = "key F10\nwait 600\nexpect About Lattis\n"


def settings(*lines):
    """The demo with these lines under [general] in settings.toml."""
    def setup(dirs):
        dirs.use_demo()
        path = os.path.join(dirs.data, "settings.toml")
        text = ""
        if os.path.exists(path):
            with open(path) as f:
                text = f.read()
        if "[general]" in text:
            text = text.replace("[general]", "[general]\n" + "\n".join(lines), 1)
        else:
            text += "\n[general]\n" + "\n".join(lines) + "\n"
        with open(path, "w") as f:
            f.write(text)
    return setup


def rebound(dirs):
    settings()(dirs)
    with open(os.path.join(dirs.data, "settings.toml"), "a") as f:
        f.write('\n[shortcuts]\nnotifications = "F4"\n')


def settings_has(line):
    def check(result, dirs):
        with open(os.path.join(dirs.data, "settings.toml")) as f:
            return [] if line in f.read() else [f"settings.toml lacks: {line}"]
    return check


CRASHED_LOG = "lattis-20261222-143005.log"


def crashed_last_time(dirs):
    """The demo, and a log of an earlier run that has no `exited with` line."""
    dirs.use_demo()
    logs = os.path.join(dirs.root, "state", "lattis", "logs")
    os.makedirs(logs)
    with open(os.path.join(logs, CRASHED_LOG), "w") as f:
        f.write("Lattis 0.0.0\n14:30:05.000 I lattis.startup: first frame after 200 ms\n")


def crashed_with_launch_log(dirs):
    """The crashed run, one before it, and a launch log, each naming the home folder; no file manager opens."""
    crashed_last_time(dirs)
    logs = os.path.join(dirs.root, "state", "lattis", "logs")
    with open(os.path.join(logs, CRASHED_LOG), "a") as f:
        f.write(f"14:30:06.000 I lattis.startup: data dir {dirs.home}/games\n")
    with open(os.path.join(logs, "lattis-20261221-090000.log"), "w") as f:
        f.write("Lattis 0.0.0\nexited with 0\n")
    os.makedirs(os.path.join(logs, "launch"))
    with open(os.path.join(logs, "launch", "game.log"), "w") as f:
        f.write(f"wine in {dirs.home}/.wine password=hunter2\n")
    opener = os.path.join(dirs.bin, "xdg-open")
    with open(opener, "w") as f:
        f.write("#!/bin/sh\n")
    os.chmod(opener, 0o755)


def report_zip(result, dirs):
    logs = os.path.join(dirs.root, "state", "lattis", "logs")
    zips = glob.glob(os.path.join(logs, "lattis-report-*.zip"))
    if len(zips) != 1:
        return [f"expected one report zip, found {len(zips)}"]
    with zipfile.ZipFile(zips[0]) as z:
        names = sorted(z.namelist())
        wanted = sorted([CRASHED_LOG, "lattis-20261221-090000.log", "launch/game.log"])
        found = [] if names == wanted else [f"report holds {names}, wanted {wanted}"]
        for name in names:
            text = z.read(name).decode(errors="replace")
            if dirs.home in text:
                found.append(f"{name} still holds the home folder")
            if "hunter2" in text:
                found.append(f"{name} still holds a password")
        if "~/games" not in z.read(CRASHED_LOG).decode():
            found.append("the home folder wasn't replaced by ~")
        return found


# The heading is drawn in capitals while Theme.font.labelUppercase (on by default) is on.
CRASH_ITEM = ("expect NEEDS YOU\nexpect Lattis closed unexpectedly last time\n"
              f"expect {CRASHED_LOG}\nexpect Copy report\nexpect Open log\n")

SETTINGS_GENERAL ="key Ctrl+Comma\nwait 800\nexpect General\n"

SCENARIOS = [
    Scenario("the bell is in the rail by default (the toolbar is off), and the logo menu has no entry for it",
             [(FIRST + HAS_BELL + MENU_ITEM + "expect-not Notifications\n", None)],
             settings()),
    Scenario("the bell moves to the toolbar when it is on, never both",
             [(FIRST + HAS_BELL, None)],
             settings("toolbar = true")),
    Scenario("with the toolbar and the rail both off the bell is in the logo menu, as its first item",
             [(FIRST + NO_BELL + MENU_ITEM + "expect Notifications\nclick Notifications\nwait 600\n"
               + "expect All caught up\nexpect Nothing needs your attention.\n", None)],
             settings("rail_hidden = true")),
    Scenario("a fixed Logo menu choice shows no bell button, and its entry opens the popover",
             [(FIRST + NO_BELL + MENU_ITEM + "click Notifications\nwait 600\nexpect Nothing needs your attention.\n"
               + "key Escape\nwait 400\n" + CLOSED, None)],
             settings('notifications_place = "logo"', "toolbar = true")),
    Scenario("a bell hidden in the rail's button list falls back to the logo menu",
             [(FIRST + NO_BELL + MENU_ITEM + "expect Notifications\n", None)],
             settings('rail_hidden_buttons = ["notifications"]')),
    Scenario("a bell hidden in the toolbar's list falls back to the rail",
             [(FIRST + HAS_BELL, None)],
             settings("toolbar = true", 'toolbar_hidden_buttons = ["notifications"]')),
    Scenario("a fixed place that is off falls back in order, and Settings says so",
             [(FIRST + HAS_BELL + SETTINGS_GENERAL
               + "expect-has The toolbar is off, so the bell is in the rail for now.\n", None)],
             settings('notifications_place = "toolbar"')),
    Scenario("a fixed place that is off with the rail off too falls back to the logo menu",
             [(FIRST + NO_BELL + SETTINGS_GENERAL
               + "expect-has so the bell is in the logo menu for now.\n", None)],
             settings('notifications_place = "toolbar"', "rail_hidden = true")),
    Scenario("a place that is on shows no note",
             [(FIRST + HAS_BELL + SETTINGS_GENERAL + "expect Notifications\nexpect-not-has for now\n", None)],
             settings('notifications_place = "rail"')),
    Scenario("choosing the place in Settings moves the bell live and is saved",
             [(FIRST + HAS_BELL + SETTINGS_GENERAL + "click Logo menu\nwait 600\n" + NO_BELL
               + "key Escape\nwait 400\n", settings_has('notifications_place = "logo"')),
              (FIRST + NO_BELL + SETTINGS_GENERAL + "click Rail\nwait 600\n" + HAS_BELL, None)],
             settings()),
    Scenario("an unknown place keeps Automatic",
             [(FIRST + HAS_BELL, None)],
             settings('notifications_place = "somewhere"')),
    Scenario("F6 opens and closes the popover wherever the bell is",
             [(FIRST + POPOVER + "key F6\nwait 500\n" + CLOSED, None)],
             settings("toolbar = true")),
    Scenario("F6 opens and closes the popover with the bell in the rail",
             [(FIRST + POPOVER + "key F6\nwait 500\n" + CLOSED + POPOVER + "key Escape\nwait 500\n" + CLOSED, None)],
             settings()),
    Scenario("F6 opens and closes the popover with the bell in the logo menu",
             [(FIRST + POPOVER + "key F6\nwait 500\n" + CLOSED, None)],
             settings('notifications_place = "logo"')),
    Scenario("clicking the bell opens the popover, its settings button opens Settings → General",
             [(FIRST + f"click {BELL}\nwait 700\nexpect Nothing needs your attention.\nclick Notification settings\nwait 900\n"
               + "expect General\nexpect Where the bell shows. Only one place at a time.\n" + "expect-not All caught up\n", None)],
             settings()),
    Scenario("a log without exited with shows the Needs you item once, and the next start, after a clean exit, doesn't",
             [(FIRST + "key F6\nwait 500\n" + CRASH_ITEM + "expect-not All caught up\n", None),
              (FIRST + "key F6\nwait 500\nexpect All caught up\nexpect-not Lattis closed unexpectedly last time\n", None)],
             crashed_last_time),
    Scenario("Copy report in the Needs you item writes a zip of the logs without the home folder or secrets, and a toast says so",
             [(FIRST + "key F6\nwait 500\n" + CRASH_ITEM + "click Copy report\nwait 1500\n"
               + "expect Report saved, path copied\nexpect Open issue page\n", report_zip)],
             crashed_with_launch_log),
    Scenario("a rebound shortcut opens the popover and F6 no longer does",
             [(FIRST + "key F6\nwait 500\n" + CLOSED + "key F4\nwait 500\nexpect Nothing needs your attention.\n"
               + "key F4\nwait 500\n" + CLOSED, None)],
             rebound),
]

sys.exit(run_scenarios(SCENARIOS))
