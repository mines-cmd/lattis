#!/usr/bin/env python3
"""Fills a scratch data dir so Lattis shows Steam friends with unread messages (for tools/screenshot.sh).

    python3 -I tools/steam-messages-demo.py <data dir> [--one] [--text-off] [--unlisted] [--no-friends]
                                                       [--position=<same|bottom_center|bottom_left|bottom_right|top_left|top_right>]

Run it after the demo library is in the data dir (`tools/screenshot.sh --demo` would copy it too late, so copy it first:
`cp -r tools/demo-data/. <data dir>/`). It writes a folder of Steam Web API answers next to the data dir
(`<data dir>-web`, for LATTIS_STEAM_WEB_FIXTURES), a Web API key and the settings that follow.

- the default: three friends, Marco with 3 unread messages, Alice and jorge_77 with one;
- --one: Alice only;
- --text-off: `[steam] message_text = false`, so rows say "3 new messages";
- --unlisted: a fourth sender who is not on the friends list and whose name lookup fails ("Steam user", a mail icon);
- --no-friends: no Web API key and no friends list, as for a QR sign-in without a key: every sender is named (and has a
  picture) from the access-token lookup, `ISteamUserOAuth-GetUserSummaries-v1.json`;
- --position=<place>: `[toast] messages_position` in a Soft.toml that layers on the built-in style.

Messages are polled 10 s after the first frame, so give the screenshot a delay of 14000 or more. The run prints the
variables to pass.
"""
import json
import os
import sys
import time

args = [a for a in sys.argv[1:] if not a.startswith("--")]
flags = {a.split("=")[0]: (a.split("=", 1) + [""])[1] for a in sys.argv[1:] if a.startswith("--")}
data = os.path.abspath(args[0])
web = data + "-web"
os.makedirs(web, exist_ok=True)

BASE = 76561197960265728
# (id, name, text, unread, seconds ago, on the friends list)
MARCO = (76561198000001001, "Marco", "did you see the new patch notes? also check what they did to the shop", 3, 20, True)
ALICE = (76561198000001000, "Alice", "want to play some co-op tonight?", 1, 4 * 60, True)
JORGE = (76561198000001002, "jorge_77", "gg", 1, 62 * 60, True)
STRANGER = (76561198000001003, "Someone else", "hi, is this still for sale?", 2, 65 * 60, False)
PEOPLE = [ALICE[:4] + (5,) + ALICE[5:]] if "--one" in flags else [MARCO, ALICE, JORGE]
if "--unlisted" in flags:
    PEOPLE.append(STRANGER)


def write(name, value):
    with open(os.path.join(web, name), "w") as f:
        json.dump(value, f)


now = int(time.time())
NO_FRIENDS = "--no-friends" in flags
listed = [] if NO_FRIENDS else [p for p in PEOPLE if p[5]]
write("ISteamUser-GetFriendList-v1.json",
      {"friendslist": {"friends": [{"steamid": str(p[0]), "relationship": "friend"} for p in listed]}})
write("ISteamUser-GetPlayerSummaries-v2.json",
      {"response": {"players": [{"steamid": str(p[0]), "personaname": p[1],
                                 "avatarmedium": f"https://avatars.example/{p[1].lower()}_medium.jpg"} for p in listed]}})
# The sign-in's own lookup knows everyone but the --unlisted stranger (a failed lookup).
write("ISteamUserOAuth-GetUserSummaries-v1.json",
      {"players": [{"steamid": str(p[0]), "personaname": p[1],
                    "avatarmedium": f"https://avatars.example/{p[1].lower()}_medium.jpg"}
                   for p in PEOPLE if p is not STRANGER]})
write("signin.json", {"account_name": "Demo"})
write("IFriendMessagesService-GetActiveMessageSessions-v1.json",
      {"response": {"message_sessions": [{"accountid_friend": p[0] - BASE, "last_message": now - p[4],
                                           "last_view": now - 86400, "unread_message_count": p[3]} for p in PEOPLE],
                    "timestamp": now}})
for p in PEOPLE:
    write(f"IFriendMessagesService-GetRecentMessages-v1-{p[0]}.json",
          {"response": {"messages": [{"accountid": p[0] - BASE, "timestamp": now - p[4], "message": p[2]}],
                        "more_available": False}})

if not NO_FRIENDS:
    with open(os.path.join(data, "credentials.toml"), "w") as f:
        f.write('[steam]\nweb_key = "TESTKEY"\n')

path = os.path.join(data, "settings.toml")
with open(path) as f:
    text = f.read()
extra = "\nmessage_text = false" if "--text-off" in flags else ""
text = text.replace('path = "steam"', 'path = "steam"' + extra, 1)
with open(path, "w") as f:
    f.write(text)

if flags.get("--position"):
    styles = os.path.join(data, "themes", "styles")
    os.makedirs(styles, exist_ok=True)
    with open(os.path.join(styles, "Soft.toml"), "w") as f:
        f.write(f'[toast]\nmessages_position = "{flags["--position"]}"\n')

print(f"LATTIS_STEAM_WEB_FIXTURES={web}")
