import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from harness import Scenario, run_scenarios

# The demo's Steam games: Hades 1145360. Friends 0 is in the game, 1-2 played it recently, 3-4 before.
HADES = 1145360
GAMES = [
    {"appid": HADES, "playtime_forever": 900, "playtime_2weeks": 120},
    {"appid": HADES, "playtime_forever": 3000, "playtime_2weeks": 985},
    {"appid": HADES, "playtime_forever": 1500, "playtime_2weeks": 60},
    {"appid": HADES, "playtime_forever": 400},
    {"appid": HADES, "playtime_forever": 100},
]
NAMES = ["Mira", "Ben", "Kasper", "Noor", "Tomasz"]
IDS = [str(76561198000001000 + i) for i in range(len(NAMES))]

# The fetch starts 10 s after the first frame; the fixtures answer at once.
FETCHED = "wait 13000\n"
FIRST = "expect Hades\n"
# Searched, so the three rows are in view.
SETTINGS = ("key Ctrl+Comma\nwait 800\nexpect General\nclick Game page\nwait 500\n"
            "click Search the game page settings\ntype Friends\nwait 500\n")


def write_json(path, value):
    with open(path, "w") as f:
        json.dump(value, f)


def setup(key=True, steam="", game_page=""):
    def run(dirs):
        dirs.use_demo()
        folder = os.path.join(dirs.root, "web")
        os.makedirs(folder)
        write_json(os.path.join(folder, "ISteamUser-GetFriendList-v1.json"),
                   {"friendslist": {"friends": [{"steamid": i, "relationship": "friend"} for i in IDS]}})
        players = [{"steamid": i, "personaname": n, "avatarmedium": f"https://avatars.example/{n.lower()}_medium.jpg"}
                   for i, n in zip(IDS, NAMES)]
        players[0].update({"gameid": str(HADES), "gameextrainfo": "Hades"})
        write_json(os.path.join(folder, "ISteamUser-GetPlayerSummaries-v2.json"), {"response": {"players": players}})
        for i, game in zip(IDS, GAMES):
            write_json(os.path.join(folder, f"IPlayerService-GetOwnedGames-v1-{i}.json"),
                       {"response": {"game_count": 1, "games": [game]}})
        dirs.env["LATTIS_STEAM_WEB_FIXTURES"] = folder
        if key:
            dirs.write("credentials.toml", '[steam]\nweb_key = "TESTKEY"\n')
        path = os.path.join(dirs.data, "settings.toml")
        with open(path) as f:
            text = f.read()
        # The demo's [steam] section is already there: a second one would be a TOML error.
        with open(path, "w") as f:
            f.write(text.replace('path = "steam"', 'path = "steam"' + steam) + game_page)
    return run


def broken_steam(**options):
    """A `steam` on PATH that can't be started: opening a steam:// URL fails, and the real client is never run."""
    base = setup(**options)

    def run(dirs):
        base(dirs)
        program = os.path.join(dirs.bin, "steam")
        with open(program, "w") as f:
            f.write("#!/nonexistent/sh\n")
        os.chmod(program, 0o755)
    return run


def with_messages(base, extra=""):
    """A scenario's setup plus a sign-in and unread messages from Mira (two) and Ben (one)."""
    def run(dirs):
        base(dirs)
        folder = dirs.env["LATTIS_STEAM_WEB_FIXTURES"]
        offset = 76561197960265728
        write_json(os.path.join(folder, "signin.json"), {"account_name": "Demo"})
        write_json(os.path.join(folder, "IFriendMessagesService-GetActiveMessageSessions-v1.json"),
                   {"response": {"message_sessions": [
                       {"accountid_friend": int(IDS[0]) - offset, "last_message": 1800000100, "last_view": 1,
                        "unread_message_count": 2},
                       {"accountid_friend": int(IDS[1]) - offset, "last_message": 1800000200, "last_view": 1,
                        "unread_message_count": 1}], "timestamp": 1800000300}})
        for i, text in ((IDS[0], "are you around?"), (IDS[1], "gg")):
            write_json(os.path.join(folder, f"IFriendMessagesService-GetRecentMessages-v1-{i}.json"),
                       {"response": {"messages": [{"accountid": int(i) - offset, "timestamp": 1800000100,
                                                   "message": text}], "more_available": False}})
        if extra:
            path = os.path.join(dirs.data, "settings.toml")
            with open(path) as f:
                text = f.read()
            with open(path, "w") as f:
                f.write(text.replace('path = "steam"', 'path = "steam"' + extra))
    return run


NO_STEAM = "wait 300\nexpect-has Couldn't open Steam\n"
GRID = ('\n[general]\nview = "grid"\ngrid_show_titles = true\ngrid_cover_width = 100\n'
        '\n[game_page]\ngrid_panels = ["info", "friends"]\n')


def settings_has(*lines):
    def check(result, dirs):
        with open(os.path.join(dirs.data, "settings.toml")) as f:
            text = f.read()
        return [f"settings.toml lacks: {line}" for line in lines if line not in text]
    return check


