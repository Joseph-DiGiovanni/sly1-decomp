// SPDX-License-Identifier: CC0-1.0
// The functions of script_entries.cpp.
#ifndef SCRIPT_ENTRIES_H
#define SCRIPT_ENTRIES_H

#include "common.h"

struct BufferedStream;
struct ScriptScope;
struct ScriptValue;
struct World;

void LoadScriptEntryTable(World* self, BufferedStream* stream);
ScriptScope* GetScriptEntryScope(s32 index, World* self);
ScriptValue EvalScriptEntry(s32 index, World* world);

#endif
