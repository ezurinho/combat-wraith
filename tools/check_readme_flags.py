"""README/CLI agreement for combat-wraith.

Every --flag the README attributes to the executable must exist in
`parseFlags()`; the checkout helpers and config files it promises must exist
too. Flags that belong to cmake (`--build`, `--config`) are not the
executable's and are skipped.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
README = ROOT / "README.md"
FLAG = re.compile(r"(?<![\w-])--[a-z][a-z0-9-]*")
FILES = ("build.bat", "prepare.bat", "run.bat", "offsets.json", "CMakeLists.txt")


def executable_flags() -> set[str]:
    accepted: set[str] = set()
    for source in sorted((ROOT / "src").glob("*.cpp")):
        text = source.read_text(encoding="utf-8")
        accepted |= set(re.findall(
            r'strcmp\(argv\[i\], "(-{1,2}[a-z-]+)"\)', text))
    return accepted


def readme_flags() -> set[str]:
    named: set[str] = set()
    for line in README.read_text(encoding="utf-8").splitlines():
        if line.strip().startswith("cmake"):
            continue
        named |= set(FLAG.findall(line))
    return named


def main() -> int:
    accepted = executable_flags()
    if not accepted:
        print("readme-flags: no flags found in parseFlags(); refusing to pass")
        return 1
    named = readme_flags()
    missing = sorted(named - accepted)
    if missing:
        print(f"readme-flags: README names flags the executable rejects: {missing}")
        return 1
    absent = [name for name in FILES if not (ROOT / name).exists()]
    if absent:
        print(f"readme-flags: README names missing files: {absent}")
        return 1
    print(f"readme-flags: {len(named)} README flags accepted, {len(FILES)} files present")
    return 0


if __name__ == "__main__":
    sys.exit(main())
