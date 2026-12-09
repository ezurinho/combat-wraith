#!/usr/bin/env python3
"""Fail when a committed file carries Spanish text.

This gate reads the prose the repository ships: docs, sources, tools, workflow
YAML, batch helpers and config notes. It skips vendored code under
third_party/ and build output, because that text is not ours to translate.

Three things make a line Spanish: one word that only exists in Spanish, three or
more common Spanish words, or one accented letter. Fewer short words are not
enough, because Spanish words such as "no" and "un" are also English words and
code lines repeat them by accident.

The gate used to read README.md alone, so Spanish in the workflows and in this
tool directory stayed invisible while the step said the copy was English.

`--self-test` runs the same scanner over fixed files, so the rule has a test
that runs beside it.
"""

from __future__ import annotations

import re
import sys
import tempfile
from pathlib import Path
from typing import Iterable

ROOT = Path(__file__).resolve().parent.parent
SKIP_DIRS = {".git", "third_party", "build", "dist", "__pycache__"}
SKIP_FILES = {Path("tools") / "check_english.py"}
SUFFIXES = {".md", ".py", ".cpp", ".hpp", ".h", ".yml", ".yaml", ".bat", ".cmd",
            ".ps1", ".json", ".txt"}

# Three of these on one line are enough: a Spanish sentence repeats them, and a
# line of code rarely holds three by accident.
SPANISH = frozenset("""
que para con por los las una del al como cada cuando desde puede solo hay muy
tambien siempre entre sobre sin dos tres nunca porque aunque este esta esto son
es se su lo en no un y o ya pero hasta donde todo nada otro otra ahora asi
despues antes ademas fichero ficheros etiqueta etiquetas ejecuta ejecuto anade
tapa empuja lleva deja conserva fallo ningun ninguna hace tienen tiene hacer
cumple corre roto verde rojo silencio limite el la los mas ni tu te le les nos
""".split())

# One of these is enough: the word does not exist in English.
ALONE = frozenset("""
configuracion configuraciones ejecucion estrategia estrategias aplicacion
instalacion pagina paginas usuario usuarios archivo archivos tambien despues
ademas ejemplo proyecto proyectos ventana ventanas numero numeros analisis
codigo arriba debajo
""".split())
ACCENTED = frozenset("áéíóúüñÁÉÍÓÚÜÑ")
WORD = re.compile(r"[A-Za-zÁÉÍÓÚÜÑáéíóúüñ]+")


def findings(text: str) -> list[tuple[int, str]]:
    """Line number and the words that made the line fail."""
    found: list[tuple[int, str]] = []
    for number, line in enumerate(text.splitlines(), 1):
        present = {word.lower() for word in WORD.findall(line)}
        words = sorted(present & SPANISH)
        alone = sorted(present & ALONE)
        accents = sorted(set(line) & ACCENTED)
        if alone:
            found.append((number, "word: " + ", ".join(alone)))
        elif len(words) >= 3:
            found.append((number, "words: " + ", ".join(words)))
        elif accents:
            found.append((number, "accents: " + "".join(accents)))
    return found


def text_files(root: Path) -> Iterable[Path]:
    for path in sorted(root.rglob("*")):
        if not path.is_file():
            continue
        relative = path.relative_to(root)
        if SKIP_DIRS & set(relative.parts) or relative in SKIP_FILES:
            continue
        if path.suffix in SUFFIXES:
            yield path


def scan(root: Path) -> list[str]:
    problems: list[str] = []
    for path in text_files(root):
        relative = path.relative_to(root)
        try:
            text = path.read_text(encoding="utf-8")
        except (UnicodeDecodeError, OSError):
            problems.append(f"{relative}: not readable as UTF-8 text")
            continue
        for number, why in findings(text):
            line = text.splitlines()[number - 1].strip()[:100]
            problems.append(f"{relative}:{number}: Spanish ({why}): {line}")
    return problems


def self_test() -> int:
    """The rule with fixed files: no network and not this repository."""
    cases = [
        ("README.md", "# Title\n\nThis page explains the build in English.\n", 0),
        ("src/note.cpp", "// no match on this build\n", 0),
        ("src/note.cpp", "// este comentario esta en otro idioma\n", 1),
        (".github/workflows/ci.yml", "# El workflow no corre y nadie lo ve\n", 1),
        ("docs/page.md", "The configuracion is missing\n", 1),
        ("third_party/vendor.cpp", "// este comentario esta en otro idioma\n", 0),
        ("tools/check_english.py", "SPANISH = {'que', 'para'}\n", 0),
    ]
    failed = 0
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        for relative, body, want in cases:
            path = root / relative
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(body, encoding="utf-8")
            got = 1 if scan(root) else 0
            if got != want:
                failed += 1
                print(f"self-test: {relative}: expected {want}, got {got}", file=sys.stderr)
            path.unlink()
        (root / "third_party").rmdir()
    if failed:
        return 1
    print(f"self-test: {len(cases)} cases hold")
    return 0


def main() -> int:
    if "--self-test" in sys.argv[1:]:
        return self_test()
    problems = scan(ROOT)
    if problems:
        print(f"English check failed: {len(problems)} line(s) in Spanish")
        for problem in problems[:40]:
            print(f"  {problem}")
        return 1
    print(f"English check: {len(list(text_files(ROOT)))} file(s) clean")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
