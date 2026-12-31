#!/usr/bin/env python3
"""End-to-end check for the repo agent flags on a built executable.

The check runs the exe inside a temp repo fixture, so it never touches this
repository's agent-memory.json. It proves the shared CLI contract:
- `--agent-status --json` reads an empty memory cleanly;
- `--agent-run --agent-dry-run --agent-json` decides and reports without
  writing files or memory;
- `--agent-run` fixes a version mismatch for real and writes agent-memory.json;
- `--agent-status` reads the saved memory back;
- `--agent-reset-memory` archives the memory and starts fresh.
"""
from __future__ import annotations

import argparse
import json
import re
import subprocess

NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
FLAG = re.compile(r"(?<![\w-])--[a-z][a-z0-9-]*")


def run(exe: Path, cwd: Path, *args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [str(exe), *args], cwd=cwd, capture_output=True, text=True,
        encoding="utf-8", errors="replace", timeout=60, creationflags=NO_WINDOW,
    )


def repo_flags() -> list[str]:
    """Every flag the real README names in its Flags paragraph."""
    text = (ROOT / "README.md").read_text(encoding="utf-8")
    lines = text.splitlines()
    start = lines.index("## Flags") + 1
    found: list[str] = []
    while start < len(lines) and not lines[start].strip():
        start += 1
    for line in lines[start:]:
        if not line.strip() or line.startswith("## "):
            break
        for flag in FLAG.findall(line):
            if flag not in found:
                found.append(flag)
    return found


def write(root: Path, rel: str, text: str) -> None:
    path = root / rel
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(text, encoding="utf-8")


