#!/usr/bin/env python3
"""Fail when the overlay draws a machine-made effect.

The menu is flat on purpose: one colour per surface, no gradient fill, no
halo behind a control, no stacked-rect shadow and no pulsing dot. The check
reads the drawing code, so a later edit cannot put one back silently.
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
    (r"\bshadow\s*\(", "a stacked-rect shadow"),
    (r"\bpulse\b", "a pulsing dot"),
    (r"origin\.x \+ 55\.f", "a header text column off by one pixel"),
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
    """Each banned effect and one flat draw: the gate must tell them apart."""
    assert findings("dl->AddRectFilledMultiColor(a, b, c, d, e, f, 4.f);"), "gradient not caught"
    assert findings("const float glow = anim(id, on, 12.f);"), "glow not caught"
    assert findings("shadow(dl, min, max, 10.f);"), "stacked shadow not caught"
    assert findings("const float pulse = 0.5f + std::sin(t);"), "pulse not caught"
    assert findings("ImVec2(origin.x + 55.f, origin.y + 31.f)"), "one-pixel column not caught"
    assert not findings("dl->AddRectFilled(a, b, col(fill), 4.f);"), "flat fill rejected"
    print("ui-style self-test: 6 cases hold")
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
    print(f"ui-style check: {len(SOURCES)} source files, no machine-made effects")
    return 0


if __name__ == "__main__":
    sys.exit(main())
