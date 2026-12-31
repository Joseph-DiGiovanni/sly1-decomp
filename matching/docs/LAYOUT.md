# The matching link

`python3 matching/tools/verify.py [--version eu]` rebuilds a version's executable and compares it with
retail's. The rebuild (matching/tools/rebuild.py) links it as the game was linked: the same linker as
`make` (docs/BUILDING.md), the same script (`link/sly1.ld`), with the files in retail's order. No address
of retail's takes part in the link. Where a function or a global ends up follows from the files and their order, so a
`MATCH` shows that these are right too.

## The link

SN Systems' linker, `ps2ld`, comes with the compiler (`tools/link.py` runs it). It is called with two
options:

- `-strip-unused` leaves out every function nothing uses.
- `-collect2` writes the lists of the global constructors and destructors and the list of the C++ frame
  tables at the end of `.data`, and two functions at the end of the code that hand the frame tables to
  the runtime (`sn_reg_frame`, `sn_dereg_frame`).

`link/sly1.ld` puts the sections one after another from 0x100000: `.text`, `.vutext`, `.rodata`,
`.data`, `.gcc_except_table`, `.sbss`, `.bss`. Within each, the objects come in the order the linker is
given them, each at its own alignment. The small common symbols (8 bytes or less) go into `.sbss`; the
others follow every file's `.bss`.

The order of the objects is the order of the files' code in `matching/layout/<version>/files.tsv`, with the VU
section last; `make` gives the linker the files by path instead. The script itself puts the files up to
`g_codeChecksumWords` first in `.rodata`, where retail's order has them too (docs/BUILDING.md, "The order of the
files"). The rebuild links retail's own code where `make` has ours:

- The files of `src/asm/` are left out. Each file whose original assembly they replace
  (`matching/config/asm_files.tsv`) holds it at its markers. One that `src/asm/` replaces whole is in
  `matching/src/`, at its `src/` path: `src/sdk/memory_copy.cpp`, for which `make` has
  `src/asm/memory_copy.c`, or `src/sdk/launch_patch.cpp`.
- `src/vu/section.vsm` gives way to `vutext.o`, the VU microprograms of your disc, under the names the
  source gives their parts.

After the link, `tools/checksums.py` computes the four words that bring the game's checks of its own
code to zero. For unchanged source they come out as retail's.

The list of what was linked is `matching/build/<version>/objects.txt`. Beside the executable are the
linker's own output (`.elf`) and its map (`.map`).

## The order of the files

File names say nothing of the order: only the two lists give it. So a change to them, or to the files
themselves, can break the match:

- a renamed file keeps its line, under the new name;
- a new file gets a line where retail has its code, and so does each half of one cut in two;
- two files can be joined only when nothing stands between them.

At a wrong line, a file moves everything after it, and `verify.py` prints `DIFFER`, with the first address
that differs. Which edges between files retail proves, and which are a choice, is in
[FILE_EDGES.md](FILE_EDGES.md).

## What the source does not show

The rebuild adds to `make`'s link only what the source has no place for:

- **The original assembly.** Each function that is not C is at its place in its file
  (`matching/config/markers.tsv`, matching/tools/markers.py), with its words from your disc's
  disassembly. A call in it names the function it calls; its other words are as the disc has them.
  `src/asm/`, the game's own version of these functions, is not linked here.
- **The remnants.** The linker takes a function out in steps of 8 bytes, so one of an odd number of
  words leaves its last word. The rebuild writes each such word as the end of a function nothing uses,
  and the linker strips that function again (matching/docs/ASM_CLASSIFICATION.md, "remnant").
- **The storage of stripped functions** (`matching/config/stripped.tsv`): `.bss` a file held for functions
  that are gone, a hole after the file's own. Retail shows the hole; that such functions held it is
  [inference].
- **A few alignments** (`matching/config/<version>/link_align.tsv`): library files whose code retail
  starts further on than their objects ask, each with its evidence.

## Checking it