def make_fixture(root: Path, flags: list[str]) -> None:
    flag_list = ", ".join(f"`{flag}`" for flag in flags) + "."
    usage = "".join(f"// {flag}\n" for flag in flags)
    write(root, ".github/version", "1.0.0\n")
    write(root, "README.md",
          "# demo\n\n"
          "Release [1.0.0](https://github.com/ezurinho/combat-wraith/releases/tag/v1.0.0) "
          "carries `combat-wraith.exe`, `CombatWraith-1.0.0-windows-x64.zip`, "
          "`offsets.default.json`, `LICENSE`, `RELEASE_NOTES.txt` and `SHA256SUMS.txt`. "
          "The zip carries `combat-wraith.exe` plus `offsets.default.json`.\n\n"
          "## Flags\n\n" + flag_list + "\n\n"
          "## Repo agent\n\n"
          "The loop runs OBSERVE, DECIDE, ACT and LEARN with `--agent-run`, "
          "`--agent-status`, `--agent-json` and `--agent-dry-run`; memory is "
          "`agent-memory.json`; the line shows hit rate.\n\n"
          "## Build\n\nbuild.bat\n")
    write(root, "CHANGELOG.md", "# Changelog\n\n## 1.0.0 - 2026-12-29\n\n- Start.\n")
    write(root, "docs/VERIFY.md", "# Check Demo\n\nThe current version is `1.0.0`.\n")
    write(root, "src/demo.cpp", "// clean source\n")
    write(root, "src/usage.cpp", usage)
    write(root, ".github/workflows/ci.yml",
          "name: ci\non: push\npermissions:\n  contents: read\njobs:\n  build:\n    runs-on: ubuntu-latest\n"
          "    timeout-minutes: 10\n    steps:\n"
          "      - uses: actions/checkout@3d3c42e5aac5ba805825da76410c181273ba90b1\n"
          "        with:\n          persist-credentials: false\n")
    write(root, ".github/workflows/windows-release.yml",
          "name: Windows .exe release\non:\n  workflow_dispatch:\npermissions:\n  contents: read\njobs:\n  release:\n"
          "    runs-on: windows-latest\n    timeout-minutes: 60\n    steps:\n"
          "      - run: |\n"
          "          $files = @(\n"
          "            \"dist/CombatWraith-$version-windows-x64.zip\",\n"
          "            \"build/Release/combat-wraith.exe\",\n"
          "            \"dist/CombatWraith-$version-windows-x64/offsets.default.json\",\n"
          "            \"dist/SHA256SUMS.txt\",\n"
          "            \"dist/RELEASE_NOTES.txt\",\n"
          "            \"LICENSE\"\n"
          "          )\n")
    write(root, "offsets.json", "{\"meta\":{\"module\":\"GameAssembly.dll\"},\"player\":{}}\n")
    write(root, "src/offsets_default_embedded.hpp",
          "#pragma once\n\nnamespace wraith {\n"
          "inline constexpr const char* kEmbeddedOffsetsJson = R\"WRAITH_OFFSETS("
          "{\"meta\":{\"module\":\"GameAssembly.dll\"},\"player\":{}}\n"
          ")WRAITH_OFFSETS\";\n}\n")
    write(root, "build.bat", "@echo off\n")
    write(root, "run.bat", "@echo off\n")
    write(root, "prepare.bat", "@echo off\n")
    write(root, "CMakeLists.txt", "cmake_minimum_required(VERSION 3.21)\n")


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--exe", required=True, type=Path)
    args = parser.parse_args()
    exe = args.exe.resolve()
    if not exe.exists():
        raise SystemExit(f"missing executable: {exe}")
    flags = repo_flags()
    assert "--agent-run" in flags and "--agent-status" in flags, flags

    with tempfile.TemporaryDirectory(prefix="combat-agent-cli-") as temp:
        root = Path(temp)
        make_fixture(root, flags)

        done = run(exe, root, "--agent-status", "--agent-json")
        assert done.returncode == 0, done.stdout + done.stderr
        status = json.loads(done.stdout)
        assert status["hit_rate"] == 0 and status["last"] is None, status
        assert status["line"] == "agent: nothing to do · hit rate 0% (0/0) · 0 blocked", status
        assert not (root / "agent-memory.json").exists(), "status wrote a memory file"

        write(root, ".github/version", "2.0.0\n")
        done = run(exe, root, "--agent-run", "--agent-dry-run", "--agent-json")
        assert done.returncode == 0, done.stdout + done.stderr
        report = json.loads(done.stdout)
        assert report["chosen"]["kind"] == "fix_version_docs", report["chosen"]
        assert report["chosen"]["context"] == "version_readme", report["chosen"]
        assert report["result"]["ok"] and not report["result"]["changed"], report["result"]
        assert report["result"]["detail"].startswith("dry run"), report["result"]
        assert not (root / "agent-memory.json").exists(), "dry run wrote a memory file"
        assert "Release [1.0.0]" in (root / "README.md").read_text(encoding="utf-8")

        done = run(exe, root, "--agent-run", "--agent-json")
        assert done.returncode == 0, done.stdout + done.stderr
        report = json.loads(done.stdout)
        assert report["chosen"]["kind"] == "fix_version_docs" and report["result"]["changed"], report
        assert "Release [2.0.0]" in (root / "README.md").read_text(encoding="utf-8")
        assert (root / "agent-memory.json").exists(), "real run wrote no memory file"
        assert report["memory"]["hit_rate"] == 1.0, report["memory"]
        assert report["report_line"] == "agent: fix README version · hit rate 100% (1/1) · 0 blocked", report

        expected = [
            ("agent: fix verify doc version · hit rate 100% (2/2) · 0 blocked", "current version is `2.0.0`", "docs/VERIFY.md"),
            ("agent: add changelog entry · hit rate 100% (3/3) · 0 blocked", "## 2.0.0 - ", "CHANGELOG.md"),
            ("agent: nothing to do · hit rate 100% (4/4) · 0 blocked", None, None),
        ]
        for line, needle, rel in expected:
            done = run(exe, root, "--agent-run")
            assert done.returncode == 0, done.stdout + done.stderr
            assert done.stdout.strip() == line, f"got {done.stdout!r}, want {line!r}"
            if needle and rel:
                assert needle in (root / rel).read_text(encoding="utf-8"), f"{rel} missed {needle!r}"

        done = run(exe, root, "--agent-status", "--agent-json")
        status = json.loads(done.stdout)
        assert status["wins"] == 4 and status["tries"] == 4 and status["hit_rate"] == 1.0, status
        assert "fix_version_docs" in status["per_kind"] and "record_observation" in status["per_kind"], status
        assert status["last"]["kind"] == "record_observation" and status["last"]["ok"], status
        assert status["line"] == "agent: nothing to do · hit rate 100% (4/4) · 0 blocked", status
        assert status["confidence"] > 0.6, status
        assert status["per_kind"]["fix_version_docs"]["streak"] == 0, status
        assert "fix_version_docs|version_readme" in status["contexts"], status

        done = run(exe, root, "--agent-status")
        assert done.returncode == 0, done.stdout + done.stderr
        assert "kinds:" in done.stdout and "blocked: none" in done.stdout, done.stdout
        assert "confidence:" in done.stdout and "contexts:" in done.stdout, done.stdout

        done = run(exe, root, "--agent-reset-memory")
        assert done.returncode == 0, done.stdout + done.stderr
        archives = list(root.glob("agent-memory.archive-*.json"))
        assert len(archives) == 1, f"expected one archive, got {archives}"
        done = run(exe, root, "--agent-status", "--agent-json")
        status = json.loads(done.stdout)
        assert status["hit_rate"] == 0 and status["last"] is None, status

    print("agent-cli: status, dry run, real cycle, JSON and reset hold")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
