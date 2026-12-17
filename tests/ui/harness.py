"""Runs scripted UI scenarios against the real app, offscreen, on scratch dirs.

A scenario prepares a data dir, then replays a script (see UiDriver, src/core/uidriver.h) and
fails on a wrong screen, a non-zero exit or a QML warning. Run a test file with
`python3 -I tests/ui/<name>_test.py <path to lattis>`.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
DEMO = os.path.join(ROOT, "tools", "demo-data")

# Lines that match WARNING_PATTERN but are not bugs. Add the exact text with the reason.
KNOWN_WARNINGS = [
    # The demo's achievements name icons that Steam's hosts don't have, so a machine with a network gets a 404 for each.
    "QML FadeImage: Error transferring https://shared.fastly.steamstatic.com/",
    "QML FadeImage: Error transferring https://cdn.fastly.steamstatic.com/",
    # The installer scenarios' game program is two bytes of "MZ", so it has no icon to read.
    "QML FadeImage: Failed to get image from provider: image://exeicon/",
]

WARNING_PATTERN = re.compile(
    r"TypeError|ReferenceError|Unable to assign|Binding loop|is not a type|Cannot (read|assign|anchor)"
    r"|(qrc:|file://)\S*\.qml:\d+|^QQml|^qt\.qml|^qml:"
)
FRAME_PATTERN = re.compile(r"first frame after (\d+) ms")

# Offscreen is software-rendered and runs beside other tests; the 300 ms budget is measured with
# tools/screenshot.sh. This only catches a start that has gone wrong.
FIRST_FRAME_LIMIT_MS = 3000


class Dirs:
    def __init__(self, root):
        self.root = root
        self.data = os.path.join(root, "data")
        self.home = os.path.join(root, "home")
        self.runtime = os.path.join(root, "runtime")
        self.flatpak = os.path.join(root, "flatpak")
        self.bin = os.path.join(root, "bin")
        # A Heroic and a Legendary that do nothing, found before any the computer has, which no scenario may reach.
        self.stand_ins = os.path.join(root, "stand-ins")
        self.env = {}
        for path in (self.data, self.home, self.flatpak, self.bin, self.stand_ins):
            os.makedirs(path)
        os.makedirs(self.runtime, mode=0o700)
        for name in ("heroic", "legendary"):
            program = os.path.join(self.stand_ins, name)
            with open(program, "w") as f:
                f.write("#!/bin/sh\nexit 1\n")
            os.chmod(program, 0o755)

    def write(self, relative, content):
        path = os.path.join(self.data, relative)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        mode = "wb" if isinstance(content, bytes) else "w"
        with open(path, mode) as f:
            f.write(content)

    def use_demo(self, achievements=True):
        shutil.copytree(DEMO, self.data, dirs_exist_ok=True)
        if not achievements:
            shutil.rmtree(os.path.join(self.data, "steam", "appcache", "stats"), ignore_errors=True)


class Scenario:
    """steps: a list of (script, check) runs of the app on the same dirs, in order; check gets the Result.

    known_bugs: (text, finding) pairs for a bug the scenario shows that isn't fixed yet, as QEXPECT_FAIL does for
    the C++ tests: a QML warning, a check's problem or a failed command's line containing the text is let through
    in this scenario only, and the scenario fails once no run shows it any more, so the mark comes out with the
    fix. A command that fails ends the script, so it goes last; otherwise a check reports the bug."""

    def __init__(self, name, steps, setup=None, known_bugs=(), quits=False):
        self.name = name
        self.steps = steps
        self.setup = setup
        self.known_bugs = known_bugs
        # The app quits before the script's end (Quit in the quit prompt): an unfinished script is what it should do.
        self.quits = quits


class Result:
    def __init__(self, code, output, frame_ms):
        self.code = code
        self.output = output
        self.frame_ms = frame_ms


def run_app(binary, dirs, script):
    script_path = os.path.join(dirs.root, "script.txt")
    with open(script_path, "w") as f:
        f.write(script)
    env = {
        # dirs.bin first: a scenario puts its fake programs (a `steam`) there.
        "PATH": os.pathsep.join((dirs.bin, dirs.stand_ins, os.environ.get("PATH", "/usr/bin"))),
        # Heroic's own Legendary is looked for in its install folders too, not only on the PATH.
        "LATTIS_LEGENDARY": os.path.join(dirs.stand_ins, "legendary"),
        "QT_QPA_PLATFORM": "offscreen",
        "QT_FORCE_STDERR_LOGGING": "1",
        "LATTIS_DATA": dirs.data,
        "LATTIS_UI_SCRIPT": script_path,
        "HOME": dirs.home,
        "XDG_CACHE_HOME": os.path.join(dirs.root, "cache"),
        "XDG_STATE_HOME": os.path.join(dirs.root, "state"),
        "XDG_CONFIG_HOME": os.path.join(dirs.root, "config"),
        "XDG_DATA_HOME": os.path.join(dirs.root, "share"),
        "XDG_RUNTIME_DIR": dirs.runtime,
        "FLATPAK_SYSTEM_DIR": dirs.flatpak,
        # No session bus: nothing here may reach the real keyring or other services.
        "DBUS_SESSION_BUS_ADDRESS": "unix:path=/nonexistent",
    }
    # A sanitizer build of the app reads these; the rest of the environment is deliberately not inherited.
    for name in ("ASAN_OPTIONS", "UBSAN_OPTIONS", "LSAN_OPTIONS"):
        if name in os.environ:
            env[name] = os.environ[name]
    env.update(dirs.env)
    try:
        proc = subprocess.run([binary], env=env, capture_output=True, text=True, timeout=90)
        code, output = proc.returncode, proc.stdout + proc.stderr
    except subprocess.TimeoutExpired as e:
        code = -1
        output = ((e.stdout or b"").decode(errors="replace") + (e.stderr or b"").decode(errors="replace")
                  + "\nlattis.uitest: FAIL the app didn't exit in 90 s\n")
    match = FRAME_PATTERN.search(output)
    return Result(code, output, int(match.group(1)) if match else None)


def problems(result, expect_clean_exit=True):
    found = []
    if expect_clean_exit and result.code != 0:
        found.append(f"exit code {result.code}")
    for line in result.output.splitlines():
        if line.startswith("lattis.uitest: FAIL"):
            found.append(line)
        elif WARNING_PATTERN.search(line) and not any(known in line for known in KNOWN_WARNINGS):
            found.append("warning: " + line.strip())
    if result.code == 0 and "lattis.uitest: done" not in result.output:
        found.append("the script didn't finish")
    if result.frame_ms is None:
        found.append("no first frame logged")
    elif result.frame_ms > FIRST_FRAME_LIMIT_MS:
        found.append(f"first frame took {result.frame_ms} ms")
    return found


def run_scenarios(scenarios):
    binary = os.path.abspath(sys.argv[1]) if len(sys.argv) > 1 else os.path.join(ROOT, "build", "lattis")
    only = sys.argv[2] if len(sys.argv) > 2 else None
    failed = 0
    for scenario in scenarios:
        if only and only not in scenario.name:
            continue
        with tempfile.TemporaryDirectory(prefix="lattis-ui-") as root:
            dirs = Dirs(root)
            if scenario.setup:
                scenario.setup(dirs)
            found = []
            shown = set()
            for number, (script, check) in enumerate(scenario.steps, 1):
                result = run_app(binary, dirs, script)
                step_problems = problems(result)
                if scenario.quits:
                    step_problems = [p for p in step_problems if p != "the script didn't finish"]
                if check:
                    step_problems += check(result, dirs) or []
                known = [(p, text) for p in step_problems for text, _ in scenario.known_bugs if text in p]
                shown.update(text for _, text in known)
                step_problems = [p for p in step_problems if p not in {p for p, _ in known}]
                # A known bug that failed the script's last expect exits with 1; nothing else went wrong.
                if any(p.startswith("lattis.uitest: FAIL") for p, _ in known) and step_problems == [f"exit code {result.code}"]:
                    step_problems = []
                found += [f"run {number}: {p}" for p in step_problems]
                if step_problems:
                    tail = [line for line in result.output.splitlines()
                            if line.startswith("lattis.uitest:") and not any(line in p for p in step_problems)]
                    found += ["    " + line for line in tail[-6:]]
                    break
            if not found:
                found += [f"known bug {finding} no longer shows ('{text}'): remove its mark"
                          for text, finding in scenario.known_bugs if text not in shown]
        marks = "".join(f" (known bug: {finding})" for _, finding in scenario.known_bugs)
        print(("FAIL " if found else "ok   ") + scenario.name + ("" if found else marks))
        for line in found:
            print("     " + line)
        failed += bool(found)
    print(f"{failed} failed")
    return 1 if failed else 0
