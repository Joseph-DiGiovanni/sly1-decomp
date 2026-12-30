# SPDX-License-Identifier: CC0-1.0
"""The disassembly splat wrote (matching/asm/<version>/), cut into its functions and labels."""

import re
import sys
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[2] / "tools")]
import paths  # noqa: E402

ALIGN = re.compile(r"^\s*\.align\s+(\d+)", re.M)


class ListingError(Exception):
    pass


def split_text(key):
    """The header lines of matching/asm/<key>/text.s and {function: its lines}, in address order."""
    lines = (paths.ASM / key / "text.s").read_text().splitlines()
    starts = [i for i, l in enumerate(lines) if l.startswith("nonmatching ")]
    if not starts:
        raise ListingError("matching/asm/%s/text.s has no functions" % key)

    def back(i):
        # A function's own preamble: the alignment and the comment just above it.
        while i > 0 and (lines[i - 1].startswith((".align", "/* Handwritten")) or not lines[i - 1].strip()):
            i -= 1
        return i

    cuts = [back(i) for i in starts]
    header = lines[:cuts[0]]
    chunks = {}
    for n, cut in enumerate(cuts):
        name = lines[starts[n]].split()[1].rstrip(",")
        chunks[name] = lines[cut:cuts[n + 1] if n + 1 < len(cuts) else len(lines)]
    return header, chunks


def split_data(key, kind="data"):
    """The header lines of matching/asm/<key>/data/<kind>.<kind>.s and [(label, address, its lines)]
    in order."""
    lines = (paths.ASM / key / "data" / ("%s.%s.s" % (kind, kind))).read_text().splitlines()
    starts = [i for i, l in enumerate(lines) if l.startswith("nonmatching ")]
    if not starts:
        raise ListingError("matching/asm/%s/data/%s.%s.s has no labels" % (key, kind, kind))
    header = lines[:starts[0]]
    chunks = []
    for n, i in enumerate(starts):
        name = lines[i].split()[1].rstrip(",")  # D_XXXXXXXX, or a jump table's jtbl_XXXXXXXX
        chunks.append([name, int(name.rsplit("_", 1)[1], 16), lines[i:starts[n + 1] if n + 1 < len(starts) else len(lines)]])
    # An .align between two labels aligns the next one: it goes with it.
    for prev, nxt in zip(chunks, chunks[1:]):
        body = prev[2]
        while body and (not body[-1].strip() or ALIGN.match(body[-1])):
            line = body.pop()
            if line.strip():
                nxt[2].insert(0, line)
    return header, [tuple(c) for c in chunks]
