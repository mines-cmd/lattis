#!/usr/bin/env python3
"""Fills a scratch data dir so Settings → Library shows its less common states in a screenshot.

    python3 -I tools/demo-library-settings.py <data dir> [--no-saves-list] [--default-folder] [--removed] [--no-hidden] [--unlisted] [--no-tags] [--problem] [--palette]

Run it before tools/screenshot.sh <data dir> <out.png> (the app's state dir is <data dir>-state/lattis there):

- a library backup made two days ago (48 MB) and none of saves, so the Backup rows show both statuses;
- an Import that moved seven folders aside, so the Backup card has its amber row;
- the save locations list downloaded two days ago (--no-saves-list leaves it out: "Not downloaded yet");
- a save backup folder off the default, so Reset shows (--default-folder leaves settings.toml alone);
- --removed: fourteen removed games (Steam, Epic) beside the demo's one hidden game; --no-hidden unhides it;
- --unlisted: a tag on a game that tags.toml doesn't list; --no-tags: no tags at all;
- --problem: a game file with a year that isn't a number, so the library has a problem;
- --palette: your own tag palette in the Ember colors, so Tag colors shows Reset.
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

# Hidden and removed games, Tags and Problems (each is off unless asked for).
library = os.path.join(data, "library")
if "--removed" in flags:
    lines = ["[steam]"] + [f'"{1000 + n}" = "{t}"' for n, t in enumerate(
        ["Doom (2016)", "Celeste", "Hollow Knight", "Portal 2", "Stardew Valley", "Terraria", "Dead Cells",
         "Hades II", "Inside", "Limbo"])]
    lines += ["", "[epic]", '"Sugar" = "Hades"', '"Quail" = "Rocket League"', '"Kite" = "Fall Guys"',
              '"Crab" = "Fortnite"']
    with open(os.path.join(library, "removed.toml"), "w") as f:
        f.write("\n".join(lines) + "\n")
if "--no-hidden" in flags:
    path = os.path.join(library, "games", "steam-730.toml")
    text = open(path).read().replace("hidden = true\n", "")
    open(path, "w").write(text)
if "--unlisted" in flags:
    path = os.path.join(library, "games", "switch-pikmin-4.toml")
    text = open(path).read().replace('tags = ["Adventure"]', 'tags = ["Adventure", "Cozy"]')
    open(path, "w").write(text)
if "--no-tags" in flags:
    for name in os.listdir(os.path.join(library, "games")):
        path = os.path.join(library, "games", name)
        lines = [l for l in open(path).read().split("\n") if not l.startswith("tags = ")]
        open(path, "w").write("\n".join(lines))
    with open(os.path.join(library, "tags.toml"), "w") as f:
        f.write("# Tags.\n")
if "--problem" in flags:
    path = os.path.join(library, "games", "switch-pikmin-4.toml")
    text = open(path).read().replace("year = 2023", 'year = "later"')
    open(path, "w").write(text)
if "--palette" in flags:
    colors = os.path.join(data, "themes", "colors")
    os.makedirs(colors, exist_ok=True)
    with open(os.path.join(colors, "Ember.toml"), "w") as f:
        f.write('[tags]\npalette = ["#e03230", "#d16a00", "#c0b600", "#3cbc0e", "#017eb9", "#8e58e2", "#d23984", "#69788b"]\n')
