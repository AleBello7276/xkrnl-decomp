#pragma once

#include <krnl.h>

PVOID ExAllocatePoolWithTag(ULONG NumberOfBytes, ULONG Tag);
PVOID ExAllocatePoolTypeWithTag(ULONG NumberOfBytes, ULONG Tag, ULONG PoolType);
void ExFreePool(PVOID Block);