SCENARIOS = [
    Scenario("a Steam game's page lists the friends who play it, by group",
             [("click Hades\n" + FETCHED + "expect View all\nexpect Playing now\nexpect Played recently  2\n"
               "expect Played previously  2\nexpect Ben\nexpect Mira\nexpect-not Tomasz\n", None)],
             setup()),
    Scenario("no panel on a game that isn't Steam's",
             [("click Hades\n" + FETCHED + "expect View all\nclick Mario Kart 8 Deluxe\nwait 500\n"
               "expect Mario Kart 8 Deluxe\nexpect-not View all\nexpect-not Playing now\n", None)],
             setup()),
    Scenario("no key, no panel",
             [("click Hades\n" + FETCHED + "expect Hades\nexpect-not View all\nexpect-not Playing now\n", None)],
             setup(key=False)),
    Scenario("the switch in settings.toml turns the fetch off",
             [("click Hades\n" + FETCHED + "expect Hades\nexpect-not View all\n", None)],
             setup(steam="\nfriends_activity = false")),
    Scenario("a group that is off is left out of the panel; with all three off the panel is gone",
             [("click Hades\n" + FETCHED + "expect View all\nexpect Playing now\n"
               + SETTINGS + "toggle Friends playing now\nwait 300\nexpect-off Friends playing now\n"
               "expect Played recently  3\nexpect Played previously  2\n"
               "toggle Friends who played recently\nwait 300\nexpect-not Played recently  3\n"
               "toggle Friends who played previously\nwait 300\nexpect-off Friends who played previously\n"
               "expect-not View all\nexpect-not Played previously  2\n"
               "key Ctrl+W\nwait 500\nexpect Hades\nexpect-not View all\n",
               settings_has('friends_groups = []'))],
             setup()),
    Scenario("the chip and the info row count the friends who played, whatever the groups; none on a non-Steam game",
             [("click Hades\n" + FETCHED + "expect FRIENDS\nexpect 5 play\nexpect Friends\n"
               "click Mario Kart 8 Deluxe\nwait 500\nexpect Mario Kart 8 Deluxe\nexpect-not 5 play\n", None)],
             setup(game_page='\n[game_page]\nchips = ["friends_playing"]\ninfo_rows = ["friends_playing"]\n'
                             'friends_groups = []\n')),
    Scenario("Settings → Game page lists the friends chip and row and the three groups",
             [("expect Hades\nkey Ctrl+Comma\nwait 800\nexpect General\nclick Game page\nwait 500\n"
               "click Search the game page settings\ntype Friends who play\nwait 500\n"
               "expect Friends who played recently\nexpect Friends who played previously\n", None)],
             setup()),
    Scenario("no chip without a key or with the switch off",
             [("click Hades\n" + FETCHED + "expect Hades\nexpect-not 5 play\n", None)],
             setup(key=False, game_page='\n[game_page]\nchips = ["friends_playing"]\ninfo_rows = ["friends_playing"]\n')),
    Scenario("friends_groups in settings.toml picks the groups and survives a restart",
             [("click Hades\n" + FETCHED + "expect View all\nexpect Played recently  3\n"
               "expect-not Playing now\nexpect-not Played previously  2\n", None),
              ("click Hades\nwait 800\nexpect Played recently  3\nexpect-not Playing now\n", None)],
             setup(game_page='\n[game_page]\nfriends_groups = ["recent"]\n')),
    Scenario("a click on a friend's row says why when Steam can't open the chat",
             [("click Hades\n" + FETCHED + "expect View all\nexpect-not-has Couldn't open Steam\nclick Ben\n" + NO_STEAM,
               None)],
             broken_steam()),
    Scenario("a click on an earlier friend's picture says why when Steam can't open the chat",
             [("click Hades\n" + FETCHED + "expect View all\nclick Chat with Noor\n" + NO_STEAM, None)],
             broken_steam()),
    Scenario("View all says why when Steam can't open the page",
             [("click Hades\n" + FETCHED + "expect View all\nclick View all\n" + NO_STEAM, None)],
             broken_steam()),
    Scenario("the grid's panel says it too",
             [("click Hades\n" + FETCHED + "expect View all\nclick Ben\n" + NO_STEAM, None)],
             broken_steam(game_page=GRID)),
    Scenario("unread messages: a Messages section (newest first, with the text and a count), the bell's number and a click on a row",
             [(FETCHED + "key F6\nwait 500\nexpect Messages\nexpect Open Steam chat\nexpect Ben\nexpect gg\nexpect Mira\n"
               "expect are you around?\nclick Ben\n" + NO_STEAM, None)],
             with_messages(broken_steam())),
    Scenario("with Show message text off the rows only count the messages",
             [(FETCHED + "key F6\nwait 500\nexpect Messages\nexpect 2 new messages\nexpect 1 new message\n"
               "expect-not are you around?\nexpect-not gg\n", None)],
             with_messages(setup(), "\nmessage_text = false")),
    Scenario("with Friend messages off there is no section",
             [(FETCHED + "key F6\nwait 500\nexpect All caught up\nexpect-not Messages\nexpect-not Mira\n", None)],
             with_messages(setup(), "\nfriend_messages = false")),
]

sys.exit(run_scenarios(SCENARIOS))
