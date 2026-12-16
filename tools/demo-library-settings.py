#!/usr/bin/env python3
"""Fills a scratch data dir so Settings → Library shows its less common states in a screenshot.

    python3 -I tools/demo-library-settings.py <data dir> [--no-saves-list] [--default-folder]

Run it before tools/screenshot.sh <data dir> <out.png> (the app's state dir is <data dir>-state/lattis there):

- a library backup made two days ago (48 MB) and none of saves, so the Backup rows show both statuses;
- an Import that moved seven folders aside, so the Backup card has its amber row;
- the save locations list downloaded two days ago (--no-saves-list leaves it out: "Not downloaded yet");
- a save backup folder off the default, so Reset shows (--default-folder leaves settings.toml alone).
"""
import datetime
import hashlib
import json
import os
import sys

args = [a for a in sys.argv[1:] if not a.startswith("--")]
flags = {a for a in sys.argv[1:] if a.startswith("--")}
data = os.path.abspath(args[0])
state = data + "-state/lattis"
key = hashlib.sha1(data.encode()).hexdigest()[:12]
now = datetime.datetime.now().astimezone()
two_days = (now - datetime.timedelta(days=2)).replace(microsecond=0)


def toml_time(when):
    return when.isoformat()


os.makedirs(state, exist_ok=True)
backup = os.path.join(data, "demo-backups", "lattis-library.tar.zst")
os.makedirs(os.path.dirname(backup), exist_ok=True)
with open(backup, "wb") as f:
    f.truncate(48 * 1000 * 1000)
with open(os.path.join(state, f"backups-{key}.toml"), "w") as f:
    f.write(f'[library]\npath = "{backup}"\ntime = {toml_time(two_days)}\n')

aside = []
for n in range(7):
    folder = os.path.join(data, "demo-aside", f"before-import-{n}")
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "save.bin"), "wb") as f:
        f.truncate(170 * 1000 * 1000)
    aside.append(folder)
quoted = ", ".join(f'"{p}"' for p in aside)
imported = (now - datetime.timedelta(days=2)).replace(microsecond=0)
with open(os.path.join(state, f"imports-{key}.toml"), "w") as f:
    f.write(f'[[import]]\nkind = "saves"\narchive = "{backup}"\ntime = {toml_time(imported)}\n'
            f'moved_aside = [{quoted}]\nnotice = false\n')

if "--no-saves-list" not in flags:
    manifest = os.path.join(state, "saves-manifest")
    os.makedirs(manifest, exist_ok=True)
    with open(os.path.join(manifest, "meta.json"), "w") as f:
        json.dump({"etag": "demo", "fetched": two_days.astimezone(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                   "checked": two_days.astimezone(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}, f)

if "--default-folder" not in flags:
    settings = os.path.join(data, "settings.toml")
    text = open(settings).read() if os.path.exists(settings) else ""
    if "auto_folder" not in text:
        with open(settings, "w") as f:
            f.write(text.rstrip("\n") + f'\n\n[backup]\nauto_folder = "{os.path.expanduser("~")}/Sync/lattis-saves"\n')
