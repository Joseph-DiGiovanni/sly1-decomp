# SPDX-License-Identifier: CC0-1.0
"""Unit tests for tools/headers.py: the parser of declarations and definitions, the comparison of the two,
and the committed headers."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "tools"))
import headers  # noqa: E402

SOURCE = '''#include "common.h"
s32 Declared(Foo* a, s32 b);
extern "C" {
void InBlock(void);
}
static s32 Hidden(s32 x) { return x; }
void OneLine(s32 v, u32 w) { if (v == 0xFFFF && w); }
Bar* Defined(Foo* self,
             s32 n)
{
    return 0;
}
'''


class ItemsTest(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.NamedTemporaryFile("w", suffix=".cpp", delete=False)
        self.tmp.write(SOURCE)
        self.tmp.close()
        self.items = {i[1]: i for i in headers.items(Path(self.tmp.name))}

    def tearDown(self):
        Path(self.tmp.name).unlink()

    def test_declarations_and_definitions(self):
        self.assertEqual(self.items["Declared"][0], "decl")
        self.assertEqual(self.items["Defined"][0], "def")
        self.assertEqual(self.items["Defined"][2], "Bar* Defined(Foo* self, s32 n)")
        self.assertNotIn("Hidden", self.items)

    def test_a_one_line_body_is_not_part_of_the_signature(self):
        self.assertEqual(self.items["OneLine"][2], "void OneLine(s32 v, u32 w)")

    def test_c_linkage_inside_a_block(self):
        self.assertTrue(self.items["InBlock"][5])
        self.assertFalse(self.items["Declared"][5])


class DeclarationsTest(unittest.TestCase):
    def test_prototypes_and_globals_of_each_version(self):
        text = ('#include "common.h"\n'
                "struct Reader;\n"
                "typedef void (*ReaderFn)(Reader* reader);\n"
                "s32 Echo(s32 a);\n"
                "Reader* OpenReader(const char* name, s32 mode = 0);\n"
                "void Stop(void) __attribute__((noreturn));\n"
                "extern u8 g_table[4][2] __attribute__((aligned(16)));\n"
                "extern void (*g_function)(s32 a);\n"
                "inline s32 Twice(s32 a) { return Echo(a) + Echo(a); }\n"
                "#ifdef VERSION_EU\n"
                "void ReadPalChar(Reader* reader);\n"
                "#endif\n")
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "unit.h"
            path.write_text(text)
            us = [name for name, _, _ in headers.declarations(path)]
            self.assertEqual(sorted(us), ["Echo", "OpenReader", "Stop", "g_function", "g_table"])
            eu = [name for name, _, _ in headers.declarations(path, "eu")]
            self.assertEqual(sorted(set(eu) - set(us)), ["ReadPalChar"])

    def test_what_makes_two_spellings_the_same(self):
        same = [("f32 F(Font* self, const char* s = 0)", "f32 F(Font *self, const char *s)"),
                ("s32 F(void)", "s32 F()"), ("void F(struct T* t)", "void F(T* t)"),
                ("u8 g_x[16]", "u8 g_x[SIZE]"), ("u8 g_x[4] __attribute__((aligned(16)))", "u8 g_x[4]")]
        for a, b in same:
            self.assertEqual(headers.spelled(a), headers.spelled(b))
        for a, b in [("f32 F(const char* s)", "f32 F(const u8* s)"), ("void F(s32 a)", "void F(s32 b)"),
                     ("u32 F(s32 a)", "s32 F(s32 a)"), ("u8 g_x[4]", "u8* g_x")]:
            self.assertNotEqual(headers.spelled(a), headers.spelled(b))


class DataItemsTest(unittest.TestCase):
    def test_a_global_is_declared_by_its_type_whatever_initializes_it(self):
        text = ('#include "common.h"\n'
                "s32 g_plain = 3;\n"
                "GsColor g_built(0x2F, 0x72, 0x3E, 0x80);\n"
                "void (*g_function)(s32 a);\n"
                "u8 g_sized[sizeof(GsColor)];\n"
                "s32 g_first, g_second;\n"
                "static GsColor g_hidden(1, 2, 3, 4);\n")
        with tempfile.TemporaryDirectory() as tmp:
            src = Path(tmp) / "unit.cpp"
            src.write_text(text)
            headers.LEFT.clear()
            self.assertEqual(headers.data_items(src), [
                ("g_plain", "s32 g_plain"), ("g_built", "GsColor g_built"),
                ("g_function", "void (*g_function)(s32 a)"), ("g_sized", "u8 g_sized[sizeof(GsColor)]")])
            self.assertEqual(list(headers.LEFT), ["g_second"])


class CommittedHeadersTest(unittest.TestCase):
    def test_the_headers_agree_with_the_definitions(self):
        self.assertEqual(headers.problems(), [])


if __name__ == "__main__":
    unittest.main()
