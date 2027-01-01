#pragma once

#include <krnl.h>

ULONG KeTlsAlloc(void);
BOOL KeTlsFree(ULONG Index);
PVOID KeTlsGetValue(ULONG Index);
BOOL KeTlsSetValue(ULONG Index, PVOID Value);
