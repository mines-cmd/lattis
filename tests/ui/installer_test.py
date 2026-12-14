import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import ROOT, Scenario, run_scenarios

# A game installed from its installer: while it waits for its program it shows "Finish installing", the picker lists
# what the installer made and picking sets the game's program, and the cancel dialog keeps the game until it's
# confirmed.

FIXTURES = os.path.join(ROOT, "tests", "data", "installers")
GAME = "library/games/proton-some-game.toml"


def installing(dirs):
    """The demo plus a game whose installer has run: its prefix holds the game and a shortcut to it."""
    dirs.use_demo()
    games = os.path.join(dirs.home, "Games")
    prefix = os.path.join(games, "prefixes", "some-game")
    program = os.path.join(prefix, "drive_c", "Program Files", "Some Game", "Game.exe")
    menu = os.path.join(prefix, "drive_c", "ProgramData", "Microsoft", "Windows", "Start Menu", "Programs")
    os.makedirs(os.path.dirname(program))
    os.makedirs(menu)
    with open(program, "wb") as f:
        f.write(b"MZ")
    shutil.copy(os.path.join(FIXTURES, "game.lnk"), os.path.join(menu, "Some Game.lnk"))
    installer = os.path.join(games, "setup_some_game.exe")
    shutil.copy(os.path.join(FIXTURES, "inno.exe"), installer)
    dirs.write(GAME, f'title = "Some Game"\nplatform = "proton"\nadded = 2026-12-14\ninstaller = "{installer}"\n'
                     f'install_state = "installing"\ninstall_dir = "{games}/Some Game"\nshortcut = 3193880877\n'
                     f'proton = "UMU-Latest"\nrun_with = "umu"\nprefix_dir = "{prefix}"\n')


SELECT = "type Some Game\nwait 400\nclick Some Game\nwait 300\nexpect Finish installing\n"


def game_file(dirs):
    with open(os.path.join(dirs.data, GAME)) as f:
        return f.read()


def picked(result, dirs):
    text = game_file(dirs)
    problems = []
    if "install_state" in text:
        problems.append("the game still says it is installing")
    if "Game.exe" not in text:
        problems.append("the game's program wasn't set: " + text)
    if "install_dir" not in text or "Some Game" not in text:
        problems.append("install_dir was lost: " + text)
    return problems


def kept(result, dirs):
    return None if "install_state" in game_file(dirs) else ["keeping the install changed the game's file"]


SCENARIOS = [
    Scenario("Finish installing lists what the installer made, and picking one sets the game's program",
             [(SELECT + "click Finish installing\nwait 500\nexpect Pick the program that starts the game.\n"
               "expect Game.exe\nclick Game.exe\nclick Use this program\nwait 800\nexpect-not Pick the program that starts the game.\n"
               "expect Launch\n", picked)], installing),
    Scenario("the cancel dialog keeps the game until it is confirmed",
             [(SELECT + "click Finish installing\nwait 500\nclick Cancel the install\nwait 500\n"
               "expect Cancel the install of Some Game?\nclick Keep installing\nwait 500\n"
               "expect-not Cancel the install of Some Game?\nexpect Finish installing\n", kept)], installing),
]

if __name__ == "__main__":
    sys.exit(run_scenarios(SCENARIOS))
