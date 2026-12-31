# SPDX-License-Identifier: CC0-1.0
"""Unit tests for the matching build's layout tools (matching/tools/). They need no disc and no
compiler."""

import contextlib
import struct
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path[:0] = [str(Path(__file__).resolve().parents[1] / "tools"), str(Path(__file__).resolve().parents[2] / "tools")]
import linked  # noqa: E402
import layout_tables  # noqa: E402
import mcompile as compile  # noqa: E402
import rebuild  # noqa: E402
import short_loops  # noqa: E402
import units  # noqa: E402
import verify  # noqa: E402
import version_units  # noqa: E402
import versions  # noqa: E402
import volatile_slots  # noqa: E402


class VersionsTest(unittest.TestCase):
    def test_table(self):
        table = versions.versions()
        self.assertIn(versions.primary(), table)
        for key, v in table.items():
            for field in ("title", "region", "serial", "role", "boot", "disc"):
                self.assertIn(field, v, key)
            self.assertIn(v["role"], ("primary", "secondary", "reference"))
            self.assertRegex(v["boot"]["sha1"], "^[0-9a-f]{40}$")
        self.assertEqual(table[versions.primary()]["role"], "primary")

    def test_asm_files_counts_only_source_files(self):
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            asm, game = root / "src" / "asm", root / "src" / "game"
            asm.mkdir(parents=True)
            game.mkdir(parents=True)
            (game / "a.cpp").write_text("")
            (asm / "a.s").write_text("")
            # an editor's swap file and backup, a dotfile and a folder are not the build's
            for name in (".a.s.swp", "a.s~", ".keep"):
                (asm / name).write_text("")
            (asm / "notes").mkdir()
            table = root / "asm_files.tsv"
            table.write_text("file\tshared\nsrc/asm/a.s\tsrc/game/a.cpp\n")
            with mock.patch.object(versions, "ROOT", root), mock.patch.object(versions, "ASM_FILES", table):
                self.assertEqual(versions.asm_files(), [(asm / "a.s", game / "a.cpp")])
                (asm / "b.cpp").write_text("")
                with self.assertRaisesRegex(ValueError, r"has no row for src/asm/b\.cpp$"):
                    versions.asm_files()

    def test_sources_take_c_files(self):
        found = versions.sources()
        self.assertIn(versions.ROOT / "src" / "sdk" / "throw.c", found)
        self.assertTrue(all(p.suffix in (".cpp", ".c") for p in found))

    def test_every_source_file_has_a_place_in_a_version(self):
        placed = {f for key in units.VERSIONS for f in rebuild.link_order(key)}
        shared = set(versions.sources()) | {p for key in units.VERSIONS for p in version_units.only_sources(key)}
        self.assertEqual(placed, shared | {units.VU_SECTION})


class LinkMapTest(unittest.TestCase):
    MAP = """Address  Size     Align Out     In      File    Symbol
=================================================================
00100000 00000040    10 .text
00100000 00000040    10         .text
00100000 00000020     8                 Z:\\w\\build\\us\\a.cpp.o
00100010 00000010     0                         Second__Fv
00100000 0000000c     0                         First__Fv
00100020 00000020     8                 Z:\\w\\build\\us\\b.c.o
00100020 00000020     0                         memcmp
00200000 00000004     4 .scommon
00200000 00000004     4                 COMMON
00200000 00000004     0                         g_shared
"""

    def test_parts_are_listed_by_object(self):
        self.assertEqual(linked.read_map(self.MAP, ["build/us/a.cpp.o", "build/us/b.c.o"]), [
            (".text", "build/us/a.cpp.o", 0x100000, 0x20, {"Second__Fv": 0x100010, "First__Fv": 0x100000}),
            (".text", "build/us/b.c.o", 0x100020, 0x20, {"memcmp": 0x100020})])

    def test_an_object_the_link_was_not_given_is_an_error(self):
        with self.assertRaises(linked.LinkError):
            linked.read_map(self.MAP, ["build/us/a.cpp.o"])

    def test_a_difference_is_named_by_its_file_and_symbol(self):
        parts = [(".text", "src/game/a.cpp", 0x100000, 0x20, {"First__Fv": 0x100000, "Second__Fv": 0x100010})]
        self.assertEqual(verify.place(parts, 0x100014), "src/game/a.cpp (Second__Fv+0x4)")
        self.assertEqual(verify.place(parts, 0x100030), "between files")


