#!/usr/bin/env python3
"""End-to-end check for the portable combat-wraith-cli.

The CLI is the no-window path: it must print the version, summarize a saved
trace, write the replay HTML without a game or GPU, and reject a broken trace
with exit code 5 instead of writing half a page.
"""
from __future__ import annotations

import argparse
import subprocess

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = (ROOT / ".github" / "version").read_text(encoding="utf-8").strip()


def run(exe: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(exe), *args], cwd=ROOT, capture_output=True, text=True, timeout=30,
        creationflags=NO_WINDOW,
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True, type=Path)
    parser.add_argument("--trace", required=True, type=Path)
    args = parser.parse_args()
    exe = args.exe.resolve()
    trace = args.trace.resolve()
    # The no-mode check runs the exe with no args. The overlay exe would open
    # its window there, so this tool only accepts the no-window CLI exe.
    if exe.name.lower() == "combat-wraith.exe":
        parser.error("check_cli needs combat-wraith-cli, not the overlay exe")

    version = run(exe, "--version")
    assert version.returncode == 0, version.stdout + version.stderr
    assert VERSION in version.stdout, f"--version did not print {VERSION}: {version.stdout!r}"

    help_run = run(exe, "--help")
    assert help_run.returncode == 0
    for flag in ("--replay", "--replay-summary", "--out", "--version", "--help"):
        assert flag in help_run.stdout, f"--help missed {flag}"

    summary = run(exe, "--replay-summary", str(trace))
    assert summary.returncode == 0, summary.stdout + summary.stderr
    assert summary.stdout.strip() == "4 frames, 3.0 s, 3 players, 2 teams", summary.stdout

    with tempfile.TemporaryDirectory(prefix="combat-cli-") as temp:
        out = Path(temp) / "replay.html"
        page = run(exe, "--replay", str(trace), "--out", str(out))
        assert page.returncode == 0, page.stdout + page.stderr
        html = out.read_text(encoding="utf-8")
        assert len(html) > 4000, "the replay page is too small to be real"
        for needle in ('data-replay="4"', 'data-rgb="1"', "<title>Combat Wraith fight replay</title>",
                       "Fight replay", 'id="timeline"', "made by ezur"):
            assert needle in html, f"replay page missed {needle!r}"
        assert "gradient" not in html and "box-shadow" not in html

        broken = Path(temp) / "broken.json"
        broken.write_text("{not json", encoding="utf-8")
        bad = run(exe, "--replay", str(broken), "--out", str(out))
        assert bad.returncode == 5, f"broken trace should exit 5, got {bad.returncode}"
        assert "not valid JSON" in (bad.stdout + bad.stderr)

        missing = run(exe, "--replay-summary", str(Path(temp) / "missing.json"))
        assert missing.returncode == 5, "missing trace should exit 5"

    no_mode = run(exe)
    assert no_mode.returncode == 2, "no mode should exit 2"
    print("cli-replay: version, help, summary, replay and error paths hold")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