`verify.py` compares the entry, the program header and the whole loaded segment. On a match it also
checks that every file lies where `matching/layout/<version>/files.tsv` says, and writes
`matching/config/<version>/c_data.tsv` and `padding.tsv`, which count the matched data. It takes the
places from the linker's map.

The map has no relocations and names no file for a local symbol. matching/tools/linked.py puts the map
and the objects together: where each part of an object went, which functions the linker left out, and
every relocation at its place in the executable. `matching/tools/address_check.py` reads the game's
build (`make`) that way.

## PAL

`--version eu` builds PAL the same way, from the same files:

- Each file is compiled as PAL's unit, with `VERSION_EU` defined (matching/docs/VERSIONS.md). The files
  only PAL links (`src/eu/only/`) are among its sources.
- A marker names a function by its US address, or by PAL's own (`func_eu_X`). The rebuild finds PAL's
  function through `matching/layout/eu/map.tsv` and takes its words from PAL's disassembly. A marker of a
  function PAL does not have is left out.
- The order of the files is that of `matching/layout/eu/files.tsv`.

## The tables of matching/layout/

`matching/layout/us/` and `matching/layout/eu/` say where retail has everything. They never hold its
bytes, and no build reads an address from them to place anything: the tools compare with them, and the rebuild
takes the order of the files from `files.tsv`.

| Table | Contents |
| --- | --- |
| `functions.tsv` | every function, with its address and size |
| `files.tsv` | each source file's code range and the start of its data sections |
| `layout.tsv` | the regions of the executable |
| `libcalls.tsv` | the runtime's routines and vtables the compiler names |
| `generated.tsv`, `statics.tsv` | retail's names for what the compiler makes and for function-local statics |
| `original_asm.tsv` | the original assembly, the remnants and what the linker writes |
| `symbols.tsv`, `labels.tsv` | the names of addresses outside every label; every data label with its address, its alignment and, where it holds only zeros, its size |
| `checksums.tsv`, `program.tsv` | the code checks; where the entry clears memory and puts the main thread's stack |
| `map.tsv`, `names.tsv` (PAL only) | how PAL's functions pair with US's; PAL's address of every name the source uses |

Each version's `layout.tsv` and US's `files.tsv`, `generated.tsv`, `statics.tsv`, `libcalls.tsv` and
`checksums.tsv` are written by hand, the others by a tool (matching/AGENTS.md, "Where things live").
`statics.tsv` and `original_asm.tsv` are US's alone and serve both versions; the assembly only PAL has is in
`matching/config/eu/original_asm.tsv`.

## The assembler's corrections

The matching build corrects for two differences there may be between the toolchain's assemblers and the
ones that built retail (`correct` in matching/tools/exact_compile.py). Each correction depends on the
assembler a file goes through, which a probe tests. With assemblers that work as retail's did, neither
is made:

- **matching/tools/short_loops.py**, on every compiled file whose assembler miscounts. The SDK's
  as.exe miscounts a loop's length where its internal list of code fragments
  breaks (roughly every 4 KB of code) and then pads loops that need no padding. The tool
  assembles each loop by itself, writes the nops it gets there into the text, and points the
  branch at a forward alias of its label so that the assembler adds none of its own. An
  assembler that counts across the break needs none of this: the tool assembles a probe once
  per assembler (`miscounts`) and leaves the text alone when the probe's loop gets no padding.
- **Sony's library assembler**, on every file compiled with 2.9-ee-991111 but src/sdk/graph.c.
  Sony's libraries went through an assembler, Sony's own June-2000 build of 2.9-ee-991111-01's,
  that moved a volatile store or load (or the end of a 64-to-32-bit truncation) into the delay
  slot of the next call or return; 2.9-ee-991111b's leaves a `nop` there. Where
  tools/toolchain.py finds that assembler (slot_filling_assembler), tools/compile.py gives it those
  files in both builds; elsewhere matching/tools/volatile_slots.py makes the same moves in the text. The graphics
  library went through one that, as 2.9-ee-991111b's, moves nothing: ResetGsPaths
  (func_002018E8) keeps its last volatile store before its return and the slot empty, and the
  rest of that file's code is the same either way.
