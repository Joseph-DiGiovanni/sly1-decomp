# SPDX-License-Identifier: CC0-1.0
"""What the check of a match needs of the retail disc (matching/Makefile runs this).

    retail.py extract VERSION OUT               the retail executable, from a disc image in matching/baserom/
    retail.py insert VERSION FILE IN.s OUT.s    the compiler's output of a file, with retail's assembly put back
    retail.py vutext VERSION OUT.s OUT.ld       retail's VU microprograms, and the linker script with their names
    retail.py compare VERSION BUILT MAP         whether an executable is retail's: MATCH, or DIFFER and where

Two tables per version say what goes back (README.md):

- assembly.tsv: each piece of a file that is not the compiler's: its file, the function or global it comes
  before (- for the end of the file), its address and size in retail, its kind and its name. A `function` is
  one retail wrote in assembly, `data` is code for the kernel that the game copies there, and a `leftover` is
  what the linker left of a function it took out.
- names.tsv: the names of what those functions call, and of the parts of the VU microprograms.
"""

import argparse
import hashlib
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "tools"))
import delay_slots  # noqa: E402
import elf  # noqa: E402

RETAIL = {
    "us": ("SCUS_971.98", "57dc305db57932ad3f1122966cdb695d2e62a47a"),
    "eu": ("SCES_509.17", "f23240fc4a3efd463a5b3617b9250da4d5fe842c"),
}
SECTOR = 2048
RETURN = 0x03E00008     # jr $ra


def table(version, name):
    return [line.split("\t") for line in (HERE / version / name).read_text().splitlines()[1:]]


def boot_file(image, name):
    """A file of the root folder of an ISO 9660 image, or None."""
    def record(at):
        return struct.unpack_from("<I", at, 2)[0], struct.unpack_from("<I", at, 10)[0]

    with open(image, "rb") as f:
        def extent(start, size):
            f.seek(start * SECTOR)
            return f.read(size)
        volume = extent(16, SECTOR)
        if volume[1:6] != b"CD001":
            return None
        root = extent(*record(volume[156:190]))
        at = root.find(b"%c%s;1" % (len(name) + 2, name.encode()))
        return extent(*record(root[at - 32:])) if at >= 0 else None


def extract(version, out):
    name, sha1 = RETAIL[version]
    for path in sorted((HERE / "baserom").iterdir()):
        if path.is_file() and path.suffix.lower() == ".iso":
            found = boot_file(path, name)
            if found and hashlib.sha1(found).hexdigest() == sha1:
                Path(out).write_bytes(found)
                return 0
    print("error: no disc image in matching/baserom/ holds the retail %s" % name, file=sys.stderr)
    return 1


