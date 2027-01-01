# Building the game

    make                  # build/us/SCUS_971.98, the NTSC-U version
    make VERSION=eu       # build/eu/SCES_509.17, the PAL version
    make check            # the source checks and the unit tests; no compiler needed
    make clean            # removes build/

The build needs no disc: the repository and the original toolchain are enough. A clean parallel build takes a few
seconds.

## What you need

| Requirement | Notes |
|---|---|
| `make`, Python 3.9 or later | |
| Sony's PlayStation 2 SDK 2.4, linked as `toolchain` | the compilers, the assemblers and the linker the game was made with ([TOOLCHAIN.md](TOOLCHAIN.md)). They are proprietary: you must obtain them yourself |
| [wibo](https://github.com/decompals/wibo) or Wine, linked as `wibo` or on `PATH` | runs the SDK's Windows programs |

```sh
ln -s /path/to/ee/gcc toolchain
ln -s /path/to/wibo wibo
make -j8                          # built: build/us/SCUS_971.98
```

## How it works

The [Makefile](../Makefile) runs the SDK's own programs:

| Step | Program |
|---|---|
| `src/game/`, the game | `ee-gcc2953`, SN Systems' GCC 2.95.3 |
| `src/sdk/`, Sony's libraries and their `.s` files | `ee-gcc`, Sony's GCC 2.9-ee-991111 |
| `src/runtime/` and `src/libm/`, the C and C++ runtime and the math library | `ee-gcc` of the Linux build, 2.9-ee-991111-01 |
| `src/vu/microprograms.dsm`, which includes the VU microprograms ([VU_MICROCODE.md](VU_MICROCODE.md)) | `ee-dvp-as` |
| the link, with `link/sly1.ld` | `ps2ld`, SN Systems' linker |

- **A file's folder says how it is compiled.** The Makefile has the flags of each folder, and of the three files that
  need one more. Every source file is compiled and linked: a new one needs no entry anywhere.
- **PAL** compiles the same files with `VERSION_EU` defined. What differs is written under that macro, at the
  smallest unit that differs.
- **The linker** leaves out the functions nothing uses (`-strip-unused`), and writes the lists of the static
  constructors and of the exception frame tables (`-collect2`). It prints its errors only to a terminal, so
  `tools/link.py` gives it one.
- **The layout** is one load segment from 0x100000. Nothing else has a fixed address.
- **The checksums.** The game checks its own code with four CRC-32 sums. `tools/checksums.py` writes the four words
  of `g_codeChecksumWords` that make them pass: our own assembly and its
  place give other sums than retail's.
- **Names the compiler calls.** The source gives `memset`, `__divdi3` and the like readable names, and their
  declarations give them the compiler's (`__asm__("memset")`).

`make assembly` writes the compiler's assembly of every C and C++ file beside its object. After a change of toolchain,
run `make clean`.

## The order of the files

The build gives the linker the files by path, so nothing in the source may count on
which file comes before another. What did or could:

- **Static initializers.** The files with one (17 in each version) set only their own file's objects. What
  they read of another file is constant data, already in the executable (`g_zeroVector` in `controllable.cpp`),
  and the constructors they call in another file set only the object they are given. So they can run in any
  order. A new initializer must not read what another file's sets.
- **The checksums' range.** The game's checks read everything from the start of the code to
  `g_codeChecksumWords`, in `.rodata`, and the game writes into some strings of `.rodata`: it breaks the
  memory card's message into lines where it lies. Were such a string before the words, the checks would fail
  and the game would play its tricks on a changed copy. `link/sly1.ld` therefore puts the files up to
  the words first in `.rodata`.
- **Alignment.** What DMA reads or writes, or the CPU uses past its cache, needs whole cache lines: 64
  bytes. It must say so in the source (`__attribute__((aligned(64)))`), or it is right only where the link
  happens to put it. The compiler gives a global 8. The packets the EE and the IOP exchange
  (`command_channel.cpp`, `remote_call.cpp`) did not say so, and the screen stayed black in most orders.

## Where it differs from retail

The build is the game as it shipped, function by function. It is not the same file byte for byte, for these reasons
alone:

| Difference | Why |
|---|---|
| The functions retail wrote in assembly, the kernel patches and the VU microprograms | their only source is retail's own code, which cannot legally be copied here. Ours do the same work (below) |
| Without `LIBRARY_AS` only: a `nop` or more in 20 functions of Sony's libraries | Sony assembled its libraries with another build of the assembler than the SDK has, one that fills more delay slots. With that one the 20 are retail's too ([TOOLCHAIN.md](TOOLCHAIN.md), "The assembler of Sony's libraries") |
| The launch patch, for the oldest consoles: `InstallLaunchPatch` does nothing here, and two functions it uses are left out | the kernel code it installs is retail's assembly, and ours has no replacement for it, as the game never uses it (below). The three functions' own C matches, and is in `matching/launch_patch.cpp` |
| Addresses, and the checksums' four words | they follow from the rows above and from the order of the files |

Every other C and C++ function compiles to retail's code: 4,545 in NTSC-U and 4,569 in PAL, or 20 fewer without
`LIBRARY_AS`. `matching/` checks it: it puts retail's assembly back from your disc and compares the whole
executable.

## Hand-written code

Some functions of the original were written in assembly. Theirs here are our own, written from what each does: C
where C can say it, and assembly only for what C cannot express (system calls, interrupts, cache operations, `eret`,
COP0's registers, the program's entry) or cannot do fast enough (the movies' motion compensation). Each says why it
needs any. They are in `src/sdk/` where no folder is given.

| File | Functions | How |
|---|---|---|
| memory_compare.c, memory_copy.c, memory_move.c, memory_set.c, string_compare.c, src/runtime/strncpy.c | CompareMemory, CopyBytes, MoveMemory, FillMemory, CompareStrings, CopyStringBounded | C on 8- and 16-byte words, with one-instruction helpers for the EE's multimedia instructions where C has no form (building a fill pattern, comparing 16 bytes); faster than retail's at the sizes and alignments the game uses, much faster on unaligned data |
| mpeg_motion_compensation.c | the 16 prediction routines, AddAndClampMacroblock, ClampMacroblock | C on 128-bit values with one-instruction helpers for the EE's multimedia instructions, as fast as retail's or faster. Written one pixel at a time in C, the movies ran several times too slowly to keep up with their sound |
| cache.cpp | WriteBackDataCacheRange | C around a one-instruction `cache` helper, eight lines a pass, with a `sync` between any two operations |
| constructor_list.cpp | ResumeFromSavedContext, RunConstructorList | an exception return: a saved context in our own layout (a C struct), restored by a file-scope asm block generated from a register list, with its handler entry kept at +0x40 (where the kernel patch installs it); the constructor walk in C |
| system_calls.s, iop_reset.s, tlb.s, and the end of alarm_patch.s and tlb_patch.s | the kernel call stubs | assembly, a line each by the macro of `include/sdk/syscall_stub.inc` |
| launch_patch.cpp | InstallLaunchPatch, | does nothing. Retail patches the kernel of the oldest consoles (those that do not keep a field of their settings, as BIOS 1.00) to end the running program's threads and handlers before it starts another. The game starts no other program, and on its way out the kernel ends them itself: in PCSX2 with BIOS 1.00 the game comes back to the console's menu without the patch too |
| alarm_patch.s | the patch src/sdk/alarm_patch.cpp copies into the kernel's memory (`g_alarmPatchCode`): the handlers of the four system calls on alarms, of timer 3's interrupt and of the call that ends an alarm's function, and the one that finds them; and the code that runs an alarm's function in user mode (`g_alarmHandlerCallerCode`) | assembly, for COP0's registers, `ei` and `eret`: a slot for each alarm's number and a list of the numbers in the order they are due, where retail moves whole records. It shares no run of four instructions with retail's, nops aside |
| tlb_patch.s | the patch src/sdk/tlb_patch.cpp copies into the kernel's memory (`g_tlbPatchCode`): the handlers of the five system calls on the TLB, and the one that finds them | assembly, for the TLB's instructions and COP0's registers: a table of handlers indexed by the call's number, and handlers that use no stack and call nothing. The longest runs it shares with retail's are two of nine instructions, in the two calls that write an entry: the moves of the arguments to COP0, the write between its two `sync.p` and what follows it |
| entry.cpp | EnterProgram, EndMainThread, ExitProgram | C, but for a short prologue that sets `$gp` and a boot stack (no C can run before it): the C clears `.bss` and the stack, creates the main thread and the heap with kernel calls, then runs the game |
| src/vu/: constants.vsm, vu0.vsm, vu1_startup.vsm, group_main.vsm, group_finish.vsm, particle_outline.vsm | the VU0 programs, the VU1 startup, the group program (prologues, skinning, morphs, lighting, tails; finishing, clipper, projector) and the particle and outline program | VU microcode of our own structure, compared with retail's `.vutext` as aligned 8-byte instruction pairs, the only runs of five or more that the two share are two runs of six, ours at 0x470 against retail's at 0x2D0 and 0x320 (US and PAL alike): a program's end (a NOP with the E bit and the NOP in its delay slot) followed by the packet's closing VIF MSCAL, its DMA end tag and their zero padding, none of it microcode of its own. The VU0 particle step keeps retail's arithmetic and timing: StepParticlesVu0 stores two of its results without waiting for it, so the EE races it |

## Checking that it runs

In PCSX2, boot `build/us/SCUS_971.98` with your disc for its data
(`pcsx2-qt -elf build/us/SCUS_971.98 -- <disc image>`), or `build/eu/SCES_509.17` with the PAL disc.
Look at

- the frame rate, on PCSX2's on-screen counter: 60 frames a second in US and 50 in PAL;
- the game's checks of its own code, once the title screen shows: `g_memoryChecksumFailed`,
  `g_codeChecksumFailed` and `g_movieChecksumFailed`. Their addresses are in
  `build/us/SCUS_971.98.map` (`build/eu/SCES_509.17.map` for PAL); read the words in PCSX2's debugger
  (its memory view). Each is 0 when its check passed;
- a movie, for its picture, speed and sound, and a level with lit and skinned characters, outlines,
  particles, the HUD and the menus.
