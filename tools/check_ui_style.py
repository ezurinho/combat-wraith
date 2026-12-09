#!/usr/bin/env python3
"""Fail when the overlay draws a gradient or a glow.

The menu is flat on purpose: one colour per surface, no gradient fill and no
halo behind a control. The check reads the drawing code, so a later edit
cannot put either back without the gate noticing.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCES = sorted((ROOT / "src").glob("*.hpp")) + sorted((ROOT / "src").glob("*.cpp"))
BANNED = (
    ("AddRectFilledMultiColor", "a gradient fill"),
    (r"\bglow\b", "a glow"),
)


def findings(text: str) -> list[str]:
    """Return one line per banned draw in the given source text."""
    found = []
    for number, line in enumerate(text.splitlines(), 1):
        for pattern, label in BANNED:
            if re.search(pattern, line):
                found.append(f"line {number}: {label}: {line.strip()[:100]}")
    return found


def self_test() -> int:
    """A gradient, a glow and a flat fill: the gate must tell them apart."""
    assert findings("dl->AddRectFilledMultiColor(a, b, c, d, e, f, 4.f);"), "gradient not caught"
    assert findings("const float glow = anim(id, on, 12.f);"), "glow not caught"
    assert not findings("dl->AddRectFilled(a, b, col(fill), 4.f);"), "flat fill rejected"
    print("ui-style self-test: 3 cases hold")
    return 0


def main() -> int:
    if "--self-test" in sys.argv:
        return self_test()
    failures = []
    for path in SOURCES:
        for finding in findings(path.read_text(encoding="utf-8")):
            failures.append(f"{path.relative_to(ROOT)}:{finding}")
    if failures:
        print(f"ui-style check failed: {len(failures)} finding(s)")
        for finding in failures[:40]:
            print(f"  {finding}")
        return 1
    print(f"ui-style check: {len(SOURCES)} source files, no gradients or glows")
    return 0


if __name__ == "__main__":
    sys.exit(main())
