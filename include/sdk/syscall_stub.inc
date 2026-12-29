# SPDX-License-Identifier: CC0-1.0
# The stubs of the kernel's calls, for the assembly files of src/asm/.

# Defines a function that makes one kernel call. The call's number goes into $v1 and `syscall` enters
# the kernel, which takes the arguments from $4-$11 ($a0-$a7 in the EABI's names) and leaves its
# result in $v0. A negative number is for a call from an interrupt handler. Assembly is needed: C
# cannot issue `syscall` or choose the register the kernel reads the number from.
	.macro SYSCALL_STUB name, number
	.globl \name
	.type \name, @function
	.align 3
\name:
	li	$v1, \number
	syscall
	jr	$ra
	 nop
	.size \name, . - \name
	.endm
