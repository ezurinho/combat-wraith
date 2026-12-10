#!/usr/bin/env python3
"""Check that each compiler gets only the flags it understands.

cl.exe stops on -Wextra and g++ stops on /W4. The lists live in
cmake/CompilerFlags.cmake, so this test reads that file on Linux and fails
before a Windows build does.

    python3 tools/test_compiler_flags.py
"""

from __future__ import annotations

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
CMAKE = ROOT / "cmake" / "CompilerFlags.cmake"


def flags(source: str, name: str) -> list[str]:
    match = re.search(r"set\(" + name + r"([^)]*)\)", source)
    if match is None:
        raise SystemExit("missing " + name)
    return match.group(1).split()


def main() -> int:
    source = CMAKE.read_text(encoding="utf-8")
    msvc = flags(source, "WRAITH_FLAGS_MSVC")
    gnu = flags(source, "WRAITH_FLAGS_GNU")
    clang = flags(source, "WRAITH_FLAGS_CLANG")
    problems: list[str] = []

    for flag in msvc:
        if not flag.startswith("/"):
            problems.append("MSVC list holds a gcc flag: " + flag)
        if flag in ("-Wall", "-Wextra", "-Werror"):
            problems.append("MSVC list holds " + flag)
    for name, group in (("GNU", gnu), ("Clang", clang)):
        for flag in group:
            if not flag.startswith("-"):
                problems.append(name + " list holds an MSVC flag: " + flag)
            if flag in ("/W4", "/permissive-", "/EHsc", "/utf-8"):
                problems.append(name + " list holds " + flag)

    if not msvc or not gnu or not clang:
        problems.append("one flag list is empty")
    if "-Wall" not in gnu or "-Wextra" not in gnu:
        problems.append("the GNU list lost -Wall or -Wextra")
    if "/W4" not in msvc:
        problems.append("the MSVC list lost /W4")

    entry = ROOT / "CMakeLists.txt"
    text = entry.read_text(encoding="utf-8")
    if "include(cmake/CompilerFlags.cmake)" not in text:
        problems.append("CMakeLists.txt does not include the flags file")
    if "wraith_apply_warnings(combat-wraith)" not in text:
        problems.append("CMakeLists.txt does not apply the flags to the app")

    if problems:
        for problem in problems:
            print("FAIL " + problem)
        return 1
    print("compiler flags: %d msvc, %d gnu, %d clang, each in its own list" % (len(msvc), len(gnu), len(clang)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
