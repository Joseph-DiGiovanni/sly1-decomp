# SPDX-License-Identifier: CC0-1.0
"""The declarations of the source's functions and globals, checked against their definitions.

    python3 tools/headers.py check     # every declaration agrees with its definition (CI)
    python3 tools/headers.py left      # the definitions no header declares, each with the reason

A header of include/ declares what a source file defines for others: the prototype of every free
function and an `extern` declaration of every global (a `g_` name at file scope, not static), each
once, spelled as in the definition. `check` reads the C and C++ files of src/ and the headers as
each version compiles them (tools/units.py) and reports

- a definition no header declares, with the line to add, or one declared twice;
- a declaration whose types, parameter names or linkage are not the definition's;
- a prototype or an `extern` of a header that nothing defines;
- a source file that writes a declaration a header has.

What only one version defines is declared under the version's macro. A definition whose type the
source file defines itself cannot be declared outside it, and a few others stay out of the headers
for the reason UNDECLARED gives.
"""

import argparse
import collections
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import units  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
KEYWORDS = set("""auto bool break case char class const continue default delete do double else enum
extern float for goto if inline int long new operator private protected public register return
short signed sizeof static struct switch template this typedef union unsigned virtual void volatile
while __attribute__ __inline__ __restrict __extension__ mode TI""".split())
SKIP_START = ("#", "//", "/*", " ", "\t", "}", "{", "static ", "typedef ", "struct ", "class ",
              "union ", "enum ", "namespace ", "template ", "return ", "inline ", "using ")
IDENT = re.compile(r"[A-Za-z_]\w*")
# The most lines a signature takes.
MAX_SIGNATURE_LINES = 12
# Globals no header declares. sound_system.cpp reads g_soundEntries as writable (as a const table, its loads
# would move past the stores around them), and exception.cpp calls g_terminateHandler's functions as not
# returning, where throw.c does not: each writes the declaration itself.
UNDECLARED = {
    "g_soundEntries": "its users read it in a view of their own",
    "g_terminateHandler": "its users read it in a view of their own",
    "g_binocucomCompassLabelWidth": "its own file's alone, and placed by its definition",
}
# Functions a source declares itself though a header does (matching/docs/VERSIONS.md, rule 4).
OWN_DECLARATIONS = {
    ("src/game/script/script_builtins.cpp", "CopyBytes"),
}
# {function or global: (its source, why no header declares it)}, as expected finds them.
LEFT = {}


def strip_comments(s):
    return re.sub(r"/\*.*?\*/", "", re.sub(r"//[^\n]*", "", s), flags=re.S)


def items(path, key=None):
    """[(kind 'def' or 'decl', name, signature text, first line, last line, linkage C)] of the
    file-scope functions declared or defined in the first column, as the version compiles the file
    (US by default: code written for another version alone, under its macro, is not read;
    tools/units.py)."""
    lines = units.view(path.read_text(errors="replace"), key or units.PRIMARY).split("\n")
    out = []
    c_file = path.suffix == ".c"
    c_block = 0
    i = 0
    while i < len(lines):
        line = lines[i]
        if re.match(r'extern "C"\s*\{', line):
            c_block += 1
            i += 1
            continue
        if c_block and line.startswith("}"):
            c_block -= 1
            i += 1
            continue
        if not line or line.startswith(SKIP_START):
            i += 1
            continue
        # A parenthesis in a trailing comment (a global's note) is not a parameter list.
        text = SYMBOL_NAME.sub("", strip_comments(line))
        if "(" not in text:
            i += 1
            continue
        # Join lines until the parameter list's parentheses close.
        j = i
        open_at = text.find("(")
        end = close_of(text, open_at)
        while end < 0 and j + 1 < len(lines) and j - i < MAX_SIGNATURE_LINES:
            j += 1
            text += " " + SYMBOL_NAME.sub("", strip_comments(lines[j])).strip()
            end = close_of(text, open_at)
        if end < 0:
            i += 1      # not a signature: an expression that goes on, or a parenthesis in a string
            continue
        text = text.rstrip()
        rest = text[end + 1:].strip()
        nxt = lines[j + 1].strip() if j + 1 < len(lines) else ""
        if rest.endswith(";") and rest[:-1].strip() in ("", "const"):
            kind = "decl"
        elif rest == "{" or rest.startswith("{") or (rest == "" and nxt.startswith("{")):
            kind = "def"
        elif re.fullmatch(r"return\s+[A-Za-z_]\w*", rest) and nxt.startswith("{"):
            kind = "def"    # g++'s named return value: `T F(args) return r` before the body
        else:
            i = j + 1
            continue
        head = text[:text.find("(")]
        m = re.search(r"([A-Za-z_]\w*)\s*$", head)
        if not m or "::" in head or "operator" in head or "=" in head.split("(")[0]:
            i = j + 1
            continue
        sig = text[:end + 1]
        linkage = c_file or c_block > 0 or sig.startswith('extern "C"')
        sig = re.sub(r'^extern "C"\s*', "", sig)
        sig = re.sub(r"^extern\s+", "", sig)
        out.append((kind, m.group(1), " ".join(sig.split()), i, j, linkage))
        i = j + 1
    return out


