// SPDX-License-Identifier: CC0-1.0
// The base class of the exceptions the C++ runtime and its library throw, and the exception that takes
// the place of one a function may not throw. src/sdk/exception.cpp holds the vtables and the inline
// members' out-of-line copies.
#ifndef EXCEPTION_H
#define EXCEPTION_H

#include "common.h"

struct HandlerSpanTable;
struct ThrownException;
struct type_info;
#pragma interface

class exception {
public:
    exception() {}
    virtual ~exception() {}
    virtual const char* what() const;
};

class bad_exception : public exception {
public:
    bad_exception() {}
    virtual ~bad_exception() {}
};

void InvokeTerminateHandler(void) __asm__("terminate__Fv") __attribute__((noreturn));
void DefaultUnexpectedHandler(void) __attribute__((noreturn));
void InvokeUnexpectedHandler(void) __attribute__((noreturn));
void* GetThrownObjectAddress(void);
void* GetActiveExceptionRecord(void);
ThrownException* BeginCatchHandler(void) __asm__("__start_cp_handler");
void* AllocateRuntimeBlockOrTerminate(u32 size) __asm__("__eh_alloc");
void FreeRuntimeBlock(void* block);
void* MatchPendingThrowType(ThrownException* self, void* handlerTypeFn, HandlerSpanTable* table);
void PushThrownException(void* object, const type_info* type, void* destructor) __asm__("__cp_push_exception");
void PopThrownException(ThrownException* self) __asm__("__cp_pop_exception");
void AbandonCatchHandler(void) __asm__("__uncatch_exception");
void CheckExceptionSpecification(s32 count, void** allowed) __asm__("__check_eh_spec");
void ThrowCastError();
void ThrowTypeidError();
s32 HasUncaughtException(void);

#endif
