# SPDX-License-Identifier: CC0-1.0
"""The game's versions and their source: the files each version's build compiles and links, the macro
each compiles with, and a file's text as a version's compiler sees it.

    python3 tools/units.py VERSION      # the version's files, one path per line (the Makefile's)

A version's build takes every source file of src/ but those only another version links
(src/<version>/only/). Their order means nothing: it is the paths' own.

NTSC-U (`us`) is the primary version; PAL (`eu`) compiles every file with VERSION_EU defined, and
the file says where PAL differs under that macro: a type laid out per version in its header, a
constant, a few lines of a body, or a whole definition (`#ifdef VERSION_EU`, PAL's, `#else`, US's,
`#endif`), and what only one version has under `#ifdef` or `#ifndef VERSION_EU`.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PRIMARY = "us"
# Each version: the executable it builds and the macros it compiles with.
VERSIONS = {
    "us": {"target": "SCUS_971.98", "defines": []},
    "eu": {"target": "SCES_509.17", "defines": ["VERSION_EU"]},
}


class VersionSourceError(Exception):
    pass


# The VU microprograms are one unit: this file includes the others beside it.
VU_SECTION = ROOT / "src" / "vu" / "section.vsm"


def files(key):
    """Every file the version's build compiles or assembles, by path: the C, C++ and assembly of src/,
    but for the files only another version links (src/<version>/only/), and the VU section."""
    others = [ROOT / "src" / k / "only" for k in VERSIONS if k != key]
    found = [p for p in (ROOT / "src").rglob("*") if p.suffix in (".c", ".cpp", ".s")
             and not p.name.startswith(".") and not any(d in p.parents for d in others)]
    return sorted(found + [VU_SECTION])


def sources(key=PRIMARY):
    """The C and C++ files the version compiles."""
    return [p for p in files(key) if p.suffix in (".c", ".cpp")]


# A preprocessor conditional, and the macro a version's code is written under (VERSION_EU).
DIRECTIVE = re.compile(r"^[ \t]*#[ \t]*(ifdef|ifndef|if|elif|else|endif)\b([^\n]*)")
VERSION_MACRO = re.compile(r"^VERSION_[A-Z0-9_]+$")


def version_condition(kind, rest):
    """(macro, whether the branch is taken when it is defined) of a directive that tests a version's
    macro alone (`#ifdef VERSION_EU`, `#ifndef VERSION_EU`, `#if defined(VERSION_EU)`, `#if
    !defined VERSION_EU`), or None for any other."""
    rest = re.sub(r"//.*|/\*.*?\*/", "", rest).strip()
    if kind in ("ifdef", "ifndef"):
        return (rest, kind == "ifdef") if VERSION_MACRO.match(rest) else None
    m = re.match(r"^(!?)\s*defined\s*(?:\(\s*(\w+)\s*\)|(\w+))$", rest)
    if kind == "if" and m and VERSION_MACRO.match(m.group(2) or m.group(3)):
        return m.group(2) or m.group(3), not m.group(1)
    return None


def comment_after(line, inside):
    """Whether a `/* */` comment is open at the end of `line`, given whether one was at its start
    (strings, characters and `//` comments skipped)."""
    i = 0
    while i < len(line):
        if inside:
            end = line.find("*/", i)
            if end < 0:
                return True
            inside, i = False, end + 2
        elif line.startswith("//", i):
            return False
        elif line.startswith("/*", i):
            inside, i = True, i + 2
        elif line[i] in "\"'":
            j = i + 1
            while j < len(line) and line[j] not in (line[i], "\n"):
                j += 2 if line[j] == "\\" else 1
            i = j + 1
        else:
            i += 1
    return inside


def active(text, key):
    """The text as the version's compiler sees it, at the same offsets: every line of a branch a
    version conditional leaves out for the version, and the conditional's own directives, are
    blanked (each character but the newline turned to a space). The version's macro is defined in
    every version but the primary (VERSION_EU in PAL's units; key None or "us" is the primary). Any other conditional is kept with
    both its branches, and a line inside a `/* */` comment is no directive. A version conditional
    is written with #ifdef, #ifndef or #if defined() of the macro alone, on one line, and an
    optional #else; anything else naming a version's macro is an error."""
    defined = None if key in (None, PRIMARY) else "VERSION_%s" % key.upper()
    out, stack, live, inside = [], [], True, False
    lines = text.splitlines(True)
    for number, line in enumerate(lines, 1):
        m = None if inside else DIRECTIVE.match(line)
        inside = comment_after(line, inside)
        keep = live
        if m:
            kind, rest = m.groups()
            whole, at = line.rstrip("\n"), number
            while whole.endswith("\\") and at < len(lines):
                whole, at = whole[:-1] + lines[at].rstrip("\n"), at + 1
            if at != number and "VERSION_" in whole:
                raise VersionSourceError("line %d: write a version conditional on one line, without a "
                                         "backslash: %s" % (number, line.strip()))
            cond = version_condition(kind, rest) if kind in ("if", "ifdef", "ifndef") else None
            if cond is None and "VERSION_" in re.sub(r"//.*|/\*.*?\*/", "", rest):
                raise VersionSourceError("line %d: test a version's macro alone, with #ifdef, #ifndef or "
                                         "#if defined(), and #else: %s" % (number, line.strip()))
            if kind in ("if", "ifdef", "ifndef"):
                stack.append((cond, live))
                if cond:
                    live = live and (cond[0] == defined) == cond[1]
            elif not stack:
                raise VersionSourceError("line %d: #%s without #if" % (number, kind))
            elif kind == "endif":
                cond, live = stack.pop()
            elif stack[-1][0]:
                if kind == "elif":
                    raise VersionSourceError("line %d: a version conditional takes #else, not #elif" % number)
                cond, outer = stack[-1]
                live = outer and (cond[0] == defined) != cond[1]
            if cond:
                keep = False
        out.append(line if keep else re.sub(r"[^\n]", " ", line))
    if stack:
        raise VersionSourceError("an #if without #endif")
    return "".join(out)


def view(text, key):
    """active(text, key), or the text itself where it holds no version conditional or no key is given."""
    return active(text, key) if key is not None and "VERSION_" in text else text


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    if len(argv) != 1 or argv[0] not in VERSIONS:
        print("usage: python3 tools/units.py %s" % "|".join(VERSIONS), file=sys.stderr)
        return 2
    print("\n".join(p.relative_to(ROOT).as_posix() for p in files(argv[0])))
    return 0


if __name__ == "__main__":
    sys.exit(main())
