#!/usr/bin/env python3
"""Makes a scratch data dir for screenshots of an emulator's release channel switches.

    tools/channel-demo.py <scratch dir> <off|pre|nightly|skipped|installed>

Installs Lichii (a fake file in <scratch dir>-home/Applications) and writes the record and the found update a check
would have made (<scratch dir>-state/lattis), so nothing is downloaded:
  off        both switches off (Lichii's own default is pre-releases on, so the record says false), up to date
  pre        pre-releases on, the numbered build-715 is the update
  nightly    both on, a dated nightly is the update
  skipped    the same, skipped (run with LATTIS_SKIP_UPDATE=lichii, or it is in installs.toml as skipped)
  installed  pre-releases off with a pre-release installed
Run with HOME=<scratch dir>-home LATTIS_OPEN_SETTINGS=emulators/lichii.
"""
import os
import shutil
import sys

repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
data = os.path.abspath(sys.argv[1])
state_name = sys.argv[2]
home = data + "-home"
state = data + "-state/lattis"

shutil.copytree(os.path.join(repo, "tools/demo-data"), data, dirs_exist_ok=True)
shutil.copytree(os.path.join(repo, "tools/demo-linked"), data, dirs_exist_ok=True)
os.makedirs(os.path.join(home, "Applications"), exist_ok=True)
os.makedirs(state, exist_ok=True)

path = os.path.join(home, "Applications", "lichii-linux-x86_64-pgo.AppImage")
with open(path, "w") as f:
    f.write("old")

tag = "build-715" if state_name == "installed" else "build-596"
installed_pre = "prerelease = \"true\"\n" if state_name != "off" else ""
record = (f'[lichii]\nroute = "appimage"\nfile = "{path}"\ntag = "{tag}"\n{installed_pre}asset_id = "1"\n'
          'asset_date = "2026-12-09T10:00:00Z"\ninstalled = "2026-12-09"\n')
nightlies = state_name in ("nightly", "skipped")
if state_name == "off" or state_name == "installed":
    record += "prereleases = \"false\"\n"
else:
    record += "prereleases = \"true\"\n"
if nightlies:
    record += 'nightlies = "true"\n'
if state_name == "skipped":
    record += 'skipped = "nightly 2026-12-17 (pre-release)"\n'
with open(os.path.join(state, "installs.toml"), "w") as f:
    f.write(record)

update = None
if state_name == "pre":
    update = ("build-715", "2026-12-16T10:00:00Z", True)
elif state_name in ("nightly", "skipped"):
    update = ("nightly", "2026-12-17T10:00:00Z", True)
with open(os.path.join(state, "found-updates.toml"), "w") as f:
    if update:
        new, date, pre = update
        f.write(f'[lichii]\ntag = "{new}"\ndate = "{date}"\nprerelease = "true"\nnotes = "- a change"\n'
                f'asset_id = "2"\nasset_name = "lichii-linux-x86_64-pgo.AppImage"\n'
                f'asset_url = "https://example.invalid/lichii.AppImage"\nasset_size = 52000000\n'
                'asset_sha256 = "' + "ab" * 32 + f'"\nasset_date = "{date}"\nurl = "https://example.invalid/lichii/releases"\n')
