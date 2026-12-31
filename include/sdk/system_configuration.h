// SPDX-License-Identifier: CC0-1.0
// The console's settings, which only PAL reads (src/sdk/system_configuration.c).
#ifndef SYSTEM_CONFIGURATION_H
#define SYSTEM_CONFIGURATION_H

#include "common.h"

#ifdef VERSION_EU

#ifdef __cplusplus
extern "C" {
#endif

char* ReadRomVersion(void);
s32 IsDeveloperConsole(void);
u32 GetSystemLanguage(void);

extern char g_systemConfigLibraryVersion[16];
extern s32 g_systemConfigUnusedWord;
extern u8 g_developerConsoleLanguage;
extern char g_romVersion[16];
extern const u8 g_daysPerMonth[];

#ifdef __cplusplus
}
#endif

#endif /* VERSION_EU */

#endif
