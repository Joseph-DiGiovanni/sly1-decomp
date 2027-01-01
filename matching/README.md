# Proof of the match

The source of this repository builds the retail executables of *Sly Cooper and the Thievius Raccoonus*,
NTSC-U `SCUS_971.98` and PAL `SCES_509.17`, byte for byte. This folder checks it. The game does not need it:
nothing outside it reads it.

```sh
cp "your disc.iso" matching/baserom/          # any name; git ignores it
make -f matching/Makefile                     # MATCH: all 1553044 bytes the console loads are those of ...
make -f matching/Makefile VERSION=eu          # the PAL disc's
```

It needs what `make` needs ([docs/TOOLCHAIN.md](../docs/TOOLCHAIN.md)) and the disc. It ends with `MATCH`, or
with `DIFFER`, the first address that differs and the function there.

## What it does

It includes the game's [Makefile](../Makefile) and links the game again:

- **The same objects.** In the NTSC-U check, 193 of the 289 files go to the linker as the very objects `make` compiled,
  and 201 with `LIBRARY_AS`. No file has flags, macros or source of its own here.
- **The same compiler output for the rest.** The others are files retail had assembly in, or libraries (below).
  What goes back into them goes into the compiler's output, between functions: no function the compiler made
  is changed.
- **The same linker and linker script,** in retail's order of files. No address of retail's is given to the
  linker: where everything lands follows from the files and their order.

## What it adds, and why

Everything that is not the source's is one of these. The two versions' tables, `us/` and `eu/`, list them.

| What | Where | Why the source cannot give it |
|---|---|---|
| The order of the files | `files.tsv` | `make` links them by path |
| 109 functions, 4 blocks of code for the kernel and the VU microprograms | `assembly.tsv` (`function`, `data`), `names.tsv` | retail wrote them in assembly. They are read from your disc, and never compared as ours: the game has its own in `src/` |
| 151 leftovers (PAL: 152), 99 of them 4 bytes long | `assembly.tsv` (`leftover`) | the linker takes unused functions out in steps of 8 bytes and leaves the end of one of an odd length. A function of that length, which nothing uses, is put there for the linker to take out again |
| 5 holes in the zeroed data | `files.tsv` (`hole`) | the program's argument buffer, and what unused functions held |
| The alignment of 3 files' code (PAL: 2) | `files.tsv` (`align`) | those files began with assembly aligned further than the compiler aligns |
| `launch_patch.cpp` | here | Sony's patch for the oldest consoles, which the game does without ([docs/BUILDING.md](../docs/BUILDING.md)) |
| Instructions moved into delay slots, in Sony's libraries alone | `delay_slots.py` | Sony assembled its libraries with another build of the assembler than the SDK has. See below |

### The assembler of Sony's libraries

The assembler Sony built its libraries with is not in the SDK ([docs/TOOLCHAIN.md](../docs/TOOLCHAIN.md)). `make` and
this check both take it as `LIBRARY_AS`, and then nothing rewrites the compiler's output:

```sh
make -f matching/Makefile LIBRARY_AS=/path/to/ee/bin/as
```

Both versions match with it. Without it, `delay_slots.py` makes the same moves in the output of the files of
`src/sdk/`, all but `graph.c`. The game's own code never goes through it.

## The files

| File | Contents |
|---|---|
| `Makefile` | the check |
| `retail.py` | reads the disc, puts the assembly back, compares |
| `delay_slots.py` | stands in for the libraries' assembler |
| `report.py`, `progress/` | the reports [ByteMatch](https://bytematch.dev/OpenThievius/sly1-decomp) shows, written after a match |
| `us/`, `eu/` | the tables. They hold names, addresses and sizes, and nothing of the game's |
| `baserom/`, `build/` | your discs, and what is made from them. Git ignores both |

## Changing the source

The game does not change, so every change to the source keeps `MATCH` for both versions. Only the files of `src/`
that replace retail's assembly, and `src/vu/`, are not compared: a match of those would be a copy of retail's code
([docs/BUILDING.md](../docs/BUILDING.md), "Where it differs from retail").

- A new source file, or a renamed or divided one, needs its line in both `files.tsv`, where retail has its code.
- A renamed function that `assembly.tsv` or `names.tsv` names needs its new name there.
- The compiler's choice between two registers can depend on how a name is spelled. `DrawBinocucomRim`,
  `SetupHideoutChoices` and `UnloadLevelMusic` are known to: a new name for a global they use can give `DIFFER`.
- One statement of the source is there only for the match: a test that is never true, in `AllocatePictureBuffers`
  (`src/sdk/mpeg_decoder.cpp`, Sony's movie decoder). What the original had there is not known.
- Never write code only to force a match anywhere else: no inline assembly that stands in for C, no flags for one
  function, no statement without a purpose.
