"""Compare README flags, commands and version with the real executable.

CI passes the built binary with --exe. The check runs that program with --help
and --version, so it tests the shipped parser and help text rather than a
second list kept in Python.
"""

from __future__ import annotations

import argparse
import re
import subprocess

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
VERSION_FILE = ROOT / ".github" / "version"
FLAG = re.compile(r"(?<![\w-])--[a-z][a-z0-9-]*")
COMMAND = re.compile(r"(?m)^\s*([a-z][a-z0-9-]*\.bat)\s*$")
REQUIRED_FILES = ("build.bat", "run.bat", "prepare.bat", "offsets.json", "CMakeLists.txt")


def run(exe: Path, *args: str) -> str:
    result = subprocess.run(
        [str(exe), *args], cwd=ROOT, capture_output=True, text=True, timeout=30,
        creationflags=NO_WINDOW,
    )
    if result.returncode != 0:
        raise RuntimeError(
            f"{exe.name} {' '.join(args)} exited {result.returncode}: "
            f"{(result.stderr or result.stdout).strip()}"
        )
    return result.stdout + result.stderr


def readme_text() -> str:
    return README.read_text(encoding="utf-8")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True, type=Path)
    args = parser.parse_args()
    exe = args.exe if args.exe.is_absolute() else ROOT / args.exe

    errors: list[str] = []
    try:
        help_text = run(exe, "--help")
        version_text = run(exe, "--version")
    except Exception as error:  # noqa: BLE001 - report the executable failure
        print(f"readme-truth: {error}")
        return 1

    accepted = set(FLAG.findall(help_text))
    text = readme_text()
    named: set[str] = set()
    for line in text.splitlines():
        if line.strip().startswith("cmake"):
            continue
        named |= set(FLAG.findall(line))
    if not accepted:
        errors.append("the executable lists no flags; refusing to pass")
    if not named:
        errors.append("README names no flags; the check would pass vacuously")
    extra = sorted(named - accepted)
    missing = sorted(accepted - named)
    if extra:
        errors.append("README names flags the executable rejects: " + ", ".join(extra))
    if missing:
        errors.append("README misses flags the executable accepts: " + ", ".join(missing))

    version = VERSION_FILE.read_text(encoding="utf-8").strip()
    if version not in version_text:
        errors.append(f"--version prints {version_text.strip()!r}, not {version!r}")
    for label, pattern in (
        ("release link", rf"Release \[{re.escape(version)}\]"),
        ("zip asset", rf"CombatWraith-{re.escape(version)}-windows-x64\.zip"),
    ):
        if not re.search(pattern, text):
            errors.append(f"README does not name version {version} in the {label}")

    for name in REQUIRED_FILES:
        if not (ROOT / name).is_file():
            errors.append(f"README promises a missing file: {name}")
    for name in sorted(set(COMMAND.findall(text))):
        if not (ROOT / name).is_file():
            errors.append(f"README runs a missing command: {name}")

    if errors:
        for error in errors:
            print(f"readme-truth: {error}")
        return 1
    print(
        f"readme-truth: {len(named)} README flags match {exe.name}; "
        f"version {version} is current"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
