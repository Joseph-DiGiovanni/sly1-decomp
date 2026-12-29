// SPDX-License-Identifier: CC0-1.0
// The program's start and end.
//
// EnterProgram, the executable's entry point, is a few instructions of assembly: no C can run before
// $gp and $sp hold something, and C cannot change $sp under itself. It
//   1. sets $gp to the program's global pointer and $sp to a boot stack just above the program, in
//      memory that becomes the heap;
//   2. calls SetUpMainThread, which clears .bss and the main thread's stack, makes the main thread and
//      returns the stack pointer the kernel gives it. The kernel may write to that stack, so the clear
//      comes first;
//   3. takes that stack pointer and jumps to RunProgram, which never returns.
//
// The linker script (link/sly1.ld) defines
//   _bss_start   the start of .bss, 16-byte aligned
//   _stack       the lowest address of the main thread's stack, right after .bss
//   _stack_size  the stack's size, an absolute symbol
//   _end         the end of the stack and the start of the heap
#include "common.h"
#include "functions/command_channel.h"
#include "functions/iop_reset.h"
#include "functions/main_loop.h"
#include "functions/entry.h"
#include "kernel_calls.h"
#include "link_symbols.h"

#define STRINGIFY_(x) #x
#define STRINGIFY(x) STRINGIFY_(x)

// The boot stack's size. SetUpMainThread and the kernel call it makes need far less.
#define BOOT_STACK_SIZE 1024

extern "C" u8 _bss_start[];
extern "C" u8 _stack[];
extern "C" u8 _stack_size[];
extern "C" u8 _end[];

// The program's arguments, which the kernel probably writes as it makes the main thread: 0x148 bytes at
// most.
struct ProgramArguments {
    s32 count;
    char* words[81];
};
extern "C" {
ProgramArguments g_programArguments;
}

// Makes the program's main thread, which goes to `end` when its code returns. Gives back the stack
// pointer the thread is to use.
extern "C" u8* KernelSetUpMainThread(u8* globalPointer, u8* stack, s32 stackSize,
                                     ProgramArguments* arguments, void (*end)(void));
// Sets the heap's place. A size of -1 probably gives it the rest of memory.
extern "C" void KernelSetUpHeap(u8* start, s32 size);
// Ends the calling thread. It does not return.
extern "C" void KernelEndThread(void) __attribute__((noreturn));

// The stub of a kernel call, as include/syscall_stub.inc makes them. $3 is $v1, and $31 $ra.
#define KERNEL_CALL(name, number) \
    "\t.align 3\n" \
    #name ":\n" \
    "\tli $3, " #number "\n" \
    "\tsyscall\n" \
    "\tjr $31\n" \
    "\tnop\n"

__asm__(
    "\t.text\n"
    "\t.set noreorder\n"
    "\t.globl EnterProgram\n"
    "\t.type EnterProgram, @function\n"
    "\t.align 3\n"
    "EnterProgram:\n"
    "\tla $28, g_globalPointer\n"                       // $gp
    "\tla $29, _end + " STRINGIFY(BOOT_STACK_SIZE) "\n" // $sp: the boot stack's top
    "\tjal SetUpMainThread\n"
    "\tnop\n"
    "\tmove $29, $2\n"                                  // $sp: the main thread's, from $v0
    "\tj RunProgram\n"
    "\tnop\n"
    "\t.size EnterProgram, . - EnterProgram\n"
    KERNEL_CALL(KernelSetUpMainThread, 0x3C)
    KERNEL_CALL(KernelSetUpHeap, 0x3D)
    KERNEL_CALL(KernelEndThread, 0x23)
    "\t.set reorder\n");

// Sets every byte of [start, end) to zero; both are 8-byte aligned.
static void ZeroRange(u8* start, u8* end)
{
    for (u64* at = (u64*)start; at < (u64*)end; at++)
        *at = 0;
}

// Clears .bss and the main thread's stack after it, makes the main thread and returns its stack
// pointer. Runs on the boot stack.
extern "C" u8* SetUpMainThread(void)
{
    ZeroRange(_bss_start, _end);
    return KernelSetUpMainThread(g_globalPointer, _stack, (s32)_stack_size, &g_programArguments,
                                 EndMainThread);
}

// Runs the program on the main thread's stack. The boot stack's memory is cleared before the heap takes
// it, the heap is there before the kernel library starts, the data cache is written back once the
// clears are done, and interrupts are enabled once the kernel library has installed its handlers.
// RunMainLoop never returns; if it did, the program would end with status 0.
extern "C" void RunProgram(void)
{
    ZeroRange(_end, _end + BOOT_STACK_SIZE);
    KernelSetUpHeap(_end, -1);
    InitKernelLibrary();
    SyncCache(CACHE_WRITE_BACK_DATA);
    EnableInterrupts();
    RunMainLoop(g_programArguments.count, g_programArguments.words);
    TerminateProgram(0);
}

// Ends the program, with status 0 whatever status it is given (the C library's abort passes 1).
extern "C" void ExitProgram(s32 status)
{
    TerminateProgram(0);
}

// Ends the main thread. The thread comes here if its code returns, which RunProgram never does.
extern "C" void EndMainThread(void)
{
    KernelEndThread();
}
