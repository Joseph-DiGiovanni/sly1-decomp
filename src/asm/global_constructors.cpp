// SPDX-License-Identifier: CC0-1.0
// The rest of src/sdk/global_constructors.cpp: RunConstructorList, which RunConstructorsOnce calls, and
// ResumeFromSavedContext, which returns from the kernel into saved registers. That one is a block of
// assembly, made from the structure below: C has no form for eret, COP0's registers, the 128-bit general
// registers or HI1, LO1 and SA.
#include "common.h"
#include "syscall_patch_slot.h"
#include "u128.h"
#include "functions/global_constructors.h"

extern void* g_constructorList[];

// Calls the program's global constructors, from the last to the first. g_constructorList[0] is their
// count, which tools/constructors.py writes. A count of -1, which it never writes, would mean a list that
// only ends with a null entry.
extern "C" void RunConstructorList(void)
{
    s32 count = (s32)g_constructorList[0];
    if (count == -1) {
        count = 0;
        while (g_constructorList[count + 1] != NULL)
            count++;
    }
    while (count != 0) {
        ((void (*)(void))g_constructorList[count])();
        count--;
    }
}

// The registers ResumeFromSavedContext restores. Nothing in the program writes them, so they are zeros.
// gpr[n] is general register n; those of $zero, $k0 and $k1 are not read.
struct SavedContext {
    u32 resumeAddress;      // EPC: where eret resumes
    u32 unused[3];
    u64 lo;
    u64 lo1;
    u64 hi;
    u64 hi1;
    u64 shiftAmount;        // SA
    u64 unused2;
    u128 gpr[32];
};

// The offsets the assembly uses, checked against the structure: an array of size -1 does not compile.
#define CONTEXT_RESUME_ADDRESS 0x00
#define CONTEXT_LO 0x10
#define CONTEXT_LO1 0x18
#define CONTEXT_HI 0x20
#define CONTEXT_HI1 0x28
#define CONTEXT_SHIFT_AMOUNT 0x30
#define CONTEXT_GPR 0x40
#define CHECK_OFFSET(field, offset) \
    typedef char check_##offset[offsetof(SavedContext, field) == offset ? 1 : -1];
CHECK_OFFSET(resumeAddress, CONTEXT_RESUME_ADDRESS)
CHECK_OFFSET(lo, CONTEXT_LO)
CHECK_OFFSET(lo1, CONTEXT_LO1)
CHECK_OFFSET(hi, CONTEXT_HI)
CHECK_OFFSET(hi1, CONTEXT_HI1)
CHECK_OFFSET(shiftAmount, CONTEXT_SHIFT_AMOUNT)
CHECK_OFFSET(gpr, CONTEXT_GPR)

static SavedContext s_savedContext;

// COP0 Status's bits the restore changes.
#define STATUS_IE 0x01          // interrupts are enabled
#define STATUS_EXL 0x02         // the exception level
#define STATUS_KSU 0x18         // the mode, 0 for the kernel's
#define STATUS_KSU_USER 0x10

#define STRINGIFY_(x) #x
#define STRINGIFY(x) STRINGIFY_(x)

// The general registers the restore loads: all but $zero and the kernel's own $k0 and $k1, which hold the
// context's address and one value at a time meanwhile.
#define RESTORED_GPRS(X) \
    X(1) X(2) X(3) X(4) X(5) X(6) X(7) X(8) X(9) X(10) X(11) X(12) X(13) X(14) X(15) X(16) \
    X(17) X(18) X(19) X(20) X(21) X(22) X(23) X(24) X(25) X(28) X(29) X(30) X(31)
#define RESTORE_GPR(n) "\tlq $" #n ", " STRINGIFY(CONTEXT_GPR) " + 16 * " #n "($26)\n"
// A special register's load, by its own move instruction.
#define RESTORE_SPECIAL(move, offset) "\tld $27, " STRINGIFY(offset) "($26)\n\t" #move " $27\n"

// The function has two halves. The first calls the function whose address is the word at address 0, on a
// stack that ends at 0x1000, and then makes system call -SYSCALL_RESUME_SAVED_CONTEXT. Nothing calls it.
//
// The second, RESUME_FROM_SAVED_CONTEXT_RESTORE bytes in, is that call's handler: InstallTlbPatch
// (src/sdk/tlb_patch.cpp) installs it by that offset. In kernel mode, it
//   1. clears Status's IE, EXL and KSU, so that no interrupt can overwrite EPC or the registers while it
//      restores them. EXL is cleared too, for no known reason;
//   2. loads the general registers;
//   3. loads LO, LO1, HI, HI1 and SA;
//   4. sets EPC to the resume address;
//   5. sets Status's IE, EXL and user mode. EXL holds the other two off until eret clears it and jumps to
//      EPC, so nothing runs between the switch and the resumed code.
// sync.p waits for a write of a COP0 register, or of the special registers, to take effect.
//
// $3 is $v1, $25 $t9, $26 $k0, $27 $k1 and $29 $sp; COP0's $12 is Status and $14 EPC.
__asm__(
    "\t.text\n"
    "\t.set noreorder\n"
    "\t.set noat\n"
    "\t.globl ResumeFromSavedContext\n"
    "\t.type ResumeFromSavedContext, @function\n"
    "\t.align 3\n"
    "ResumeFromSavedContext:\n"
    "\tli $29, 0x1000\n"                  // the stack's end
    "\tlw $25, 0($0)\n"                   // the function to call: the word at address 0
    "\tjalr $25\n"
    "\tnop\n"
    "\tli $3, -" STRINGIFY(SYSCALL_RESUME_SAVED_CONTEXT) "\n"
    "\tsyscall\n"                         // the restore below is its handler
    "\t.fill (" STRINGIFY(RESUME_FROM_SAVED_CONTEXT_RESTORE) " - (. - ResumeFromSavedContext)) / 4, 4, 0\n"
    "resume_restore:\n"
    "\tmfc0 $26, $12\n"                   // 1. kernel mode, interrupts off
    "\tli $27, ~(" STRINGIFY(STATUS_IE | STATUS_EXL | STATUS_KSU) ")\n"
    "\tand $26, $26, $27\n"
    "\tmtc0 $26, $12\n"
    "\tsync.p\n"
    "\tla $26, s_savedContext\n"
    RESTORED_GPRS(RESTORE_GPR)            // 2. the general registers
    RESTORE_SPECIAL(mtlo, CONTEXT_LO)     // 3. the special registers
    RESTORE_SPECIAL(mtlo1, CONTEXT_LO1)
    RESTORE_SPECIAL(mthi, CONTEXT_HI)
    RESTORE_SPECIAL(mthi1, CONTEXT_HI1)
    RESTORE_SPECIAL(mtsa, CONTEXT_SHIFT_AMOUNT)
    "\tsync.p\n"
    "\tlw $27, " STRINGIFY(CONTEXT_RESUME_ADDRESS) "($26)\n" // 4. EPC
    "\tmtc0 $27, $14\n"
    "\tsync.p\n"
    "\tmfc0 $26, $12\n"                   // 5. user mode, interrupts on, then return
    "\tori $26, $26, " STRINGIFY(STATUS_IE | STATUS_EXL | STATUS_KSU_USER) "\n"
    "\tmtc0 $26, $12\n"
    "\tsync.p\n"
    "\teret\n"
    "\t.size ResumeFromSavedContext, . - ResumeFromSavedContext\n"
    "\t.set at\n"
    "\t.set reorder\n");
