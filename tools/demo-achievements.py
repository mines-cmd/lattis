#!/usr/bin/env python3
"""Gives Hades 40 achievements (14 done) in the demo's fake Steam, so the achievements viewer scrolls.

    python3 -I tools/demo-achievements.py [<steam dir>]

The default is tools/demo-data/steam. Uses the fixture builder the tests use.
"""
import importlib.util
import os
import sys

TOOLS = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(TOOLS)
APP_ID = 1145360
COUNT = 40
DONE = 14

spec = importlib.util.spec_from_file_location(
    "make_fixtures", os.path.join(REPO, "tests", "data", "steam", "appcache", "stats", "make-fixtures.py"))
mk = importlib.util.module_from_spec(spec)
spec.loader.exec_module(mk)

steam = sys.argv[1] if len(sys.argv) > 1 else os.path.join(TOOLS, "demo-data", "steam")
stats = os.path.join(steam, "appcache", "stats")
os.makedirs(stats, exist_ok=True)

bits = [mk.achievement(i, f"A{i}", dict(english=f"Achievement number {i + 1}"),
                       dict(english="Do the thing, then do it again somewhere else."), f"a{i}")
        for i in range(COUNT)]
schema = mk.schema(APP_ID, "Hades", mk.kv_map("0", mk.kv_str("type", "ACHIEVEMENTS"), mk.kv_map("bits", *bits)))
progress = mk.progress(mk.stat_progress(0, (1 << DONE) - 1, {i: 1700000000 + i * 86400 for i in range(DONE)}))
for name, body in ((f"UserGameStatsSchema_{APP_ID}.bin", schema), (f"UserGameStats_{mk.USER}_{APP_ID}.bin", progress)):
    with open(os.path.join(stats, name), "wb") as f:
        f.write(body + b"\x08")
