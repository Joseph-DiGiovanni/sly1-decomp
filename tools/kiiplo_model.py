# SPDX-License-Identifier: CC0-1.0
"""Turn the kiiplo's mesh, a glTF binary, into the tables src/custom/kiiplo_model.cpp holds.

    python3 tools/kiiplo_model.py                       # art/kiiplo.glb -> src/custom/kiiplo_model.cpp
    python3 tools/kiiplo_model.py --check               # the tables are what the mesh gives
    python3 tools/kiiplo_model.py -i OTHER.glb          # another mesh

The mesh stands upright in meters: +Y along the shaft, +X to the side the hook bends to, and the
origin where the level's cane has it: Sly's fist closes on the shaft from 11 to 35 cm above it, and the
point he hangs by, 107.6 cm above, must lie in the hook. One game unit is a centimeter. The mesh needs positions, normals and one triangle
list; its material is not read, as the game colors the kiiplo by the palettes below.

The triangles become strips of at most STRIP_REFS vertices, what a batch of VU1 has room for, and
the edges between faces that are not flat with each other become the ink outlines' edges. A vertex's
texture coordinate is how much its normal faces SHEEN, so the palettes, which run from the side
turned away to the side facing it, look like a polished metal.
"""
import argparse
import json
import math
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MESH = ROOT / "art" / "kiiplo.glb"
OUT = ROOT / "src" / "custom" / "kiiplo_model.cpp"

UNITS_PER_METER = 100.0
STRIP_REFS = 84             # the most vertices a lit strip of the game's levels has is 85
OUTLINE_VERTICES = 150      # a level's outline has up to 194 vertices and 255 edges, 439 together
OUTLINE_EDGES = 220
FLAT_COSINE = math.cos(math.radians(4.0))   # faces closer than this to one plane share no edge
STRIP_START = 0x80          # VertexRefs::flags, with VERTEX_REF_NO_TINT
NO_TINT = 0x7F

SHEEN = (0.25, 0.55, 0.80)  # along the shaft, toward the hook's side, across the hook
# The metal's brightness from the side facing away to the side facing SHEEN, and the color each of
# a lit material's three palettes multiplies: in shade, in light, and what colored lights add.
RAMP = (.42, .45, .50, .56, .63, .70, .62, .55, .60, .72, .84, .93, 1.0, 1.0, .95, .88)
PALETTES = ((172, 202, 222), (238, 242, 250), (175, 175, 175))
ALPHA_OPAQUE = 0x80
IMAGE_WIDTH, IMAGE_HEIGHT = 32, 16


def read_glb(path):
    """(positions, normals, triangles) of the first primitive of a glTF binary."""
    data = Path(path).read_bytes()
    if data[:4] != b"glTF":
        raise SystemExit("%s is not a glTF binary" % path)
    length = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + length])
    blob = data[28 + length:]
    primitive = doc["meshes"][0]["primitives"][0]

    def accessor(index):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        size = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        code = {5123: "H", 5125: "I", 5126: "f"}[a["componentType"]]
        start = view.get("byteOffset", 0) + a.get("byteOffset", 0)
        stride = view.get("byteStride") or struct.calcsize(code) * size
        return [struct.unpack_from("<%d%s" % (size, code), blob, start + i * stride) for i in range(a["count"])]

    index = [i[0] for i in accessor(primitive["indices"])]
    triangles = [tuple(index[i:i + 3]) for i in range(0, len(index), 3)]
    return accessor(primitive["attributes"]["POSITION"]), accessor(primitive["attributes"]["NORMAL"]), triangles


def to_game(v, scale=1.0):
    """The cane's frame in the game: x along the shaft, y toward the hook's side."""
    return (v[1] * scale, v[0] * scale, -v[2] * scale)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(v):
    n = math.sqrt(dot(v, v))
    return tuple(x / n for x in v)


def sphere(points):
    """A bounding sphere: the box's center and the farthest point from it."""
    center = tuple((min(p[k] for p in points) + max(p[k] for p in points)) / 2 for k in range(3))
    return center, max(math.dist(center, p) for p in points)


