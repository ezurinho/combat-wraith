#!/usr/bin/env python3
"""End-to-end check for `--settings-check` on the built overlay executable.

A clean file must print the saved keys and exit 0 instead of falling through
into the overlay start path. A clamped file must name the field, a key shared
by two actions must exit 6, and a key this build does not read must exit 7.
No game, window or offsets file is needed: the check passes `--settings-file`.
"""
from __future__ import annotations

import argparse
import json
import subprocess

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
import tempfile
from pathlib import Path


def run(exe: Path, settings: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(exe), "--settings-check", "--settings-file", str(settings)],
        capture_output=True, text=True, timeout=60,
        creationflags=NO_WINDOW,
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True, type=Path)
    args = parser.parse_args()
    exe = args.exe.resolve()
    if not exe.exists():
        raise SystemExit(f"missing executable: {exe}")

    with tempfile.TemporaryDirectory(prefix="combat-settings-") as temp:
        folder = Path(temp)

        clean = folder / "clean.json"
        clean.write_text(json.dumps({"settings": {
            "menu_key": 45, "aim_key": 2, "trigger_key": 6, "overlay_key": 119,
        }}), encoding="utf-8")
        done = run(exe, clean)
        out = done.stdout + done.stderr
        assert done.returncode == 0, f"clean file should exit 0, got {done.returncode}: {out}"
        assert "every value is inside the range the menu offers" in out, out
        assert "overlay 0x77" in out, f"the key line did not name the overlay toggle: {out}"
        assert "panic 0x23" in out, f"the key line did not name the panic key: {out}"
        assert "preset:" in out, out
        assert "[update]" not in out, f"the check fell through into the overlay path: {out}"

        clamped = folder / "clamped.json"
        clamped.write_text(json.dumps({"settings": {"overlay_key": 0}}), encoding="utf-8")
        done = run(exe, clamped)
        out = done.stdout + done.stderr
        assert done.returncode == 0, f"clamped file should exit 0, got {done.returncode}: {out}"
        assert "overlay_key: 0 -> 1" in out, f"the clamped overlay key was not named: {out}"
        assert "overlay 0x01" in out, out

        conflict = folder / "conflict.json"
        conflict.write_text(json.dumps({"settings": {"overlay_key": 45}}), encoding="utf-8")
        done = run(exe, conflict)
        out = done.stdout + done.stderr
        assert done.returncode == 6, f"a shared key should exit 6, got {done.returncode}: {out}"
        assert "menu_key and overlay_key share 0x2D" in out, out

        panic_conflict = folder / "panic-conflict.json"
        panic_conflict.write_text(json.dumps({"settings": {"panic_key": 45}}), encoding="utf-8")
        done = run(exe, panic_conflict)
        out = done.stdout + done.stderr
        assert done.returncode == 6, f"a shared panic key should exit 6, got {done.returncode}: {out}"
        assert "menu_key and panic_key share 0x2D" in out, out

        unknown = folder / "unknown.json"
        unknown.write_text(json.dumps({"settings": {"overlay_ky": 119}}), encoding="utf-8")
        done = run(exe, unknown)
        out = done.stdout + done.stderr
        assert done.returncode == 7, f"an unknown key should exit 7, got {done.returncode}: {out}"
        assert "overlay_ky: unknown key" in out, out

    print("settings-check: clean, clamped, conflict and unknown-key files hold")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
