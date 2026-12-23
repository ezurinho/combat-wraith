#!/usr/bin/env python3
"""Fail when the menu stops opening dark or loses its single theme row.

The menu is a draw list, so no browser and no compiler are needed to read the
decision: the setting defaults to true, the loader and the saver carry the key,
the two palettes are written out, and the config page has one row that flips
them. The check reads the sources and fails when one of those pieces is gone,
which is the failure a screenshot would only show by accident.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SETTINGS = ROOT / "src" / "settings.hpp"
CONFIG = ROOT / "src" / "config.cpp"
THEME = ROOT / "src" / "theme.hpp"
MENU = ROOT / "src" / "menu.cpp"


def read(path: Path) -> str:
    return path.read_text(encoding="utf-8")


def problems() -> list[str]:
    found: list[str] = []
    settings = read(SETTINGS)
    config = read(CONFIG)
    theme = read(THEME)
    menu = read(MENU)

    # 1. Dark is the default, not a value a fresh file must carry.
    if not re.search(r"std::atomic<bool>\s+dark\{\s*true\s*\}", settings):
        found.append("settings.hpp: dark is not declared true by default")

    # 2. The setting survives a restart: reader, known key and writer.
    for needle, label in (
        ('loadBool("dark", "dark", gSet.dark)', "the loader does not read dark"),
        ('"dark"', "dark is not a known settings key"),
        ('{ "dark", gSet.dark.load() }', "the saver does not write dark"),
    ):
        if needle not in config:
            found.append(f"config.cpp: {label}")

    # 3. Both palettes exist and the style reads the saved setting.
    if "inline void usePalette(bool dark, int accentMode" not in theme:
        found.append("theme.hpp: usePalette is missing")
    if "usePalette(app::gSet.dark.load(), app::gSet.accent.load(), animationTime());" not in theme:
        found.append("theme.hpp: applyStyle does not read the saved theme and accent")
    accent = read(ROOT / "src" / "accent.hpp") if (ROOT / "src" / "accent.hpp").exists() else ""
    for needle, label in (
        ("case carbon: return \"carbon\";", "the carbon accent is missing"),
        ("case rgb: return \"rgb\";", "the rgb accent is missing"),
        ("{ 203, 213, 225 }", "the default accent is not carbon"),
        ("hsv(hue, 0.55f, 0.98f)", "the rgb accent does not derive from the clock"),
    ):
        if needle not in accent:
            found.append(f"accent.hpp: {label}")
    if "169, 139, 255" in theme or "169, 139, 255" in menu:
        found.append("violet accent is still hard-coded")
    if "accents[] = { \"carbon\", \"amber\", \"lime\", \"sky\", \"rose\", \"rgb\" }" not in menu:
        found.append("menu.cpp: accent picker row is missing")
    # 1.43.0: the search index repeats row names, so the config page body is
    # the place that must hold one export and one import button.
    config_page = menu.split("void pageConfig", 1)[-1].split("void pageInfo", 1)[0]
    if config_page.count('"export config"') != 1 or config_page.count('"import config"') != 1:
        found.append("menu.cpp: export/import config buttons are missing")
    light_block = theme.split("} else {", 1)
    if len(light_block) < 2 or "text = rgba(24, 26, 34);" not in light_block[1]:
        found.append("theme.hpp: the light text token is missing")

    # 4. The menu paints from the setting every frame and offers one row.
    if "applyPalette(app::gSet.dark.load(), app::gSet.accent.load(), host.animationTime());" not in menu:
        found.append("menu.cpp: build does not apply the saved palette and accent")
    if config_page.count('"dark theme"') != 1:
        found.append("menu.cpp: expected exactly one dark theme row")
    if "app::gSet.dark = dark;" not in menu:
        found.append("menu.cpp: the theme row does not write the setting")
    if menu.count("applyPalette(") < 2:
        found.append("menu.cpp: the palette function is missing")

    # 5. Labels stay lowercase, as the rest of the panel does.
    for label in re.findall(r'toggleRow\(c, \w+, [\d.]f, "([^"]+)"', menu):
        if label != label.lower():
            found.append(f"menu.cpp: label is not lowercase: {label}")
    return found


def main() -> int:
    found = problems()
    if found:
        print(f"theme check failed: {len(found)} finding(s)")
        for line in found:
            print(f"  {line}")
        return 1
    print("theme check: dark by default, persisted accent picker, rgb clock and export/import present")
    return 0


if __name__ == "__main__":
    sys.exit(main())
