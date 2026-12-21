#!/usr/bin/env python3
"""Makes a scratch data dir with found updates, for screenshots of skipping update versions.

    tools/skip-update-demo.py <scratch dir> [--no-notes <id>,...]

Copies the demo library into <scratch dir>, makes SuperTuxKart an AppImage game with a source, installs mGBA and
DuckStation (fake files in <scratch dir>-home/Applications) and writes the updates a check would have found
(found-updates.toml in <scratch dir>-state/lattis), so nothing is downloaded. Run the screenshot with
HOME=<scratch dir>-home; LATTIS_SKIP_UPDATE=mgba,game:linux-supertuxkart then skips two of the three.
--no-notes leaves the release notes out of those found updates (mgba, duckstation, game:linux-supertuxkart), for
the notification center's rows without notes. It also writes one Recent entry, "Updated mGBA to 0.10.5", that
carries its notes, so the notification center has a row to open read-only.
"""
import os
import shutil
import sys
import time

no_notes = set(sys.argv[3].split(",")) if len(sys.argv) > 3 and sys.argv[2] == "--no-notes" else set()

repo = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
data = os.path.abspath(sys.argv[1])
home = data + "-home"
state = data + "-state/lattis"

shutil.copytree(os.path.join(repo, "tools/demo-data"), data, dirs_exist_ok=True)
shutil.copytree(os.path.join(repo, "tools/demo-linked"), data, dirs_exist_ok=True)
os.makedirs(os.path.join(home, "Applications"), exist_ok=True)
os.makedirs(state, exist_ok=True)

game = os.path.join(data, "library/games/linux-supertuxkart.toml")
with open(game) as f:
    text = f.read()
appimage = os.path.join(data, "linux-games/SuperTuxKart/SuperTuxKart.AppImage")
with open(appimage, "wb") as f:
    f.write(b"\x7fELF\x02\x01\x01\x00AI\x02" + bytes(64))
os.chmod(appimage, 0o755)
if "update_source" not in text:
    text = text.replace("linux-games/SuperTuxKart/run_game.sh", "linux-games/SuperTuxKart/SuperTuxKart.AppImage")
    with open(game, "w") as f:
        f.write(text + 'update_source = "github:supertuxkart/stk-code"\nupdate_asset = "SuperTuxKart-*.AppImage"\n')

installs = ""
found = ""
emulators = {
    "mgba": ("mGBA-0.10.5-appimage-x64.appimage", "0.10.5", "0.10.6", "mGBA-0.10.6-appimage-x64.appimage"),
    "duckstation": ("DuckStation-x64.AppImage", "v0.1-1", "v0.1-2", "DuckStation-x64.AppImage"),
}
for id, (old, old_tag, new_tag, new) in emulators.items():
    path = os.path.join(home, "Applications", old)
    with open(path, "w") as f:
        f.write("old")
    installs += (f'[{id}]\nroute = "appimage"\nfile = "{path}"\ntag = "{old_tag}"\nasset_id = "1"\n'
                 'asset_date = "2026-10-01T10:00:00Z"\ninstalled = "2026-10-01"\n\n')
    notes = "" if id in no_notes else f"## {id}\\n- a change in {new_tag}"
    found += (f'[{id}]\ntag = "{new_tag}"\ndate = "2026-11-01T10:00:00Z"\nnotes = "{notes}"\n'
              f'asset_id = "2"\nasset_name = "{new}"\nasset_url = "https://example.invalid/{new}"\nasset_size = 52000000\n'
              'asset_sha256 = "' + "ab" * 32 + '"\nasset_date = "2026-11-01T10:00:00Z"\nurl = "https://example.invalid/' + id + '/releases"\n\n')

with open(os.path.join(state, "installs.toml"), "w") as f:
    f.write(installs)

stk_notes = "" if "game:linux-supertuxkart" in no_notes else "## SuperTuxKart 1.5\\n- new tracks"
found += ('["game:linux-supertuxkart"]\ntag = "1.5"\ndate = "2026-11-01T10:00:00Z"\nnotes = "' + stk_notes + '"\n'
          'asset_id = "9"\nasset_name = "SuperTuxKart-1.5.AppImage"\nasset_url = "https://example.invalid/SuperTuxKart-1.5.AppImage"\n'
          'asset_size = 480000000\nasset_sha256 = "' + "cd" * 32 + '"\nasset_date = "2026-11-01T10:00:00Z"\nurl = "https://example.invalid/stk/releases"\n')
with open(os.path.join(state, "found-updates.toml"), "w") as f:
    f.write(found)

with open(os.path.join(state, "game-updates.toml"), "w") as f:
    f.write('[linux-supertuxkart]\nfile = "' + appimage
            + '"\nsize = 90\nsha256 = "' + "00" * 32 + '"\nasset_id = "5"\nasset_date = "2026-09-01T10:00:00Z"\ntag = "1.4"\n')

now = int(time.time() * 1000)
recent = (f'[{now}]\nkind = "updated"\nicon = "chip"\ntitle = "Updated mGBA to 0.10.5"\ndetail = ""\nat = "{now - 90 * 1000}"\n'
          'notes = "mGBA|0.10.5"\nnotes_text = "## What changed\\n- Faster rewinding\\n- Fixed a crash when loading save states\\n\\n'
          '### Fixes\\n- Controller hotplug works again"\nnotes_url = "https://example.invalid/mgba/releases"\n')
with open(os.path.join(state, "recent-notifications.toml"), "w") as f:
    f.write(recent)
