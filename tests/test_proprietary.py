# SPDX-License-Identifier: CC0-1.0
"""Unit tests for tools/proprietary.py."""

import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import proprietary  # noqa: E402


class ProprietaryTest(unittest.TestCase):
    def setUp(self):
        self.check = proprietary.check_file

    def test_clean_source_passes(self):
        src = b"// SPDX-License-Identifier: CC0-1.0\n#include \"common.h\"\nint Add(int a, int b) { return a + b; }\n"
        self.assertEqual(self.check("src/add.cpp", src), [])
        self.assertEqual(self.check("matching/baserom/README.md", b"# discs\n"), [])
        self.assertEqual(self.check("toolchains/README.md", b"# compilers\n"), [])

    def test_binaries_and_data_dirs(self):
        self.assertTrue(self.check("SCUS_971.98.iso", b"x"))
        self.assertTrue(self.check("dump/disc.cue", b"FILE"))
        self.assertTrue(self.check("tools/cc1plus.exe", b"x"))
        self.assertTrue(self.check("matching/asm/us/text.s", b"x"))
        self.assertTrue(self.check("matching/baserom/us/notes.txt", b"x"))
        self.assertTrue(self.check("toolchains/gcc/README.md", b"x"))
        self.assertTrue(self.check("SCUS_971.98", b"\x7fELF" + bytes(60)))
        self.assertTrue(self.check("big.json", b"{}" + b" " * (600 * 1024)))
        self.assertTrue(self.check("notes/text.dat", b"\x01\0\x02\0"))
        self.assertEqual(self.check("branding/icon.png", b"\x89PNG\r\n\x1a\n\0\0"), [])

    def test_sdk_material(self):
        self.assertTrue(self.check("src/gs.cpp", b"#include <eekernel.h>\n"))
        self.assertTrue(self.check("src/gs.cpp", b'#include "sdk/libgraph.h"\n'))
        self.assertTrue(self.check("include/sifrpc.h", b"int x;\n"))
        self.assertTrue(self.check("src/x.c", b"/* Copyright (C) 2001 Sony " + b"Computer Entertainment Inc. */\n"))
        self.assertTrue(self.check("src/x.c", b"/* SCE " + b"CONFIDENTIAL */\n"))

    def test_retail_dumps(self):
        asm = b"glabel func_00100008\n    /* 1008 00100008 27BDFFF0 " + b"*/  addiu $sp, $sp, -0x10\n"
        self.assertTrue(self.check("notes/func.md", asm))
        line = b", ".join(b"0x%02X" % i for i in range(16)) + b"\n"
        self.assertTrue(self.check("src/table.c", line * 8))
        self.assertEqual(self.check("src/table.c", line * 7), [])

    def test_a_dump_is_found_in_any_layout(self):
        for form, size in (("0x%02x", 1), ("0x%04X", 2), ("0x%08X", 4)):
            for per_line in (1, 8, 12, 1000):
                def dump(total):
                    words = [form % i for i in range(total // size)]
                    return ",\n".join(", ".join(words[i:i + per_line])
                                      for i in range(0, len(words), per_line)).encode()
                self.assertTrue(self.check("src/table.c", dump(128)), (form, per_line))
                self.assertEqual(self.check("src/table.c", dump(120)), [], (form, per_line))
        self.assertTrue(self.check("src/code.s", b"\t.word 0x27BDFFF0 # x\n".replace(b" # x", b" /* x */") * 32))

    def test_known_data_may_not_grow(self):
        path, size = "src/game/world/global_tables.cpp", proprietary.KNOWN_DATA["src/game/world/global_tables.cpp"]
        self.assertEqual(self.check(path, b"0x00000000, " * (size // 4)), [])
        self.assertTrue(self.check(path, b"0x00000000, " * (size // 4 + 1)))


class ProprietaryScanTest(unittest.TestCase):
    """What proprietary.py finds in a repository's index and commits, whatever the disk holds."""

    def setUp(self):
        self.root = Path(tempfile.mkdtemp(prefix="sly1-git-"))
        self.addCleanup(shutil.rmtree, self.root)
        self.git("init", "-q")
        (self.root / "a.txt").write_text("text\n")
        self.commit("first")

    def git(self, *args):
        subprocess.run(["git", "-c", "user.name=t", "-c", "user.email=t@t", "-c", "commit.gpgsign=false", *args],
                       cwd=self.root, check=True, capture_output=True)

    def commit(self, message):
        self.git("add", "-A")
        self.git("commit", "-q", "-m", message)

    def test_a_staged_file_is_checked_whatever_the_disk_holds(self):
        dump = self.root / "notes"
        dump.write_bytes(b"\x7fELF" + bytes(60))
        self.git("add", "notes")
        dump.write_text("clean\n")
        self.assertEqual(len(proprietary.scan(self.root)), 1)
        dump.unlink()
        self.assertEqual(len(proprietary.scan(self.root)), 1)
        self.git("rm", "-q", "--cached", "notes")
        self.assertEqual(proprietary.scan(self.root), [])

    def test_what_a_file_no_longer_holds_is_not_staged(self):
        # Committed before, taken out on disk: the index still has the last commit's.
        (self.root / "notes").write_bytes(b"\x7fELF" + bytes(60))
        self.commit("second")
        (self.root / "notes").write_text("clean\n")
        self.assertEqual(proprietary.scan(self.root), [])

    def test_a_repository_without_a_commit(self):
        shutil.rmtree(self.root / ".git")
        self.git("init", "-q")
        (self.root / "notes").write_bytes(b"\x7fELF" + bytes(60))
        self.git("add", "notes")
        (self.root / "notes").unlink()
        self.assertEqual(len(proprietary.scan(self.root)), 1)

    def test_a_commit_is_checked_though_a_later_one_removes_the_file(self):
        (self.root / "notes").write_bytes(b"\x7fELF" + bytes(60))
        (self.root / "link").symlink_to("a.txt")
        self.commit("second")
        (self.root / "notes").unlink()
        (self.root / "link").unlink()
        self.commit("third")
        self.assertEqual(proprietary.scan(self.root), [])
        self.assertEqual(len(proprietary.scan_commits(self.root, "HEAD~2")), 2)
        self.assertEqual(proprietary.scan_commits(self.root, "HEAD~1"), [])


if __name__ == "__main__":
    unittest.main()