# The symbol a declaration gives its function: `u64 AddDoubles(u64 a, u64 b) __asm__("dpadd");`.
SYMBOL_NAME = re.compile(r'\s*__asm__\s*\("\w*"\)')
ATTRIBUTE = re.compile(r"__attribute__\s*\(\((?:[^()]|\((?:[^()]|\([^()]*\))*\))*\)\)")


def code_only(text):
    """`text` with its comments, preprocessor lines and the contents of its string and character
    literals removed (a literal stays as an empty pair of quotes)."""
    out, i, n = [], 0, len(text)
    while i < n:
        c = text[i]
        if text.startswith("//", i):
            j = text.find("\n", i)
            i = n if j < 0 else j
        elif text.startswith("/*", i):
            j = text.find("*/", i + 2)
            out.append(" ")
            i = n if j < 0 else j + 2
        elif c in "\"'":
            j = i + 1
            while j < n and text[j] != c:
                j += 2 if text[j] == "\\" else 1
            out.append(c + c)
            i = j + 1
        else:
            out.append(c)
            i += 1
    lines, cont = [], False
    for line in "".join(out).split("\n"):
        directive = cont or line.lstrip().startswith("#")
        cont = directive and line.rstrip().endswith("\\")
        lines.append("" if directive else line)
    return "\n".join(lines)


def file_scope_statements(text):
    """The statements at file scope of `text` (code_only's), each joined on one line: a
    declaration or definition ending in ';', or a function's body. `extern "C" { ... }` is seen
    through."""
    out, cur, depth, opened = [], [], 0, []
    for c in text:
        if c == "{":
            head = "".join(cur).strip()
            if depth == 0 and re.fullmatch(r'extern\s*""', head):
                opened.append("transparent")
                cur = []
                continue
            depth += 1
            cur.append(c)
        elif c == "}":
            if depth == 0 and opened:
                opened.pop()
                cur = []
                continue
            depth -= 1
            cur.append(c)
            if depth == 0:
                head = "".join(cur).split("{", 1)[0]
                top_eq = "=" in head.replace("==", "")
                if "(" in head and not top_eq and not re.match(r"\s*(struct|class|union|enum|namespace)\b", head):
                    out.append(" ".join("".join(cur).split()))
                    cur = []
        elif c == ";" and depth == 0:
            out.append(" ".join("".join(cur).split()) + ";")
            cur = []
        else:
            cur.append(c)
    return out


# A global built with constructor arguments: `GsColor g_x(0x2F, 0x72, 0x3E, 0x80)`.
CONSTRUCTED = re.compile(r"([\w:\s]+\bg_\w+)\s*\(.*\)", re.S)


def data_items(path, key=None):
    """[(name, declaration)] of the globals a file defines for the version (a `g_` name at file
    scope, not static): the definition's text up to its initializer or its constructor's arguments,
    its attributes but its alignment and `extern` left out, as an `extern` declaration."""
    out = []
    text = code_only(units.view(path.read_text(errors="replace"), key or units.PRIMARY))
    for st in file_scope_statements(text):
        if not st.endswith(";") or re.match(r"(typedef|template|using|namespace|static|enum|friend)\b", st):
            continue
        head, depth, cut = st[:-1], 0, None
        for k, ch in enumerate(head):
            if ch in "([{":
                depth += 1
            elif ch in ")]}":
                depth -= 1
            elif ch == "=" and depth == 0 and head[k + 1:k + 2] != "=":
                cut = k
                break
        has_init = cut is not None
        raw = head[:cut] if has_init else head
        # its alignment stays: a declaration after the definition without it would lower a common's
        # alignment to the type's own (GCC 2.95), and the readers learn it
        aligned = [a for a in ATTRIBUTE.findall(raw) if re.search(r"\baligned\b", a) and "section" not in a]
        head = ATTRIBUTE.sub("", raw).strip()
        if "{" in head or re.search(r"\bstatic\b", head):
            continue
        if head.startswith("extern") and not has_init:
            continue
        head = re.sub(r'^extern\s*(""\s*)?', "", head).strip()
        constructed = CONSTRUCTED.fullmatch(head)
        if constructed:
            head = constructed.group(1)
        m = re.search(r"\(\s*\*\s*(g_\w+)\s*((?:\[[^\]]*\])*)\s*\)\s*\(", head)
        if not m:
            if "(" in re.sub(r"\[[^\]]*\]|\bsizeof\s*\([^)]*\)", "", head):
                continue
            m = re.search(r"\b(g_\w+)\s*((?:\[[^\]]*\])*)\s*$", head)
        several = "," in re.sub(r"\([^)]*\)|\[[^\]]*\]", "", head)
        if not m or several:
            if m:
                LEFT[m.group(1)] = (path, "defined with others in one statement")
            continue
        out.append((m.group(1), " ".join(head.split()) + "".join(" " + a for a in aligned)))
    return out


