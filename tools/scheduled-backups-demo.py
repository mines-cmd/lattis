#!/usr/bin/env python3
"""Seeds a scratch data dir for the Scheduled backups group of Settings -> Library.

  python3 -I tools/scheduled-backups-demo.py <data dir> off|both|custom|failure

Run it after the data dir exists (tools/screenshot.sh --demo makes it, so copy the demo first:
`cp -r tools/demo-data/. <data dir>/`), then run the app with XDG_STATE_HOME=<data dir>-state
(tools/screenshot.sh does) and LATTIS_OPEN_SETTINGS=library/scheduled.

  off      no schedule; both backups made by hand a few days ago
  both     Library every week (last 3 days ago), Saves every 2 weeks (last 5 days ago), the default folder
  custom   Library every 10 days (shown as Custom), Saves every week, a folder of its own
  failure  Library every week, overdue, its last scheduled try failed; Saves every month, folder not found
"""
import datetime
import hashlib
import os
import sys


def stamp(days_ago):
    when = datetime.datetime.now().astimezone() - datetime.timedelta(days=days_ago)
    return when.isoformat(timespec="seconds")


def write(path, text):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w", encoding="utf-8") as f:
        f.write(text)


def main():
    if len(sys.argv) != 3 or sys.argv[2] not in ("off", "both", "custom", "failure"):
        sys.exit(__doc__)
    data = os.path.abspath(sys.argv[1])
    mode = sys.argv[2]
    key = hashlib.sha1(data.encode()).hexdigest()[:12]
    state = data + "-state/lattis"
    folder = data + "-backups"
    os.makedirs(folder, exist_ok=True)

    # Files for the status line's sizes.
    library = os.path.join(folder, "lattis-library-2026-12-19.tar.zst")
    saves = os.path.join(folder, "lattis-saves-2026-12-17.tar.zst")
    for path, size in ((library, 412 * 1024 * 1024), (saves, 2 * 1024 * 1024 * 1024 + 300 * 1024 * 1024)):
        with open(path, "wb") as f:
            f.truncate(size)

    days = {"off": (3, 5), "both": (3, 5), "custom": (4, 6), "failure": (10, 2)}[mode]
    write(f"{state}/backups-{key}.toml",
          f'[library]\npath = "{library}"\ntime = {stamp(days[0])}\n\n[saves]\npath = "{saves}"\ntime = {stamp(days[1])}\n')

    settings = {
        "off": "",
        "both": "schedule_library = 7\nschedule_saves = 14\n",
        "custom": f'schedule_library = 10\nschedule_saves = 7\nschedule_folder = "{folder}"\nschedule_keep = 3\n',
        "failure": f'schedule_library = 7\nschedule_saves = 30\nschedule_folder = "{data}-unplugged/backups"\n',
    }[mode]
    path = f"{data}/settings.toml"
    existing = ""
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            existing = f.read()
    if settings:
        existing = existing.rstrip("\n") + ("\n\n" if existing.strip() else "") + "[backup]\n" + settings
    write(path, existing)

    if mode == "failure":
        write(f"{state}/scheduled-attempts-{key}.toml",
              f'[library]\ntime = {stamp(0)}\nerror = "Not enough room on Backup drive: needs 1.2 GB"\n')
    print(f"seeded {mode}: state in {state}")


main()
