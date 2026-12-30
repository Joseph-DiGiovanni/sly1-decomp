// SPDX-License-Identifier: CC0-1.0
// The functions of throw.c.
#ifndef THROW_H
#define THROW_H

#include "common.h"

struct EhContext;
struct EhThreadContext;
struct ExceptionRecordHeader;
struct HandlerRange;
struct HandlerSpanTable;
struct UnwindState;

#ifdef __cplusplus
extern "C" {
#endif
void AbortOnTerminate(void);
void RunTerminateHook(void);
void* MatchTypeNames(const char* handlerType, const char* thrownType, void* object);
void DoNothingInExceptionRuntime(void);
struct EhThreadContext* AllocateExceptionContext(void);
struct EhContext* GetExceptionContext(void);
struct ExceptionRecordHeader** GetActiveExceptionSlot(void);
void InstallExceptionContextGetter(void);
struct EhContext* GetStaticExceptionContext(void);
void** GetHandlerChainSlot(void);
void ThrowToTopHandler(void) __attribute__((noreturn));
void PopHandlerAndThrow(void);
s32 ActiveExceptionMatches(void* type);
s16 GetExceptionRecordVersion(void* exception);
s16 GetExceptionRecordLanguage(void* exception);
s32 FindInnermostRangeHandler(u32 pc, struct HandlerRange* ranges);
s32 FindHandlerInSpanTable(void* where, struct HandlerSpanTable* table, struct ExceptionRecordHeader* exception,
                           s32 resuming, s32* cleanupOnly);
u8* ResolveSavedRegisterSlot(u32 reg, struct UnwindState* frame, struct UnwindState* unused);
void* CopySavedRegister(s32 reg, struct UnwindState* fromFrame, struct UnwindState* toFrame);
void DoNothingWhenUncaught(void);
void* FindHandlerAndRestoreRegisters(struct EhContext* context, void* startAddress, struct UnwindState* registerFrame,
                                     struct UnwindState** frameSlot);
void ThrowActiveException(void) __asm__("__throw");
void ResumeThrow(void* span);
#ifdef __cplusplus
}
#endif

#endif