class Retail:
    def __init__(self, version):
        self.elf = elf.Elf((HERE / "build" / version / "retail.elf").read_bytes())
        self.names = {int(a, 16): name for a, kind, name in table(version, "names.tsv") if kind == "code"}

    def words(self, address, size):
        for s in self.elf.sections:
            if s["addr"] and s["addr"] <= address < s["addr"] + s["size"]:
                return struct.unpack_from("<%dI" % (size // 4), self.elf.data, s["offset"] + address - s["addr"])
        raise ValueError("0x%X is in no section" % address)

    def function(self, address, size, name):
        """An assembly function: its words, with the calls to what names.tsv names by name."""
        out = ["\t.align %d" % (2 if address % 8 else 3), "\t.globl " + name, name + ":", "\t.set noreorder"]
        for at, word in enumerate(self.words(address, size)):
            place = address + 4 * at
            if at and place in self.names:
                out += ["\t.globl " + self.names[place], self.names[place] + ":"]
            called = self.names.get((word & 0x3FFFFFF) << 2) if word >> 26 in (2, 3) else None
            out.append("\t%s %s" % ("j" if word >> 26 == 2 else "jal", called) if called else "\t.word 0x%08X" % word)
        return out + ["\t.set reorder"]

    def leftover(self, address, size):
        """What makes the linker leave a leftover's bytes. It takes a function nothing uses out in steps of 8
        bytes, so one with an odd number of words leaves its last word and the one that aligns the next."""
        out = []
        for i, word in enumerate(self.words(address, size)[::2]):
            name = "unused_%08X_%d" % (address, i)
            out += ["\t.align 3", "\t.globl " + name, "\t.type %s,@function" % name, name + ":",
                    "\t.word 0x%08X,0,0x%08X" % (RETURN, word), "\t.size %s,12" % name]
        return out

    def data(self, address, size, name):
        return ["\t.align 4", "\t.globl " + name, "\t.type %s,@object" % name, name + ":",
                *("\t.word 0x%08X" % w for w in self.words(address, size)), "\t.size %s,%d" % (name, size)]


# The directives the compiler writes ahead of a function's or a global's label.
AHEAD = re.compile(r"\s*(?:\.(?:p2align|align|globl|type|size|ent)\b.*|#.*)?$")


def insert(version, file, source, out, fill):
    retail = Retail(version)
    text = Path(source).read_text()
    lines = (delay_slots.fill(text) if fill else text).split("\n")
    pieces = {}
    for _, before, address, size, kind, name in (r for r in table(version, "assembly.tsv") if r[0] == file):
        address, size = int(address, 16), int(size)
        piece = (retail.leftover(address, size) if kind == "leftover" else
                 retail.data(address, size, name) if kind == "data" else retail.function(address, size, name))
        section = "\t.data" if kind == "data" else "\t.text"
        pieces.setdefault((before, section), []).extend(piece)
    for (before, section), piece in pieces.items():
        if before == "-":
            lines += [section] + piece
            continue
        at = next((i for i, line in enumerate(lines) if line == before + ":"), None)
        if at is None:
            raise SystemExit("error: %s has no %s to put retail's assembly before" % (file, before))
        while AHEAD.match(lines[at - 1]):
            at -= 1
        lines[at:at] = [section] + piece
    for _, align, hole in (r for r in table(version, "files.tsv") if r[0] == file):
        if align != "-":
            lines[:0] = ["\t.text", "\t.balign " + align]
        if hole != "-":
            lines += ["\t.section .bss", "\t.align 3", "\t.space " + hole]
    Path(out).write_text("\n".join(lines) + "\n")
    return 0


def vutext(version, out, script):
    retail = Retail(version)
    section = retail.elf.section(".vutext")
    names = [(int(a, 16), kind, name) for a, kind, name in table(version, "names.tsv")]
    lines = ['\t.section .vutext,"ax"', "\t.align 4"]
    for at, word in enumerate(retail.words(section["addr"], section["size"])):
        for address, kind, name in names:
            if kind == "vu data" and address == section["addr"] + 4 * at:
                lines += ["\t.globl " + name, name + ":"]
        lines.append("\t.word 0x%08X" % word)
    end = section["addr"] + section["size"]
    lines += [line for address, kind, name in names if kind == "vu data" and address == end
              for line in ("\t.globl " + name, name + ":")]
    Path(out).write_text("\n".join(lines) + "\n")
    # A program's name is its address in the VU's memory.
    Path(script).write_text((HERE.parent / "link" / "sly1.ld").read_text() + "".join(
        "%s = 0x%X;\n" % (name, address) for address, kind, name in names if kind == "vu program"))
    return 0


def loaded(data):
    """(entry, address, bytes, size in memory) of an executable's one load segment."""
    entry, headers = struct.unpack_from("<II", data, 0x18)
    count, = struct.unpack_from("<H", data, 0x2C)
    segments = [struct.unpack_from("<IIIIII", data, headers + 32 * i) for i in range(count)]
    (_, offset, address, _, size, memory), = [s for s in segments if s[0] == 1]
    return entry, address, data[offset:offset + size], memory


def compare(version, built, link_map):
    name, sha1 = RETAIL[version]
    ours, theirs = (loaded(Path(p).read_bytes()) for p in (built, HERE / "build" / version / "retail.elf"))
    if ours == theirs:
        print("MATCH: all %d bytes the console loads are those of the retail %s (sha1 %s)" % (len(ours[2]), name, sha1))
        return 0
    if ours[2] != theirs[2]:
        at = next((i for i, (a, b) in enumerate(zip(ours[2], theirs[2])) if a != b), min(len(ours[2]), len(theirs[2])))
        address = ours[1] + at
        near = [(int(m[1], 16), m[2]) for m in re.finditer(r"^([0-9a-f]{8}) [0-9a-f]{8} +0 +(\S+)\s*$",
                                                          Path(link_map).read_text(errors="replace"), re.M)]
        print("DIFFER: first at 0x%08X, in %s" % (address, max((n for n in near if n[0] <= address), default=(0, "?"))[1]))
    else:
        print("DIFFER: the entry, the address or the size in memory")
    return 1


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    commands = parser.add_subparsers(dest="command", required=True)
    for command, arguments in (("extract", ["out"]), ("insert", ["file", "source", "out"]),
                               ("vutext", ["out", "script"]), ("compare", ["built", "map"])):
        p = commands.add_parser(command)
        for a in ["version"] + arguments:
            p.add_argument(a, choices=sorted(RETAIL) if a == "version" else None)
        if command == "insert":
            p.add_argument("--fill-delay-slots", action="store_true")
    a = parser.parse_args()
    return {"extract": lambda: extract(a.version, a.out),
            "insert": lambda: insert(a.version, a.file, a.source, a.out, a.fill_delay_slots),
            "vutext": lambda: vutext(a.version, a.out, a.script),
            "compare": lambda: compare(a.version, a.built, a.map)}[a.command]()


if __name__ == "__main__":
    sys.exit(main())
