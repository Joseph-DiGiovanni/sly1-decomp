# Rules for contributors and agents

The rules for anyone who works here, people and AI agents alike. Read [README.md](README.md),
[CONTRIBUTING.md](CONTRIBUTING.md) and [LEGAL.md](LEGAL.md) too.

## The game does not change

- **This is the source of the game as it shipped.** Work here improves names, types, structure, comments and tools. It
  never fixes, extends or tunes the game. Mods and ports belong in projects of their own.
- **Every function compiles to retail's code.** After any change to `src/`, `include/` or the build, both versions
  print `MATCH` ([matching/README.md](matching/README.md)).
- **It differs only where a match cannot be had legally:** what retail wrote in assembly, and the VU microprograms.
  Ours are written from what they do. docs/BUILDING.md, "Where it differs from retail", lists every difference,
  with the one that is there only without `LIBRARY_AS`. Never add another.
- **Never write code only to force a match.**

## The code

- **It is a game's codebase.** Write code, comments and docs as for one. How the original executable was laid out
  belongs in `matching/`, and nothing outside that folder reads it (tests/test_separation.py).
- **A file's folder says how it is compiled** (docs/BUILDING.md). No file gets flags of its own without a reason
  written in the Makefile.
- **Headers.** `include/<area>/<file>.h` declares what a source file defines for others: its types and constants, then
  every free function and global, each once and spelled as in the definition. A file includes the header, and declares
  nothing of another file's itself. `python3 tools/headers.py check` prints what is missing or differs.
- **PAL** is `VERSION_EU`, in the shared files, at the smallest unit that differs.
- **Assembly** only for what C cannot say, with a comment that says why.
- **What DMA touches is aligned** to 64 bytes in the source, and no static constructor reads what another file's
  sets (docs/BUILDING.md, "The order of the files").

## Names

- We choose every name ourselves, from what the code does (docs/NAMING.md).
- Never use a name you remember from the original source, its prototype or another project. A Hungarian prefix such as
  `psw`, `plo` or `grf` is a sign of one.
- The game's public content (characters, items, levels, moves, as players know them) may name what the code is shown to
  be.

## Our own work, and nothing proprietary

- **Everything is our own derivation**, from the retail executable of your own disc and public hardware documentation:
  no code, symbols, names or notes from other decompilations or ports, no third-party code, and never Sony's SDK
  source, samples or headers, or leaked or NDA material, even as a reference.
- **Nothing from the May 2002 prototype**: no code, data, names, types or file lists. If unsure, leave it out.
- **No proprietary material, ever**, not in a commit, on a branch or in a pull request: disc images, executables, what
  a tool made of them, the toolchain or a link to it. `tools/proprietary.py` checks this. Never weaken it to let a file
  through.
- **License.** The repository is CC0 1.0. Every source file starts with `SPDX-License-Identifier: CC0-1.0`.

## Working here

| Command | Purpose |
|---|---|
| `make`, `make VERSION=eu` | builds the game |
| `make check` | the source checks and the unit tests, with no compiler (CI) |
| `make -f matching/Makefile [VERSION=eu]` | proves the match, with your disc |
| `python3 tools/headers.py check` | the headers against the definitions |
| `python3 tools/modern_check.py` | what a modern compiler would refuse (docs/PORTING.md) |

- **English in American spelling**, for everything that lands here.
- **Commits** follow CONTRIBUTING.md: Conventional Commits, a body wrapped at 72 columns that says what changed, why
  and what you verified, and no trailers that credit AI tools.
- **The branch is `master`.** Never rewrite its history and never force-push to it.
- **Push or open pull requests only when asked to.**
- **Do not delete what you did not create**, and do not touch other people's uncommitted work.
- **Coordinate** in the pinned [Contributor coordination](https://github.com/OpenThievius/sly1-decomp/issues/1) issue:
  one comment per contributor, which names what you are working on. Read the others' first, and edit only your own.
