# SPDX-License-Identifier: CC0-1.0
# The stubs of the kernel's calls (include/kernel_calls.h), each with its call's number. The four functions
# that make one of these calls with interrupts off (DisableInterruptCause and the like) are in
# src/sdk/system_calls.cpp.

	.include "sdk/syscall_stub.inc"

	.set noreorder
	.text

	SYSCALL_STUB Syscall00, 0x00
	SYSCALL_STUB SetVideoModeSyscall, 0x02
	SYSCALL_STUB ExitProgramSyscall, 0x04
	SYSCALL_STUB Syscall08, 0x08
	SYSCALL_STUB Syscall0C, 0x0C
	SYSCALL_STUB AddInterruptHandler, 0x10
	SYSCALL_STUB RemoveInterruptHandler, 0x11
	SYSCALL_STUB AddDmaHandler, 0x12
	SYSCALL_STUB AddDmaHandlerWithArgument, 0x12
	SYSCALL_STUB RemoveDmaHandler, 0x13
	SYSCALL_STUB EnableInterruptCauseSyscall, 0x14
	SYSCALL_STUB DisableInterruptCauseSyscall, 0x15
	SYSCALL_STUB EnableDmaInterruptSyscall, 0x16
	SYSCALL_STUB DisableDmaInterruptSyscall, 0x17
	SYSCALL_STUB ScheduleAlarm, 0xFC
	SYSCALL_STUB SyscallFromInterrupt1A, -0x1A
	SYSCALL_STUB ScheduleAlarmFromInterrupt, -0xFE
	SYSCALL_STUB MakeThread, 0x20
	SYSCALL_STUB RunThread, 0x22
	SYSCALL_STUB EndOwnThread, 0x24
	SYSCALL_STUB StopThreadFromInterrupt, -0x26
	SYSCALL_STUB SetThreadPriority, 0x29
	SYSCALL_STUB SetThreadPriorityFromInterrupt, -0x2A
	SYSCALL_STUB RotateReadyThreads, 0x2B
	SYSCALL_STUB EndThreadWaitFromInterrupt, -0x2E
	SYSCALL_STUB GetCurrentThreadId, 0x2F
	SYSCALL_STUB QueryThreadStatus, 0x30
	SYSCALL_STUB SleepCurrentThread, 0x32
	SYSCALL_STUB WakeThread, 0x33
	SYSCALL_STUB WakeThreadFromInterrupt, -0x34
	SYSCALL_STUB ClearThreadWakeupsFromInterrupt, -0x36
	SYSCALL_STUB PauseThread, 0x37
	SYSCALL_STUB UnpauseThreadFromInterrupt, -0x3A
	SYSCALL_STUB GetThreadHeapBase, 0x3E
	SYSCALL_STUB NewSemaphore, 0x40
	SYSCALL_STUB FreeSemaphore, 0x41
	SYSCALL_STUB PostSemaphore, 0x42
	SYSCALL_STUB PostSemaphoreFromInterrupt, -0x43
	SYSCALL_STUB AwaitSemaphore, 0x44
	SYSCALL_STUB TrySemaphore, 0x45
	SYSCALL_STUB TrySemaphoreFromInterrupt, -0x46
	SYSCALL_STUB WriteSystemConfig, 0x4A
	SYSCALL_STUB ReadSystemConfig, 0x4B
	SYSCALL_STUB Syscall4E, 0x4E
	SYSCALL_STUB Syscall52, 0x52
	SYSCALL_STUB WriteTlbEntrySyscall, 0x56
	SYSCALL_STUB CopyKernelWordsFromInterrupt, -0x5A
	SYSCALL_STUB Syscall5D, 0x5D
	SYSCALL_STUB Syscall5F, 0x5F
	SYSCALL_STUB Syscall62, 0x62
	SYSCALL_STUB SyncCache, 0x64
	SYSCALL_STUB SyscallFromInterrupt67, -0x67
	SYSCALL_STUB StopIopDma, 0x6B
	SYSCALL_STUB Syscall6C, 0x6C
	SYSCALL_STUB ReadGsInterruptMask, 0x70
	SYSCALL_STUB WriteGsInterruptMask, 0x71
	SYSCALL_STUB Syscall72, 0x72
	SYSCALL_STUB GetIopDmaStatus, 0x76
	SYSCALL_STUB StartIopDma, 0x77
	SYSCALL_STUB StartIopDmaFromInterrupt, -0x77
	SYSCALL_STUB ArmIopDmaChain, 0x78
	SYSCALL_STUB ArmIopDmaChainFromInterrupt, -0x78
	SYSCALL_STUB WriteIopRegister, 0x79
	SYSCALL_STUB ReadIopRegister, 0x7A
	SYSCALL_STUB LaunchSystemMenu, 0x7B
	SYSCALL_STUB CallDebugService, 0x7C
	SYSCALL_STUB QueryMemorySize, 0x7F
	SYSCALL_STUB SetUpTlbSyscall, 0x82
