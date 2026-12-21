#!/usr/bin/env python3
"""Writes the files that make the app see a newer Lattis, for screenshots of its update (the notification center's
Lattis card, the update dialog).

    tools/app-update-demo.py <scratch dir> [--no-notes | --long-notes]

Run it after tools/skip-update-demo.py on the same scratch dir. It writes <scratch dir>-release.json (a release 99.0.0
with notes, without them with --no-notes, or with notes too long for the Release notes window with --long-notes) and a stand-in AppImage in <scratch dir>-home, then prints the variables
to run the screenshot with (LATTIS_UPDATE=check also asks for the check; add LATTIS_INSTALL_FIXTURES=<an empty folder>).
"""
import json
import os
import sys

data = os.path.abspath(sys.argv[1])
home = data + "-home"
tag = "99.0.0"
name = f"Lattis-{tag}-x86_64.AppImage"
body = "" if "--no-notes" in sys.argv else "## What's new\n- A notification center for everything that needs you\n- Fixed a crash on startup"
if "--long-notes" in sys.argv:
    body = "## New\n" + "".join(f"- A new thing number {n}, described in a sentence of some length\n" for n in range(1, 11)) \
        + "## Fixed\n" + "".join(f"- A fixed thing number {n}, described in a sentence of some length\n" for n in range(1, 9))

os.makedirs(home, exist_ok=True)
release = data + "-release.json"
appimage = os.path.join(home, "Lattis.AppImage")
with open(release, "w") as f:
    json.dump({"tag_name": f"v{tag}", "published_at": "2026-11-01T10:00:00Z", "body": body,
               "assets": [{"id": 1, "name": name, "size": 96000000, "digest": "sha256:" + "ab" * 32,
                           "browser_download_url": f"https://example.invalid/{name}"}]}, f)
with open(appimage, "w") as f:
    f.write("old")
print(f"HOME={home} LATTIS_UPDATE=check LATTIS_UPDATE_RELEASE={release} LATTIS_UPDATE_APPIMAGE={appimage}")
