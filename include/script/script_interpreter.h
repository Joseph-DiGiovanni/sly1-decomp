// SPDX-License-Identifier: CC0-1.0
// The functions and globals of script_interpreter.cpp.
#ifndef SCRIPT_INTERPRETER_H
#define SCRIPT_INTERPRETER_H

#include "common.h"
#include "script/script_collector.h"

struct ScriptBindingList;
struct ScriptCell;
struct ScriptClosure;
struct ScriptCollector;
struct ScriptScope;
struct ScriptValue;

ScriptValue EvalScriptVariable(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptAssign(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptDefine(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptAssert(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptIf(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptOr(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptAnd(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptCond(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptCase(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptLet(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptWhile(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptLambda(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptBody(ScriptCell* body, ScriptScope* scope);
ScriptValue EvalScriptSequence(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptCall(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptImport(ScriptCell* expr, ScriptScope* scope);
ScriptValue EvalScriptExpression(ScriptCell* expr, ScriptScope* scope);
void SetScriptScopeParent(ScriptScope* scope, ScriptScope* parent);
void AddScriptScopeParent(ScriptScope* scope, ScriptScope* parent);
ScriptValue DefineScriptVariable(ScriptScope* scope, s32 key, ScriptValue* value);
ScriptValue AssignScriptVariable(ScriptScope* scope, s32 key, ScriptValue* value);
s32 LookupScriptVariable(ScriptScope* scope, s32 key, s32 searchParents, ScriptValue* out);
ScriptValue* FindScriptVariable(ScriptScope* scope, s32 key, s32 searchParents);
void CopyScriptScope(ScriptScope* src, ScriptScope* dst);
ScriptScope* NewScriptScope(void);
void DestroyScriptScope(ScriptScope* scope);
void InitScriptCollector(ScriptCollector* self);
void ShutDownScriptCollector(ScriptCollector* self);
void AddScriptRootScope(ScriptCollector* self, ScriptScope* scope);
void AddScriptRootBindingList(ScriptCollector* self, ScriptBindingList* list);
void PushMarkedScope(ScriptCollector* self, ScriptScope* scope);
ScriptScope* PopMarkedScope(ScriptCollector* self);
void PushMarkedList(ScriptCollector* self, ScriptCell* list);
ScriptCell* PopMarkedList(ScriptCollector* self);
void PushMarkedClosure(ScriptCollector* self, ScriptClosure* closure);
ScriptClosure* PopMarkedClosure(ScriptCollector* self);
void SetScriptSweepStart(ScriptCollector* self);
void MarkReachableScriptValues(ScriptCollector* self);
void CollectScriptGarbage(ScriptCollector* self);

extern ScriptCollector g_scriptCollector;

#endif
