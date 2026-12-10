#!/usr/bin/env python3
"""Fail when a workflow and the flag lists disagree.

The warning flags have one owner: cmake/CompilerFlags.cmake. The build asks
wraith_flags_for() for the list, and cmake/CheckCompilerFlags.cmake asks the
same function on Linux. Nothing compared the workflows with those lists, so a
step could pass -Wall to cl.exe and only the Windows job would fail.

This script reads the flag lists from the cmake script (it writes them to a
file when WRAITH_FLAGS_OUT is set) and reads every workflow that runs cmake.

    python3 tools/check_workflow_flags.py
    CMAKE=/path/to/cmake python3 tools/check_workflow_flags.py
    python3 tools/check_workflow_flags.py --self-test

A Windows step may pass flags only from the MSVC list. A Linux step may pass
flags only from the GNU list. A workflow that passes no flags is fine: that is
the normal case, and the build still gets its list from CompilerFlags.cmake.
"""

from __future__ import annotations

import os
import pathlib
import re
import runpy
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
FLAGS_SCRIPT = ROOT / "cmake" / "CheckCompilerFlags.cmake"
WORKFLOWS = ROOT / ".github" / "workflows"

# Flags a cmake command line reads as its own options. They are not compiler
# flags and must not count as a second owner of the warning list.
CMAKE_OPTIONS = {
    "-S", "-B", "-A", "-D", "-G", "-C", "-T", "-E", "-P", "-H", "-N", "-L",
    "-j", "-v", "-U", "--build", "--config", "--target", "--test-dir",
    "--output-on-failure", "--parallel", "--install", "--prefix", "--fresh",
    "--log-level", "--workflow",
}

FLAG = re.compile(r"(?<![\w./-])(/[A-Z][\w-]*|-[A-Za-z][\w+.-]*)")


def flag_lines(text: str) -> list[str]:
    """Lines that can carry a compiler flag.

    A workflow is full of short options that are not compiler flags, such as
    PowerShell's -Wait. Only a line that calls cmake or sets a flag variable can
    own one, so the scan reads those lines and nothing else.
    """
    picked: list[str] = []
    for line in text.splitlines():
        lowered = line.lower()
        if "cmake" in lowered or "cxxflags" in lowered or "cflags" in lowered:
            picked.append(line)
    return picked


def flags_from_text(text: str) -> list[str]:
    """Every token that reads as a compiler flag, in the order it appears."""
    found: list[str] = []
    for match in FLAG.finditer("\n".join(flag_lines(text))):
        token = match.group(1)
        if token in CMAKE_OPTIONS:
            continue
        if token.startswith("-") and not re.match(
            r"^-(W|f|m|O[0-3s]|std=|pthread|g|pedantic|D_GLIBCXX)", token
        ):
            continue
        if token.startswith("/") and token not in {"/utf-8"} and not re.match(
            r"^/(W|EH|permissive|sdl|analyze|GL|MP|Zc|nologo|O[12bdy])", token
        ):
            continue
        found.append(token)
    return found


def runner_ids(text: str) -> set[str]:
    """Compiler ids the file builds with, from its runner labels."""
    ids: set[str] = set()
    if re.search(r"runs-on:\s*[^\n]*windows", text, re.IGNORECASE):
        ids.add("MSVC")
    if re.search(r"runs-on:\s*[^\n]*(ubuntu|linux)", text, re.IGNORECASE):
        ids.add("GNU")
    return ids


def jobs_from_text(text: str) -> list[tuple[str, str]]:
    """Split a workflow into (job name, job text).

    The runner lives inside the job, so the split keeps a Windows job from
    borrowing the Linux list when one file holds both kinds. A file whose jobs
    cannot be split is read whole, which is the old behaviour.
    """
    lines = text.splitlines()
    try:
        start = next(i for i, line in enumerate(lines) if line.rstrip() == "jobs:")
    except StopIteration:
        return []
    jobs: list[tuple[str, str]] = []
    current_name: str | None = None
    current: list[str] = []
    for line in lines[start + 1:]:
        if line and not line.startswith(" "):
            break
        match = re.match(r"^  ([A-Za-z0-9_-]+):", line)
        if match:
            if current_name is not None:
                jobs.append((current_name, "\n".join(current)))
            current_name, current = match.group(1), [line]
        elif current_name is not None:
            current.append(line)
    if current_name is not None:
        jobs.append((current_name, "\n".join(current)))
    return jobs