def close_of(text, at):
    """The index of the parenthesis closing the one at `at`, or -1."""
    depth = 0
    for k in range(at, len(text)):
        if text[k] == "(":
            depth += 1
        elif text[k] == ")":
            depth -= 1
            if depth == 0:
                return k
    return -1


def local_typedefs(path):
    """The names a source file defines by typedef (which a forward declaration cannot name)."""
    text = strip_comments(path.read_text(errors="replace"))
    out = set(m.group(1) for m in re.finditer(r"\btypedef\b[^;]*?\b([A-Za-z_]\w*)\s*(?:\[[^\]]*\])?\s*(?:__attribute__\s*\(\(.*?\)\)\s*)?;", text))
    out |= set(m.group(1) for m in re.finditer(r"\btypedef\b[^;]*\(\s*\*\s*([A-Za-z_]\w*)\s*\)", text))
    out |= set(m.group(1) for m in re.finditer(r"\benum\s+([A-Za-z_]\w*)", text))
    return out


def sources():
    """The C and C++ files both versions compile. src/eu/only/ is a library file only PAL links."""
    return [p for p in sorted((ROOT / "src").rglob("*")) if p.suffix in (".c", ".cpp") and ONLY_PAL not in p.parents]


def headers():
    return sorted((ROOT / "include").rglob("*.h"))


ONLY_PAL = ROOT / "src" / "eu" / "only"
# Functions the compiler provides itself, and the lists the linker writes.
BUILTINS = {"abs", "fabsf", "strcpy", "__CTOR_LIST__", "__DTOR_LIST__"}


def defined_elsewhere():
    """The names the headers may declare that no file of sources() defines: every word of the assembly and VU
    files (their macros define symbols too), of the linker script and of the library only PAL links, and
    the compiler's builtins."""
    out = set(BUILTINS)
    for path in [p for glob in ("*.s", "*.vsm") for p in (ROOT / "src").rglob(glob)] + list((ROOT / "link").glob("*.ld")) + list(ONLY_PAL.rglob("*.c")):
        out |= set(IDENT.findall(path.read_text(errors="replace")))
    return out


DECLARED_DATA = re.compile(r"\bextern\b[^;()]*?\b(\w+)\s*(?:\[[^\]]*\]\s*)*;$")
DECLARED_POINTER = re.compile(r"\bextern\b[^;]*?\(\s*\*\s*(\w+)\s*(?:\[[^\]]*\]\s*)*\)\s*\([^;]*\)\s*;$")


def declarations(path, key=None):
    """[(name, declaration, C linkage)] a header writes at file scope for a version: the prototypes and
    the `extern` globals, attributes left out."""
    text = units.view(path.read_text(errors="replace"), key or units.PRIMARY)
    out = [(name, sig, linkage) for kind, name, sig, _, _, linkage in items(path, key)
           if kind == "decl" and name not in KEYWORDS]
    seen = {name for name, _, _ in out}
    for st in file_scope_statements(code_only(text)):
        st = SYMBOL_NAME.sub("", ATTRIBUTE.sub("", st)).strip()
        st = re.sub(r"\s+;$", ";", st)
        m = DECLARED_POINTER.match(st) or DECLARED_DATA.match(st)
        if m:
            if m.group(1) not in seen:
                out.append((m.group(1), re.sub(r"^extern\s*(\"\"\s*)?", "", st[:-1]), None))
            continue
        # a prototype items skips: one with attributes, or one whose return type is spelled `struct T*`
        if not st.endswith(";") or "{" in st or "=" in st or re.match(
                r"(typedef|static|inline|template|using|friend|enum|namespace)\b", st):
            continue
        m = re.search(r"\b([A-Za-z_]\w*)\s*\([^;]*\)\s*;$", st)
        if m and st[:m.start(1)].strip() and "::" not in st[:m.start(1)] and m.group(1) not in seen:
            sig = re.sub(r'^extern\s*(""\s*)?', "", st[:-1])
            out.append((m.group(1), sig, None))
    return out


