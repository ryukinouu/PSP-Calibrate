#!/usr/bin/env python3
"""Plays the calibration app's tour in PPSSPP and checks it.

Installs the built EBOOT.PBP (out/psp/EBOOT.PBP) into a folder of its own on PPSSPP's memory
stick (PSP/GAME/CalibrateTest), with a script that drives the app (psp/app/tests/tour.txt),
starts PPSSPP, waits for the script to finish, and turns the pictures it took into PNG files
(out/ppsspp-shots). Then a second, short run with the plugin switched off and a damaged
settings file. A test run keeps its settings and plugin files in the test folder, so nothing
else on PPSSPP's memory stick is read or changed; the folder is removed afterwards.

    python tools/run_in_ppsspp.py --ppsspp C:/path/to/ppsspp_win
    python tools/run_in_ppsspp.py --ppsspp ... --keep        # leave the test folder there

Checks: every screen the script photographed is the one in psp/app/tests/states.expected, and
the settings file the app saved is psp/app/tests/settings.expected (and the one it replaced,
settings.bak, is settings-first.expected). What came out is kept beside the pictures
(states.txt, settings.txt, settings.bak), to compare with those files or replace them after a
change that was meant.
"""
from __future__ import annotations

import argparse
import os
import shutil
import stat
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TESTS = ROOT / "psp" / "app" / "tests"
EBOOT = ROOT / "out" / "psp" / "EBOOT.PBP"
PLUGIN = ROOT / "out" / "psp" / "calibrate.prx"
EXECUTABLES = ("PPSSPPWindows64.exe", "PPSSPPWindows.exe", "PPSSPPSDL", "ppsspp")
TEST_FOLDER = "CalibrateTest"

RUNS = [
    # script, what to put in place first
    ("tour.txt", "fresh"),
    ("tour-plugin-off.txt", "plugin-off"),
]


def find_executable(ppsspp: Path) -> Path:
    for name in EXECUTABLES:
        if (ppsspp / name).is_file():
            return ppsspp / name
    raise SystemExit(f"No PPSSPP executable found in {ppsspp}")


def _writable_again(function, path, _error) -> None:
    # Folders the emulator made in a OneDrive folder can be read-only, which Windows will not
    # delete: clear that and try once more.
    try:
        os.chmod(path, stat.S_IWRITE)
        function(path)
    except OSError:
        pass


def remove_test_folder(app_dir: Path) -> None:
    """Deletes the test folder (and never any other)."""
    if app_dir.name != TEST_FOLDER or app_dir.parent.name != "GAME":
        return
    for _ in range(40):                     # PPSSPP may hold a file for a moment after it closes
        shutil.rmtree(app_dir, onexc=_writable_again)  # type: ignore[call-arg]
        if not app_dir.exists():
            return
        time.sleep(0.25)


def prepare(app_dir: Path, script: str, setup: str) -> None:
    remove_test_folder(app_dir)
    if app_dir.exists():
        raise SystemExit(f"Could not remove {app_dir} from an earlier run: is PPSSPP still open?")
    app_dir.mkdir(parents=True)
    shutil.copy2(EBOOT, app_dir / "EBOOT.PBP")
    shutil.copy2(TESTS / script, app_dir / "autotest.txt")
    if setup == "plugin-off":
        folder = app_dir / "SEPLUGINS" / "calibrate"
        folder.mkdir(parents=True)
        shutil.copy2(PLUGIN, folder / "calibrate.prx")
        (app_dir / "SEPLUGINS" / "PLUGINS.TXT").write_bytes(
            b"vsh, ms0:/SEPLUGINS/other.prx, on\r\ngame, ms0:/SEPLUGINS/calibrate/calibrate.prx, off\r\n")
        (folder / "settings.txt").write_bytes(b"format = 1\ncenter_x = 300\n")


