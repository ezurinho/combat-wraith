#!/usr/bin/env python3
"""Run the compiler flag check through cmake, not through a text match.

cl.exe stops on -Wextra and g++ stops on /W4. The flag lists live in
cmake/CompilerFlags.cmake, and cmake/CheckCompilerFlags.cmake asks the same
function the build uses for each compiler id. This script runs that file with
`cmake -P`, so a wrong list fails on Linux with no compiler and no Windows.

    python3 tools/test_compiler_flags.py
    CMAKE=/path/to/cmake python3 tools/test_compiler_flags.py

The script fails when cmake is missing: a check that did not run is not a pass.
"""

from __future__ import annotations

import glob
import os
import pathlib
import shutil
import subprocess

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
SCRIPT = ROOT / "cmake" / "CheckCompilerFlags.cmake"
ENTRY = ROOT / "CMakeLists.txt"


def find_cmake() -> str | None:
    given = os.environ.get("CMAKE")
    if given and pathlib.Path(given).is_file():
        return given
    found = shutil.which("cmake")
    if found:
        return found
    # A user-space install: ~/.local/cmake-*/bin/cmake, newest name last.
    picks = sorted(glob.glob(str(pathlib.Path.home() / ".local" / "cmake-*" / "bin" / "cmake")))
    if picks:
        return picks[-1]
    return None


def main() -> int:
    problems: list[str] = []

    text = ENTRY.read_text(encoding="utf-8")
    if "cmake/CompilerFlags.cmake" not in text:
        problems.append("CMakeLists.txt does not include the flags file")
    if "wraith_apply_warnings(combat-wraith)" not in text:
        problems.append("CMakeLists.txt does not apply the flags to the app")
    if "CheckCompilerFlags.cmake" not in text:
        problems.append("CMakeLists.txt does not run the cmake -P check")

    cmake = find_cmake()
    if cmake is None:
        problems.append("cmake not found; set CMAKE=/path/to/cmake so the check can run")
        for problem in problems:
            print("FAIL " + problem)
        return 1

    print("cmake: " + cmake)
    run = subprocess.run(
        [cmake, "-P", str(SCRIPT)],
        cwd=ROOT,
        capture_output=True,
        text=True,
        creationflags=NO_WINDOW,
    )
    for line in run.stdout.splitlines():
        words = line.strip()
        if words.startswith(("-- ", "CMake Error", "  ")) or "FAIL" in words:
            print(words)
        elif "MSVC:" in words or "GNU:" in words or "Clang:" in words:
            print(words)
    if run.returncode != 0:
        problems.append("cmake -P CheckCompilerFlags.cmake exited %d" % run.returncode)

    combined = run.stdout + run.stderr
    for name in ("MSVC:", "GNU:", "Clang:"):
        if name not in combined:
            problems.append("the check printed no line for " + name.rstrip(":"))

    if problems:
        for problem in problems:
            print("FAIL " + problem)
        return 1
    print("compiler flags: the cmake script keeps each list in its own compiler")
    return 0


if __name__ == "__main__":
    sys.exit(main())
