# SPDX-License-Identifier: CC0-1.0
"""Build a version's executable and check that it is retail's, byte for byte.

    python3 matching/tools/verify.py [--version us] [-j N]

Rebuilds it (matching/tools/rebuild.py) and compares the program, all that the console loads, with your
retail one (matching/config/versions.json): the entry, the program header and the whole loaded segment.
It ends with one line:

    MATCH: matching/build/us/SCUS_971.98 sha1 57dc305db57932ad3f1122966cdb695d2e62a47a with N functions from C and M sections of their data

or DIFFER, with the first differing address and what lies there, and exits with 1. The sha1 is the retail
file's. After the program that file holds what the console does not load: the sections Sony's VU assembler
left (.DVP.overlay) and the section table. Nothing here makes those, so on a match the file is completed
with your disc's.

Before building, it checks that each file's assembly markers agree with
matching/layout/us/original_asm.tsv. On MATCH it checks that every file lies where
matching/layout/<version>/files.tsv says, and records the C's globals
(matching/config/<version>/c_data.tsv) and the padding between them
(matching/config/<version>/padding.tsv), which matching/tools/progress.py counts as matched data.
"""

import argparse
import hashlib
import os
import struct
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[2] / "tools")]
import paths  # noqa: E402
import asm_func  # noqa: E402
import rebuild  # noqa: E402
import classify_asm  # noqa: E402
import elf  # noqa: E402
import layout_tables  # noqa: E402
import markers  # noqa: E402
import versions  # noqa: E402

ROOT = versions.ROOT


def included_asm():
    """The functions the whole files (matching/layout/us/files.tsv) include with INCLUDE_ASM."""
    names = set()
    for line in (paths.table("us", "files.tsv")).read_text().splitlines()[1:]:
        names |= set(asm_func.included(markers.text(ROOT / line.split("\t")[0])))
    return names


EXPECTED_MARKER = {"handwritten": "ASM_FUNC", "inline": "INCLUDE_ASM", "remnant": "LINKER_REMNANT"}


def marker_errors(files=None, table=None):
    """The inclusions of the whole files whose marker disagrees with matching/layout/us/original_asm.tsv:
    ASM_FUNC for hand-written assembly, LINKER_REMNANT for a linker's leftover, INCLUDE_ASM for a
    function still to match (matching/include/asm_func.h)."""
    table = classify_asm.read_table() if table is None else table
    if files is None:
        files = [(line.split("\t")[0], markers.text(ROOT / line.split("\t")[0]))
                 for line in (paths.table("us", "files.tsv")).read_text().splitlines()[1:]]
    errors = []
    for path, text in files:
        for marker, name in asm_func.markers(text):
            want = EXPECTED_MARKER.get(table.get(name), "INCLUDE_ASM")
            if marker.replace("_AFTER_INIT", "") != want:
                errors.append("%s: %s(%s) should be %s(%s) (matching/layout/us/original_asm.tsv)"
                              % (path, marker, name, want, name))
    return errors


DATA = {".rodata": "rodata", ".data": "data", ".bss": "bss", ".gcc_except_table": "except"}


def own_parts(key, parts):
    """[(section, source, address, size)] of what each C file itself makes of the data sections: without the
    labels it includes from the disassembly, and from its own first byte where one of those is ahead of it."""
    out, listings, disc = [], {}, rebuild.Disc(key)
    for section, source, address, size, _names in parts:
        if source is None or section not in DATA or not size:
            continue
        if section in (".rodata", ".data"):
            text = markers.text(ROOT / source)
            included = asm_func.included_rodata(text) if section == ".rodata" else asm_func.included_data(text)
            if included:
                listing = "%s.%s.s" % (section[1:], section[1:])
                if listing not in listings:
                    listings[listing] = (paths.ASM / key / "data" / listing).read_text()
                labels = sorted((int(disc.own(label)[-8:], 16), asm_func.label_size(listings[listing], disc.own(label)))
                                for label in included)
                size -= sum(length for _at, length in labels)
                for at, length in labels:
                    if at == address:
                        address += length
        if size:
            out.append((section, source, address, size))
    return out


def write_c_data(key, parts):
    """matching/config/<key>/c_data.tsv: the part of each data section every C file makes, in a build that
    printed MATCH (matching/tools/progress.py counts their bytes as matched data). Returns their number."""
    rows = sorted((address, "D_%08X\t%08X\t%d\t%s\t%s" % (address, address, size, section, source))
                  for section, source, address, size in parts)
    path = paths.table(key, "c_data.tsv")
    rebuild.write_if_changed(path, "\n".join(["name\taddress\tsize\tsection\tsource"] + [r for _a, r in rows]) + "\n")
    return len(rows)