def strips_of(triangles):
    """The triangles as strips of vertex indices, each grown greedily both ways from a triangle
    with few neighbors left."""
    by_edge = {}
    for t, tri in enumerate(triangles):
        for i in range(3):
            by_edge.setdefault(frozenset((tri[i], tri[(i + 1) % 3])), []).append(t)
    left = set(range(len(triangles)))

    def grow(strip, used):
        while True:
            edge = frozenset(strip[-2:])
            for t in by_edge[edge]:
                if t in left and t not in used:
                    used.add(t)
                    strip.append(next(v for v in triangles[t] if v not in edge))
                    break
            else:
                return

    def neighbors(t):
        tri = triangles[t]
        return sum(o in left and o != t for i in range(3) for o in by_edge[frozenset((tri[i], tri[(i + 1) % 3]))])

    strips = []
    while left:
        best = None
        fewest = sorted(left, key=lambda t: (neighbors(t), t))[:6]
        for t in fewest:
            a, b, c = triangles[t]
            for start in ((a, b, c), (b, c, a), (c, a, b)):
                used, strip = {t}, list(start)
                grow(strip, used)
                strip.reverse()
                grow(strip, used)
                if best is None or len(strip) > len(best[0]):
                    best = strip, used
        strips.append(best[0])
        left -= best[1]
    return strips


def batches_of(strips):
    """The strips packed into batches of STRIP_REFS vertices, long ones cut where a batch is full."""
    batches, room = [[]], STRIP_REFS
    for strip in sorted(strips, key=len, reverse=True):
        while strip:
            if room < min(len(strip), 8):
                batches.append([])
                room = STRIP_REFS
            piece = strip[:room]
            batches[-1].append(piece)
            room -= len(piece)
            strip = strip[len(piece) - 2:] if len(piece) < len(strip) else []
    return batches


def index_in(table, value):
    if value not in table:
        table.append(value)
    return table.index(value)


def outlines_of(positions, triangles):
    """The ink outlines: (positions, edges). An edge is (far, end, end, far): the two ends of the
    edge between the corners across it of its two faces."""
    faces = {}
    for tri in triangles:
        n = unit(cross(sub(positions[tri[1]], positions[tri[0]]), sub(positions[tri[2]], positions[tri[0]])))
        for i in range(3):
            a, b, far = (positions[tri[(i + k) % 3]] for k in range(3))
            faces.setdefault(frozenset((a, b)), []).append((a, b, far, n))
    edges = []
    for sides in faces.values():
        if len(sides) != 2:
            raise SystemExit("the mesh is not closed: an edge has %d faces" % len(sides))
        (a, b, near, n0), (_, _, far, n1) = sides
        if dot(n0, n1) < FLAT_COSINE:
            edges.append((near, a, b, far))
    edges.sort(key=lambda e: e[1][0] + e[2][0] + (1000 if e[1][0] < 0 and e[2][0] < 0 else 0))
    outlines = []
    table, out = [], []
    for edge in edges:
        new = sum(p not in table for p in set(edge))
        if len(table) + new > OUTLINE_VERTICES or len(out) == OUTLINE_EDGES:
            outlines.append((table, out))
            table, out = [], []
        out.append(tuple(index_in(table, p) for p in edge))
    outlines.append((table, out))
    return outlines


def number(x):
    text = "%.4f" % x
    return ("0.0" if float(text) == 0 else text.rstrip("0") + ("0" if text.rstrip("0").endswith(".") else "")) + "f"


def table(kind, name, rows, per_line, count=None):
    out = ["static const %s %s[%s] = {" % (kind, name, len(rows) if count is None else count)]
    for i in range(0, len(rows), per_line):
        out.append("    " + ", ".join("{ %s }" % ", ".join(r) for r in rows[i:i + per_line]) + ",")
    return out + ["};"]


