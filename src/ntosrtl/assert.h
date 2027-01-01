#pragma once

#include <krnl.h>

void RtlAssert(const char* Expression, const char* File, ULONG Line, const char* Message);
void RtlRip(const char* ApiName, const char* Expression, const char* Message);