def layout_errors(key, code, parts):
    """Where the files' parts of the link are not where matching/layout/<key>/files.tsv has them: `code` is
    {file: address of its functions}, `parts` own_parts'."""
    files, seen, errors = layout_tables.read_whole_files(paths.table(key, "files.tsv")), {}, []
    for source, address in code.items():
        seen.setdefault(source, {})["text"] = address
    for section, source, address, _size in parts:
        seen.setdefault(source, {})[DATA[section]] = address
    for source in sorted(set(files) | set(seen)):
        row, got = files.get(source), seen.get(source, {})
        if row is None:
            errors.append("%s has no row" % source)
            continue
        for column in ["text"] + list(DATA.values()):
            # A file of data alone has the place in the code where it would stand.
            if row[column] != got.get(column) and not (column == "text" and column not in got):
                errors.append("%s: %s at %s, the table says %s" % (
                    source, column, *("0x%08X" % a if a is not None else "none" for a in (got.get(column), row[column]))))
    return errors


def program(image):
    """(what identifies the program in an executable's header, its loaded segment's file offset, address and
    bytes)."""
    phoff, = struct.unpack_from("<I", image, 0x1C)
    header = struct.unpack_from("<8I", image, phoff)
    _type, offset, address, _paddr, size, _memsz, _flags, _align = header
    return (image[:0x20], image[0x24:0x2E], header), offset, address, image[offset:offset + size]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--version", default=versions.primary(), choices=sorted(versions.versions()))
    parser.add_argument("-j", "--jobs", type=int, default=os.cpu_count() or 4)
    args = parser.parse_args(argv)

    key = args.version
    if key == versions.primary():
        errors = marker_errors()
        if errors:
            print("\n".join("error: " + e for e in errors))
            return 1
    try:
        build, path = rebuild.rebuild(key, args.jobs)
    except (rebuild.BuildError, RuntimeError) as e:
        print("error: %s" % e)
        return 1

    retail = paths.boot_path(key).read_bytes()
    ours, theirs = program(path.read_bytes()), program(retail)
    parts, rel = build.parts(), path.relative_to(ROOT)
    if ours != theirs:
        _header, _offset, address, code = ours
        at = next((i for i, (a, b) in enumerate(zip(code, theirs[3])) if a != b), None)
        if at is None:
            print("DIFFER: %s: the program's header or size (%d bytes against %d)" % (rel, len(code), len(theirs[3])))
        else:
            at = (address + at) & -4
            print("DIFFER: %s: first at 0x%08X, %s; %d of %d words" % (rel, at, place(parts, at), sum(
                code[i:i + 4] != theirs[3][i:i + 4] for i in range(0, max(len(code), len(theirs[3])), 4)), len(theirs[3]) // 4))
        return 1
    # The rest of the file is the disc's (above).
    offset, code = ours[1], ours[3]
    path.write_bytes(retail[:offset] + code + retail[offset + len(code):])
    sha1 = hashlib.sha1(path.read_bytes()).hexdigest()
    if sha1 != versions.get(key)["boot"]["sha1"]:
        print("error: %s is not the retail file: sha1 %s" % (paths.boot_path(key).relative_to(ROOT), sha1))
        return 1
    own = own_parts(key, parts)
    code = {source: address for section, source, address, size, _names in parts if section == ".text" and source and size}
    errors = layout_errors(key, code, own)
    if errors:
        print("\n".join("error: matching/layout/%s/files.tsv: %s" % (key, e) for e in errors))
        return 1
    data = write_c_data(key, own)
    import padding
    padding.write(key)  # the alignment padding between that data (matching/config/<key>/padding.tsv)
    import progress
    done = progress.exact_c(key)
    print("MATCH: %s sha1 %s with %d functions from C and %d sections of their data" % (rel, sha1, len(done), data))
    return 0


def place(parts, address):
    """What the link has at an address: the file, and the symbol at or before it."""
    for _section, source, start, size, names in parts:
        if start <= address < start + size:
            name = max(((a, n) for n, a in names.items() if a <= address), default=None)
            return "%s%s" % (source or "no file of src/", " (%s+0x%X)" % (name[1], address - name[0]) if name else "")
    return "between files"


if __name__ == "__main__":
    sys.exit(main())
