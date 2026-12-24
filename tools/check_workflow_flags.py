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

Two rules keep the workflows honest:

* A job may pass a flag only when every runner in its matrix accepts it. A job
  that builds on Windows and Linux with one flag line fails either way, and the
  message names the compiler that refuses the flag.
* A job that runs cmake must declare ``WRAITH_FLAGS: MSVC`` or ``GNU``. The
  declaration ties the job to a list, so a new workflow cannot rely on a silent
  default. It also fails when the value and the runner disagree.

The declaration does not add a flag to the build: the list still comes from
``CompilerFlags.cmake``. It only says which list this job is checked against.
"""

from __future__ import annotations

import os
import pathlib
import re
import runpy
import subprocess

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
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


def label_id(label: str) -> str | None:
    """Compiler id for one runner label."""
    lowered = label.lower()
    if "windows" in lowered:
        return "MSVC"
    if "ubuntu" in lowered or "linux" in lowered:
        return "GNU"
    return None


def matrix_labels(body: str) -> list[str]:
    """Every runner label a job's matrix expands to.

    Three shapes are read: the inline list (``os: [a, b]``), the block list
    (``os:`` then ``- a`` lines) and ``include:`` entries that carry ``os:``.
    A matrix without an ``os`` key falls back to the top-level label.
    """
    labels: list[str] = []
    inline = re.search(r"^\s*os:\s*\[([^\]]+)\]", body, re.MULTILINE)
    if inline:
        labels.extend(part.strip().strip("\"'") for part in inline.group(1).split(","))
    block = re.search(r"^\s*os:\s*\n((?:\s*-\s*\S+.*\n)+)", body, re.MULTILINE)
    if block:
        labels.extend(
            line.split("-", 1)[1].strip().strip("\"'")
            for line in block.group(1).splitlines()
            if "-" in line
        )
    for entry in re.finditer(r"^\s*-\s*os:\s*(\S+)\s*$", body, re.MULTILINE):
        labels.append(entry.group(1).strip("\"'"))
    return [label for label in labels if label]


def job_ids(body: str, whole: str) -> set[str]:
    """Compiler ids the job runs on, from its matrix or its runner label."""
    ids: set[str] = set()
    for label in matrix_labels(body):
        found = label_id(label)
        if found:
            ids.add(found)
    if ids:
        return ids
    for text in (body, whole):
        for line in re.findall(r"^\s*runs-on:\s*(.+)$", text, re.MULTILINE):
            for label in re.split(r"[,\[\]\s]+", line):
                found = label_id(label)
                if found:
                    ids.add(found)
        if ids:
            break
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


def job_label(name: str, job_name: str) -> str:
    return name if job_name == "workflow" else f"{name} job {job_name}"


def compare(name: str, text: str, lists: dict[str, list[str]]) -> list[str]:
    """Problems for one workflow text: flags, matrix and declaration."""
    problems: list[str] = []
    jobs = jobs_from_text(text) or [("workflow", text)]
    for job_name, body in jobs:
        ids = job_ids(body, text)
        if not ids:
            continue
        where = job_label(name, job_name)
        passed = flags_from_text(body)
        for flag in passed:
            # Every runner the job expands to must accept the flag: one flag
            # line feeds the whole matrix, so a flag only one compiler knows
            # breaks the other runs.
            refusing = sorted(cid for cid in ids if flag not in lists.get(cid, []))
            if refusing:
                expected = ", ".join(
                    f"{cid}: {' '.join(lists.get(cid, []))}" for cid in sorted(ids)
                )
                problems.append(
                    f"{where} passes {flag}, which not every runner accepts; "
                    f"{', '.join(refusing)} refuses it ({expected})"
                )
        if "cmake" not in body.lower():
            continue
        declared = re.search(r"^\s*WRAITH_FLAGS:\s*([A-Za-z]+)\s*$", body, re.MULTILINE)
        if declared is None:
            problems.append(
                f"{where} runs cmake with no WRAITH_FLAGS line; add "
                "WRAITH_FLAGS: MSVC or GNU so a default cannot hide"
            )
            continue
        value = declared.group(1).upper()
        if value not in {"MSVC", "GNU"}:
            problems.append(f"{where} declares WRAITH_FLAGS: {value}; use MSVC or GNU")
        elif value not in ids:
            problems.append(
                f"{where} declares WRAITH_FLAGS: {value} but runs on "
                f"{', '.join(sorted(ids))}"
            )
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
            creationflags=NO_WINDOW,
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
    """Fixed texts prove both rules in both directions."""
    lists = {
        "MSVC": ["/W4", "/permissive-", "/utf-8", "/EHsc"],
        "GNU": ["-Wall", "-Wextra"],
    }

    def job(runner: str, flag: str = "", declared: str | None = "MSVC") -> str:
        env = f"\n    env:\n      WRAITH_FLAGS: {declared}" if declared else ""
        return (
            "jobs:\n  build:\n    runs-on: " + runner + env +
            "\n    steps:\n      - run: cmake -S . -B build" + flag + "\n"
        )

    def matrix(flag: str, declared: str | None = "MSVC") -> str:
        env = f"\n    env:\n      WRAITH_FLAGS: {declared}" if declared else ""
        return (
            "jobs:\n  build:\n    strategy:\n      matrix:\n"
            "        os: [windows-latest, ubuntu-latest]\n"
            "    runs-on: ${{ matrix.os }}" + env +
            "\n    steps:\n      - run: cmake -S . -B build" + flag + "\n"
        )

    cases = [
        ("a declared Windows job with no flags is fine", job("windows-latest"), []),
        ("-Wall on Windows is caught", job("windows-latest", " -DCMAKE_CXX_FLAGS=-Wall"), [
            "b.yml job build passes -Wall, which not every runner accepts; "
            "MSVC refuses it (MSVC: /W4 /permissive- /utf-8 /EHsc)",
        ]),
        ("/W4 on Windows is fine", job("windows-latest", " -DCMAKE_CXX_FLAGS=/W4"), []),
        ("/W4 on Linux is caught", job("ubuntu-latest", " -DCMAKE_CXX_FLAGS=/W4", "GNU"), [
            "b.yml job build passes /W4, which not every runner accepts; "
            "GNU refuses it (GNU: -Wall -Wextra)",
        ]),
        ("a matrix job catches a flag one runner refuses", matrix(" -DCMAKE_CXX_FLAGS=/W4"), [
            "b.yml job build passes /W4, which not every runner accepts; "
            "GNU refuses it (GNU: -Wall -Wextra, MSVC: /W4 /permissive- /utf-8 /EHsc)",
        ]),
        ("a cmake job with no flags line is caught", job("windows-latest", "", None), [
            "b.yml job build runs cmake with no WRAITH_FLAGS line; add "
            "WRAITH_FLAGS: MSVC or GNU so a default cannot hide",
        ]),
        ("a Windows job that declares GNU is caught", job("windows-latest", "", "GNU"), [
            "b.yml job build declares WRAITH_FLAGS: GNU but runs on MSVC",
        ]),
    ]
    problems = 0
    for label, text, want in cases:
        got = compare("b.yml", text, lists)
        if got != want:
            print(f"FAIL self-test: {label}:\n  got  {got}\n  want {want}")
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