class StrippedFunctionTest(unittest.TestCase):
    def test_a_remnant_is_one_function_for_each_word_it_left(self):
        text = rebuild.Disc.stripped("func_00100010", [("00100010", "0800E003", "jr", ""), ("00100014", "00000000", "nop", ""),
                                                       ("00100018", "1000BD27", "addiu", ""), ("0010001C", "00000000", "nop", "")])
        self.assertIn("\t.word 0x03E00008,0,0x03E00008\n", text)
        self.assertIn("\t.word 0x03E00008,0,0x27BD0010\n", text)
        self.assertEqual(text.count("@function"), 2)


class GeneratedNameTest(unittest.TestCase):
    ASM = ("\t.section .text.__static_initialization_and_destruction_0,\"ax\",@progbits\n"
           "__static_initialization_and_destruction_0:\n"
           "\t.globl\t_GLOBAL_$I$func_00193288__FP12State_193288i\n"
           "\tjal\t__static_initialization_and_destruction_0\n")

    def test_the_compilers_names_and_sections_take_retails(self):
        got = compile.rename_generated(self.ASM, {"__static_initialization_and_destruction_0": "func_001930B8",
                                                  "_GLOBAL_$I$*": "func_001931F0"})
        self.assertIn(".section .text.func_001930B8,", got)
        self.assertIn("jal\tfunc_001930B8\n", got)
        self.assertIn(".globl\tfunc_001931F0\n", got)
        self.assertNotIn("_GLOBAL_", got)

    def test_a_name_the_compiler_did_not_make_is_an_error(self):
        with self.assertRaises(compile.CompileError):
            compile.rename_generated(self.ASM, {"_GLOBAL_$D$*": "func_00100000"})

    def test_a_function_only_one_version_has_is_renamed_where_that_version_builds_it(self):
        ctor = "__13PalTextReaderPUcP4Fonti"
        self.assertEqual(compile.rename_generated(self.ASM, {ctor: "func_eu_0015DC58"}), self.ASM)
        asm = "\t.globl\t%s\n%s:\n" % (ctor, ctor)
        self.assertEqual(compile.rename_generated(asm, {ctor: "func_eu_0015DC58"}),
                         "\t.globl\tfunc_eu_0015DC58\nfunc_eu_0015DC58:\n")


class StaticNamesTest(unittest.TestCase):
    # What GCC 2.95 writes for `static Cfg cfg;` (a constructor) inside func_001D5FA8, with
    # -fdata-sections: the variable in .bss, its guard in a section of its own, then the code.
    ASM = ("\t.end\tfunc_001D5678__Fv\n"
           "\t.section\t.bss\ncfg.6:\n\t.align\t3\n\t.space\t128\n\t.previous\n"
           "\t.section .data._$tmp_0,\"aw\",@progbits\n\t.align\t2\n"
           "\t.type\t _$tmp_0.7,@object\n\t.size\t _$tmp_0.7,4\n_$tmp_0.7:\n\t.space\t4\n"
           "\t.section .text.func_001D5FA8__FPv,\"ax\",@progbits\n"
           "\t.ent\tfunc_001D5FA8__FPv\nfunc_001D5FA8__FPv:\n"
           "\tlui\t$20,%hi(_$tmp_0.7) # high\n\tlui\t$18,%hi(cfg.6) # high\n"
           "\tlw\t$2,%lo(_$tmp_0.7)($20)\n\taddiu\t$16,$18,%lo(cfg.6) # low\n"
           "\t.end\tfunc_001D5FA8__FPv\n")
    ROW = [("func_001D5FA8", "cfg", "D_00605550", "D_00275130")]

    def test_the_static_and_its_guard_take_retails_labels(self):
        got = compile.rename_statics(self.ASM, self.ROW)
        self.assertIn("D_00605550:\n", got)
        self.assertIn("%lo(D_00605550)", got)
        self.assertIn(".section .data.D_00275130,", got)
        self.assertIn("%lo(D_00275130)($20)", got)
        self.assertNotIn("cfg.6", got)
        self.assertNotIn("_$tmp_0", got)

    def test_a_function_still_in_assembly_is_skipped(self):
        self.assertEqual(compile.rename_statics(self.ASM, [("func_001D60B0", "cfg", "D_006055D0", "-")]),
                         self.ASM)

    def test_a_static_the_compiler_did_not_make_is_an_error_in_src(self):
        with self.assertRaises(compile.CompileError):
            compile.rename_statics(self.ASM, [("func_001D5FA8", "ring", "D_00605550", None)])
        self.assertEqual(compile.rename_statics(self.ASM, [("func_001D5FA8", "ring", "D_00605550", None)],
                                                strict=False), self.ASM)

    def test_a_static_without_a_guard_keeps_the_temporaries(self):
        got = compile.rename_statics(self.ASM, [("func_001D5FA8", "cfg", "D_00605550", None)])
        self.assertIn("_$tmp_0.7", got)
        self.assertNotIn("cfg.6", got)


