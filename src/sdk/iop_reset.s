# SPDX-License-Identifier: CC0-1.0
# The kernel call stubs of src/sdk/iop_reset.cpp.

	.include "sdk/syscall_stub.inc"

	.set noreorder
	.text

# RunKernelWordSearchSyscall(finder): runs the search for a word in the kernel, which
# FindSystemCallTable has installed as this call (g_kernelWordSearchCall).
	SYSCALL_STUB RunKernelWordSearchSyscall, 0x83

# SetSystemCallHandlerForWordSearch(number, handler): sets the handler of a system call.
	SYSCALL_STUB SetSystemCallHandlerForWordSearch, 0x74
