# SPDX-License-Identifier: CC0-1.0
"""The game stands without matching/: nothing outside it that builds or checks the game names it."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# tools/proprietary.py keeps the discs and builds of matching/ out of git.
EXCEPT = {"tools/proprietary.py"}


class SeparationTest(unittest.TestCase):
    def test_the_game_never_names_matching(self):
        files = [ROOT / "Makefile"]
        for folder in ("src", "include", "link", "tools"):
            files += [p for p in (ROOT / folder).rglob("*") if p.is_file() and p.suffix != ".pyc"]
        named = [p.relative_to(ROOT).as_posix() for p in files
                 if re.search(r"matching/", p.read_text(errors="replace"))]
        self.assertEqual(sorted(set(named) - EXCEPT), [])


if __name__ == "__main__":
    unittest.main()