def play(exe: Path, ppsspp: Path, app_dir: Path, timeout: float) -> bool:
    done = app_dir / "shots" / "done.txt"
    process = subprocess.Popen([str(exe), str(app_dir / "EBOOT.PBP")], cwd=str(ppsspp))
    deadline = time.monotonic() + timeout
    finished = False
    try:
        while True:
            if done.exists():
                finished = True
                break
            if process.poll() is not None:
                print(f"PPSSPP closed early, with code {process.returncode}")
                break
            if time.monotonic() > deadline:
                print(f"no {done.name} after {timeout:.0f} s")
                break
            time.sleep(0.5)
    finally:
        time.sleep(0.5)                     # the last file written
        if process.poll() is None:
            process.terminate()
            try:
                process.wait(10)
            except subprocess.TimeoutExpired:
                process.kill()
    return finished


def convert_shots(shots: Path, out: Path) -> list[Path]:
    from PIL import Image

    out.mkdir(parents=True, exist_ok=True)
    written = []
    for bmp in sorted(shots.glob("*.bmp")):
        target = out / (bmp.stem + ".png")
        Image.open(bmp).convert("RGB").save(target, optimize=True)
        written.append(target)
    return written


def lines_of(path: Path) -> list[str]:
    return path.read_text(encoding="utf-8").splitlines() if path.exists() else []


def compare(title: str, got: list[str], want: list[str]) -> bool:
    if got == want:
        return True
    print(f"--- {title}:")
    for number in range(max(len(got), len(want))):
        a = got[number] if number < len(got) else "(missing)"
        b = want[number] if number < len(want) else "(nothing)"
        if a != b:
            print(f"    got:      {a}")
            print(f"    expected: {b}")
    return False


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--ppsspp", type=Path, required=True, help="the folder of PPSSPP and its memstick/")
    ap.add_argument("--out", type=Path, default=ROOT / "out" / "ppsspp-shots")
    ap.add_argument("--timeout", type=float, default=120.0, help="seconds to wait for each run")
    ap.add_argument("--keep", action="store_true", help="leave the test folder on PPSSPP's memory stick")
    args = ap.parse_args()

    if not EBOOT.is_file() or not PLUGIN.is_file():
        raise SystemExit("Build the PSP parts first (see README): out/psp/EBOOT.PBP and calibrate.prx.")
    exe = find_executable(args.ppsspp)
    app_dir = args.ppsspp / "memstick" / "PSP" / "GAME" / TEST_FOLDER
    if args.out.is_dir():
        for old in [*args.out.glob("*.png"), *args.out.glob("*.txt"), *args.out.glob("*.bak")]:
            old.unlink()

    ok = True
    states: list[str] = []
    for script, setup in RUNS:
        prepare(app_dir, script, setup)
        print(f"playing {script} in PPSSPP")
        ok = play(exe, args.ppsspp, app_dir, args.timeout) and ok
        shots = app_dir / "shots"
        states += lines_of(shots / "states.txt")
        written = convert_shots(shots, args.out)
        print(f"    {len(written)} pictures")
        if setup == "fresh":
            settings = app_dir / "SEPLUGINS" / "calibrate"
            if not compare("the saved settings differ from settings.expected",
                           lines_of(settings / "settings.txt"), lines_of(TESTS / "settings.expected")):
                ok = False
            if not compare("settings.bak differs from settings-first.expected",
                           lines_of(settings / "settings.bak"), lines_of(TESTS / "settings-first.expected")):
                ok = False
            if (settings / "settings.new").exists():
                print("--- settings.new was left behind")
                ok = False
            for name in ("settings.txt", "settings.bak"):
                if (settings / name).is_file():
                    shutil.copyfile(settings / name, args.out / name)
        elif lines_of(app_dir / "SEPLUGINS" / "calibrate" / "settings.txt") != ["format = 1", "center_x = 300"]:
            print("--- the damaged settings file was changed, though nothing was saved")
            ok = False
        if not args.keep:
            remove_test_folder(app_dir)

    (args.out / "states.txt").write_text("".join(line + "\n" for line in states), encoding="utf-8")
    if compare("the screens differ from states.expected", states, lines_of(TESTS / "states.expected")):
        print(f"--- all {len(states)} screens as expected")
    else:
        ok = False
    print(f"pictures in {args.out}")
    print("passed" if ok else "FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
