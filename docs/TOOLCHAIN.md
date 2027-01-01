# The toolchain

The game is built with the programs it was made with, all from Sony's PlayStation 2 SDK, release 2.4. They are
proprietary: the repository never holds them, and each contributor supplies them.

## Setting it up

```sh
ln -s /path/to/ee/gcc toolchain     # the SDK's ee/gcc folder, or a folder that holds it
ln -s /path/to/wibo wibo            # or wibo or wine on PATH
```

Git ignores both links. The Makefile looks for these, in `toolchain/` or in a folder of it:

| Program | Banner | Builds |
|---|---|---|
| `bin/ee-gcc2953.exe` | GCC 2.95.3 SN BUILD 1.14 (SN Systems) | `src/game/` |
| `bin/ee-gcc.exe` | 2.9-ee-991111b (Sony) | `src/sdk/` |
| `ee-gcc-2.9-991111-01/bin/ee-gcc` | 2.9-ee-991111-01, Sony's Linux build | `src/runtime/`, `src/libm/` |
| `bin/ee-dvp-as.exe` | 2.9-ee-991111b | `src/vu/` |
| `bin/ps2ld.exe` | ps2ld 2.1.7.619 (SN Systems) | the link |

`ee-gcc-2.9-991111-01` is a package of its own, unpacked into the folder. It is a 32-bit x86 Linux program and runs
without wibo, on x86 Linux.

## The assembler of Sony's libraries

Sony assembled its libraries, all but the graphics library (`graph.c`), with the June-2000 build of the assembler of
2.9-ee-991111-01. It moves an instruction into the delay slot of some calls and returns where the SDK's assembler
leaves a `nop`. The SDK does not have it. The `as` of the `ee-gcc-2.9-991111-01` package gives the same version number
but is another build, and does not match. If you have the right one, name it:

```sh
make LIBRARY_AS=/path/to/ee/bin/as
```

20 functions depend on it, and the game runs the same without it. The build compiles the libraries again when the
setting changes, so give it each time, or export it: `export LIBRARY_AS=/path/to/ee/bin/as`. To see which build one is,
run the check of the match with it ([matching/README.md](../matching/README.md)).

## Variables

| Variable | Default |
|---|---|
| `TOOLCHAIN` | `toolchain` |
| `RUN` | `./wibo`, else `wibo` or `wine` on `PATH`: what runs the Windows programs |
| `GAME_CC`, `SDK_CC`, `RUNTIME_CC` | the three compilers' commands. A native build of one goes here |
| `LIBRARY_AS` | none: the SDK's assembler. What assembles Sony's libraries (above) |
| `VU_AS`, `LD` | the VU assembler's and the linker's |

## Flags

| Flags | Files |
|---|---|
| `-O2 -G0 -fno-exceptions -fno-rtti -mvu0-use-vf0-vf30` | the game |
| the same and `-fconserve-space` | `linked_list.cpp`, `script_memory.cpp`: their zeroed globals are common symbols |
| `-O2 -G0 -fno-exceptions` | Sony's libraries |
| `-O2 -G0` | the runtime and the math library; `throw.c` with `-fexceptions` |

- `-mvu0-use-vf0-vf30` lets the compiler keep 128-bit values in the VU0 registers `$vf1` to `$vf30`: constraint `j`
  names them in inline assembly, and the helpers of `include/vu0.h` need it. It also sets how readily the compiler
  moves a loop's constants out of a loop that holds a call.
- `-fno-exceptions` keeps the frame records out of each file's data, and `-fno-rtti` the type descriptors out of the
  vtables.

## What to know of these compilers

- C++ is the C++ of 1999, with g++'s extensions: the operators `<?` and `>?`, and named return values.
- The assembler expands `move` to `daddu`, and pads loops shorter than six instructions for an erratum of the
  processor.
- In a `.s` file, `%hi` of a plain number leaves out the carry of a negative low half: write that half out.
- The warning `asm operand 1 probably doesn't match constraints`, of `include/system.h`, is harmless.
