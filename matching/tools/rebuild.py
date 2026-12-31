# SPDX-License-Identifier: CC0-1.0
"""Rebuild a version's retail executable: the source of src/, linked as the game was.

    python3 matching/tools/rebuild.py [--version us] [-j N]

Compiles every file of retail (matching/layout/<version>/files.tsv) with its compiler and flags and with its assembly markers back
in place (matching/tools/markers.py), so that each object holds the original assembly of its file, taken
from the disassembly of your disc (the replacements of src/asm/ are not compiled here). Then it links them
with SN Systems' linker and link/sly1.ld, as `make` does, but in retail's order, which that table gives.
No address of retail's takes part in the link: where a function or a global ends up follows from the files
and their order. Last come the game's code checksums (tools/checksums.py).

What this adds to `make`'s link is what the source cannot show of the original's:

- the original assembly functions, at the markers (matching/config/markers.tsv);
- the bytes the linker leaves of a function it strips: a remnant (matching/layout/us/original_asm.tsv) is
  assembled as functions nothing uses, which the linker strips again;
- the storage of stripped functions, a hole in .bss (matching/config/stripped.tsv).

It ends with `built: matching/build/us/SCUS_971.98`. Whether that is retail's executable is
matching/tools/verify.py's question; it runs this first. Needs matching/tools/setup_asm.py run first, the
toolchain (docs/TOOLCHAIN.md) and GNU binutils for mips (MIPS_PREFIX, default mips-linux-gnu-).
"""

import argparse
import functools
import os
import re
import struct
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[2] / "tools")]
import paths  # noqa: E402
import asm_func  # noqa: E402
import binutils  # noqa: E402
import checksums  # noqa: E402
import compile  # noqa: E402
import elf  # noqa: E402
import exact_compile  # noqa: E402
import layout_tables  # noqa: E402
import link  # noqa: E402
import linked  # noqa: E402
import markers  # noqa: E402
import mcompile as cc  # noqa: E402
import symbols  # noqa: E402
import units  # noqa: E402
import version_units  # noqa: E402
import versions  # noqa: E402
import vu  # noqa: E402

ROOT = paths.ROOT
SCRIPT = ROOT / "link" / "sly1.ld"
VU_SECTION = units.VU_SECTION
WORD = re.compile(r"/\*\s*[0-9A-F]+ ([0-9A-F]{8}) ([0-9A-F]{8}) \*/\s*(\S+)\s*(.*)")
INCLUDED = re.compile(r'\.include "matching/build/\w+/asm_func/')
CODE_MARKER = re.compile(r"^(ASM_FUNC|INCLUDE_ASM|LINKER_REMNANT(?:_AFTER_INIT)?)\((func_[0-9A-F]{8})\);", re.M)
ALL_CODE = re.compile(r"^\s*(?:ASM_FUNC|INCLUDE_ASM|LINKER_REMNANT(?:_AFTER_INIT)?)\(\s*(\w+)\s*\)", re.M)
JR_RA = "0x03E00008"


class BuildError(Exception):
    pass


def table(path):
    """The rows of a table of matching/config/, comments and header aside."""
    return [l.split("\t") for l in path.read_text().splitlines() if l and not l.startswith("#")][1:]


def readable_names():
    """{US address name: the name the source gives it, as the compiler writes it}."""
    given = symbols.compiler_names()
    out = {}
    for path in (paths.CONFIG / "names").rglob("*.tsv"):
        for line in path.read_text().splitlines()[1:]:
            row = line.split("\t")
            if len(row) > 1:
                out[row[0]] = given.get(row[1], row[1])
    return out


def write_if_changed(path, text):
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


