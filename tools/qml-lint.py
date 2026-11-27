#!/usr/bin/env python3
# Holds the number of qmllint warnings, per file and kind, so a new one can't hide among the old ones.
# qmllint runs with the arguments the build writes, and its counts are compared with qml-lint-allowed.txt:
# the check fails when a count grows, and when it shrinks so the list stays exact. A file or kind that
# isn't listed allows none. Info messages aren't counted.
# Usage: qml-lint.py [--build <dir>] [--update]   (the build folder, build/ by default, must be built;
# ctest runs it as qml_lint)
import argparse
import json
import subprocess
import sys
from collections import Counter, defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ALLOWED = ROOT / "tools" / "qml-lint-allowed.txt"


def run_qmllint(build):
    tool = build / "qmllint-path.txt"
    arguments = build / ".rcc" / "qmllint" / "lattis.rsp"
    for needed in (tool, arguments):
        if not needed.is_file():
            sys.exit(f"qml-lint: {needed} is missing; configure and build first")
    done = subprocess.run([tool.read_text(encoding="utf-8").strip(), f"@{arguments}", "--json", "-"],
                          capture_output=True, encoding="utf-8")
    try:
        return json.loads(done.stdout)["files"]
    except (ValueError, KeyError):
        sys.exit(f"qml-lint: qmllint exited with {done.returncode} and no report\n{done.stdout}{done.stderr}")


def warnings_of(files):
    hits = defaultdict(list)  # (kind, file): one line of text for each warning
    for entry in files:
        name = Path(entry["filename"]).resolve().relative_to(ROOT).as_posix()
        for warning in entry["warnings"]:
            if warning["type"] != "info":
                where = f"{warning.get('line', 0)}:{warning.get('column', 0)}"
                hits[(warning["id"], name)].append(f"{where}: {warning['message']}")
    return hits


def main():
    parser = argparse.ArgumentParser(description="Hold the qmllint warning count.")
    parser.add_argument("--build", type=Path, default=ROOT / "build", help="a built build folder (default: build/)")
    parser.add_argument("--update", action="store_true", help="write the counts found to qml-lint-allowed.txt")
    args = parser.parse_args()

    hits = warnings_of(run_qmllint(args.build.resolve()))
    counts = Counter({key: len(lines) for key, lines in hits.items()})

    if args.update:
        lines = ["# kind  file  count; written by tools/qml-lint.py --update, only ever lower these"]
        lines += [f"{kind} {where} {n}" for (kind, where), n in sorted(counts.items())]
        ALLOWED.write_text("\n".join(lines) + "\n", encoding="utf-8")
        print(f"qml-lint: wrote {sum(counts.values())} warnings in {len(counts)} entries to "
              f"{ALLOWED.relative_to(ROOT)}")
        return 0

    allowed = Counter()
    for line in ALLOWED.read_text(encoding="utf-8").splitlines():
        if line.strip() and not line.startswith("#"):
            kind, where, n = line.split()
            allowed[(kind, where)] = int(n)

    errors = []
    for (kind, where), n in sorted(counts.items()):
        if n > allowed[(kind, where)]:
            errors.append(f"{where}: {kind}, {n} found, {allowed[(kind, where)]} allowed")
            errors += [f"    {text}" for text in hits[(kind, where)]]
    fixed = [f"{where}: {kind} is down to {counts[(kind, where)]} from {n}"
             for (kind, where), n in sorted(allowed.items()) if counts[(kind, where)] < n]
    if fixed:
        errors.append("Fewer warnings than allowed; run tools/qml-lint.py --update to lower the counts:")
        errors += ["    " + line for line in fixed]
    if errors:
        print("qml-lint: the qmllint warnings don't match tools/qml-lint-allowed.txt", file=sys.stderr)
        print("\n".join(errors), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