def spelled(text):
    """A declaration's text for comparison: spaces, default arguments, the `struct` of a C header's
    parameters and the bounds of arrays (a macro here, its value there) left out."""
    text = ATTRIBUTE.sub("", text)
    text = re.sub(r"\b(struct|union)\s+", "", text)
    text = re.sub(r"\[[^\]]*\]", "[]", text)
    text = re.sub(r"\s*=\s*[^,()]+(?=[,)])", "", text)
    text = re.sub(r"\(\s*\)$", "(void)", text)
    return re.sub(r"\s+", " ", re.sub(r"\s*([*&(),\[\]])\s*", r"\1", text)).strip()


def own_types(src):
    """The types a source file defines itself."""
    text = strip_comments(Path(src).read_text(errors="replace"))
    return local_typedefs(src) | set(re.findall(r"\b(?:struct|class|union)\s+(\w+)\s*(?::[^;{]*)?\{", text))


def expected(key):
    """{name: (source, declaration, C linkage)} of what the version's files define for others, and LEFT for
    what no header can declare."""
    out = {}
    for src in sources():
        mine = own_types(src)
        rows = [(name, sig, linkage) for kind, name, sig, _, _, linkage in items(src, key) if kind == "def"]
        rows += [(name, decl, src.suffix == ".c") for name, decl in data_items(src, key)]
        for name, text, linkage in rows:
            if name in UNDECLARED:
                LEFT[name] = (src, UNDECLARED[name])
                continue
            named = [t for t in IDENT.findall(text) if t in mine]
            if named:
                LEFT[name] = (src, "its type %s is the file's own" % named[0])
                continue
            if name in out:
                LEFT[name] = (src, "another function has the name, in %s" % out[name][0].name)
                continue
            out[name] = (src, text, linkage)
    return out


def problems():
    """The disagreements between the headers and the definitions, a line each."""
    LEFT.clear()
    out = []
    known = defined_elsewhere()
    every = {}
    for key in units.VERSIONS:
        every[key] = expected(key)
    declared = {name for want in every.values() for name in want}
    for key, want in every.items():
        found = collections.defaultdict(list)
        for path in headers():
            for name, text, linkage in declarations(path, key):
                found[name].append((path.relative_to(ROOT).as_posix(), text, linkage))
        for name, (src, text, linkage) in want.items():
            rel = src.relative_to(ROOT).as_posix()
            data = "(" not in ATTRIBUTE.sub("", text) or re.search(r"\(\s*\*\s*%s\b" % name, text)
            line = "%s%s;" % ("extern " if data else "", text)
            if name not in found:
                if not (linkage and name in known):
                    out.append("%s: no header declares %s; add: %s" % (rel, name, line))
                continue
            places = found[name]
            if len(places) > 1:
                out.append("%s: %s is declared in %s" % (rel, name, " and ".join(p for p, _, _ in places)))
            for path, theirs, their_linkage in places:
                if spelled(theirs) != spelled(text):
                    out.append("%s: %s is not declared as %s defines it: %s" % (path, name, rel, line))
                elif not data and their_linkage is not None and linkage != their_linkage:
                    out.append("%s: %s has another linkage than in %s" % (path, name, rel))
        for name, places in found.items():
            if name in want or name in known or name in LEFT:
                continue
            # what the primary version alone defines is declared for every version
            if key == units.PRIMARY or name not in every[units.PRIMARY]:
                out.append("%s: declares %s, which %s defines" % (
                    places[0][0], name, "only another version" if name in declared else "nothing"))
    for src in sources():
        rel = src.relative_to(ROOT).as_posix()
        names = {name for key in units.VERSIONS for kind, name, *_ in items(src, key)
                 if kind == "decl" and not name.startswith("g_")}
        names |= set(OWN_EXTERN.findall(strip_comments(src.read_text(errors="replace"))))
        out += ["%s: declares %s again; include its header" % (rel, name) for name in sorted(names)
                if name in declared and (rel, name) not in OWN_DECLARATIONS]
    return list(dict.fromkeys(out))


OWN_EXTERN = re.compile(r"^extern\s[^;()]*?\b(g_\w+)\s*(?:\[[^\]]*\]\s*)*;", re.M)


def cmd_check(_):
    bad = problems()
    for line in bad:
        print(line)
    if bad:
        sys.exit(1)
    print("ok: %d definitions in no header (tools/headers.py left)" % len(LEFT))


def cmd_left(_):
    problems()
    for name, (src, why) in sorted(LEFT.items(), key=lambda r: (r[1][0], r[0])):
        print("%s\t%s\t%s" % (src.relative_to(ROOT), name, why))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("check")
    sub.add_parser("left")
    args = ap.parse_args(argv)
    {"check": cmd_check, "left": cmd_left}[args.cmd](args)


if __name__ == "__main__":
    main()