class VolatileSlotTest(unittest.TestCase):
    def test_a_based_store_moves_into_the_call_slot(self):
        asm = "\t#.set\tvolatile\n\tsw\t$3,0($2)\n\t#.set\tnovolatile\n\tjal\tf\n\tlw\t$4,0($sp)"
        out = volatile_slots.fill(asm).split("\n")
        self.assertEqual(out[2:6], ["\t.set\tnoreorder", "\tjal\tf", "\tsw\t$3,0($2)", "\t.set\treorder"])

    def test_a_store_to_a_symbol_keeps_its_lui_before_the_call(self):
        asm = "\t#.set\tvolatile\n\tsw\t$3,D_00100000\n\t#.set\tnovolatile\n\tjal\tf"
        out = volatile_slots.fill(asm).split("\n")
        self.assertEqual(out[3:6], ["\tlui\t$1,%hi(D_00100000)", "\tjal\tf", "\tsw\t$3,%lo(D_00100000)($1)"])

    def test_a_store_to_a_constant_carries_a_negative_low_half_into_the_lui(self):
        asm = "\t#.set\tvolatile\n\tsw\t$3,268480512\n\t#.set\tnovolatile\n\tjal\tf"
        out = volatile_slots.fill(asm).split("\n")
        self.assertEqual(out[3:6], ["\tlui\t$1,4097", "\tjal\tf", "\tsw\t$3,-20480($1)"])
        asm = "\t#.set\tvolatile\n\tsw\t$3,268464128\n\t#.set\tnovolatile\n\tjal\tf"
        out = volatile_slots.fill(asm).split("\n")
        self.assertEqual(out[3:6], ["\tlui\t$1,4096", "\tjal\tf", "\tsw\t$3,28672($1)"])

    def test_a_plain_store_or_a_store_before_other_code_stays(self):
        plain = "\tsw\t$3,0($2)\n\tjal\tf"
        self.assertEqual(volatile_slots.fill(plain), plain)
        apart = "\t#.set\tvolatile\n\tsw\t$3,0($2)\n\t#.set\tnovolatile\n\tmove\t$4,$0\n\tjal\tf"
        self.assertEqual(volatile_slots.fill(apart), apart)

    def test_a_volatile_load_before_a_call_moves_unless_after_a_label_or_noreorder(self):
        asm = "\tsw\t$0,0($16)\n\t#.set\tvolatile\n\tlw\t$4,0($2)\n\t#.set\tnovolatile\n\tjal\tf"
        out = volatile_slots.fill(asm).split("\n")
        self.assertEqual(out[3:7], ["\t.set\tnoreorder", "\tjal\tf", "\tlw\t$4,0($2)", "\t.set\treorder"])
        label = "\tsw\t$0,0($16)\n$L3:\n\t#.set\tvolatile\n\tlw\t$4,0($2)\n\t#.set\tnovolatile\n\tjal\tf"
        self.assertEqual(volatile_slots.fill(label), label)
        slot = ("\t.set\tnoreorder\n\tbeq\t$2,$0,$L4\n\tlui\t$2,0x28\n\t.set\treorder\n"
                "\t#.set\tvolatile\n\tlw\t$4,0($2)\n\t#.set\tnovolatile\n\tjal\tf")
        self.assertEqual(volatile_slots.fill(slot), slot)
        plain = "\tsw\t$0,0($16)\n\tlw\t$4,0($2)\n\tjal\tf"
        self.assertEqual(volatile_slots.fill(plain), plain)

    def test_a_shift_or_store_before_a_return_moves_into_its_slot(self):
        asm = "\tdsll\t$2,$2,32\n\tdsra\t$2,$2,32\n\tj\t$31"
        out = volatile_slots.fill(asm).split("\n")
        self.assertEqual(out, ["\tdsll\t$2,$2,32", "\t.set\tnoreorder", "\tj\t$31", "\tdsra\t$2,$2,32",
                               "\t.set\treorder"])
        store = "\t#.set\tvolatile\n\tsb\t$4,0($3)\n\t#.set\tnovolatile\n\tj\t$31"
        self.assertEqual(volatile_slots.fill(store).split("\n")[2:5], ["\t.set\tnoreorder", "\tj\t$31", "\tsb\t$4,0($3)"])

    def test_a_load_a_macro_or_a_label_before_a_return_stays(self):
        for asm in ("\tlw\t$2,0($4)\n\tj\t$31", "\tli\t$2,0x80000000\n\tj\t$31",
                    "\taddu\t$2,$2,$3\n$L5:\n\tj\t$31", "\tmove\t$31,$2\n\tj\t$31"):
            self.assertEqual(volatile_slots.fill(asm), asm)


