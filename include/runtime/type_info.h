// SPDX-License-Identifier: CC0-1.0
// The functions of type_info.cpp.
#ifndef TYPE_INFO_H
#define TYPE_INFO_H

#include "common.h"
#include "placement.h"
#include "sdk/typeinfo.h"

struct type_info;

#ifdef __cplusplus
extern "C" {
#endif
void __rtti_class(void* at, const char* name, const __class_type_info::Base* bases, size_t count);
void __rtti_si(void* at, const char* name, const struct type_info* base);
void __rtti_user(void* at, const char* name);
#ifdef __cplusplus
}
#endif

#endif