class Disc:
    """The original assembly and data of a version, from its disassembly, under the source's names."""

    def __init__(self, key):
        self.key = key
        self.primary = key == versions.primary()
        self.names = readable_names()
        self.kinds = dict(layout_tables.read_original_asm(
            layout_tables.layout_dir(versions.primary()) / "original_asm.tsv"))
        self.at = {}            # the version's address name -> the source's name
        if self.primary:
            self.at = self.names
        else:
            self.functions = version_units.version_layout(key)
            self.addresses = {}
            for line in paths.table(key, "names.tsv").read_text().splitlines():
                row = line.split("\t")
                if len(row) > 1 and re.fullmatch(r"[0-9A-F]{8}", row[1]):
                    self.addresses[row[0]] = row[1]
                    if row[0] in self.names:
                        self.at["%s_%s" % (row[0].split("_")[0], row[1])] = self.names[row[0]]
            for row in table_rows(paths.table(key, "original_asm.tsv")):
                self.kinds["func_%s_%s" % (key, row[1])] = row[3]

    def has(self, name):
        """Whether the version has a function a marker names."""
        return self.primary or name.startswith("func_%s_" % self.key) or name in self.functions

    def own(self, name):
        """The version's address name of a function or a label a marker names."""
        if self.primary:
            return name
        if name.startswith("func_%s_" % self.key):
            return "func_" + name.rsplit("_", 1)[1]
        if name.startswith("func_"):
            return "func_%08X" % self.functions[name]
        return "%s_%s" % (name.split("_")[0], self.addresses[name])

    @functools.cached_property
    def listing(self):
        return (paths.ASM / self.key / "text.s").read_text()

    @functools.cached_property
    def image(self):
        return elf.Elf(paths.boot_path(self.key).read_bytes())

    def function(self, name):
        """An original assembly function: its words, the calls to functions by name."""
        lines, _size = asm_func.function_lines(self.listing, self.own(name))
        words = [m.groups() for m in map(WORD.search, lines) if m]
        if self.kinds.get(name) == "remnant" and all(w[1] == "00000000" for w in words[1::2]) and name != "func_00100000":
            return self.stripped(name, words)
        address = int(self.own(name)[-8:], 16)
        label = self.names.get(name, name)
        out = ["\t.align %d" % (3 if address % 8 == 0 else 2), "\t.globl " + label, label + ":", "\t.set noreorder"]
        for i, (at, word, op, args) in enumerate(words):
            inner = self.at.get("func_" + at)
            if i and inner:
                out += ["\t.globl " + inner, inner + ":"]
            called = re.search(r"\bfunc_[0-9A-F]{8}\b", args) if op in ("j", "jal") else None
            out.append("\t%s %s" % (op, self.at.get(called.group(0), called.group(0))) if called
                       else "\t.word " + little(word))
        return "\n".join(out + ["\t.set reorder", ""])

    @staticmethod
    def stripped(name, words):
        """What makes the linker leave a remnant's bytes: it takes a function nothing uses out in steps of 8
        bytes, so one of an odd number of words leaves its last word and the one that aligns the next."""
        out = []
        for i, word in enumerate(words[::2]):
            label = "stripped_%s_%d" % (name[5:], i)
            out += ["\t.align 3", "\t.globl " + label, "\t.type %s,@function" % label, label + ":",
                    "\t.word %s,0,%s" % (JR_RA, little(word[1])), "\t.size %s,12" % label]
        return "\n".join(out) + "\n"

    def data(self, name, listing):
        """A label's data that only original assembly uses: a patch for the kernel, a jump table."""
        label = self.own(name)
        text = asm_func.rodata_source((paths.ASM / self.key / "data" / listing).read_text(), label)
        if listing.startswith("data"):
            size = int(re.search(r"\.size\t\w+, (\d+)", text).group(1))
            words = struct.unpack("<%dI" % (size // 4), self.image.read_vaddr(int(label[2:], 16), size))
            text = re.sub(r"\t\.word\t.*\n", "", text).replace(
                "\t.size", "\t.word %s\n\t.size" % ",".join("0x%08X" % w for w in words))
        return text.replace(label, self.names.get(name, name))


def table_rows(path):
    return table(path) if path.exists() else []


def little(word):
    """A listing's bytes of a word as the number they are."""
    return "0x" + word[6:8] + word[4:6] + word[2:4] + word[0:2]


def link_order(key):
    """The files linked for a version, in retail's order: the version's files.tsv by where each file's
    code starts (one with data alone, before the file its empty code starts with), then the VU section."""
    files = layout_tables.read_whole_files(paths.table(key, "files.tsv"))
    sections = ("text", "end", "rodata", "data", "bss")
    return [ROOT / f for f in sorted(files, key=lambda f: [files[f][s] or 0 for s in sections])] + [VU_SECTION]


class Build:
    def __init__(self, key):
        self.key = key
        self.out = paths.BUILD / key
        self.disc = Disc(key)
        self.defines = ["-D" + d for d in units.VERSIONS[key]["defines"]]
        self.aligns = {r[0]: r[2] for r in table_rows(paths.table(key, "link_align.tsv"))}
        self.inputs = [self.rel(p) for p in link_order(key)]     # in link order
        self.sources = [p for p in self.inputs if p != self.rel(VU_SECTION)]
        self.storage = {file: size for file, size, _why in table(paths.CONFIG / "stripped.tsv")}

    def object(self, source):
        return self.out / "obj" / (source + ".o")

    def rel(self, path):
        return path.relative_to(ROOT).as_posix()

    def unit(self, source):
        """The file with its markers, but those of functions the version does not have; what they include is
        written from the disassembly."""
        text = markers.text(ROOT / source)
        text = CODE_MARKER.sub(lambda m: m.group(0) if self.disc.has(m.group(2)) else "", text)
        asm = self.out / "asm"
        for name in ALL_CODE.findall(text):
            if self.disc.has(name) and not (self.disc.primary and re.match(r"func_[a-z]", name)):
                write_if_changed(asm / (name + ".s"), self.disc.function(name))
        for name in asm_func.included_rodata(text):
            write_if_changed(asm / (name + ".s"), self.disc.data(name, "rodata.rodata.s"))
        for name in asm_func.included_data(text):
            write_if_changed(asm / (name + ".s"), self.disc.data(name, "data.data.s"))
        path = self.out / "units" / source
        write_if_changed(path, text)
        return path

    def compile(self, source):
        unit, obj = self.unit(source), self.object(source)
        if not self.stale(obj, source):
            return None
        obj.parent.mkdir(parents=True, exist_ok=True)

        def rewrite(asm, compiled):
            asm = cc.place_remnants(asm)
            asm = INCLUDED.sub('.include "%s/asm/' % self.rel(self.out), asm)
            if source in self.aligns:
                asm = "\t.text\n\t.balign %s\n%s" % (self.aligns[source], asm)
            if source in self.storage:
                asm += "\t.section .bss\n\t.align 3\n\t.space %s\n" % self.storage[source]
            return exact_compile.correct(asm, compiled)
        try:
            compile.compile_file(unit, obj, flags=cc.flags_for(ROOT / source), release=cc.compiler_for(ROOT / source),
                            source=versions.source_file(ROOT / source), rewrite=rewrite, depfile=True,
                            defines=["-include", self.rel(cc.ASM_FUNC_H), "-DSLY1_MATCHING=" + self.key] + self.defines)
        except compile.CompileError as e:
            obj.unlink(missing_ok=True)
            return "%s: %s" % (source, e)
        return None

    @functools.cached_property
    def common(self):
        """When what every object depends on last changed: the tables and the tools."""
        files = [paths.CONFIG / "stripped.tsv", paths.table(self.key, "link_align.tsv"), ROOT / "config" / "cflags.tsv",
                 cc.OWN_CFLAGS, paths.ASM / self.key / "text.s"]
        files += [Path(__file__), Path(cc.__file__), Path(exact_compile.__file__), ROOT / "tools" / "compile.py"]
        return max(p.stat().st_mtime for p in files if p.exists())

    def stale(self, obj, source):
        depfile = obj.with_suffix(".d")
        if not obj.exists() or not depfile.exists():
            return True
        built = obj.stat().st_mtime
        deps = [Path(p) for p in depfile.read_text().replace("\\\n", " ").split(":", 1)[-1].split() if not p.endswith(":")]
        deps = [p if p.is_absolute() else ROOT / p for p in deps]
        deps += [self.out / "units" / source] + [self.out / "asm" / (n + ".s")
                                               for n in re.findall(r"\b(?:func|D|jtbl)_\w+", markers_of(self.out / "units" / source))]
        return built < self.common or any(not p.exists() or p.stat().st_mtime > built for p in deps if p.suffix != ".s" or p.exists())

    def assemble(self, name, text):
        """An object of plain assembly, its code aligned to 8 as the compiler's own objects have it."""
        src, obj = self.out / (name + ".s"), self.out / (name + ".o")
        write_if_changed(src, text)
        binutils.run([binutils.tool("as")] + binutils.AS_FLAGS + [str(src), "-o", str(obj)])
        binutils.run([binutils.tool("objcopy"), "--set-section-alignment", ".text=4", str(obj)])
        return obj

    def vu_object(self):
        """The VU section of the disc, with the names src/vu/section.vsm gives its places."""
        asm = vu.assemble(VU_SECTION.read_text(encoding="utf-8"), str(VU_SECTION), vu.version_defines(self.key))
        address_of = {n: a for a, n in self.disc.names.items()}
        start = self.disc.image.section(".vutext")["addr"]
        out = ['\t.section .vutext,"ax"', "\t.align 4", '\t.incbin "%s"' % (paths.ASSETS / self.key / "vutext.bin")]
        for name in asm.exports:
            value = int(self.disc.own(address_of[name])[2:], 16)
            out += ["\t.globl " + name, "\t.set %s, %s" % (name, ".vutext+%d" % (value - start)
                                                          if name in asm.section_labels else "%d" % value)]
        return self.assemble("vutext", "\n".join(out) + "\n")

    def link(self):
        """Links the executable: its path. The linker's own output is beside it, with .elf and .map."""
        name = versions.get(self.key)["boot"]["name"]
        built, out, image = self.out / (name + ".elf"), self.out / (name + ".map"), self.out / name
        section = self.rel(VU_SECTION)
        inputs = [self.vu_object() if s == section else self.object(s) for s in self.inputs]
        write_if_changed(self.out / "objects.txt", " ".join(self.rel(p) for p in inputs) + "\n")
        built.unlink(missing_ok=True)
        status, said = link.run(["-collect2", "-strip-unused", "-T", self.rel(SCRIPT), "-Map", self.rel(out),
                                 "-o", self.rel(built), "@" + self.rel(self.out / "objects.txt")], cwd=ROOT)
        if status or not built.exists():
            raise BuildError("the link failed (%d):\n%s" % (status, said))
        checksums.main([str(built), str(image)])
        return image

    def parts(self):
        """[(section, source file, address, size, {symbol: address})] of the last link."""
        name = versions.get(self.key)["boot"]["name"]
        sources = {self.rel(self.object(s)): s for s in self.sources}
        found = linked.read_map((self.out / (name + ".map")).read_text(errors="replace"),
                                list(sources) + [self.rel(self.out / "vutext.o")])
        return [(section, sources.get(obj), address, size, names) for section, obj, address, size, names in found]


def markers_of(path):
    return path.read_text() if path.exists() else ""


def rebuild(key, jobs=None):
    """Rebuilds the version's executable. Returns the Build, whose `link` made it, and its path."""
    if not (paths.ASM / key / "text.s").exists():
        raise BuildError("%s is missing; run python3 matching/tools/setup_asm.py --version %s"
                         % ((paths.ASM / key / "text.s").relative_to(ROOT), key))
    layout_tables.select(key)
    build = Build(key)
    with ThreadPoolExecutor(jobs or os.cpu_count() or 4) as pool:
        errors = [e for e in pool.map(build.compile, build.sources) if e]
    if errors:
        raise BuildError("\n".join(errors))
    return build, build.link()


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--version", default=versions.primary(), choices=sorted(versions.versions()))
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4)
    args = parser.parse_args(argv)
    try:
        _, image = rebuild(args.version, args.jobs)
    except (BuildError, RuntimeError) as e:
        print("error: %s" % e)
        return 1
    print("built: %s" % image.relative_to(ROOT))
    return 0


if __name__ == "__main__":
    sys.exit(main())
