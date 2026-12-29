# SPDX-License-Identifier: CC0-1.0
# The kernel call stub of src/sdk/tlb.cpp: its own copy of call 0x56, which writes one TLB entry.

	.include "sdk/syscall_stub.inc"

	.set noreorder
	.text

	SYSCALL_STUB WriteTlbEntryForSetUp, 0x56