class ShortLoopTest(unittest.TestCase):
    LOOP = ("\tmove\t$2,$4\n$L5:\n\tlq\t$6,0($2)\n\taddu\t$2,$2,16\n\t.set\tnoreorder\n\t.set\tnomacro\n"
            "\tbne\t$2,$5,$L5\n\tsq\t$6,0($3)\n\t.set\tmacro\n\t.set\treorder\n")

    def test_a_backward_branch_aims_at_a_forward_alias_and_takes_its_padding(self):
        out = short_loops.rewrite(self.LOOP, {0: 3}).split("\n")
        self.assertEqual(out[6:11], ["\tnop", "\tnop", "\tnop", "\tbne\t$2,$5,$LSL0", "$LSL0 = $L5"])
        self.assertEqual(short_loops.rewrite(self.LOOP).split("\n")[6:8], ["\tbne\t$2,$5,$LSL0", "$LSL0 = $L5"])

    def test_a_forward_branch_or_a_reorder_one_stays(self):
        for asm in ("\t.set\tnoreorder\n\tbeq\t$2,$0,$L7\n\tnop\n\t.set\treorder\n$L7:\n",
                    "$L7:\n\taddu\t$2,$2,1\n\tbne\t$2,$3,$L7\n"):
            self.assertEqual(short_loops.rewrite(asm), asm)

    def test_the_oracle_holds_each_loop_on_its_own_without_loops_that_jump(self):
        oracle = short_loops.oracle(self.LOOP).split("\n")
        self.assertEqual(oracle[:5], ['\t.section .text.short_loop_0,"ax",@progbits', "\t.set\treorder",
                                      "\t.set\tmacro", "\t.set\tat", "$L5_0:"])
        self.assertIn("__short_loop_0:", oracle)
        self.assertIn("\tbne\t$2,$5,$L5_0", oracle)
        call = self.LOOP.replace("\tlq\t$6,0($2)", "\tjal\tf")
        self.assertIsNone(short_loops.oracle(call))
        self.assertIn("$LSL0", short_loops.rewrite(call))

    def test_padding_counts_the_words_before_the_branch(self):
        code = struct.pack("<6I", 0x24420010, 0, 0, 0x1445FFFC, 0, 0)  # addiu, nop, nop, bne, nop
        strtab = b"\0__short_loop_0\0"
        names = b"\0.text.short_loop_0\0.symtab\0.strtab\0"
        symtab = bytes(16) + struct.pack("<IIIBBH", 1, 4, 0, 0, 0, 1)
        body = code + symtab + strtab + names
        offsets = [52, 52 + len(code), 52 + len(code) + len(symtab), 52 + len(code) + len(symtab) + len(strtab)]
        shoff = 52 + len(body)
        head = bytearray(52)
        head[:4] = b"\x7fELF"
        struct.pack_into("<I", head, 0x20, shoff)
        struct.pack_into("<HHH", head, 0x2E, 40, 5, 4)
        sections = [bytes(40),
                    struct.pack("<IIIIIIIIII", 1, 1, 6, 0, offsets[0], len(code), 0, 0, 4, 0),
                    struct.pack("<IIIIIIIIII", 21, 2, 0, 0, offsets[1], len(symtab), 3, 1, 4, 16),
                    struct.pack("<IIIIIIIIII", 29, 3, 0, 0, offsets[2], len(strtab), 0, 0, 1, 0),
                    struct.pack("<IIIIIIIIII", 0, 3, 0, 0, offsets[3], len(names), 0, 0, 1, 0)]
        self.assertEqual(short_loops.padding(bytes(head) + body + b"".join(sections)), {0: 2})


if __name__ == "__main__":
    unittest.main()
