# SPDX-License-Identifier: CC0-1.0
"""An executable ps2ld linked, with what it does not write itself: where each object's sections and
symbols are, and the relocations.

ps2ld keeps no relocations and names no file for a symbol. Its map (-Map) gives the address and the size of
each object's part of a section, and the symbols it kept there. With the objects that is enough: a place of
an object's section moves with the function that holds it, since -strip-unused takes whole functions out, and
the places of a function that is gone are gone.
"""

import bisect
import re
from pathlib import Path, PureWindowsPath

import elf

ROW = re.compile(r"^([0-9a-f]{8}) ([0-9a-f]{8})\s+([0-9a-f]+)( +)(\S.*?)\s*$")
SECTIONS = (".text", ".vutext", ".rodata", ".data", ".gcc_except_table", ".sbss", ".bss")
SHN_ABS, SHN_COMMON = 0xFFF1, 0xFFF2


class LinkError(Exception):
    pass


def read_map(text, objects):
    """[(section, object, address, size, {symbol: address})] of a map, in its order. `objects` are the paths
    the linker was given, relative to the folder it ran in."""
    by_tail = {str(PureWindowsPath(o)).lower(): o for o in objects}
    parts, section, part = [], None, None
    for line in text.splitlines():
        m = ROW.match(line)
        if not m:
            continue
        address, size, name = int(m.group(1), 16), int(m.group(2), 16), m.group(5)
        if name.endswith(".o"):
            path = name.lower()
            tail = next((t for t in (path[i:] for i in [0] + [k + 1 for k, c in enumerate(path) if c == "\\"])
                         if t in by_tail), None)
            if tail is None:
                raise LinkError("the map names an object the link was not given: %s" % name)
            part = (section, by_tail[tail], address, size, {})
            parts.append(part)
        elif name.startswith(".") and name in SECTIONS + (".scommon",):
            section, part = name, None
        elif name == "COMMON":
            part = None
        elif part is not None:
            part[4][name] = address
    return parts


class Linked:
    """The executable, its symbols by object, and its relocations with absolute places. It reads like
    elf.Elf: data, sections, section(), symbols, relocations(). `objects` gives each object's file by the name
    the map has for it (read_map)."""

    def __init__(self, path, map_path, objects, root):
        self.image = elf.Elf(Path(path).read_bytes())
        self.data, self.sections, self.section = self.image.data, self.image.sections, self.image.section
        self.parts = read_map(Path(map_path).read_text(errors="replace"), objects)
        self.globals = {s["name"]: s for s in self.image.symbols if s["name"] and s["bind"] == 1}
        self.symbols, self._relocations = [], {}
        self.stripped = []      # (object, function) the linker left out
        placed = {}
        for section, obj, address, size, names in self.parts:
            placed.setdefault(obj, {}).setdefault(section, (address, size, names))
        for obj in objects:
            if obj in placed:      # else nothing of it is left
                self._add(obj, elf.Elf((Path(root) / objects[obj]).read_bytes()), placed[obj])
        # What the linker or its script defines, in no object.
        have = {s["name"] for s in self.symbols if s["bind"] == 1}
        self.symbols += [s for n, s in self.globals.items() if n not in have]

    def _add(self, obj, file, placed):
        self.symbols.append({"name": Path(obj).name, "value": 0, "size": 0, "type": 4, "bind": 0, "shndx": SHN_ABS})
        moves = {}      # section index -> function of an offset: its address, or None
        for s in file.sections:
            if s["name"] in placed and s["type"] != elf.SHT_REL:
                moves[s["index"]] = self._mover(obj, file, s, *placed[s["name"]])
        symbols = []
        for s in file.symbols:
            out = dict(s)
            if s["bind"] == 1 and s["name"] in self.globals:
                linked = self.globals[s["name"]]
                out.update(value=linked["value"], elsewhere=not s["shndx"])
                if s["shndx"] in (0, SHN_COMMON):
                    out.update(shndx=linked["shndx"])
            elif s["shndx"] in moves:
                address = moves[s["shndx"]](s["value"])
                out.update(value=address, gone=address is None)
            symbols.append(out)
        # Of a global several objects name, the one that defines it.
        self.symbols += [s for s in symbols if s["name"] and s["shndx"] and s["type"] != 4
                         and not s.get("gone") and not s.get("elsewhere")]
        for rel in file.sections:
            if rel["type"] != elf.SHT_REL or rel["info"] not in moves:
                continue
            name, move = file.sections[rel["info"]]["name"], moves[rel["info"]]
            out = self._relocations.setdefault(name, [])
            for i in range(rel["size"] // 8):
                offset = int.from_bytes(file.data[rel["offset"] + i * 8:rel["offset"] + i * 8 + 4], "little")
                info = int.from_bytes(file.data[rel["offset"] + i * 8 + 4:rel["offset"] + i * 8 + 8], "little")
                address = move(offset)
                if address is not None:
                    out.append((address, info & 0xFF, symbols[info >> 8]))

    def _mover(self, obj, file, section, address, size, names):
        if size == section["size"]:
            return lambda offset: address + offset
        if section["name"] != ".text":
            raise LinkError("%s: %s has 0x%X bytes, 0x%X in the link" % (obj, section["name"], section["size"], size))
        functions = sorted((s["value"], s["name"]) for s in file.symbols
                           if s["shndx"] == section["index"] and s["type"] == elf.STT_FUNC and s["size"])
        starts = [f[0] for f in functions]
        kept = [names.get(f[1]) for f in functions]
        self.stripped += [(obj, f[1]) for f, a in zip(functions, kept) if a is None]

        def move(offset):
            i = bisect.bisect_right(starts, offset) - 1
            if i < 0:
                return address + offset
            return None if kept[i] is None else kept[i] + offset - starts[i]
        return move

    def relocations(self, section):
        return self._relocations.get(section, [])
