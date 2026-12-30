/* SPDX-License-Identifier: CC0-1.0 */
/* The game's executable, from the program's base address: the code, the VU microprograms (src/vu/), the
   read-only data, the data, the C++ exception tables and .bss, one after another, each object's sections
   in the order the Makefile names the objects. The main thread's stack lies above .bss, and the heap
   starts where the stack ends. */

ENTRY(EnterProgram)

_stack_size = 0x20000;

SECTIONS
{
    .text 0x100000 : { *(.text) }
    .vutext ALIGN(16) : { *(.vutext) }
    .rodata ALIGN(128) : { *(.rodata) }
    /* CONSTRUCTORS: the linker's lists of the constructors, the destructors and the frame tables. */
    .data ALIGN(128) : { *(.data) CONSTRUCTORS }
    .gcc_except_table ALIGN(128) : { *(.gcc_except_table) }
    _bss_start = ALIGN(128);
    .sbss ALIGN(128) : { *(.sbss) *(.scommon) }
    .bss ALIGN(128) : { *(.bss) *(COMMON) }
    _stack = ALIGN(128);
    _end = _stack + _stack_size;
}

g_heapBase = _end;
g_heapBaseRoundUp = _end + 0xF;

/* The value $gp holds (EnterProgram): 0x7FF0 past the start of .bss. */
g_globalPointer = _bss_start + 0x7FF0;

/* The game's four checks of its own code (VerifyCodeChecksum, the movie player, the CodeChecksum object
   and StepMemoryChecksum) each read a CRC-32 from a fixed start in the code to the end of its word of
   g_codeChecksumWords; the length each reads is the address of its symbol here. tools/checksums.py writes
   the words after the link. */
g_codeChecksumSize = g_codeChecksumWords + 0x4 - 0x100000;
g_movieChecksumLength = g_codeChecksumWords + 0x8 - 0x100010;
g_codeChecksumLength = g_codeChecksumWords + 0xC - 0x100018;
g_memoryChecksumLength = g_codeChecksumWords + 0x10 - 0x100004;