def compare(name: str, text: str, lists: dict[str, list[str]]) -> list[str]:
    """Problems for one workflow text, given the flag lists per compiler id."""
    problems: list[str] = []
    jobs = jobs_from_text(text) or [("workflow", text)]
    for job_name, body in jobs:
        ids = runner_ids(body) or runner_ids(text)
        if not ids:
            continue
        passed = flags_from_text(body)
        for flag in passed:
            owners = [cid for cid in ids if flag in lists.get(cid, [])]
            if not owners:
                expected = ", ".join(
                    f"{cid}: {' '.join(lists.get(cid, []))}" for cid in sorted(ids)
                )
                where = name if job_name == "workflow" else f"{name} job {job_name}"
                problems.append(f"{where} passes {flag}, which is not in {expected}")
    return problems


def read_lists(cmake: str) -> dict[str, list[str]]:
    """Ask the cmake script for the three lists it exports."""
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(tmp) / "flags.txt"
        run = subprocess.run(
            [cmake, f"-DWRAITH_FLAGS_OUT={out}", "-P", str(FLAGS_SCRIPT)],
            cwd=ROOT,
            capture_output=True,
            text=True,
        )
        if run.returncode != 0 or not out.is_file():
            raise RuntimeError(
                "the cmake flag check did not print its lists: "
                + (run.stderr.strip() or run.stdout.strip() or "no output")
            )
        lists: dict[str, list[str]] = {}
        for line in out.read_text(encoding="utf-8").splitlines():
            if "=" not in line:
                continue
            name, raw = line.split("=", 1)
            lists[name.strip()] = [item for item in raw.split(";") if item]
        return lists


def self_test() -> int:
    """Fixed texts prove the comparison in both directions."""
    lists = {
        "MSVC": ["/W4", "/permissive-", "/utf-8", "/EHsc"],
        "GNU": ["-Wall", "-Wextra"],
    }
    def job(runner: str, flag: str) -> str:
        return (
            "jobs:\n  build:\n    runs-on: " + runner + "\n"
            "    steps:\n      - run: cmake -S . -B build" + flag + "\n"
        )

    windows = job("windows-latest", "")
    windows_bad = job("windows-latest", " -DCMAKE_CXX_FLAGS=-Wall")
    windows_ok = job("windows-latest", " -DCMAKE_CXX_FLAGS=/W4")
    linux_bad = job("ubuntu-latest", " -DCMAKE_CXX_FLAGS=/W4")
    cases = [
        ("a workflow with no flags is fine", compare("a.yml", windows, lists), []),
        ("-Wall on Windows is caught", compare("b.yml", windows_bad, lists), [
            "b.yml job build passes -Wall, which is not in MSVC: /W4 /permissive- /utf-8 /EHsc",
        ]),
        ("/W4 on Windows is fine", compare("c.yml", windows_ok, lists), []),
        ("/W4 on Linux is caught", compare("d.yml", linux_bad, lists), [
            "d.yml job build passes /W4, which is not in GNU: -Wall -Wextra",
        ]),
    ]
    problems = 0
    for label, got, want in cases:
        if got != want:
            print(f"FAIL self-test: {label}: got {got}, want {want}")
            problems += 1
    if problems:
        return 1
    print(f"self-test: {len(cases)} cases pass")
    return 0


def main(argv: list[str]) -> int:
    if "--self-test" in argv:
        return self_test()

    if not WORKFLOWS.is_dir():
        print(f"FAIL no workflow folder at {WORKFLOWS}")
        return 1

    find_cmake = runpy.run_path(str(ROOT / "tools" / "test_compiler_flags.py"))[
        "find_cmake"
    ]
    cmake = os.environ.get("CMAKE") or find_cmake()
    if not cmake:
        print("FAIL cmake not found; set CMAKE=/path/to/cmake so the check can run")
        return 1

    try:
        lists = read_lists(cmake)
    except RuntimeError as exc:
        print(f"FAIL {exc}")
        return 1
    for compiler_id in ("MSVC", "GNU"):
        if not lists.get(compiler_id):
            print(f"FAIL the cmake script printed no list for {compiler_id}")
            return 1
    print("lists: " + " · ".join(f"{k} {' '.join(v)}" for k, v in lists.items()))

    problems: list[str] = []
    checked = 0
    for path in sorted(WORKFLOWS.glob("*.yml")):
        text = path.read_text(encoding="utf-8")
        if "cmake" not in text:
            continue
        checked += 1
        problems.extend(compare(path.name, text, lists))

    for problem in problems:
        print("FAIL " + problem)
    if problems:
        return 1
    print(
        f"workflows: {checked} files run cmake and none passes a flag outside "
        "the list its runner reads"
    )
    if not any(flags_from_text(p.read_text(encoding="utf-8")) for p in WORKFLOWS.glob("*.yml")):
        print("workflows: no step passes compiler flags; CompilerFlags.cmake has one owner")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
