#!/usr/bin/env python3
"""Gives a demo data dir its own save backup folder, with many backups of Hades and a few of two more games.

    python3 -I tools/demo-backups.py <data dir>

Points `[backup] auto_folder` in the data dir's settings.toml at <data dir>/saves (screenshots would otherwise
show the real ~/.local/share/lattis-saves), and fills it with empty archives named as the app names them, so the
backup lists scroll. Run it after tools/screenshot.sh --demo has copied the demo in, or on a copy of it.
"""
import datetime
import os
import sys

data = os.path.abspath(sys.argv[1])
folder = os.path.join(data, "saves")
games = {"steam-1145360": 18, "steam-413150": 3, "steam-367520": 2}
start = datetime.datetime(2026, 11, 1, 20, 30, 0)

for key, count in games.items():
    os.makedirs(os.path.join(folder, key), exist_ok=True)
    for n in range(count):
        when = start + datetime.timedelta(days=n * 2, minutes=n * 7)
        with open(os.path.join(folder, key, when.strftime("%Y-%m-%d-%H%M%S") + ".tar.zst"), "wb") as f:
            f.write(b"\0" * (4096 * (n + 1)))

settings = os.path.join(data, "settings.toml")
text = open(settings).read() if os.path.exists(settings) else ""
if "auto_folder" not in text:
    with open(settings, "w") as f:
        f.write(text.rstrip("\n") + f'\n\n[backup]\nauto_folder = "{folder}"\n')