def generate(path):
    source_positions, source_normals, triangles = read_glb(path)
    positions = [tuple(round(x, 4) for x in to_game(p, UNITS_PER_METER)) for p in source_positions]
    normals = [tuple(round(x, 4) for x in unit(to_game(n))) for n in source_normals]
    sheen = unit(SHEEN)
    coords = [(round(0.5 + 0.47 * dot(n, sheen), 4), 0.5) for n in normals]
    center, radius = sphere(positions)

    lines = ["// SPDX-License-Identifier: CC0-1.0",
             "// The mesh of Sly's kiiplo, and the image and palettes that make it silver.",
             "// Generated by tools/kiiplo_model.py from art/kiiplo.glb; do not edit.",
             '#include "common.h"', '#include "kiiplo.h"', '#include "shapes.h"', '#include "placed_model_parts.h"',
             ""]
    batches = batches_of(strips_of(triangles))
    strips = []
    drawn = 0
    for b, batch in enumerate(batches):
        p, n, uv, refs = [], [], [], []
        for strip in batch:
            for i, v in enumerate(strip):
                refs.append((index_in(p, positions[v]), index_in(n, normals[v]), index_in(uv, coords[v]),
                             NO_TINT | (STRIP_START if i < 2 else 0)))
            drawn += len(strip) - 2
        c, r = sphere([positions[v] for strip in batch for v in strip])
        lines += table("Vec3", "s_positions%d" % b, [[number(x) for x in q] for q in p], 3)
        lines += table("Vec3", "s_normals%d" % b, [[number(x) for x in q] for q in n], 3)
        lines += table("MeshUv", "s_coords%d" % b, [[number(x) for x in q] for q in uv], 5)
        lines += table("VertexRefs", "s_refs%d" % b, [[str(x) for x in q] for q in refs], 5) + [""]
        strips.append("    { { %s }, %s, %d, %d, %d, %d, s_positions%d, s_normals%d, s_coords%d, s_refs%d }," % (
            ", ".join(number(x) for x in c), number(r), len(p), len(n), len(uv), len(refs), b, b, b, b))
    if drawn != len(triangles):
        raise SystemExit("the strips draw %d triangles of %d" % (drawn, len(triangles)))

    outlines = []
    for o, (p, edges) in enumerate(outlines_of(positions, triangles)):
        lines += table("Vec3", "s_outlinePositions%d" % o, [[number(x) for x in q] for q in p], 3)
        lines += table("KiiploOutlineEdge", "s_outlineEdges%d" % o, [[str(x) for x in e] for e in edges], 5) + [""]
        outlines.append("    { %d, %d, s_outlinePositions%d, s_outlineEdges%d }," % (len(p), len(edges), o, o))
    lines += ["extern const KiiploStrip g_kiiploStrips[] = {"] + strips + ["};",
              "extern const s32 g_kiiploStripCount = %d;" % len(strips), "",
              "extern const KiiploOutline g_kiiploOutlines[] = {"] + outlines + ["};",
              "extern const s32 g_kiiploOutlineCount = %d;" % len(outlines), "",
              "// The bounding sphere of the whole mesh.",
              "extern const Vec3 g_kiiploCenter = { %s };" % ", ".join(number(x) for x in center),
              "extern const f32 g_kiiploRadius = %s;" % number(radius), ""]

    # A column of the image for each palette color, twice as wide: 4-bit texels, the low nibble first.
    row = []
    for word in range(0, IMAGE_WIDTH, 8):
        row.append(sum(((word + x) * 16 // IMAGE_WIDTH) << (4 * x) for x in range(8)))
    lines += ["// The image, %d by %d 4-bit texels: the palettes' colors in order, from left to right." % (IMAGE_WIDTH, IMAGE_HEIGHT),
              "u32 g_kiiploImagePixels[%d] __attribute__((aligned(16))) = {" % (len(row) * IMAGE_HEIGHT)]
    lines += ["    " + ", ".join("0x%08X" % w for w in row) + ","] * IMAGE_HEIGHT + ["};", ""]
    lines += ["// Its palettes as a lit material draws them: in shade, in light, and what colored lights add.",
              "u32 g_kiiploPalettes[%d][%d] __attribute__((aligned(16))) = {" % (len(PALETTES), len(RAMP))]
    for color in PALETTES:
        words = ["0x%08X" % (round(color[0] * k) | round(color[1] * k) << 8 | round(color[2] * k) << 16 | ALPHA_OPAQUE << 24) for k in RAMP]
        lines += ["    {"] + ["        " + ", ".join(words[i:i + 8]) + "," for i in range(0, len(words), 8)] + ["    },"]
    lines += ["};"]
    summary = "%d triangles in %d batches (%s vertices), %d outlines (%s edges)" % (
        len(triangles), len(batches), "+".join(str(sum(map(len, b))) for b in batches), len(outlines),
        "+".join(str(len(e)) for _, e in outlines_of(positions, triangles)))
    return "\n".join(lines) + "\n", summary


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("-i", "--input", type=Path, default=MESH)
    ap.add_argument("-o", "--output", type=Path, default=OUT)
    ap.add_argument("--check", action="store_true", help="write nothing; fail when the output is not what the mesh gives")
    args = ap.parse_args()
    text, summary = generate(args.input)
    if args.check:
        same = args.output.exists() and args.output.read_text() == text
        print("ok: " + summary if same else "error: %s is not what %s gives; run tools/kiiplo_model.py" % (args.output, args.input))
        return 0 if same else 1
    args.output.write_text(text)
    print("wrote %s: %s" % (args.output, summary))
    return 0


if __name__ == "__main__":
    sys.exit(main())
