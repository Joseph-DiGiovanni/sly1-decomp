# SPDX-License-Identifier: CC0-1.0
"""Writes the report ByteMatch shows (https://bytematch.dev/OpenThievius/sly1-decomp) for a matched build.

    python3 matching/report.py VERSION BUILT.elf MAP OUT

The report is in objdiff's format. The whole executable matches or none of it does, so every measure is 100%;
what the report adds is each function's file, address, size and name. A function goes by its address
(func_00100008), with its name in the source beside it.
"""

import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), str(HERE.parent / "tools")]
import elf  # noqa: E402
import retail  # noqa: E402

CATEGORIES = {"game": "Game code", "lib": "Libraries", "data": "Data"}
DATA = (".vutext", ".rodata", ".data", ".gcc_except_table")
OBJECT = re.compile(r"^([0-9a-f]{8}) ([0-9a-f]{8}) +[0-9a-f]+ +\S*\\build\\(?:\w+\\)?(?:us|eu)\\(\S+)\.o\s*$", re.M)


def measures(code, data, functions, units):
    out = {"fuzzy_match_percent": 100.0}
    for what, count in (("code", str(code)), ("data", str(data)), ("functions", functions)):
        out.update({"total_" + what: count, "matched_" + what: count, "matched_%s_percent" % what: 100.0})
    for what, count in (("code", code), ("data", data)):
        out.update({"complete_" + what: str(count), "complete_%s_percent" % what: 100.0})
    return {**out, "total_units": units, "complete_units": units}


def source_name(symbol):
    """A function's name without what the compiler adds for its arguments."""
    return symbol[:symbol.find("__", 1)] if symbol.find("__", 1) > 0 else symbol


def report(version, built, link_map):
    code = [(s["value"], s["size"], source_name(s["name"])) for s in built.symbols
            if s["type"] == elf.STT_FUNC and s["size"] and s["shndx"]]
    code += [(int(address, 16), int(size), None if kind == "leftover" else name)
             for _, _, address, size, kind, name in retail.table(version, "assembly.tsv") if kind != "data"]
    code = sorted({address: (address, size, name) for address, size, name in code}.values())
    files = sorted((int(m[1], 16), m[3].replace("\\", "/")) for m in OBJECT.finditer(link_map[:link_map.index(" .vutext")])
                   if int(m[2], 16))
    units = []
    for (start, file), (end, _) in zip(files, files[1:] + [(built.section(".vutext")["addr"], None)]):
        members = [f for f in code if start <= f[0] < end]
        category = "game" if file.startswith("src/game/") else "lib"
        units.append((category, sum(f[1] for f in members), 0, len(members), {
            "name": "%s/%s" % (category, Path(file).stem),
            "functions": [{"name": "func_%08X" % address, "size": str(size), "fuzzy_match_percent": 100.0,
                           "address": str(address - members[0][0]),
                           "metadata": {"virtual_address": str(address), **({"demangled_name": name} if name else {})}}
                          for address, size, name in members],
            "metadata": {"complete": True, "progress_categories": [category],
                         **({"source_path": file} if file.startswith("src/") else {})}}))
    units += [("data", 0, built.section(name)["size"], 0, {
        "name": "data/" + name[1:], "metadata": {"complete": True, "progress_categories": ["data"]}}) for name in DATA]

    def total(rows):
        return measures(*(sum(r[i] for r in rows) for i in (1, 2, 3)), len(rows))
    return {"measures": total(units), "units": [{**u[4], "measures": total([u])} for u in units], "version": 2,
            "categories": [{"id": c, "name": name, "measures": total([u for u in units if u[0] == c])}
                           for c, name in CATEGORIES.items()]}


if __name__ == "__main__":
    _, key, executable, map_path, out = sys.argv
    made = report(key, elf.Elf(Path(executable).read_bytes()), Path(map_path).read_text(errors="replace"))
    Path(out).write_text(json.dumps(made, indent=1) + "\n")
